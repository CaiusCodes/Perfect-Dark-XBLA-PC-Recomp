// Perfect Dark native renderer ("PD Plume"), ported from GoldenEye XBLA's
// (GOLDENEYE\goldeneye-recomp, branch native-renderer, src/ge_native_gpu.cpp)
// on 2026-11-02. Research build: branch native-renderer, gpu_native off by
// default.
//
// Unlike GoldenEye, Perfect Dark keeps the SDK's Xenos graphics system: its
// vblank is the game's clock (fixed_guest_vblank, the network clock sync) and
// its presenter shows the frames. Once the native D3D12 device is up, Swap
// puts the guest D3D in its own "GPU hung" mode (device+10941 bit 2, the same
// bit in the June 2009 XDK: D3D_CBlocker_Check returns at once and the ring is
// no longer kicked), so the Xenos command processor goes idle and every GPU
// wait in the game returns at once; the native Plume backend draws from the
// D3D calls instead and hands each frame to the presenter. If the native
// device cannot start, hung mode is never set and Xenos carries on as usual.
// Every hook runs the original guest function (__imp__sub_*) too.
//
// Shaders come from a local cache of XenosRecomp output (<exe>\native_shaders\
// <hash>.vs|ps.final.dxil, hash = FNV-1a of the shader container), translated
// on this PC from the player's own files; nothing is shipped.
//
// Device offsets and function addresses differ from GoldenEye's (August 2007
// XDK): see native\checkpoint1\offset_map.txt and d3d_functions_pd.toml.

// Direct3D 12 is Windows only: on Linux Plume draws with Vulkan alone and hands its frames to
// the SDK's Vulkan presenter (pd_native_vk_out.cpp).
#if defined(_WIN32)
#define PD_NATIVE_D3D12 1
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#define PD_NATIVE_D3D12 0
#include "pd_platform_posix.h"
#include <pthread.h>
#include <sched.h>
#include <SDL3/SDL_video.h>
#endif

#include <algorithm>
#include <array>
#include <bit>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <set>
#include <thread>
#include <cmath>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "generated/default/perfect_dark_init.h"  // PPCContext, generated function declarations
#include "pd_guarded_read.h"  // PD_GUARD_*: __try / __except on Windows, sigsetjmp elsewhere
#include "pd_n64_textures.h"
#include "pd_native_shaders.h"
#include "pd_texture_packs.h"
#include "pd_native_vk_out.h"
#include "pd_ultrawide.h"
#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>
#include <rex/system/kernel_state.h>
#if PD_NATIVE_D3D12
#include <rex/ui/d3d12/d3d12_presenter.h>
#include <rex/ui/d3d12/d3d12_provider.h>
#endif
#include <rex/ui/image_decode.h>
#include <rex/memory/utils.h>
#include <rex/filesystem.h>
#include <rex/system/xmemory.h>
#include <rex/system/xvideo.h>
#include <rex/kernel/xboxkrnl/video.h>

#include "plume_render_interface.h"
#if PD_NATIVE_D3D12
#include "plume_d3d12.h"
#endif
#include "plume_vulkan.h"

#if PD_NATIVE_D3D12
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <dwmapi.h>  // (DWM_TIMING_INFO; the function is looked up at run time)
#endif
#include <filesystem>
#include <fstream>
#include <iterator>

#define XXH_INLINE_ALL
#include <xxhash.h>

#if __has_include("renderdoc_app.h") && defined(_WIN32)  // test frame captures (renderdoc_tick)
#include "renderdoc_app.h"
#define PD_HAS_RENDERDOC 1
#else
#define PD_HAS_RENDERDOC 0
#endif

// On by default since 0.9.0a; the Renderer row is gone since 0.9.1 (Classic
// stays available by setting this to false).
REXCVAR_DEFINE_BOOL(gpu_native, true, "GPU",
                    "Renderer: Plume, drawing the game's D3D calls natively with Direct3D 12 or Vulkan "
                    "(gpu_native_api; true), or Classic, the emulated Xenos GPU (false). Read once at start");
// The presenter's API follows this (perfect_dark_app.h OnPreSetup sets gpu):
// Plume shares its frames with the SDK presenter's device, so both must match.
REXCVAR_DEFINE_STRING(gpu_native_api, "auto", "GPU",
                      "Plume renderer API: auto (Direct3D 12), d3d12 or vulkan. Read once at start");
REXCVAR_DECLARE(bool, gpu_native_translate);  // pd_native_shaders.cpp
REXCVAR_DEFINE_BOOL(pd_test_pipe, false, "PerfectDark",
                    "Native renderer research: run test commands from test_cmd.txt beside the exe "
                    "(perfect_dark_app.h TickTestPipe; injected input only)");
REXCVAR_DEFINE_INT32(pd_test_rng_seed, 0, "PerfectDark",
                     "Native renderer research: every seed the game sets (boot, match start) becomes this "
                     "value, so a scenario picks the same spawns on both renderers (0 = off)");
REXCVAR_DEFINE_STRING(pd_test_cheats, "", "PerfectDark",
                      "Native renderer research: cheat ids to switch on at each stage's start, as the enabled "
                      "masks' bits in hex, \"<ids 0-31>[:<ids 32+>]\" (empty = off)");
REXCVAR_DEFINE_STRING(gpu_native_skip_ps, "", "GPU",
                      "Native renderer test: skip draws whose pixel shader has this cache hash (16 hex digits)");
REXCVAR_DEFINE_STRING(gpu_native_hide_vs, "", "GPU",
                      "Native renderer test: hide draws whose vertex shader has this cache hash (16 hex digits)");
REXCVAR_DEFINE_STRING(gpu_native_hide, "", "GPU",
                      "Native renderer test: hide draws ""a-b"" of each frame, or triangles ""d:a-b"" of draw d");
REXCVAR_DEFINE_INT32(gpu_native_trace_uv_id, 0, "GPU",
                     "Native renderer test: in a traced frame, draws sampling this bank texture id write their "
                     "texture coordinates to logs\\uv-draw<N>.txt");
REXCVAR_DEFINE_BOOL(gpu_native_debug_layer, false, "GPU",
                    "Native renderer test: enable the D3D12 debug layer and log its messages");
REXCVAR_DEFINE_INT32(gpu_native_trace_frame, 0, "GPU",
                     "Native renderer test: log every draw, clear, resolve and target change of this frame (0 = off; "
                     "-n = n frames from when it is set)");
REXCVAR_DEFINE_INT32(gpu_native_trace_count, 1, "GPU",
                     "Native renderer test: how many frames gpu_native_trace_frame traces, from that frame on");
REXCVAR_DEFINE_BOOL(gpu_native_dump_textures, false, "GPU",
                    "Native renderer test: save every decoded texture as a BMP in native_textures (game content: keep local)");
REXCVAR_DEFINE_BOOL(gpu_native_trace_new_resolves, false, "GPU",
                    "Native renderer test: trace the rest of the frame in which a new resolve destination appears");
REXCVAR_DEFINE_BOOL(gpu_native_prefer_decl, true, "GPU",
                    "Native renderer: lay out vertices from the bound declaration (as D3D patches the shader's "
                    "fetches) rather than the shader's own compiled-in fetches");
REXCVAR_DEFINE_BOOL(gpu_native_half_pixel, true, "GPU",
                    "Native renderer: shift geometry half a pixel to match the 360's pixel centres");
REXCVAR_DEFINE_BOOL(gpu_native_fill_half_pixel, true, "GPU",
                    "Native renderer: at a Render Scale above 1x (or across at 21:9 / 32:9), fill the columns and "
                    "rows the half-pixel shift leaves uncovered at the left and top of each resolve (as the classic "
                    "renderer does)");
REXCVAR_DEFINE_BOOL(gpu_native_all_mips, false, "GPU",
                    "Native renderer test: build a full mip chain for every texture");
// 4 by default: the game draws its scene 4x multisampled, and the Xenos path
// keeps that (native at 1x showed stair-stepped edges Xenos doesn't have).
REXCVAR_DEFINE_INT32(gpu_native_msaa, 4, "GPU",
                     "Native renderer: scene MSAA samples, 4 (as the game asks, and as the Xenos renderer draws), "
                     "2 or 1 (off, the lightest); applied at once");
REXCVAR_DEFINE_BOOL(gpu_native_log_creation, false, "GPU",
                    "Native renderer test: log every pipeline and texture created");
REXCVAR_DEFINE_BOOL(gpu_native_bc_textures, true, "GPU",
                    "Native renderer: keep DXT textures compressed (BC1-3) with the game's own mips");
REXCVAR_DEFINE_BOOL(gpu_native_rdc_capture, false, "GPU",
                    "Test: capture the next frame with RenderDoc when it is attached");
REXCVAR_DEFINE_BOOL(gpu_native_depth_flip_vs, true, "GPU",
                    "Native renderer: draw the game's backwards depth range with a forward viewport and Z flipped "
                    "in the vertex shader, as the classic renderer does (off: a reversed viewport, which Direct3D 12 "
                    "does not officially allow)");
REXCVAR_DEFINE_BOOL(gpu_native_clip_planes, true, "GPU",
                    "Native renderer: honour the game's user clip planes (an open sliding door is cut at its wall "
                    "with one; issue #25)");
REXCVAR_DEFINE_BOOL(gpu_native_depth_copy, true, "GPU",
                    "Native renderer: copy the scene depth for depth resolves (off: the last clear value)");
REXCVAR_DEFINE_BOOL(gpu_native_skip_resolves, false, "GPU",
                    "Native renderer test: ignore resolves (wrong picture; for timing only)");
REXCVAR_DEFINE_INT32(gpu_native_profile_frame, 0, "GPU",
                     "Native renderer test: GPU-time every draw, clear and resolve of this frame and log the costliest");
REXCVAR_DEFINE_DOUBLE(gpu_native_long_frame_ms, 25.0, "GPU",
                      "Native renderer test: with gpu_native_frame_stats, log frames longer than this");
REXCVAR_DEFINE_BOOL(gpu_native_warm_shaders, true, "GPU",
                    "Native renderer: translate a level's shaders while it loads, not at their first draw");
REXCVAR_DEFINE_BOOL(gpu_native_stage_textures, true, "GPU",
                    "Native renderer: start the texture cache afresh on each new stage (level or front end)");
REXCVAR_DEFINE_BOOL(gpu_native_async_textures, true, "GPU",
                    "Native renderer: prepare new textures past ~1 ms a frame on a worker thread (in level)");
REXCVAR_DEFINE_BOOL(pd_texture_pack_trace, false, "PerfectDark",
                    "Test: log each frame's GPU time and texture pack uploads for 120 frames after a pack is asked "
                    "for and after it is shown");
REXCVAR_DEFINE_BOOL(pd_texture_pack_coverage, false, "PerfectDark",
                    "Test: log each texture drawn once a stage: its texture-bank number, format and size, and "
                    "whether the pack shown has a picture for it (and why one isn't used)");
REXCVAR_DEFINE_INT32(pd_texture_pack_threads, 0, "PerfectDark",
                     "Threads that decode texture pack pictures (0 = 2); read once");
REXCVAR_DEFINE_INT32(pd_texture_pack_thread_priority, -2, "PerfectDark",
                     "Their Windows thread priority (-1 below normal, -2 lowest, -15 idle); read once");
REXCVAR_DEFINE_INT32(pd_texture_pack_upload_mb, 16, "PerfectDark",
                     "Texture pack pictures uploaded a frame at most, in MB (at least one picture a frame)");
REXCVAR_DEFINE_BOOL(pd_texture_pack_detail, true, "PerfectDark",
                    "Texture packs made for the PC port: the N64's detail texture (e.g. the dataDyne carpet's pile, "
                    "116) drawn into the pack's picture for the surface it belongs to, in both looks (false: the "
                    "pack's picture alone, for comparing)");
REXCVAR_DEFINE_BOOL(pd_n64_detail, true, "PerfectDark",
                    "N64 look: the N64's detail texture (the dataDyne carpet's pile, 116) drawn into the surfaces "
                    "the N64 draws with it (Defection's carpet and lift floor, Grid), as the N64 shows them close up "
                    "(false: the surface alone, for comparing)");
REXCVAR_DEFINE_BOOL(pd_texture_pack_hold, true, "PerfectDark",
                    "Texture packs: at a stage's start and at a cutscene's cuts, frames whose pack pictures aren't "
                    "ready yet are held back (up to 2.5 s) so the pictures appear at once instead of popping in "
                    "(false: drawn as they come, as before 0.9.2a-test10)");
REXCVAR_DEFINE_BOOL(pd_texture_pack_async_upload, true, "PerfectDark",
                    "Test: texture pack pictures created and uploaded on a queue of their own, off the frame "
                    "(false: in the frame, as before 0.9.2a-test5)");
REXCVAR_DEFINE_BOOL(pd_texture_pack_copy_queue, false, "PerfectDark",
                    "Test: with Direct3D 12, texture pack uploads on a copy queue (false: a second direct queue)");
REXCVAR_DEFINE_BOOL(pd_texture_pack_not_resident, true, "PerfectDark",
                    "Test: with Direct3D 12, texture pack pictures created not resident and made resident for the "
                    "uploads only (false: made resident as they are created)");
REXCVAR_DEFINE_BOOL(pd_texture_standby, true, "PerfectDark",
                    "Test: keep the other Texture Pack slot's pictures ready, so G switches at once "
                    "(false: prepared when G is pressed, as before 0.9.2a-test5)");
// Off by default here: Perfect Dark keeps the Xenos vblank, which already
// reports every vblank to the presenter (GoldenEye had none to anchor to).
REXCVAR_DEFINE_BOOL(gpu_native_pace, false, "GPU",
                    "Native renderer: present each frame at a fixed moment after the frame's usual arrival");
REXCVAR_DEFINE_INT32(gpu_native_pace_margin_us, 2000, "GPU",
                     "Native renderer: how long after a frame's usual arrival it is presented (paced presents)");
REXCVAR_DEFINE_INT32(gpu_native_frame_stats, 0, "GPU",
                     "Log guest frame times (Swap to Swap) every this many frames, native or Xenos (0 = off)");
REXCVAR_DEFINE_INT32(gpu_native_debug_clear, 0, "GPU",
                     "Native renderer test: clear to this 0xRRGGBB instead of the game's colour (0 = off)");
REXCVAR_DEFINE_BOOL(pd_n64_trace, false, "PerfectDark",
                    "N64 textures test: log each new texture's Textures.raw id and the guest object it came from");
REXCVAR_DEFINE_STRING(pd_n64_ids, "", "PerfectDark",
                      "N64 textures test: only these Textures.raw ids get the N64 picture, \"a-b\" (empty = all)");
// Frame Rate (FPS-NOTES.md 8-15, approach B; GoldenEye's "Frame Rate (Experimental)"): see "Frame
// interpolation" below. Settings > Graphics > Frame Rate (Experimental) (perfect_dark_app.h).
REXCVAR_DEFINE_INT32(pd_frame_rate, 60, "PerfectDark",
                     "Frame Rate (Experimental), pictures a second Plume shows: 60 = the game's own frames "
                     "(default); 61-1000 = that many, the extra ones drawn in between the game's 60 frames "
                     "(blended, about one game frame later); 0 = Unlimited (as many as the PC can draw; the "
                     "screen's refresh rate with V-Sync on); 1 = the screen's refresh rate. The game itself "
                     "always runs at 60: its speed, timing and network play never change. With V-Sync on, never "
                     "more than the screen refreshes. Off in split-screen")
    .range(0, 1000);
REXCVAR_DEFINE_INT32(pd_frame_smoothing, 0, "PerfectDark",
                     "Replaced by pd_frame_rate (0.9.3): an old Frame Smoothing value here is carried over once "
                     "(1 Auto = the screen's rate, 2 = 120, 3 = 180, 4 = 240) and then removed")
    .range(0, 4);
REXCVAR_DEFINE_DOUBLE(gpu_native_interp_lead_ms, 0.0, "GPU",
                      "Frame Rate test: if above 0, the time from a game frame's moment to its first in-between "
                      "picture is fixed at this (0 = learned from how long the CPU and GPU take)");
REXCVAR_DEFINE_DOUBLE(gpu_native_interp_vblank_phase, 0.5, "GPU",
                      "Frame Rate with V-Sync on at the screen's rate (Windows): where between two refreshes "
                      "each picture is presented (0-1 of a refresh after one; 0.5 = mid-way)")
    .range(0.0, 1.0);
REXCVAR_DEFINE_INT32(gpu_native_interp_max_pictures, 8, "GPU",
                     "Frame Rate: most pictures drawn for one game frame (2-8; 8 = 480 a second; Vulkan 4)")
    .range(2, 8);
REXCVAR_DEFINE_BOOL(gpu_native_interp_keep_cadence, true, "GPU",
                    "Frame Rate: a frame without in-between pictures (a cut, loading) is presented on "
                    "each of its picture times, so the screen's refreshes stay even");
REXCVAR_DEFINE_BOOL(gpu_native_interp_room_boxes, true, "GPU",
                    "Frame Rate: in-between pictures cut each room to both frames' boxes for it (the doorway it is "
                    "seen through, from the last frame's camera and the newer one), not the newer one's alone "
                    "(false: holes in rooms seen through a doorway during a quick turn)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_view_fit, true, "GPU",
                    "Frame Rate: in-between pictures place the things that came into view this frame (no partner in "
                    "the last frame) by the camera's turn, fitted to the rest (false: where the newer frame has "
                    "them; a quick turn left a gap beside them)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_in_place, true, "GPU",
                    "Frame Rate: a draw whose partner sat elsewhere while a look-alike with another texture sat where "
                    "it is now is drawn as the newer frame has it (a dialog that takes the focus takes the focused "
                    "title bar's texture; false: its title bar flashed half-way to the old one's place)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_menus, true, "GPU",
                    "Frame Rate: in-between pictures also while the game's clock is stopped (the menus, the pause "
                    "menu), so they run at the chosen rate too (false = the game's 60 there)");
REXCVAR_DEFINE_DOUBLE(gpu_native_interp_alpha, 0.0, "GPU",
                      "Frame interpolation test: if above 0, every in-between frame is this far towards the "
                      "newer frame (1 = the newer's matrices: a replay that should match it); below 0, that many "
                      "frames further back than the last (what is blended shows plainly); 0 = evenly spaced");
REXCVAR_DEFINE_BOOL(gpu_native_interp_debug_holes, false, "GPU",
                    "Frame Rate test: in-between pictures clear to magenta, so a hole in them (nothing drawn there) "
                    "shows as magenta in a shot");
REXCVAR_DEFINE_INT32(gpu_native_test_burst, 0, "GPU",
                     "Test (Direct3D 12): the next N pictures handed to the presenter (at most 90: 0.75 s at 120), "
                     "each one, saved as <exe>\\burst\\b<burst>-<picture>.bmp with burst<burst>.txt (each picture's "
                     "game frame, real or in-between, its blend); set back to 0 when started");
REXCVAR_DEFINE_INT32(gpu_native_interp_debug, 0, "GPU",
                     "Frame interpolation test: 1 = show only the in-between frames (screenshots see them), "
                     "2 = log every pairing decision of the next frame, 3 = a line per frame (pairs, cuts), "
                     "4 = 3 and a line per draw that jumped (not blended), every frame, 5 = 3 and a line per draw "
                     "(with its first vertex), every frame, 6 = the sky's vertices as kept each frame and blended in each "
                     "in-between picture, and why it wasn't");
REXCVAR_DEFINE_BOOL(gpu_native_interp_clip_planes, true, "GPU",
                    "Frame interpolation: blend the game's user clip planes (a door cut at its wall) in the in-between "
                    "pictures with the draw; off = the newer frame's planes: in a quick turn or strafe, a strip along an "
                    "open sliding door's edge is cut away and the room or sky behind shows (issue #36)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_last_picture, true, "GPU",
  "Frame interpolation: an effect that draws the last frame's picture over this one (the IR scanner's and night vision's "
  "blur, a cut-scene's) reads in the in-between pictures what the real frame read; off = this frame's own finished "
  "picture (the IR scanner's overlay a frame and a half ahead: a faint ghost in front of moving edges)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_each_matrix, true, "GPU",
  "Frame interpolation: a model's matrices (an array of them, MatWorld) are judged one by one: one that turned or stepped is "
  "left as the newer frame has it and the rest of the model blends; off = the whole model is drawn as the newer frame has it "
  "(Villa's windmill: the matrices past its own two are an earlier model's, and a turn that changed the drawing order made "
  "them jump, so the windmill slid against the hills in a turn)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_up_sky, true, "GPU",
                    "Frame interpolation: the sky (its clouds and the fill under the horizon, drawn with vertices given "
                    "with the draw, in both looks) blends its vertices, positions and texture coordinates, in the "
                    "in-between pictures; off = drawn as the newer frame has it, so its clouds step at 60 in a turn "
                    "(most seen with the N64 textures)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_keep_verts, true, "GPU",
                    "Frame interpolation: keep each vertex-cache entry's decoded vertices, so a draw whose vertices "
                    "were cached still blends when no copy came from the last frame (after a frame that made no "
                    "in-between pictures); off = such a room stays where the newer frame has it in the next "
                    "in-between picture, a step off the doors and props (issue #36 tests)");
REXCVAR_DEFINE_BOOL(gpu_native_interp_vertices, true, "GPU",
                    "Frame interpolation test: blend the positions of draws whose vertices the CPU transformed "
                    "(PD's rooms, sky and most props); off = they stay where the newer frame has them");
REXCVAR_DEFINE_DOUBLE(gpu_native_interp_show_gap, 0.0, "GPU",
                      "Frame interpolation test: if above 0, the present thread skips a picture that comes "
                      "less than this many ms after the last one shown while a newer one is queued");

namespace pd {
// Texture Filtering: sampler_slot applies this anisotropy (GoldenEye's
// anisotropic_override setting; 3 = 4x) to linear, mipmapped sampling.
std::atomic<int> g_native_aniso{3};
int NativeAnisotropy() { return g_native_aniso.load(std::memory_order_relaxed); }
// Frames the native renderer has shown (the Xenos command processor's count
// stays at 0 under it): the FPS counter's source (perfect_dark_app.h).
std::atomic<uint64_t> g_native_frames{0};
uint64_t NativeFramesShown() { return g_native_frames.load(std::memory_order_relaxed); }
// The Render Scale this run (pd_render_scale -> resolution_scale, set in OnPreSetup).
int ActiveRenderScale() {
  const std::string v = rex::cvar::GetFlagByName("resolution_scale");
  const int s = v.empty() ? 1 : std::atoi(v.c_str());
  return s >= 1 && s <= 3 ? s : 1;
}
}  // namespace pd

namespace plume {
#if PD_NATIVE_D3D12
std::unique_ptr<RenderInterface> CreateD3D12Interface();
#endif
std::unique_ptr<RenderInterface> CreateVulkanInterface();
}

using namespace plume;

// main.cpp: the time the game thread slept in a network match's frame wait since the last call
// (spare time, not work: Frame Smoothing's budget, interp_hold).
double PdNetFrameWaitTakeMs();

namespace {

// --- guest memory -----------------------------------------------------------

inline uint8_t* gmem() { return rex::system::kernel_state()->memory()->virtual_membase(); }
inline uint32_t g32(uint32_t a) {
  uint32_t v;
  std::memcpy(&v, gmem() + a, 4);
  return __builtin_bswap32(v);
}
inline uint16_t g16(uint32_t a) {
  uint16_t v;
  std::memcpy(&v, gmem() + a, 2);
  return __builtin_bswap16(v);
}
// Physical memory at 0xE0000000+ is seen 4 KB further on than the raw guest
// address reads (see ge_native_probe.cpp); shader microcode pointers need it.
// Guest pointers into the 0xE0000000 view: +0x1000 in the host mapping on Windows (its 64 KB
// allocation granularity), +0 on Linux (PhysicalHeap::Initialize's host_address_offset).
inline uint32_t E0HostOffset() {
  static const uint32_t offset = rex::memory::allocation_granularity() > 0x1000 ? 0x1000u : 0u;
  return offset;
}
inline uint32_t gpu_view(uint32_t a) { return a >= 0xE0000000u ? a + E0HostOffset() : a; }

uint64_t fnv1a(const uint8_t* p, size_t n) {
  uint64_t h = 0xCBF29CE484222325ull;
  for (size_t i = 0; i < n; ++i) { h ^= p[i]; h *= 0x100000001B3ull; }
  return h;
}

void create_scene_targets();
RenderSampleCounts pick_msaa();

// Device fields (offsets into the guest D3D device; see native/d3d_functions.toml).
constexpr uint32_t kDevVsConsts = 1920;     // 256 float4, big-endian
constexpr uint32_t kDevPsConsts = 6016;     // 256 float4
constexpr uint32_t kDevVsBools = 2528 * 4;  // dword index 2528
constexpr uint32_t kDevPsBools = 2532 * 4;
constexpr uint32_t kDevVertexDecl = 11992;
constexpr uint32_t kDevPixelShader = 12868;
constexpr uint32_t kDevVertexShader = 12872;
constexpr uint32_t kDevViewport = 12824;    // X, Y, W, H, MinZ, MaxZ (floats)
// PA_SC_WINDOW_SCISSOR_TL / _BR as the guest D3D writes them (x | y << 16): the
// viewport, cut to the scissor rect while ScissorTestEnable (dev+12032) is on.
constexpr uint32_t kDevWindowScissorTL = 10436;
constexpr uint32_t kDevWindowScissorBR = 10440;
// The device's register shadows are the GPU packets back to back: values
// 0x2100-0x2114 at 10444 (PA_CL_VPORT_XSCALE 0x210F at 10504), program
// 0x2180-0x2184, control 0x2200-0x220B at 10548 (RB_DEPTHCONTROL; PA_CL_VTE_CNTL
// 0x2206 at 10572), tessellator 0x2280-0x2294, misc from 0x2300 at 10680. The
// same offsets as GoldenEye's device: checked in Perfect Dark with the trace
// (vport scale 640 / -360 on full-screen draws, vtx_cntl 0 or 1).
constexpr uint32_t kDevVportXScale = 10504;  // PA_CL_VPORT_XSCALE (float), YSCALE at +8
constexpr uint32_t kDevVtxCntl = 10688;      // PA_SU_VTX_CNTL (0x2302): bit 0 = pixel centre
constexpr uint32_t kDevClipCntl = 10564;     // PA_CL_CLIP_CNTL (0x2204)
// The user clip planes (PA_CL_UCP_0..5), 6 x 4 floats: D3DDevice_SetClipPlane
// (sub_82337698) stores plane n at (642 + n) * 16.
constexpr uint32_t kDevUserClipPlanes = 642 * 16;

// --- native device ----------------------------------------------------------

// Perfect Dark's stage number (perfect_dark_app.h kStageNum); 90 = the title.
constexpr uint32_t kStageNum = 0x826492E0u;
// g_Vars+1788, the N64's in_cutscene (perfect_dark_app.h kInCutscene).
constexpr uint32_t kInCutsceneFlag = 0x82648BF8u + 1788u;

constexpr uint32_t kTextureSlots = 1024;
constexpr uint32_t kSamplerSlots = 64;  // sampler descriptors (set 3); 0 = the default sampler
constexpr uint32_t kFrames = 3;  // frames in flight: a GPU clock stall doesn't block the game thread
constexpr uint64_t kUploadSize = 288ull << 20;  // system memory; a level load fills most of a 96 MB third
constexpr uint64_t kSlotUpload = kUploadSize / kFrames;
constexpr uint64_t kSlotConsts = 8ull << 20;        // shader constants per frame (~8 KB a draw; Dam ~5.3 MB)
// The game draws for a 1280x720 EDRAM frame (guest pixels), or 1920x1080 when
// the video mode is exactly 1920x1080 (its own rule, at 0x82262980; the
// Resolution row sets the mode). The scene targets are that times the Render
// Scale (pd::ActiveRenderScale); both are set at device start. Issue #24: a
// fixed 1280x720 here showed only the top-left of a 1920x1080 frame.
uint32_t kGuestW = 1280, kGuestH = 720;
// The native renderer's API this run: Vulkan when the SDK's presenter is
// (gpu_native_api = vulkan makes OnPreSetup start it on Vulkan).
bool g_vulkan = false;
uint32_t g_scene_scale = 1, g_scene_w = kGuestW, g_scene_h = kGuestH;
// Ultrawide (pd_ultrawide.h; ULTRAWIDE-NOTES.md "Plume and the presenter"): the game still draws
// its 1280x720 (or 1920x1080) frame, with the whole wide picture squeezed into it across, and
// the scene is that many times wider: pd::uw::ScaleX16() / 16 (21/16 at 21:9, 2 at 32:9; 16 = no
// widening). Every draw is widened the same way, 2D and 3D alike. Set at device start.
uint32_t g_scale_x16 = 16;
// Guest pixels -> scene pixels, the one conversion for edges and sizes in whole pixels: down,
// times the Render Scale; across, times the Render Scale and the widening. An x edge is rounded
// to the nearest scene pixel, half a pixel down: the rasteriser's own rule for an edge through a
// pixel centre (top-left rule), so rectangles that share an edge in the guest share it here too
// (no gaps, no overlaps) and match what a draw filling them covers. A width from 0 is that edge.
// Unwidened (16) this is exactly x times the Render Scale, as before.
inline uint32_t scene_x(uint32_t gx) {
  return uint32_t(std::min<uint64_t>((uint64_t(gx) * g_scene_scale * g_scale_x16 + 7) / 16, UINT32_MAX));
}
inline uint32_t scene_y(uint32_t gy) { return gy * g_scene_scale; }
// The same as factors, for the viewport (floats: a fraction of a pixel is fine there). Unwidened,
// the x factor is the Render Scale exactly (16 s / 16).
inline float scene_fx() { return float(g_scene_scale * g_scale_x16) / 16.0f; }
inline float scene_fy() { return float(g_scene_scale); }
// Set while a draw's scissor from the game's own window scissor is being set (the recorder keeps it with the
// draw's record for the in-between pictures: gpu_native_interp_room_boxes).
bool g_scissor_from_game = false;
bool g_interp_replaying = false;  // (set while interp_replay replays the recording: gpu_native_interp_debug_holes)
uint32_t g_scissor_op = UINT32_MAX;  // where the recorder put it in its ops (UINT32_MAX: not recorded)
constexpr RenderFormat kSceneFormat = RenderFormat::B8G8R8A8_UNORM;

// A vertex input. For declarations: stream = D3D stream, type = D3DDECLTYPE.
// For a shader's own vertex fetches: stream = vertex fetch constant slot, type
// = Xenos format | signed << 8 | integer << 9 (the same bits D3DDECLTYPE uses).
constexpr uint16_t kIdentitySwizzle = 0x688;  // vfetch dst swizzle x,y,z,w (3 bits each)

// Vulkan matches vertex inputs by location: XenosRecomp's [[vk::location]] for
// a D3D declaration usage (USAGE_LOCATIONS in shader_recompiler.cpp).
uint32_t vk_location(uint32_t usage, uint32_t index) {
  switch (usage) {
    case 0: return index == 1 ? 15 : 0;                        // Position
    case 1: return 10;                                         // BlendWeight
    case 2: return 9;                                          // BlendIndices
    case 3: return 1;                                          // Normal
    case 5: return index < 4 ? 4 + index : 12 + (index - 4);   // TexCoord
    case 6: return 2;                                          // Tangent
    case 7: return 3;                                          // Binormal
    case 10: return index == 1 ? 11 : 8;                       // Color
    default: return 0;
  }
}

struct Element {
  uint16_t stream, offset;
  uint32_t type;
  uint8_t usage, index;
  int8_t exp = 0;  // vfetch exponent adjust: values scale by 2^exp
  // Destination swizzle D3D patched into the live vfetch (e.g. BGRA for a
  // D3DCOLOR) where the shader was compiled from an identity template:
  // applied while decoding, since the translated shader doesn't know it.
  uint16_t swizzle = kIdentitySwizzle;
};

// A vertex shader's arrays of matrices (its constant table's float arrays of 3 or 4 registers an
// element: the models' MatWorld c6+114, 38 world-view matrices of 3 rows). A model fills only the
// matrices it has; the rest hold an earlier model's, so Frame Rate judges each matrix on its own
// (interp_pair_frame): Villa's windmill was drawn unblended in a turn because the matrices after its
// two were the gun's in one frame and a far prop's in the last (2026-12-20).
struct MatArrays {
  static constexpr uint32_t kMax = 4;
  uint16_t base[kMax] = {}, count[kMax] = {};  // first register, registers
  uint8_t rows[kMax] = {};                     // registers an element (3 or 4)
  uint8_t n = 0;
  // Whether `first` (a matrix's first register) is an array's first matrix (a model's own root).
  bool is_first(uint32_t first) const {
    for (uint32_t i = 0; i < n; ++i)
      if (first == base[i]) return true;
    return false;
  }
  // The matrix register r is in: its first register and rows; false when r is in no array.
  bool find(uint32_t r, uint32_t* first, uint32_t* k) const {
    for (uint32_t i = 0; i < n; ++i)
      if (r >= base[i] && r < uint32_t(base[i]) + count[i]) {
        *k = rows[i];
        *first = base[i] + (r - base[i]) / rows[i] * rows[i];
        return true;
      }
    return false;
  }
};

struct HostShader {
  std::unique_ptr<RenderShader> shader;
  std::vector<Element> inputs;                  // vertex shaders: from the microcode
  std::vector<uint8_t> container;               // vertex shaders: for re-parsing live microcode
  uint32_t cb_bytes = 4096;                     // constant-buffer bytes the shader reads (<hash>.cbsize)
  uint64_t regs[4] = {~0ull, ~0ull, ~0ull, ~0ull};  // vertex shaders: the float registers its constant table declares
  MatArrays arrays;                             // vertex shaders: its arrays of matrices (declared_float_regs)
  std::unordered_map<uint16_t, uint32_t> strides;  // fetch slot -> stride in bytes
  uint64_t hash = 0;
  bool missing = false;
  uint8_t vtex = 0;  // vertex shaders: the texture samplers it declares (bit n = fetch constant 16 + n)
};

struct TextureJob;
struct ResolvedTexture {
  std::unique_ptr<RenderTexture> texture;
  std::unique_ptr<RenderTextureView> view;  // cube maps: the cube view in the descriptor
  uint32_t w = 0, h = 0;                     // colour resolves: the copy's size
  // Colour resolves sampled through a guest texture whose fetch swizzle forces
  // a component to 0 or 1 (X8R8G8B8: alpha 1): a view with that mapping each.
  std::unordered_map<uint16_t, std::pair<std::unique_ptr<RenderTextureView>, uint32_t>> swizzled;
  uint32_t slot = 0;
  uint64_t bytes = 0;               // its data uploaded (the memory report, HANDOVER 4dp)
  std::shared_ptr<TextureJob> job;  // being prepared on the texture worker
  // Textures outside the CAFF heap can be rewritten by the game (classic Dam's
  // 4x4 sky colour ramp): their bytes are re-hashed once a frame when used.
  bool dynamic = false;
  uint32_t addr = 0, span = 0;
  uint64_t content = 0, checked_frame = 0;
  // Full-size depth resolve not copied yet (copy_pending_depth), and the last
  // frame a draw sampled this depth texture (0: never).
  bool depth_pending = false;
  uint64_t depth_used_frame = 0;
  // The frame that last resolved into it (frame smoothing: a draw sampling an earlier frame's resolve
  // reads the last frame's picture, which the in-between frames' replays rewrote).
  uint64_t written_frame = 0;
};

// A piece of a pooled GPU buffer (vertex or index cache entries). Each committed
// buffer costs 64 KB at least and ~0.5 ms to create: Dam's level load made 500
// of them in one frame.
struct GpuAlloc {
  RenderBuffer* buffer = nullptr;
  uint64_t offset = 0;
  uint32_t size_class = 0;  // capacity = class_bytes(size_class)
  explicit operator bool() const { return buffer != nullptr; }
};

// Size classes: four per doubling from 256 bytes (at most ~19% rounding,
// against up to 2x with powers of two).
constexpr uint32_t kSizeClasses = 128;
inline uint64_t class_bytes(uint32_t c) {
  const uint64_t base = 256ull << (c / 4);
  return base + (base / 4) * (c % 4);
}

struct BufferPool {
  uint64_t chunk = 32ull << 20;
  RenderBufferFlags flags = RenderBufferFlag::NONE;
  std::vector<std::unique_ptr<RenderBuffer>> chunks;
  uint64_t bump = UINT64_MAX;  // into chunks.back(); MAX = no chunk yet
  std::vector<GpuAlloc> free_lists[kSizeClasses];
};

struct Native {
  std::unique_ptr<RenderInterface> api;
  std::unique_ptr<RenderDevice> device;
  std::unique_ptr<RenderCommandQueue> queue;
  // Two frames in flight: frame N records into slot N % 2 while the GPU may
  // still run frame N-1. A slot's list, fence and half of the upload ring are
  // reused only after waiting for its fence.
  std::unique_ptr<RenderCommandList> cmds[kFrames];
  std::unique_ptr<RenderCommandFence> fences[kFrames];
  RenderCommandList* cmd = nullptr;
  RenderCommandFence* fence = nullptr;
  uint32_t slot = 0;
  bool pending[kFrames] = {};  // a submission signalling that slot's fence not waited for yet (Plume's
                         // wait blocks on an event: never wait without one, or twice)
  struct Retired { uint64_t frame; BufferPool* pool; GpuAlloc alloc; };
  std::vector<Retired> retired;  // returned to their pool 2 frames later
  struct RetiredTexture { uint64_t frame; std::unique_ptr<RenderTexture> texture; uint32_t slot; };
  std::vector<RetiredTexture> retired_textures;  // re-uploaded dynamic textures: freed kFrames frames later
  // Textures no frame uses any more, handed to the reaper thread (HANDOVER 4dp: a texture pack's
  // 50 pictures released at once cost the frame 7-16 ms); their slots are free already.
  std::vector<std::unique_ptr<RenderTexture>> graveyard;
  std::vector<uint32_t> free_slots;
  BufferPool vertex_pool, index_pool;
  std::unique_ptr<RenderCommandSemaphore> acquire;
  std::vector<std::unique_ptr<RenderCommandSemaphore>> release;
  std::vector<std::unique_ptr<RenderFramebuffer>> swap_framebuffers;

  // Presenter output: finished frames go to the SDK
  // presenter, which has a D3D12 device of its own (window, ImGui overlays,
  // FSR), through textures and fences shared between the two devices. Ours:
  // copy frame k into tex[k], signal `ready`. The presenter's queue: wait for
  // `ready`, convert tex[k] into its guest output, signal `done`; tex[k] is
  // written again only after that.
  struct Out {
    rex::ui::Presenter* presenter = nullptr;
#if PD_NATIVE_D3D12
    ID3D12Device* pdev = nullptr;  // the presenter's device and direct queue
    ID3D12CommandQueue* pqueue = nullptr;
#endif
    // Shared frames: 3, up to kOutMax with Frame Rate above 60 (a frame's pictures each need one,
    // and the last frame's may still be queued: interp_ensure_frames).
    static constexpr uint32_t kOutMax = 16;
    uint32_t count = 3;
#if PD_NATIVE_D3D12
    ID3D12Resource* tex[kOutMax] = {};   // shared frames, opened by our device ...
    ID3D12Resource* ptex[kOutMax] = {};  // ... and by the presenter's
    ID3D12Fence* ready = nullptr;  // created by ours
    ID3D12Fence* ready_p = nullptr;
    ID3D12Fence* done_p = nullptr;  // created by the presenter's
    ID3D12Fence* done = nullptr;
#endif
    uint64_t ready_value = 0, done_value = 0;
    uint64_t tex_ready[kOutMax] = {}, tex_done[kOutMax] = {}, list_done[kOutMax] = {};
#if PD_NATIVE_D3D12
    ID3D12CommandAllocator* alloc[kOutMax] = {};  // the presenter's lists (a ring; 4 pictures a frame need more than 3)
    ID3D12GraphicsCommandList* list = nullptr;
    ID3D12RootSignature* root = nullptr;
    ID3D12PipelineState* pso = nullptr;
    ID3D12DescriptorHeap* heap = nullptr;
    UINT heap_step = 0;
#endif
    uint32_t next = 0, next_list = 0;
    // Frames and lists in turn: 3 as before frame smoothing; kOutMax while pictures go through the
    // present thread (present_via_thread).
    uint32_t ring = 3;
    // The game's gamma ramp as a 256 x 1 texture (one upload buffer per list).
#if PD_NATIVE_D3D12
    ID3D12Resource* ramp = nullptr;
    ID3D12Resource* ramp_upload[kOutMax] = {};
#endif
    uint32_t ramp_version = 0;
    bool ramp_ready = false;
#if PD_NATIVE_D3D12
    HANDLE event = nullptr;
#endif
    // Vulkan: frames go through pd_native_vk_out.cpp instead of the above.
    bool vk = false;
    uint64_t vk_handoff[kFrames] = {};  // per frame slot: its hand-off's number (pd::native_vk::WaitPresent)
  } out;
  // D3DDevice_SetGammaRamp: the display gamma ramp the Xenos path applies to
  // every frame on the way out (its 256-entry table, for 8_8_8_8 front buffers).
  uint16_t gamma_ramp[256 * 3] = {};  // R, G, B; 16-bit values
  uint32_t gamma_ramp_version = 0;

  std::unique_ptr<RenderPipelineLayout> layout;
  std::unique_ptr<RenderDescriptorSet> textures;
  std::unique_ptr<RenderDescriptorSet> samplers;
  std::unique_ptr<RenderSampler> default_sampler;
  std::unique_ptr<RenderTexture> white;
  // 1x1 white cube map: what TextureCube descriptor indices point at when the
  // sampler has no cube texture (slot 0 is the 2D white).
  std::unique_ptr<RenderTexture> white_cube;
  std::unique_ptr<RenderTextureView> white_cube_view;
  uint32_t white_cube_slot = 0;
  std::unique_ptr<RenderBuffer> upload;
  // Shader constants: written to a per-slot upload range, copied in one go into
  // a GPU-local buffer by a short list submitted just before the frame's list
  // (the draws' root CBVs point at the GPU-local copy, not at system memory).
  std::unique_ptr<RenderBuffer> const_upload;
  uint8_t* const_ptr = nullptr;
  std::unique_ptr<RenderBuffer> const_gpu[kFrames];
  std::unique_ptr<RenderCommandList> const_lists[kFrames];
  uint64_t const_used = 0;
  std::unordered_map<uint64_t, uint64_t> const_dedup;  // block hash -> offset, this submission
  std::unique_ptr<RenderQueryPool> timestamps;  // GPU time per frame: [0] frame start, [1] end
  // One-frame profile (gpu_native_profile_frame): a timestamp after every
  // operation; the time since the previous one is that operation's.
  std::unique_ptr<RenderQueryPool> prof_pool;
  std::vector<std::string> prof_labels;
  bool prof_active = false;
  double gpu_ms_sum = 0, gpu_ms_max = 0, copy_ms_sum = 0;
  uint32_t gpu_frames = 0;
  uint8_t* upload_ptr = nullptr;
  uint64_t upload_used = 0;  // within the current slot's half

  RenderMultisampling msaa;  // scene sample count (gpu_native_msaa)
  // Render targets. The game's scene target (bound with a depth surface) is
  // the MSAA scene above; a target bound without depth (the post-process pass
  // into 400076A0) gets a single-sample colour target of its own, per guest
  // surface. bind_target() makes the bound one match what the game has set.
  struct ColorTarget {
    std::unique_ptr<RenderTexture> color;
    std::unique_ptr<RenderFramebuffer> fb;
  };
  std::unordered_map<uint32_t, ColorTarget> color_targets;
  uint32_t guest_rt = 0, guest_depth = 0, front_buffer = 0, scene_surface = 0;
  RenderFramebuffer* bound_fb = nullptr;
  RenderTexture* bound_color = nullptr;
  bool bound_scene = true;
  uint32_t last_resolve_dest = 0;
  bool draws_since_resolve = true;
  bool last_draw_half_pixel = false;  // the last draw was moved half a pixel (set_common_state)
  // One column and one row of the scene's size: native_resolve_copy's half-pixel
  // fill copies through them (a texture can't be copied onto itself).
  std::unique_ptr<RenderTexture> gap_column, gap_row;
  uint32_t gap_w = 0, gap_h = 0;
  // Scene depth since its last clear: the clear value, and whether a draw has
  // written depth since (then a depth resolve would need the real contents).
  float depth_clear = 1.0f;
  bool depth_written = true;
  // A resolve's clears (flags 0x100 / 0x200) waiting for the scene to be used
  // again (apply_pending_clears): Perfect Dark resolves the scene with them,
  // then binds a second target on the same EDRAM and resolves that to the
  // front buffer with nothing drawn, so that copy has to see the picture.
  bool pending_clear_color = false, pending_clear_depth = false;
  RenderColor pending_color;
  float pending_depth = 1.0f;
  // Bumped by every depth-writing draw and depth clear: a full depth resolve
  // whose destination already holds this generation is skipped (the game
  // resolves the same depth more than once a frame).
  uint64_t depth_gen = 1;
  uint32_t depth_copies = 0;  // full depth copies, for the 600-frame log line
  std::vector<uint32_t> depth_pending;  // destinations with ResolvedTexture::depth_pending
  // Depth resolve pass (native_depth_resolve): sample 0 of the scene depth
  // into an R32F texture per destination.
  std::unique_ptr<RenderPipelineLayout> depth_layout;
  std::unique_ptr<RenderShader> depth_shader;
  std::unique_ptr<RenderPipeline> depth_pipe;
  std::unique_ptr<RenderTextureView> depth_view;  // R32_FLOAT view of the typeless scene depth
  bool depth_pass_failed = false;
  std::unordered_map<uint32_t, std::unique_ptr<RenderDescriptorSet>> depth_sets;
  std::unique_ptr<RenderTexture> scene;
  std::unique_ptr<RenderTexture> scene_depth;
  std::unique_ptr<RenderFramebuffer> scene_fb;

  std::unordered_map<uint32_t, HostShader> shaders;            // guest shader object
  std::unordered_map<uint32_t, uint32_t> created_blobs;        // object -> container (boot shaders)
  // Shaders a level registered in place (warm_registered_shaders): object ->
  // vertex?, the hash its bytes had last frame and the frame it was registered.
  struct WarmEntry { bool vertex; uint64_t last_hash; uint64_t frame; };
  std::unordered_map<uint32_t, WarmEntry> warm;
  uint32_t warm_requested = 0;
  std::unordered_map<uint64_t, std::unique_ptr<RenderPipeline>> pipelines;
  std::unordered_map<uint32_t, ResolvedTexture> resolved;      // guest texture -> host copy
  // Resolve destinations by their memory (fetch constant base address): another
  // texture object made over the same memory samples the resolved picture too.
  // In hung mode nothing writes resolves to guest memory, so decoding such a
  // texture from memory gave black (the Perfect Menu's blurred background).
  std::unordered_map<uint32_t, uint32_t> resolved_base;      // base address -> guest texture in `resolved`
  std::unordered_map<uint64_t, ResolvedTexture> textures_by_fetch;  // fetch constant hash -> upload
  // N64 textures (pd_n64_textures.h): Textures.raw id -> the N64 picture's upload
  // (`content` = the colour lookup's version it was made with).
  std::unordered_map<uint32_t, ResolvedTexture> classic;
  // Texture packs (pd_texture_packs.h): pack_key (id, folder, base) -> the pack picture's
  // upload (its `job` while the worker decodes it); the chosen pack's index as
  // of this frame.
  std::unordered_map<uint32_t, ResolvedTexture> pack;
  std::shared_ptr<const pd::texpack::Index> pack_index;
  // The look as of this frame (pd_texture_packs.h CurrentLook): N64 pictures drawn (the
  // N64 look wanted and the ROM loaded), and pack_hold: the N64 look wanted but the ROM
  // not loaded yet, so no pack pictures (they'd go over the remastered look meanwhile).
  bool n64_on = false, pack_hold = false;
  // A pack being prepared (pd_texture_packs.h RequestPrepare, HANDOVER 4do): its pictures
  // for the textures drawn meanwhile, decoded and uploaded into pack_next while the old
  // look is drawn; taken over as `pack` in the frame the app sets that look.
  std::unordered_map<uint32_t, ResolvedTexture> pack_next;
  pd::texpack::Prepare prep;
  uint32_t prep_serial = 0;   // the request taken (a new serial starts again)
  bool prep_done = false;
  uint32_t prep_frames = 0, prep_new = 0;  // frames since asked; pictures started in this frame's draws
  double prep_t0 = 0;
  // The other Texture Pack slot kept ready (pd_texture_packs.h Standby, HANDOVER 4dp): as of
  // this frame; its pack's pictures for the textures drawn in pack_alt (alt_index: whose they
  // are), or in pack / pack_next when it is the pack shown or being prepared (sb_map). Its
  // base pictures (N64 ones in `classic`, remastered ones in textures_by_fetch) made too.
  pd::texpack::Standby sb;
  bool sb_active = false;  // valid and not the look shown
  std::unordered_map<uint32_t, ResolvedTexture> pack_alt;
  std::shared_ptr<const pd::texpack::Index> alt_index;
  uint32_t sb_frames = 0, sb_new = 0, sb_new_last = 0;  // frames since it changed; pictures started
  uint32_t sb_classic_left = 0;                          // N64 pictures it may still make this frame
  uint32_t sb_marked = 0;                                // the serial last marked ready (0: none)
  uint32_t sb_logged = 0;                                // the serial whose readiness was logged
  std::vector<uint64_t> sb_base_pending;                 // remastered textures started for it
  std::unordered_set<uint32_t> sb_seen;                  // textures touched this frame
  // Pack pictures uploaded this frame, and per frame slot (the frame being finished on the
  // GPU): for the trace after a pack is asked for or shown (each frame's GPU time and
  // uploads, 120 frames; pd_texture_pack_trace).
  uint32_t pack_commit_n = 0;
  uint64_t slot_pack_bytes[3] = {};
  uint32_t slot_pack_n[3] = {};
  uint32_t pack_trace = 0;
  // Pack pictures held back at a stage's start or a cutscene's cut (HANDOVER 4dv): while
  // the window is open, a frame drawing a shown pack's texture whose picture isn't ready
  // yet isn't shown (the last frame stays on screen), so the pictures appear all at once
  // instead of popping in one by one. pack_waiting / pack_started: this frame's count.
  uint32_t pack_waiting = 0, pack_started = 0;
  double hold_open_until = 0;  // the window (stage start / cutscene) is open until then
  double hold_since = 0;       // frames held since then (0: none held)
  uint32_t hold_frames = 0;
  bool was_cutscene = false;
  bool stage_window = false;  // a new stage's first frames: any picture not ready holds
  uint32_t textures_stage = 0;  // the stage textures_by_fetch was filled in (begin_frame)
  std::vector<std::unique_ptr<RenderSampler>> sampler_objects;
  std::unordered_map<uint64_t, uint32_t> sampler_slots;        // filter/clamp/mip key -> sampler slot
  // Decoded vertex data kept on the GPU between frames (see cached_vertices).
  struct VertexCacheEntry {
    GpuAlloc buffer;
    uint64_t capacity = 0, content = 0, last_frame = 0;
    uint32_t misses = 0;  // content changes seen: past a few, decoded into the ring every time
    // (frame interpolation) Its content's decoded vertices, kept with it: a draw that hits the cache has
    // nothing decoded to blend from (InterpDraw::verts), and when no copy reached it from the last frame -
    // a frame that made no in-between pictures (late, a hitch) passes none on - its room stayed where the
    // newer frame has it in the next turn's first in-between picture, a step off the doors and props
    // around it (issue #36 tests, 2026-12-20). Empty when not kept. Shared: a draw that hits the cache
    // takes a reference (InterpDraw::kept), copied only if the pairing needs it (the review, 2026-12-20).
    std::shared_ptr<const std::vector<uint8_t>> interp_verts;
    uint32_t interp_stride = 0, interp_vpos = 0;
  };
  std::unordered_map<uint64_t, VertexCacheEntry> vertex_cache;
  // Converted 32-bit index lists of indexed draws, the same way (index fetch from
  // the upload heap, i.e. system memory, made Dam's big draws slow on the GPU).
  struct IndexCacheEntry {
    GpuAlloc buffer;
    uint64_t capacity = 0, content = 0, last_frame = 0;
    uint32_t misses = 0, count = 0, vcount = 0;
    int64_t lo = 0;
    RenderPrimitiveTopology topo = RenderPrimitiveTopology::TRIANGLE_LIST;
  };
  std::unordered_map<uint64_t, IndexCacheEntry> index_cache;
  uint32_t vcache_hits = 0, vcache_misses = 0, last_vcache_hits = 0, last_vcache_misses = 0;
  uint32_t next_slot = 1;

  bool failed = false;
  bool recording = false;
  bool layout_bound = false;  // root signature + descriptor tables set on the current list
  uint64_t frames = 0;
  uint32_t draws = 0, skipped = 0;
  uint32_t skip_reason[8] = {};  // shader, decl, prim, range, stream, pipeline, upload
  // Creation work on the game thread this frame (and the last presented one).
  double pipe_ms = 0, tex_ms = 0, last_pipe_ms = 0, last_tex_ms = 0;
  double sect[5] = {}, last_sect[5] = {};
  double present_ms[4] = {};  // last present: acquire, submit, present, fence wait
  double tex_decode_ms = 0, tex_mip_ms = 0, last_tex_decode_ms = 0, last_tex_mip_ms = 0;
  double vdecode_ms = 0, last_vdecode_ms = 0;
  double flush_ms = 0, alloc_ms = 0, hash_ms = 0, last_flush_ms = 0, last_alloc_ms = 0, last_hash_ms = 0;
  uint32_t flushes = 0, last_flushes = 0;  // draw path: parse, indices, decode, state+submit, total
  uint32_t pipe_n = 0, tex_n = 0, last_pipe_n = 0, last_tex_n = 0;
  uint32_t tex_requests = 0;  // new textures asked for this frame (many = a level load)
  uint64_t pack_commit_bytes = 0;  // texture pack pictures uploaded this frame (pack_slot's budget)
  // Present pacing and its statistics.
  double pace_period = 1000.0 / 60.0, pace_next = 0, pace_last_arrival = 0, pace_waited_ms = 0;
  double pace_last_present = 0, pace_wait_sum = 0;
  std::vector<double> present_intervals;
  uint32_t last_counter = 0, double_steps = 0;
};

Native g;

// --- Frame interpolation (pd_frame_smoothing; pd-fps-wt FPS-NOTES.md, approach B) ----------
//
// The game keeps stepping 60 times a second. Every command of a frame's list is recorded as it
// is made (RecList forwards it to the real list and keeps a copy), and with it, per draw, the
// vertex shader constants it was given: the projection (c2-c5; for the rooms the camera is in
// it too) and the model matrices (3x4, c6 up), as Perfect Dark's shaders take them. Once the
// next frame is done, its recording is replayed into a second list with each draw's constants
// blended towards the same draw of the frame before (paired by shaders, primitive, count and
// first texture, in order), and that picture is shown half a frame before the real one. Draws
// with no partner (new objects, the HUD's per-frame vertices) are drawn as the newer frame has
// them; a draw whose matrices jumped (a cut, a respawn) is not blended; a frame where most did
// is shown as it is. Pixels only: gameplay, input and network play don't change.
struct RecList final : RenderCommandList {
  RenderCommandList* real = nullptr;
  bool rec = false;   // keep copies of the commands (frame smoothing on)
  bool bad = false;   // this frame can't be replayed (submitted part-way: flush_mid_frame)
  std::vector<std::function<void(RenderCommandList*)>> ops;

  template <class F> void keep(F&& f) { if (rec) ops.emplace_back(std::forward<F>(f)); }

  void begin() override { real->begin(); ops.clear(); bad = false; }
  void end() override { real->end(); }
  void barriers(RenderBarrierStages s, const RenderBufferBarrier* b, uint32_t nb, const RenderTextureBarrier* t,
                uint32_t nt) override {
    real->barriers(s, b, nb, t, nt);
    if (!rec) return;
    std::vector<RenderBufferBarrier> bb(b, b + nb);
    std::vector<RenderTextureBarrier> tb(t, t + nt);
    ops.emplace_back([s, bb = std::move(bb), tb = std::move(tb)](RenderCommandList* l) {
      l->barriers(s, bb.data(), uint32_t(bb.size()), tb.data(), uint32_t(tb.size()));
    });
  }
  void dispatch(uint32_t x, uint32_t y, uint32_t z) override {
    real->dispatch(x, y, z);
    keep([=](RenderCommandList* l) { l->dispatch(x, y, z); });
  }
  void traceRays(uint32_t w, uint32_t h, uint32_t d, RenderBufferReference t, const RenderShaderBindingGroupsInfo& i) override {
    real->traceRays(w, h, d, t, i);
    bad = true;
  }
  void drawInstanced(uint32_t a, uint32_t b, uint32_t c, uint32_t d) override {
    real->drawInstanced(a, b, c, d);
    keep([=](RenderCommandList* l) { l->drawInstanced(a, b, c, d); });
  }
  void drawIndexedInstanced(uint32_t a, uint32_t b, uint32_t c, int32_t d, uint32_t e) override {
    real->drawIndexedInstanced(a, b, c, d, e);
    keep([=](RenderCommandList* l) { l->drawIndexedInstanced(a, b, c, d, e); });
  }
  void setPipeline(const RenderPipeline* p) override {
    real->setPipeline(p);
    keep([=](RenderCommandList* l) { l->setPipeline(p); });
  }
  void setComputePipelineLayout(const RenderPipelineLayout* p) override {
    real->setComputePipelineLayout(p);
    keep([=](RenderCommandList* l) { l->setComputePipelineLayout(p); });
  }
  void setComputePushConstants(uint32_t r, const void* data, uint32_t off, uint32_t size) override {
    real->setComputePushConstants(r, data, off, size);
    if (!rec) return;
    std::vector<uint8_t> v(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
    ops.emplace_back([=, v = std::move(v)](RenderCommandList* l) { l->setComputePushConstants(r, v.data(), off, size); });
  }
  void setComputeDescriptorSet(RenderDescriptorSet* s, uint32_t i) override {
    real->setComputeDescriptorSet(s, i);
    keep([=](RenderCommandList* l) { l->setComputeDescriptorSet(s, i); });
  }
  void setGraphicsPipelineLayout(const RenderPipelineLayout* p) override {
    real->setGraphicsPipelineLayout(p);
    keep([=](RenderCommandList* l) { l->setGraphicsPipelineLayout(p); });
  }
  void setGraphicsPushConstants(uint32_t r, const void* data, uint32_t off, uint32_t size) override;  // below (Vulkan: a draw's constants)
  void setGraphicsPushConstantsKept(uint32_t r, const void* data, uint32_t off, uint32_t size) {
    if (!rec) return;
    std::vector<uint8_t> v(static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
    ops.emplace_back([=, v = std::move(v)](RenderCommandList* l) { l->setGraphicsPushConstants(r, v.data(), off, size); });
  }
  void setGraphicsDescriptorSet(RenderDescriptorSet* s, uint32_t i) override {
    real->setGraphicsDescriptorSet(s, i);
    keep([=](RenderCommandList* l) { l->setGraphicsDescriptorSet(s, i); });
  }
  void setGraphicsRootDescriptor(RenderBufferReference ref, uint32_t i) override;  // below (a draw's constants)
  void setRaytracingPipelineLayout(const RenderPipelineLayout* p) override { real->setRaytracingPipelineLayout(p); bad = true; }
  void setRaytracingPushConstants(uint32_t r, const void* d, uint32_t o, uint32_t s) override {
    real->setRaytracingPushConstants(r, d, o, s);
    bad = true;
  }
  void setRaytracingDescriptorSet(RenderDescriptorSet* s, uint32_t i) override { real->setRaytracingDescriptorSet(s, i); bad = true; }
  void setIndexBuffer(const RenderIndexBufferView* v) override {
    real->setIndexBuffer(v);
    if (!rec) return;
    const bool has = v != nullptr;
    const RenderIndexBufferView copy = has ? *v : RenderIndexBufferView();
    ops.emplace_back([=](RenderCommandList* l) { l->setIndexBuffer(has ? &copy : nullptr); });
  }
  void setVertexBuffers(uint32_t start, const RenderVertexBufferView* v, uint32_t n, const RenderInputSlot* s) override {
    real->setVertexBuffers(start, v, n, s);
    if (!rec) return;
    std::vector<RenderVertexBufferView> vv(v, v + n);
    std::vector<RenderInputSlot> ss;
    if (s) ss.assign(s, s + n);
    ops.emplace_back([=, vv = std::move(vv), ss = std::move(ss)](RenderCommandList* l) {
      l->setVertexBuffers(start, vv.data(), n, ss.empty() ? nullptr : ss.data());
    });
  }
  void setViewports(const RenderViewport* v, uint32_t n) override {
    real->setViewports(v, n);
    if (!rec) return;
    std::vector<RenderViewport> vv(v, v + n);
    ops.emplace_back([vv = std::move(vv)](RenderCommandList* l) { l->setViewports(vv.data(), uint32_t(vv.size())); });
  }
  void setScissors(const RenderRect* r, uint32_t n) override {
    real->setScissors(r, n);
    if (!rec) return;
    std::vector<RenderRect> rr(r, r + n);
    if (g_scissor_from_game) g_scissor_op = uint32_t(ops.size());  // (the draw's record: interp_replay may widen it)
    ops.emplace_back([rr = std::move(rr)](RenderCommandList* l) { l->setScissors(rr.data(), uint32_t(rr.size())); });
  }
  void setFramebuffer(const RenderFramebuffer* f) override {
    real->setFramebuffer(f);
    keep([=](RenderCommandList* l) { l->setFramebuffer(f); });
  }
  void setDepthBias(float a, float b, float c) override {
    real->setDepthBias(a, b, c);
    keep([=](RenderCommandList* l) { l->setDepthBias(a, b, c); });
  }
  void clearColor(uint32_t i, RenderColor c, const RenderRect* r, uint32_t n) override {
    real->clearColor(i, c, r, n);
    if (!rec) return;
    std::vector<RenderRect> rr(r, r + n);
    ops.emplace_back([=, rr = std::move(rr)](RenderCommandList* l) {
      const bool holes = g_interp_replaying && REXCVAR_GET(gpu_native_interp_debug_holes);
      l->clearColor(i, holes ? RenderColor(1.0f, 0.0f, 1.0f, 1.0f) : c, rr.empty() ? nullptr : rr.data(),
                    uint32_t(rr.size()));
    });
  }
  void clearDepthStencil(bool d, bool s, float dv, uint32_t sv, const RenderRect* r, uint32_t n) override {
    real->clearDepthStencil(d, s, dv, sv, r, n);
    if (!rec) return;
    std::vector<RenderRect> rr(r, r + n);
    ops.emplace_back([=, rr = std::move(rr)](RenderCommandList* l) {
      l->clearDepthStencil(d, s, dv, sv, rr.empty() ? nullptr : rr.data(), uint32_t(rr.size()));
    });
  }
  void copyBufferRegion(RenderBufferReference d, RenderBufferReference s, uint64_t n) override {
    real->copyBufferRegion(d, s, n);
    keep([=](RenderCommandList* l) { l->copyBufferRegion(d, s, n); });
  }
  void copyTextureRegion(const RenderTextureCopyLocation& d, const RenderTextureCopyLocation& s, uint32_t x, uint32_t y,
                         uint32_t z, const RenderBox* box) override {
    real->copyTextureRegion(d, s, x, y, z, box);
    if (!rec) return;
    const bool has = box != nullptr;
    const RenderBox b = has ? *box : RenderBox();
    ops.emplace_back([=](RenderCommandList* l) { l->copyTextureRegion(d, s, x, y, z, has ? &b : nullptr); });
  }
  void copyBuffer(const RenderBuffer* d, const RenderBuffer* s) override {
    real->copyBuffer(d, s);
    keep([=](RenderCommandList* l) { l->copyBuffer(d, s); });
  }
  void copyTexture(const RenderTexture* d, const RenderTexture* s) override {
    real->copyTexture(d, s);
    keep([=](RenderCommandList* l) { l->copyTexture(d, s); });
  }
  void resolveTexture(const RenderTexture* d, const RenderTexture* s) override {
    real->resolveTexture(d, s);
    keep([=](RenderCommandList* l) { l->resolveTexture(d, s); });
  }
  void resolveTextureRegion(const RenderTexture* d, uint32_t x, uint32_t y, const RenderTexture* s, const RenderRect* r,
                            RenderResolveMode m) override {
    real->resolveTextureRegion(d, x, y, s, r, m);
    if (!rec) return;
    const bool has = r != nullptr;
    const RenderRect rr = has ? *r : RenderRect();
    ops.emplace_back([=](RenderCommandList* l) { l->resolveTextureRegion(d, x, y, s, has ? &rr : nullptr, m); });
  }
  void buildBottomLevelAS(const RenderAccelerationStructure* a, RenderBufferReference b,
                          const RenderBottomLevelASBuildInfo& i) override { real->buildBottomLevelAS(a, b, i); bad = true; }
  void buildTopLevelAS(const RenderAccelerationStructure* a, RenderBufferReference b, RenderBufferReference c,
                       const RenderTopLevelASBuildInfo& i) override { real->buildTopLevelAS(a, b, c, i); bad = true; }
  void discardTexture(const RenderTexture* t) override {
    real->discardTexture(t);
    keep([=](RenderCommandList* l) { l->discardTexture(t); });
  }
  // Queries and timestamps belong to the real frame only.
  void resetQueryPool(const RenderQueryPool* p, uint32_t f, uint32_t n) override { real->resetQueryPool(p, f, n); }
  void writeTimestamp(const RenderQueryPool* p, uint32_t i) override { real->writeTimestamp(p, i); }
};
RecList g_rec;

// The API's own list under the recorder (raw D3D12 / Vulkan calls go to it).
inline RenderCommandList* real_cmd() { return g.cmd == &g_rec ? g_rec.real : g.cmd; }

// One draw of a recorded frame, for pairing and blending (set_common_state).
struct InterpDraw {
  uint64_t vs = 0, ps = 0;
  uint32_t prim = 0, count = 0, tex0 = 0;
  uint32_t vp = 0;            // the guest viewport's place and size, hashed: split-screen views pair only with their own
  float vp_area = 1.0f;       // its share of the screen (split-screen views: a half or a quarter)
  bool up = false;
  uint32_t op = 0;            // index in g_rec.ops of its vertex-constant root descriptor
  uint32_t bytes = 0;         // the constant block's size (what the shader reads)
  std::vector<float> c;       // the block, little-endian floats as uploaded
  uint64_t push[3] = {};      // Vulkan: the draw's push constants (vertex, pixel, shared constant addresses)
  // Its shared constants (set_common_state's 128 words) when it has user clip planes (c19.z set: a
  // door cut at its wall, issue #25), else empty; sh_op: its shared root descriptor in g_rec.ops (D3D12).
  // The in-between pictures blend the planes with the draw (issue #36, gpu_native_interp_clip_planes).
  std::vector<uint32_t> shc;
  uint32_t sh_op = UINT32_MAX;
  uint64_t vdata = 0;         // its vertices' content hash (0: UP or rectangles)
  uint64_t regs[4] = {~0ull, ~0ull, ~0ull, ~0ull};  // the float registers its vertex shader declares (HostShader::regs)
  MatArrays arrays;                                  // its vertex shader's arrays of matrices (HostShader::arrays)
  // (pairing) the registers of matrices that jumped in an array (each judged on its own: an earlier
  // model's leftovers past what this one fills): the replay leaves them as the newer frame has them.
  uint64_t newer[4] = {};
  uint32_t newer_n = 0;  // (pairing) such matrices
  // Its vertices as decoded, when they were decoded this frame: data that keeps changing. PD draws
  // its rooms, sky and most props with positions the CPU has already transformed (on screen, no
  // matrix in the constants), so blending the constants can't move them: their positions are
  // blended instead (interp_vertex_change, interp_replay). Empty when the vertices were cached
  // (unchanged) or have no float position.
  std::vector<uint8_t> verts;
  // The vertex cache's copy of them when they were cached (gpu_native_interp_keep_verts): copied into verts
  // by the pairing only when the last frame's partner can't pass its copy on.
  std::shared_ptr<const std::vector<uint8_t>> kept;
  uint32_t vstride = 0, vpos = 0, vpos_n = 0;  // bytes a vertex, the position's offset in it, its floats (3-4)
  // The sky (UP draws, gpu_native_interp_up_sky): every float of its vertices blends, bit n = the
  // vertex's dword n (positions and texture coordinates: the clouds move by theirs); 0 = the position only.
  uint32_t vfmask = 0;
  uint32_t vb_op = UINT32_MAX;  // index in g_rec.ops of its setVertexBuffers
  bool vblend = false;          // (pairing) its positions are blended with its partner's
  // Its scissor as the game set it (the window scissor: the box of the doorway a room is seen through)
  // and where that is in g_rec.ops; sc_both (pairing): the box around its own and its partner's, for
  // the in-between pictures (gpu_native_interp_room_boxes).
  RenderRect sc, sc_both;
  uint32_t sc_op = UINT32_MAX;
  bool sc_widen = false;
  bool vest = false;  // (pairing) no partner: its last-frame places come from the camera's turn (interp_fit_view)
  float vmoved = 0;   // (pairing) how far its vertices moved from its partner's, over their size (0: not, or no partner)
  // How its first kMatchFloats constants changed since its partner (interp_pair_frame): the next
  // frame's nearest-pairs test moves it on by that much first (interp_distance; GoldenEye's lesson 4).
  static constexpr uint32_t kMatchFloats = 36;
  float v[kMatchFloats];
  uint32_t vn = 0;              // floats of v set (0: unknown - no partner, or it jumped)
  bool declares(uint32_t r) const { return r < 256 && ((regs[r >> 6] >> (r & 63)) & 1); }
};
struct Interp {
  bool on = false;                     // this frame is being recorded for it (pd_frame_rate above 60)
  bool ready = false, failed = false;  // its lists, buffers and extra shared frames made (on first use)
  std::vector<InterpDraw> cur, prev;   // this frame's draws, the last frame's
  bool prev_ok = false;
  InterpDraw next;                     // filled by native_draw for the draw being set up
  bool next_pending = false;
  // This frame's copies of vertices by content: a later draw of the same vertices (a second pass, a
  // vertex-cache hit, nothing decoded) takes the copy - the cur draw that has it.
  std::unordered_map<uint64_t, uint32_t> vsrc;
  static constexpr uint32_t kSubMax = 8;  // in-between pictures per game frame (gpu_native_interp_max_pictures)
  uint32_t subs = 1;                      // in-between pictures a frame at most (interp_mode)
  // How a frame's pictures are timed (interp_mode, from Frame Rate; GoldenEye's design, FPS-NOTES 15):
  // - kEven: n pictures a game frame, evenly spaced, the real one last (120 = 2, 180 = 3, 240 = 4 with
  //   V-Sync off or a faster screen; Unlimited with V-Sync off: as many as fit). The real frame is
  //   shown (n - 1) / n of a frame plus the lead after its moment.
  // - kSnapped: the same on the screen's refreshes (V-Sync on, a 120/180/240 Hz screen at its rate).
  // - kMapped: pictures on a fixed grid of times (1 / rate, or the screen's refreshes with V-Sync on),
  //   each showing the game as it was a fixed time earlier (one frame plus the lead): 90, 144, 165, a
  //   100 Hz screen. Even motion at any rate, a frame's time more latency than kEven.
  enum Mode : uint8_t { kEven, kSnapped, kMapped };
  Mode mode = kEven;
  uint32_t frame_n = 2;        // kEven / kSnapped: pictures a frame
  double step_ms = 0;          // kSnapped / kMapped: the grid's spacing
  double grid_anchor = 0;      // ... and a time on it
  bool vblank_grid = false;    // the grid is the screen's refreshes (VblankClock)
  double window_end = 0;       // the last frame's window end (its last picture's time)
  double last_moment = 0;      // the last frame's moment
  double last_scheduled = 0;   // the latest picture time queued
  double lead_ms = 3.0;        // from a frame's moment to its first picture (learned: CPU + GPU work)
  uint64_t late_seen = 0;      // the present thread's GPU-late count at the window's start
  uint64_t lead_shown0 = 0;    // pictures shown at the window's start
  uint32_t lead_ok = 0;        // windows in a row without a late picture (the lead shrinks after 2)
  double target_hz = 60;       // what Frame Rate asks for now (logged)
  uint32_t unlimited_n = 2;    // Unlimited (V-Sync off): pictures a frame now, adapted to the PC
  uint32_t adapt_frames = 0, adapt_bad = 0, adapt_good = 0;
  // GPU time of the real frame and of each in-between picture (D3D12 timestamps), smoothed.
  std::unique_ptr<RenderQueryPool> gpu_times;  // per slot and picture: start, end
  double replay_gpu_ms = 1.0, real_gpu_ms = 1.0;
  uint32_t timed[kFrames] = {};  // pictures timed in that slot's last use
  // This frame's pictures (present_frame): time, blend amount (1 = the real frame), shared frame.
  // (repeat: the frame's real picture again, after its first showing; not counted by Show FPS)
  struct Picture { double at; float alpha; uint32_t k; bool real; uint32_t sub = 0; bool repeat = false; };
  // Statistics for the Frame Rate line (every 600 frames).
  uint64_t pics_made = 0, pics_skipped_late = 0, pics_trimmed = 0;
  double latency_sum = 0;
  uint64_t match_order = 0, match_nearest = 0;  // same-count key groups paired in draw order / by nearest
  uint64_t paused = 0;                          // frames held because the game was paused (nothing moves)
  std::unique_ptr<RenderCommandList> lists[kFrames][kSubMax];
  std::unique_ptr<RenderCommandFence> fences[kFrames][kSubMax];
  bool pending[kFrames][kSubMax] = {};
  std::vector<std::pair<uint32_t, uint32_t>> pairs;  // this frame's draw -> the last frame's, to blend
  std::unique_ptr<RenderBuffer> consts;  // blended constant blocks, kFrames x kSubMax parts (upload heap)
  uint8_t* consts_ptr = nullptr;
  std::unique_ptr<RenderBuffer> verts;   // blended vertices (InterpDraw::verts), the same parts (upload heap)
  uint8_t* verts_ptr = nullptr;
  uint64_t last_cut = UINT64_MAX - 1;  // g.frames at the last cut
  double last_frame_ms = 0, frame_interval_ms = 0;  // when the last frame was presented, and the interval
  uint64_t held = 0;                   // frames without blended pictures because the game was loading or late
  uint64_t busy = 0;                   // ... because the GPU hadn't finished the last frame's pictures yet
  uint64_t split = 0;                  // ... because the frame was split-screen (two or more views)
  uint64_t overflow = 0;               // pictures whose blended constants didn't all fit kInterpConsts
  uint64_t feedback_frame = 0;         // the last frame whose draws sampled an earlier frame's resolve
  uint64_t feedback = 0;               // frames that did (statistics)
  // Colour resolves the real frame wrote: kept in a copy before the in-between frames' replays and
  // put back after each, so the real picture is the last write (the next frame may read it: the
  // front end's trails sample the last frame's picture at its first draw).
  // Each copy's previous one is kept too (prev: the last frame's real picture, when it was saved the
  // frame before): a texture this frame reads from an earlier frame (fed: the IR scanner's and night
  // vision's blur, a cut-scene's, the front end's trails - the last frame's picture over this one) gets
  // it back before each replay, so the replay starts from what the real frame read. Until 2026-12-20
  // the replays read this frame's own finished picture there: the IR scanner's 25% overlay ran a frame
  // and a half ahead in the in-between pictures (gpu_native_interp_last_picture).
  struct Written { RenderTexture* tex; uint32_t w, h; };
  struct Saved {
    RenderTexture* tex;
    std::unique_ptr<RenderTexture> copy, prev;
    uint32_t w, h;
    uint64_t frame = UINT64_MAX;  // the frame copy was saved in
    bool prev_ok = false;         // prev is the last frame's
  };
  std::vector<Written> written;  // this frame's
  std::vector<Saved> saved;      // their copies (kept, by texture and size)
  std::vector<RenderTexture*> fed;  // this frame's textures sampled as an earlier frame resolved them
  double pair_ms = 0;                  // the last frame's pairing (CPU, game thread): counted in the budget
  double pair_sum = 0;                 // (and its total, for the 600-frame line)
  RenderCommandFence* last_fence = nullptr;  // the last frame's last submission (real or blended)
  // The game thread's own budget: its work for a frame (from the last present's end to Swap) plus the
  // in-between frames' replays (CPU, measured per picture) must leave room before the next vblank.
  double swap_arrive_ms = 0, present_end_ms = 0, work_ms = 0, per_sub_ms = 1.0;
  // ... and its running average (the game thread's usual work), and whether this frame came a little
  // late (20 ms to 2.5 frames after the last: interp_hold).
  double work_avg_ms = 0;
  bool late = false;
  uint64_t trimmed = 0;                // frames whose pictures were trimmed to stay within it
  double vblank_ms = 0;                // when Swap's vblank came: the frame's moment (a steady 60 Hz)
  // Statistics (every 600 frames).
  uint64_t frames = 0, shown = 0, cuts = 0, bad = 0, draws = 0, paired = 0, blended = 0, jumped = 0;
  uint64_t vblended = 0, vstuck = 0;   // pairs whose vertices were blended, and new ones that couldn't be
  uint64_t voverflow = 0;              // pictures whose blended vertices didn't all fit kInterpVerts
  uint64_t vswapped = 0, vno_op = 0;   // draws replayed with blended vertices; vblend draws without a vertex-buffer op
  uint64_t sc_widened = 0;             // draws whose room box the in-between pictures widen to both frames' (room_boxes)
  uint32_t sc_widened_frame = 0;       // (this frame's paired ones)
  uint64_t in_place = 0;               // pairs drawn as the newer frame has them: another's texture taken in place
  uint64_t newer_mats = 0, newer_mat_n = 0;  // blended pairs with matrices of an array left as the newer has them, the matrices
  uint64_t carried = 0;                      // such matrices carried with their model's first in a picture
  uint64_t clip_blended = 0;           // draws replayed with blended user clip planes (doors)
  // The camera's turn this frame (interp_fit_view): a position's x y w now ~ view_h x the last frame's;
  // view_inv its inverse; depth follows w by view_dz (z ~ view_dz w + c). view_ok: fitted well enough to
  // place the draws without a partner (vest).
  double view_h[9] = {}, view_inv[9] = {}, view_dz = 0;
  bool view_ok = false;
  uint64_t view_fits = 0, view_placed = 0;  // frames fitted, draws placed by it (the 600-frame line)
  bool dump_replay = false;            // (debug 2: the next replay logs its first blended vertices)
  double replay_ms = 0;
} g_interp;
constexpr uint64_t kInterpConsts = 4ull << 20;  // per frame slot and in-between picture (the most used is logged)
constexpr uint64_t kInterpVerts = 2ull << 20;   // the same, for blended vertices (Defection: ~0.2 MB a frame)
// In-between pictures a frame the buffers have parts for: Direct3D 12 kSubMax; Vulkan 5 (4 pictures a
// frame at most, its hand-off has 12 shared frames; mapped timing makes one more).
uint32_t interp_parts();
uint64_t g_interp_consts_most = 0, g_interp_verts_most = 0;

void present_to_presenter(uint32_t k);
// What the next picture handed to the presenter is (gpu_native_test_burst): its game frame, -1 real or
// the in-between picture's index, its blend. Set just before present_to_presenter, on its thread.
struct BurstTag { uint64_t frame = 0; int32_t sub = -1; float alpha = 1; double at = 0; };
BurstTag g_burst_tag;
void precise_wait_until(double target_ms);
double now_ms();
// Pictures that went to the screen (with Frame Rate above 60, more than the game's frames), and of
// those the different ones (Show FPS): a frame without in-between pictures is presented again on its
// window's other times (gpu_native_interp_keep_cadence), and those repeats show nothing new. At 60
// every frame counts once, as before (present_frame).
std::atomic<uint64_t> g_pictures{0};
std::atomic<uint64_t> g_pictures_new{0};
void note_picture(bool repeat = false) {
  g_pictures.fetch_add(1, std::memory_order_relaxed);
  if (!repeat) g_pictures_new.fetch_add(1, std::memory_order_relaxed);
}

// Presents at set moments on a thread of its own while Frame Rate is above 60 (all of them:
// present_to_presenter is not called from two threads): the game thread queues a frame's pictures
// with their times and goes on. (PD's presenter shows each frame refreshed at once: no pacing of its
// own to turn off, unlike GoldenEye's.)
struct PresentQueue {
  struct Item { double at; uint32_t k; bool repeat = false; uint64_t frame = 0; int32_t sub = -1; float alpha = 1; };
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<Item> items;
  bool started = false;  // (from then on every present goes through the thread)
  // Present spacing, logged every 1200 presents.
  double last = 0, sum = 0, sum2 = 0, lo = 1e9, hi = 0, late_sum = 0, late_hi = 0;
  uint32_t n = 0;
  // Shared frames queued or being presented (never written while so), whether the front item is
  // being presented, and pictures dropped (the thread fell behind: a later one was due already, or
  // the game thread needed its shared frame).
  int in_use[Native::Out::kOutMax] = {};
  bool busy = false;
  uint64_t dropped = 0;
  bool active = false;  // pictures go through it now (game thread only; Frame Rate on, or its last ones queued)
  // Pictures whose GPU work wasn't finished when their time came (Frame Rate's lead learns from it).
  std::atomic<uint64_t> gpu_late{0};
  uint64_t gpu_late_logged = 0;
} g_pq;
void present_thread_main() {
  SetThreadDescription(GetCurrentThread(), L"PD Plume presents");
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
  for (;;) {
    PresentQueue::Item it;
    {
      std::unique_lock<std::mutex> lock(g_pq.mutex);
      g_pq.cv.wait(lock, [] { return !g_pq.items.empty(); });
      it = g_pq.items.front();
      g_pq.busy = true;
    }
    precise_wait_until(it.at);
    const double t = now_ms();
    bool skip = false;
    {
      std::lock_guard<std::mutex> lock(g_pq.mutex);
      // Behind (the presenter or the system held this thread up): the next picture is due already,
      // so this one would only be on screen for a moment - shown is the newer one.
      if (g_pq.items.size() > 1 && g_pq.items[1].at <= t) skip = true;
      if (const double gap = REXCVAR_GET(gpu_native_interp_show_gap); gap > 0 && g_pq.last > 0 && t - g_pq.last < gap)
        skip = skip || g_pq.items.size() > 1;
    }
    if (!skip) {
#if PD_NATIVE_D3D12
      if (g.out.ready && g.out.ready->GetCompletedValue() < g.out.tex_ready[it.k])
        g_pq.gpu_late.fetch_add(1, std::memory_order_relaxed);
#endif
      g_burst_tag = {it.frame, it.sub, it.alpha, t};
      present_to_presenter(it.k);
      note_picture(it.repeat);
    }
    {
      std::lock_guard<std::mutex> lock(g_pq.mutex);
      g_pq.items.pop_front();
      --g_pq.in_use[it.k];
      g_pq.busy = false;
      if (skip) {
        ++g_pq.dropped;
      } else if (g_pq.last > 0 && t - g_pq.last < 100.0) {
        const double iv = t - g_pq.last, late = it.at > 0 ? std::max(0.0, t - it.at) : 0.0;
        g_pq.sum += iv;
        g_pq.sum2 += iv * iv;
        g_pq.lo = std::min(g_pq.lo, iv);
        g_pq.hi = std::max(g_pq.hi, iv);
        g_pq.late_sum += late;
        g_pq.late_hi = std::max(g_pq.late_hi, late);
        if (++g_pq.n == 1200) {
          const double mean = g_pq.sum / g_pq.n;
          const uint64_t gl = g_pq.gpu_late.load(std::memory_order_relaxed);
          REXKRNL_INFO("PDNATIVE presents: {} spaced {:.2f} ms on average (sd {:.2f}, {:.2f}-{:.2f}) = {:.1f} a second; "
                       "{:.2f} ms after their moment on average, {:.2f} at most; {} dropped (behind), {} GPU work not "
                       "done at their moment",
                       g_pq.n, mean, std::sqrt(std::max(0.0, g_pq.sum2 / g_pq.n - mean * mean)), g_pq.lo, g_pq.hi,
                       mean > 0 ? 1000.0 / mean : 0.0, g_pq.late_sum / g_pq.n, g_pq.late_hi, g_pq.dropped,
                       gl - g_pq.gpu_late_logged);
          g_pq.gpu_late_logged = gl;
          g_pq.sum = g_pq.sum2 = g_pq.late_sum = g_pq.late_hi = g_pq.hi = 0;
          g_pq.lo = 1e9;
          g_pq.n = 0;
          g_pq.dropped = 0;
        }
      }
      if (!skip) g_pq.last = t;
    }
    g_pq.cv.notify_all();
  }
}
void present_at(double at, uint32_t k, bool repeat = false, uint64_t frame = 0, int32_t sub = -1, float alpha = 1) {
  {
    std::lock_guard<std::mutex> lock(g_pq.mutex);
    if (!g_pq.started) {
      g_pq.started = true;
      std::thread(present_thread_main).detach();
    }
    g_pq.items.push_back({at, k, repeat, frame, sub, alpha});
    ++g_pq.in_use[k];
  }
  g_pq.cv.notify_all();
}
// A shared frame no queued or showing picture uses, from start on and not in `taken`. If every one
// is in use, the oldest picture still waiting gives up its frame (it is dropped): the game thread
// never waits for the presenter. Only if that finds none either (all taken this frame) it waits.
uint32_t free_frame(uint32_t start, uint32_t taken) {
  std::unique_lock<std::mutex> lock(g_pq.mutex);
  const uint32_t count = g.out.count;
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t k = (start + i) % count;
    if (g_pq.in_use[k] == 0 && !(taken & (1u << k))) return k;
  }
  for (size_t j = g_pq.busy ? 1 : 0; j < g_pq.items.size(); ++j) {
    const uint32_t k = g_pq.items[j].k;
    if (taken & (1u << k)) continue;
    g_pq.items.erase(g_pq.items.begin() + ptrdiff_t(j));
    ++g_pq.dropped;
    if (--g_pq.in_use[k] == 0) return k;
    --j;
  }
  for (int round = 0; round < 2; ++round) {
    g_pq.cv.wait_for(lock, std::chrono::milliseconds(50));
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t k = (start + i) % count;
      if (g_pq.in_use[k] == 0 && !(taken & (1u << k))) return k;
    }
  }
  return start % count;
}
// Direct3D 12: whether this frame's pictures go through the present thread: while Frame Rate is above
// 60; once it's back at 60 and the thread has shown what it had, back to the path from before it
// (presented from the game thread, 3 shared frames and presenter lists in turn).
bool present_via_thread() {
  Native::Out& o = g.out;
  if (g_interp.on) {
    if (!g_pq.active) {
      g_pq.active = true;
      o.ring = Native::Out::kOutMax;
    }
    return true;
  }
  if (!g_pq.active) return false;
  std::lock_guard<std::mutex> lock(g_pq.mutex);
  if (!g_pq.items.empty() || g_pq.busy) return true;
  g_pq.active = false;
  o.ring = 3;
  o.next %= 3;
  o.next_list %= 3;
  REXKRNL_INFO("PDNATIVE frame rate back to the game's own: pictures presented as before");
  return false;
}

// Until every queued picture is shown (their shared frames are written again after this).
void present_queue_drain() {
  std::unique_lock<std::mutex> lock(g_pq.mutex);
  g_pq.cv.wait(lock, [] { return g_pq.items.empty(); });
}

// Vulkan passes a draw's three constant buffers as device addresses in push constants.
void RecList::setGraphicsPushConstants(uint32_t r, const void* data, uint32_t off, uint32_t size) {
  real->setGraphicsPushConstants(r, data, off, size);
  if (!rec) return;
  if (g_interp.next_pending && size >= 24) {
    std::memcpy(g_interp.next.push, data, 24);
    g_interp.next.op = uint32_t(ops.size());
    g_interp.cur.push_back(std::move(g_interp.next));
    g_interp.next = {};
    g_interp.next_pending = false;
  }
  setGraphicsPushConstantsKept(r, data, off, size);
}

void RecList::setGraphicsRootDescriptor(RenderBufferReference ref, uint32_t i) {
  real->setGraphicsRootDescriptor(ref, i);
  if (!rec) return;
  if (i == 0 && g_interp.next_pending) {  // a draw's vertex constants: remember where
    g_interp.next.op = uint32_t(ops.size());
    g_interp.cur.push_back(std::move(g_interp.next));
    g_interp.next = {};
    g_interp.next_pending = false;
  }
  if (i == 2 && !g_interp.cur.empty() && g_interp.cur.back().op + 2 == ops.size())  // (its shared constants)
    g_interp.cur.back().sh_op = uint32_t(ops.size());
  ops.emplace_back([=](RenderCommandList* l) { l->setGraphicsRootDescriptor(ref, i); });
}

// Occlusion queries (see query_begin): per guest query object, its results.
constexpr uint32_t kMaxQueries = 2048;
constexpr uint32_t kQueryWaitMs = 8;  // longest GetData waits for last frame's GPU work
struct Occlusion {
  bool ready = false;                              // set up (either API)
#if PD_NATIVE_D3D12
  ID3D12QueryHeap* heap = nullptr;
  ID3D12Resource* readback = nullptr;
#endif
  const uint64_t* mapped = nullptr;
  bool failed = false;
#if PD_NATIVE_D3D12
  HANDLE wait_event = nullptr;                     // GetData's wait for a frame's GPU work
#endif
  DWORD thread = 0;                                // the thread that issues queries
  // Vulkan: a query must be reset before it begins (outside a render pass)
  // and must begin and end inside one render pass, and its result is copied
  // out outside one. So each command list resets its frame slot's range once,
  // before its first query; a query is begun right before the draw it brackets
  // and ended right after it; the results are copied at the list's end.
  VkQueryPool vk_pool = VK_NULL_HANDLE;
  std::unique_ptr<RenderBuffer> vk_readback;
  bool list_reset = false;                         // this list has reset its slot's range
  std::vector<uint8_t> vk_used;                    // per query: begun in this list (no second begin)
  std::vector<uint32_t> vk_copy;                   // query indices ended in this list, to copy
  bool vk_begun = false;                           // the open query is running on the GPU
  bool vk_ended = false;                           // ... and has ended (after its first draw)
  uint32_t vk_extra_draws = 0, vk_repeats = 0;     // draws past the first in a query; second begins in a list
  struct Slot {
    uint32_t owner = 0;           // its guest query object
    uint64_t ended[kFrames] = {}; // per frame slot: the frame (g.frames + 1) that ended it there, 0 = none
    uint64_t result_frame = 0;    // the frame `visible` came from, 0 = no result yet
    uint8_t visible = 0;
    bool empty[kFrames] = {};     // Vulkan: that frame's query drew nothing (hidden; nothing copied)
  };
  std::unordered_map<uint32_t, uint32_t> slot_of;  // guest query object -> slot
  std::vector<Slot> slots;
  std::vector<uint32_t> free_slots;                // given back by D3DQuery_Release
  uint32_t next_reuse = 0;                         // slots handed on round-robin once all are taken
  uint64_t submitted[kFrames] = {};                // per frame slot: the last frame submitted from it
  uint64_t no_wait_frame = 0;                      // a wait ran out this frame: no more waits in it
  int32_t open = -1;                               // slot begun in the list being recorded
  uint32_t begins = 0, reads = 0, visible_reads = 0, waits = 0, late = 0, released = 0, handed_on = 0;
  uint32_t released_elsewhere = 0;
  double wait_ms = 0;
} g_occ;

// Test flight recorder (gpu_native_trace_new_resolves): every frame is traced
// into a ring of the last 1500 lines, written to the log when a new resolve
// destination appears (so the frames that led up to it can be read).
std::deque<std::string> g_trace_ring;
inline bool recording_trace() { return REXCVAR_GET(gpu_native_trace_new_resolves); }
inline bool tracing() {
  if (recording_trace()) return true;
  const int32_t f = REXCVAR_GET(gpu_native_trace_frame);
  if (f < 0) {  // -n: n frames from now (set through the test pipe mid-run)
    rex::cvar::SetFlagByName("gpu_native_trace_frame", std::to_string(int64_t(g.frames) + 1 - f));
    return false;
  }
  return f > 0 && g.frames + 1 >= uint64_t(f) && g.frames + 1 < uint64_t(f) + uint64_t(std::max(1, REXCVAR_GET(gpu_native_trace_count)));
}
void trace_line(std::string s) {
  if (!recording_trace()) { REXKRNL_INFO("PDNATIVE trace {}", s); return; }
  g_trace_ring.push_back(std::move(s));
  if (g_trace_ring.size() > 12000) g_trace_ring.pop_front();
}
void dump_trace_ring(const char* why) {
  REXKRNL_INFO("PDNATIVE flight recorder ({}): {} lines", why, g_trace_ring.size());
  for (const std::string& s : g_trace_ring) REXKRNL_INFO("PDNATIVE rec {}", s);
  g_trace_ring.clear();
}
#define NTRACE(...) do { if (tracing()) trace_line(fmt::format(__VA_ARGS__)); } while (0)

struct Stream {
  uint32_t vb = 0, offset = 0, stride = 0;
};
Stream g_streams[16];
uint32_t g_textures[32];                                   // guest texture per sampler
std::atomic<uint32_t> g_clear_color{0xFF000000u};
uint32_t g_spec_bits = 2;
// The current draw is a part of a model a pack's reflection mask draws without reflections
// (<id>-reflect, HANDOVER 4dw), and those decisions by part (vertex layout, texture, pack).
bool g_draw_matte = false;
std::unordered_map<uint64_t, bool> g_reflect_parts;
uint8_t g_vs_vtex = 0;  // the current draw's vertex shader's texture samplers (HostShader::vtex)
uint32_t g_vs_cb_bytes = 4096, g_ps_cb_bytes = 3584;  // what the current draw's shaders read  // shared c17.y: bit 0 R11G11B10 normals, bit 1 alpha test

std::wstring exe_dir() {
  wchar_t path[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
  std::wstring s(path, path + n);
  const size_t slash = s.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : s.substr(0, slash);
}

void flush_mid_frame();
void warm_pipelines();
uint32_t alloc_texture_slot();
void close_open_query();
bool vk_query_before_draw();
void vk_query_after_draw();

// Makes room for `size` more bytes of upload data, submitting the frame so far
// and waiting for it if the ring is too full. Only call it where no command
// state for the current draw has been recorded yet (the start of a draw, or a
// texture upload done before the draw's own allocations).
void ensure_room(uint64_t size) {
  if (g.upload_used + size + 4096 > kSlotUpload || g.const_used + 16384 > kSlotConsts) flush_mid_frame();
}

uint64_t const_alloc(uint64_t size) {
  const uint64_t off = (g.const_used + 255) & ~255ull;
  if (off + size > kSlotConsts) return UINT64_MAX;
  g.const_used = off + size;
  return off;
}

// Submits the current slot's list, preceded by the copy of this submission's
// constants into the GPU-local constant buffer.
void submit_frame_lists(RenderCommandSemaphore** waits, uint32_t wait_count, RenderCommandSemaphore** signals,
                        uint32_t signal_count) {
  const RenderCommandList* lists[2];
  uint32_t n = 0;
  if (g.const_used) {
    RenderCommandList* c = g.const_lists[g.slot].get();
    RenderBuffer* dst = g.const_gpu[g.slot].get();
    c->begin();
    if (g.timestamps) {
      // (Vulkan: a timestamp query is reset before each write.)
      if (g_vulkan) c->resetQueryPool(g.timestamps.get(), 2 * kFrames + g.slot, 1);
      c->writeTimestamp(g.timestamps.get(), 2 * kFrames + g.slot);
    }
    c->barriers(RenderBarrierStage::COPY, RenderBufferBarrier(dst, RenderBufferAccess::WRITE));
    c->copyBufferRegion(RenderBufferReference(dst, 0), RenderBufferReference(g.const_upload.get(), g.slot * kSlotConsts),
                        g.const_used);
    c->barriers(RenderBarrierStage::GRAPHICS, RenderBufferBarrier(dst, RenderBufferAccess::READ));
    c->end();
    lists[n++] = c;
  }
  lists[n++] = real_cmd();
  g.queue->executeCommandLists(lists, n, waits, wait_count, signals, signal_count, g.fence);
}

double now_ms() {
  static LARGE_INTEGER freq{};
  if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  return double(t.QuadPart) * 1000.0 / double(freq.QuadPart);
}

GpuAlloc pool_alloc_impl(BufferPool& pool, uint64_t size);
GpuAlloc pool_alloc(BufferPool& pool, uint64_t size) {
  const double t0 = now_ms();
  const GpuAlloc a = pool_alloc_impl(pool, size);
  g.alloc_ms += now_ms() - t0;
  return a;
}

GpuAlloc pool_alloc_impl(BufferPool& pool, uint64_t size) {
  uint32_t cls = 0;
  while (cls + 1 < kSizeClasses && class_bytes(cls) < size) ++cls;
  if (!pool.free_lists[cls].empty()) {
    const GpuAlloc a = pool.free_lists[cls].back();
    pool.free_lists[cls].pop_back();
    return a;
  }
  const uint64_t bytes = class_bytes(cls);
  if (bytes > pool.chunk) {  // larger than a chunk: a buffer of its own
    pool.chunks.insert(pool.chunks.begin(), g.device->createBuffer(RenderBufferDesc::DefaultBuffer(bytes, pool.flags)));
    return GpuAlloc{pool.chunks.front().get(), 0, cls};
  }
  if (pool.bump == UINT64_MAX || pool.bump + bytes > pool.chunk) {
    pool.chunks.push_back(g.device->createBuffer(RenderBufferDesc::DefaultBuffer(pool.chunk, pool.flags)));
    pool.bump = 0;
  }
  const GpuAlloc a{pool.chunks.back().get(), pool.bump, cls};
  pool.bump += bytes;
  return a;
}

// Back to its pool's free list once no frame in flight can use it.
void retire(BufferPool& pool, GpuAlloc& a) {
  if (!a) return;
  g.retired.push_back({g.frames, &pool, a});
  a = GpuAlloc{};
}

uint64_t upload_alloc(uint64_t size, uint64_t align = 256) {
  uint64_t off = (g.upload_used + align - 1) & ~(align - 1);
  if (off + size > kSlotUpload) return UINT64_MAX;
  g.upload_used = off + size;
  return g.slot * kSlotUpload + off;
}


#if !PD_NATIVE_D3D12
void drain_debug_messages(const char*) {}
std::nullptr_t sdk_provider() { return nullptr; }
std::string sdk_adapter_name() { return {}; }
#else
// D3D12 debug layer (gpu_native_debug_layer): messages are copied to the game log.
void drain_debug_messages(const char* where) {
  if (!REXCVAR_GET(gpu_native_debug_layer) || !g.device || g_vulkan) return;
  auto* dev = static_cast<D3D12Device*>(g.device.get())->d3d;
  ID3D12InfoQueue* q = nullptr;
  if (FAILED(dev->QueryInterface(IID_PPV_ARGS(&q)))) return;
  const UINT64 n = q->GetNumStoredMessages();
  for (UINT64 i = 0; i < n && i < 20; ++i) {
    SIZE_T len = 0;
    q->GetMessage(i, nullptr, &len);
    std::vector<uint8_t> buf(len);
    auto* m = reinterpret_cast<D3D12_MESSAGE*>(buf.data());
    if (SUCCEEDED(q->GetMessage(i, m, &len)) && m->Severity <= D3D12_MESSAGE_SEVERITY_WARNING)
      REXKRNL_WARN("PDNATIVE d3d12 ({}): {}", where, std::string(m->pDescription, m->DescriptionByteLength));
  }
  q->ClearStoredMessages();
  q->Release();
  rex::FlushLogging();
}

rex::ui::d3d12::D3D12Provider* sdk_provider() {
  auto* ks = rex::system::kernel_state();
  auto* rt = ks ? ks->emulator() : nullptr;
  auto* gs = rt ? rt->graphics_system() : nullptr;
  if (!gs || !gs->presenter() || !gs->provider()) return nullptr;
  // Perfect Dark keeps the SDK's Xenos graphics system; OnPreSetup forces gpu = d3d12.
  return dynamic_cast<rex::ui::d3d12::D3D12Provider*>(gs->provider());
}

// The presenter's adapter by name, so Plume opens its device on the same GPU
// (shared textures only work within one adapter).
std::string sdk_adapter_name() {
  auto* provider = sdk_provider();
  if (!provider) return {};
  IDXGIFactory4* factory = nullptr;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return {};
  std::string name;
  IDXGIAdapter1* adapter = nullptr;
  if (SUCCEEDED(factory->EnumAdapterByLuid(provider->GetDevice()->GetAdapterLuid(), IID_PPV_ARGS(&adapter)))) {
    DXGI_ADAPTER_DESC1 desc{};
    if (SUCCEEDED(adapter->GetDesc1(&desc))) {
      char utf8[256] = {};
      WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, utf8, sizeof(utf8) - 1, nullptr, nullptr);
      name = utf8;
    }
    adapter->Release();
  }
  factory->Release();
  return name;
}
#endif

// The output pass on the presenter's device: converts a shared B8G8R8A8 frame
// into its R10G10B10A2 guest output, applying the gamma ramp and then Vivid
// Colours / Black Level / Gamma (as the Xenos path's apply_gamma_color does). GoldenEye's
// version also drew its menu backdrop here; the bindings are kept as they were
// (t1 unused). On Vulkan (pd_native_vk_out.cpp) the same pass runs with push
// constants and bindings 0-4.
constexpr char kOutputShader[] = R"(
#ifdef __spirv__
struct PushConsts {
  uint2 size;
  float uv_scale_x, uv_scale_y, uv_offset_x, uv_offset_y;
  float key_r, key_g, key_b, key_tolerance;
  uint layout_4x3;
  uint mode;
  float black_level, contrast, saturation, vibrance, temperature, gamma_;
  float tint_r, tint_g, tint_b, tint_strength;
};
[[vk::push_constant]] ConstantBuffer<PushConsts> pc;
#define size pc.size
#define mode pc.mode
#define black_level pc.black_level
#define contrast pc.contrast
#define saturation pc.saturation
#define gamma_ pc.gamma_
[[vk::binding(0)]] Texture2D<float4> src;
[[vk::binding(1)]] Texture2D<float4> image;
[[vk::binding(2)]] Texture2D<float4> ramp;
[[vk::binding(3)]] SamplerState image_sampler;
[[vk::binding(4)]] [[vk::image_format("rgb10a2")]] RWTexture2D<float4> dst;
#else
cbuffer push_consts : register(b0) {
  uint2 size;
  float uv_scale_x, uv_scale_y, uv_offset_x, uv_offset_y;
  float key_r, key_g, key_b, key_tolerance;
  uint layout_4x3;
  uint mode;  // 8 gamma ramp, 16 colour adjustment
  float black_level, contrast, saturation, vibrance, temperature, gamma_;
  float tint_r, tint_g, tint_b, tint_strength;
};
Texture2D<float4> src : register(t0);
Texture2D<float4> image : register(t1);
Texture2D<float4> ramp : register(t2);  // the game's gamma ramp: 256 x 1, R/G/B tables
SamplerState image_sampler : register(s0);
RWTexture2D<float4> dst : register(u0);
#endif

[numthreads(8, 8, 1)] void main(uint3 id : SV_DispatchThreadID) {
  [branch] if (id.x >= size.x || id.y >= size.y) return;
  float3 c = src[id.xy].rgb;
  [branch] if (mode & 8u) {
    uint3 i = uint3(round(saturate(c) * 255.0));
    c = float3(ramp.Load(int3(i.r, 0, 0)).r, ramp.Load(int3(i.g, 0, 0)).g, ramp.Load(int3(i.b, 0, 0)).b);
  }
  [branch] if (mode & 16u) {
    c = saturate((c - black_level) / (1.0 - black_level));
    float luma = dot(c, float3(0.299, 0.587, 0.114));
    c = luma + (c - luma) * saturation;
    c = saturate((c - 0.25) * contrast + 0.25);  // pivot on a dark grey: the game is dark
    [branch] if (gamma_ != 1.0) {
      c = pow(c, 1.0 / gamma_);  // Gamma, last: black and white stay put
    }
  }
  dst[id.xy] = float4(c, 1.0);
}
)";

#if PD_NATIVE_D3D12
bool share_handle(ID3D12Device* from, ID3D12DeviceChild* object, ID3D12Device* to, REFIID iid, void** opened) {
  HANDLE h = nullptr;
  if (FAILED(from->CreateSharedHandle(object, nullptr, GENERIC_ALL, nullptr, &h))) return false;
  const bool ok = SUCCEEDED(to->OpenSharedHandle(h, iid, opened));
  CloseHandle(h);
  return ok;
}
#endif

struct OutputConstants {  // kOutputShader's push_consts
  uint32_t size[2];
  float uv_scale[2], uv_offset[2];
  float key[3], key_tolerance;
  uint32_t layout_4x3, mode;
  float black_level, contrast, saturation, vibrance, temperature, gamma;
  float tint_r, tint_g, tint_b, tint_strength;
};

#if !PD_NATIVE_D3D12
// (Direct3D 12's shared frames and output pass: Linux has the Vulkan ones alone.)
bool make_shared_frames(uint32_t) { return false; }
bool setup_presenter_output() { return false; }
#else
// Shared frames up to `count` (3 at start; frame smoothing asks for Out::kOutMax once on).
bool make_shared_frames(uint32_t count) {
  Native::Out& o = g.out;
  ID3D12Device* dev = static_cast<D3D12Device*>(g.device.get())->d3d;
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC rd{};
  rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  rd.Width = g_scene_w;
  rd.Height = g_scene_h;
  rd.DepthOrArraySize = 1;
  rd.MipLevels = 1;
  rd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  rd.SampleDesc.Count = 1;
  for (uint32_t i = o.count; i < std::min(count, Native::Out::kOutMax); ++i) {
    if (FAILED(dev->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_SHARED, &rd, D3D12_RESOURCE_STATE_COMMON, nullptr,
                                            IID_PPV_ARGS(&o.tex[i]))))
      return false;
    if (!share_handle(dev, o.tex[i], o.pdev, IID_PPV_ARGS(&o.ptex[i]))) {
      o.tex[i]->Release();
      o.tex[i] = nullptr;
      return false;
    }
    o.count = i + 1;
  }
  return true;
}

bool setup_presenter_output() {
  rex::ui::d3d12::D3D12Provider* provider = sdk_provider();
  if (!provider) return false;
  Native::Out& o = g.out;
  ID3D12Device* dev = static_cast<D3D12Device*>(g.device.get())->d3d;
  o.pdev = provider->GetDevice();
  o.pqueue = provider->GetDirectQueue();
  const LUID a = dev->GetAdapterLuid(), b = o.pdev->GetAdapterLuid();
  if (a.LowPart != b.LowPart || a.HighPart != b.HighPart) {
    REXKRNL_WARN("PDNATIVE the presenter is on another GPU: using a swap chain of our own");
    return false;
  }
  o.count = 0;
  if (!make_shared_frames(3)) return false;
  if (FAILED(dev->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(&o.ready))) ||
      !share_handle(dev, o.ready, o.pdev, IID_PPV_ARGS(&o.ready_p)) ||
      FAILED(o.pdev->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(&o.done_p))) ||
      !share_handle(o.pdev, o.done_p, dev, IID_PPV_ARGS(&o.done)))
    return false;

  ID3DBlob* code = nullptr;
  ID3DBlob* errors = nullptr;
  if (FAILED(D3DCompile(kOutputShader, sizeof(kOutputShader) - 1, "pd_native_output", nullptr, nullptr, "main",
                        "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors))) {
    REXKRNL_ERROR("PDNATIVE output shader: {}",
                  errors ? std::string(static_cast<const char*>(errors->GetBufferPointer()), errors->GetBufferSize()) : "");
    if (errors) errors->Release();
    return false;
  }
  D3D12_DESCRIPTOR_RANGE ranges[2] = {};
  ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
  ranges[0].NumDescriptors = 3;
  ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
  ranges[1].NumDescriptors = 1;
  ranges[1].OffsetInDescriptorsFromTableStart = 3;
  D3D12_ROOT_PARAMETER params[2] = {};
  params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
  params[0].Constants.Num32BitValues = sizeof(OutputConstants) / 4;
  params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
  params[1].DescriptorTable.NumDescriptorRanges = 2;
  params[1].DescriptorTable.pDescriptorRanges = ranges;
  D3D12_STATIC_SAMPLER_DESC sampler{};
  sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
  sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
  sampler.MaxLOD = D3D12_FLOAT32_MAX;
  D3D12_ROOT_SIGNATURE_DESC rs{};
  rs.NumParameters = 2;
  rs.pParameters = params;
  rs.NumStaticSamplers = 1;
  rs.pStaticSamplers = &sampler;
  ID3DBlob* rs_blob = nullptr;
  bool ok = SUCCEEDED(D3D12SerializeRootSignature(&rs, D3D_ROOT_SIGNATURE_VERSION_1, &rs_blob, nullptr)) &&
            SUCCEEDED(o.pdev->CreateRootSignature(0, rs_blob->GetBufferPointer(), rs_blob->GetBufferSize(),
                                                  IID_PPV_ARGS(&o.root)));
  if (rs_blob) rs_blob->Release();
  if (ok) {
    D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = o.root;
    pd.CS = {code->GetBufferPointer(), code->GetBufferSize()};
    ok = SUCCEEDED(o.pdev->CreateComputePipelineState(&pd, IID_PPV_ARGS(&o.pso)));
  }
  code->Release();
  D3D12_DESCRIPTOR_HEAP_DESC hd{};
  hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
  hd.NumDescriptors = 4 * Native::Out::kOutMax;  // frame, backdrop, gamma ramp and output per command list
  hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
  ok = ok && SUCCEEDED(o.pdev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&o.heap)));
  o.heap_step = o.pdev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
  for (uint32_t i = 0; ok && i < Native::Out::kOutMax; ++i)
    ok = SUCCEEDED(o.pdev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&o.alloc[i])));
  ok = ok && SUCCEEDED(o.pdev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, o.alloc[0], nullptr,
                                                 IID_PPV_ARGS(&o.list))) &&
       SUCCEEDED(o.list->Close());
  o.event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (!ok || !o.event) return false;
  o.presenter = static_cast<rex::system::IGraphicsSystem*>(rex::system::kernel_state()->emulator()->graphics_system())
                    ->presenter();
  return true;
}

D3D12_RESOURCE_BARRIER transition(ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to) {
  D3D12_RESOURCE_BARRIER b{};
  b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  b.Transition.pResource = r;
  b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
  b.Transition.StateBefore = from;
  b.Transition.StateAfter = to;
  return b;
}
#endif

float cvar_float(const char* name, float def) {
  const std::string v = rex::cvar::GetFlagByName(name);
  return v.empty() ? def : float(std::atof(v.c_str()));
}

// The output pass's settings for this frame: the size, and Vivid Colours /
// Black Level / Gamma read live from the SDK's cvars with its clamps
// (GetColorAdjust); the ramp's bit is set by the caller.
void output_constants(OutputConstants& c) {
  c = {};
  c.size[0] = g_scene_w;
  c.size[1] = g_scene_h;
  c.saturation = std::clamp(cvar_float("color_saturation", 1.0f), 0.0f, 3.0f);
  c.contrast = std::clamp(cvar_float("color_contrast", 1.0f), 0.5f, 2.0f);
  c.black_level = std::clamp(cvar_float("color_black_level", 0.0f), 0.0f, 0.25f);
  c.gamma = std::clamp(cvar_float("color_gamma", 1.0f), 0.5f, 2.5f);
  if (c.saturation != 1.0f || c.contrast != 1.0f || c.black_level != 0.0f || c.gamma != 1.0f) c.mode |= 16;
}

// The 360's D3D adjusts every gamma ramp for the display it is told about
// (VdGetCurrentDisplayGamma; the SDK reports a BT.709 HDTV) before writing it
// to the GPU: sRGB-encoded in, BT.709-encoded out. Under Xenos this is what
// turns GoldenEye's identity ramp into the darker table it shows with (entry
// 64 -> 194 of 1023); the native renderer applies the same.
uint16_t for_display(uint16_t value) {
  const double v = value / 65535.0;
  const double linear = v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
  const double out = linear < 0.018 ? 4.5 * linear : 1.099 * std::pow(linear, 0.45) - 0.099;
  return uint16_t(std::clamp(out, 0.0, 1.0) * 65535.0 + 0.5);
}

#if !PD_NATIVE_D3D12
void present_to_presenter(uint32_t) {}
void prof_mark(std::string label);
bool copy_to_presenter_texture(uint32_t) { return false; }
#else
// Uploads the game's gamma ramp when it changed (recorded into `list`; list
// slot `a` owns the upload buffer). Returns whether the ramp texture exists.
bool update_gamma_ramp(ID3D12GraphicsCommandList* list, uint32_t a) {
  Native::Out& o = g.out;
  // Never set by the game (Perfect Dark never sets one): D3D's own identity
  // ramp, which Xenos still shows through the display adjustment above (a
  // shot under Xenos maps sRGB 60 -> 44, 136 -> 124: for_display exactly).
  if (!g.gamma_ramp_version) {
    for (uint32_t i = 0; i < 256; ++i) g.gamma_ramp[i] = g.gamma_ramp[256 + i] = g.gamma_ramp[512 + i] = uint16_t(i * 257);
    g.gamma_ramp_version = 1;
  }
  if (!o.ramp) {
    D3D12_HEAP_PROPERTIES heap{};
    heap.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = 256;
    td.Height = 1;
    td.DepthOrArraySize = 1;
    td.MipLevels = 1;
    td.Format = DXGI_FORMAT_R16G16B16A16_UNORM;
    td.SampleDesc.Count = 1;
    if (FAILED(o.pdev->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &td, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                               IID_PPV_ARGS(&o.ramp))))
      return false;
    o.ramp_version = 0;
  }
  if (o.ramp_version != g.gamma_ramp_version) {
    if (!o.ramp_upload[a]) {
      D3D12_HEAP_PROPERTIES heap{};
      heap.Type = D3D12_HEAP_TYPE_UPLOAD;
      D3D12_RESOURCE_DESC bd{};
      bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
      bd.Width = 256 * 8;
      bd.Height = 1;
      bd.DepthOrArraySize = 1;
      bd.MipLevels = 1;
      bd.SampleDesc.Count = 1;
      bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
      if (FAILED(o.pdev->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ,
                                                 nullptr, IID_PPV_ARGS(&o.ramp_upload[a]))))
        return o.ramp_ready;
    }
    uint16_t* mapped = nullptr;
    if (FAILED(o.ramp_upload[a]->Map(0, nullptr, reinterpret_cast<void**>(&mapped)))) return o.ramp_ready;
    for (int i = 0; i < 256; ++i) {
      mapped[i * 4 + 0] = for_display(g.gamma_ramp[i]);
      mapped[i * 4 + 1] = for_display(g.gamma_ramp[256 + i]);
      mapped[i * 4 + 2] = for_display(g.gamma_ramp[512 + i]);
      mapped[i * 4 + 3] = 0xFFFF;
    }
    o.ramp_upload[a]->Unmap(0, nullptr);
    if (o.ramp_ready) {
      D3D12_RESOURCE_BARRIER b = transition(o.ramp, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
      list->ResourceBarrier(1, &b);
    }
    D3D12_TEXTURE_COPY_LOCATION to{}, from{};
    to.pResource = o.ramp;
    to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    from.pResource = o.ramp_upload[a];
    from.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    from.PlacedFootprint.Footprint = {DXGI_FORMAT_R16G16B16A16_UNORM, 256, 1, 1, 256 * 8};
    list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
    D3D12_RESOURCE_BARRIER b = transition(o.ramp, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    list->ResourceBarrier(1, &b);
    o.ramp_version = g.gamma_ramp_version;
    o.ramp_ready = true;
  }
  return o.ramp_ready;
}

// Test (gpu_native_test_burst): consecutive pictures as handed to the presenter, copied into a
// readback buffer on its queue, written out once the last is done (a thread of its own).
struct Burst {
  ID3D12Resource* rb = nullptr;
  uint32_t slots = 0, want = 0, got = 0, number = 0, pitch = 0;
  uint64_t done_value = 0;
  std::vector<BurstTag> tags;
  std::atomic<bool> writing{false};
} g_burst;
void burst_write(ID3D12Fence* done, uint64_t value, uint32_t w, uint32_t h) {
  while (done->GetCompletedValue() < value) Sleep(2);
  const std::wstring dir = exe_dir() + L"\\burst";
  CreateDirectoryW(dir.c_str(), nullptr);
  uint8_t* mapped = nullptr;
  D3D12_RANGE range{0, SIZE_T(g_burst.pitch) * h * g_burst.got};
  if (SUCCEEDED(g_burst.rb->Map(0, &range, reinterpret_cast<void**>(&mapped)))) {
    std::string list;
    for (uint32_t i = 0; i < g_burst.got; ++i) {
      wchar_t name[64];
      swprintf(name, 64, L"\\b%u-%03u.bmp", g_burst.number, i);
      if (FILE* f = _wfopen((dir + name).c_str(), L"wb")) {
        const uint32_t image = w * h * 4;
        uint8_t hd[54] = {'B', 'M'};
        auto put = [&](int at, uint32_t v) { std::memcpy(hd + at, &v, 4); };
        put(2, 54 + image); put(10, 54); put(14, 40); put(18, w); put(22, uint32_t(-int32_t(h)));
        hd[26] = 1; hd[28] = 32; put(34, image);
        std::fwrite(hd, 1, 54, f);
        const uint8_t* src = mapped + SIZE_T(g_burst.pitch) * h * i;
        for (uint32_t y = 0; y < h; ++y) std::fwrite(src + SIZE_T(y) * g_burst.pitch, 1, SIZE_T(w) * 4, f);
        std::fclose(f);
      }
      const BurstTag& tg = g_burst.tags[i];
      list += fmt::format("{:03} frame {} {} alpha {:.3f} at {:.2f}\n", i, tg.frame,
                          tg.sub < 0 ? std::string("real") : fmt::format("in-between {}", tg.sub), tg.alpha,
                          tg.at - g_burst.tags[0].at);
    }
    D3D12_RANGE none{0, 0};
    g_burst.rb->Unmap(0, &none);
    wchar_t name[48];
    swprintf(name, 48, L"\\burst%u.txt", g_burst.number);
    if (FILE* f = _wfopen((dir + name).c_str(), L"wb")) {
      std::fwrite(list.data(), 1, list.size(), f);
      std::fclose(f);
    }
  }
  REXKRNL_INFO("PDNATIVE test burst {}: {} pictures written", g_burst.number, g_burst.got);
  g_burst.want = g_burst.got = 0;
  g_burst.tags.clear();
  g_burst.writing = false;
}

// Hands shared frame k to the presenter: its queue waits for our copy, then
// converts the frame into the guest output it paints (with FSR, the overlays).
void present_to_presenter(uint32_t k) {
  Native::Out& o = g.out;
  if (const int32_t want = REXCVAR_GET(gpu_native_test_burst); want > 0 && !g_burst.writing) {
    rex::cvar::SetFlagByName("gpu_native_test_burst", "0");
    const uint32_t pitch = (uint32_t(g_scene_w) * 4 + 255) & ~255u;
    const uint32_t n = uint32_t(std::min(want, 90));
    if (!g_burst.rb || g_burst.slots < n || g_burst.pitch != pitch) {
      if (g_burst.rb) g_burst.rb->Release();
      g_burst.rb = nullptr;
      D3D12_HEAP_PROPERTIES heap{};
      heap.Type = D3D12_HEAP_TYPE_READBACK;
      D3D12_RESOURCE_DESC bd{};
      bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
      bd.Width = UINT64(pitch) * g_scene_h * n;
      bd.Height = 1;
      bd.DepthOrArraySize = 1;
      bd.MipLevels = 1;
      bd.SampleDesc.Count = 1;
      bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
      if (FAILED(o.pdev->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST,
                                                 nullptr, IID_PPV_ARGS(&g_burst.rb))))
        g_burst.rb = nullptr;
      g_burst.slots = g_burst.rb ? n : 0;
      g_burst.pitch = pitch;
    }
    if (g_burst.rb) {
      g_burst.want = n;
      g_burst.got = 0;
      ++g_burst.number;
      g_burst.writing = true;
      REXKRNL_INFO("PDNATIVE test burst {}: the next {} pictures", g_burst.number, n);
    }
  }
  const BurstTag tag = g_burst_tag;
  o.presenter->RefreshGuestOutput(g_scene_w, g_scene_h, g_scene_w, g_scene_h,
                                  [k, &o, tag](rex::ui::Presenter::GuestOutputRefreshContext& context) {
    auto& c = static_cast<rex::ui::d3d12::D3D12Presenter::D3D12GuestOutputRefreshContext&>(context);
    context.SetIs8bpc(true);
    const uint32_t a = o.next_list;
    o.next_list = (a + 1) % o.ring;
    if (o.list_done[a] && o.done_p->GetCompletedValue() < o.list_done[a]) {
      o.done_p->SetEventOnCompletion(o.list_done[a], o.event);
      WaitForSingleObject(o.event, INFINITE);
    }
    o.alloc[a]->Reset();
    o.list->Reset(o.alloc[a], o.pso);
    ID3D12Resource* dst = c.resource_uav_capable();
    OutputConstants constants;
    output_constants(constants);
    ID3D12Resource* picture = nullptr;  // (GoldenEye's backdrop picture: none here)
    D3D12_CPU_DESCRIPTOR_HANDLE cpu = o.heap->GetCPUDescriptorHandleForHeapStart();
    cpu.ptr += SIZE_T(a) * 4 * o.heap_step;
    D3D12_SHADER_RESOURCE_VIEW_DESC sv{};
    sv.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sv.Texture2D.MipLevels = 1;
    o.pdev->CreateShaderResourceView(o.ptex[k], &sv, cpu);
    cpu.ptr += o.heap_step;
    sv.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    o.pdev->CreateShaderResourceView(picture, &sv, cpu);
    cpu.ptr += o.heap_step;
    sv.Format = DXGI_FORMAT_R16G16B16A16_UNORM;
    o.pdev->CreateShaderResourceView(update_gamma_ramp(o.list, a) ? o.ramp : nullptr, &sv, cpu);
    if (o.ramp_ready) constants.mode |= 8;
    cpu.ptr += o.heap_step;
    D3D12_UNORDERED_ACCESS_VIEW_DESC uv{};
    uv.Format = rex::ui::d3d12::D3D12Presenter::kGuestOutputFormat;
    uv.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
    o.pdev->CreateUnorderedAccessView(dst, nullptr, &uv, cpu);
    constexpr auto kOutState = rex::ui::d3d12::D3D12Presenter::kGuestOutputInternalState;
    D3D12_RESOURCE_BARRIER in[2] = {
        transition(o.ptex[k], D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
        transition(dst, kOutState, D3D12_RESOURCE_STATE_UNORDERED_ACCESS)};
    o.list->ResourceBarrier(2, in);
    o.list->SetComputeRootSignature(o.root);
    o.list->SetDescriptorHeaps(1, &o.heap);
    D3D12_GPU_DESCRIPTOR_HANDLE gpu = o.heap->GetGPUDescriptorHandleForHeapStart();
    gpu.ptr += UINT64(a) * 4 * o.heap_step;
    o.list->SetComputeRoot32BitConstants(0, sizeof(constants) / 4, &constants, 0);
    o.list->SetComputeRootDescriptorTable(1, gpu);
    o.list->Dispatch((g_scene_w + 7) / 8, (g_scene_h + 7) / 8, 1);
    const bool burst = g_burst.writing && g_burst.got < g_burst.want;
    if (burst) {  // (gpu_native_test_burst)
      D3D12_RESOURCE_BARRIER b = transition(o.ptex[k], D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                            D3D12_RESOURCE_STATE_COPY_SOURCE);
      o.list->ResourceBarrier(1, &b);
      D3D12_TEXTURE_COPY_LOCATION to{}, from{};
      to.pResource = g_burst.rb;
      to.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
      to.PlacedFootprint.Offset = UINT64(g_burst.pitch) * g_scene_h * g_burst.got;
      to.PlacedFootprint.Footprint = {DXGI_FORMAT_B8G8R8A8_UNORM, UINT(g_scene_w), UINT(g_scene_h), 1, g_burst.pitch};
      from.pResource = o.ptex[k];
      from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
      o.list->CopyTextureRegion(&to, 0, 0, 0, &from, nullptr);
    }
    D3D12_RESOURCE_BARRIER back[2] = {
        transition(o.ptex[k], burst ? D3D12_RESOURCE_STATE_COPY_SOURCE : D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                   D3D12_RESOURCE_STATE_COMMON),
        transition(dst, D3D12_RESOURCE_STATE_UNORDERED_ACCESS, kOutState)};
    o.list->ResourceBarrier(2, back);
    o.list->Close();
    {  // how far behind each queue is when a frame is handed over (in frames)
      static uint64_t frames = 0, ready_lag = 0, done_lag = 0, ready_most = 0, done_most = 0;
      const uint64_t r = o.ready_value - o.ready->GetCompletedValue(), d = o.done_value - o.done_p->GetCompletedValue();
      ready_lag += r; done_lag += d;
      ready_most = std::max(ready_most, r); done_most = std::max(done_most, d);
      if (++frames == 600) {
        REXKRNL_INFO("PDNATIVE queue lag at hand-over: native {:.2f} frames (most {}), presenter {:.2f} (most {})",
                     double(ready_lag) / frames, ready_most, double(done_lag) / frames, done_most);
        frames = ready_lag = done_lag = ready_most = done_most = 0;
      }
    }
    o.pqueue->Wait(o.ready_p, o.tex_ready[k]);
    ID3D12CommandList* lists[] = {o.list};
    o.pqueue->ExecuteCommandLists(1, lists);
    o.pqueue->Signal(o.done_p, ++o.done_value);
    o.list_done[a] = o.tex_done[k] = o.done_value;
    if (burst) {
      g_burst.tags.push_back(tag);
      if (++g_burst.got == g_burst.want)
        std::thread(burst_write, o.done_p, o.done_value, uint32_t(g_scene_w), uint32_t(g_scene_h)).detach();
    }
    return true;
  });
}

void prof_mark(std::string label);

// Copies the frame Swap was given into shared frame k (recorded at the end of
// the frame's command list).
bool copy_to_presenter_texture(uint32_t k) {
  const auto front = g.resolved.find(g.front_buffer);
  if (front == g.resolved.end() || !front->second.texture) {
    static uint32_t missing = 0;
    if ((missing++ % 60) == 0)
      REXKRNL_INFO("PDNATIVE no resolved image for front buffer {:08X} ({} frames so far)", g.front_buffer, missing);
    return false;
  }
  RenderTexture* src = front->second.texture.get();
  g.cmd->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(src, RenderTextureLayout::COPY_SOURCE));
  ID3D12GraphicsCommandList* l = static_cast<D3D12CommandList*>(real_cmd())->d3d;
  D3D12_RESOURCE_BARRIER b = transition(g.out.tex[k], D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
  l->ResourceBarrier(1, &b);
  l->CopyResource(g.out.tex[k], static_cast<D3D12Texture*>(src)->d3d);
  b = transition(g.out.tex[k], D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
  l->ResourceBarrier(1, &b);
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(src, RenderTextureLayout::SHADER_READ));
  prof_mark("present copy");
  return true;
}
#endif

// --- Vulkan output (pd_native_vk_out.cpp) -----------------------------------

rex::ui::Presenter* sdk_presenter() {
  auto* ks = rex::system::kernel_state();
  auto* rt = ks ? ks->emulator() : nullptr;
  auto* gs = rt ? rt->graphics_system() : nullptr;
  return gs ? gs->presenter() : nullptr;
}

// Frames to the SDK's Vulkan presenter: three images shared between its device
// and ours, and the output pass (as SPIR-V) on its device.
bool setup_presenter_output_vk() {
  rex::ui::Presenter* presenter = sdk_presenter();
  if (!pd::native_vk::PresenterIsVulkan(presenter)) return false;
  std::vector<uint8_t> spirv;
  std::string errors;
  if (!pd::native_shaders::CompileDxil(kOutputShader, L"cs_6_0", spirv, errors)) {
    REXKRNL_ERROR("PDNATIVE Vulkan output shader: {}", errors.substr(0, 400));
    return false;
  }
  auto* dev = static_cast<VulkanDevice*>(g.device.get());
  pd::native_vk::Renderer r;
  r.instance = static_cast<VulkanInterface*>(g.api.get())->instance;
  r.physical_device = dev->physicalDevice;
  r.device = dev->vk;
  r.get_instance_proc_addr = reinterpret_cast<void*>(vkGetInstanceProcAddr);
  r.queue_family = static_cast<VulkanCommandQueue*>(g.queue.get())->familyIndex;
  if (!pd::native_vk::Setup(r, presenter, g_scene_w, g_scene_h, spirv, sizeof(OutputConstants))) return false;
  g.out.presenter = presenter;
  g.out.vk = true;
  return true;
}

// The frame Swap was given into the next shared frame (recorded at the end of
// the frame's command list); returns it, or UINT32_MAX when there is no picture.
uint32_t copy_to_presenter_vk() {
  const auto front = g.resolved.find(g.front_buffer);
  if (front == g.resolved.end() || !front->second.texture) {
    static uint32_t missing = 0;
    if ((missing++ % 60) == 0)
      REXKRNL_INFO("PDNATIVE no resolved image for front buffer {:08X} ({} frames so far)", g.front_buffer, missing);
    return UINT32_MAX;
  }
  const uint32_t k = pd::native_vk::NextFrame();
  RenderTexture* src = front->second.texture.get();
  g.cmd->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(src, RenderTextureLayout::COPY_SOURCE));
  pd::native_vk::RecordCopy(static_cast<VulkanCommandList*>(real_cmd())->vk, static_cast<VulkanTexture*>(src)->vk, k);
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(src, RenderTextureLayout::SHADER_READ));
  prof_mark("present copy");
  return k;
}

// Hands shared frame k to the presenter on pd_native_vk_out's worker, once
// this frame's GPU work is done (the worker waits for the slot's fence without
// resetting it: the game thread waits for and resets it before reusing the
// slot, after WaitPresent). The gamma ramp and Vivid Colours / Black Level as
// in present_to_presenter. No vblank is reported: Perfect Dark's Xenos vsync
// worker does that, and presentation isn't paced to it by default.
void present_to_presenter_vk(uint32_t k, RenderCommandFence* gpu_done = nullptr, double at = 0.0) {
  OutputConstants c;
  output_constants(c);
  if (!g.gamma_ramp_version) {  // never set by the game: D3D's identity ramp (see update_gamma_ramp)
    for (uint32_t i = 0; i < 256; ++i) g.gamma_ramp[i] = g.gamma_ramp[256 + i] = g.gamma_ramp[512 + i] = uint16_t(i * 257);
    g.gamma_ramp_version = 1;
  }
  static uint16_t ramp[768];
  static uint32_t ramp_version = 0;
  if (ramp_version != g.gamma_ramp_version) {
    for (int i = 0; i < 768; ++i) ramp[i] = for_display(g.gamma_ramp[i]);
    ramp_version = g.gamma_ramp_version;
  }
  c.mode |= 8;
  VkDevice dev = static_cast<VulkanDevice*>(g.device.get())->vk;
  VkFence fence = static_cast<VulkanCommandFence*>(gpu_done ? gpu_done : g.fence)->vk;
  // (Frame smoothing: each picture also waits for its moment, on the worker.)
  g.out.vk_handoff[g.slot] = pd::native_vk::PresentAsync(k, &c, ramp, ramp_version, [dev, fence, at] {
    vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX);
    if (at > 0) precise_wait_until(at);
  }, nullptr);
}

bool ensure_device() {
  if (g.out.presenter) return true;
  if (g.failed) return false;
  // Every failure below leaves the Xenos renderer running: hung mode (Swap)
  // is only set once this device is up.
  auto fail = [](const char* what) {
    g.failed = true;
    REXKRNL_ERROR("PDNATIVE {}: staying on the Xenos renderer", what);
    pd::uw::PlumeFailed();  // (an ultrawide run is 16:9 on the Xenos renderer)
    return false;
  };
  // The API is the presenter's (OnPreSetup started it on the one
  // gpu_native_api asks for): frames are shared with its device.
  g_vulkan = pd::native_vk::PresenterIsVulkan(sdk_presenter());
  if (!g_vulkan && !sdk_provider())
    return fail("the SDK presenter is neither Direct3D 12 nor Vulkan (gpu_native needs gpu = d3d12 or vulkan)");
  pd::native_shaders::SetSpirv(g_vulkan);
  if (g_vulkan) {
    g.api = CreateVulkanInterface();
    if (g.api) {
      // On the presenter's GPU, so frames can be shared with it (Plume wants
      // the device's whole name).
      std::string want = pd::native_vk::PresenterDeviceName(sdk_presenter());
      for (const std::string& name : g.api->getDeviceNames())
        if (!want.empty() && name.find(want) != std::string::npos) { want = name; break; }
      g.device = g.api->createDevice(want);
    }
    if (!g.device) return fail("could not create a Vulkan device");
    REXKRNL_INFO("PDNATIVE Vulkan device: {}", g.device->getDescription().name);
  } else {
#if PD_NATIVE_D3D12
    if (REXCVAR_GET(gpu_native_debug_layer)) {
      ID3D12Debug* dbg = nullptr;
      if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg)))) { dbg->EnableDebugLayer(); dbg->Release(); }
    }
    g.api = CreateD3D12Interface();
    if (g.api) g.device = g.api->createDevice(sdk_adapter_name());
    if (!g.device) return fail("could not create a D3D12 device");
#else
    return fail("the SDK presenter is not Vulkan (Linux draws with Vulkan only)");
#endif
  }
  g.queue = g.device->createCommandQueue(RenderCommandListType::DIRECT);
  g_scene_scale = uint32_t(std::clamp(pd::ActiveRenderScale(), 1, 3));
  {
    rex::system::X_VIDEO_MODE mode{};
    rex::kernel::xboxkrnl::VdQueryVideoMode(&mode);
    const bool hd1080 = uint32_t(mode.display_width) == 1920 && uint32_t(mode.display_height) == 1080;
    kGuestW = hd1080 ? 1920 : 1280;
    kGuestH = hd1080 ? 1080 : 720;
  }
  // The widening (fixed for the run before the device starts: pd::uw::InitAtStart). 21 and 32 give
  // whole scene widths for both game frames (1280 or 1920 x 21/16 = 1680 or 2520, x 2 = 2560 or 3840).
  const int x16 = pd::uw::ScaleX16();
  g_scale_x16 = x16 >= 16 && x16 <= 32 ? uint32_t(x16) : 16u;
  if (int(g_scale_x16) != x16) REXKRNL_WARN("PDNATIVE ultrawide: widening {}/16 not supported, drawing 16:9", x16);
  // A wide scene at Render Scale 3 from the 1080 game frame would need far more GPU memory than any
  // 16:9 setting can (32:9: 11520x3240, twice the 16:9 maximum, with 4x MSAA over a gigabyte for colour
  // and depth alone): the scale steps down until the scene has no more pixels than the largest 16:9
  // one, 5760x3240 (Render Scale 3 from the 1080 frame). Unwidened, nothing changes (3 is the limit).
  {
    const uint32_t asked = g_scene_scale;
    while (g_scene_scale > 1 && uint64_t(scene_x(kGuestW)) * scene_y(kGuestH) > uint64_t(5760) * 3240) --g_scene_scale;
    if (g_scene_scale != asked)
      REXKRNL_WARN("PDNATIVE ultrawide: render scale {}x would draw {}x{}; {}x instead (no more pixels than the "
                   "largest 16:9 scene)",
                   asked, (uint64_t(kGuestW) * asked * g_scale_x16 + 7) / 16, kGuestH * asked, g_scene_scale);
  }
  g_scene_w = scene_x(kGuestW);  // (unwidened: kGuestW x the Render Scale, as before)
  g_scene_h = scene_y(kGuestH);
  REXKRNL_INFO("PDNATIVE scene {}x{} (game frame {}x{}, render scale {}x)", g_scene_w, g_scene_h, kGuestW,
               kGuestH, g_scene_scale);
  if (g_scale_x16 != 16)
    REXKRNL_INFO("PDNATIVE ultrawide {}:9: scene {}x{} from the game's {}x{} frame, x {:.4f} across (render scale {} x "
                 "widening {}/16), x {} down",
                 g_scale_x16, g_scene_w, g_scene_h, kGuestW, kGuestH, scene_fx(), g_scene_scale, g_scale_x16,
                 g_scene_scale);
  if (g_vulkan ? !setup_presenter_output_vk() : !setup_presenter_output()) {
    g.out = {};
    g.queue.reset();
    g.device.reset();
    g.api.reset();
    return fail("could not share frames with the SDK presenter");
  }
  for (uint32_t i = 0; i < kFrames; ++i) {
    g.cmds[i] = g.queue->createCommandList();
    g.fences[i] = g.device->createCommandFence();
  }
  g.cmd = g.cmds[0].get();
  g.fence = g.fences[0].get();

  // Binding model expected by XenosRecomp's shader_common.h: bindless
  // Texture2D/3D/Cube arrays in spaces 0-2, samplers in space 3, and the
  // vertex / pixel / shared constant buffers as root CBVs b0-b2 in space 4.
  RenderPipelineLayoutBuilder lb;
  lb.begin(false, true);
  RenderDescriptorSetBuilder tb;
  tb.begin();
  tb.addTexture(0, kTextureSlots);
  tb.end(true, kTextureSlots);
  g.textures = tb.create(g.device.get());
  lb.addDescriptorSet(tb);
  lb.addDescriptorSet(tb);
  lb.addDescriptorSet(tb);
  RenderDescriptorSetBuilder sb;
  sb.begin();
  sb.addSampler(0, kSamplerSlots);
  sb.end(true, kSamplerSlots);
  g.samplers = sb.create(g.device.get());
  lb.addDescriptorSet(sb);
  if (g_vulkan) {
    // XenosRecomp's Vulkan shaders read their constants through three buffer
    // addresses in push constants (vertex, pixel, shared).
    lb.addPushConstant(0, 0, 24, RenderShaderStageFlag::VERTEX | RenderShaderStageFlag::PIXEL);
  } else {
    lb.addRootDescriptor(0, 4, RenderRootDescriptorType::CONSTANT_BUFFER);
    lb.addRootDescriptor(1, 4, RenderRootDescriptorType::CONSTANT_BUFFER);
    lb.addRootDescriptor(2, 4, RenderRootDescriptorType::CONSTANT_BUFFER);
  }
  lb.end();
  g.layout = lb.create(g.device.get());

  RenderSamplerDesc sd;
  sd.minFilter = RenderFilter::LINEAR;
  sd.magFilter = RenderFilter::LINEAR;
  sd.mipmapMode = RenderMipmapMode::LINEAR;
  sd.addressU = sd.addressV = sd.addressW = RenderTextureAddressMode::CLAMP;
  g.default_sampler = g.device->createSampler(sd);
  for (uint32_t i = 0; i < 16; ++i) g.samplers->setSampler(i, g.default_sampler.get());

  g.timestamps = g.device->createQueryPool(3 * kFrames);  // per slot: start, end; then constants-copy starts
  g.vertex_pool.flags = RenderBufferFlag::VERTEX;
  g.index_pool.flags = RenderBufferFlag::INDEX;
  g.index_pool.chunk = 4ull << 20;  // Dam's index lists come to ~1 MB
  g.prof_pool = g.device->createQueryPool(4096);
  g.upload = g.device->createBuffer(RenderBufferDesc::UploadBuffer(kUploadSize));
  g.const_upload = g.device->createBuffer(RenderBufferDesc::UploadBuffer(kSlotConsts * kFrames));
  g.const_ptr = static_cast<uint8_t*>(g.const_upload->map());
  for (uint32_t i = 0; i < kFrames; ++i) {
    g.const_gpu[i] = g.device->createBuffer(RenderBufferDesc::DefaultBuffer(
        kSlotConsts, RenderBufferFlag::CONSTANT | (g_vulkan ? RenderBufferFlag::DEVICE_ADDRESSABLE : 0)));
    g.const_lists[i] = g.queue->createCommandList();
  }
  g.upload_ptr = static_cast<uint8_t*>(g.upload->map());

  // The game's scene target is 4x multisampled (RB_SURFACE_INFO, mirrored at
  // device+10940, has msaa_samples = 2): the scene and its depth match, and
  // resolves / present average the samples.
  g.msaa.sampleCount = pick_msaa();
  create_scene_targets();

  // Slot 0 of the texture heap: 1x1 white, sampled by anything not yet supported.
  g.white = g.device->createTexture(RenderTextureDesc::Texture2D(1, 1, 1, RenderFormat::R8G8B8A8_UNORM));
  {
    const uint64_t off = upload_alloc(256, 512);
    std::memset(g.upload_ptr + off, 0xFF, 4);
    g.cmd->begin();
    g.cmd->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(g.white.get(), RenderTextureLayout::COPY_DEST));
    g.cmd->copyTextureRegion(
        RenderTextureCopyLocation::Subresource(g.white.get()),
        RenderTextureCopyLocation::PlacedFootprint(g.upload.get(), RenderFormat::R8G8B8A8_UNORM, 1, 1, 1, 64, off));
    g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(g.white.get(), RenderTextureLayout::SHADER_READ));
    g.cmd->end();
    const RenderCommandList* l = g.cmd;
    g.queue->executeCommandLists(&l, 1, nullptr, 0, nullptr, 0, g.fence);
    g.queue->waitForCommandFence(g.fence);
    g.upload_used = 0;
  }
  for (uint32_t i = 0; i < kTextureSlots; ++i) g.textures->setTexture(i, g.white.get(), RenderTextureLayout::SHADER_READ);
  // A 1x1 white cube map: a cube sampler with no cube texture.
  const auto make_cube = [](std::unique_ptr<RenderTexture>& tex, std::unique_ptr<RenderTextureView>& view,
                            uint32_t& slot, uint8_t value) {
    tex = g.device->createTexture(RenderTextureDesc::Texture(RenderTextureDimension::TEXTURE_2D, 1, 1, 1, 1, 6,
                                                             RenderFormat::R8G8B8A8_UNORM, RenderTextureFlag::CUBE));
    RenderTextureViewDesc vd = RenderTextureViewDesc::TextureCube(RenderFormat::R8G8B8A8_UNORM);
    vd.arraySize = 6;
    vd.mipLevels = 1;
    view = tex->createTextureView(vd);
    const uint64_t off = upload_alloc(256, 512);
    std::memset(g.upload_ptr + off, value, 4);
    g.cmd->begin();
    g.cmd->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(tex.get(), RenderTextureLayout::COPY_DEST));
    for (uint32_t face = 0; face < 6; ++face)
      g.cmd->copyTextureRegion(
          RenderTextureCopyLocation::Subresource(tex.get(), 0, face),
          RenderTextureCopyLocation::PlacedFootprint(g.upload.get(), RenderFormat::R8G8B8A8_UNORM, 1, 1, 1, 64, off));
    g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(tex.get(), RenderTextureLayout::SHADER_READ));
    g.cmd->end();
    const RenderCommandList* l = g.cmd;
    g.queue->executeCommandLists(&l, 1, nullptr, 0, nullptr, 0, g.fence);
    g.queue->waitForCommandFence(g.fence);
    g.upload_used = 0;
    slot = alloc_texture_slot();
    g.textures->setTexture(slot, tex.get(), RenderTextureLayout::SHADER_READ, view.get());
  };
  make_cube(g.white_cube, g.white_cube_view, g.white_cube_slot, 0xFF);

  REXKRNL_INFO("PDNATIVE {} device up, frames go to the SDK presenter", g_vulkan ? "Vulkan" : "D3D12");
  std::thread(warm_pipelines).detach();
  return true;
}


// The scene's sample count from gpu_native_msaa (1, 2 or 4), as far as the GPU
// supports it for both the colour and depth formats.
RenderSampleCounts pick_msaa() {
  const int32_t want = REXCVAR_GET(gpu_native_msaa);
  const RenderSampleCounts supported = g.device->getSampleCountsSupported(kSceneFormat) &
                                       g.device->getSampleCountsSupported(RenderFormat::D32_FLOAT);
  for (RenderSampleCounts c : {RenderSampleCount::COUNT_4, RenderSampleCount::COUNT_2})
    if (want >= int32_t(c) && (supported & c)) return c;
  return RenderSampleCount::COUNT_1;
}

// The scene colour and depth targets at the current size and sample count.
void create_scene_targets() {
  g.scene = g.device->createTexture(RenderTextureDesc::ColorTarget(g_scene_w, g_scene_h, kSceneFormat, g.msaa));
  // Typeless so the depth resolve can read it (D32_FLOAT depth view, R32_FLOAT shader view).
  // (Vulkan samples a D32 depth image directly.)
  g.scene_depth = g.device->createTexture(RenderTextureDesc::DepthTarget(
      g_scene_w, g_scene_h, g_vulkan ? RenderFormat::D32_FLOAT : RenderFormat::R32_TYPELESS, g.msaa));
  const RenderTexture* sc = g.scene.get();
  g.scene_fb = g.device->createFramebuffer(RenderFramebufferDesc(&sc, 1, g.scene_depth.get()));
}

// --- shaders ----------------------------------------------------------------

// Rebuilds the contiguous container (virtual part + physical part) exactly as
// the probe saved it, so the hash matches the translated cache.
bool container_at(uint32_t container, uint32_t physical, std::vector<uint8_t>& out) {
  const uint32_t flags = g32(container), vsize = g32(container + 4), psize = g32(container + 8);
  if ((flags & 0xFFFFFF00u) != 0x102A1100u || vsize < 36 || vsize > 65536 || psize > 65536) return false;
  out.resize(vsize + psize);
  std::memcpy(out.data(), gmem() + container, vsize);
  std::memcpy(out.data() + vsize, gmem() + (physical ? physical : container + vsize), psize);
  return true;
}

// The blob a shader was created from (it may since have been freed: then the
// copy kept in the object, with its microcode at the object's GPU address).
bool container_bytes(uint32_t object, bool vertex, std::vector<uint8_t>& out) {
  const auto created = g.created_blobs.find(object);
  if (created != g.created_blobs.end() && container_at(created->second, 0, out)) return true;
  return container_at(object + (vertex ? 872 : 40), gpu_view(g32(object + (vertex ? 32 : 24))), out);
}


// The float registers (c0-c255) a shader's constant table declares, as a mask: the container's
// D3DXSHADER_CONSTANTTABLE (at the offset in its header's fifth word; XenosRecomp's
// constant_table.h), which lists the constants the compiled shader uses. Frame Smoothing looks
// only at these: the game uploads a whole block per draw, and a register the shader doesn't
// declare holds whatever an earlier draw left there - Defection's room shader (A417354D6000769D)
// declares c0, c1 and c250 and nothing else, yet its c2-c9 "turned" whenever the gun or a model
// drawn before it moved (2026-12-08). False (mask left all set) when the table can't be read.
bool declared_float_regs(const std::vector<uint8_t>& blob, uint64_t (&mask)[4], std::string* names = nullptr,
                         MatArrays* arrays = nullptr) {
  auto be32 = [&](size_t o) { return __builtin_bswap32(*reinterpret_cast<const uint32_t*>(&blob[o])); };
  auto be16 = [&](size_t o) { return uint16_t(blob[o] << 8 | blob[o + 1]); };
  if (blob.size() < 36) return false;
  const size_t table = size_t(be32(16)) + 4;  // (past the table container's own size word)
  if (table + 28 > blob.size()) return false;
  const uint32_t count = be32(table + 12), info = be32(table + 16);
  if (count > 1024 || table + size_t(info) + size_t(count) * 20 > blob.size()) return false;
  uint64_t m[4] = {};
  for (uint32_t i = 0; i < count; ++i) {
    const size_t c = table + info + size_t(i) * 20;
    if (be16(c + 4) != 2) continue;  // RegisterSet::Float4
    const uint32_t reg = be16(c + 6), n = be16(c + 8);
    for (uint32_t r = reg; r < reg + n && r < 256; ++r) m[r >> 6] |= 1ull << (r & 63);
    // An array of matrices: its type info (D3DXSHADER_TYPEINFO, at the offset in the entry's fourth
    // word: class, type, rows, columns, elements), class 2 (rows: a register a row) or 3 (columns: a
    // register a column), 3 or 4 registers an element, 2+ elements (the registers may cover fewer
    // than declared: only those used are given).
    if (arrays && arrays->n < MatArrays::kMax && n >= 6 && table + be32(c + 12) + 10 <= blob.size()) {
      const size_t ti = table + be32(c + 12);
      const uint32_t cls = be16(ti), rows = be16(ti + 4), cols = be16(ti + 6), elements = be16(ti + 8);
      const uint32_t k = cls == 2 ? rows : cls == 3 ? cols : 0;
      if ((k == 3 || k == 4) && elements > 1 && n >= 2 * k && reg + n <= 256) {
        arrays->base[arrays->n] = uint16_t(reg);
        arrays->count[arrays->n] = uint16_t(n / k * k);
        arrays->rows[arrays->n] = uint8_t(k);
        ++arrays->n;
      }
      if (names && elements > 1) *names += fmt::format(" (class {} {}x{} x{}{})", cls, rows, cols, elements,
                                                     (k == 3 || k == 4) ? fmt::format(": {} a matrix", k) : std::string());
    }
    if (names) {
      const size_t at = table + be32(c);
      std::string name;
      for (size_t j = at; j < blob.size() && blob[j] && name.size() < 40; ++j) name += char(blob[j]);
      *names += fmt::format(" {} c{}{}", name, reg, n > 1 ? fmt::format("+{}", n) : "");
    }
  }
  std::memcpy(mask, m, sizeof(m));
  return true;
}

// A vertex shader's texture samplers, from its constant table (register set 3): bit n =
// sampler n, which D3D binds as fetch constant 16 + n (D3DVERTEXTEXTURESAMPLER0 + n). The
// remaster's damage shader (a destroyed object's crumple) samples a noise texture there
// (issue #45).
uint8_t vertex_texture_samplers(const std::vector<uint8_t>& blob) {
  auto be32 = [&](size_t o) { return __builtin_bswap32(*reinterpret_cast<const uint32_t*>(&blob[o])); };
  auto be16 = [&](size_t o) { return uint16_t(blob[o] << 8 | blob[o + 1]); };
  if (blob.size() < 36) return 0;
  const size_t table = size_t(be32(16)) + 4;
  if (table + 28 > blob.size()) return 0;
  const uint32_t count = be32(table + 12), info = be32(table + 16);
  if (count > 1024 || table + size_t(info) + size_t(count) * 20 > blob.size()) return 0;
  uint8_t mask = 0;
  for (uint32_t i = 0; i < count; ++i) {
    const size_t c = table + info + size_t(i) * 20;
    if (be16(c + 4) != 3) continue;  // RegisterSet::Sampler
    const uint32_t reg = be16(c + 6), n = std::max<uint32_t>(1, be16(c + 8));
    for (uint32_t r = reg; r < reg + n && r < 4; ++r) mask |= uint8_t(1u << r);
  }
  return mask;
}

// Vertex shaders registered with XGRegisterVertexShader carry their own vertex
// fetch: each vertex element (usage, index, microcode address) points at a
// vfetch instruction giving the fetch constant slot, offset, stride and format
// (layout as XenosRecomp's VertexFetchInstruction). Mini fetches reuse the
// previous full fetch's slot and stride.
// live_micro: guest address of the microcode the GPU runs (D3D patches the
// vfetch format/stride/offset there when a declaration is bound; boot shaders'
// original blobs keep zeroed templates). 0 = use the container's own copy.
void parse_vertex_inputs(const std::vector<uint8_t>& blob, HostShader& hs, uint32_t live_micro = 0) {
  auto be = [&](size_t o) { return o + 4 <= blob.size() ? __builtin_bswap32(*reinterpret_cast<const uint32_t*>(&blob[o])) : 0u; };
  const uint32_t vsize = be(4), shader = be(24);
  const uint32_t phys_off = be(shader), field18 = be(shader + 24), count = be(shader + 28);
  const size_t micro = size_t(vsize) + phys_off;
  auto mc = [&](size_t o) { return live_micro ? g32(live_micro + uint32_t(o - micro)) : be(o); };
  hs.inputs.clear();
  hs.strides.clear();
  uint16_t last_slot = 0;
  uint32_t last_stride = 0;
  for (uint32_t i = 0; i < count && i < 32; ++i) {
    const uint32_t e = be(shader + 36 + (field18 + i) * 4);
    const uint32_t address = e & 0xFFF, usage = (e >> 12) & 0xF, index = (e >> 16) & 0xF;
    const size_t at = micro + size_t(address) * 12;
    const uint32_t d0 = mc(at), d1 = mc(at + 4), d2 = mc(at + 8);
    if ((d0 & 0x1F) != 0) continue;  // not a vertex fetch
    const bool mini = (d1 >> 30) & 1;
    if (!mini) {
      last_slot = uint16_t(((d0 >> 20) & 0x1F) * 3 + ((d0 >> 25) & 3));
      last_stride = (d2 & 0xFF) * 4;
    }
    const int32_t offset = (int32_t(d2 << 1) >> 9) * 4;
    // d1: bit 12 signed (format_comp_all), bit 13 integer (num_format_all);
    // bit 14 is only the signed rounding mode.
    const uint32_t type = ((d1 >> 16) & 0x3F) | (((d1 >> 12) & 1) << 8) | (((d1 >> 13) & 1) << 9);
    const int8_t exp = int8_t(int32_t((d1 >> 24) & 0x3F) << 26 >> 26);
    const uint16_t templ = uint16_t(be(at + 4) & 0xFFF), live = uint16_t(d1 & 0xFFF);
    hs.inputs.push_back({last_slot, uint16_t(offset), type, uint8_t(usage), uint8_t(index), exp,
                         (templ == kIdentitySwizzle || templ == 0) && live ? live : kIdentitySwizzle});
    hs.strides[last_slot] = last_stride;
  }
}

// <hash>.vs|ps.final.dxil (boot shaders translated locally may lack the kind)
// and its .cbsize from the shader cache.
RenderShader* load_cached_shader(HostShader& hs, bool vertex) {
  const std::wstring& dir = pd::native_shaders::CacheDir();
  wchar_t name[64];
  for (const wchar_t* kind : {vertex ? L"vs." : L"ps.", L""}) {
    // (%ls: a wide string in a wide format on every system; %s is one only on Windows.)
    swprintf(name, 64, L"\\%016llX.%ls%ls", static_cast<unsigned long long>(hs.hash), kind,
             pd::native_shaders::FinalExtension());
    FILE* f = _wfopen((dir + name).c_str(), L"rb");
    if (!f) continue;
    std::fseek(f, 0, SEEK_END);
    std::vector<uint8_t> dxil(static_cast<size_t>(std::ftell(f)));
    std::fseek(f, 0, SEEK_SET);
    std::fread(dxil.data(), 1, dxil.size(), f);
    std::fclose(f);
    hs.shader = g.device->createShader(dxil.data(), dxil.size(), "main",
                                       g_vulkan ? RenderShaderFormat::SPIRV : RenderShaderFormat::DXIL);
    if (!hs.shader) continue;
    hs.cb_bytes = vertex ? 4096 : 3584;
    std::wstring cb = dir + name;
    cb.replace(cb.rfind(L"final."), std::wstring(pd::native_shaders::FinalExtension()).size(), L"cbsize");
    if (FILE* c = _wfopen(cb.c_str(), L"rb")) {
      unsigned v = 0;
      if (std::fscanf(c, "%u", &v) == 1) hs.cb_bytes = std::min<uint32_t>(v, hs.cb_bytes);
      std::fclose(c);
    }
    return hs.shader.get();
  }
  return nullptr;
}

// Level shaders are registered in place while the level loads, and their
// microcode streams in a little later. Once an object's bytes read the same
// two frames running, its translation starts (pd::native_shaders::Request does
// nothing for one already cached), so a first run translates a level's shaders
// during its loading instead of at their first draw. A shader drawn before
// that is translated then, as before; the hash is the same either way.
void warm_registered_shaders() {
  for (auto it = g.warm.begin(); it != g.warm.end();) {
    auto& [object, w] = *it;
    std::vector<uint8_t> blob;
    if (g.frames - w.frame > 600 || !container_bytes(object, w.vertex, blob)) {
      if (g.frames - w.frame > 600) it = g.warm.erase(it); else ++it;
      continue;
    }
    // Microcode not streamed in yet: all zeros past the container's header.
    const uint32_t vsize = (uint32_t(blob[4]) << 24) | (uint32_t(blob[5]) << 16) | (uint32_t(blob[6]) << 8) | blob[7];
    bool filled = false;
    for (size_t i = vsize; i < blob.size() && !filled; ++i) filled = blob[i] != 0;
    const uint64_t hash = fnv1a(blob.data(), blob.size());
    if (!filled || hash != w.last_hash) {
      w.last_hash = hash;
      ++it;
      continue;
    }
    pd::native_shaders::Request(hash, std::move(blob));
    ++g.warm_requested;
    it = g.warm.erase(it);
  }
}

// A shader the game just created: start translating it if it isn't cached,
// so it is usually ready by the time a draw needs it.
void request_translation(uint32_t object, bool vertex) {
  std::vector<uint8_t> blob;
  if (!container_bytes(object, vertex, blob)) return;
  const uint64_t hash = fnv1a(blob.data(), blob.size());  // before the move: argument order is unspecified
  pd::native_shaders::Request(hash, std::move(blob));
}

RenderShader* host_shader(uint32_t object, bool vertex) {
  if (!object) return nullptr;
  HostShader& hs = g.shaders[object];
  if (hs.shader) return hs.shader.get();
  if (hs.missing) return nullptr;
  std::vector<uint8_t> blob;
  // Not cached as missing: the post-process PS is bound on frame 1 before its
  // container is filled in, and becomes valid a few frames later.
  if (!container_bytes(object, vertex, blob)) return nullptr;
  hs.hash = fnv1a(blob.data(), blob.size());
  if (vertex) {
    parse_vertex_inputs(blob, hs);
    hs.container = blob;
    hs.vtex = vertex_texture_samplers(blob);
    if (hs.vtex) REXKRNL_INFO("PDNATIVE vs {:016X} samples textures (vertex samplers {:X})", hs.hash, hs.vtex);
    std::string names;
    if (!declared_float_regs(blob, hs.regs, &names, &hs.arrays))
      REXKRNL_WARN("PDNATIVE vs {:016X}: no constant table read (Frame Smoothing looks at every register)", hs.hash);
    else if (REXCVAR_GET(gpu_native_interp_debug))
      REXKRNL_INFO("PDNATIVE vs {:016X} declares{}", hs.hash, names);
  }
  // From the cache (native_shaders); a shader not there yet is translated now
  // (usually already started when the game created it, see request_translation)
  // and this draw waits for it, so nothing is drawn with pieces missing.
  for (int attempt = 0; attempt < 2; ++attempt) {
    if (RenderShader* shader = load_cached_shader(hs, vertex)) return shader;
    if (attempt == 0) {
      pd::native_shaders::Request(hs.hash, blob);
      if (!pd::native_shaders::Wait(hs.hash)) break;
    }
  }
  hs.missing = true;
  if (!REXCVAR_GET(gpu_native_translate)) {
    // Leave the container for the local translation step (native/translate_shaders.ps1).
    const std::wstring missing = pd::native_shaders::CacheDir() + L"\\missing";
    CreateDirectoryW(missing.c_str(), nullptr);
    wchar_t name[64];
    swprintf(name, 64, L"\\%016llX.%ls.bin", static_cast<unsigned long long>(hs.hash), vertex ? L"vs" : L"ps");
    if (FILE* f = _wfopen((missing + name).c_str(), L"wb")) {
      std::fwrite(blob.data(), 1, blob.size(), f);
      std::fclose(f);
    }
  }
  REXKRNL_WARN("PDNATIVE no shader {:016X} ({}) for object {:08X} ({} bytes)", hs.hash, vertex ? "vs" : "ps", object,
               blob.size());
  return nullptr;
}

// --- vertex input -----------------------------------------------------------

const char* kSemantics[] = {"POSITION", "BLENDWEIGHT", "BLENDINDICES", "NORMAL", "PSIZE", "TEXCOORD",
                            "TANGENT", "BINORMAL", "TESSFACTOR", "POSITIONT", "COLOR", "FOG", "DEPTH",
                            "SAMPLE"};


// D3DDECLTYPE on Xbox 360: low 6 bits = Xenos vertex format, bit 8 = signed,
// bit 9 = integer (not normalised); the rest is the component swizzle, which
// the vertex fetch in the microcode applies itself.
RenderFormat element_format(uint32_t type, uint32_t& component_bytes) {
  const uint32_t fmt = type & 0x3F;
  const bool sign = (type >> 8) & 1, integer = (type >> 9) & 1;
  component_bytes = 4;
  switch (fmt) {
    case 6: component_bytes = 1;
      return integer ? (sign ? RenderFormat::R8G8B8A8_SINT : RenderFormat::R8G8B8A8_UINT)
                     : (sign ? RenderFormat::R8G8B8A8_SNORM : RenderFormat::R8G8B8A8_UNORM);
    case 25: component_bytes = 2;
      return integer ? (sign ? RenderFormat::R16G16_SINT : RenderFormat::R16G16_UINT)
                     : (sign ? RenderFormat::R16G16_SNORM : RenderFormat::R16G16_UNORM);
    case 26: component_bytes = 2;
      return integer ? (sign ? RenderFormat::R16G16B16A16_SINT : RenderFormat::R16G16B16A16_UINT)
                     : (sign ? RenderFormat::R16G16B16A16_SNORM : RenderFormat::R16G16B16A16_UNORM);
    case 31: component_bytes = 2; return RenderFormat::R16G16_FLOAT;
    case 32: component_bytes = 2; return RenderFormat::R16G16B16A16_FLOAT;
    case 36: return RenderFormat::R32_FLOAT;
    case 37: return RenderFormat::R32G32_FLOAT;
    case 38: return RenderFormat::R32G32B32A32_FLOAT;
    case 57: return RenderFormat::R32G32B32_FLOAT;
    case 7: return RenderFormat::UNKNOWN;  // 2:10:10:10 - Plume has no such format yet
    default: return RenderFormat::UNKNOWN;
  }
}

std::vector<Element> read_decl(uint32_t decl) {
  std::vector<Element> els;
  if (!decl) return els;
  const uint32_t n = std::min<uint32_t>(g32(decl + 24), 32);
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t e = decl + 52 + i * 12;
    Element el{g16(e), g16(e + 2), g32(e + 4), gmem()[e + 9], gmem()[e + 10]};
    if (el.stream == 0xFF) break;
    // D3DDECLTYPE carries the component swizzle in bits 10-21 (3 bits each:
    // FLOAT3 = x,y,z,1; FLOAT2 = x,y,0,1; D3DCOLOR = z,y,x,w), which D3D writes
    // into the vfetch it patches; decoded here instead.
    if (const uint16_t sw = uint16_t((el.type >> 10) & 0xFFF)) el.swizzle = sw;
    els.push_back(el);
  }
  return els;
}

// Vertex decoding, done on the CPU the way the Xenos vertex fetch does it: read
// the dwords with the fetch constant's endian mode (0 none, 1 8in16, 2 8in32,
// 3 16in32), take components from the low bits up, then normalise (or not,
// for integer formats), apply the sign and scale by 2^exp. Every element is
// written as 16 bytes: float4, or for XenosRecomp's uint4 inputs (BLENDINDICES,
// NORMAL, TANGENT, BINORMAL) the raw bits (float formats as asuint, packed
// 11:11:10 normals as the dword in .x with spec bit 0).
struct Source {
  uint32_t addr = 0, stride = 0, endian = 2;
};

// 16-bit pairs. Vertex buffers follow the fetch constant's swap as is, but the
// game's own memory passed to DrawVerticesUP / Begin+EndVertices has the first
// value as X (the menu font's U and V came out crossed): those sources carry
// endian bit 2, which swaps the halves back.
inline uint32_t fetch_pair(uint32_t addr, uint32_t endian);

inline uint32_t fetch_dword(uint32_t addr, uint32_t endian) {
  uint32_t w;
  std::memcpy(&w, gmem() + addr, 4);
  switch (endian & 3) {
    case 1: return ((w & 0x00FF00FFu) << 8) | ((w >> 8) & 0x00FF00FFu);
    case 2: return __builtin_bswap32(w);
    case 3: return (w << 16) | (w >> 16);
    default: return w;
  }
}

inline bool uint_usage(uint8_t usage) { return usage == 2 || usage == 3 || usage == 6 || usage == 7; }

float half_to_float(uint16_t h) {
  const uint32_t sign = uint32_t(h & 0x8000) << 16, e = (h >> 10) & 0x1F, m = h & 0x3FF;
  uint32_t bits;
  if (e == 0) {
    if (m == 0) bits = sign;
    else { float f = std::ldexp(float(m), -24); std::memcpy(&bits, &f, 4); bits |= sign; }
  } else if (e == 31) bits = sign | 0x7F800000u | (m << 13);
  else bits = sign | ((e + 112) << 23) | (m << 13);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}

inline uint32_t fetch_pair(uint32_t addr, uint32_t endian) {
  const uint32_t w = fetch_dword(addr, endian);
  return (endian & 4) ? (w << 16) | (w >> 16) : w;
}

// Host vertex format per element: as small as the source allows (a vertex
// used to be 16 bytes per element: ~100 MB of cached vertices in Dam).
enum class HostKind : uint8_t { kRecord, kF32, kU32, kU8x4, kU16x2, kU16x4, kRaw };
struct HostFmt {
  RenderFormat format;
  uint32_t size;
  HostKind kind;
};

HostFmt host_format(const Element& el) {
  const uint32_t fmt = el.type & 0x3F;
  const bool sign = (el.type >> 8) & 1, integer = (el.type >> 9) & 1, plain = !integer && el.exp == 0;
  if (uint_usage(el.usage)) {
    if ((fmt == 16 || fmt == 17) && el.usage != 2) return {RenderFormat::R32_UINT, 4, HostKind::kU32};  // shader reads .x
    if (el.usage == 2 && fmt == 6) return {RenderFormat::R8G8B8A8_UINT, 4, HostKind::kU8x4};
    return {RenderFormat::R32G32B32A32_UINT, 16, HostKind::kRecord};
  }
  switch (fmt) {
    case 57: return {RenderFormat::R32G32B32_FLOAT, 12, HostKind::kF32};
    case 37: return {RenderFormat::R32G32_FLOAT, 8, HostKind::kF32};
    case 36: return {RenderFormat::R32_FLOAT, 4, HostKind::kF32};
    case 6:
      if (plain) return {sign ? RenderFormat::R8G8B8A8_SNORM : RenderFormat::R8G8B8A8_UNORM, 4, HostKind::kU8x4};
      break;
    case 25:
      if (plain) return {sign ? RenderFormat::R16G16_SNORM : RenderFormat::R16G16_UNORM, 4, HostKind::kU16x2};
      return {RenderFormat::R32G32_FLOAT, 8, HostKind::kF32};
    case 26:
      if (plain) return {sign ? RenderFormat::R16G16B16A16_SNORM : RenderFormat::R16G16B16A16_UNORM, 8, HostKind::kU16x4};
      break;
    case 31: return {RenderFormat::R16G16_FLOAT, 4, HostKind::kRaw};
    case 32: return {RenderFormat::R16G16B16A16_FLOAT, 8, HostKind::kRaw};
    default: break;
  }
  return {RenderFormat::R32G32B32A32_FLOAT, 16, HostKind::kRecord};
}

void decode_element(const Element& el, uint32_t addr, uint32_t endian, uint8_t* out, const HostFmt& hf) {
  const uint32_t fmt = el.type & 0x3F;
  const bool sign = (el.type >> 8) & 1, integer = (el.type >> 9) & 1;
  const float scale = std::ldexp(1.0f, el.exp);
  float f[4] = {0, 0, 0, 1};
  uint32_t u[4] = {0, 0, 0, 1};
  bool is_float = false;
  auto fixed = [&](uint32_t raw, int bits, int c) {
    int64_t v = raw;
    if (sign && ((raw >> (bits - 1)) & 1)) v -= int64_t(1) << bits;
    u[c] = uint32_t(v);
    float x = float(v);
    if (!integer) x = sign ? std::max(x / float((1 << (bits - 1)) - 1), -1.0f) : x / float((int64_t(1) << bits) - 1);
    f[c] = x * scale;
  };
  switch (fmt) {
    case 6: { const uint32_t w = fetch_dword(addr, endian); for (int c = 0; c < 4; ++c) fixed((w >> (8 * c)) & 0xFF, 8, c); break; }
    case 7: { const uint32_t w = fetch_dword(addr, endian);
      fixed(w & 0x3FF, 10, 0); fixed((w >> 10) & 0x3FF, 10, 1); fixed((w >> 20) & 0x3FF, 10, 2); fixed(w >> 30, 2, 3); break; }
    case 16: case 17: { const uint32_t w = fetch_dword(addr, endian);
      if (uint_usage(el.usage)) { u[0] = w; u[1] = u[2] = u[3] = 0; break; }
      fixed(w & 0x7FF, 11, 0); fixed((w >> 11) & 0x7FF, 11, 1); fixed(w >> 22, 10, 2); break; }
    case 25: { const uint32_t w = fetch_pair(addr, endian); fixed(w & 0xFFFF, 16, 0); fixed(w >> 16, 16, 1); break; }
    case 26: { for (int d = 0; d < 2; ++d) { const uint32_t w = fetch_pair(addr + 4 * d, endian);
        fixed(w & 0xFFFF, 16, 2 * d); fixed(w >> 16, 16, 2 * d + 1); } break; }
    case 31: { const uint32_t w = fetch_pair(addr, endian); f[0] = half_to_float(w & 0xFFFF); f[1] = half_to_float(w >> 16);
      u[0] = w; is_float = true; break; }
    case 32: { for (int d = 0; d < 2; ++d) { const uint32_t w = fetch_pair(addr + 4 * d, endian);
        f[2 * d] = half_to_float(w & 0xFFFF); f[2 * d + 1] = half_to_float(w >> 16); u[d] = w; } is_float = true; break; }
    case 36: case 37: case 38: case 57: {
      const int n = fmt == 36 ? 1 : fmt == 37 ? 2 : fmt == 57 ? 3 : 4;
      for (int c = 0; c < n; ++c) { const uint32_t w = fetch_dword(addr + 4 * c, endian); std::memcpy(&f[c], &w, 4); }
      is_float = true; break; }
    default: {
      static uint64_t logged = 0;
      if (fmt < 64 && !(logged & (1ull << fmt))) {
        logged |= 1ull << fmt;
        REXKRNL_WARN("PDNATIVE vertex format {} (type {:08X}, usage {}) not decoded yet", fmt, el.type, el.usage);
      }
      break;
    }
  }
  if (el.swizzle != kIdentitySwizzle) {  // the live vfetch's dst swizzle: 0-3 = x..w, 4 = 0, 5 = 1
    const float sf[4] = {f[0], f[1], f[2], f[3]};
    const uint32_t su[4] = {u[0], u[1], u[2], u[3]};
    for (int c = 0; c < 4; ++c) {
      const uint32_t sel = (el.swizzle >> (3 * c)) & 7;
      if (sel < 4) { f[c] = sf[sel]; u[c] = su[sel]; }
      else if (sel == 4) { f[c] = 0.0f; u[c] = 0; }
      else if (sel == 5) { f[c] = 1.0f; u[c] = 1; }
    }
  }
  switch (hf.kind) {
    case HostKind::kF32: std::memcpy(out, f, hf.size); return;
    case HostKind::kU32: std::memcpy(out, &u[0], 4); return;
    case HostKind::kRaw: std::memcpy(out, u, hf.size); return;
    case HostKind::kU8x4: for (int c = 0; c < 4; ++c) out[c] = uint8_t(u[c]); return;
    case HostKind::kU16x2:
    case HostKind::kU16x4:
      for (uint32_t c = 0; c < hf.size / 2; ++c) { const uint16_t v = uint16_t(u[c]); std::memcpy(out + 2 * c, &v, 2); }
      return;
    case HostKind::kRecord: break;
  }
  if (uint_usage(el.usage)) {
    // Normals, tangents and binormals reach the shader through
    // tfetchR11G11B10, which unpacks 11_11_10 bits (spec bit 0) and otherwise
    // reinterprets the input as floats: every other format goes over as float
    // bits (the Rare logo's 2_10_10_10 normals were arriving as raw integers).
    // Blend indices are used as numbers and stay integers.
    // Perfect Dark's blend indices are floats (FLOAT2): the shader converts
    // the uint4 input by value, so they go over as the numbers they hold.
    const bool packed = fmt == 16 || fmt == 17;
    if (el.usage == 2 && is_float)
      for (int c = 0; c < 4; ++c) u[c] = uint32_t(std::max(0.0f, std::round(f[c])));
    else if (is_float || (el.usage != 2 && !packed))
      for (int c = 0; c < 4; ++c) std::memcpy(&u[c], &f[c], 4);
    std::memcpy(out, u, 16);
  } else {
    std::memcpy(out, f, 16);
  }
}

// Physical address -> a guest address the CPU can read. Physical memory shows
// up through several aliases and not every page is mapped in every one: the
// 0xA0000000 view, the 0xE0000000 view (whose CPU addresses are 4 KB behind
// the physical address), and 0xC0000000. Pick the first whose first and last
// bytes of [phys, phys+size) can be read.
bool readable_seh(uint32_t a, uint32_t b) {
  PD_GUARD_BEGIN
    volatile uint8_t x = gmem()[a];
    volatile uint8_t y = gmem()[b];
    (void)x; (void)y;
  PD_GUARD_FAULT
    return false;
  PD_GUARD_END
  return true;
}

uint32_t cpu_view_of_physical(uint32_t phys, uint32_t size) {
  if (!phys) return 0;
  const uint32_t last = size ? size - 1 : 0;
  for (uint32_t base : {0xA0000000u + phys, 0xE0000000u + phys - 0x1000u, 0xC0000000u + phys})
    if (readable_seh(base, base + last)) return base;
  return 0;
}

// --- guest textures -----------------------------------------------------------
//
// A texture's 24-byte fetch constant sits at +28 in its D3D object (the same
// bytes SetTexture copies into the device). Decoded fields (Xenos layout):
//   d0: bits 10-18 clamp x/y/z, 22-30 pitch / 32 texels, 31 tiled
//   d1: bits 0-5 format, 6-7 endian, 12-31 base address / 4 KB (physical)
//   d2: (2D) bits 0-12 width-1, 13-25 height-1
//   d3: bits 1-12 swizzle (3 bits per component: 0-3 = x,y,z,w, 4 = 0, 5 = 1),
//       19-20 mag filter, 21-22 min filter
//   d5: bits 9-10 dimension (1 = 2D)
// Only the base level of 2D textures is uploaded for now (no mips), converted to
// RGBA8 on the CPU with the swizzle applied, since the translated shaders
// leave the fetch-constant swizzle to the hardware.

// XGAddress2DTiledOffset: texel (block) offset of (x, y) in a tiled surface.
uint32_t tiled_offset(uint32_t x, uint32_t y, uint32_t pitch, uint32_t bpb) {
  const uint32_t aligned = (pitch + 31) & ~31u;
  const uint32_t log_bpp = (bpb >> 2) + ((bpb >> 1) >> (bpb >> 2));
  const uint32_t macro = ((x >> 5) + (y >> 5) * (aligned >> 5)) << (log_bpp + 7);
  const uint32_t micro = ((x & 7) + ((y & 6) << 2)) << log_bpp;
  const uint32_t off = macro + ((micro & ~15u) << 1) + (micro & 15) + ((y & 8) << (3 + log_bpp)) + ((y & 1) << 4);
  return (((off & ~511u) << 3) + ((off & 448) << 2) + (off & 63) + ((y & 16) << 7) +
          (((((y & 8) >> 2) + (x >> 3)) & 3) << 6)) >> log_bpp;
}

struct TexFormat {
  uint32_t bpb, block;  // bytes per block, block size in texels (1 or 4)
};
bool tex_format(uint32_t fmt, TexFormat& f) {
  switch (fmt) {
    case 2: f = {1, 1}; return true;                       // k_8
    case 3: case 4: case 10: case 15: f = {2, 1}; return true;  // 1555, 565, 8_8, 4444
    case 6: f = {4, 1}; return true;                       // 8888
    case 18: f = {8, 4}; return true;                      // DXT1
    case 19: case 20: f = {16, 4}; return true;            // DXT2/3, DXT4/5
    default: return false;
  }
}

inline uint32_t swap_by_endian(uint32_t w, uint32_t endian) {
  switch (endian & 3) {
    case 1: return ((w & 0x00FF00FFu) << 8) | ((w >> 8) & 0x00FF00FFu);
    case 2: return __builtin_bswap32(w);
    case 3: return (w << 16) | (w >> 16);
    default: return w;
  }
}

void rgb565(uint16_t c, uint8_t* o) {
  o[0] = uint8_t(((c >> 11) & 31) * 255 / 31);
  o[1] = uint8_t(((c >> 5) & 63) * 255 / 63);
  o[2] = uint8_t((c & 31) * 255 / 31);
}

// Decodes one block (already endian-swapped to little-endian) into RGBA texels
// laid out as x,y,z,w components (Xenos component order: x = lowest bits).
void decode_block(uint32_t fmt, const uint8_t* b, uint8_t out[16][4]) {
  switch (fmt) {
    case 2: out[0][0] = out[0][1] = out[0][2] = out[0][3] = b[0]; break;
    case 10: out[0][0] = b[0]; out[0][1] = b[1]; out[0][2] = 0; out[0][3] = 255; break;
    case 4: { uint16_t c = uint16_t(b[0] | b[1] << 8); out[0][2] = uint8_t((c & 31) * 255 / 31);
      out[0][1] = uint8_t(((c >> 5) & 63) * 255 / 63); out[0][0] = uint8_t(((c >> 11) & 31) * 255 / 31); out[0][3] = 255; break; }
    case 3: { uint16_t c = uint16_t(b[0] | b[1] << 8); out[0][0] = uint8_t((c & 31) * 255 / 31);
      out[0][1] = uint8_t(((c >> 5) & 31) * 255 / 31); out[0][2] = uint8_t(((c >> 10) & 31) * 255 / 31); out[0][3] = (c >> 15) ? 255 : 0; break; }
    case 15: { uint16_t c = uint16_t(b[0] | b[1] << 8);
      for (int k = 0; k < 4; ++k) out[0][k] = uint8_t(((c >> (4 * k)) & 15) * 17); break; }
    case 6: for (int k = 0; k < 4; ++k) out[0][k] = b[k]; break;
    case 18: case 19: case 20: {
      const uint8_t* cb = fmt == 18 ? b : b + 8;
      uint8_t pal[4][4];
      const uint16_t c0 = uint16_t(cb[0] | cb[1] << 8), c1 = uint16_t(cb[2] | cb[3] << 8);
      rgb565(c0, pal[0]); rgb565(c1, pal[1]);
      pal[0][3] = pal[1][3] = pal[2][3] = pal[3][3] = 255;
      if (fmt != 18 || c0 > c1) {
        for (int k = 0; k < 3; ++k) { pal[2][k] = uint8_t((2 * pal[0][k] + pal[1][k]) / 3); pal[3][k] = uint8_t((pal[0][k] + 2 * pal[1][k]) / 3); }
      } else {
        for (int k = 0; k < 3; ++k) { pal[2][k] = uint8_t((pal[0][k] + pal[1][k]) / 2); pal[3][k] = 0; }
        pal[3][3] = 0;
      }
      const uint32_t bits = uint32_t(cb[4]) | uint32_t(cb[5]) << 8 | uint32_t(cb[6]) << 16 | uint32_t(cb[7]) << 24;
      for (int t = 0; t < 16; ++t) std::memcpy(out[t], pal[(bits >> (2 * t)) & 3], 4);
      if (fmt == 19) {
        for (int t = 0; t < 16; ++t) out[t][3] = uint8_t(((b[t / 2] >> (4 * (t & 1))) & 15) * 17);
      } else if (fmt == 20) {
        uint8_t a[8] = {b[0], b[1]};
        if (a[0] > a[1]) for (int k = 2; k < 8; ++k) a[k] = uint8_t(((8 - k) * a[0] + (k - 1) * a[1]) / 7);
        else { for (int k = 2; k < 6; ++k) a[k] = uint8_t(((6 - k) * a[0] + (k - 1) * a[1]) / 5); a[6] = 0; a[7] = 255; }
        uint64_t ab = 0;
        for (int k = 0; k < 6; ++k) ab |= uint64_t(b[2 + k]) << (8 * k);
        for (int t = 0; t < 16; ++t) out[t][3] = a[(ab >> (3 * t)) & 7];
      }
      break;
    }
  }
}

// Decodes a whole 2D level into RGBA8 (with the swizzle); false on a fault.
bool decode_texture_seh(uint32_t addr, uint32_t fmt, uint32_t endian, bool tiled, uint32_t width, uint32_t height,
                        uint32_t pitch, uint32_t swizzle, uint8_t* out, uint32_t row_bytes, uint32_t ox = 0,
                        uint32_t oy = 0) {
  TexFormat tf;
  if (!tex_format(fmt, tf)) return false;
  const uint32_t bw = (width + tf.block - 1) / tf.block, bh = (height + tf.block - 1) / tf.block;
  const uint32_t pitch_blocks = std::max<uint32_t>(pitch / tf.block, bw);
  PD_GUARD_BEGIN
    for (uint32_t by = 0; by < bh; ++by) {
      for (uint32_t bx = 0; bx < bw; ++bx) {
        const uint32_t idx = tiled ? tiled_offset(bx + ox, by + oy, pitch_blocks, tf.bpb)
                                   : (by + oy) * pitch_blocks + bx + ox;
        uint8_t raw[16];
        std::memcpy(raw, gmem() + addr + idx * tf.bpb, tf.bpb);
        for (uint32_t k = 0; k + 3 < tf.bpb + 3 && k < tf.bpb; k += 4) {
          uint32_t w = 0;
          std::memcpy(&w, raw + k, std::min<uint32_t>(4, tf.bpb - k));
          w = tf.bpb >= 4 ? swap_by_endian(w, endian) : (endian == 1 || endian == 2 ? ((w & 0xFF) << 8 | (w >> 8 & 0xFF)) : w);
          std::memcpy(raw + k, &w, std::min<uint32_t>(4, tf.bpb - k));
        }
        uint8_t texels[16][4];
        decode_block(fmt, raw, texels);
        const uint32_t n = tf.block;
        for (uint32_t ty = 0; ty < n; ++ty)
          for (uint32_t tx = 0; tx < n; ++tx) {
            const uint32_t x = bx * n + tx, y = by * n + ty;
            if (x >= width || y >= height) continue;
            const uint8_t* src = texels[ty * n + tx];
            uint8_t* dst = out + size_t(y) * row_bytes + size_t(x) * 4;
            for (int c = 0; c < 4; ++c) {
              const uint32_t sel = (swizzle >> (3 * c)) & 7;
              dst[c] = sel < 4 ? src[sel] : sel == 4 ? 0 : 255;
            }
          }
      }
    }
  PD_GUARD_FAULT
    return false;
  PD_GUARD_END
  return true;
}

// Debug: decoded RGBA texture -> <exe>\native_textures\<object>_f<fmt>_<w>x<h>.bmp.
void dump_texture(uint32_t tex, uint32_t fmt, uint32_t width, uint32_t height, const uint8_t* rgba, uint32_t row_bytes) {
  const std::wstring dir = exe_dir() + L"\\native_textures";
  CreateDirectoryW(dir.c_str(), nullptr);
  wchar_t name[96];
  swprintf(name, 96, L"\\%08X_f%u_%ux%u.bmp", tex, fmt, width, height);
  FILE* f = _wfopen((dir + name).c_str(), L"wb");
  if (!f) return;
  const uint32_t image = width * height * 4;
  uint8_t h[54] = {'B', 'M'};
  auto put = [&](int at, uint32_t v) { std::memcpy(h + at, &v, 4); };
  put(2, 54 + image); put(10, 54); put(14, 40); put(18, width); put(22, uint32_t(-int32_t(height)));
  h[26] = 1; h[28] = 32; put(34, image);
  std::fwrite(h, 1, 54, f);
  std::vector<uint8_t> row(width * 4);
  for (uint32_t y = 0; y < height; ++y) {
    const uint8_t* src = rgba + size_t(y) * row_bytes;
    for (uint32_t x = 0; x < width; ++x) {
      row[x * 4 + 0] = src[x * 4 + 2]; row[x * 4 + 1] = src[x * 4 + 1];
      row[x * 4 + 2] = src[x * 4 + 0]; row[x * 4 + 3] = src[x * 4 + 3];
    }
    std::fwrite(row.data(), 1, row.size(), f);
  }
  std::fclose(f);
}

// Packed mips (fetch dword 5 bit 11): a base level whose shorter side (rounded
// up to a power of two) is 16 texels or less lies inside the 32x32 mip-tail
// tile, 16 texels across (taller than wide or square) or down (wider), as in
// the SDK's TextureInfo::GetPackedTileOffset. Offsets are in blocks.
void packed_base_offset(const uint32_t* f, uint32_t width, uint32_t height, uint32_t block, uint32_t& ox, uint32_t& oy) {
  ox = oy = 0;
  if (!((f[5] >> 11) & 1)) return;
  const auto log2_ceil = [](uint32_t v) { uint32_t l = 0; while ((1u << l) < v) ++l; return l; };
  const uint32_t lw = log2_ceil(width), lh = log2_ceil(height);
  if (std::min(lw, lh) > 4) return;
  if (lw > lh) oy = 16 / block; else ox = 16 / block;
}

// Untiles one level of DXT blocks into rows of `row_pitch` bytes, swapping
// each 16-bit word (DXT data is 8in16): the result is a little-endian BCn level.
bool untile_blocks_seh(uint32_t addr, uint32_t endian, bool tiled, uint32_t bw, uint32_t bh, uint32_t pitch_blocks,
                       uint32_t bpb, uint8_t* out, uint32_t row_pitch, uint32_t ox = 0, uint32_t oy = 0) {
  PD_GUARD_BEGIN
    for (uint32_t by = 0; by < bh; ++by) {
      uint8_t* row = out + size_t(by) * row_pitch;
      for (uint32_t bx = 0; bx < bw; ++bx) {
        const uint32_t idx = tiled ? tiled_offset(bx + ox, by + oy, pitch_blocks, bpb) : (by + oy) * pitch_blocks + bx + ox;
        const uint8_t* src = gmem() + addr + size_t(idx) * bpb;
        uint8_t* dst = row + size_t(bx) * bpb;
        if (endian == 1 || endian == 2)
          for (uint32_t k = 0; k < bpb; k += 2) { dst[k] = src[k + 1]; dst[k + 1] = src[k]; }
        else
          std::memcpy(dst, src, bpb);
      }
    }
  PD_GUARD_FAULT
    return false;
  PD_GUARD_END
  return true;
}

// A guest texture made ready in ordinary memory, on the game thread or on the
// texture worker: its levels laid out with the row pitch the upload footprint
// needs (256-byte aligned), so committing it is a copy.
struct PreparedTexture {
  bool ok = false;
  RenderFormat format = RenderFormat::R8G8B8A8_UNORM;
  uint32_t width = 0, height = 0;
  uint32_t block_bytes = 4, block = 1;  // footprint row width (texels) = row_pitch / block_bytes * block
  struct Level {
    uint32_t w, h, rows, row_pitch;
    size_t offset;
  };
  std::vector<Level> levels;  // faces x mips, face by face
  std::vector<uint8_t> data;
  uint32_t faces = 1;  // 6: a cube map
};

// DXT1/3/5 textures go to the GPU compressed (BC1/2/3), with the game's own mip
// chain: level 0 at the base address, levels 1.. one after another from the mip
// address, each padded to 32x32-block tiles and 4 KB. From the first level
// with a side of 16 texels or less they're packed together into one tile (the
// mip tail), each at its own offset, as the classic renderer reads them. Sizes
// that aren't powers of two store their mips as levels of the size rounded up
// to powers of two, as the SDK's GetGuestTextureLayout reads them. Linear
// textures have the same levels with rows of whole 32-block groups. All of this
// used to be left out (the chain stopped before the tail, other sizes went to
// the RGBA path with box-filtered mips, and linear textures got no mips at all),
// as in the GoldenEye renderer this one came from, which fixed the first two
// (its issue #17 and commit b2f09b5). Perfect Dark's DXT textures are all
// linear, so until 2026-11-12 every one of them was drawn without mips here:
// distant surfaces sampled their full-size level and shimmered (measured: 2.8%
// more fine detail than classic; with the game's mips, the same as classic and
// every mip of 69 of 72 textures identical to classic's, RenderDoc; the other 3
// had a base level that isn't whole blocks and are now decoded to RGBA with the
// game's mips). The plain swizzle only; returns false to leave the texture to
// the RGBA path.
bool prepare_bc(const uint32_t* f, uint32_t addr, uint32_t tex, PreparedTexture& p) {
  constexpr uint32_t swizzle_identity = 0x688;
  const uint32_t fmt = f[1] & 0x3F, endian = (f[1] >> 6) & 3;
  const bool tiled = (f[0] >> 31) & 1;
  const uint32_t width = (f[2] & 0x1FFF) + 1, height = ((f[2] >> 13) & 0x1FFF) + 1;
  const uint32_t pitch = ((f[0] >> 22) & 0x1FF) * 32, swizzle = (f[3] >> 1) & 0xFFF;
  if ((fmt != 18 && fmt != 19 && fmt != 20) || swizzle != swizzle_identity || !REXCVAR_GET(gpu_native_bc_textures))
    return false;
  // The host's BCn base level must be whole blocks: other sizes (Perfect Dark
  // has 512x326 and 512x331) are decoded to RGBA8 here instead, level by level
  // from the game's own mips, which the RGBA path would rebuild with a box filter.
  const bool as_rgba = width % 4 || height % 4;
  // Any size, linear too: mips are stored as levels of the power-of-two size either way.
  const uint32_t bpb = fmt == 18 ? 8 : 16;
  if (as_rgba) {
    p.format = RenderFormat::R8G8B8A8_UNORM;
    p.width = width; p.height = height; p.block_bytes = 4; p.block = 1;
  } else {
    p.format = fmt == 18 ? RenderFormat::BC1_UNORM : fmt == 19 ? RenderFormat::BC2_UNORM : RenderFormat::BC3_UNORM;
    p.width = width; p.height = height; p.block_bytes = bpb; p.block = 4;
  }
  const uint32_t mip_phys = f[5] & 0xFFFFF000u, guest_last = (f[4] >> 6) & 0xF;
  const auto log2_ceil = [](uint32_t v) { uint32_t l = 0; while ((1u << l) < v) ++l; return l; };
  const auto blocks = [](uint32_t texels) { return std::max(1u, (texels + 3) / 4); };
  // Mips are stored (pitch, tiles, size) as levels of the base size rounded up to powers of two.
  const uint32_t pow2_w = 1u << log2_ceil(width), pow2_h = 1u << log2_ceil(height);
  // The packed mip tail: from the first level whose shorter side is 16 texels or
  // less, the remaining levels share one 32x32-block tile at the address that
  // level would have, each at its own offset (the SDK's GetPackedMipOffset).
  const bool packed_mips = (f[5] >> 11) & 1;
  const uint32_t min_log = std::min(log2_ceil(width), log2_ceil(height));
  const uint32_t packed_level = packed_mips ? (min_log > 4 ? min_log - 4 : 0) : 32;
  uint32_t levels = 1;
  // Linear textures have their mips too (Perfect Dark's DXT textures are all
  // linear): the same levels, rows of whole 32-block groups (below).
  if (mip_phys)
    while (levels <= guest_last && std::max(width >> levels, height >> levels) >= 1) ++levels;
  const uint32_t mip_addr = levels > 1 ? (mip_phys >= 0xE0000000u ? gpu_view(mip_phys) : cpu_view_of_physical(mip_phys & 0x1FFFFFFFu, 4096))
                                       : 0;
  if (levels > 1 && !mip_addr) levels = 1;
  // Block offset of level l inside the packed tail.
  const auto packed_offset = [&](uint32_t l, uint32_t& bx, uint32_t& by) {
    const uint32_t lw = log2_ceil(width), lh = log2_ceil(height);
    const uint32_t base = min_log > 4 ? min_log - 4 : 0, pm = l - base;
    uint32_t x = 0, y = 0;
    if (pm < 3) {
      if (lw > lh) y = 16 >> pm; else x = 16 >> pm;
    } else {
      if (lw > lh) x = (1u << (lw - base)) >> (pm - 2); else y = (1u << (lh - base)) >> (pm - 2);
    }
    bx = x / 4;
    by = y / 4;
  };
  size_t total = 0;
  for (uint32_t l = 0; l < levels; ++l) {
    const uint32_t w = std::max(1u, width >> l), h = std::max(1u, height >> l), bw = blocks(w), bh = blocks(h);
    const uint32_t rows = as_rgba ? h : bh, row_pitch = ((as_rgba ? w * 4 : bw * bpb) + 255) & ~255u;
    p.levels.push_back({w, h, rows, row_pitch, total});
    total += size_t(row_pitch) * rows;
  }
  p.data.resize(total);
  uint32_t level_addr = addr;
  for (uint32_t l = 0; l < levels; ++l) {
    const PreparedTexture::Level& lv = p.levels[l];
    const uint32_t bw = blocks(lv.w), bh = blocks(lv.h);
    const uint32_t stored_bw = blocks(pow2_w >> l), stored_bh = blocks(pow2_h >> l);
    const bool in_tail = l >= 1 && l >= packed_level;
    // A level in the packed tail is addressed within the tail level's tiles.
    const uint32_t tail = std::max(packed_level, 1u);
    uint32_t pitch_blocks = l == 0 ? std::max(pitch / 4, bw) : in_tail ? blocks(pow2_w >> tail) : stored_bw;
    // A linear mip's rows are its (power-of-two) width in blocks rounded up to
    // 32 blocks (the SDK's GetGuestTextureLayout: tile-aligned, then 256 bytes,
    // which 32 blocks of 8 or 16 bytes already are); tiled addressing does that
    // rounding itself.
    if (!tiled && l >= 1) pitch_blocks = (pitch_blocks + 31) & ~31u;
    if (l == 1) level_addr = mip_addr;
    uint32_t ox = 0, oy = 0;
    if (l == 0) packed_base_offset(f, width, height, 4, ox, oy);
    else if (in_tail) packed_offset(l, ox, oy);
    const bool level_ok =
        as_rgba ? decode_texture_seh(level_addr, fmt, endian, tiled, lv.w, lv.h, pitch_blocks * 4, swizzle_identity,
                                     p.data.data() + lv.offset, lv.row_pitch, ox, oy)
                : untile_blocks_seh(level_addr, endian, tiled, bw, bh, pitch_blocks, bpb, p.data.data() + lv.offset,
                                    lv.row_pitch, ox, oy);
    if (!level_ok) {
      if (l == 0) return true;  // handled, failed
      p.levels.resize(l);       // the chain so far is still usable
      break;
    }
    if (REXCVAR_GET(gpu_native_dump_textures)) {
      std::vector<uint8_t> rgba(size_t(lv.w) * lv.h * 4);
      if (decode_texture_seh(level_addr, fmt, endian, tiled, lv.w, lv.h, pitch_blocks * 4, swizzle_identity, rgba.data(),
                             lv.w * 4, ox, oy))
        dump_texture(tex + l * 0x10000000u, fmt, lv.w, lv.h, rgba.data(), lv.w * 4);
    }
    if (l >= 1 && !in_tail) {  // next level: this one's 32x32-block tiles, 4 KB aligned (the tail stays put)
      const uint64_t size = uint64_t((stored_bw + 31) & ~31u) * ((stored_bh + 31) & ~31u) * bpb;
      level_addr += uint32_t((size + 4095) & ~4095ull);
    }
  }
  p.ok = true;
  if (REXCVAR_GET(gpu_native_log_creation))
    REXKRNL_INFO("PDNATIVE texture {:08X}: BC{}{} {}x{} {} levels (mips at {:08X}, fetch last level {}, tiled {}, "
                 "packed tail from {}, d4 {:08X} d5 {:08X})",
                 tex, fmt - 17, as_rgba ? " as RGBA" : "", width, height, p.levels.size(), mip_phys, guest_last, tiled,
                 packed_level, f[4], f[5]);
  return true;
}

// Everything else is decoded to RGBA8; mip levels the guest texture has (fetch
// dword 4 bits 6-9 = last level) are rebuilt from level 0 with a box filter.
void fill_rgba_levels(PreparedTexture& p, std::vector<uint8_t> prev, uint32_t width, uint32_t height, uint32_t levels);

void prepare_rgba(const uint32_t* f, uint32_t addr, uint32_t tex, PreparedTexture& p) {
  const uint32_t fmt = f[1] & 0x3F, endian = (f[1] >> 6) & 3;
  const bool tiled = (f[0] >> 31) & 1;
  const uint32_t width = (f[2] & 0x1FFF) + 1, height = ((f[2] >> 13) & 0x1FFF) + 1;
  const uint32_t pitch = ((f[0] >> 22) & 0x1FF) * 32, swizzle = (f[3] >> 1) & 0xFFF;
  uint32_t levels = 1;
  const uint32_t guest_last = REXCVAR_GET(gpu_native_all_mips) ? 15 : (f[4] >> 6) & 0xF;
  while (levels <= guest_last && std::max(width, height) >> levels) ++levels;
  std::vector<uint8_t> prev(size_t(width) * height * 4);
  TexFormat tf{};
  tex_format(fmt, tf);
  uint32_t ox = 0, oy = 0;
  packed_base_offset(f, width, height, std::max(1u, tf.block), ox, oy);
  if (!decode_texture_seh(addr, fmt, endian, tiled, width, height, std::max(pitch, width), swizzle, prev.data(), width * 4,
                          ox, oy))
    return;
  if (REXCVAR_GET(gpu_native_log_creation))
    REXKRNL_INFO("PDNATIVE texture {:08X}: d0 {:08X} d3 {:08X} fmt {} {}x{} pitch {} tiled {} endian {} swizzle {:03X} d4 {:08X} d5 {:08X} "
                 "levels {}", tex, f[0], f[3], fmt, width, height, pitch, tiled, endian, swizzle, f[4], f[5], levels);
  if (REXCVAR_GET(gpu_native_dump_textures)) dump_texture(tex, fmt, width, height, prev.data(), width * 4);
  fill_rgba_levels(p, std::move(prev), width, height, levels);
}

// `prev`: the base level, RGBA8 rows of width * 4 bytes. Fills `p` with it and
// `levels - 1` box-filtered mips.
void fill_rgba_levels(PreparedTexture& p, std::vector<uint8_t> prev, uint32_t width, uint32_t height, uint32_t levels) {
  std::vector<uint8_t> cur;
  p.format = RenderFormat::R8G8B8A8_UNORM;
  p.width = width; p.height = height; p.block_bytes = 4; p.block = 1;
  size_t total = 0;
  for (uint32_t l = 0, w = width, h = height; l < levels; ++l, w = std::max(1u, w / 2), h = std::max(1u, h / 2)) {
    const uint32_t row_pitch = (w * 4 + 255) & ~255u;
    p.levels.push_back({w, h, h, row_pitch, total});
    total += size_t(row_pitch) * h;
  }
  p.data.resize(total);
  uint32_t w = width, h = height;
  for (uint32_t l = 0; l < levels; ++l) {
    const PreparedTexture::Level& lv = p.levels[l];
    if (l) {  // box-filter the previous level
      cur.resize(size_t(lv.w) * lv.h * 4);
      const size_t sp = size_t(w) * 4;
      for (uint32_t y = 0; y < lv.h; ++y) {
        const uint8_t* r0 = prev.data() + std::min(y * 2, h - 1) * sp;
        const uint8_t* r1 = prev.data() + std::min(y * 2 + 1, h - 1) * sp;
        uint8_t* d = cur.data() + size_t(y) * lv.w * 4;
        for (uint32_t x = 0; x < lv.w; ++x) {
          const uint32_t a = std::min(x * 2, w - 1) * 4, b = std::min(x * 2 + 1, w - 1) * 4;
          for (int c = 0; c < 4; ++c) d[x * 4 + c] = uint8_t((r0[a + c] + r0[b + c] + r1[a + c] + r1[b + c] + 2) >> 2);
        }
      }
      prev.swap(cur);
      w = lv.w; h = lv.h;
    }
    for (uint32_t y = 0; y < lv.h; ++y)
      std::memcpy(p.data.data() + lv.offset + size_t(y) * lv.row_pitch, prev.data() + size_t(y) * lv.w * 4, size_t(lv.w) * 4);
  }
  p.ok = true;
}

void prepare_2d(const uint32_t* f, uint32_t addr, uint32_t tex, PreparedTexture& p) {
  if (!prepare_bc(f, addr, tex, p)) prepare_rgba(f, addr, tex, p);
}

// Cube maps (fetch dimension 3; Perfect Dark's shiny surfaces: logos, metal,
// flags): six faces one after another, each laid out like a 2D texture's base
// level, at a stride of the face's 32x32-block tiles rounded up to 4 KB (as
// xenia's texture layout has array slices). The base level only, for now.
uint32_t cube_face_stride(const uint32_t* f) {
  TexFormat tf{};
  if (!tex_format(f[1] & 0x3F, tf)) return 0;
  const bool tiled = (f[0] >> 31) & 1;
  const uint32_t width = (f[2] & 0x1FFF) + 1, height = ((f[2] >> 13) & 0x1FFF) + 1;
  const uint32_t pitch = ((f[0] >> 22) & 0x1FF) * 32;
  const uint32_t bw = (std::max(pitch, width) + tf.block - 1) / tf.block, bh = (height + tf.block - 1) / tf.block;
  const uint64_t bytes = tiled ? uint64_t((bw + 31) & ~31u) * ((bh + 31) & ~31u) * tf.bpb : uint64_t(bw) * bh * tf.bpb;
  return uint32_t((bytes + 4095) & ~4095ull);
}

void prepare_cube(const uint32_t* f, uint32_t addr, uint32_t tex, PreparedTexture& p) {
  uint32_t ff[6];
  std::memcpy(ff, f, sizeof(ff));
  ff[4] &= ~(0xFu << 6);                 // last mip level 0: the base level only
  ff[5] = (ff[5] & ~(3u << 9)) | (1u << 9);  // each face as a 2D texture
  const uint32_t stride = cube_face_stride(f);
  if (!stride) return;
  for (uint32_t face = 0; face < 6; ++face) {
    PreparedTexture q;
    prepare_2d(ff, addr + face * stride, tex, q);
    if (!q.ok || q.levels.empty() || (face && (q.format != p.format || q.width != p.width || q.height != p.height)))
      return;
    if (!face) {
      p.format = q.format;
      p.width = q.width;
      p.height = q.height;
      p.block_bytes = q.block_bytes;
      p.block = q.block;
    }
    const size_t base = p.data.size();
    PreparedTexture::Level lv = q.levels[0];
    lv.offset += base;
    p.levels.push_back(lv);
    p.data.insert(p.data.end(), q.data.begin(), q.data.begin() + q.levels[0].offset + size_t(lv.row_pitch) * lv.rows);
  }
  p.faces = 6;
  p.ok = true;
}

// Thread-safe: reads guest memory only (under SEH) and fills `p`.
void prepare_texture(const uint32_t* f, uint32_t addr, uint32_t tex, PreparedTexture& p) {
  if (((f[5] >> 9) & 3) == 3) prepare_cube(f, addr, tex, p);
  else prepare_2d(f, addr, tex, p);
}

// Game thread, at the start of a draw (may flush the upload ring): creates the
// host texture and records the copies of its levels.
// Descriptor slots: a slot freed by a re-uploaded texture is reused only once
// no frame in flight can still read it.
uint32_t alloc_texture_slot() {
  if (!g.free_slots.empty()) {
    const uint32_t slot = g.free_slots.back();
    g.free_slots.pop_back();
    return slot;
  }
  return g.next_slot < kTextureSlots ? g.next_slot++ : 0;
}

uint32_t commit_texture(ResolvedTexture& t, const PreparedTexture& p) {
  if (!p.ok || p.levels.empty()) { t.slot = UINT32_MAX; return 0; }
  uint64_t total = 0;
  for (const auto& lv : p.levels) total += uint64_t(lv.row_pitch) * lv.rows + 512;
  t.bytes = total;
  ensure_room(total);
  const uint32_t mips = uint32_t(p.levels.size()) / p.faces;
  t.texture = g.device->createTexture(
      p.faces == 6 ? RenderTextureDesc::Texture(RenderTextureDimension::TEXTURE_2D, p.width, p.height, 1, mips, 6, p.format,
                                                RenderTextureFlag::CUBE)
                   : RenderTextureDesc::Texture2D(p.width, p.height, mips, p.format));
  t.view.reset();
  if (p.faces == 6) {
    RenderTextureViewDesc vd = RenderTextureViewDesc::TextureCube(p.format);
    vd.arraySize = 6;
    vd.mipLevels = mips;
    t.view = t.texture->createTextureView(vd);
  }
  t.slot = alloc_texture_slot();
  g.cmd->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(t.texture.get(), RenderTextureLayout::COPY_DEST));
  for (uint32_t l = 0; l < p.levels.size(); ++l) {
    const auto& lv = p.levels[l];
    const uint64_t bytes = uint64_t(lv.row_pitch) * lv.rows;
    const uint64_t off = upload_alloc(bytes, 512);
    if (off == UINT64_MAX) break;
    std::memcpy(g.upload_ptr + off, p.data.data() + lv.offset, bytes);
    g.cmd->copyTextureRegion(RenderTextureCopyLocation::Subresource(t.texture.get(), l % mips, l / mips),
                             RenderTextureCopyLocation::PlacedFootprint(g.upload.get(), p.format, lv.w, lv.h, 1,
                                                                        lv.row_pitch / p.block_bytes * p.block, off));
  }
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(t.texture.get(), RenderTextureLayout::SHADER_READ));
  g.textures->setTexture(t.slot, t.texture.get(), RenderTextureLayout::SHADER_READ, t.view.get());
  return t.slot;
}

// Texture worker: prepares textures the game thread had no time for this
// frame (gpu_native_async_textures); the game thread commits them later.
struct TextureJob {
  uint32_t f[6] = {}, addr = 0, tex = 0;
  PreparedTexture result;
  std::atomic<bool> done{false};
  // Other work for the worker (a pack picture's decode, a texture dump):
  // run instead of preparing the guest texture.
  std::function<void(PreparedTexture&)> make;
  // A pack picture: once decoded, created and uploaded on the pack uploader's own queue
  // (PackUploader, HANDOVER 4dp); `texture` is then ready to sample (`done` set after), and
  // the game thread only gives it a descriptor slot (adopt_texture).
  bool upload = false;
  std::unique_ptr<RenderTexture> texture;
  uint64_t bytes = 0;  // what the uploader copied
};

struct TextureWorker {
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<std::shared_ptr<TextureJob>> queue;
  bool started = false;

  void push(std::shared_ptr<TextureJob> job) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      queue.push_back(std::move(job));
      if (!started) {
        started = true;
        std::thread([this] { run(); }).detach();
      }
    }
    cv.notify_one();
  }

  void run() {
    for (;;) {
      std::shared_ptr<TextureJob> job;
      {
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait(lock, [this] { return !queue.empty(); });
        job = std::move(queue.front());
        queue.pop_front();
      }
      if (job->make) job->make(job->result);
      else prepare_texture(job->f, job->addr, job->tex, job->result);
      job->done.store(true, std::memory_order_release);
    }
  }
};
TextureWorker g_texture_worker;

// Texture pack pictures are created and uploaded off the frame (HANDOVER 4dp): on a thread
// and a command queue of their own (a second direct queue: no queue-family hand-over on
// Vulkan, the layout set there), each batch waited for on that thread. Before, the game
// thread created each picture and recorded its copy into the frame: a frame that took one of
// Ultimate's 12 MB pictures waited 25-45 ms for its GPU fence (the driver making the new
// memory resident), though its own GPU work was 0.3-6 ms (4do). Now that wait is the
// uploader's; the frame only gives a finished picture a descriptor (adopt_texture).
// pd_texture_pack_async_upload false: the old way (committed in the frame).
// Direct3D 12: a pack picture's memory created not resident and made resident by
// EnqueueMakeResident, which signals a fence of ours that only the uploader's queue waits for
// (pd_texture_pack_not_resident). Memory made resident as it is created is paging work that the
// next submissions wait for, the frames' and the presenter's too: with Ultimate's 48 MB
// pictures that was frames of 50-80 ms while a pack was applied (HANDOVER 4dp).
#if PD_NATIVE_D3D12
struct OwnedD3D12Texture : D3D12Texture {
  ~OwnedD3D12Texture() override {
    if (d3d) d3d->Release();
    d3d = nullptr;
  }
};
#endif

struct PackUploader {
  std::mutex mutex;
#if PD_NATIVE_D3D12
  ID3D12Fence* resident_fence = nullptr;
#else
  void* resident_fence = nullptr;  // (Direct3D 12 only)
#endif
  uint64_t resident_value = 0;

#if !PD_NATIVE_D3D12
  std::unique_ptr<RenderTexture> create_not_resident(const PreparedTexture&, uint32_t) { return nullptr; }
#else
  // An RGBA8 2D picture not resident yet (EnqueueMakeResident below); nullptr: make it the usual way.
  std::unique_ptr<RenderTexture> create_not_resident(const PreparedTexture& p, uint32_t mips) {
    if (g_vulkan || !REXCVAR_GET(pd_texture_pack_not_resident) || p.faces != 1 ||
        p.format != RenderFormat::R8G8B8A8_UNORM)
      return nullptr;
    auto* dev = static_cast<D3D12Device*>(g.device.get());
    if (!resident_fence && FAILED(dev->d3d->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&resident_fence))))
      return nullptr;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = p.width;
    rd.Height = p.height;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = UINT16(mips);
    rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    ID3D12Resource* res = nullptr;
    // (not zeroed: every level is copied over at once)
    HRESULT hr = dev->d3d->CreateCommittedResource(
        &hp, D3D12_HEAP_FLAG_CREATE_NOT_RESIDENT | D3D12_HEAP_FLAG_CREATE_NOT_ZEROED, &rd, D3D12_RESOURCE_STATE_COMMON,
        nullptr, IID_PPV_ARGS(&res));
    if (FAILED(hr))
      hr = dev->d3d->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_CREATE_NOT_RESIDENT, &rd, D3D12_RESOURCE_STATE_COMMON,
                                             nullptr, IID_PPV_ARGS(&res));
    if (FAILED(hr)) return nullptr;
    ID3D12Device3* d3 = nullptr;
    ID3D12Pageable* pageable = res;
    if (FAILED(dev->d3d->QueryInterface(IID_PPV_ARGS(&d3))) ||
        FAILED(d3->EnqueueMakeResident(D3D12_RESIDENCY_FLAG_NONE, 1, &pageable, resident_fence, resident_value + 1))) {
      if (d3) d3->Release();
      res->Release();
      return nullptr;
    }
    d3->Release();
    ++resident_value;
    auto t = std::make_unique<OwnedD3D12Texture>();
    t->d3d = res;
    t->device = dev;
    t->desc = RenderTextureDesc::Texture2D(p.width, p.height, mips, p.format);
    t->resourceStates = D3D12_RESOURCE_STATE_COMMON;
    t->layout = RenderTextureLayout::UNKNOWN;
    return t;
  }
#endif
  std::condition_variable cv;
  std::deque<std::weak_ptr<TextureJob>> queue;
  bool started = false;
  std::atomic<bool> failed{false};
  bool copy_queue = false;
  std::unique_ptr<RenderCommandQueue> q;
  std::unique_ptr<RenderCommandList> list;
  std::unique_ptr<RenderCommandFence> fence;
  std::unique_ptr<RenderBuffer> staging;
  uint64_t staging_size = 0;
  uint8_t* staging_ptr = nullptr;
  std::atomic<uint64_t> uploaded_bytes{0}, batches{0};
  double wait_ms_max = 0;

  static uint64_t bytes_of(const PreparedTexture& p) {
    uint64_t total = 0;
    for (const auto& lv : p.levels) total += ((uint64_t(lv.row_pitch) * lv.rows) + 511) & ~511ull;
    return total;
  }

  // False: the job is to be committed in the frame (no uploader).
  bool push(const std::shared_ptr<TextureJob>& job) {
    if (failed.load() || !REXCVAR_GET(pd_texture_pack_async_upload)) return false;
    {
      std::lock_guard<std::mutex> lock(mutex);
      if (!started) {
        started = true;
        // Direct3D 12: a copy queue (the GPU's copy engine, beside the frames' work; the
        // picture decays to the common state after it and is sampled from there). Vulkan: a
        // second graphics queue (a copy-only family would need the image handed over).
        copy_queue = !g_vulkan && REXCVAR_GET(pd_texture_pack_copy_queue);
        q = g.device->createCommandQueue(copy_queue ? RenderCommandListType::COPY : RenderCommandListType::DIRECT);
        if (q) list = q->createCommandList();
        fence = g.device->createCommandFence();
        if (!q || !list || !fence) {
          failed = true;
          REXKRNL_WARN("[texpack] no upload queue: pack pictures are uploaded in the frame");
          return false;
        }
        std::thread([this] { run(); }).detach();
        // (Vulkan: Plume gives the second queue a hardware queue of its own when the graphics
        // family has more than one, as NVIDIA's; else it shares the frames' one, submissions in turn)
        const bool shared = g_vulkan && static_cast<VulkanCommandQueue*>(q.get())->queue ==
                                            static_cast<VulkanCommandQueue*>(g.queue.get())->queue;
        REXKRNL_INFO("[texpack] pack pictures uploaded on a {} queue of their own{}", copy_queue ? "copy" : "graphics",
                     shared ? " (Vulkan: sharing the frames' hardware queue)" : "");
      }
      queue.push_back(job);
    }
    cv.notify_one();
    return true;
  }

  void run() {
    SetThreadDescription(GetCurrentThread(), L"PD pack uploads");
    for (;;) {
      std::vector<std::shared_ptr<TextureJob>> batch;
      uint64_t bytes = 0;
      {
        std::unique_lock<std::mutex> lock(mutex);
        if (!cv.wait_for(lock, std::chrono::seconds(5), [this] { return !queue.empty(); })) {
          // Idle: the staging memory (up to the biggest picture, ~60 MB) is given back.
          staging.reset();
          staging_ptr = nullptr;
          staging_size = 0;
          continue;
        }
        // A batch of up to 32 MB (or one bigger picture), one submission.
        while (!queue.empty()) {
          std::shared_ptr<TextureJob> job = queue.front().lock();
          if (!job) { queue.pop_front(); continue; }
          const uint64_t b = bytes_of(job->result);
          if (!batch.empty() && bytes + b > (32ull << 20)) break;
          queue.pop_front();
          bytes += b;
          batch.push_back(std::move(job));
        }
      }
      if (batch.empty()) continue;
      if (bytes > staging_size) {
        staging.reset();
        staging_size = std::max<uint64_t>(bytes, 32ull << 20);
        staging = g.device->createBuffer(RenderBufferDesc::UploadBuffer(staging_size));
        staging_ptr = staging ? static_cast<uint8_t*>(staging->map()) : nullptr;
        if (!staging_ptr) {
          staging.reset();
          staging_size = 0;
          failed = true;
          REXKRNL_WARN("[texpack] no staging memory for pack pictures ({} MB): uploaded in the frame", bytes >> 20);
          for (auto& job : batch) job->done.store(true, std::memory_order_release);  // (committed in the frame)
          continue;
        }
      }
      const double t0 = now_ms();
      list->begin();
      uint64_t off = 0;
      for (auto& job : batch) {
        const PreparedTexture& p = job->result;
        const uint32_t mips = uint32_t(p.levels.size()) / p.faces;
        job->texture = create_not_resident(p, mips);
        if (!job->texture)
          job->texture = g.device->createTexture(RenderTextureDesc::Texture2D(p.width, p.height, mips, p.format));
        if (!job->texture) continue;
        job->bytes = bytes_of(p);
        list->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(job->texture.get(), RenderTextureLayout::COPY_DEST));
        for (uint32_t l = 0; l < p.levels.size(); ++l) {
          const auto& lv = p.levels[l];
          const uint64_t n = uint64_t(lv.row_pitch) * lv.rows;
          std::memcpy(staging_ptr + off, p.data.data() + lv.offset, n);
          list->copyTextureRegion(RenderTextureCopyLocation::Subresource(job->texture.get(), l % mips, l / mips),
                                  RenderTextureCopyLocation::PlacedFootprint(staging.get(), p.format, lv.w, lv.h, 1,
                                                                             lv.row_pitch / p.block_bytes * p.block, off));
          off += (n + 511) & ~511ull;
        }
        if (!copy_queue)
          list->barriers(RenderBarrierStage::GRAPHICS,
                         RenderTextureBarrier(job->texture.get(), RenderTextureLayout::SHADER_READ));
      }
      list->end();
      const RenderCommandList* l = list.get();
      // (the copies wait on the GPU for the memory made resident; the frames don't)
#if PD_NATIVE_D3D12
      if (resident_fence && resident_value)
        static_cast<D3D12CommandQueue*>(q.get())->d3d->Wait(resident_fence, resident_value);
#endif
      q->executeCommandLists(&l, 1, nullptr, 0, nullptr, 0, fence.get());
      q->waitForCommandFence(fence.get());
      const double ms = now_ms() - t0;
      wait_ms_max = std::max(wait_ms_max, ms);
      uploaded_bytes += bytes;
      ++batches;
      if (REXCVAR_GET(pd_texture_pack_trace))
        REXKRNL_INFO("[texpack] upload batch: {} pictures, {:.1f} MB, {:.1f} ms", batch.size(),
                     double(bytes) / double(1 << 20), ms);
      for (auto& job : batch) {
        if (job->texture) {  // (the decoded copy: the GPU has it now; kept if it couldn't be made, for the frame)
          job->result.data.clear();
          job->result.data.shrink_to_fit();
        }
        job->done.store(true, std::memory_order_release);
      }
    }
  }
};
PackUploader g_pack_uploader;

// Textures no frame uses any more (their descriptor slots already free), destroyed on a thread
// of their own, one at a time (HANDOVER 4dp): releasing GPU memory costs about a millisecond a
// big picture, and a pack replaced by another drops 40-50 of them at once.
struct TextureReaper {
  std::mutex mutex;
  std::condition_variable cv;
  std::vector<std::unique_ptr<RenderTexture>> queue;
  bool started = false;

  void push(std::vector<std::unique_ptr<RenderTexture>>& textures) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      for (auto& t : textures) queue.push_back(std::move(t));
      if (!started) {
        started = true;
        std::thread([this] {
          SetThreadDescription(GetCurrentThread(), L"PD texture release");
          SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
          run();
        }).detach();
      }
    }
    textures.clear();
    cv.notify_one();
  }

  void run() {
    for (;;) {
      std::unique_ptr<RenderTexture> t;
      {
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait(lock, [this] { return !queue.empty(); });
        t = std::move(queue.back());
        queue.pop_back();
      }
      t.reset();
    }
  }
};
TextureReaper g_texture_reaper;

// Texture pack pictures are decoded on two threads of their own (a PNG of 2048x2048 is
// ~60 ms; a pack shown in the middle of a level has 15-25 on screen in the Carrington
// Institute), at the lowest priority so the game's frames don't wait for them (4 threads,
// or 1, gave more long frames while a pack was prepared: HANDOVER 4do). The queue holds weak
// references: a picture no longer wanted (another pack chosen, a new stage) isn't decoded.
struct PackWorkers {
  std::mutex mutex;
  std::condition_variable cv;
  std::deque<std::weak_ptr<TextureJob>> queue;
  bool started = false;

  void push(const std::shared_ptr<TextureJob>& job) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      queue.push_back(job);
      if (!started) {
        started = true;
        const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
        const int want = REXCVAR_GET(pd_texture_pack_threads);
        const int n = want > 0 ? std::min(want, 8) : int(std::min(cores, 2u));
        const int priority = REXCVAR_GET(pd_texture_pack_thread_priority);
        for (int i = 0; i < n; ++i)
          std::thread([this, priority] {
            SetThreadPriority(GetCurrentThread(), priority);
            run();
          }).detach();
        REXKRNL_INFO("[texpack] {} threads decode pack pictures (priority {})", n, priority);
      }
    }
    cv.notify_one();
  }

  void run() {
    for (;;) {
      std::shared_ptr<TextureJob> job;
      {
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait(lock, [this] { return !queue.empty(); });
        job = queue.front().lock();
        queue.pop_front();
      }
      if (!job) continue;  // (dropped meanwhile)
      if (job->make) job->make(job->result);
      // (a usable picture goes on to the uploader, which sets `done` once it is on the GPU)
      if (job->upload && job->result.ok && !job->result.levels.empty() && g_pack_uploader.push(job)) continue;
      job->done.store(true, std::memory_order_release);
    }
  }
};
PackWorkers g_pack_workers;

// A pack picture the uploader made (TextureJob::texture): a descriptor slot, nothing to record.
uint32_t adopt_texture(ResolvedTexture& t, std::unique_ptr<RenderTexture> texture) {
  t.texture = std::move(texture);
  t.view.reset();
  t.slot = alloc_texture_slot();
  g.textures->setTexture(t.slot, t.texture.get(), RenderTextureLayout::SHADER_READ, nullptr);
  return t.slot;
}

bool pack_commit_fits(const ResolvedTexture& t);

// A finished pack picture job taken into `t`: adopted if the uploader made it, else committed
// in the frame (within pack_commit_fits' budget; false = not yet, try next frame).
bool take_pack_job(ResolvedTexture& t) {
  if (t.job->texture) {
    const std::shared_ptr<TextureJob> job = std::move(t.job);
    adopt_texture(t, std::move(job->texture));
    t.bytes = job->bytes;
    ++g.pack_commit_n;
    return true;
  }
  if (!pack_commit_fits(t)) return false;
  const std::shared_ptr<TextureJob> job = std::move(t.job);
  commit_texture(t, job->result);
  return true;
}

// Host texture slot for a guest texture object (0 = white when unsupported or
// still being prepared). may_commit: the caller is at the start of a draw,
// where new textures may be created (their uploads can flush the ring).
bool hash_bytes_seh(uint32_t addr, uint32_t bytes, uint64_t* out);

void copy_pending_depth(uint32_t dest, ResolvedTexture& r);
void depth_will_change();

// The slot of a colour resolve as `tex` samples it: its own, or a view whose
// components follow the constant selectors (0 / 1) of tex's fetch swizzle.
// The colour channels keep the host order (the resolve holds the picture).
uint32_t resolved_slot(uint32_t tex, ResolvedTexture& r) {
  if (!r.texture || r.span != 0 || g.depth_sets.count(tex)) return r.slot;
  const uint16_t sw = uint16_t((g32(tex + 40) >> 1) & 0xFFF);
  bool constant = false;
  for (int c = 0; c < 4; ++c) constant |= ((sw >> (3 * c)) & 7) >= 4;
  if (!constant) return r.slot;
  auto& v = r.swizzled[sw];
  if (!v.first) {
    RenderTextureViewDesc vd = RenderTextureViewDesc::Texture2D(kSceneFormat);
    RenderSwizzle* comps[4] = {&vd.componentMapping.r, &vd.componentMapping.g, &vd.componentMapping.b, &vd.componentMapping.a};
    for (int c = 0; c < 4; ++c) {
      const uint32_t sel = (sw >> (3 * c)) & 7;
      *comps[c] = sel == 4 ? RenderSwizzle::ZERO : sel == 5 ? RenderSwizzle::ONE : RenderSwizzle::IDENTITY;
    }
    v.first = r.texture->createTextureView(vd);
    v.second = alloc_texture_slot();
    g.textures->setTexture(v.second, r.texture.get(), RenderTextureLayout::SHADER_READ, v.first.get());
    REXKRNL_INFO("PDNATIVE resolve {:08X} sampled with swizzle {:03X}: view in slot {}", tex, sw, v.second);
  }
  return v.second;
}

// The game's texture bank (Textures.raw; N64-NOTES.md): +2860 count, +2872 the
// file's 52-byte D3DTexture headers, +2876 a copy of them.
constexpr uint32_t kTexBank = 0x82655BE0u;

// A bank texture's remastered size, if a pack picture can stand in for it (a 2D
// texture with plain RGBA, as plain_rgba_2d): for pd_texture_packs.h's look
// decision (which look draws more of a pack's pictures), on its thread. False
// before the bank is loaded.
bool remastered_texture_size(int id, uint32_t* w, uint32_t* h) {
  if (!rex::system::kernel_state() || !rex::system::kernel_state()->memory()) return false;
  const uint32_t count = g32(kTexBank + 2860), table = g32(kTexBank + 2872);
  if (!count || count > 8192 || !table || id < 0 || uint32_t(id) >= count) return false;
  const uint32_t f = table + uint32_t(id) * 52u + 28u;
  const uint32_t f2 = g32(f + 8), f3 = g32(f + 12), f5 = g32(f + 20);
  const uint32_t dim = (f5 >> 9) & 3, swizzle = (f3 >> 1) & 0xFFF;
  if (dim != 1 || (swizzle != 0x60A && swizzle != 0x688)) return false;
  *w = (f2 & 0x1FFF) + 1;
  *h = ((f2 >> 13) & 0x1FFF) + 1;
  return true;
}
bool remastered_bank_ready() {
  return rex::system::kernel_state() && rex::system::kernel_state()->memory() && g32(kTexBank + 2860) != 0 &&
         g32(kTexBank + 2872) != 0;
}
const bool kRemasteredSizesRegistered =
    (pd::texpack::SetRemasteredSizeSource(&remastered_texture_size, &remastered_bank_ready), true);

// The Textures.raw id of a guest texture object (-1 if it isn't one of the
// bank's headers); `which` = 0 for the +2876 array, 1 for +2872.
int bank_texture_id(uint32_t tex, int* which = nullptr) {
  const uint32_t count = g32(kTexBank + 2860);
  if (!count || count > 8192) return -1;
  const uint32_t arrays[2] = {g32(kTexBank + 2876), g32(kTexBank + 2872)};
  for (int a = 0; a < 2; ++a) {
    const uint32_t base = arrays[a];
    if (base && tex >= base && tex < base + count * 52u && (tex - base) % 52u == 0) {
      if (which) *which = a;
      return int((tex - base) / 52u);
    }
  }
  return -1;
}

// N64 textures (pd_n64_textures.h): while they're switched on, a Textures.raw
// id 0-3502 (the N64 texture numbers, used by the levels and the N64 models)
// is drawn with the N64 picture from the player's ROM. Ids from 3503 (the
// remastered models' own) and everything else keep theirs. Only 2D textures
// whose swizzle gives plain RGBA (the only two the game's N64 ids use: 8888
// 0x60A, DXT 0x688) - the N64 picture is RGBA as the shader expects it, the
// layout the remaster's own N64-size copies have (N64-NOTES.md).
//
// Ids the remaster gave a different picture for a different surface (N64 signs
// and posters made into building atlases, rock, vehicle panels): its new
// geometry maps them with new texture coordinates, so the N64 picture would be
// smeared across it (Defection's skyline). They keep the remastered picture.
// Picked by eye from all 404 ids whose remastered picture correlates below 0.3
// with the N64 one both texel by texel and in its 8x8 layout
// (tools/n64/compare_tex.py stats + grid; N64-NOTES.md): the other 360 are the
// same subject redrawn (reliefs, stone, letters, flares) and get the N64 one.
// Found in play: 123/534/539 (Defection's skyline), 2210 (Villa's cliff tops).
// While the level rooms are drawn from the ROM (pd_n64_rooms.cpp) that geometry
// isn't drawn, and these ids get their N64 pictures too.
// (The list: pd_texture_packs.cpp RemasterReusedId, which also counts a pack's pictures.)
bool remaster_reused_id(int id) { return pd::texpack::RemasterReusedId(id); }

bool remaster_only_id(int id) { return !pd::n64tex::RoomsDrawing() && remaster_reused_id(id); }

// `n64_on`: the N64 pictures drawn (this frame's look, or a look being prepared);
// `rooms`: the level rooms drawn from the ROM then.
int classic_id_for(uint32_t tex, const uint32_t* f, bool n64_on, bool rooms) {
  if (!n64_on) return -1;
  const int id = bank_texture_id(tex);
  if (id < 0 || (!rooms && remaster_reused_id(id))) return -1;
  if (id >= pd::n64tex::kTextureCount && !pd::n64tex::IsModelTexture(id)) return -1;
  const uint32_t dim = (f[5] >> 9) & 3, swizzle = (f[3] >> 1) & 0xFFF;
  if (dim != 1 || (swizzle != 0x60A && swizzle != 0x688)) return -1;
  {  // test: pd_n64_ids "a-b"
    static std::string spec;
    static int lo = 0, hi = INT32_MAX;
    const std::string now = REXCVAR_GET(pd_n64_ids);
    if (now != spec) {
      spec = now;
      lo = 0;
      hi = INT32_MAX;
      int a = 0, b = 0;
      if (std::sscanf(spec.c_str(), "%d-%d", &a, &b) == 2) { lo = a; hi = b; }
    }
    if (id < lo || id > hi) return -1;
  }
  return pd::n64tex::Get(id) ? id : -1;
}

int classic_id(uint32_t tex, const uint32_t* f) {
  return classic_id_for(tex, f, g.n64_on, pd::n64tex::RoomsDrawing());
}

// The slot of id's N64 picture, made at the start of a draw (may_commit); its
// colours go through the remaster's curve (ColourLut) and it gets a full mip
// chain. An N64 intensity texture (I4 / I8) whose remastered picture carries
// alpha (DXT2-5: glows, flares, light beams) gets alpha = intensity, as the N64
// samples it; drawn opaque it covered the screen in Defection. Elsewhere the
// remaster's own N64-size copies have intensity textures opaque, as decoded.
// UINT32_MAX: it couldn't be made, use the remastered texture.
// id's N64 picture as drawn (the colour curve, intensity as alpha where the
// remaster's picture has alpha); false if there is none.
bool classic_rgba(int id, const uint32_t* f, std::vector<uint8_t>& rgba, const pd::n64dec::Image** image,
                  uint32_t* lut_version) {
  const uint8_t* lut = pd::n64tex::ColourLut(lut_version);
  const pd::n64dec::Image* im = pd::n64tex::Get(id);
  if (!im) return false;
  rgba = im->rgba;
  const uint32_t remaster_fmt = f[1] & 0x3F;
  const bool intensity_alpha = (im->format == 7 || im->format == 8) && (remaster_fmt == 19 || remaster_fmt == 20);
  // Textures from inside model files: the remaster's own copies have the raw N64
  // colours (no curve), so these keep them too.
  const bool raw = id >= pd::n64tex::kTextureCount;
  for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
    if (intensity_alpha) rgba[i + 3] = rgba[i];  // (the raw intensity, before the colour curve)
    if (raw) continue;
    rgba[i] = lut[rgba[i]];
    rgba[i + 1] = lut[rgba[i + 1]];
    rgba[i + 2] = lut[rgba[i + 2]];
  }
  if (image) *image = im;
  return true;
}

// The N64 look's surfaces the N64 draws with a detail texture (pd_texture_packs.h
// DetailLayer: Defection's carpet and lift floor 70, Grid's 3494 / 3496 / 3497, all with
// 116): the game's renderer draws them from the one texture, so the ROM's detail picture
// is drawn into the N64 picture (BakeDetail, as for a pack's picture), its grain at the
// N64's close-up share; the mips average it away with distance as the N64's LOD does.
// false: not one of those, the detail picture missing, or pd_n64_detail off.
bool classic_bake_detail(int id, std::vector<uint8_t>& rgba, uint32_t& w, uint32_t& h) {
  if (!REXCVAR_GET(pd_n64_detail)) return false;
  const pd::texpack::DetailLayer* d = pd::texpack::DetailLayerFor(id);
  const pd::n64dec::Image* det = d ? pd::n64tex::Get(d->detail) : nullptr;
  if (!det || det->rgba.size() < size_t(det->w) * det->h * 4) return false;
  // The detail through the same colour curve as every N64 picture (116 is a level texture).
  const uint8_t* lut = pd::n64tex::ColourLut(nullptr);
  std::vector<uint8_t> drgba = det->rgba;
  for (size_t i = 0; i + 3 < drgba.size(); i += 4)
    for (int c = 0; c < 3; ++c) drgba[i + c] = lut[drgba[i + c]];
  const uint32_t w0 = w, h0 = h;
  pd::texpack::BakeDetail(rgba, w, h, drgba, det->w, det->h, *d);
  static std::mutex logged_mutex;
  static std::set<int> logged;
  std::lock_guard<std::mutex> lock(logged_mutex);
  if (logged.insert(id).second)
    REXKRNL_INFO("[n64] texture {}: the N64's detail texture {} ({}x{}) drawn in, {}x{} repeats, {:.0f}% close up "
                 "({}x{} -> {}x{})",
                 id, d->detail, det->w, det->h, d->repeat_s, d->repeat_t, d->weight * 100.f, w0, h0, w, h);
  return true;
}

uint32_t classic_slot(int id, const uint32_t* f, bool may_commit) {
  uint32_t lut_version = 0;
  pd::n64tex::ColourLut(&lut_version);
  // (pd_n64_detail switched live makes the picture again: it is part of the content key.)
  const uint32_t content = lut_version * 2 + (REXCVAR_GET(pd_n64_detail) ? 1 : 0);
  ResolvedTexture& t = g.classic[uint32_t(id)];
  if (!t.texture && t.slot == UINT32_MAX) return UINT32_MAX;
  if (t.texture && (t.content == content || !may_commit)) return t.slot;
  if (!may_commit) return 0;
  std::vector<uint8_t> rgba;
  const pd::n64dec::Image* im = nullptr;
  if (!classic_rgba(id, f, rgba, &im, &lut_version)) return UINT32_MAX;
  if (t.texture) g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
  uint32_t w = im->w, h = im->h;
  classic_bake_detail(id, rgba, w, h);
  uint32_t levels = 1;
  while ((std::max(w, h) >> levels) != 0) ++levels;
  PreparedTexture p;
  fill_rgba_levels(p, std::move(rgba), w, h, levels);
  t.content = content;
  t.slot = 0;
  const uint32_t slot = commit_texture(t, p);
  if (REXCVAR_GET(pd_n64_trace)) {
    const uint32_t hdr = g32(kTexBank + 2872) + uint32_t(id) * 52u, ix = g32(kTexBank + 2864) + uint32_t(id) * 52u;
    const uint32_t f1 = g32(hdr + 28 + 4), f2 = g32(hdr + 28 + 8);
    REXKRNL_INFO("[n64] id {} N64 fmt {} {}x{} -> slot {}; remaster fmt {} {}x{}, index N64 size {}x{}", id,
                 im->format, im->w, im->h, slot, f1 & 0x3F, (f2 & 0x1FFF) + 1, ((f2 >> 13) & 0x1FFF) + 1,
                 g32(ix + 12), g32(ix + 16));
  }
  return t.texture ? slot : UINT32_MAX;
}

// Textures a pack (or the dump) can stand in for: the bank's 2D textures with
// the two swizzles that give plain RGBA (as classic_id: every N64 id has one
// of them), so a picture is sampled as the game samples its own.
bool plain_rgba_2d(const uint32_t* f) {
  const uint32_t dim = (f[5] >> 9) & 3, swizzle = (f[3] >> 1) & 0xFFF;
  return dim == 1 && (swizzle == 0x60A || swizzle == 0x688);
}

// Which pack picture stands in for a texture: its id, the folder it comes from
// (0 top, 1 xbla\), the base it is drawn over (N64 or remastered picture) and that
// base's size; `key` names its slot in g.pack.
struct PackChoice {
  int id = -1;
  int source = 0;
  bool n64_base = false;
  uint32_t base_w = 0, base_h = 0;
  uint32_t key = 0;
  // The N64 detail texture drawn into the picture (pd_texture_packs.h DetailLayer), or -1.
  int detail = -1;
};
// id: 14 bits; source: 2 (0 top, 1 xbla\, 2 an <id>-xbla picture).
constexpr uint32_t pack_key(int id, int source, bool n64_base, bool detail = false) {
  return uint32_t(id) | uint32_t(source) << 14 | uint32_t(n64_base) << 16 | uint32_t(detail) << 17;
}
constexpr const char* pack_source_name(int source) { return source == 1 ? "xbla:" : source == 2 ? "-xbla:" : "top:"; }

// The pack picture for `tex` (false: no pack, not a bank texture, or none of the
// pack's pictures for it can be used). Over an N64 picture the top folder's comes
// first, over a remastered one xbla\'s (pd_texture_packs.h Index). Skipped:
// - an N64 emulator pack's picture (a redraw of the N64 texture) over a remastered
//   one (the remastered textures of these ids are other pictures, 44 ids reused);
// - a PC-port pack's top-folder picture (made for the N64 texture) over a remastered
//   picture the remaster made a different surface (pd_texture_packs.h PcPortTopSkipped:
//   remaster_reused_id's 44, plus 2190);
// - a picture already found unusable (damaged, or of another shape than the texture
//   it would replace: pack_slot), so the other folder's gets its turn.
// (For `index` in the look n64_on / rooms, the pictures found unusable looked up in `map`:
// the pack shown, g.pack, or the one being prepared, g.pack_next.)
bool pack_choice_in(const std::shared_ptr<const pd::texpack::Index>& index, bool n64_on, bool rooms,
                    const std::unordered_map<uint32_t, ResolvedTexture>& map, uint32_t tex, const uint32_t* f,
                    PackChoice* out) {
  if (!index || (index->by_id.empty() && index->xbla_by_id.empty() && index->remastered_by_id.empty())) return false;
  const int id = bank_texture_id(tex);
  if (id < 0 || !index->Has(id) || !plain_rgba_2d(f)) return false;
  const bool n64_base = classic_id_for(tex, f, n64_on, rooms) >= 0;
  // Over the remastered look an <id>-xbla picture first (made for this game; HANDOVER 4dw),
  // then xbla\'s, then the top folder's; over the N64 look the top folder's, then xbla\'s.
  static constexpr int kRemOrder[3] = {2, 1, 0}, kN64Order[2] = {0, 1};
  const int* order = n64_base ? kN64Order : kRemOrder;
  const int order_n = n64_base ? 2 : 3;
  for (int k = 0; k < order_n; ++k) {
    const int source = order[k];
    if (!index->Picture(source, id)) continue;
    if (source == 0 && !n64_base && index->N64Only(id)) continue;
    if (source == 0 && !n64_base && index->pc_port && pd::texpack::PcPortTopSkipped(id)) continue;
    // A PC-port picture over the remastered look for a surface the N64 drew with a detail
    // texture: the pack's detail picture drawn into it (pd_texture_packs.h DetailLayer).
    int detail = -1;
    if (source == 0 && index->pc_port && REXCVAR_GET(pd_texture_pack_detail))
      if (const pd::texpack::DetailLayer* d = pd::texpack::DetailLayerFor(id);
          d && index->Picture(0, d->detail) && !index->N64Only(d->detail))
        detail = d->detail;
    const uint32_t key = pack_key(id, source, n64_base, detail >= 0);
    const auto it = map.find(key);
    if (it != map.end() && !it->second.texture && !it->second.job && it->second.slot == UINT32_MAX) continue;
    out->id = id;
    out->source = source;
    out->n64_base = n64_base;
    out->key = key;
    out->detail = detail;
    if (n64_base) {
      const pd::n64dec::Image* im = pd::n64tex::Get(id);
      out->base_w = im ? im->w : 0;
      out->base_h = im ? im->h : 0;
    } else {
      out->base_w = (f[2] & 0x1FFF) + 1;
      out->base_h = ((f[2] >> 13) & 0x1FFF) + 1;
    }
    return true;
  }
  return false;
}

bool pack_choice(uint32_t tex, const uint32_t* f, PackChoice* out) {
  if (g.pack_hold) return false;
  return pack_choice_in(g.pack_index, g.n64_on, pd::n64tex::RoomsDrawing(), g.pack, tex, f, out);
}

// Pack pictures left out this stage because their shape doesn't fit (logged at the
// stage's end; the first few by name as they happen).
std::atomic<int> g_pack_wrong_shape{0};

// At most ~16 MB of pack pictures uploaded a frame (at least one): a pack chosen in
// the middle of a level has hundreds ready at once (Ultimate's 3072x1536 font atlases
// among them), which uploaded together made one frame of 345 ms. The rest wait a frame
// or two. Not on a level's loading frames.
bool pack_commit_fits(const ResolvedTexture& t) {
  const uint64_t kPackCommitBudget = uint64_t(std::max(1, REXCVAR_GET(pd_texture_pack_upload_mb))) << 20;
  const uint64_t bytes = t.job->result.data.size();
  // (While a frame is held for pictures, HANDOVER 4dv, nothing is on screen to stutter.)
  if (g.pack_commit_bytes > 0 && g.pack_commit_bytes + bytes > kPackCommitBudget && g.tex_requests <= 24 &&
      g.hold_since == 0)
    return false;
  g.pack_commit_bytes += bytes;
  ++g.pack_commit_n;
  return true;
}

// The slot of a pack picture (`map` / `index`: the pack shown, or the one being prepared).
// Decoded on the pack workers; until it is ready (or if it can't be used) UINT32_MAX:
// the base picture is drawn meanwhile, so a pack never makes a draw wait.
uint32_t pack_slot_in(std::unordered_map<uint32_t, ResolvedTexture>& map, const pd::texpack::Index& index,
                      const PackChoice& c, bool may_commit) {
  ResolvedTexture& t = map[c.key];
  const bool shown = &map == &g.pack;
  if (t.texture) return t.slot;
  if (t.job) {
    if (!may_commit || !t.job->done.load(std::memory_order_acquire)) {
      if (shown) ++g.pack_waiting;
      return UINT32_MAX;
    }
    if (!take_pack_job(t)) {
      if (shown) ++g.pack_waiting;
      return UINT32_MAX;
    }
    return t.texture ? t.slot : UINT32_MAX;
  }
  if (t.slot == UINT32_MAX || !may_commit) return UINT32_MAX;
  if (shown) ++g.pack_waiting, ++g.pack_started;
  auto job = std::make_shared<TextureJob>();
  job->upload = true;
  const std::filesystem::path path = *index.Picture(c.source, c.id);
  const bool flip = index.pc_port && !index.N64Only(c.id) && !pd::texpack::FontAtlas(c.id);
  std::filesystem::path detail_path;
  if (c.detail >= 0)
    if (const std::filesystem::path* dp = index.Picture(0, c.detail)) detail_path = *dp;
  job->make = [path, c, flip, detail_path](PreparedTexture& p) {
    std::vector<uint8_t> rgba;
    uint32_t w = 0, h = 0;
    std::string error;
    bool wrong_shape = false;
    if (!pd::texpack::LoadPicture(path, rgba, w, h, &error, flip, c.base_w, c.base_h, &wrong_shape)) {
      const int n = wrong_shape ? g_pack_wrong_shape.fetch_add(1) : 0;
      if (!wrong_shape)
        REXKRNL_WARN("[texpack] {} (texture {}) not used: {}", path.filename().string(), c.id, error);
      else if (n < 8)
        REXKRNL_INFO("[texpack] {}{} (texture {}) not used over the {} picture: {}", c.source == 1 ? "xbla\\" : "",
                     path.filename().string(), c.id, c.n64_base ? "N64" : "remastered", error);
      return;  // p.ok stays false: committed as unusable, the base picture stays
    }
    if (!detail_path.empty()) {
      const pd::texpack::DetailLayer* d = pd::texpack::DetailLayerFor(c.id);
      std::vector<uint8_t> det;
      uint32_t dw = 0, dh = 0;
      std::string derr;
      if (d && pd::texpack::LoadPicture(detail_path, det, dw, dh, &derr, flip)) {
        const uint32_t w0 = w, h0 = h;
        pd::texpack::BakeDetail(rgba, w, h, det, dw, dh, *d);
        REXKRNL_INFO("[texpack] {} (texture {}): the N64's detail texture {} ({}, {}x{}) drawn in, {}x{} repeats, "
                     "{:.0f}% close up ({}x{} -> {}x{})",
                     path.filename().string(), c.id, c.detail, detail_path.filename().string(), dw, dh, d->repeat_s,
                     d->repeat_t, d->weight * 100.f, w0, h0, w, h);
      } else {
        REXKRNL_WARN("[texpack] {} (detail texture {} for {}) not used: {}", detail_path.filename().string(),
                     c.detail, c.id, derr);
      }
    }
    uint32_t levels = 1;
    while ((std::max(w, h) >> levels) != 0) ++levels;
    fill_rgba_levels(p, std::move(rgba), w, h, levels);
  };
  t.job = job;
  g_pack_workers.push(job);
  return UINT32_MAX;
}

uint32_t pack_slot(const PackChoice& c, bool may_commit) { return pack_slot_in(g.pack, *g.pack_index, c, may_commit); }

// A texture drawn while a pack is being prepared: its picture in the look being prepared
// is started (decoded on the pack workers, uploaded at the start of a frame).
void prep_touch(uint32_t tex, const uint32_t* f) {
  const bool n64 = g.prep.n64 && pd::n64tex::GetStatus() == pd::n64tex::Status::kReady;
  const bool rooms = n64 == g.n64_on ? pd::n64tex::RoomsDrawing() : (n64 && pd::n64tex::RoomsWanted());
  PackChoice c;
  if (!pack_choice_in(g.prep.index, n64, rooms, g.pack_next, tex, f, &c)) return;
  const auto it = g.pack_next.find(c.key);
  if (it != g.pack_next.end()) return;  // (started, done, or found unusable)
  ++g.prep_new;
  pack_slot_in(g.pack_next, *g.prep.index, c, true);
}

// The texture dump (pd_texture_dump): each bank texture a pack can replace is
// written once a session as resources\userdata\texture-dump\ext_tex\xbla\<id>.png
// (the base level, as the game's own data has it), and while N64 textures are
// on, its N64 picture as drawn in ...\ext_tex\<id>.png: the PC-port pack layout
// (hex ids, right way up; pd_texture_packs.h DumpSubfolder). Written on the worker.
// pd_texture_pack_coverage (test): each texture drawn, once a stage, with what the pack shown
// does for it. "[texcov] <decision> | tex <addr> id <n> (<hex>) fmt <f> swizzle <s> dim <d> <w>x<h>".
void coverage_note(uint32_t tex, const uint32_t* f) {
  static std::unordered_set<uint64_t> seen;
  static uint32_t seen_stage = UINT32_MAX;
  if (const uint32_t stage = g32(kStageNum); stage != seen_stage) {
    seen_stage = stage;
    seen.clear();
  }
  const uint64_t key = (uint64_t(tex) << 32) ^ fnv1a(reinterpret_cast<const uint8_t*>(f), 24);
  if (!seen.insert(key).second) return;
  int which = -1;
  const int id = bank_texture_id(tex, &which);
  const uint32_t fmt = f[1] & 0x3F, swizzle = (f[3] >> 1) & 0xFFF, dim = (f[5] >> 9) & 3;
  const uint32_t w = (f[2] & 0x1FFF) + 1, h = ((f[2] >> 13) & 0x1FFF) + 1;
  const auto& index = g.pack_index;
  std::string why;
  if (id < 0) {
    why = "not a bank texture";
  } else if (!index) {
    why = "no pack";
  } else if (!index->Has(id)) {
    why = "no picture";
  } else if (!plain_rgba_2d(f)) {
    why = "picture, but not plain RGBA 2D";
  } else if (PackChoice c; pack_choice(tex, f, &c)) {
    const auto p = g.pack.find(c.key);
    why = fmt::format("used ({}{}{})", pack_source_name(c.source), c.n64_base ? " over N64" : "",
                      p != g.pack.end() && p->second.texture ? "" : ", not loaded yet");
  } else {
    const bool n64_base = classic_id_for(tex, f, g.n64_on, pd::n64tex::RoomsDrawing()) >= 0;
    std::string r;
    for (int source = 0; source < 3; ++source) {
      if (!index->Picture(source, id)) continue;
      if (!r.empty()) r += ", ";
      r += pack_source_name(source);
      if (source == 2 && n64_base) r += " not over N64";
      else if (source == 0 && !n64_base && index->N64Only(id)) r += " N64-only";
      else if (source == 0 && !n64_base && index->pc_port && pd::texpack::PcPortTopSkipped(id)) r += " reused id";
      else r += " unusable (shape or damaged)";
    }
    why = "picture not used: " + r;
  }
  REXKRNL_INFO("[texcov] {} | tex {:08X}{} id {} ({:04X}) fmt {} swizzle {:03X} dim {} {}x{}", why, tex,
               which == 1 ? " (array 2)" : "", id, id < 0 ? 0 : id, fmt, swizzle, dim, w, h);
}

void dump_texture_once(uint32_t tex, const uint32_t* f) {
  const int id = bank_texture_id(tex);
  if (id < 0 || !plain_rgba_2d(f)) return;
  const bool n64 = pd::n64tex::Active() && (id < pd::n64tex::kTextureCount || pd::n64tex::IsModelTexture(id)) &&
                   pd::n64tex::Get(id);
  const bool want_remastered = pd::texpack::ClaimDump(id, 0);
  const bool want_n64 = n64 && pd::texpack::ClaimDump(id, 1);
  if (!want_remastered && !want_n64) return;
  const uint32_t fmt = f[1] & 0x3F;
  const uint32_t width = (f[2] & 0x1FFF) + 1, height = ((f[2] >> 13) & 0x1FFF) + 1;
  const uint32_t pitch = ((f[0] >> 22) & 0x1FF) * 32, phys = f[1] & 0xFFFFF000u;
  const bool tiled = (f[0] >> 31) & 1;
  TexFormat tf{};
  if (!tex_format(fmt, tf) || width > 4096 || height > 4096) return;
  const uint32_t bh = (height + tf.block - 1) / tf.block, pitch_blocks = std::max<uint32_t>(pitch, width) / tf.block;
  const uint32_t span = tiled ? ((pitch_blocks + 31) & ~31u) * ((bh + 31) & ~31u) * tf.bpb : pitch_blocks * bh * tf.bpb;
  const uint32_t addr = phys >= 0xE0000000u ? gpu_view(phys) : cpu_view_of_physical(phys & 0x1FFFFFFFu, span);
  if (!addr) return;
  std::vector<uint8_t> n64_rgba;
  uint32_t n64_w = 0, n64_h = 0;
  if (want_n64) {
    const pd::n64dec::Image* im = nullptr;
    if (classic_rgba(id, f, n64_rgba, &im, nullptr)) {
      n64_w = im->w;
      n64_h = im->h;
    }
  }
  auto job = std::make_shared<TextureJob>();
  std::array<uint32_t, 6> fc;
  std::memcpy(fc.data(), f, sizeof(uint32_t) * 6);
  job->make = [fc, addr, id, want_remastered, n64_rgba = std::move(n64_rgba), n64_w, n64_h](PreparedTexture&) {
    const std::string name = pd::texpack::DumpName(id);
    if (want_remastered) {
      const uint32_t fmt = fc[1] & 0x3F, endian = (fc[1] >> 6) & 3;
      const bool tiled = (fc[0] >> 31) & 1;
      const uint32_t w = (fc[2] & 0x1FFF) + 1, h = ((fc[2] >> 13) & 0x1FFF) + 1;
      const uint32_t pitch = ((fc[0] >> 22) & 0x1FF) * 32, swizzle = (fc[3] >> 1) & 0xFFF;
      TexFormat tf{};
      tex_format(fmt, tf);
      uint32_t ox = 0, oy = 0;
      packed_base_offset(fc.data(), w, h, std::max(1u, tf.block), ox, oy);
      std::vector<uint8_t> rgba(size_t(w) * h * 4);
      if (decode_texture_seh(addr, fmt, endian, tiled, w, h, std::max(pitch, w), swizzle, rgba.data(), w * 4, ox, oy))
        pd::texpack::WriteDumpPng(pd::texpack::DumpSubfolder(false) / name, rgba.data(), w, h);
    }
    if (!n64_rgba.empty())
      pd::texpack::WriteDumpPng(pd::texpack::DumpSubfolder(true) / name, n64_rgba.data(), n64_w, n64_h);
  };
  g_texture_worker.push(std::move(job));  // (nobody waits for it)
}

// Sets `t` up for the guest texture of fetch constant `f`: where its data is, whether the
// game may rewrite it (dynamic) and its content hash. False (t.slot = UINT32_MAX) for a
// format or size not uploaded, or memory that can't be read.
bool fetch_begin(ResolvedTexture& t, const uint32_t* f) {
  const uint32_t fmt = f[1] & 0x3F, dim = (f[5] >> 9) & 3;
  const bool tiled = (f[0] >> 31) & 1;
  const uint32_t width = (f[2] & 0x1FFF) + 1, height = ((f[2] >> 13) & 0x1FFF) + 1;
  const uint32_t pitch = ((f[0] >> 22) & 0x1FF) * 32;
  const uint32_t phys = f[1] & 0xFFFFF000u;
  TexFormat tf;
  if ((dim != 1 && dim != 3) || !tex_format(fmt, tf) || width > 4096 || height > 4096) {
    t.slot = UINT32_MAX;
    static uint64_t logged = 0;
    if (fmt < 64 && !(logged & (1ull << fmt))) {
      logged |= 1ull << fmt;
      REXKRNL_WARN("PDNATIVE texture format {} dim {} {}x{} not uploaded yet", fmt, dim, width, height);
    }
    return false;
  }
  const uint32_t bh = (height + tf.block - 1) / tf.block, pitch_blocks = std::max<uint32_t>(pitch, width) / tf.block;
  const uint32_t span = dim == 3 ? cube_face_stride(f) * 6
                        : tiled ? ((pitch_blocks + 31) & ~31u) * ((bh + 31) & ~31u) * tf.bpb : pitch_blocks * bh * tf.bpb;
  // Base addresses stored in the 0xE0000000 range (CAFF-loaded textures) are
  // read 4 KB on, like shader microcode (tested: the title logo only decodes
  // there); true physical addresses go through the mapped alias.
  const uint32_t addr = phys >= 0xE0000000u ? gpu_view(phys) : cpu_view_of_physical(phys & 0x1FFFFFFFu, span);
  if (!addr) { t.slot = UINT32_MAX; return false; }
  t.dynamic = phys < 0xE0000000u;
  t.addr = addr;
  t.span = span;
  if (t.dynamic) {
    hash_bytes_seh(addr, span, &t.content);
    t.checked_frame = g.frames + 1;
  } else if (!REXCVAR_GET(gpu_native_stage_textures)) {
    hash_bytes_seh(addr, span, &t.content);  // (test: kept to count stale ones in begin_frame)
  }
  return true;
}

// The pack map the standby's pictures go in: the shown pack's or the one being prepared when
// it is that pack (one copy of each picture), else pack_alt. nullptr: no pack in the standby.
std::unordered_map<uint32_t, ResolvedTexture>* sb_map() {
  if (!g.sb_active || !g.sb.index || g.sb.index->name.empty()) return nullptr;
  const auto same = [](const std::shared_ptr<const pd::texpack::Index>& a,
                       const std::shared_ptr<const pd::texpack::Index>& b) {
    return a && b && a->name == b->name && a->version == b->version;
  };
  if (same(g.sb.index, g.pack_index)) return &g.pack;
  if (same(g.sb.index, g.prep.index)) return &g.pack_next;
  return &g.pack_alt;
}

// A texture drawn while the other slot's look is kept ready (HANDOVER 4dp): its picture in
// that look started, so G can show it in the next frame: the pack's picture (decoded and
// uploaded off the frame), else the base: the N64 picture (made here, a few a frame) or the
// remastered texture (prepared on the texture worker, committed at the start of a frame).
void standby_touch(uint32_t tex, const uint32_t* f) {
  if (!g.sb_seen.insert(tex).second) return;  // (once a frame)
  const bool n64 = g.sb.n64 && pd::n64tex::GetStatus() == pd::n64tex::Status::kReady;
  const bool rooms = n64 == g.n64_on ? pd::n64tex::RoomsDrawing() : (n64 && pd::n64tex::RoomsWanted());
  if (auto* map = sb_map()) {
    PackChoice c;
    if (pack_choice_in(g.sb.index, n64, rooms, *map, tex, f, &c)) {
      if (map->find(c.key) == map->end()) {
        ++g.sb_new;
        pack_slot_in(*map, *g.sb.index, c, true);
      }
      return;
    }
  }
  if (const int id = classic_id_for(tex, f, n64, rooms); id >= 0) {
    const auto it = g.classic.find(uint32_t(id));
    if (it != g.classic.end() && (it->second.texture || it->second.slot == UINT32_MAX)) return;
    ++g.sb_new;
    if (g.sb_classic_left == 0) return;  // (next frame)
    --g.sb_classic_left;
    classic_slot(id, f, true);
    return;
  }
  const uint64_t key = fnv1a(reinterpret_cast<const uint8_t*>(f), sizeof(uint32_t) * 6);
  if (g.textures_by_fetch.count(key)) return;  // (made, being made, or not uploadable)
  ResolvedTexture& t = g.textures_by_fetch[key];
  ++g.sb_new;
  if (!fetch_begin(t, f)) return;
  // (on the pack workers, at their low priority: the texture worker stays free for the
  // textures the look shown is waiting for)
  auto job = std::make_shared<TextureJob>();
  std::memcpy(job->f, f, sizeof(uint32_t) * 6);
  job->addr = t.addr;
  job->tex = tex;
  job->make = [job_f = std::array<uint32_t, 6>{f[0], f[1], f[2], f[3], f[4], f[5]}, addr = t.addr,
               tex](PreparedTexture& p) { prepare_texture(job_f.data(), addr, tex, p); };
  t.job = job;
  g_pack_workers.push(job);
  g.sb_base_pending.push_back(key);
}

uint32_t texture_slot(uint32_t tex, bool may_commit = false) {
  if (!tex) return 0;
  if (REXCVAR_GET(pd_n64_trace)) {
    static std::unordered_set<uint32_t> seen;
    if (seen.insert(tex).second) {
      int which = -1;
      const int id = bank_texture_id(tex, &which);
      REXKRNL_INFO("[n64] tex {:08X} id {} arr {} base {:08X} fetch {:08X} {:08X} stage {}", tex, id, which,
                   g32(tex + 28 + 4) & 0xFFFFF000u, g32(tex + 28), g32(tex + 28 + 8), g32(kStageNum));
    }
  }
  // (Frame smoothing: a draw reading a picture resolved in an earlier frame - feedback.)
  const auto note_feedback = [may_commit, tex](const ResolvedTexture& rt) {
    if (may_commit && g_interp.on && rt.written_frame && rt.written_frame != g.frames + 1) {
      g_interp.feedback_frame = g.frames + 1;
      if (rt.texture && std::find(g_interp.fed.begin(), g_interp.fed.end(), rt.texture.get()) == g_interp.fed.end())
        g_interp.fed.push_back(rt.texture.get());
      static int logged = 0;
      if (logged < 3) {
        ++logged;
        REXKRNL_INFO("PDNATIVE frame smoothing: frame {} draw {} samples {:08X} ({}x{}, span {}, depth {}) resolved in frame {}",
                     g.frames + 1, g.draws, tex, rt.w, rt.h, rt.span, g.depth_sets.count(tex) ? 1 : 0, rt.written_frame);
      }
    }
  };
  const auto r = g.resolved.find(tex);
  if (r != g.resolved.end()) {
    if (r->second.depth_pending && may_commit) {
      r->second.depth_used_frame = g.frames + 1;
      copy_pending_depth(tex, r->second);
    }
    note_feedback(r->second);
    return resolved_slot(tex, r->second);
  }
  uint32_t f[6];
  for (int i = 0; i < 6; ++i) f[i] = g32(tex + 28 + i * 4);
  if (const auto rb = g.resolved_base.find(f[1] & 0xFFFFF000u); rb != g.resolved_base.end()) {
    const auto rr = g.resolved.find(rb->second);
    if (rr != g.resolved.end() && rr->second.texture) {
      note_feedback(rr->second);
      return resolved_slot(tex, rr->second);
    }
  }
  if (may_commit && pd::texpack::Dumping()) dump_texture_once(tex, f);
  if (may_commit && REXCVAR_GET(pd_texture_pack_coverage)) coverage_note(tex, f);
  if (may_commit && g.prep.index && !g.prep_done) prep_touch(tex, f);
  // (The other slot's pictures wait while frames are held for the shown pack's: 4dv.)
  if (may_commit && g.sb_active && g.hold_since == 0 && !g.stage_window) standby_touch(tex, f);
  // A texture pack's picture first (over the N64 or the remastered one), then
  // the N64 picture, then the game's own.
  if (PackChoice c; pack_choice(tex, f, &c)) {
    const uint32_t s = pack_slot(c, may_commit);
    if (s != UINT32_MAX) return s;
  }
  if (const int id = classic_id(tex, f); id >= 0) {
    const uint32_t s = classic_slot(id, f, may_commit);
    if (s != UINT32_MAX) return s;
  }
  const uint64_t key = fnv1a(reinterpret_cast<const uint8_t*>(f), sizeof(f));
  ResolvedTexture& t = g.textures_by_fetch[key];
  if (t.job) {  // on the worker
    if (!may_commit || !t.job->done.load(std::memory_order_acquire)) return 0;
    const std::shared_ptr<TextureJob> job = std::move(t.job);
    return commit_texture(t, job->result);
  }
  if (t.texture && t.dynamic && may_commit && t.checked_frame != g.frames + 1) {
    t.checked_frame = g.frames + 1;
    uint64_t h = 0;
    if (hash_bytes_seh(t.addr, t.span, &h) && h != t.content) {
      // Rewritten by the game: upload again (the old copy and its slot stay
      // until the frames in flight are done with them).
      g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
      t.content = h;
      PreparedTexture p;
      prepare_texture(f, t.addr, tex, p);
      return commit_texture(t, p);
    }
  }
  if (t.texture || t.slot == UINT32_MAX || !may_commit) return t.texture ? t.slot : 0;
  struct Timer {
    double t0 = now_ms();
    ~Timer() { g.tex_ms += now_ms() - t0; ++g.tex_n; }
  } timer;
  if (!fetch_begin(t, f)) return 0;
  const uint32_t addr = t.addr;
  // In level, a burst of new textures (new objects coming into view) used to
  // cost a 25 ms frame: past ~1 ms of texture work in a frame they go to the
  // worker, and the draws using them wait a frame or two. Frames that ask for
  // many at once are level loads, which are long anyway: those stay here, so
  // a level doesn't open with missing textures.
  // The front end (stage 90) loads in the frame, as the Xenos path does: on
  // the worker, the main menu's first frame or two drew without its pages and
  // photo, showing the bare green folder for a moment.
  ++g.tex_requests;
  if (REXCVAR_GET(gpu_native_async_textures) && g32(kStageNum) != 90u &&
      g.tex_ms + (now_ms() - timer.t0) > 1.0 && g.tex_requests <= 24) {
    auto job = std::make_shared<TextureJob>();
    std::memcpy(job->f, f, sizeof(f));
    job->addr = addr;
    job->tex = tex;
    t.job = job;
    g_texture_worker.push(std::move(job));
    return 0;
  }
  const double t_dec = now_ms();
  PreparedTexture p;
  prepare_texture(f, addr, tex, p);
  g.tex_decode_ms += now_ms() - t_dec;
  return commit_texture(t, p);
}

// True while the texture's data is still being prepared on the worker: draws
// using it wait (the object appears a frame or two later instead of white).
bool texture_pending(uint32_t tex) {
  if (!tex || g.resolved.count(tex)) return false;
  uint32_t f[6];
  for (int i = 0; i < 6; ++i) f[i] = g32(tex + 28 + i * 4);
  // A texture pack's picture that is ready: drawn with it, whatever the base
  // picture (whose upload, started while the pack's was decoding, is never
  // collected and would keep the draw waiting) is doing.
  if (PackChoice c; pack_choice(tex, f, &c)) {
    const auto p = g.pack.find(c.key);
    if (p != g.pack.end() && p->second.texture) return false;
  }
  if (const int id = classic_id(tex, f); id >= 0) {  // the N64 picture is made in the draw: never waits
    const auto c = g.classic.find(uint32_t(id));
    if (c == g.classic.end() || c->second.texture || c->second.slot != UINT32_MAX) return false;
  }
  const auto it = g.textures_by_fetch.find(fnv1a(reinterpret_cast<const uint8_t*>(f), sizeof(f)));
  return it != g.textures_by_fetch.end() && it->second.job != nullptr;
}

// Sampler slot from the texture's fetch constant (filters, clamp modes, mip
// filter, anisotropy, LOD bias and mip range), as the SDK's Xenos texture
// cache sets its samplers up. Clamp and filter come from the device's copy of
// the fetch constant (device+1152 + sampler*24: SetTexture copies the
// texture's in, and SetSamplerState patches it there), not the texture header.
//   d3: 19-20 mag, 21-22 min, 23-24 mip filter (0 point, 1 linear, 2 base map),
//       25-27 aniso (0 off, n = 2^(n-1):1)
//   d4: 2-5 / 6-9 mip min / max level, 12-21 LOD bias (signed, 1/32 units)
// The Texture Filtering setting (anisotropic_override, -1 = the game's own; the
// Xenos plugin's default 3 = 4x when that cvar isn't loaded) applies as there:
// to linear, mipmapped sampling only.
uint32_t sampler_slot(uint32_t dev, uint32_t sampler, uint32_t tex) {
  if (!tex) return 0;
  const uint32_t fetch = dev + 1152 + sampler * 24;
  const uint32_t d0 = g32(fetch), d3 = g32(fetch + 12), d4 = g32(fetch + 16), d5 = g32(fetch + 20);
  const uint32_t clamp_x = (d0 >> 10) & 7, clamp_y = (d0 >> 13) & 7, mag = (d3 >> 19) & 3, min = (d3 >> 21) & 3;
  const uint32_t mip = (d3 >> 23) & 3, mip_min = (d4 >> 2) & 0xF, mip_max = std::max((d4 >> 6) & 0xF, mip_min);
  const int32_t bias = int32_t(d4 << 10) >> 22;  // bits 12-21, sign-extended
  const int32_t override_aniso = pd::g_native_aniso.load(std::memory_order_relaxed);
  uint32_t aniso = (d3 >> 25) & 7;
  // As the classic renderer (and GoldenEye d28d81b): the Texture Filtering
  // setting applies only to a texture that really has mips (a mip address;
  // without one the fetch constant's mip range is ignored and the game's own
  // anisotropy stays).
  const bool has_mips = (d5 >> 12) != 0 && mip_max > mip_min;
  if (override_aniso > -1 && override_aniso < 6 && mip != 2 && mag == 1 && min == 1 && has_mips) aniso = uint32_t(override_aniso);
  aniso = std::min<uint32_t>(aniso, 5);
  const uint64_t key = uint64_t(clamp_x) | clamp_y << 3 | mag << 6 | min << 8 | mip << 10 | aniso << 12 | mip_min << 15 |
                       mip_max << 19 | uint64_t(uint32_t(bias) & 0x3FF) << 23;
  const auto it = g.sampler_slots.find(key);
  if (it != g.sampler_slots.end()) return it->second;
  if (g.sampler_objects.size() >= kSamplerSlots - 1) return 0;
  auto addr = [](uint32_t c) {
    switch (c) {
      case 0: return RenderTextureAddressMode::WRAP;
      case 1: return RenderTextureAddressMode::MIRROR;
      case 2: case 3: case 5: return RenderTextureAddressMode::CLAMP;
      default: return RenderTextureAddressMode::BORDER;
    }
  };
  RenderSamplerDesc sd;
  sd.magFilter = mag == 0 ? RenderFilter::NEAREST : RenderFilter::LINEAR;
  sd.minFilter = min == 0 ? RenderFilter::NEAREST : RenderFilter::LINEAR;
  sd.mipmapMode = mip == 0 ? RenderMipmapMode::NEAREST : RenderMipmapMode::LINEAR;
  if (aniso) {
    sd.anisotropyEnabled = true;
    sd.maxAnisotropy = 1u << (aniso - 1);
  }
  sd.mipLODBias = float(bias) / 32.0f;
  sd.minLOD = float(mip_min);
  sd.maxLOD = mip == 2 ? float(mip_min) : float(mip_max);  // base map: no mips
  sd.addressU = addr(clamp_x);
  sd.addressV = addr(clamp_y);
  sd.addressW = RenderTextureAddressMode::CLAMP;
  g.sampler_objects.push_back(g.device->createSampler(sd));
  const uint32_t slot = uint32_t(g.sampler_objects.size());  // slot 0 = default
  g.samplers->setSampler(slot, g.sampler_objects.back().get());
  g.sampler_slots[key] = slot;
  return slot;
}

bool hash_bytes_seh(uint32_t addr, uint32_t bytes, uint64_t* out) {
  PD_GUARD_BEGIN
    *out = XXH3_64bits(gmem() + addr, bytes);
  PD_GUARD_FAULT
    return false;
  PD_GUARD_END
  return true;
}

// xxHash of every source's bytes for vertices [first, first + vcount).
bool hash_sources_seh(const Source* srcs, size_t n, uint32_t first, uint32_t vcount, uint64_t* out) {
  PD_GUARD_BEGIN
    uint64_t h = 0;
    for (size_t i = 0; i < n; ++i)
      h = XXH3_64bits_withSeed(gmem() + srcs[i].addr + size_t(first) * srcs[i].stride, size_t(vcount) * srcs[i].stride, h);
    *out = h;
  PD_GUARD_FAULT
    return false;
  PD_GUARD_END
  return true;
}

// --- render states from the device shadows --------------------------------
// Field locations come from the D3D render-state getters (d3d_functions.toml):
// RB_DEPTHCONTROL (+10548), PA_SU_SC_MODE_CNTL (+10568), RB_BLENDCONTROL
// (+11840), blend enables (+11844), RB_COLORCONTROL (+10556), ZEnable (+11868),
// ColorWriteEnable (+11852), AlphaRef float (+10500).
struct DrawState {
  bool z_enable, z_write, blend;
  uint8_t z_func, cull, src, dst, op, src_a, dst_a, op_a, write_mask;
  bool alpha_test;
  uint8_t alpha_func;
  float alpha_ref;
  bool alpha_to_mask;  // RB_COLORCONTROL bit 4: alpha also sets the MSAA coverage (soft text edges)
};

DrawState read_state(uint32_t dev) {
  DrawState st{};
  const uint32_t depth = g32(dev + 10548), mode = g32(dev + 10568), blend = g32(dev + 12024);
  const uint32_t enables = g32(dev + 12028), color = g32(dev + 10556);
  st.z_enable = g32(dev + 12052) != 0;
  st.z_write = (depth >> 2) & 1;
  st.z_func = (depth >> 4) & 7;
  st.cull = mode & 7;
  st.blend = (enables >> 31) & 1;
  st.src = blend & 0x1F; st.op = (blend >> 5) & 7; st.dst = (blend >> 8) & 0x1F;
  st.src_a = (blend >> 16) & 0x1F; st.op_a = (blend >> 21) & 7; st.dst_a = (blend >> 24) & 0x1F;
  if (!((enables >> 30) & 1)) { st.src_a = st.src; st.dst_a = st.dst; st.op_a = st.op; }
  st.write_mask = uint8_t(g32(dev + 12036) & 0xF);
  st.alpha_test = (color >> 3) & 1;
  st.alpha_func = color & 7;
  st.alpha_to_mask = (color >> 4) & 1;
  uint32_t ref = g32(dev + 10500);
  std::memcpy(&st.alpha_ref, &ref, 4);
  return st;
}
DrawState g_draw_state{};  // state of the draw being prepared (pipeline key + desc)

RenderBlend to_blend(uint8_t b) {
  switch (b) {
    case 0: return RenderBlend::ZERO;
    case 1: return RenderBlend::ONE;
    case 4: return RenderBlend::SRC_COLOR;
    case 5: return RenderBlend::INV_SRC_COLOR;
    case 6: return RenderBlend::SRC_ALPHA;
    case 7: return RenderBlend::INV_SRC_ALPHA;
    case 8: return RenderBlend::DEST_COLOR;
    case 9: return RenderBlend::INV_DEST_COLOR;
    case 10: return RenderBlend::DEST_ALPHA;
    case 11: return RenderBlend::INV_DEST_ALPHA;
    case 12: return RenderBlend::BLEND_FACTOR;
    case 13: return RenderBlend::INV_BLEND_FACTOR;
    case 16: return RenderBlend::SRC_ALPHA_SAT;
    default: return RenderBlend::ONE;
  }
}
RenderBlendOperation to_blend_op(uint8_t o) {
  switch (o) {
    case 1: return RenderBlendOperation::SUBTRACT;
    case 2: return RenderBlendOperation::MIN;
    case 3: return RenderBlendOperation::MAX;
    case 4: return RenderBlendOperation::REV_SUBTRACT;
    default: return RenderBlendOperation::ADD;
  }
}
RenderComparisonFunction to_cmp(uint8_t c) {
  switch (c) {
    case 0: return RenderComparisonFunction::NEVER;
    case 1: return RenderComparisonFunction::LESS;
    case 2: return RenderComparisonFunction::EQUAL;
    case 3: return RenderComparisonFunction::LESS_EQUAL;
    case 4: return RenderComparisonFunction::GREATER;
    case 5: return RenderComparisonFunction::NOT_EQUAL;
    case 6: return RenderComparisonFunction::GREATER_EQUAL;
    default: return RenderComparisonFunction::ALWAYS;
  }
}

// Decodes vcount vertices into out; returns false if guest memory faulted.
// Kept free of C++ objects so it can use SEH.
bool decode_vertices_seh(const Element* els, size_t n_els, const Source* srcs, const uint16_t* keys,
                         size_t n_keys, uint32_t first, uint32_t vcount, uint8_t* out, uint32_t host_stride,
                         const HostFmt* fmts, const uint32_t* offsets) {
  PD_GUARD_BEGIN
    for (uint32_t v = 0; v < vcount; ++v) {
      uint8_t* dst = out + uint64_t(v) * host_stride;
      for (size_t e = 0; e < n_els; ++e) {
        size_t k = 0;
        while (k < n_keys && keys[k] != els[e].stream) ++k;
        const Source& src = srcs[k];
        decode_element(els[e], src.addr + (first + v) * src.stride + els[e].offset, src.endian, dst + offsets[e], fmts[e]);
      }
    }
  PD_GUARD_FAULT
    return false;
  PD_GUARD_END
  return true;
}

// --- frame ------------------------------------------------------------------

void copy_scene_to(RenderTexture* dst);

void bind_target() {
  const bool scene = g.guest_depth != 0 || g.guest_rt == 0;
  if (scene) {
    if (g.guest_rt) g.scene_surface = g.guest_rt;
    if (g.bound_fb == g.scene_fb.get()) return;
    g.cmd->barriers(RenderBarrierStage::GRAPHICS,
                    {RenderTextureBarrier(g.scene.get(), RenderTextureLayout::COLOR_WRITE),
                     RenderTextureBarrier(g.scene_depth.get(), RenderTextureLayout::DEPTH_WRITE)});
    g.cmd->setFramebuffer(g.scene_fb.get());
    g.bound_fb = g.scene_fb.get();
    g.bound_color = g.scene.get();
    g.bound_scene = true;
    return;
  }
  Native::ColorTarget& t = g.color_targets[g.guest_rt];
  if (!t.color) {
    t.color = g.device->createTexture(RenderTextureDesc::ColorTarget(g_scene_w, g_scene_h, kSceneFormat));
    const RenderTexture* c = t.color.get();
    t.fb = g.device->createFramebuffer(RenderFramebufferDesc(&c, 1));
  }
  if (g.bound_fb == t.fb.get()) return;
  // EDRAM aliasing: a surface at the same EDRAM base as the scene starts out
  // holding the scene's pixels on the 360 (the title's post pass blends onto
  // them: without this the never-cleared target smeared old frames). The base
  // is the low 12 bits of the surface's colour info word (+24).
  const uint32_t base_rt = g32(g.guest_rt + 24) & 0xFFF;
  if (g.bound_scene && g.scene_surface && base_rt == (g32(g.scene_surface + 24) & 0xFFF)) {
    copy_scene_to(t.color.get());
    g.cmd->barriers(RenderBarrierStage::GRAPHICS,
                    {RenderTextureBarrier(g.scene.get(), RenderTextureLayout::COLOR_WRITE),
                     RenderTextureBarrier(g.scene_depth.get(), RenderTextureLayout::DEPTH_WRITE)});
  }
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(t.color.get(), RenderTextureLayout::COLOR_WRITE));
  g.cmd->setFramebuffer(t.fb.get());
  g.bound_fb = t.fb.get();
  g.bound_color = t.color.get();
  g.bound_scene = false;
}

void begin_frame() {
  if (g.recording) return;
  if (!g.warm.empty() && REXCVAR_GET(gpu_native_warm_shaders)) warm_registered_shaders();
  // The Anti-Aliasing setting changed: wait for the frames in flight, then new
  // scene targets with the new sample count (pipelines are keyed by it, and
  // the depth resolve pass is rebuilt for it).
  if (const RenderSampleCounts want = pick_msaa(); g.scene && want != g.msaa.sampleCount) {
    for (uint32_t i = 0; i < kFrames; ++i) {
      if (!g.pending[i]) continue;
      if (g.out.vk) pd::native_vk::WaitPresent(g.out.vk_handoff[i]);  // (the worker is done with the fence)
      g.queue->waitForCommandFence(g.fences[i].get());
      g.pending[i] = false;
    }
    // (Frame smoothing's in-between frames replay the scene targets after their frame's fence.)
    for (uint32_t i = 0; i < kFrames; ++i)
      for (uint32_t s = 0; s < Interp::kSubMax; ++s)
        if (g_interp.pending[i][s]) {
          g.queue->waitForCommandFence(g_interp.fences[i][s].get());
          g_interp.pending[i][s] = false;
        }
    g.msaa.sampleCount = want;
    g.bound_fb = nullptr;
    g.bound_color = nullptr;
    g.scene_fb.reset();
    create_scene_targets();
    for (auto& [dest, r] : g.resolved) {  // full-size depth resolves: made again with the new pass
      if (!g.depth_sets.count(dest) || !r.texture || r.span != 0) continue;
      g.retired_textures.push_back({g.frames, std::move(r.texture), r.slot});
      r.depth_pending = false;
    }
    g.depth_pending.clear();
    g.depth_sets.clear();
    g.depth_pipe.reset();
    g.depth_shader.reset();
    g.depth_layout.reset();
    g.depth_view.reset();
    g.depth_pass_failed = false;
    REXKRNL_INFO("PDNATIVE anti-aliasing: {}x MSAA", uint32_t(want));
  }
  // A new stage: its first frames held until the shown pack's pictures are ready
  // (hold_this_frame, HANDOVER 4dv).
  if (g32(kStageNum) != g.textures_stage) {
    g.stage_window = true;
    g.hold_open_until = now_ms() + 3000.0;
  }
  // A new stage (a level, or the front end) loads its textures where the last
  // one's were: the same fetch constants can then name a different picture
  // (Cradle after a run of levels showed red from an earlier one), and the
  // old ones would stay in video memory. Start the texture cache afresh.
  if (const uint32_t stage = g32(kStageNum); stage != g.textures_stage && !REXCVAR_GET(gpu_native_stage_textures)) {
    // Test (cache kept across stages): how many cached pictures the new stage
    // has overwritten in memory, i.e. would be drawn with the old picture.
    g.textures_stage = stage;
    size_t cached = 0, stale = 0;
    for (const auto& [key, t] : g.textures_by_fetch) {
      if (!t.texture || t.dynamic) continue;
      ++cached;
      uint64_t h = 0;
      if (hash_bytes_seh(t.addr, t.span, &h) && h != t.content) ++stale;
    }
    REXKRNL_INFO("PDNATIVE stage {}: {} cached level textures, {} now hold a different picture", stage, cached, stale);
  } else if (const uint32_t stage = g32(kStageNum); stage != g.textures_stage) {
    g.textures_stage = stage;
    size_t n = 0;
    for (auto& [key, t] : g.textures_by_fetch) {
      if (!t.texture) continue;
      g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
      ++n;
    }
    g.textures_by_fetch.clear();  // (a texture still on the worker is dropped with its job)
    size_t n64 = 0;
    for (auto& [id, t] : g.classic) {
      if (!t.texture) continue;
      g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
      ++n64;
    }
    g.classic.clear();
    size_t packed = 0;
    for (auto& [id, t] : g.pack) {
      if (!t.texture) continue;
      g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
      ++packed;
    }
    g.pack.clear();  // (a picture still on the worker is dropped with its job)
    for (auto& [id, t] : g.pack_next)
      if (t.texture) g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
    g.pack_next.clear();  // (a pack being prepared: its pictures for the new stage's textures)
    g.prep_frames = 0;
    for (auto& [id, t] : g.pack_alt)
      if (t.texture) g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
    g.pack_alt.clear();  // (the standby: made again for the new stage's textures)
    g.sb_base_pending.clear();
    g.sb_frames = 0;
    if (const int skipped = g_pack_wrong_shape.exchange(0))
      REXKRNL_INFO("[texpack] stage {}: {} pack pictures not used (their shape doesn't fit the texture)", stage,
                   skipped);
    if (n) REXKRNL_INFO("PDNATIVE stage {}: {} textures from the last stage released{}{}", stage, n,
                        n64 ? fmt::format(" (and {} N64 ones)", n64) : std::string(),
                        packed ? fmt::format(" (and {} from the texture pack)", packed) : std::string());
  }
  // Texture packs (HANDOVER 4do, 4dp): the look (the pack and the base) and the standby (the
  // other Texture Pack slot's look), read together, as of this frame. Another pack chosen
  // since the last frame: the standby's pictures take over if it is that pack (G), or the
  // ones prepared for it (its pictures for what is on screen are in already); the same pack's
  // index made again once the ROM loaded keeps the pictures whose file is the same; otherwise
  // the new one's come as they're drawn. The old pack's pictures become the standby's if it
  // is that pack now (G back is at once too), else they go.
  const auto retire_all = [](std::unordered_map<uint32_t, ResolvedTexture>& map) {
    for (auto& [id, t] : map)
      if (t.texture) g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
    map.clear();
  };
  const auto same_pack = [](const std::shared_ptr<const pd::texpack::Index>& a,
                            const std::shared_ptr<const pd::texpack::Index>& b) {
    return a && b && a->name == b->name && a->version == b->version;
  };
  // Pictures of `from` kept for index `to` (the same pack indexed again): those whose file is the same.
  const auto keep_same_files = [](std::unordered_map<uint32_t, ResolvedTexture>& map,
                                  const pd::texpack::Index& from, const pd::texpack::Index& to) {
    size_t kept = 0;
    for (auto it = map.begin(); it != map.end();) {
      const int id = int(it->first & 0x3FFF), source = int((it->first >> 14) & 3);
      const std::filesystem::path* was = from.Picture(source, id);
      const std::filesystem::path* now = to.Picture(source, id);
      if (was && now && *was == *now) {
        ++kept;
        ++it;
        continue;
      }
      if (it->second.texture) g.retired_textures.push_back({g.frames, std::move(it->second.texture), it->second.slot});
      it = map.erase(it);
    }
    return kept;
  };
  const double packs_t0 = now_ms();
  const pd::texpack::Looks looks = pd::texpack::CurrentLooks();
  const pd::texpack::Standby& sb = looks.standby;
  const bool standby_on = REXCVAR_GET(pd_texture_standby);
  {
    const pd::texpack::Look& look = looks.look;
    const bool rom_ready = pd::n64tex::GetStatus() == pd::n64tex::Status::kReady;
    g.n64_on = look.n64 && rom_ready;
    g.pack_hold = look.n64 && !rom_ready;
    std::shared_ptr<const pd::texpack::Index> index = look.index;
    const bool changed = !g.pack_index || index->version != g.pack_index->version || index->name != g.pack_index->name;
    // (the same pack over the other base look, e.g. after the ROM was imported, is a new look too)
    const bool prep_match = g.prep.index && g.prep.index->version == index->version &&
                            g.prep.index->name == index->name && g.prep.n64 == look.n64;
    if (changed || (prep_match && g.prep_done)) {
      std::unordered_map<uint32_t, ResolvedTexture> old;
      old.swap(g.pack);
      const std::shared_ptr<const pd::texpack::Index> old_index = g.pack_index;
      if (changed && same_pack(index, g.alt_index)) {
        size_t ready = 0;
        for (const auto& [key, t] : g.pack_alt) ready += t.texture ? 1 : 0;
        g.pack.swap(g.pack_alt);
        g.alt_index.reset();
        if (REXCVAR_GET(pd_texture_pack_trace)) g.pack_trace = 120;
        REXKRNL_INFO("[texpack] \"{}\" shown ({} look) from the pictures kept ready: {}", index->name,
                     look.n64 ? "N64" : "remastered", ready);
      } else if (prep_match) {
        size_t ready = 0;
        for (const auto& [key, t] : g.pack_next) ready += t.texture ? 1 : 0;
        g.pack.swap(g.pack_next);
        if (REXCVAR_GET(pd_texture_pack_trace)) g.pack_trace = 120;
        REXKRNL_INFO("[texpack] \"{}\" shown ({} look): {} pictures prepared, {:.0f} ms after it was asked for",
                     index->name, look.n64 ? "N64" : "remastered", ready, now_ms() - g.prep_t0);
        g.prep = {};
        g.prep_done = false;
      } else if (old_index && index->keep_from == old_index->version && index->name == old_index->name) {
        const size_t kept = keep_same_files(old, *old_index, *index);
        g.pack.swap(old);
        REXKRNL_INFO("[texpack] \"{}\" indexed again: {} pictures kept", index->name, kept);
      }
      if (!old.empty()) {
        if (same_pack(old_index, index)) {
          // (the same pack over the other base: its pictures for this one are the same keys)
          for (auto& [key, t] : old) {
            if (!g.pack.count(key)) g.pack.emplace(key, std::move(t));
            else if (t.texture) g.retired_textures.push_back({g.frames, std::move(t.texture), t.slot});
          }
          old.clear();
        } else if (standby_on && sb.valid && same_pack(sb.index, old_index)) {
          retire_all(g.pack_alt);
          g.pack_alt.swap(old);
          g.alt_index = old_index;
        } else {
          retire_all(old);
        }
      }
      g.pack_index = std::move(index);
    }
  }
  // A pack to prepare (pd_texture_packs.h RequestPrepare): a new request starts afresh, from
  // the standby's pictures if it is that pack (G pressed before they were all in).
  bool prep_check = false;
  uint32_t prep_new_last = 0;
  {
    const pd::texpack::Prepare req = pd::texpack::PendingPrepare();
    if (req.serial != g.prep_serial) {
      g.prep_serial = req.serial;
      if (req.index && same_pack(req.index, g.alt_index)) {
        retire_all(g.pack_next);
        g.pack_next.swap(g.pack_alt);
        g.alt_index.reset();
      } else if (standby_on && sb.valid && same_pack(g.prep.index, sb.index) && !same_pack(sb.index, g.pack_index) &&
                 !same_pack(req.index, g.prep.index)) {
        retire_all(g.pack_alt);  // (the old request was the standby's pack: its pictures kept for it)
        g.pack_alt.swap(g.pack_next);
        g.alt_index = g.prep.index;
      } else if (!same_pack(req.index, g.prep.index)) {
        retire_all(g.pack_next);
      }
      g.prep = req;
      g.prep_done = false;
      g.prep_frames = 0;
      g.prep_new = 0;
      g.prep_t0 = now_ms();
      if (REXCVAR_GET(pd_texture_pack_trace)) g.pack_trace = 120;
      if (req.index && g.pack_index && req.index->version == g.pack_index->version &&
          req.index->name == g.pack_index->name && req.n64 == pd::texpack::CurrentLook().n64) {
        g.prep = {};  // (shown already: nothing to take over)
        pd::texpack::MarkPrepared(req.serial);
      }
    }
    if (g.prep.index && !g.prep_done) {
      ++g.prep_frames;
      prep_new_last = g.prep_new;
      g.prep_new = 0;
      prep_check = true;
    }
  }
  // The standby (HANDOVER 4dp): kept only when it is valid and not the look shown (Texture
  // Pack 2 None: nothing, no memory); pack_alt holds its pack's pictures when that is neither
  // the pack shown nor the one being prepared (sb_map).
  {
    const bool same_look = sb.valid && same_pack(sb.index, g.pack_index) && sb.n64 == looks.look.n64;
    const bool active = standby_on && sb.valid && !same_look;
    if (sb.serial != g.sb.serial || active != g.sb_active) {
      g.sb_frames = 0;
      g.sb_base_pending.clear();
    }
    g.sb = sb;
    g.sb_active = active;
    const bool want_alt = active && sb.index && !sb.index->name.empty() && !same_pack(sb.index, g.pack_index) &&
                          !same_pack(sb.index, g.prep.index);
    if (!want_alt) {
      if (g.alt_index || !g.pack_alt.empty()) {
        retire_all(g.pack_alt);
        g.alt_index.reset();
      }
    } else if (!same_pack(g.alt_index, sb.index)) {
      if (g.alt_index && sb.index->keep_from == g.alt_index->version && sb.index->name == g.alt_index->name)
        keep_same_files(g.pack_alt, *g.alt_index, *sb.index);
      else
        retire_all(g.pack_alt);
      g.alt_index = sb.index;
    }
    if (!active && g.sb_marked) {
      g.sb_marked = 0;
    }
    if (standby_on && sb.valid && same_look && g.sb_marked != sb.serial) {
      // (the look shown is the standby: ready as it is)
      g.sb_marked = sb.serial;
      pd::texpack::MarkStandbyReady(sb.serial, true);
    }
    g.sb_seen.clear();
    g.sb_new_last = g.sb_new;
    g.sb_new = 0;
    g.sb_classic_left = 8;
    if (active) ++g.sb_frames;
  }
  if (const double ms = now_ms() - packs_t0; ms > 3.0)
    REXKRNL_INFO("[texpack] the look's pictures sorted in {:.1f} ms", ms);
  if (g_interp.on) {
    g_interp.cur.clear();
    g_interp.vsrc.clear();
    g_interp.next_pending = false;
  }
  g.cmd->begin();
  g.prof_active = g.prof_pool && REXCVAR_GET(gpu_native_profile_frame) > 0 &&
                  g.frames + 1 == uint64_t(REXCVAR_GET(gpu_native_profile_frame));
  if (g_vulkan) {  // Vulkan queries are reset before use, outside a render pass
    if (g.timestamps) g.cmd->resetQueryPool(g.timestamps.get(), g.slot * 2, 2);
    if (g.prof_active) g.cmd->resetQueryPool(g.prof_pool.get(), 0, g.prof_pool->getCount());
  }
  g_occ.list_reset = false;
  g.layout_bound = false;
  g.bound_fb = nullptr;
  bind_target();
  if (g.timestamps) g.cmd->writeTimestamp(g.timestamps.get(), g.slot * 2);
  g.prof_labels.clear();
  if (g.prof_active) { g.cmd->writeTimestamp(g.prof_pool.get(), 0); g.prof_labels.push_back("start"); }
  g.recording = true;
  g.draws = g.skipped = 0;
  std::memset(g.skip_reason, 0, sizeof(g.skip_reason));
  // The pack being prepared: its decoded pictures uploaded (within the frame's budget),
  // and once every picture the last frames drew is in (or after 20 s), it is ready. Here,
  // with the frame recording (as a draw's own uploads): a picture that needs more room in the
  // upload ring then submits the frame so far (flush_mid_frame); before `recording` it only
  // reset the ring under copies already recorded, and a big picture (Ultimate's 3072x3510
  // font atlas) overwrote the ones before it (garbled menu text, 4do).
  if (prep_check) {
    struct Took {
      double t0 = now_ms();
      ~Took() {
        if (const double ms = now_ms() - t0; ms > 3.0) REXKRNL_INFO("[texpack] prepared pictures taken in {:.1f} ms", ms);
      }
    } took;
    uint32_t outstanding = 0, ready = 0;
    for (auto& [key, t] : g.pack_next) {
      if (t.texture) {
        ++ready;
        continue;
      }
      if (!t.job) continue;  // (unusable)
      if (!t.job->done.load(std::memory_order_acquire) || !take_pack_job(t)) {
        ++outstanding;
        continue;
      }
      ready += t.texture ? 1 : 0;
    }
    using pd::n64tex::Status;
    const Status rs = pd::n64tex::GetStatus();
    const bool rom_settled = !g.prep.n64 || (rs != Status::kLoading && rs != Status::kIdle);
    const double waited = now_ms() - g.prep_t0;
    if ((g.prep_frames >= 4 && outstanding == 0 && prep_new_last == 0 && rom_settled) || waited > 20000.0) {
      g.prep_done = true;
      pd::texpack::MarkPrepared(g.prep.serial);
      REXKRNL_INFO("[texpack] \"{}\" prepared ({} look): {} pictures in {:.0f} ms, {} frames{}", g.prep.index->name,
                   g.prep.n64 ? "N64" : "remastered", ready, waited, g.prep_frames,
                   outstanding ? fmt::format(" ({} not ready: the 20 s limit)", outstanding) : std::string());
    }
  }
  // The standby (HANDOVER 4dp): its finished pictures taken in (pack pictures the uploader
  // made: a descriptor each; remastered textures from the worker: committed within the
  // frame's budget), and it is ready for G once every picture the last frame drew is in.
  if (g.sb_active) {
    const double t0 = now_ms();
    struct Took {
      double t0;
      ~Took() {
        if (const double ms = now_ms() - t0; ms > 3.0) REXKRNL_INFO("[texpack] the standby's pictures taken in {:.1f} ms", ms);
      }
    } took{t0};
    uint32_t outstanding = 0, ready = 0;
    if (auto* map = sb_map()) {
      for (auto& [key, t] : *map) {
        if (t.texture) {
          ++ready;
          continue;
        }
        if (!t.job) continue;  // (unusable)
        if (!t.job->done.load(std::memory_order_acquire) || !take_pack_job(t)) {
          ++outstanding;
          continue;
        }
        ready += t.texture ? 1 : 0;
      }
    }
    std::erase_if(g.sb_base_pending, [&](uint64_t key) {
      const auto it = g.textures_by_fetch.find(key);
      if (it == g.textures_by_fetch.end()) return true;
      ResolvedTexture& t = it->second;
      if (!t.job) return true;  // (made, or not uploadable)
      if (!t.job->done.load(std::memory_order_acquire) || !pack_commit_fits(t)) {
        ++outstanding;
        return false;
      }
      const std::shared_ptr<TextureJob> job = std::move(t.job);
      commit_texture(t, job->result);
      return true;
    });
    const bool is_ready = g.sb_frames >= 2 && outstanding == 0 && g.sb_new_last == 0;
    if (is_ready != (g.sb_marked == g.sb.serial)) {
      g.sb_marked = is_ready ? g.sb.serial : 0;
      pd::texpack::MarkStandbyReady(g.sb.serial, is_ready);
      if (is_ready && g.sb_logged != g.sb.serial && (g.sb_logged = g.sb.serial))
        REXKRNL_INFO("[texpack] kept ready for G: {} ({} look), {} pack pictures, {} frames",
                     g.sb.index && !g.sb.index->name.empty() ? "\"" + g.sb.index->name + "\"" : std::string("no pack"),
                     g.sb.n64 ? "N64" : "remastered", ready, g.sb_frames);
    }
  }
}

void prof_mark(std::string label) {
  if (!g.prof_active || g.prof_labels.size() >= 4096) return;
  g.cmd->writeTimestamp(g.prof_pool.get(), uint32_t(g.prof_labels.size()));
  g.prof_labels.push_back(std::move(label));
}

// The draw samples an environment cube map: one of the remaster's reflective pixel shaders,
// the only ones that read c38.x as the reflectivity (HANDOVER 4dq / 4dw).
bool reflective_draw() {
  for (uint32_t s = 0; s < 16; ++s)
    if (g_textures[s] && !g.resolved.count(g_textures[s]) && ((g32(g_textures[s] + 48) >> 9) & 3) == 3) return true;
  return false;
}

void set_common_state(uint32_t dev) {
  // The root signature and the bindless tables stay bound for the whole
  // command list (re-setting them every draw reset all root bindings).
  if (!g.layout_bound) {
    g.cmd->setGraphicsPipelineLayout(g.layout.get());
    g.cmd->setGraphicsDescriptorSet(g.textures.get(), 0);
    g.cmd->setGraphicsDescriptorSet(g.textures.get(), 1);
    g.cmd->setGraphicsDescriptorSet(g.textures.get(), 2);
    g.cmd->setGraphicsDescriptorSet(g.samplers.get(), 3);
    g.layout_bound = true;
  }
  const uint32_t vp = dev + kDevViewport;
  float f[6];
  for (int i = 0; i < 6; ++i) {
    const uint32_t u = g32(vp + i * 4);
    std::memcpy(&f[i], &u, 4);
  }
  if (f[2] <= 0 || f[3] <= 0 || (g32(dev + 10572) & 0x3F) == 0) {
    f[0] = f[1] = 0; f[2] = float(kGuestW); f[3] = float(kGuestH); f[4] = 0; f[5] = 1;
  }
  const float vp_w = f[2], vp_h = f[3];  // in guest pixels (the half-pixel offset below)
  // Guest pixels -> scene pixels: x and width by scene_fx (Render Scale x the ultrawide widening),
  // y and height by scene_fy (the Render Scale). Unwidened both are the Render Scale, as before.
  const float fx = scene_fx(), fy = scene_fy();
  f[0] *= fx; f[1] *= fy; f[2] *= fx; f[3] *= fy;
  // Perfect Dark sets an inverted depth range (MinZ 1, MaxZ 0: reversed depth,
  // cleared to 0 and tested GREATER_EQUAL); GoldenEye's "MaxZ 1 if not above
  // MinZ" flattened all its depth to 1. Kept as given, within [0, 1].
  float zmin = std::clamp(f[4], 0.0f, 1.0f), zmax = zmin == std::clamp(f[5], 0.0f, 1.0f) ? 1.0f : std::clamp(f[5], 0.0f, 1.0f);
  // A backwards range is drawn as the classic renderer does (SDK util/draw.cpp):
  // a forward viewport with Z flipped in the vertex shader (z' = w - z, c19).
  // Direct3D 12 never allowed a reversed viewport depth range (some drivers
  // honour it, some don't); the depth values are the same either way.
  float depth_flip[2] = {1.0f, 0.0f};
  if (zmin > zmax && REXCVAR_GET(gpu_native_depth_flip_vs)) {
    std::swap(zmin, zmax);
    depth_flip[0] = -1.0f;
    depth_flip[1] = 1.0f;
  }
  RenderViewport viewport(f[0], f[1], f[2], f[3], zmin, zmax);
  g.cmd->setViewports(&viewport, 1);
  // The hardware scissor Xenos applies to every draw (the cut-scene letterbox
  // clips the sun's glow with it); the whole target if it is empty.
  {
    RenderRect scissor(0, 0, g_scene_w, g_scene_h);
    const uint32_t tl = g32(dev + kDevWindowScissorTL), br = g32(dev + kDevWindowScissorBR);
    const int32_t l = tl & 0x7FFF, t = (tl >> 16) & 0x7FFF, r = br & 0x7FFF, b = (br >> 16) & 0x7FFF;
    if (r > l && b > t) {  // (each edge by scene_x / scene_y: neighbouring boxes still meet exactly)
      const uint32_t w = g_scene_w, h = g_scene_h;
      scissor = RenderRect(int32_t(std::min(scene_x(uint32_t(l)), w)), int32_t(std::min(scene_y(uint32_t(t)), h)),
                           int32_t(std::min(scene_x(uint32_t(r)), w)), int32_t(std::min(scene_y(uint32_t(b)), h)));
    }
    g_scissor_from_game = true;
    g_scissor_op = UINT32_MAX;
    g.cmd->setScissors(&scissor, 1);
    g_scissor_from_game = false;
    if (g_interp.next_pending && g_scissor_op != UINT32_MAX) {  // (kept with the draw's record: room boxes)
      g_interp.next.sc = scissor;
      g_interp.next.sc_op = g_scissor_op;
    }
  }

  // Constants: guest big-endian floats -> little-endian.
  // Each shader's constants are only the bytes it reads (<hash>.cbsize), and a
  // block identical to one already uploaded for this submission is reused:
  // copying full 4 KB + 3.5 KB blocks per draw took ~3.7 ms of GPU time a frame.
  uint8_t* cbase = g.const_ptr + g.slot * kSlotConsts;
  auto swap_copy = [](uint8_t* dst, uint32_t src, uint32_t bytes) {
    const uint8_t* s = gmem() + src;
    for (uint32_t i = 0; i < bytes; i += 4) {
      uint32_t w;
      std::memcpy(&w, s + i, 4);
      w = __builtin_bswap32(w);
      std::memcpy(dst + i, &w, 4);
    }
  };
  // A texture whose pack picture the pack's pd-pack.txt draws without reflections
  // (no_reflection, HANDOVER 4dq): the remaster's reflective pixel shaders (the 12 that
  // sample an environment cube map) mix the lit colour towards the environment map's by
  // pixel constant c38.x (lerp(lit, env, saturate(c38.x * 1.15)), plus a highlight scaled
  // by it); c38.x = 0 for this draw leaves the lit colour alone. Only c38.x of those
  // shaders reads it (dxc -dumpbin of the shader cache); no other shader reads c38.
  // Only draws that sample an environment cube (the reflective shaders, the ones known to read
  // c38.x as the reflectivity): a shader that doesn't is left alone whatever it reads there.
  // A pack's reflection mask (<id>-reflect) decides by part instead (g_draw_matte, set by the draw).
  bool no_reflection = g_draw_matte;
  if (g.pack_index && g.pack_index->no_reflection_n && !g.pack_hold && !no_reflection && reflective_draw()) {
    for (uint32_t s = 0; s < 16 && !no_reflection; ++s) {
      if (!g_textures[s] || !g.pack_index->NoReflection(bank_texture_id(g_textures[s]))) continue;
      uint32_t f[6];
      for (int i = 0; i < 6; ++i) f[i] = g32(g_textures[s] + 28 + i * 4);
      PackChoice c;
      no_reflection = pack_choice(g_textures[s], f, &c);
    }
  }
  auto upload_block = [&](uint32_t src, uint32_t bytes, bool zero_c38x = false) -> uint64_t {
    alignas(16) uint8_t tmp[4096];
    bytes = std::max<uint32_t>(16, std::min<uint32_t>(bytes, 4096));
    swap_copy(tmp, src, bytes);
    if (zero_c38x && bytes >= 39 * 16) std::memset(tmp + 38 * 16, 0, 4);
    const uint64_t key = XXH3_64bits_withSeed(tmp, bytes, bytes);
    const auto it = g.const_dedup.find(key);
    if (it != g.const_dedup.end()) return it->second;
    const uint64_t off = const_alloc(bytes);
    if (off != UINT64_MAX) { std::memcpy(cbase + off, tmp, bytes); g.const_dedup[key] = off; }
    return off;
  };
  const uint64_t vs = upload_block(dev + kDevVsConsts, g_vs_cb_bytes);
  const uint64_t ps = upload_block(dev + kDevPsConsts, g_ps_cb_bytes, no_reflection);
  if (g_interp.next_pending) {  // frame interpolation: the draw's vertex constants, as uploaded
    const uint32_t bytes = std::max<uint32_t>(16, std::min<uint32_t>(g_vs_cb_bytes, 4096));
    g_interp.next.bytes = bytes;
    g_interp.next.c.resize(bytes / 4);
    swap_copy(reinterpret_cast<uint8_t*>(g_interp.next.c.data()), dev + kDevVsConsts, bytes);
  }
  const uint64_t shared = const_alloc(512);
  if (vs == UINT64_MAX || ps == UINT64_MAX || shared == UINT64_MAX) return;
  alignas(16) uint32_t sh[128] = {};
  for (uint32_t s = 0; s < 16; ++s) {
    sh[s] = texture_slot(g_textures[s]);       // Texture2D descriptor index
    // TextureCube descriptor index (XenosRecomp's shared constants: 2D at s, 3D
    // at 16 + s, cube at 32 + s, sampler at 48 + s).
    const bool cube = g_textures[s] && !g.resolved.count(g_textures[s]) && ((g32(g_textures[s] + 48) >> 9) & 3) == 3;
    sh[32 + s] = cube && sh[s] ? sh[s] : g.white_cube_slot;
    sh[48 + s] = sampler_slot(dev, s, g_textures[s]);  // sampler descriptor index
  }
  // A vertex shader's samplers (fetch constants 16-19): their own slots, 2D at 104 + n, cube at
  // 112 + n, sampler at 116 + n (pd_native_shaders.cpp move_vertex_samplers; issue #45).
  for (uint32_t n = 0; n < 4; ++n) {
    if (!(g_vs_vtex >> n & 1)) continue;
    const uint32_t t = g_textures[16 + n];
    sh[104 + n] = texture_slot(t);
    const bool cube = t && !g.resolved.count(t) && ((g32(t + 48) >> 9) & 3) == 3;
    sh[112 + n] = cube && sh[104 + n] ? sh[104 + n] : g.white_cube_slot;
    sh[116 + n] = sampler_slot(dev, 16 + n, t);
  }
  // Alpha test: the translated pixel shaders clip(alpha - threshold); only
  // GREATER / GREATER_EQUAL tests map onto that, others draw untested.
  const DrawState st = read_state(dev);
  float threshold = 0.0f;
  if (st.alpha_test && (st.alpha_func == 4 || st.alpha_func == 6)) {
    threshold = st.alpha_ref > 1.0f ? st.alpha_ref / 255.0f : st.alpha_ref;
    if (st.alpha_func == 4) threshold += 1.0f / 512.0f;
  }
  std::memcpy(&sh[68], &threshold, 4);  // g_AlphaThreshold (c17.x)
  sh[64] = (g32(dev + kDevVsBools) & 0xFFFF) | ((g32(dev + kDevPsBools) & 0xFFFF) << 16);  // g_Booleans
  sh[65] = 0;  // g_SwappedTexcoords (16-bit components are fixed on upload)
  sh[69] = g_spec_bits;  // g_NativeSpecConstants (c17.y)
  NTRACE("  bools {:08X} alpha ref {} threshold {} sampler0 slot {} fetch d0 {:08X} d3 {:08X}", sh[64], st.alpha_ref,
         threshold, sh[48], g32(dev + 1152), g32(dev + 1152 + 12));
  if (tracing()) {
    const float* c = reinterpret_cast<const float*>(cbase + vs);  // (GoldenEye read the upload ring here)
    std::string guest;
    // (Every constant the shader reads, up to 64: the lighting capture compares them.)
    for (uint32_t i = 0; i < std::min<uint32_t>(64, std::max<uint32_t>(8, g_vs_cb_bytes / 16)); ++i) {
      float f4[4];
      for (int k = 0; k < 4; ++k) { const uint32_t u = g32(dev + kDevVsConsts + i * 16 + k * 4); std::memcpy(&f4[k], &u, 4); }
      guest += fmt::format(" c{}[{} {} {} {}]", i, f4[0], f4[1], f4[2], f4[3]);
    }
    NTRACE("  guest vs consts{} ({} bytes uploaded)", guest, g_vs_cb_bytes);
    // PA_CL_CLIP_CNTL (bits 0-5: user clip planes), plane 0 and the scissor.
    float ucp0[4];
    for (int i = 0; i < 4; ++i) { const uint32_t u = g32(dev + kDevUserClipPlanes + i * 4); std::memcpy(&ucp0[i], &u, 4); }
    NTRACE("  clip cntl {:08X} ucp0 {} {} {} {} scissor {:08X} {:08X} en {:08X}", g32(dev + kDevClipCntl), ucp0[0],
           ucp0[1], ucp0[2], ucp0[3], g32(dev + kDevWindowScissorTL), g32(dev + kDevWindowScissorBR),
           g32(dev + 12032));
    std::string pguest;
    for (uint32_t i = 0; i < std::min<uint32_t>(40, std::max<uint32_t>(8, g_ps_cb_bytes / 16)); ++i) {
      float f4[4];
      for (int k = 0; k < 4; ++k) { const uint32_t u = g32(dev + kDevPsConsts + i * 16 + k * 4); std::memcpy(&f4[k], &u, 4); }
      pguest += fmt::format(" c{}[{} {} {} {}]", i, f4[0], f4[1], f4[2], f4[3]);
    }
    NTRACE("  guest ps consts{}", pguest);
    NTRACE("  vs c0-3 [{} {} {} {}] [{} {} {} {}] [{} {} {} {}] [{} {} {} {}]", c[0], c[1], c[2], c[3], c[4], c[5], c[6],
           c[7], c[8], c[9], c[10], c[11], c[12], c[13], c[14], c[15]);
    const float* pc = reinterpret_cast<const float*>(cbase + ps);
    NTRACE("  ps c0-1 [{} {} {} {}] [{} {} {} {}] ({} bytes)", pc[0], pc[1], pc[2], pc[3], pc[4], pc[5], pc[6], pc[7],
           g_ps_cb_bytes);
  }
  // c18: position scale / offset. PA_CL_VTE_CNTL (+10572, written by the
  // VIEWPORTENABLE setter: 0x43F on, 0x400 off). With the viewport transform off
  // the shader outputs window coordinates, mapped here to NDC for the target.
  const bool vte = (g32(dev + 10572) & 0x3F) != 0;
  // With PA_SU_VTX_CNTL's pixel centre at 0 (D3D9) the 360 puts pixel centres
  // on whole coordinates, D3D12 half a pixel on: those draws move right and
  // down by half a pixel, as XenosRecomp's g_HalfPixelOffset intends (without
  // it text lands on texel centres and comes out thinner than on Xenos).
  // Draws with the centre at 0.5 already match D3D12 and stay put, as on the
  // classic renderer (the SDK's draw util): offsetting a full-screen copy drawn
  // that way point-samples exactly between texels and drops and doubles pixel
  // columns and rows across the whole picture (found in GoldenEye, b2f09b5).
  // Half a pixel is 1 / the viewport's size in NDC: the pause menu's blur passes
  // draw into 256x256 and 128x128 viewports, and half a pixel of the game frame
  // there (1/1280 or 1/1920) left each pass sampling half a texel off, so the
  // blurred backdrop crept up and left and faded to black at its bottom edge.
  // All of c18 is in the guest viewport's own terms (NDC, guest pixels), so it needs nothing for the
  // Render Scale or the ultrawide widening: half a guest pixel stays 1 / vp_w across and 1 / vp_h down
  // however many scene pixels each axis gives a guest pixel (fill_half_pixel_gap covers the rest).
  const bool half = REXCVAR_GET(gpu_native_half_pixel) && (g32(dev + kDevVtxCntl) & 1) == 0;
  g.last_draw_half_pixel = half;
  float pos[4] = {1.0f, 1.0f, half ? 1.0f / vp_w : 0.0f, half ? -1.0f / vp_h : 0.0f};
  if (!vte) { pos[0] = 2.0f / vp_w; pos[1] = -2.0f / vp_h; pos[2] = -1.0f + pos[2]; pos[3] = 1.0f + pos[3]; }
  std::memcpy(&sh[72], pos, sizeof(pos));
  std::memcpy(&sh[76], depth_flip, sizeof(depth_flip));  // g_NativeDepthFlip (c19.xy)
  // User clip planes: PA_CL_CLIP_CNTL (0x2204) bits 0-5 enable PA_CL_UCP_0..5
  // (kDevUserClipPlanes), none while clipping is off (bit 16). Perfect Dark cuts
  // an open sliding door at the wall it slides into with plane 0 (issue #25).
  // g_NativeClipMask (c19.z), planes c20-c25 (pd_native_shaders.cpp).
  const uint32_t clip_cntl = g32(dev + kDevClipCntl);
  sh[78] = (clip_cntl & 0x10000) || !REXCVAR_GET(gpu_native_clip_planes) ? 0 : clip_cntl & 0x3F;
  for (uint32_t i = 0; i < 24; ++i) sh[80 + i] = g32(dev + kDevUserClipPlanes + i * 4);  // (read as host floats)
  std::memcpy(cbase + shared, sh, sizeof(sh));
  if (g_interp.next_pending && sh[78]) g_interp.next.shc.assign(sh, sh + 128);  // (its planes blend: InterpDraw::shc)
  if (g_vulkan) {
    const uint64_t at = g.const_gpu[g.slot]->getDeviceAddress();
    const uint64_t addrs[3] = {at + vs, at + ps, at + shared};
    g.cmd->setGraphicsPushConstants(0, addrs, 0, sizeof(addrs));
  } else {
    g.cmd->setGraphicsRootDescriptor(RenderBufferReference(g.const_gpu[g.slot].get(), vs), 0);
    g.cmd->setGraphicsRootDescriptor(RenderBufferReference(g.const_gpu[g.slot].get(), ps), 1);
    g.cmd->setGraphicsRootDescriptor(RenderBufferReference(g.const_gpu[g.slot].get(), shared), 2);
  }
}

// --- pipelines ----------------------------------------------------------------
//
// A pipeline's first creation on a PC costs the driver's compile: 13-29 ms for
// the one to three new pipelines a level shows when it starts or a new effect
// first appears, the only hitches left in play. The driver keeps what it
// compiled in its own disk cache (a pipeline it has seen costs ~0.1 ms), so
// every pipeline's description (shader hashes and state: no game data) goes on
// a list, and at boot a worker thread creates each listed pipeline whose
// shaders are cached; the game thread's own creation then finds it in the
// driver's cache. The list is the shader cache's pipelines.bin (what this PC
// has drawn) plus native_pipelines.bin beside the exe (every level, recorded
// on the developer's PC), so a first play starts warm too.

struct PipeRecord {  // one pipeline as listed (version 1, little-endian, no padding)
  uint64_t vs = 0, ps = 0;  // shader hashes
  uint8_t topo = 0, scene = 0, samples = 1, n_els = 0;
  uint8_t z_enable = 0, z_write = 0, z_func = 0, cull = 0;  // cull: 0 none, 1 front, 2 back
  uint8_t blend = 0, src = 0, dst = 0, op = 0, src_a = 0, dst_a = 0, op_a = 0, write_mask = 0;
  uint8_t alpha_to_mask = 0, reserved[7] = {};
  struct El {
    uint32_t type = 0;
    uint8_t usage = 0, index = 0;
    int8_t exp = 0;
    uint8_t reserved = 0;
  } els[16];
};
static_assert(sizeof(PipeRecord) == 168, "PipeRecord is stored as it is");
constexpr uint32_t kPipeListMagic = 0x4C504450;  // "PDPL"
constexpr uint32_t kPipeListVersion = 1;

// What reaches the pipeline, nothing else: state the pipeline ignores (blend
// factors with blending off, the depth test with depth off) is zeroed, so it
// doesn't make a second pipeline. Shaders by hash, not by host object: a
// shader the game releases and makes again keeps its pipelines.
PipeRecord make_record(uint64_t vs, uint64_t ps, const std::vector<Element>& els, RenderPrimitiveTopology topo) {
  const DrawState& st = g_draw_state;
  PipeRecord r;
  r.vs = vs;
  r.ps = ps;
  r.topo = uint8_t(topo);
  r.scene = g.bound_scene;
  r.samples = g.bound_scene ? uint8_t(g.msaa.sampleCount) : 1;
  r.n_els = uint8_t(std::min<size_t>(els.size(), std::size(r.els)));
  for (uint32_t e = 0; e < r.n_els; ++e) {
    r.els[e].type = els[e].type;
    r.els[e].usage = els[e].usage;
    r.els[e].index = els[e].index;
    r.els[e].exp = els[e].exp;
  }
  if (r.scene && st.z_enable) { r.z_enable = 1; r.z_write = st.z_write; r.z_func = st.z_func; }
  r.cull = (st.cull & 3) == 0 ? 0 : st.cull == 2 ? 1 : 2;
  if (st.blend) {
    r.blend = 1;
    r.src = st.src; r.dst = st.dst; r.op = st.op;
    r.src_a = st.src_a; r.dst_a = st.dst_a; r.op_a = st.op_a;
  }
  r.write_mask = st.write_mask;
  r.alpha_to_mask = r.scene && st.alpha_to_mask && r.samples > 1;
  return r;
}

// The creation description for a record (inputs: storage the description points into).
RenderGraphicsPipelineDesc describe_pipeline(const PipeRecord& r, RenderShader* vs, RenderShader* ps,
                                             std::vector<RenderInputElement>& inputs, RenderInputSlot& slot) {
  inputs.clear();
  uint32_t offset = 0;
  for (uint32_t e = 0; e < r.n_els; ++e) {
    Element el{};
    el.type = r.els[e].type;
    el.usage = r.els[e].usage;
    el.index = r.els[e].index;
    el.exp = r.els[e].exp;
    const HostFmt hf = host_format(el);
    if (el.usage < std::size(kSemantics))
      inputs.emplace_back(kSemantics[el.usage], el.index, vk_location(el.usage, el.index), hf.format, 0, offset);
    offset += hf.size;
  }
  slot = RenderInputSlot(0, offset);
  RenderGraphicsPipelineDesc d;
  d.pipelineLayout = g.layout.get();
  d.vertexShader = vs;
  d.pixelShader = ps;
  d.primitiveTopology = RenderPrimitiveTopology(r.topo);
  d.renderTargetFormat[0] = kSceneFormat;
  d.multisampling = RenderMultisampling(RenderSampleCounts(r.samples));
  d.alphaToCoverageEnabled = r.alpha_to_mask;
  RenderBlendDesc blend = RenderBlendDesc::Copy();
  blend.blendEnabled = r.blend;
  blend.srcBlend = to_blend(r.src); blend.dstBlend = to_blend(r.dst); blend.blendOp = to_blend_op(r.op);
  blend.srcBlendAlpha = to_blend(r.src_a); blend.dstBlendAlpha = to_blend(r.dst_a); blend.blendOpAlpha = to_blend_op(r.op_a);
  blend.renderTargetWriteMask = r.write_mask;
  d.renderTargetBlend[0] = blend;
  d.depthEnabled = r.z_enable;
  d.depthWriteEnabled = r.z_enable && r.z_write;
  d.depthFunction = to_cmp(r.z_func);
  d.frontFace = RenderFrontFace::CLOCKWISE;
  d.cullMode = r.cull == 0 ? RenderCullMode::NONE : r.cull == 1 ? RenderCullMode::FRONT : RenderCullMode::BACK;
  d.renderTargetCount = 1;
  d.depthTargetFormat = r.scene ? RenderFormat::D32_FLOAT : RenderFormat::UNKNOWN;
  d.inputSlots = &slot;
  d.inputSlotsCount = 1;
  d.inputElements = inputs.data();
  d.inputElementsCount = uint32_t(inputs.size());
  return d;
}

struct PipeList {
  std::mutex mutex;
  std::unordered_set<uint64_t> listed;  // records in this PC's pipelines.bin
  bool loaded = false;
};
PipeList g_pipe_list;

std::wstring user_pipe_list_path() { return pd::native_shaders::CacheDir() + L"\\pipelines.bin"; }

std::vector<PipeRecord> read_pipe_list(const std::wstring& path) {
  std::vector<PipeRecord> out;
  FILE* f = _wfopen(path.c_str(), L"rb");
  if (!f) return out;
  uint32_t head[3] = {};
  if (std::fread(head, 4, 3, f) == 3 && head[0] == kPipeListMagic && head[1] == kPipeListVersion &&
      head[2] == sizeof(PipeRecord)) {
    // Records; a header again in between is skipped (the first test builds
    // wrote one before every record).
    for (;;) {
      uint32_t peek[3] = {};
      const long at = std::ftell(f);
      if (std::fread(peek, 4, 3, f) != 3) break;
      if (std::memcmp(peek, head, sizeof(head)) != 0) std::fseek(f, at, SEEK_SET);
      PipeRecord r;
      if (std::fread(&r, sizeof(r), 1, f) != 1) break;
      out.push_back(r);
    }
  }
  std::fclose(f);
  return out;
}

// Puts a pipeline the game thread just made on this PC's list (once).
void list_pipeline(const PipeRecord& r, uint64_t key) {
  std::lock_guard<std::mutex> lock(g_pipe_list.mutex);
  if (!g_pipe_list.loaded) {
    for (const PipeRecord& old : read_pipe_list(user_pipe_list_path()))
      g_pipe_list.listed.insert(XXH3_64bits(&old, sizeof(old)));
    g_pipe_list.loaded = true;
  }
  if (!g_pipe_list.listed.insert(key).second) return;
  const std::wstring path = user_pipe_list_path();
  FILE* f = _wfopen(path.c_str(), L"ab");
  if (!f) return;
  std::fseek(f, 0, SEEK_END);  // (append mode reports position 0 until the first write)
  if (std::ftell(f) == 0) {
    const uint32_t head[3] = {kPipeListMagic, kPipeListVersion, uint32_t(sizeof(PipeRecord))};
    std::fwrite(head, 4, 3, f);
  }
  std::fwrite(&r, sizeof(r), 1, f);
  std::fclose(f);
}

// The boot worker: creates every listed pipeline whose shaders are cached (and
// drops it: the driver keeps the compiled result), then again every 10 s for
// those whose shaders were not translated yet, for up to 10 minutes.
void warm_pipelines() {
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
  std::vector<PipeRecord> todo = read_pipe_list(exe_dir() + L"\\native_pipelines.bin");
  const size_t shipped = todo.size();
  for (const PipeRecord& r : read_pipe_list(user_pipe_list_path())) todo.push_back(r);
  {
    // Scene pipelines at the scene's current sample count (the shipped list was
    // recorded without anti-aliasing; the Anti-Aliasing setting changes it).
    const uint8_t samples = uint8_t(g.msaa.sampleCount);
    std::unordered_set<uint64_t> seen;
    std::vector<PipeRecord> unique;
    for (PipeRecord r : todo) {
      if (r.scene) r.samples = samples;
      if (r.samples <= 1) r.alpha_to_mask = 0;
      if (seen.insert(XXH3_64bits(&r, sizeof(r))).second) unique.push_back(r);
    }
    todo = std::move(unique);
  }
  if (todo.empty()) return;
  std::unordered_map<uint64_t, std::unique_ptr<RenderShader>> shaders;
  auto shader = [&](uint64_t hash, bool vertex) -> RenderShader* {
    auto& s = shaders[hash];
    if (!s) {
      HostShader hs;
      hs.hash = hash;
      if (load_cached_shader(hs, vertex)) s = std::move(hs.shader);
    }
    return s.get();
  };
  size_t made = 0;
  double ms = 0;
  for (int pass = 0; pass < 60 && !todo.empty(); ++pass) {
    if (pass) std::this_thread::sleep_for(std::chrono::seconds(10));
    std::vector<PipeRecord> later;
    const size_t before = made;
    for (const PipeRecord& r : todo) {
      RenderShader* vs = shader(r.vs, true);
      RenderShader* ps = r.ps ? shader(r.ps, false) : nullptr;
      if (!vs || (r.ps && !ps)) {
        later.push_back(r);
        if (!vs) shaders.erase(r.vs);  // look again next pass
        if (r.ps && !ps) shaders.erase(r.ps);
        continue;
      }
      std::vector<RenderInputElement> inputs;
      RenderInputSlot slot;
      const RenderGraphicsPipelineDesc d = describe_pipeline(r, vs, ps, inputs, slot);
      const double t0 = now_ms();
      g.device->createGraphicsPipeline(d);
      ms += now_ms() - t0;
      ++made;
    }
    todo = std::move(later);
    if (made != before || pass == 0)
      REXKRNL_INFO("PDNATIVE pipeline warm-up: {} of the listed made in {:.0f} ms ({} from the shipped list), {} waiting "
                   "for their shaders", made, ms, shipped, todo.size());
  }
}

RenderPipeline* pipeline_for(uint64_t vs_hash, RenderShader* vs, uint64_t ps_hash, RenderShader* ps,
                             const std::vector<Element>& els, RenderPrimitiveTopology topo) {
  const PipeRecord r = make_record(vs_hash, ps_hash, els, topo);
  const uint64_t key = XXH3_64bits(&r, sizeof(r));
  const bool known = g.pipelines.count(key) != 0;
  auto& p = g.pipelines[key];
  if (p || known) return p.get();  // known && !p: creation failed before
  std::vector<RenderInputElement> inputs;
  RenderInputSlot slot;
  const RenderGraphicsPipelineDesc d = describe_pipeline(r, vs, ps, inputs, slot);
  if (REXCVAR_GET(gpu_native_log_creation)) {
    std::string desc;
    for (const RenderInputElement& in : inputs)
      desc += fmt::format(" {}{}:slot{}+{}:fmt{}", in.semanticName, in.semanticIndex, in.slotIndex,
                          in.alignedByteOffset, int(in.format));
    desc += fmt::format(" [slot {} stride {}]", slot.index, slot.stride);
    REXKRNL_INFO("PDNATIVE pipeline {:016X}:{}", key, desc);
  }
  const double t0 = now_ms();
  p = g.device->createGraphicsPipeline(d);
  g.pipe_ms += now_ms() - t0;
  ++g.pipe_n;
  drain_debug_messages("pipeline");
#if PD_NATIVE_D3D12
  if (p && (g_vulkan ? !static_cast<VulkanGraphicsPipeline*>(p.get())->vk
                     : !static_cast<D3D12GraphicsPipeline*>(p.get())->d3d)) {
#else
  if (p && !static_cast<VulkanGraphicsPipeline*>(p.get())->vk) {
#endif
    REXKRNL_WARN("PDNATIVE pipeline {:016X} failed to create; its draws are skipped", key);
    p.reset();
  }
  if (p) {
    // Listed with the alpha-to-coverage the game asked for, whatever the scene's
    // sample count now, so a list recorded at 1x also warms the anti-aliased
    // pipelines (warm_pipelines drops it again at 1x).
    PipeRecord listed = r;
    listed.alpha_to_mask = r.scene && g_draw_state.alpha_to_mask;
    list_pipeline(listed, XXH3_64bits(&listed, sizeof(listed)));
  }
  return p.get();
}

// One draw. indices == nullptr: non-indexed, `count` vertices from `first`.
// up_data != 0: vertices come from guest memory directly (DrawVerticesUP /
// Begin/EndVertices) with stride up_stride, as stream 0.
// idx_addr != 0: indexed draw, `count` indices from guest memory at idx_addr
// (32-bit when idx_wide, else 16-bit), read only when the cached list is stale.
// Applies a resolve's deferred clears to the scene target (bound here).
void apply_pending_clears() {
  if (!g.pending_clear_color && !g.pending_clear_depth) return;
  g.cmd->barriers(RenderBarrierStage::GRAPHICS,
                  {RenderTextureBarrier(g.scene.get(), RenderTextureLayout::COLOR_WRITE),
                   RenderTextureBarrier(g.scene_depth.get(), RenderTextureLayout::DEPTH_WRITE)});
  g.cmd->setFramebuffer(g.scene_fb.get());
  if (g.pending_clear_color) g.cmd->clearColor(0, g.pending_color);
  if (g.pending_clear_depth) {
    depth_will_change();
    g.cmd->clearDepthStencil(true, true, g.pending_depth, 0);
    g.depth_clear = g.pending_depth;
    g.depth_written = false;
    ++g.depth_gen;
  }
  g.pending_clear_color = g.pending_clear_depth = false;
  g.bound_fb = nullptr;  // bind whatever the game has set again
  bind_target();
  NTRACE("  deferred resolve clears applied");
}

void native_draw(uint32_t dev, uint32_t prim, uint32_t count, const uint32_t* indices,
                 int32_t base_vertex, uint32_t first, uint32_t up_data, uint32_t up_stride,
                 bool restart_16 = true, uint32_t idx_addr = 0, bool idx_wide = false) {
  if (!ensure_device() || count == 0) return;
  begin_frame();
  const double t_start = now_ms();
  struct Total {
    double t0;
    ~Total() { g.sect[4] += now_ms() - t0; }
  } total{t_start};
  const uint32_t vs_obj = g32(dev + kDevVertexShader);
  RenderShader* vs = host_shader(vs_obj, true);
  RenderShader* ps = host_shader(g32(dev + kDevPixelShader), false);
  if (!vs || !ps) {
    NTRACE("skip prim {} n {}: vs {:08X} {} ps {:08X} {}", prim, count, vs_obj, vs != nullptr,
           g32(dev + kDevPixelShader), ps != nullptr);
    if (tracing() && !ps) {
      const uint32_t o = g32(dev + kDevPixelShader);
      std::string w;
      for (uint32_t i = 0; i < 24; ++i) w += fmt::format(" {:08X}", g32(o + i * 4));
      NTRACE("ps object{}", w);
    }
    ++g.skipped; ++g.skip_reason[0]; return;
  }
  {  // gpu_native_hide_vs: leave out draws with that vertex shader (debugging; read every draw)
    const std::string hide_vs = REXCVAR_GET(gpu_native_hide_vs);
    if (!hide_vs.empty() && fmt::format("{:016X}", g.shaders[vs_obj].hash) == hide_vs) return;
  }
  {  // gpu_native_skip_ps: leave out draws with that pixel shader (debugging)
    static const std::string skip = REXCVAR_GET(gpu_native_skip_ps);
    if (!skip.empty() && fmt::format("{:016X}", g.shaders[g32(dev + kDevPixelShader)].hash) == skip) return;
  }
  HostShader& vsh = g.shaders[vs_obj];
  if (!vsh.container.empty()) {
    const uint32_t shader_off = __builtin_bswap32(*reinterpret_cast<const uint32_t*>(&vsh.container[24]));
    const uint32_t phys_off = __builtin_bswap32(*reinterpret_cast<const uint32_t*>(&vsh.container[shader_off]));
    const uint32_t live = gpu_view(g32(vs_obj + 32));
    if (live) parse_vertex_inputs(vsh.container, vsh, live + phys_off);
  }
  // A shader whose vertex fetches are still templates (format 0: D3D fills them
  // in for the bound declaration, which in hung mode it doesn't do; Perfect
  // Dark's quad and sprite shader) takes its layout from the declaration.
  const bool templ = std::any_of(vsh.inputs.begin(), vsh.inputs.end(),
                                 [](const Element& el) { return (el.type & 0x3F) == 0; });
  const bool use_decl = g32(dev + kDevVertexDecl) && (templ || REXCVAR_GET(gpu_native_prefer_decl));
  const bool from_shader = !vsh.inputs.empty() && !use_decl;
  const double t_parsed = now_ms();
  g.sect[0] += t_parsed - t_start;
  const uint32_t decl = from_shader ? 0 : g32(dev + kDevVertexDecl);
  std::vector<Element> els = from_shader ? vsh.inputs : read_decl(decl);
  if (els.empty()) {
    static int logged = 0;
    if (logged++ < 4)
      REXKRNL_WARN("PDNATIVE empty decl {:08X}: +0 {:08X} +24 {:08X} +28 {:08X} +52 {:08X} {:08X} {:08X}", decl,
                   decl ? g32(decl) : 0, decl ? g32(decl + 24) : 0, decl ? g32(decl + 28) : 0,
                   decl ? g32(decl + 52) : 0, decl ? g32(decl + 56) : 0, decl ? g32(decl + 60) : 0);
    ++g.skipped; ++g.skip_reason[1]; return;
  }

  // Index list (rebased to the vertex range actually used); fans -> lists.
  // Indexed draws keep the converted list on the GPU between frames, checked
  // against an xxHash of the guest indices.
  Native::IndexCacheEntry* ientry = nullptr;
  uint64_t icontent = 0;
  if (idx_addr) {
    const uint32_t bytes = count * (idx_wide ? 4 : 2);
    if (!hash_bytes_seh(idx_addr, bytes, &icontent)) { ++g.skipped; ++g.skip_reason[3]; return; }
    const uint64_t key = XXH3_64bits_withSeed(&idx_addr, 4, (uint64_t(count) << 32) ^ (uint64_t(prim) << 8) ^ idx_wide) ^
                         uint64_t(uint32_t(base_vertex)) * 0x9E3779B97F4A7C15ull;
    ientry = &g.index_cache[key];
    ientry->last_frame = g.frames;
  }
  // A traced frame decodes every draw afresh (the geometry log below needs the indices and vertices).
  const std::string hide = REXCVAR_GET(gpu_native_hide);  // test: see gpu_native_hide
  if (prim == 8) ientry = nullptr;  // rect lists: made-up corners, not cached
  const bool ihit = !tracing() && hide.empty() && ientry && ientry->buffer && ientry->content == icontent;
  std::vector<uint32_t> idx;
  // Rect lists (primitive 8): three corners per rectangle, the GPU makes the
  // fourth (v1 + v2 - v0). Each rect becomes two triangles whose fourth corner
  // is an extra vertex after the decoded ones (index kRectCorner + n until the
  // indices are rebased). Perfect Dark draws its Perfect Menu blur this way.
  constexpr uint32_t kRectCorner = 0xF0000000u;
  std::vector<uint32_t> rect_src;  // per rect: its three corners' indices
  uint32_t rects = 0;
  std::vector<uint32_t> hidden_tris;  // gpu_native_hide's triangles, traced below
  int64_t lo = 0;
  uint32_t vcount = 0, icount = 0;
  RenderPrimitiveTopology topo = RenderPrimitiveTopology::TRIANGLE_LIST;
  if (ihit) {
    lo = ientry->lo; vcount = ientry->vcount; icount = ientry->count; topo = ientry->topo;
  } else {
  if (idx_addr) {
    idx.resize(count);
    for (uint32_t i = 0; i < count; ++i) idx[i] = idx_wide ? g32(idx_addr + i * 4) : g16(idx_addr + i * 2);
  } else if (indices) idx.assign(indices, indices + count);
  else for (uint32_t i = 0; i < count; ++i) idx.push_back(first + i);
  // Everything becomes a triangle (or point/line) list. Index 0xFFFF / 0xFFFFFFFF
  // is the primitive-restart cut (D3DRS_PRIMITIVERESETINDEX): strips and fans
  // restart there, list triangles touching it are dropped.
  const uint32_t restart = ((indices || idx_addr) && restart_16) ? 0xFFFFu : 0xFFFFFFFFu;
  std::vector<uint32_t> list;
  switch (prim) {
    case 4:
      for (size_t i = 0; i + 2 < idx.size(); i += 3)
        if (idx[i] != restart && idx[i + 1] != restart && idx[i + 2] != restart)
          list.insert(list.end(), {idx[i], idx[i + 1], idx[i + 2]});
      break;
    case 5: case 6: {  // fan / strip, split at restart
      size_t start = 0;
      for (size_t i = 0; i <= idx.size(); ++i) {
        if (i < idx.size() && idx[i] != restart) continue;
        for (size_t k = start; k + 2 < i; ++k) {
          if (prim == 5) list.insert(list.end(), {idx[start], idx[k + 1], idx[k + 2]});
          else if (((k - start) & 1) == 0) list.insert(list.end(), {idx[k], idx[k + 1], idx[k + 2]});
          else list.insert(list.end(), {idx[k + 1], idx[k], idx[k + 2]});
        }
        start = i + 1;
      }
      break;
    }
    case 13:  // quad list
      // Split along the 1-3 diagonal, as the classic renderer does (its quad
      // geometry shader emits the strip 0, 1, 3, 2), so a quad that isn't flat
      // or evenly lit shades the same in both (GoldenEye d28d81b).
      for (size_t i = 0; i + 3 < idx.size(); i += 4)
        list.insert(list.end(), {idx[i], idx[i + 1], idx[i + 3], idx[i + 1], idx[i + 2], idx[i + 3]});
      break;
    case 8:  // rect list
      for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        const uint32_t d = kRectCorner + rects++;
        rect_src.insert(rect_src.end(), {idx[i], idx[i + 1], idx[i + 2]});
        list.insert(list.end(), {idx[i], idx[i + 1], idx[i + 2], idx[i + 2], idx[i + 1], d});
      }
      break;
    case 1: topo = RenderPrimitiveTopology::POINT_LIST; list = idx; break;
    case 2: topo = RenderPrimitiveTopology::LINE_LIST; list = idx; break;
    case 3: topo = RenderPrimitiveTopology::LINE_STRIP; list = idx; break;
    default: ++g.skipped; ++g.skip_reason[2]; return;
  }
  idx.swap(list);
  if (idx.empty()) return;
  if (!hide.empty()) {  // gpu_native_hide: "a-b" draws, or "d:a-b" triangles of draw d
    unsigned d = 0, a = 0, b = 0;
    if (std::sscanf(hide.c_str(), "%u:%u-%u", &d, &a, &b) == 3) {
      if (g.draws == d && prim != 1 && prim != 2 && prim != 3) {
        std::vector<uint32_t> kept;
        hidden_tris.clear();
        for (size_t t = 0; t + 2 < idx.size(); t += 3)
          if (t / 3 < a || t / 3 > b) kept.insert(kept.end(), {idx[t], idx[t + 1], idx[t + 2]});
          else hidden_tris.insert(hidden_tris.end(), {idx[t], idx[t + 1], idx[t + 2]});
        if (kept.empty()) { ++g.draws; return; }
        idx.swap(kept);
      }
    } else if (std::sscanf(hide.c_str(), "%u-%u", &a, &b) == 2 && g.draws >= a && g.draws <= b) {
      ++g.draws;
      return;
    }
  }
  lo = INT64_MAX;
  int64_t hi = INT64_MIN;
  for (uint32_t i : idx) {
    if (rects && i >= kRectCorner) continue;
    lo = std::min<int64_t>(lo, int64_t(i) + base_vertex);
    hi = std::max<int64_t>(hi, int64_t(i) + base_vertex);
  }
  if (lo < 0 || hi - lo > 1'000'000) { ++g.skipped; ++g.skip_reason[3]; return; }
  vcount = uint32_t(hi - lo + 1);
  icount = uint32_t(idx.size());
  }
  const double t_indexed = now_ms();
  g.sect[1] += t_indexed - t_parsed;

  // Sources per fetch slot / stream. The shader path reads the device's vertex
  // fetch constants (device+1152 + slot*8: physical address | type, size |
  // endian); fetch constants hold physical addresses, which the CPU sees at
  // 0xA0000000+. The declaration path uses SetStreamSource; UP draws read
  // up_data. Everything is decoded into one interleaved host stream.
  std::vector<uint16_t> keys;
  std::vector<Source> sources;
  for (const Element& el : els) {
    if (std::find(keys.begin(), keys.end(), el.stream) != keys.end()) continue;
    keys.push_back(el.stream);
    Source src;
    if (up_data) { src.addr = up_data; src.stride = up_stride; src.endian = 2 | 4; }
    else if (from_shader) {
      const uint32_t d0 = g32(dev + 1152 + el.stream * 8), d1 = g32(dev + 1152 + el.stream * 8 + 4);
      const uint32_t phys = d0 & 0x1FFFFFFCu;
      src.endian = d1 & 3;
      const auto st = vsh.strides.find(el.stream);
      src.stride = st != vsh.strides.end() ? st->second : 0;
      // A vfetch with no stride (Perfect Dark's quad shader, whose microcode D3D
      // leaves as the template here): D3D stream s is fetch slot 95 - s, so the
      // stride comes from SetStreamSource.
      if (!src.stride && el.stream >= 80 && el.stream <= 95 && g_streams[95 - el.stream].vb)
        src.stride = g_streams[95 - el.stream].stride;
      src.addr = cpu_view_of_physical(phys, (uint32_t(lo) + vcount) * src.stride);
    } else if (el.stream < 16 && g_streams[el.stream].vb) {
      const uint32_t vb = g_streams[el.stream].vb;
      // (0xE0000000+ buffers: the data is 4 KB on, as for index buffers.)
      src.addr = gpu_view(g32(vb + 24) & ~3u) + g_streams[el.stream].offset;
      src.stride = g_streams[el.stream].stride;
      src.endian = g32(vb + 28) & 3;
    }
    if (!src.addr || !src.stride) {
      NTRACE("skip prim {} n {}: no source for stream {} ({}; vs {:016X} decl {:08X}; fetch {:08X} {:08X}; vb {:08X} "
             "stride {})", prim, count, el.stream, up_data ? "UP" : from_shader ? "fetch" : "decl", vsh.hash, decl,
             g32(dev + 1152 + el.stream * 8), g32(dev + 1152 + el.stream * 8 + 4),
             el.stream < 16 ? g_streams[el.stream].vb : 0, src.stride);
      ++g.skipped; ++g.skip_reason[4]; return;
    }
    sources.push_back(src);
  }
  std::vector<HostFmt> hfmts;
  std::vector<uint32_t> hoffsets;
  uint32_t host_stride = 0;
  for (const Element& el : els) {
    hfmts.push_back(host_format(el));
    hoffsets.push_back(host_stride);
    host_stride += hfmts.back().size;
  }
  // Textures first (their uploads may flush the ring), then room for this
  // draw's vertices, indices and constants in one go.
  // (and a vertex shader's own samplers, 16-19, only when it declares them: those slots keep
  // whatever the last such draw set)
  const uint8_t vtex = g.shaders[vs_obj].vtex;
  for (uint32_t s = 0; s < 20; ++s)
    if (s < 16 || (vtex >> (s - 16) & 1)) texture_slot(g_textures[s], true);
  for (uint32_t s = 0; s < 20; ++s)
    if ((s < 16 || (vtex >> (s - 16) & 1)) && texture_pending(g_textures[s])) { ++g.skipped; ++g.skip_reason[6]; return; }
  ensure_room(uint64_t(host_stride) * vcount + uint64_t(icount) * 4 + 16384);
  // Static geometry is decoded once and kept in a GPU buffer, found again by
  // the draw's layout and source range and checked against an xxHash of the
  // guest bytes (decoding every draw every frame cost ~47 ms a frame in Dam).
  // Data that keeps changing, and UP draws, go through the upload ring.
  const uint64_t vbytes = uint64_t(host_stride) * (vcount + rects);
  uint64_t layout = XXH3_64bits(sources.data(), sources.size() * sizeof(Source));
  for (const Element& el : els)  // field by field: Element has a padding byte
    layout = layout * 0x100000001B3ull ^ (uint64_t(el.stream) | uint64_t(el.offset) << 16 | uint64_t(el.type) << 32) ^
             (uint64_t(el.usage) << 8 | el.index | uint64_t(uint8_t(el.exp)) << 16 | uint64_t(el.swizzle) << 24) *
                 0xC2B2AE3D27D4EB4Full;
  layout ^= (uint64_t(lo) << 32 | vcount) * 0x9E3779B97F4A7C15ull;
  // A pack's reflection mask (<id>-reflect, HANDOVER 4dw) for a texture this draw samples with
  // an environment cube (the remaster's reflective shaders): whether this part of the model is
  // drawn without reflections, decided once per part from its vertices' texture coordinates
  // (which needs them decoded: a part not decided yet skips the vertex cache once).
  g_draw_matte = false;
  const pd::texpack::Index::ReflectMask* rmask = nullptr;
  uint64_t rkey = 0;
  if (g.pack_index && g.pack_index->reflect_n && !g.pack_hold && reflective_draw()) {
    for (uint32_t s = 0; s < 16 && !rmask; ++s) {
      if (!g_textures[s]) continue;
      const int id = bank_texture_id(g_textures[s]);
      const auto* m = g.pack_index->Reflect(id);
      if (!m) continue;
      uint32_t f[6];
      for (int i = 0; i < 6; ++i) f[i] = g32(g_textures[s] + 28 + i * 4);
      if (PackChoice c; pack_choice(g_textures[s], f, &c)) {
        rmask = m;
        rkey = layout ^ (uint64_t(id) * 0xA24BAED4963EE407ull) ^ (uint64_t(g.pack_index->version) * 0x9FB21C651E98DF25ull);
      }
    }
  }
  const auto rpart = rmask ? g_reflect_parts.find(rkey) : g_reflect_parts.end();
  const bool need_uv = rmask && rpart == g_reflect_parts.end();
  if (rmask && !need_uv) g_draw_matte = rpart->second;
  Native::VertexCacheEntry* entry = up_data || rects ? nullptr : &g.vertex_cache[layout];
  uint64_t content = 0;
  const double t_h = now_ms();
  const bool hashed = !entry || hash_sources_seh(sources.data(), sources.size(), uint32_t(lo), vcount, &content);
  g.hash_ms += now_ms() - t_h;
  if (!hashed) {
    ++g.skipped; ++g.skip_reason[4]; return;
  }
  RenderBufferReference vref;
  const bool hit = !tracing() && !need_uv && entry && entry->buffer && entry->content == content;
  if (entry) entry->last_frame = g.frames;
  if (hit) ++g.vcache_hits; else ++g.vcache_misses;
  const uint64_t voff = hit ? 0 : upload_alloc(vbytes, 16);
  if (voff == UINT64_MAX) return;
  const double t_vd = now_ms();
  const bool decoded = hit || decode_vertices_seh(els.data(), els.size(), sources.data(), keys.data(), keys.size(),
                                                  uint32_t(lo), vcount, g.upload_ptr + voff, host_stride,
                                                  hfmts.data(), hoffsets.data());
  g.vdecode_ms += now_ms() - t_vd;
  if (!decoded) {
    static int logged = 0;
    if (logged++ < 8)
      REXKRNL_WARN("PDNATIVE vertex read faulted: {} sources, first {:08X} stride {} endian {}, vertices {}..{} ({})",
                   sources.size(), sources[0].addr, sources[0].stride, sources[0].endian, lo, lo + vcount - 1,
                   up_data ? "UP" : from_shader ? "fetch" : "decl");
    ++g.skipped; ++g.skip_reason[4];
    return;
  }
  if (need_uv) {
    // Each vertex's first texture coordinates on the mask: the part is matte when most of them
    // lie on black (below half grey). Its vertices are the draw's range (one part of the model).
    size_t uv = els.size();
    for (size_t e = 0; e < els.size() && uv == els.size(); ++e)
      if (els[e].usage == 5 && els[e].index == 0 && hfmts[e].kind != HostKind::kRaw && hfmts[e].size >= 8) uv = e;
    uint32_t black = 0;
    if (uv < els.size())
      for (uint32_t i = 0; i < vcount; ++i) {
        float t[2];
        std::memcpy(t, g.upload_ptr + voff + uint64_t(i) * host_stride + hoffsets[uv], 8);
        black += rmask->At(t[0], t[1], g.pack_index->pc_port) < 128 ? 1 : 0;
      }
    g_draw_matte = uv < els.size() && vcount && black * 2 > vcount;
    if (g_reflect_parts.size() > 4096) g_reflect_parts.clear();
    g_reflect_parts[rkey] = g_draw_matte;
    static std::unordered_set<uint64_t> logged;
    if (logged.size() < 64 && logged.insert(uint64_t(vcount) << 32 ^ std::hash<std::string>()(rmask->file) ^ g_draw_matte).second)
      REXKRNL_INFO("[texpack] {}: a part of {} vertices ({} on black) drawn {}", rmask->file, vcount, black,
                   g_draw_matte ? "without reflections" : "with its reflections");
  }
  size_t rect_pos = els.size();  // the position element (for the right-angle corner)
  for (size_t e = 0; e < els.size(); ++e)
    if (els[e].usage == 0 && hfmts[e].kind != HostKind::kRaw && hfmts[e].size >= 8 && rect_pos == els.size()) rect_pos = e;
  for (uint32_t r = 0; r < rects; ++r) {
    uint8_t* base = g.upload_ptr + voff;
    uint32_t v[3] = {rect_src[r * 3], rect_src[r * 3 + 1], rect_src[r * 3 + 2]};
    // The corner opposite the longest edge (the diagonal) is the right angle,
    // as xenia finds it; the fourth corner mirrors it across the diagonal.
    if (rect_pos < els.size()) {
      auto xy = [&](uint32_t i, float* f) {
        std::memcpy(f, base + uint64_t(int64_t(i) + base_vertex - lo) * host_stride + hoffsets[rect_pos], 8);
      };
      float p0[2], p1[2], p2[2];
      xy(v[0], p0); xy(v[1], p1); xy(v[2], p2);
      auto d2 = [](const float* x, const float* y) { return (x[0] - y[0]) * (x[0] - y[0]) + (x[1] - y[1]) * (x[1] - y[1]); };
      const float e01 = d2(p0, p1), e02 = d2(p0, p2), e12 = d2(p1, p2);
      if (e02 > e12 && e02 > e01) std::swap(v[0], v[1]);       // corner at v1
      else if (e01 > e12 && e01 > e02) std::swap(v[0], v[2]);  // corner at v2
      idx[r * 6 + 3] = v[2];
      idx[r * 6 + 4] = v[1];
    }
    const uint8_t* a = base + uint64_t(int64_t(v[0]) + base_vertex - lo) * host_stride;
    const uint8_t* b = base + uint64_t(int64_t(v[1]) + base_vertex - lo) * host_stride;
    const uint8_t* c = base + uint64_t(int64_t(v[2]) + base_vertex - lo) * host_stride;
    uint8_t* d = base + uint64_t(vcount + r) * host_stride;
    for (size_t e = 0; e < els.size(); ++e) {
      const uint32_t o = hoffsets[e], n = hfmts[e].size;
      const HostKind k = hfmts[e].kind;
      if ((k == HostKind::kF32 || k == HostKind::kRecord) && !uint_usage(els[e].usage)) {
        for (uint32_t i = 0; i + 4 <= n; i += 4) {
          float fa, fb, fc;
          std::memcpy(&fa, a + o + i, 4); std::memcpy(&fb, b + o + i, 4); std::memcpy(&fc, c + o + i, 4);
          const float fd = fb + fc - fa;
          std::memcpy(d + o + i, &fd, 4);
        }
      } else if (k == HostKind::kU8x4) {
        for (uint32_t i = 0; i < 4; ++i) d[o + i] = uint8_t(std::clamp(int(b[o + i]) + int(c[o + i]) - int(a[o + i]), 0, 255));
      } else {
        std::memcpy(d + o, c + o, n);  // (integers and half floats: the third corner's)
      }
    }
  }
  bool entry_written = false;  // (its content changed: its kept vertices too, below)
  if (hit) {
    vref = RenderBufferReference(entry->buffer.buffer, entry->buffer.offset);
  } else if (entry && (!entry->buffer || entry->misses < 4)) {
    if (entry->buffer) ++entry->misses;
    entry->interp_verts.reset();
    entry_written = true;
    if (!entry->buffer || entry->capacity < vbytes) {
      retire(g.vertex_pool, entry->buffer);
      entry->buffer = pool_alloc(g.vertex_pool, vbytes);
      entry->capacity = class_bytes(entry->buffer.size_class);
    }
    g.cmd->barriers(RenderBarrierStage::COPY, RenderBufferBarrier(entry->buffer.buffer, RenderBufferAccess::WRITE));
    g.cmd->copyBufferRegion(RenderBufferReference(entry->buffer.buffer, entry->buffer.offset),
                            RenderBufferReference(g.upload.get(), voff), vbytes);
    g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderBufferBarrier(entry->buffer.buffer, RenderBufferAccess::READ));
    entry->content = content;
    vref = RenderBufferReference(entry->buffer.buffer, entry->buffer.offset);
  } else {
    vref = RenderBufferReference(g.upload.get(), voff);
  }
  const double t_decoded = now_ms();
  g.sect[2] += t_decoded - t_indexed;
  std::vector<RenderInputSlot> slots{RenderInputSlot(0, host_stride)};
  std::vector<RenderVertexBufferView> views{RenderVertexBufferView(vref, uint32_t(vbytes))};
  RenderBufferReference iref;
  if (ihit) {
    iref = RenderBufferReference(ientry->buffer.buffer, ientry->buffer.offset);
  } else {
    auto rebase = [&](uint32_t i) {
      return rects && i >= kRectCorner ? int64_t(vcount + (i - kRectCorner)) : int64_t(i) + base_vertex - lo;
    };
    const uint64_t ibytes = uint64_t(icount) * (vcount + rects < 0xFFFF ? 2 : 4);
    const uint64_t ioff = upload_alloc(ibytes, 16);
    if (ioff == UINT64_MAX) return;
    if (vcount + rects < 0xFFFF) {  // rebased indices fit 16 bits: half the size and bandwidth
      uint16_t* id = reinterpret_cast<uint16_t*>(g.upload_ptr + ioff);
      for (size_t i = 0; i < idx.size(); ++i) id[i] = uint16_t(rebase(idx[i]));
    } else {
      uint32_t* id = reinterpret_cast<uint32_t*>(g.upload_ptr + ioff);
      for (size_t i = 0; i < idx.size(); ++i) id[i] = uint32_t(rebase(idx[i]));
    }
    if (ientry && (!ientry->buffer || ientry->misses < 4)) {
      if (ientry->buffer) ++ientry->misses;
      if (!ientry->buffer || ientry->capacity < ibytes) {
        retire(g.index_pool, ientry->buffer);
        ientry->buffer = pool_alloc(g.index_pool, ibytes);
        ientry->capacity = class_bytes(ientry->buffer.size_class);
      }
      g.cmd->barriers(RenderBarrierStage::COPY, RenderBufferBarrier(ientry->buffer.buffer, RenderBufferAccess::WRITE));
      g.cmd->copyBufferRegion(RenderBufferReference(ientry->buffer.buffer, ientry->buffer.offset),
                              RenderBufferReference(g.upload.get(), ioff), ibytes);
      g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderBufferBarrier(ientry->buffer.buffer, RenderBufferAccess::READ));
      ientry->content = icontent; ientry->lo = lo; ientry->vcount = vcount; ientry->count = icount; ientry->topo = topo;
      iref = RenderBufferReference(ientry->buffer.buffer, ientry->buffer.offset);
    } else {
      iref = RenderBufferReference(g.upload.get(), ioff);
    }
  }

  g_spec_bits = 2;
  for (const Element& el : els) {
    uint32_t cb = 4;
    (void)cb;
    if ((el.usage == 3 || el.usage == 6 || el.usage == 7) && ((el.type & 0x3F) == 16 || (el.type & 0x3F) == 17))
      g_spec_bits |= 1;
  }
  g_draw_state = read_state(dev);
  bind_target();
  if (g.bound_scene) apply_pending_clears();
  g.draws_since_resolve = true;
  if (g.bound_scene && g_draw_state.z_enable && g_draw_state.z_write) {
    depth_will_change();
    g.depth_written = true;
    ++g.depth_gen;
  }
  RenderPipeline* pipe = pipeline_for(g.shaders[vs_obj].hash, vs, ps ? g.shaders[g32(dev + kDevPixelShader)].hash : 0,
                                      ps, els, topo);
  if (!pipe) { ++g.skipped; ++g.skip_reason[5]; return; }
  g_vs_cb_bytes = g.shaders[vs_obj].cb_bytes;
  g_vs_vtex = g.shaders[vs_obj].vtex;
  g_ps_cb_bytes = g.shaders[g32(dev + kDevPixelShader)].cb_bytes;
  if (g_interp.on) {  // frame interpolation: what pairs this draw with the last frame's
    g_interp.next = {};
    g_interp.next.vs = g.shaders[vs_obj].hash;
    g_interp.next.ps = g.shaders[g32(dev + kDevPixelShader)].hash;
    g_interp.next.prim = prim;
    g_interp.next.count = count;
    g_interp.next.tex0 = g_textures[0];
    g_interp.next.up = up_data != 0;
    g_interp.next.vdata = content;
    std::memcpy(g_interp.next.regs, g.shaders[vs_obj].regs, sizeof(g_interp.next.regs));
    g_interp.next.arrays = g.shaders[vs_obj].arrays;
    if (!up_data && !rects && vcount)
      for (size_t e = 0; e < els.size(); ++e) {
        if (els[e].usage != 0 || els[e].index != 0) continue;  // the position
        // (float3, or float4: a record - x y z w, as the CPU's transform leaves it)
        if ((hfmts[e].kind == HostKind::kF32 && hfmts[e].size == 12) ||
            (hfmts[e].kind == HostKind::kRecord && hfmts[e].format == RenderFormat::R32G32B32A32_FLOAT)) {
          if (!hit) {  // (decoded this frame: in the ring at voff)
            g_interp.next.verts.assign(g.upload_ptr + voff, g.upload_ptr + voff + vbytes);
            g_interp.vsrc[content] = uint32_t(g_interp.cur.size());  // (where this draw's record goes)
            if (entry_written && REXCVAR_GET(gpu_native_interp_keep_verts)) {  // (kept with the cache entry)
              entry->interp_verts = std::make_shared<const std::vector<uint8_t>>(g_interp.next.verts);
              entry->interp_stride = host_stride;
              entry->interp_vpos = hoffsets[e];
            }
          } else if (const auto it = g_interp.vsrc.find(content); it != g_interp.vsrc.end() &&
                     it->second < g_interp.cur.size() && g_interp.cur[it->second].vdata == content &&
                     g_interp.cur[it->second].verts.size() == vbytes && g_interp.cur[it->second].vstride == host_stride &&
                     g_interp.cur[it->second].vpos == hoffsets[e]) {
            g_interp.next.verts = g_interp.cur[it->second].verts;  // (the same vertices, drawn again)
          } else if (entry && entry->interp_verts && entry->interp_verts->size() == vbytes &&
                     entry->interp_stride == host_stride && entry->interp_vpos == hoffsets[e] &&
                     REXCVAR_GET(gpu_native_interp_keep_verts)) {
            g_interp.next.kept = entry->interp_verts;  // (the cache's: its content, as decoded when it was written)
          }  // (else a cache hit on an earlier frame's: the last frame's partner's copy, in the pairing)
          g_interp.next.vstride = host_stride;
          g_interp.next.vpos = hoffsets[e];
          g_interp.next.vpos_n = hfmts[e].size / 4;
        }
        break;
      }
    // The sky (sky_render's, kept by the remaster, both looks; most seen with the N64 textures):
    // UP quads whose positions and texture coordinates the CPU works out from the camera each
    // frame - pixel shader 72FDA177FAA21303 the clouds (corners at the screen's top and at the
    // horizon, w 6600 and 209000; their texture coordinates move thousands a frame at the horizon
    // in a turn, and drift a step a frame), 584DF41CC4FD5B09 screen-space fills (the part under the
    // horizon; the title's background). UP draws kept no vertices, so in the in-between pictures the
    // sky was drawn as the newer frame has it and its clouds stepped at 60 in a turn (HANDOVER 4ev,
    // 4fa). Their vertices are kept now (decoded into the ring like any UP draw's) with a hash of them
    // for the pairing, and every float in them blends (InterpDraw::vfmask). Only these two shaders:
    // the HUD's look-alike UP quads (about 20 a frame) stay as they are.
    if (up_data && !rects && vcount && host_stride <= 128 && REXCVAR_GET(gpu_native_interp_up_sky) &&
        (g_interp.next.ps == 0x72FDA177FAA21303ull || g_interp.next.ps == 0x584DF41CC4FD5B09ull)) {
      uint32_t mask = 0;
      size_t pos = els.size();
      for (size_t e = 0; e < els.size(); ++e) {
        if (hfmts[e].kind != HostKind::kF32 && hfmts[e].kind != HostKind::kRecord) continue;
        for (uint32_t w = 0; w < hfmts[e].size / 4; ++w) mask |= 1u << (hoffsets[e] / 4 + w);
        if (pos == els.size() && els[e].usage == 0 && els[e].index == 0 &&
            (hfmts[e].kind == HostKind::kRecord || hfmts[e].size == 12))
          pos = e;
      }
      if (pos < els.size()) {
        g_interp.next.verts.assign(g.upload_ptr + voff, g.upload_ptr + voff + vbytes);
        g_interp.next.vdata = XXH3_64bits(g_interp.next.verts.data(), g_interp.next.verts.size()) | 1;
        g_interp.next.vstride = host_stride;
        g_interp.next.vpos = hoffsets[pos];
        g_interp.next.vpos_n = hfmts[pos].size / 4;
        g_interp.next.vfmask = mask;
        if (REXCVAR_GET(gpu_native_interp_debug) == 6) {  // (each frame's sky vertices as kept)
          std::string fs;
          for (uint32_t v = 0; v < vcount && v < 6; ++v) {
            fs += " |";
            for (uint32_t w = 0; w * 4 < host_stride; ++w) {
              if (!(mask >> w & 1)) continue;
              float f;
              std::memcpy(&f, &g_interp.next.verts[v * host_stride + w * 4], 4);
              fs += fmt::format(" {:.4f}", f);
            }
          }
          REXKRNL_INFO("PDNATIVE sky capture frame {} ps {:016X} n {}:{}", g.frames, g_interp.next.ps, vcount, fs);
        }
        static bool logged = false;
        if (!logged) {
          logged = true;
          std::string lay;
          for (size_t e = 0; e < els.size(); ++e)
            lay += fmt::format(" [usage {} index {} at {} size {} kind {}]", els[e].usage, els[e].index, hoffsets[e],
                               hfmts[e].size, int(hfmts[e].kind));
          REXKRNL_INFO("PDNATIVE frame rate: the sky's vertices blend (ps {:016X}, {} vertices, stride {}:{})",
                       g_interp.next.ps, vcount, host_stride, lay);
        }
      }
    }
    uint32_t vph = 0x811C9DC5u;  // (FNV-1a over the viewport's x, y, width, height as the game set them)
    for (uint32_t i = 0; i < 4; ++i) vph = (vph ^ g32(dev + kDevViewport + i * 4)) * 0x01000193u;
    g_interp.next.vp = vph;
    const float vw = std::bit_cast<float>(g32(dev + kDevViewport + 8)), vh = std::bit_cast<float>(g32(dev + kDevViewport + 12));
    // (A share of the game's frame, in guest pixels: the same whatever the scene's scale or widening.)
    g_interp.next.vp_area = vw > 0 && vh > 0 ? std::min(1.0f, vw * vh / float(kGuestW * kGuestH)) : 1.0f;
    g_interp.next_pending = true;
  }
  const size_t interp_at = g_interp.cur.size();  // (where set_common_state puts this draw's, if recorded)
  set_common_state(dev);
  g_interp.next_pending = false;
  if (tracing()) {
    const DrawState& st = g_draw_state;
    std::string tex;
    for (uint32_t t = 0; t < 8; ++t) {
      if (!g_textures[t]) continue;
      tex += fmt::format(" s{}={:08X}->{} sign {:02X} fmt {}", t, g_textures[t], texture_slot(g_textures[t]), (g32(dev + 1152 + t * 24) >> 2) & 0xFF, g32(dev + 1152 + t * 24 + 4) & 0x3F);
      // The bank texture's id, its size and swizzle, and the pack picture standing in for it.
      uint32_t f[6];
      for (int i = 0; i < 6; ++i) f[i] = g32(g_textures[t] + 28 + i * 4);
      const int id = bank_texture_id(g_textures[t]);
      if (id >= 0)
        tex += fmt::format(" id {} {}x{} swz {:03X}", id, (f[2] & 0x1FFF) + 1, ((f[2] >> 13) & 0x1FFF) + 1, (f[3] >> 1) & 0xFFF);
      if (PackChoice c; pack_choice(g_textures[t], f, &c)) {
        tex += fmt::format(" pack {}{}", pack_source_name(c.source), c.id);
        if (c.detail >= 0) tex += fmt::format("+detail:{}", c.detail);
      }
    }
    for (uint32_t n = 0; n < 4; ++n)  // the vertex shader's own samplers (16-19)
      if (g_vs_vtex >> n & 1)
        tex += fmt::format(" vs s{}={:08X}->{} sampler {}", 16 + n, g_textures[16 + n], texture_slot(g_textures[16 + n]),
                           sampler_slot(dev, 16 + n, g_textures[16 + n]));
    NTRACE("draw#{} prim {} n {} verts {} vs {:016X} ps {:016X} z {}{} f{} cull {} blend {} {}/{}/{} mask {:X} at {} {}{}",
           g.draws, prim, count, vcount, g.shaders[vs_obj].hash, g.shaders[g32(dev + kDevPixelShader)].hash,
           st.z_enable, st.z_write ? "w" : "", st.z_func, st.cull, st.blend, st.src, st.dst, st.op, st.write_mask,
           st.alpha_test, st.alpha_func, tex);
    float vp[6];
    for (int i = 0; i < 6; ++i) { const uint32_t u = g32(dev + kDevViewport + i * 4); std::memcpy(&vp[i], &u, 4); }
    const float* p0 = reinterpret_cast<const float*>(g.upload_ptr + voff);
    NTRACE("  vte {:X} viewport {} {} {} {} {} {} pos0 {} {} {} {} (el0 usage {} fmt {})", g32(dev + 10572), vp[0], vp[1],
           vp[2], vp[3], vp[4], vp[5], p0[0], p0[1], p0[2], p0[3], els[0].usage, els[0].type & 0x3F);
    // PA_SU_SC_MODE_CNTL (bits 11/12: polygon offset front/back; Perfect Dark
    // has not been seen using them).
    NTRACE("  mode {:08X}", g32(dev + 10568));
    // The register shadow around PA_SU_VTX_CNTL (kDevVtxCntl): the viewport
    // scale (half the target size on a full-screen draw), the line / AA config
    // words before it (AA non-zero only in an MSAA pass), the guard band floats
    // after it and the copy registers; how kDevVtxCntl was checked.
    float vps[2], gb[4];
    for (int i = 0; i < 2; ++i) { const uint32_t u = g32(dev + kDevVportXScale + i * 8); std::memcpy(&vps[i], &u, 4); }
    for (int i = 0; i < 4; ++i) { const uint32_t u = g32(dev + kDevVtxCntl + 4 + i * 4); std::memcpy(&gb[i], &u, 4); }
    NTRACE("  vport scale {} {} | line {:X} aa {:X} vtx_cntl {:X} gb {} {} {} {} | copy {:X} {:08X}", vps[0], vps[1],
           g32(dev + kDevVtxCntl - 8), g32(dev + kDevVtxCntl - 4), g32(dev + kDevVtxCntl), gb[0], gb[1], gb[2], gb[3],
           g32(dev + kDevVtxCntl + 0x16 * 4), g32(dev + kDevVtxCntl + 0x17 * 4));
    std::string e;
    for (size_t i = 0; i < els.size() * std::min<size_t>(vcount, 4); ++i) {
      const float* v = p0 + i * 4;
      if (i % els.size() == 0 && i) e += " |";
      const Element& el = els[i % els.size()];
      e += fmt::format(" [u{}.{} t{:X} exp{} off{} = {:.3f} {:.3f} {:.3f} {:.3f}]", el.usage, el.index,
                       el.type, int(el.exp), el.offset, v[0], v[1], v[2], v[3]);
    }
    NTRACE("  elements{} {}", e, from_shader ? "fetch" : "decl");
    // Every vertex's first element and the triangle list, for small draws (issue
    // #25: the door's and the wall's depth worked out at the same pixel).
    if (vcount <= 64 && !hoffsets.empty()) {
      std::string vs_str;
      for (uint32_t i = 0; i < vcount; ++i) {
        const float* v = reinterpret_cast<const float*>(g.upload_ptr + voff + uint64_t(i) * host_stride + hoffsets[0]);
        vs_str += fmt::format(" ({:.9g} {:.9g} {:.9g} {:.9g})", v[0], v[1], v[2], v[3]);
      }
      NTRACE("  allverts{}", vs_str);
      if (!idx.empty() && idx.size() <= 192) {
        std::string is;
        for (uint32_t i : idx) is += fmt::format(" {}", i);
        NTRACE("  allidx lo {}:{}", lo, is);
      }
    }
    // gpu_native_trace_uv_id: a draw sampling that bank texture writes its triangles' first
    // texture coordinates to logs\uv-draw<N>.txt ("u0 v0 u1 v1 u2 v2" a line), to see which
    // part of a texture atlas each draw covers (HANDOVER 4dw: Joanna's suit, texture 4774).
    if (const int uv_id = REXCVAR_GET(gpu_native_trace_uv_id); uv_id > 0 && !idx.empty() && !hoffsets.empty()) {
      bool samples = false;
      for (uint32_t t = 0; t < 16 && !samples; ++t) samples = g_textures[t] && bank_texture_id(g_textures[t]) == uv_id;
      size_t uv = els.size();
      for (size_t e = 0; e < els.size() && uv == els.size(); ++e)
        if (els[e].usage == 5 && els[e].index == 0) uv = e;
      if (samples && uv < els.size() && uv < hoffsets.size()) {
        wchar_t exe[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        const auto path = std::filesystem::path(exe).parent_path() / "logs" / fmt::format("uv-draw{}.txt", g.draws);
        if (FILE* f = _wfopen(path.c_str(), L"w")) {
          for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            for (int k = 0; k < 3; ++k) {
              const int64_t vi = int64_t(idx[i + k]) + base_vertex - lo;  // the uploaded vertices start at lo
              if (vi < 0 || vi >= int64_t(vcount)) { std::fprintf(f, "%snan nan", k ? " " : ""); continue; }
              const float* v = reinterpret_cast<const float*>(g.upload_ptr + voff + uint64_t(vi) * host_stride +
                                                              hoffsets[uv]);
              std::fprintf(f, "%s%.5f %.5f", k ? " " : "", v[0], v[1]);
            }
            std::fprintf(f, "\n");
          }
          std::fclose(f);
          NTRACE("  uv dump {} ({} triangles)", path.string(), idx.size() / 3);
        }
      }
    }
    std::string raw;
    for (uint32_t i = 0; !sources.empty() && i < 8; ++i)
      raw += fmt::format(" {:08X}", g32(sources[0].addr + uint32_t(lo) * sources[0].stride + i * 4));
    NTRACE("  source0 {:08X} stride {} endian {} {} first vertex:{}", sources[0].addr, sources[0].stride,
           sources[0].endian, up_data ? "UP" : "", raw);
    // Stretched triangles (one edge far longer than the draw's usual edge):
    // a vertex out of place in the data, e.g. a spike across the sky.
    size_t pe = els.size();
    for (size_t e = 0; e < els.size(); ++e)
      if (els[e].usage == 0 && hfmts[e].size >= 12 && pe == els.size()) pe = e;
    // Triangles hidden by gpu_native_hide, with their vertices' guest addresses.
    if (pe < els.size() && !sources.empty())
      for (size_t t = 0; t + 2 < hidden_tris.size(); t += 3) {
        uint32_t src_addr = 0, src_stride = 0;
        for (size_t k = 0; k < keys.size(); ++k)
          if (keys[k] == els[pe].stream) { src_addr = sources[k].addr; src_stride = sources[k].stride; }
        std::string vs;
        for (int k = 0; k < 3; ++k) {
          const uint32_t gv = uint32_t(int64_t(hidden_tris[t + k]) + base_vertex);
          const uint32_t ga = src_addr ? src_addr + gv * src_stride + els[pe].offset : 0;
          vs += fmt::format(" v{} at {:08X}: {:08X} {:08X} {:08X}", gv, ga, ga ? g32(ga) : 0, ga ? g32(ga + 4) : 0,
                            ga ? g32(ga + 8) : 0);
        }
        NTRACE("  HIDDEN tri of draw#{}:{}", g.draws, vs);
      }
    if (pe < els.size() && topo == RenderPrimitiveTopology::TRIANGLE_LIST && idx.size() >= 3 && !rects) {
      auto pos = [&](uint32_t i) {
        const float* f = reinterpret_cast<const float*>(g.upload_ptr + voff +
                                                        uint64_t(int64_t(i) + base_vertex - lo) * host_stride +
                                                        hoffsets[pe]);
        return std::array<float, 3>{f[0], f[1], f[2]};
      };
      auto dist = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
        return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
      };
      std::vector<float> edges;
      for (size_t t = 0; t + 2 < idx.size(); t += 3)
        for (int k = 0; k < 3; ++k) edges.push_back(dist(pos(idx[t + k]), pos(idx[t + (k + 1) % 3])));
      std::vector<float> sorted = edges;
      std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
      const float median = std::max(sorted[sorted.size() / 2], 1e-3f);
      int reported = 0;
      uint32_t src_addr = 0, src_stride = 0;
      for (size_t k = 0; k < keys.size(); ++k)
        if (keys[k] == els[pe].stream) { src_addr = sources[k].addr; src_stride = sources[k].stride; }
      for (size_t t = 0; t + 2 < idx.size() && reported < 8; t += 3) {
        const float m = std::max({edges[t], edges[t + 1], edges[t + 2]});
        if (m < median * 8.0f) continue;
        ++reported;
        std::string vs;
        for (int k = 0; k < 3; ++k) {
          const auto q = pos(idx[t + k]);
          const uint32_t gv = uint32_t(int64_t(idx[t + k]) + base_vertex);
          const uint32_t ga = src_addr ? src_addr + gv * src_stride + els[pe].offset : 0;
          vs += fmt::format(" v{} ({:.1f} {:.1f} {:.1f}) at {:08X}: {:08X} {:08X} {:08X}", gv, q[0], q[1], q[2], ga,
                            ga ? g32(ga) : 0, ga ? g32(ga + 4) : 0, ga ? g32(ga + 8) : 0);
        }
        NTRACE("  STRETCHED tri {} of draw#{}: longest edge {:.1f} vs median {:.1f}, fmt {:X}:{}", t / 3, g.draws, m,
               median, els[pe].type, vs);
      }
    }
  }
  g.cmd->setPipeline(pipe);
  if (g_interp.on && g.cmd == &g_rec && g_rec.rec && g_interp.cur.size() == interp_at + 1)
    g_interp.cur.back().vb_op = uint32_t(g_rec.ops.size());  // (the op the next call records)
  g.cmd->setVertexBuffers(0, views.data(), uint32_t(views.size()), slots.data());
  const bool narrow = vcount + rects < 0xFFFF;
  RenderIndexBufferView ib(iref, icount * (narrow ? 2 : 4), narrow ? RenderFormat::R16_UINT : RenderFormat::R32_UINT);
  g.cmd->setIndexBuffer(&ib);
  const bool vk_query = g_vulkan && vk_query_before_draw();
  g.cmd->drawIndexedInstanced(icount, 1, 0, 0, 0);
  if (vk_query) vk_query_after_draw();
  if (g.prof_active)
    prof_mark(fmt::format("draw#{} prim {} idx {} verts {} vs {:016X} ps {:016X} blend {}", g.draws, prim, icount, vcount,
                          g.shaders[vs_obj].hash, g.shaders[g32(dev + kDevPixelShader)].hash, g_draw_state.blend));
  ++g.draws;
}

// Scene -> a single-sampled texture of the same size and format: a copy, or
// a resolve (sample average) when the scene is multisampled.
void copy_scene_to(RenderTexture* dst) {
  if (g.msaa.sampleCount == RenderSampleCount::COUNT_1) {
    g.cmd->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(g.scene.get(), RenderTextureLayout::COPY_SOURCE),
                                               RenderTextureBarrier(dst, RenderTextureLayout::COPY_DEST)});
    g.cmd->copyTexture(dst, g.scene.get());
  } else {
    g.cmd->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(g.scene.get(), RenderTextureLayout::RESOLVE_SOURCE),
                                               RenderTextureBarrier(dst, RenderTextureLayout::RESOLVE_DEST)});
    g.cmd->resolveTexture(dst, g.scene.get());
  }
}

// Paced presents (gpu_native_pace): like the SDK presenter's pacing, each frame
// is presented at a fixed moment instead of whenever the game thread gets to
// Swap. Without a GPU plugin there is no guest vblank tick to anchor to, so the
// moments run on the game's own frame period (smoothed from Swap arrivals) and
// sit gpu_native_pace_margin_us after the typical arrival; a slow phase lock
// keeps them there. Frames arriving after their moment present at once (and
// the schedule re-anchors after a real hitch).
void precise_wait_until(double target_ms) {
  // One timer per thread: the game thread (pace_present) and the present thread or Vulkan worker wait
  // at once, and a shared timer's due time would be overwritten by the other (one of them never woken).
  const double ahead = 0.7;
  const double now = now_ms();
#if PD_NATIVE_D3D12
  thread_local HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 0x00000002 /* HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
  if (timer && target_ms - now > ahead) {
    LARGE_INTEGER due;
    due.QuadPart = -int64_t((target_ms - now - ahead) * 10000.0);
    if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, INFINITE);
  }
#else
  // (Linux's sleeps are already high resolution.)
  if (target_ms - now > ahead)
    std::this_thread::sleep_for(std::chrono::microseconds(int64_t((target_ms - now - ahead) * 1000.0)));
#endif
  while (now_ms() < target_ms) std::this_thread::yield();
}

void pace_present() {
  const double now = now_ms();
  if (g.pace_last_arrival > 0) {
    const double iv = now - g.pace_last_arrival;
    if (iv > 12.0 && iv < 22.0) g.pace_period += (iv - g.pace_period) * 0.01;
  }
  g.pace_last_arrival = now;
  if (!REXCVAR_GET(gpu_native_pace)) { g.pace_waited_ms = 0; return; }
  const double margin = REXCVAR_GET(gpu_native_pace_margin_us) / 1000.0;
  double target = g.pace_next;
  if (target <= 0 || now > target + g.pace_period * 0.5 || target - now > g.pace_period * 1.5) {
    target = now + margin;  // (re)anchor
  } else {
    target += (now + margin - target) * 0.02;  // keep the moment `margin` after the usual arrival
  }
  g.pace_waited_ms = std::max(0.0, target - now);
  if (target > now) precise_wait_until(target);
  g.pace_next = std::max(target, now) + g.pace_period;
}

// Present-to-present intervals and the game's sim steps per frame, for the
// frame stats line (double steps as in the 0.9.6c "ge frames" line).
void note_present() {
  const double now = now_ms();
  if (g.pace_last_present > 0) g.present_intervals.push_back(now - g.pace_last_present);
  g.pace_last_present = now;
  g.pace_wait_sum += g.pace_waited_ms;
  // (GoldenEye also counted its double sim steps here, from its own frame
  // counter; Perfect Dark's are in the pd_frame_stats line.)
}

// Whether this frame is held back (not shown; the last one stays on screen) because the
// shown pack's pictures for it aren't ready (HANDOVER 4dv): at a new stage's start any
// picture not ready holds; during a cutscene and 1.5 s after it, a burst of new ones (a cut,
// or the skip to play). A hold lasts until a frame has them all, 2.5 s at most. Over the
// N64 look's wait for the ROM (pack_hold) nothing is held.
bool hold_this_frame() {
  const double now = now_ms();
  const bool cutscene = g32(kInCutsceneFlag) != 0;
  if (cutscene || g.was_cutscene) g.hold_open_until = std::max(g.hold_open_until, now + 1500.0);
  g.was_cutscene = cutscene;
  if (!REXCVAR_GET(pd_texture_pack_hold) || g.pack_hold) {
    g.stage_window = false;
    g.hold_since = 0;
    return false;
  }
  bool hold = false;
  if (g.pack_waiting > 0) {
    if (g.hold_since > 0) {
      hold = now - g.hold_since < 2500.0;
    } else if (now < g.hold_open_until && (g.stage_window || g.pack_started >= 4)) {
      hold = true;
      g.hold_since = now;
      g.hold_frames = 0;
    }
  }
  if (hold) {
    ++g.hold_frames;
    return true;
  }
  if (g.hold_since > 0) {
    REXKRNL_INFO("[texpack] {} frames held ({:.0f} ms) for the pack's pictures{}{}", g.hold_frames, now - g.hold_since,
                 g.stage_window ? " at the stage's start" : " at a cut", g.pack_waiting ? " (gave up: 2.5 s)" : "");
    g.hold_since = 0;
    g.stage_window = false;  // (one hold at a stage's start; later cuts by their bursts)
  }
  if (now >= g.hold_open_until) g.stage_window = false;
  return false;
}

// --- Frame interpolation: pairing, blending and the replay (see RecList) ----------------------

uint64_t interp_key(const InterpDraw& d) {
  uint64_t k = d.vs * 0x9E3779B97F4A7C15ull ^ (d.ps + 0x632BE59BD9B4E019ull);
  k ^= (uint64_t(d.prim) << 56) ^ (uint64_t(d.count) << 24) ^ uint64_t(d.tex0) * 0xC2B2AE3D27D4EB4Full;
  // The viewport too: in split-screen each player's view draws the same models with its own camera,
  // and pairing by order alone would blend one view's draw towards the other's camera. Only for a view
  // of split-screen's size (at most 60% of the screen, as interp_views): a film's bars sliding in or out
  // change the viewport every frame, and with it in the key nothing paired - every frame of the slide a
  // cut, Show FPS 50-100 (the user, 2026-12-12, the Carrington Institute's intro: 58 cuts in 10 s).
  if (d.vp_area <= 0.6f) k ^= uint64_t(d.vp) * 0x165667B19E3779F9ull;
  return d.up ? ~k : k;  // (UP draws never pair with the others)
}

// (gpu_native_interp_debug 5) A draw's first kept vertex position and its vertex constants' first values.
std::string interp_first_vertex(const InterpDraw& d) {
  std::string s;
  if (!d.verts.empty() && d.vstride && d.vpos + 16 <= d.verts.size()) {
    float f[4];
    std::memcpy(f, &d.verts[d.vpos], 16);
    s = fmt::format(" [v0 {:.1f} {:.1f} {:.2f} {:.2f}]", f[0], f[1], f[2], f[3]);
  }
  if (d.c.size() >= 4) s += fmt::format(" [c0 {:.3f} {:.3f} {:.3f} {:.3f}]", d.c[0], d.c[1], d.c[2], d.c[3]);
  return s;
}

// Whether two draws' kept vertices (InterpDraw::verts) have the same layout and count.
inline bool interp_same_verts(const InterpDraw& a, const InterpDraw& b) {
  return !a.verts.empty() && a.verts.size() == b.verts.size() && a.vstride == b.vstride && a.vpos == b.vpos &&
         a.vpos_n == b.vpos_n;
}

enum class VertChange { None, Blend, Jump, Stuck };
VertChange interp_vertex_change(const InterpDraw& a, const InterpDraw& b, float* rms = nullptr);

// Whether all of a draw's kept vertices have the same w: drawn flat on the screen (a menu, the HUD),
// not in the world (whose w is each vertex's depth).
bool interp_flat(const InterpDraw& d) {
  if (d.vpos_n != 4 || d.verts.empty() || !d.vstride) return false;
  const size_t n = d.verts.size() / d.vstride;
  float w0;
  std::memcpy(&w0, &d.verts[d.vpos + 12], 4);
  if (!(w0 > 0)) return false;
  for (size_t v = 1; v < n; ++v) {
    float w;
    std::memcpy(&w, &d.verts[v * d.vstride + d.vpos + 12], 4);
    if (!(std::fabs(w - w0) <= 1e-4f * w0)) return false;
  }
  return true;
}

// For a draw whose partner (its key's: the same texture) was far from where it is now: whether the
// last frame had a look-alike of another texture (the same shaders, vertex count and viewport) where it
// is now. Then the game moved a texture from one thing to another rather than moving the thing: in a
// menu, the dialog that takes the focus takes the focused title bar's texture as the old dialog goes,
// and the new dialog's title bar paired with the old one's (the only one with that texture) - blended
// half-way between the two, a flash across the top of the dialog in one in-between picture each time a
// menu opened (the user, 2026-12-12: "flicker at the top blue bar after entering one of the menus").
// Pairing it with the look-alike instead would blend the two textures' constants: drawn as the newer
// frame has it.
bool interp_swapped_in_place(const InterpDraw& b, uint32_t ai) {
  const Interp& I = g_interp;
  for (uint32_t j = 0; j < I.prev.size(); ++j) {
    if (j == ai) continue;
    const InterpDraw& c = I.prev[j];
    if (c.up || c.tex0 == b.tex0 || c.vs != b.vs || c.ps != b.ps || c.prim != b.prim || c.count != b.count ||
        c.vp != b.vp || !interp_same_verts(c, b))
      continue;
    float moved = 1;
    const VertChange k = interp_vertex_change(c, b, &moved);
    if (k == VertChange::None || (k == VertChange::Blend && moved < 0.02f)) return true;
  }
  return false;
}

// How far apart two draws' matrices are: the first 9 registers (c0-c8: the camera's projection and
// the model-view rows), whose translations dominate, those the shader declares; for CPU-transformed
// draws (their constants alike) also their first vertices' places. For draws that share a key.
// The last frame's draw is moved on by its own last change first, when known (InterpDraw::v): a turn's
// second frame on predicts where each look-alike went (GoldenEye's lesson 4).
float interp_distance(const InterpDraw& a, const InterpDraw& b) {
  if (a.c.size() != b.c.size()) return std::numeric_limits<float>::infinity();
  const size_t n = std::min<size_t>(a.c.size(), InterpDraw::kMatchFloats);
  const bool moving = a.vn == n;
  float d2 = 0;
  for (size_t j = 0; j < n; ++j) {
    if (!b.declares(uint32_t(j / 4))) continue;
    const float d = b.c[j] - (moving ? a.c[j] + a.v[j] : a.c[j]);
    if (std::isfinite(d)) d2 += d * d;
  }
  if (interp_same_verts(a, b)) {
    float pa[4] = {}, pb[4] = {};
    std::memcpy(pa, &a.verts[a.vpos], a.vpos_n * 4);
    std::memcpy(pb, &b.verts[b.vpos], b.vpos_n * 4);
    for (uint32_t k = 0; k < b.vpos_n; ++k) {
      const float d = pb[k] - pa[k];
      if (std::isfinite(d)) d2 += d * d;
    }
  } else if (!a.verts.empty() && !b.verts.empty()) {
    // Vertices of another count or layout: a partner of last resort. (Their constants alike, two quads
    // of one texture otherwise paired crosswise - nothing to blend - when the right pairs' vertices
    // had moved a little and these were nearer by nothing at all.)
    d2 += 1e20f;
  }
  return d2;
}

// How register r changed from a draw's last-frame block a to this frame's b (GoldenEye's judder bug,
// 2026-12-08: turning alone must never look like a jump).
//  Turn: its rows (xyz) changed by more than half their length - about 30 degrees in a frame.
//  Step: a translation (the w of a 3x4 model-view matrix's rows) stepped over 300 units and over half
//        the draw's distance from the camera there: the length of the translations around it (this
//        register's neighbours hold its matrix's other rows), the larger of the two frames'. (The
//        rule before compared steps with 300 units alone; the rooms' c5 - where the room's origin is
//        on screen - swings by its distance times the turn, over 300 units a frame in a fast turn far
//        from the origin, and every fast turn became a cut.)
//  Snap: all four lanes 0 in one frame and not in the other - not a matrix row (a flag, or a
//        register the draw leaves as the last draw set it): the replay takes the newer, no jump.
struct RegChange {
  enum Kind { Same, Blend, Turn, Step, Snap, Bad } kind = Same;
  float d = 0, m = 0, dw = 0;  // the rows' change and length (xyz), the w step
};
inline bool interp_row_zero(const float* p) { return p[0] == 0.0f && p[1] == 0.0f && p[2] == 0.0f && p[3] == 0.0f; }
RegChange interp_reg_change(const InterpDraw& a, const InterpDraw& b, uint32_t r, uint32_t regs) {
  RegChange rc;
  const float* pa = &a.c[r * 4];
  const float* pb = &b.c[r * 4];
  float d2 = 0, ma = 0, mb = 0;
  for (int c = 0; c < 3; ++c) {
    const float d = pb[c] - pa[c];
    d2 += d * d;
    ma += pa[c] * pa[c];
    mb += pb[c] * pb[c];
  }
  rc.d = std::sqrt(d2);
  rc.m = std::sqrt(std::max(ma, mb));
  rc.dw = std::fabs(pb[3] - pa[3]);
  if (!(rc.d > 0 || rc.dw > 0)) return rc;  // Same (or NaN lanes, below)
  if (!std::isfinite(rc.d) || !std::isfinite(rc.dw)) { rc.kind = RegChange::Bad; return rc; }  // (garbage lanes: the newer)
  if (interp_row_zero(pa) != interp_row_zero(pb)) { rc.kind = RegChange::Snap; return rc; }
  if (rc.d > 0.5f * rc.m && rc.d > 0.05f) { rc.kind = RegChange::Turn; return rc; }
  if (rc.dw > 300.0f) {
    float na = 0, nb = 0;
    for (uint32_t q = r >= 2 ? r - 2 : 0; q <= r + 2 && q < regs; ++q) {
      if (!b.declares(q)) continue;
      na += a.c[q * 4 + 3] * a.c[q * 4 + 3];
      nb += b.c[q * 4 + 3] * b.c[q * 4 + 3];
    }
    if (rc.dw > 0.5f * std::sqrt(std::max(na, nb))) { rc.kind = RegChange::Step; return rc; }
  }
  rc.kind = RegChange::Blend;
  return rc;
}

// How a paired draw's vertices changed (InterpDraw::verts). Their positions are clip coordinates
// (x y z w, the CPU's transform done), so the same thing a frame later differs by about the turn
// (radians) times its size, or by the step over its distance: a Jump is an RMS change over half
// their RMS size - a turn of ~30 degrees or a step over half the distance, the matrix rules' Turn
// and Step for vertices. Stuck: new vertices that can't be blended (another layout, or no copy of
// the last frame's): drawn as recorded, as before.
VertChange interp_vertex_change(const InterpDraw& a, const InterpDraw& b, float* rms) {
  if (a.vdata == b.vdata) return VertChange::None;
  if (!interp_same_verts(a, b)) return VertChange::Stuck;
  const size_t n = b.verts.size() / b.vstride;
  double d2 = 0, m2 = 0;
  for (size_t v = 0; v < n; ++v) {
    float pa[4], pb[4];
    std::memcpy(pa, &a.verts[v * b.vstride + b.vpos], b.vpos_n * 4);
    std::memcpy(pb, &b.verts[v * b.vstride + b.vpos], b.vpos_n * 4);
    double dd = 0, ma = 0, mb = 0;
    for (uint32_t k = 0; k < b.vpos_n; ++k) {
      dd += double(pb[k] - pa[k]) * (pb[k] - pa[k]);
      ma += double(pa[k]) * pa[k];
      mb += double(pb[k]) * pb[k];
    }
    d2 += dd;
    m2 += std::max(ma, mb);
  }
  if (!std::isfinite(d2) || !std::isfinite(m2)) return VertChange::Stuck;
  if (rms) *rms = m2 > 0 ? float(std::sqrt(d2 / m2)) : 0.0f;
  return d2 > 0.25 * m2 ? VertChange::Jump : VertChange::Blend;
}

// Whether two draws that share a key can be the same thing a frame apart: none of their camera
// and first model-view rows (c2-c8, those the shader declares) jumped, nor their vertices. Draws of
// one key in different places (a decal or a light fitting in several rooms) that turning brings
// into and out of view would otherwise pair with each other once their own partners are gone - a
// jump each, and enough of them in a fast turn made the frame a cut. Left unpaired instead: drawn
// as recorded, as before, but not a cut's sign.
bool interp_compatible(const InterpDraw& a, const InterpDraw& b) {
  if (a.c.size() != b.c.size()) return false;
  const uint32_t regs = uint32_t(b.c.size() / 4);
  for (uint32_t r = 2; r < regs && r < 9; ++r) {
    if (!b.declares(r)) continue;
    const RegChange::Kind k = interp_reg_change(a, b, r, regs).kind;
    if (k == RegChange::Turn || k == RegChange::Step) return false;
  }
  return interp_vertex_change(a, b) != VertChange::Jump;
}

// Each of this frame's draws' partner in the last frame (UINT32_MAX: none), by key. A key's only draw
// pairs with the last frame's only one; when several draws share a key (one guard type, a
// simulant skin, pickups, glass), they pair by the nearest matrices (greedy: the closest pairs
// first), not by draw order - one of them culled or added earlier in the order would otherwise
// shift every later one onto another's partner and blend two guards into a ghost between them -
// and only if their matrices could be one thing's a frame apart (interp_compatible).
// (Over 64 x 64 draws in a key: draw order, as before.) Reused buffers: no allocation a frame.
void interp_match(std::vector<uint32_t>& partner) {
  Interp& I = g_interp;
  static std::vector<std::pair<uint64_t, uint32_t>> pk, ck;  // (key, index), sorted
  static std::vector<std::tuple<float, uint32_t, uint32_t>> cand;
  static std::vector<uint8_t> taken;
  pk.clear();
  ck.clear();
  for (uint32_t i = 0; i < I.prev.size(); ++i) pk.emplace_back(interp_key(I.prev[i]), i);
  for (uint32_t i = 0; i < I.cur.size(); ++i) ck.emplace_back(interp_key(I.cur[i]), i);
  std::sort(pk.begin(), pk.end());
  std::sort(ck.begin(), ck.end());
  partner.assign(I.cur.size(), UINT32_MAX);
  taken.assign(I.prev.size(), 0);
  size_t p = 0;
  for (size_t c = 0; c < ck.size();) {
    const uint64_t k = ck[c].first;
    size_t c_end = c;
    while (c_end < ck.size() && ck[c_end].first == k) ++c_end;
    while (p < pk.size() && pk[p].first < k) ++p;
    size_t p_end = p;
    while (p_end < pk.size() && pk[p_end].first == k) ++p_end;
    const size_t nc = c_end - c, np = p_end - p;
    if (np == 0) {
    } else if ((nc == 1 && np == 1) || nc * np > 64 * 64) {  // (in order)
      for (size_t j = 0; j < nc && j < np; ++j) partner[ck[c + j].second] = pk[p + j].second;
    } else {
      cand.clear();
      for (size_t a = p; a < p_end; ++a)
        for (size_t b = c; b < c_end; ++b)
          cand.emplace_back(interp_distance(I.prev[pk[a].second], I.cur[ck[b].second]), pk[a].second, ck[b].second);
      std::sort(cand.begin(), cand.end());
      size_t left = std::min(nc, np);
      double greedy_cost = 0;
      for (const auto& [d, ai, bi] : cand) {
        if (!left) break;
        if (taken[ai] || partner[bi] != UINT32_MAX || !std::isfinite(d)) continue;
        if (!interp_compatible(I.prev[ai], I.cur[bi])) continue;  // (another of the key's, elsewhere)
        taken[ai] = 1;
        partner[bi] = ai;
        greedy_cost += d;
        --left;
      }
      // As many as the last frame: the game usually drew them in the same order (its object list), so
      // pair in order unless that costs far more than the nearest pairs (one culled and another added
      // in the same frame) or pairs two that couldn't be one thing a frame apart. Nearest pairs alone
      // can cross two neighbours when a turn moves them more than their gap and the turn's change
      // isn't known yet (its first frame). (GoldenEye's lesson 4.)
      if (nc == np) {
        double order_cost = 0;
        for (size_t j = 0; j < nc && std::isfinite(order_cost); ++j)
          order_cost += interp_distance(I.prev[pk[p + j].second], I.cur[ck[c + j].second]);
        bool order_ok = std::isfinite(order_cost) && order_cost <= 4.0 * greedy_cost + 1.0;
        for (size_t j = 0; j < nc && order_ok; ++j)
          order_ok = interp_compatible(I.prev[pk[p + j].second], I.cur[ck[c + j].second]);
        if (order_ok) {
          for (size_t j = 0; j < nc; ++j) {
            partner[ck[c + j].second] = pk[p + j].second;
            taken[pk[p + j].second] = 1;
          }
          ++I.match_order;
        } else {
          ++I.match_nearest;
        }
      }
    }
    c = c_end;
    p = p_end;
  }
}

// Pairs this frame's draws with the last frame's (interp_match) into g_interp.pairs: the pairs
// whose vertex constants differ and didn't jump: a register that turned or stepped
// (interp_reg_change) makes the draw a jump, drawn as recorded. False when a quarter of the pairs
// jumped (a cut: the frame is shown as it is), most draws have no partner, or nothing paired.
// 3x3 inverse (row-major); false if singular.
bool interp_invert3(const double* m, double* out) {
  const double c00 = m[4] * m[8] - m[5] * m[7], c01 = m[5] * m[6] - m[3] * m[8], c02 = m[3] * m[7] - m[4] * m[6];
  const double det = m[0] * c00 + m[1] * c01 + m[2] * c02;
  double scale = 0;
  for (int i = 0; i < 9; ++i) scale = std::max(scale, std::fabs(m[i]));
  if (!(std::fabs(det) > 1e-9 * scale * scale * scale)) return false;
  const double r = 1.0 / det;
  out[0] = c00 * r; out[1] = (m[2] * m[7] - m[1] * m[8]) * r; out[2] = (m[1] * m[5] - m[2] * m[4]) * r;
  out[3] = c01 * r; out[4] = (m[0] * m[8] - m[2] * m[6]) * r; out[5] = (m[2] * m[3] - m[0] * m[5]) * r;
  out[6] = c02 * r; out[7] = (m[1] * m[6] - m[0] * m[7]) * r; out[8] = (m[0] * m[4] - m[1] * m[3]) * r;
  return true;
}

// A draw's matrices that jumped in an array (InterpDraw::newer: left as the newer frame has them) carried
// with the array's first matrix - the model's own root - as the replay blended it: R = blended(M0) *
// inverse(newer(M0)), and each such matrix becomes R * newer(Mj). A part of the model that snapped or spun
// past the turn rule keeps its newer place on the model instead of being drawn where the newer frame has
// it while the rest is blended part of the way back (a gap in that picture; the review, 2026-12-20). An
// earlier model's leftovers past this one's get the same, unread. 3-row arrays (3x4 rows: x y z, then the
// translation) only; M0 left newer or singular: left as they are.
uint32_t interp_carry_matrices(const InterpDraw& b, float* out) {
  uint32_t carried = 0;
  auto is_newer = [&](uint32_t q) { return q < 256 && ((b.newer[q >> 6] >> (q & 63)) & 1); };
  for (uint32_t ai = 0; ai < b.arrays.n; ++ai) {
    if (b.arrays.rows[ai] != 3) continue;
    const uint32_t base = b.arrays.base[ai], end = std::min<uint32_t>(base + b.arrays.count[ai], uint32_t(b.c.size() / 4));
    if (base + 3 > end || is_newer(base)) continue;
    bool any = false;
    for (uint32_t q = base + 3; q + 3 <= end && !any; q += 3) any = is_newer(q);
    if (!any) continue;
    double an[9], tn[3], ab[9], tb[3], ai3[9];
    bool finite = true;
    for (uint32_t r = 0; r < 3; ++r) {
      for (uint32_t c = 0; c < 3; ++c) {
        an[r * 3 + c] = b.c[(base + r) * 4 + c];
        ab[r * 3 + c] = out[(base + r) * 4 + c];
      }
      tn[r] = b.c[(base + r) * 4 + 3];
      tb[r] = out[(base + r) * 4 + 3];
    }
    for (int i = 0; i < 9; ++i) finite &= std::isfinite(an[i]) && std::isfinite(ab[i]);
    for (int i = 0; i < 3; ++i) finite &= std::isfinite(tn[i]) && std::isfinite(tb[i]);
    if (!finite || !interp_invert3(an, ai3)) continue;
    double ra[9], rt[3];
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 3; ++c) ra[r * 3 + c] = ab[r * 3] * ai3[c] + ab[r * 3 + 1] * ai3[3 + c] + ab[r * 3 + 2] * ai3[6 + c];
    for (int r = 0; r < 3; ++r) rt[r] = tb[r] - (ra[r * 3] * tn[0] + ra[r * 3 + 1] * tn[1] + ra[r * 3 + 2] * tn[2]);
    for (uint32_t q = base + 3; q + 3 <= end; q += 3) {
      if (!is_newer(q)) continue;
      double m[9], t[3];
      bool ok = true;
      for (uint32_t r = 0; r < 3; ++r) {
        for (uint32_t c = 0; c < 3; ++c) ok &= std::isfinite(m[r * 3 + c] = b.c[(q + r) * 4 + c]);
        ok &= std::isfinite(t[r] = b.c[(q + r) * 4 + 3]);
      }
      if (!ok) continue;
      for (uint32_t r = 0; r < 3; ++r) {
        for (uint32_t c = 0; c < 3; ++c)
          out[(q + r) * 4 + c] = float(ra[r * 3] * m[c] + ra[r * 3 + 1] * m[3 + c] + ra[r * 3 + 2] * m[6 + c]);
        out[(q + r) * 4 + 3] = float(ra[r * 3] * t[0] + ra[r * 3 + 1] * t[1] + ra[r * 3 + 2] * t[2] + rt[r]);
      }
      ++carried;
    }
  }
  return carried;
}

// The camera's turn this frame, for the draws without a partner. PD draws its rooms and most props with
// positions the CPU has already transformed (clip coordinates, InterpDraw::verts), so a draw that came
// into view this frame (a part of a room at the picture's edge or through a doorway in a turn) has no
// last-frame place to blend from: drawn where the newer frame has it while its neighbours are blended
// part of the way back, a quick turn opened a gap beside it (the sky or the room behind showed; the
// user, 2026-12-12). Turning about the eye maps every clip position's x y w by one 3x3 matrix (the
// projection, the turn and the projection's inverse, all linear); depth is the projection's straight
// line in w (z = a w + b, the same both frames). (A 4x4 fit over x y z w was tried first: z and w are
// nearly proportional, so its inverse was ill-conditioned and threw walls across the picture.) Fitted
// by least squares (up to 64 vertices a draw) to the blended pairs, twice - the second time without the
// draws the first fit misses by over 1% (they moved on their own: guards, doors, the gun; walking's
// parallax) - its inverse gives each new draw's last-frame place. Only for draws drawn with the shaders
// of a well-fitted one (rooms, props: not a muzzle flash, which stays on screen), and only when most of
// what blended fits.
void interp_fit_view() {
  Interp& I = g_interp;
  I.view_ok = false;
  bool any = false;
  for (const InterpDraw& d : I.cur) any |= d.vest;
  if (!any || !REXCVAR_GET(gpu_native_interp_view_fit)) return;
  static std::vector<uint32_t> use;  // indices into I.pairs
  use.clear();
  for (uint32_t k = 0; k < I.pairs.size(); ++k) {
    const InterpDraw& b = I.cur[I.pairs[k].first];
    const InterpDraw& a = I.prev[I.pairs[k].second];
    if (b.vblend && b.vpos_n == 4 && !b.up && interp_same_verts(a, b)) use.push_back(k);
  }
  const size_t candidates = use.size();
  if (candidates < 4) return;
  auto pos = [](const InterpDraw& d, size_t v, double* out) {  // x y w, z
    float f[4];
    std::memcpy(f, &d.verts[v * d.vstride + d.vpos], 16);
    out[0] = f[0]; out[1] = f[1]; out[2] = f[3]; out[3] = f[2];
    return std::isfinite(f[0]) && std::isfinite(f[1]) && std::isfinite(f[2]) && std::isfinite(f[3]) && f[3] > 1e-4f;
  };
  auto miss = [&](uint32_t k, const double* h) {  // how far h misses one pair's x y w, over their size (RMS)
    const InterpDraw& a = I.prev[I.pairs[k].second];
    const InterpDraw& b = I.cur[I.pairs[k].first];
    const size_t n = b.verts.size() / b.vstride, step = std::max<size_t>(1, n / 64);
    double e2 = 0, s2 = 0;
    for (size_t v = 0; v < n; v += step) {
      double o[4], w[4];
      if (!pos(a, v, o) || !pos(b, v, w)) continue;
      for (int r = 0; r < 3; ++r) {
        const double p = h[r * 3] * o[0] + h[r * 3 + 1] * o[1] + h[r * 3 + 2] * o[2];
        e2 += (p - w[r]) * (p - w[r]);
        s2 += w[r] * w[r];
      }
    }
    return s2 > 0 ? std::sqrt(e2 / s2) : 1.0;
  };
  double h[9];
  double sw = 0, sz = 0, sww = 0, swz = 0, sn = 0;  // (depth's line in w, from the kept draws' newer positions)
  for (int pass = 0; pass < 2; ++pass) {
    double soo[9] = {}, sno[9] = {};
    size_t nv = 0;
    sw = sz = sww = swz = sn = 0;
    for (uint32_t k : use) {
      const InterpDraw& a = I.prev[I.pairs[k].second];
      const InterpDraw& b = I.cur[I.pairs[k].first];
      const size_t n = b.verts.size() / b.vstride, step = std::max<size_t>(1, n / 64);
      for (size_t v = 0; v < n; v += step) {
        double o[4], w[4];
        if (!pos(a, v, o) || !pos(b, v, w)) continue;
        for (int r = 0; r < 3; ++r)
          for (int c = 0; c < 3; ++c) {
            soo[r * 3 + c] += o[r] * o[c];
            sno[r * 3 + c] += w[r] * o[c];
          }
        sw += w[2]; sz += w[3]; sww += w[2] * w[2]; swz += w[2] * w[3]; sn += 1;
        ++nv;
      }
    }
    double inv[9];
    if (nv < 16 || !interp_invert3(soo, inv)) return;
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 3; ++c)
        h[r * 3 + c] = sno[r * 3] * inv[c] + sno[r * 3 + 1] * inv[3 + c] + sno[r * 3 + 2] * inv[6 + c];
    if (pass == 1) break;
    std::erase_if(use, [&](uint32_t k) { return !(miss(k, h) < 0.01); });
    if (use.size() * 2 < candidates || use.size() < 4) return;  // (most of what blended doesn't follow one turn)
  }
  const double den = sn * sww - sw * sw;
  if (!(std::fabs(den) > 1e-9 * std::max(1.0, sn * sww)) || !interp_invert3(h, I.view_inv)) return;
  I.view_dz = (sn * swz - sw * sz) / den;
  std::memcpy(I.view_h, h, sizeof(h));
  // The shaders of the well-fitted draws: a new draw is placed only if it is drawn as one of them is.
  static std::vector<uint64_t> kinds;
  kinds.clear();
  for (uint32_t k : use) {
    const InterpDraw& b = I.cur[I.pairs[k].first];
    kinds.push_back(b.vs * 31 + b.ps);
  }
  std::sort(kinds.begin(), kinds.end());
  uint32_t placed = 0;
  for (InterpDraw& d : I.cur) {
    if (!d.vest) continue;
    d.vest = std::binary_search(kinds.begin(), kinds.end(), d.vs * 31 + d.ps);
    placed += d.vest ? 1 : 0;
  }
  I.view_ok = placed > 0;
  ++I.view_fits;
  I.view_placed += placed;
}

bool interp_pair_frame();
bool interp_pair() {  // (timed: the game thread's pairing time counts in its budget, interp_budget_subs)
  const double t0 = now_ms();
  const bool ok = interp_pair_frame();
  g_interp.pair_ms = now_ms() - t0;
  g_interp.pair_sum += g_interp.pair_ms;
  return ok;
}
bool interp_pair_frame() {
  Interp& I = g_interp;
  I.pairs.clear();
  if (!I.prev_ok || I.prev.empty() || I.cur.empty()) return false;
  static std::vector<uint32_t> partner;
  interp_match(partner);
  uint32_t paired = 0, jumped = 0;
  uint32_t jumps_turn = 0, jumps_step = 0, jumps_vert = 0;  // (by which rule, for debug 3)
  uint32_t vblend_n = 0, vstuck_n = 0;  // pairs with their vertices blended, with new ones that can't be
  float max_turn = 0, max_move = 0;  // (the largest row change and translation step, for debug 3)
  const int32_t debug = REXCVAR_GET(gpu_native_interp_debug);
  const bool dbg = debug == 2 || debug == 4 || debug == 5 || debug == 6;  // a line per draw (4: jumped ones only, every frame)
  if (debug == 2) rex::cvar::SetFlagByName("gpu_native_interp_debug", "0");  // (one frame)
  I.dump_replay = debug == 2;
  // Debug 3 and 4 also count what the rule before 2026-12-08 would have said (any step over 300 units).
  const bool dbg3 = debug == 3 || debug == 4 || debug == 5;
  const bool menus = g32(0x82648C2Cu) == 0;  // (g_Vars lvupdate240: the game's clock stopped - menus, the pause menu)
  uint32_t old_jumped = 0, new_vertices = 0;  // (pairs whose vertex data changed: moved by the CPU, not by constants)
  static uint64_t old_last_cut = UINT64_MAX - 1;
  static std::vector<std::string> unpaired_lines;  // (debug 4: logged if the frame is a cut)
  unpaired_lines.clear();
  for (uint32_t i = 0; i < I.cur.size(); ++i) {
    const InterpDraw& b = I.cur[i];
    auto unpaired = [&](const char* why) {
      if (debug == 2 || debug == 4 || debug == 5) {
        std::string line = fmt::format("PDNATIVE interp draw {}{} vs {:016X} ps {:016X} prim {} n {} tex {:08X}: {}{}", i,
                                       b.up ? " (UP)" : "", b.vs, b.ps, b.prim, b.count, b.tex0, why,
                                       debug == 5 ? interp_first_vertex(b) : std::string());
        if (debug != 4) REXKRNL_INFO("{}", line); else unpaired_lines.push_back(std::move(line));
      }
    };
    // UP draws (vertices given with the draw: the HUD, text, sprites, corona tests) pair too, among
    // themselves: the HUD's constants don't change (nothing to blend), while world-space sprites and
    // flares carry the camera in theirs, so blending moves them with the blended camera. What their
    // vertices hold (a crosshair's place on screen) stays as the newer frame has it.
    const uint32_t ai = partner[i];
    if (I.cur[i].kept) {  // (cached vertices: the partner's copy moves across below; else the cache's)
      InterpDraw& w = I.cur[i];
      const bool partner_has = ai != UINT32_MAX && I.prev[ai].vdata == w.vdata && !I.prev[ai].verts.empty() &&
                               I.prev[ai].vstride == w.vstride && I.prev[ai].vpos == w.vpos && I.prev[ai].vpos_n == w.vpos_n;
      if (w.verts.empty() && !partner_has) w.verts = *w.kept;
      w.kept.reset();
    }
    if (ai == UINT32_MAX) {
      unpaired("no partner (or more than the last frame had)");
      I.cur[i].vest = !b.up && b.vpos_n == 4 && !b.verts.empty() && b.vb_op != UINT32_MAX;  // (interp_fit_view)
      continue;
    }
    const InterpDraw& a = I.prev[ai];
    if (a.bytes != b.bytes || a.c.size() != b.c.size()) { unpaired("constants of another size"); continue; }
    ++paired;
    // The game cuts each room to the box of the doorway it is seen through, from its own camera. An
    // in-between picture's camera is between the two frames' cameras, and so is that doorway: cut to the
    // newer box alone, the part of the room the turn hadn't brought into it yet was missing and the sky or
    // the room behind showed through the floor and walls in a quick turn (the user, 2026-12-12). The box
    // around both frames' boxes holds it at every camera between them; the walls around the doorway still
    // hide the rest (depth). A cut-scene's letterbox is the same in both.
    if (b.sc_op != UINT32_MAX && a.sc_op != UINT32_MAX && REXCVAR_GET(gpu_native_interp_room_boxes)) {
      InterpDraw& w = I.cur[i];
      w.sc_both = RenderRect(std::min(a.sc.left, b.sc.left), std::min(a.sc.top, b.sc.top),
                             std::max(a.sc.right, b.sc.right), std::max(a.sc.bottom, b.sc.bottom));
      w.sc_widen = w.sc_both.left != b.sc.left || w.sc_both.top != b.sc.top || w.sc_both.right != b.sc.right ||
                   w.sc_both.bottom != b.sc.bottom;
      if (w.sc_widen) { ++I.sc_widened; ++I.sc_widened_frame; }
    }
    const bool vchanged = a.vdata != b.vdata;
    if (vchanged) ++new_vertices;
    // The same vertices as the last frame (a vertex-cache hit: nothing decoded, no copy): its copy,
    // for the next frame to blend from when they move (not needed this frame: unchanged).
    if (!vchanged && b.verts.empty() && !a.verts.empty() && a.vstride == b.vstride && a.vpos == b.vpos &&
        a.vpos_n == b.vpos_n)
      I.cur[i].verts = std::move(I.prev[ai].verts);
    bool jump = false, old_jump = false, differs = false, blends = false;
    const uint32_t regs = b.bytes / 16;
    std::string why_jump;  // (debug 2: the register and the rule)
    std::string why_newer;  // (debug 2/5: the matrices left as the newer frame has them)
    InterpDraw& wd = I.cur[i];
    const bool each = b.arrays.n && REXCVAR_GET(gpu_native_interp_each_matrix);
    for (uint32_t r = 0; r < regs && !(jump && (old_jump || !dbg3)); ++r) {
      const bool declared = b.declares(r);  // (one it doesn't: whatever an earlier draw left there)
      // A matrix of an array (a model's MatWorld) is judged on its own: one that turned or stepped
      // (any row) is left whole as the newer frame has it, and the draw is blended without it - past the
      // matrices a model fills are an earlier model's (the gun's in one frame, a far prop's in the last
      // when a turn changed the order: Villa's windmill, 2026-12-20). If nothing else in the draw
      // blends, it jumped (a model that moved on its own, a cut) as before.
      uint32_t first = 0, k = 0;
      // (An array's first matrix is the model's own - its root: one that jumps makes the draw a jump, as
      // before, by the rule below; the others are carried with it in the replay, interp_carry_matrices.)
      if (each && declared && b.arrays.find(r, &first, &k) && r == first && first + k <= regs &&
          !b.arrays.is_first(first)) {
        bool leap = false;
        for (uint32_t q = first; q < first + k && !leap; ++q) {
          const RegChange::Kind kk = interp_reg_change(a, b, q, regs).kind;
          leap = kk == RegChange::Turn || kk == RegChange::Step;
        }
        if (leap) {
          for (uint32_t q = first; q < first + k; ++q) wd.newer[q >> 6] |= 1ull << (q & 63);
          ++wd.newer_n;
          if (dbg && wd.newer_n <= 6) why_newer += fmt::format(" c{}", first);
          r = first + k - 1;
          continue;
        }
      }
      if (!declared && !dbg3) continue;
      const RegChange rc = interp_reg_change(a, b, r, regs);
      if (rc.kind == RegChange::Same) continue;
      if (dbg3 && rc.kind != RegChange::Bad && ((rc.d > 0.5f * rc.m && rc.d > 0.05f) || rc.d > 300.0f || rc.dw > 300.0f))
        old_jump = true;  // (the rule before 2026-12-08: every register)
      if (!declared) continue;
      differs = true;
      if (rc.kind == RegChange::Bad) continue;  // (garbage lanes: taken from the newer)
      if (!jump && (rc.kind == RegChange::Turn || rc.kind == RegChange::Step)) {
        jump = true;
        if (rc.kind == RegChange::Turn) ++jumps_turn; else ++jumps_step;
        if (dbg) {
          const float* pa = &a.c[r * 4];
          const float* pb = &b.c[r * 4];
          why_jump = fmt::format(" c{} by {}: d {:.1f} m {:.1f} dw {:.1f} ({:.2f} {:.2f} {:.2f} {:.2f} -> {:.2f} {:.2f} {:.2f} {:.2f})",
                                 r, rc.kind == RegChange::Turn ? "turn" : "step", rc.d, rc.m, rc.dw, pa[0], pa[1], pa[2],
                                 pa[3], pb[0], pb[1], pb[2], pb[3]);
          if (debug == 5)  // (the registers around it, both frames: which matrix, and what changed)
            for (uint32_t q = r >= 6 ? r - 6 : 0; q < regs && q <= r + 6; ++q)
              why_jump += fmt::format("\n    c{}{} {:9.4f} {:9.4f} {:9.4f} {:10.2f} -> {:9.4f} {:9.4f} {:9.4f} {:10.2f}", q,
                                      b.declares(q) ? " " : "*", a.c[q * 4], a.c[q * 4 + 1], a.c[q * 4 + 2],
                                      a.c[q * 4 + 3], b.c[q * 4], b.c[q * 4 + 1], b.c[q * 4 + 2], b.c[q * 4 + 3]);
        }
      }
      if (rc.kind == RegChange::Blend) blends = true;
      if (rc.kind != RegChange::Snap) {
        if (rc.m > 1e-6f) max_turn = std::max(max_turn, rc.d / rc.m);
        max_move = std::max(max_move, rc.dw);
      }
    }
    if (old_jump) ++old_jumped;
    if (wd.newer_n && debug == 5 && b.arrays.n) {  // (the array from its start: the model's own, then what follows)
      uint32_t last = 0;
      for (uint32_t q = 0; q < regs && q < 256; ++q)
        if ((wd.newer[q >> 6] >> (q & 63)) & 1) last = q;
      for (uint32_t q = b.arrays.base[0]; q < regs && q <= last + 3 && q < uint32_t(b.arrays.base[0]) + 48; ++q)
        why_newer += fmt::format("\n    c{}{} {:9.4f} {:9.4f} {:9.4f} {:10.2f} -> {:9.4f} {:9.4f} {:9.4f} {:10.2f}", q,
                                 ((wd.newer[q >> 6] >> (q & 63)) & 1) ? "n" : " ", a.c[q * 4], a.c[q * 4 + 1],
                                 a.c[q * 4 + 2], a.c[q * 4 + 3], b.c[q * 4], b.c[q * 4 + 1], b.c[q * 4 + 2], b.c[q * 4 + 3]);
    }
    if (wd.newer_n) {
      if (!jump && !blends) {  // (every change a jump: the model moved on its own, or a cut)
        jump = true;
        ++jumps_turn;
        if (dbg) why_jump = fmt::format(" {} matrices turned or stepped, nothing else changed:{}", wd.newer_n, why_newer);
      } else if (!jump) {
        ++I.newer_mats;
        I.newer_mat_n += wd.newer_n;
      }
      if (jump) wd.newer_n = 0, std::memset(wd.newer, 0, sizeof(wd.newer));
    }
    // CPU-transformed draws: their positions (InterpDraw::verts).
    float vrms = 0;
    const VertChange vc = jump ? VertChange::None : interp_vertex_change(a, b, &vrms);
    if (vc == VertChange::Blend) I.cur[i].vmoved = vrms;
    if (b.vfmask && debug == 6 && (jump || (vc != VertChange::Blend && vc != VertChange::None))) {  // (the sky not blended)
      std::string vs;
      for (size_t v = 0; v * b.vstride < b.verts.size() && v * b.vstride < a.verts.size(); ++v) {
        float pa[4], pb[4];
        std::memcpy(pa, &a.verts[v * b.vstride + b.vpos], 16);
        std::memcpy(pb, &b.verts[v * b.vstride + b.vpos], 16);
        vs += fmt::format(" ({:.0f} {:.0f} {:.0f} {:.0f})>({:.0f} {:.0f} {:.0f} {:.0f})", pa[0], pa[1], pa[2], pa[3], pb[0],
                          pb[1], pb[2], pb[3]);
      }
      REXKRNL_INFO("PDNATIVE interp sky ps {:016X} not blended: {} (moved {:.3f}; constants: {}):{}", b.ps,
                   vc == VertChange::Jump ? "vertices jumped" : vc == VertChange::Stuck ? "stuck" : "-", vrms, why_jump, vs);
    }
    // The same, when the look-alike's vertices weren't kept (a vertex-cache hit): a flat draw (a menu's)
    // standing still in the last frame and over a tenth of its size away in this one was swapped, not
    // moved (a dialog's opening grows it a little each frame). Both only in the menus (the game's clock
    // stopped): a wall facing the camera is flat too, and in play the rules took parts of rooms out of a
    // quick turn's blend (holes, measured).
    if (vc == VertChange::Blend && vrms > 0.1f && menus && REXCVAR_GET(gpu_native_interp_in_place) &&
        ((a.vmoved < 0.02f && interp_flat(a) && interp_flat(b)) ||
         interp_swapped_in_place(b, ai))) {  // (drawn as the newer frame has it, its own box)
      InterpDraw& w = I.cur[i];
      if (w.sc_widen) {
        w.sc_widen = false;
        --I.sc_widened;
        --I.sc_widened_frame;
      }
      ++I.in_place;
      if (debug == 2 || debug == 5)
        REXKRNL_INFO("PDNATIVE interp draw {} tex {:08X}: paired with {} (moved {:.3f}), but a look-alike of another "
                     "texture was in its place, or it was flat and standing still: drawn as the newer frame has it",
                     i, b.tex0, ai, vrms);
      continue;
    }
    if (vc == VertChange::Jump) {
      jump = true;
      ++jumps_vert;
      if (dbg) why_jump = fmt::format(" vertices moved {:.2f} of their size", vrms);
    } else if (vc == VertChange::Blend) {
      I.cur[i].vblend = true;
      ++vblend_n;
    } else if (vc == VertChange::Stuck) {
      ++vstuck_n;
    }
    if (debug == 2 || debug == 5 || (debug == 4 && jump))
      REXKRNL_INFO("PDNATIVE interp draw {}{} vs {:016X} ps {:016X} prim {} n {} tex {:08X}: paired with {}, {} regs,{}{}{}{}", i,
                   b.up ? " (UP)" : "", b.vs, b.ps, b.prim, b.count, b.tex0, ai, regs,
                   jump ? " JUMP" : (differs || vc == VertChange::Blend) ? " blended" : " same",
                   vc == VertChange::Blend ? fmt::format(" (vertices, moved {:.3f})", vrms)
                   : vc == VertChange::Stuck ? fmt::format(" (new vertices, not blendable: {})",
                                                           a.verts.empty() && b.verts.empty() ? "neither copied"
                                                           : a.verts.empty() ? "the last frame's not copied"
                                                           : b.verts.empty() ? "this frame's not copied"
                                                                             : "another layout")
                                             : std::string(),
                   why_jump + (wd.newer_n ? fmt::format(" ({} matrices as the newer frame has them:{})", wd.newer_n, why_newer)
                                          : std::string()),
                   debug == 5 ? interp_first_vertex(b) + " was" + interp_first_vertex(a) : std::string());
    if (jump) { ++jumped; continue; }
    {  // its change, for the next frame's pairing (interp_distance; a jump leaves it unknown)
      InterpDraw& w = I.cur[i];
      w.vn = uint32_t(std::min<size_t>(w.c.size(), InterpDraw::kMatchFloats));
      for (uint32_t j = 0; j < w.vn; ++j) {
        const float d = w.c[j] - a.c[j];
        w.v[j] = std::isfinite(d) && !((w.newer[(j >> 2) >> 6] >> ((j >> 2) & 63)) & 1) ? d : 0.0f;
      }
    }
    if (differs || vc == VertChange::Blend) I.pairs.emplace_back(i, ai);
  }
  // A room's draws share its box: a part of the room with no partner (it came into view this frame)
  // takes the box its paired neighbours widened to (all of theirs, if they differ).
  if (I.sc_widened_frame && REXCVAR_GET(gpu_native_interp_room_boxes)) {
    static std::vector<std::pair<uint64_t, uint32_t>> boxes;  // (the newer box, packed) -> a widened draw
    boxes.clear();
    auto pack = [](const RenderRect& r) {
      return uint64_t(uint16_t(r.left)) << 48 | uint64_t(uint16_t(r.top)) << 32 | uint64_t(uint16_t(r.right)) << 16 |
             uint64_t(uint16_t(r.bottom));
    };
    for (uint32_t i = 0; i < I.cur.size(); ++i)
      if (I.cur[i].sc_widen) boxes.emplace_back(pack(I.cur[i].sc), i);
    std::sort(boxes.begin(), boxes.end());
    for (uint32_t i = 0; i < I.cur.size(); ++i) {
      InterpDraw& d = I.cur[i];
      if (partner[i] != UINT32_MAX || d.sc_op == UINT32_MAX || d.sc_widen) continue;
      const uint64_t key = pack(d.sc);
      auto it = std::lower_bound(boxes.begin(), boxes.end(), std::make_pair(key, 0u));
      for (; it != boxes.end() && it->first == key; ++it) {
        const RenderRect& u = I.cur[it->second].sc_both;
        if (!d.sc_widen) { d.sc_both = d.sc; d.sc_widen = true; ++I.sc_widened; }
        d.sc_both = RenderRect(std::min(d.sc_both.left, u.left), std::min(d.sc_both.top, u.top),
                               std::max(d.sc_both.right, u.right), std::max(d.sc_both.bottom, u.bottom));
      }
    }
  }
  I.sc_widened_frame = 0;
  interp_fit_view();
  I.vblended += vblend_n;
  I.vstuck += vstuck_n;
  I.draws += I.cur.size();
  I.paired += paired;
  I.blended += I.pairs.size();
  I.jumped += jumped;
  // A cut: a quarter of the pairs jumped (a film's cuts: 40-90%; the frame after one can still have
  // 40-50%; play: 1-3%), or most of this frame's draws (UP ones aside) have no partner at all.
  uint32_t solid = 0;
  for (const InterpDraw& d : I.cur) solid += d.up ? 0 : 1;
  // The frame after a cut is one too from a tenth (a film's objects can follow the camera a frame late).
  const bool after_cut = I.last_cut + 1 == g.frames;
  const bool cut = paired == 0 || jumped * 4 > paired || paired * 2 < solid || (after_cut && jumped * 10 > paired);
  if (cut) I.last_cut = g.frames;
  if (debug == 4 && cut)
    for (const std::string& line : unpaired_lines) REXKRNL_INFO("{}", line);
  if (dbg3) {
    const bool old_cut = paired == 0 || old_jumped * 4 > paired || paired * 2 < solid ||
                         (old_last_cut + 1 == g.frames && old_jumped * 10 > paired);
    if (old_cut) old_last_cut = g.frames;
    REXKRNL_INFO("PDNATIVE interp frame {}: {} draws ({} not UP), {} paired, {} jumped (turn {}, step {}, vertices {}), "
                 "{} blended; largest row change {:.3f}, step {:.1f}; {} with new vertices ({} blended, {} not "
                 "blendable); old rule {} jumped{}{}", g.frames + 1, I.cur.size(), solid, paired, jumped, jumps_turn,
                 jumps_step, jumps_vert, I.pairs.size(), max_turn, max_move, new_vertices, vblend_n, vstuck_n,
                 old_jumped, old_cut ? " CUT" : "", cut ? ": CUT" : "");
  }
  if (cut) {
    ++I.cuts;
    return false;
  }
  return true;
}

// The real frame's colour resolves copied (kKeepSave) before the first replay, and back (kKeepRestore)
// after each replay, in list l: the replays rewrite them, and the next real frame may sample them.
// kKeepLast, before each replay: the last frame's copy back into those this frame read from an earlier
// frame (Interp::fed), where it has one (saved the frame before).
enum { kKeepSave, kKeepRestore, kKeepLast };
void interp_keep_resolves(RenderCommandList* l, int mode) {
  Interp& I = g_interp;
  const bool save = mode == kKeepSave;
  for (const Interp::Written& w : I.written) {
    Interp::Saved* s = nullptr;
    for (auto& e : I.saved)
      if (e.tex == w.tex) { s = &e; break; }
    if (!s) {
      if (!save) continue;
      I.saved.push_back({w.tex, nullptr, nullptr, 0, 0});
      s = &I.saved.back();
    }
    if (mode == kKeepLast &&
        (!s->prev_ok || !s->prev || std::find(I.fed.begin(), I.fed.end(), w.tex) == I.fed.end() ||
         !REXCVAR_GET(gpu_native_interp_last_picture)))
      continue;
    if (save && (!s->copy || s->w != w.w || s->h != w.h)) {
      if (s->copy) g.retired_textures.push_back({g.frames, std::move(s->copy), 0});
      if (s->prev) g.retired_textures.push_back({g.frames, std::move(s->prev), 0});
      s->copy = g.device->createTexture(RenderTextureDesc::Texture2D(w.w, w.h, 1, kSceneFormat));
      s->w = w.w;
      s->h = w.h;
      s->frame = UINT64_MAX;
    }
    if (!s->copy || s->w != w.w || s->h != w.h) continue;
    if (save) {  // the copy saved the frame before becomes the last frame's (made the first time it's read)
      s->prev_ok = false;
      if (s->frame != UINT64_MAX && s->frame + 1 == g.frames && std::find(I.fed.begin(), I.fed.end(), w.tex) != I.fed.end() &&
          REXCVAR_GET(gpu_native_interp_last_picture)) {
        if (!s->prev) s->prev = g.device->createTexture(RenderTextureDesc::Texture2D(w.w, w.h, 1, kSceneFormat));
        if (s->prev) {
          std::swap(s->copy, s->prev);
          s->prev_ok = true;
        }
      }
      s->frame = g.frames;
    }
    RenderTexture* from = save ? w.tex : mode == kKeepLast ? s->prev.get() : s->copy.get();
    RenderTexture* to = save ? s->copy.get() : w.tex;
    l->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(from, RenderTextureLayout::COPY_SOURCE),
                                           RenderTextureBarrier(to, RenderTextureLayout::COPY_DEST)});
    l->copyTexture(to, from);
    l->barriers(RenderBarrierStage::GRAPHICS, {RenderTextureBarrier(from, RenderTextureLayout::SHADER_READ),
                                               RenderTextureBarrier(to, RenderTextureLayout::SHADER_READ)});
  }
  if (save)  // copies of resolves not written for 600 frames (a texture replaced: Render Scale, the window's size)
    for (size_t e = 0; e < I.saved.size();) {
      Interp::Saved& s = I.saved[e];
      if (s.frame != UINT64_MAX && s.frame + 600 >= g.frames) { ++e; continue; }
      if (s.frame == UINT64_MAX && s.copy) { ++e; continue; }
      if (s.copy) g.retired_textures.push_back({g.frames, std::move(s.copy), 0});
      if (s.prev) g.retired_textures.push_back({g.frames, std::move(s.prev), 0});
      I.saved.erase(I.saved.begin() + e);
    }
}

// Replays this frame's recording into in-between frame `sub`'s list with every pair's constants
// blended `alpha` of the way from the last frame's to this frame's, and copies its picture into
// shared frame k. False: nothing was made.
bool interp_replay(uint32_t sub, float alpha, uint32_t k, uint32_t* k_out = nullptr) {
  Interp& I = g_interp;
  const double t0 = now_ms();
  const auto front = g.resolved.find(g.front_buffer);
  if (front == g.resolved.end() || !front->second.texture) return false;
  const uint64_t part = (uint64_t(g.slot) * interp_parts() + sub) * kInterpConsts;
  uint8_t* base = I.consts_ptr + part;
  uint64_t at = 0;
  const uint32_t s = g.slot;
  if (I.pending[s][sub]) {  // (this part of the constants is read by its replay three frames ago until then)
    g.queue->waitForCommandFence(I.fences[s][sub].get());
    I.pending[s][sub] = false;
  }
  // Op -> its blended block's offset, and (Vulkan) its draw for the other two addresses; the same
  // for blended vertices (a setVertexBuffers op -> its draw's blended copy). Reused.
  static std::vector<uint64_t> at_op, vat_op;
  static std::vector<uint32_t> op_draw, vop_draw;
  static std::vector<uint64_t> sat_op;  // an op -> its draw's blended shared block (clip planes; D3D12: the shared
                                        // root descriptor op, Vulkan: the push-constant op), UINT64_MAX: as recorded
  sat_op.assign(g_rec.ops.size(), UINT64_MAX);
  at_op.assign(g_rec.ops.size(), UINT64_MAX);
  op_draw.resize(g_rec.ops.size());
  vat_op.assign(g_rec.ops.size(), UINT64_MAX);
  vop_draw.resize(g_rec.ops.size());
  const uint64_t vpart = (uint64_t(g.slot) * interp_parts() + sub) * kInterpVerts;
  uint64_t vat = 0;
  static std::vector<uint32_t> sc_draw;  // a setScissors op -> its draw, whose box is widened (UINT32_MAX: as recorded)
  sc_draw.assign(g_rec.ops.size(), UINT32_MAX);
  for (uint32_t d = 0; d < I.cur.size(); ++d)
    if (I.cur[d].sc_widen && I.cur[d].sc_op < sc_draw.size()) sc_draw[I.cur[d].sc_op] = d;
  for (const auto& [bi, ai] : I.pairs) {
    const InterpDraw& a = I.prev[ai];
    const InterpDraw& b = I.cur[bi];
    // CPU-transformed draws: a copy of the newer vertices with their positions blended. A vertex that
    // moved over half its size (a particle reborn elsewhere in the same slot) keeps the newer place.
    if (b.vblend && b.vb_op >= vat_op.size()) ++I.vno_op;
    if (b.vblend && I.verts_ptr && b.vb_op < vat_op.size() && REXCVAR_GET(gpu_native_interp_vertices)) {
      vat = (vat + 15) & ~15ull;
      if (vat + b.verts.size() <= kInterpVerts) {
        uint8_t* vout = I.verts_ptr + vpart + vat;
        std::memcpy(vout, b.verts.data(), b.verts.size());
        const size_t n = b.verts.size() / b.vstride;
        // The sky's texture coordinates: the game keeps them small by moving them a whole 4096
        // (the texture's repeat) now and then, all of a quad's vertices together (the clouds' drift
        // does it about every 68 s). Measured at the vertex nearest the camera (the smallest w: those
        // at the horizon, w hundreds of times larger, move thousands a frame in a turn), and every
        // vertex blended as if it hadn't (the in-between picture then shows the texture where the
        // older frame has it, 4096 on).
        float wrap[32] = {};
        if (b.vfmask) {
          size_t near_v = 0;
          if (b.vpos_n == 4) {
            float best = INFINITY;
            for (size_t v = 0; v < n; ++v) {
              float w;
              std::memcpy(&w, &b.verts[v * b.vstride + b.vpos + 12], 4);
              if (std::fabs(w) < best) best = std::fabs(w), near_v = v;
            }
          }
          for (uint32_t w = 0; w < 32 && w * 4 < b.vstride; ++w) {
            if (!(b.vfmask >> w & 1)) continue;
            float fa, fb;
            std::memcpy(&fa, &a.verts[near_v * b.vstride + w * 4], 4);
            std::memcpy(&fb, &b.verts[near_v * b.vstride + w * 4], 4);
            const float k = std::round((fb - fa) / 4096.0f);
            if (k != 0 && std::fabs(fb - fa - k * 4096.0f) < 512.0f) wrap[w] = k * 4096.0f;
            if (k != 0 && REXCVAR_GET(gpu_native_interp_debug) == 6)
              REXKRNL_INFO("PDNATIVE interp sky ps {:016X} dword {}: {:.4f} > {:.4f} at vertex {}: {}", b.ps, w, fa, fb,
                           near_v, wrap[w] != 0 ? fmt::format("wrapped by {:.0f}", wrap[w]) : std::string("a jump"));
          }
        }
        for (size_t v = 0; v < n; ++v) {
          const size_t o = v * b.vstride + b.vpos;
          float pa[4], pb[4];
          std::memcpy(pa, &a.verts[o], b.vpos_n * 4);
          std::memcpy(pb, &b.verts[o], b.vpos_n * 4);
          float dd = 0, ma = 0, mb = 0;
          for (uint32_t k = 0; k < b.vpos_n; ++k) {
            dd += (pb[k] - pa[k]) * (pb[k] - pa[k]);
            ma += pa[k] * pa[k];
            mb += pb[k] * pb[k];
          }
          if (!(dd <= 0.25f * std::max(ma, mb))) continue;  // (or NaN: the newer)
          float po[4];
          for (uint32_t k = 0; k < b.vpos_n; ++k) po[k] = pa[k] + (pb[k] - pa[k]) * alpha;
          std::memcpy(vout + o, po, b.vpos_n * 4);
          if (b.vfmask) {  // (the sky: its texture coordinates too)
            const size_t ov = v * b.vstride;
            for (uint32_t w = 0; w < 32 && w * 4 < b.vstride; ++w) {
              if (!(b.vfmask >> w & 1) || (w * 4 >= b.vpos && w * 4 < b.vpos + b.vpos_n * 4)) continue;
              float fa, fb;
              std::memcpy(&fa, &a.verts[ov + w * 4], 4);
              std::memcpy(&fb, &b.verts[ov + w * 4], 4);
              const float fo = fa + (fb - wrap[w] - fa) * alpha;  // (a whole 4096 off the newer's: the same picture)
              if (std::isfinite(fo)) std::memcpy(vout + ov + w * 4, &fo, 4);
            }
            if (v == 0 && REXCVAR_GET(gpu_native_interp_debug) == 6) {  // (the sky's first vertex, both frames)
              std::string fs;
              for (uint32_t w = 0; w * 4 < b.vstride; ++w) {
                if (!(b.vfmask >> w & 1)) continue;
                float fa, fb;
                std::memcpy(&fa, &a.verts[ov + w * 4], 4);
                std::memcpy(&fb, &b.verts[ov + w * 4], 4);
                fs += fmt::format(" {:.4f}>{:.4f}", fa, fb);
              }
              REXKRNL_INFO("PDNATIVE interp sky ps {:016X} frame {} sub {} n {} alpha {:.3f}:{}", b.ps, g.frames, sub, n,
                           alpha, fs);
            }
          }
          if (I.dump_replay && v == 0)
            REXKRNL_INFO("PDNATIVE interp replay draw {} (op {}, {} vertices, stride {}, position at {}): vertex 0 "
                         "{:.3f} {:.3f} {:.3f} {:.3f} -> {:.3f} {:.3f} {:.3f} {:.3f}, drawn at {:.3f} {:.3f} {:.3f} {:.3f} (alpha {:.4f})",
                         bi, b.vb_op, n, b.vstride, b.vpos, pa[0], pa[1], pa[2], b.vpos_n > 3 ? pa[3] : 1.0f, pb[0], pb[1],
                         pb[2], b.vpos_n > 3 ? pb[3] : 1.0f, po[0], po[1], po[2], b.vpos_n > 3 ? po[3] : 1.0f, alpha);
        }
        vat_op[b.vb_op] = vpart + vat;
        vop_draw[b.vb_op] = bi;
        vat += b.verts.size();
        g_interp_verts_most = std::max(g_interp_verts_most, vat);
      } else {
        static bool logged = false;
        if (!logged) {
          REXKRNL_WARN("PDNATIVE frame rate: blended vertices fill its {} MB part; the rest step", kInterpVerts >> 20);
          logged = true;
        }
        ++I.voverflow;
      }
    }
    at = (at + 255) & ~255ull;
    if (at + b.bytes > kInterpConsts) {  // (the rest are drawn as recorded: ~1000 skinned draws or more)
      static bool logged = false;
      if (!logged) {
        REXKRNL_WARN("PDNATIVE frame rate: {} draws' constants fill its {} MB part; the rest step", I.pairs.size(),
                     kInterpConsts >> 20);
        logged = true;
      }
      ++I.overflow;
      break;
    }
    float* out = reinterpret_cast<float*>(base + at);
    // The newer block, then the registers that changed blended (most of a block is the same: the
    // CPU time at 4 pictures fell from ~4.7 to ~1 ms a frame).
    std::memcpy(out, b.c.data(), b.c.size() * 4);
    for (size_t r = 0; r + 4 <= b.c.size(); r += 4) {
      if (!b.declares(uint32_t(r / 4))) continue;  // (not read by the shader)
      if ((b.newer[r >> 8] >> ((r >> 2) & 63)) & 1) continue;  // (a matrix that jumped: the newer)
      if (std::memcmp(&a.c[r], &b.c[r], 16) == 0) continue;
      if (interp_row_zero(&a.c[r]) != interp_row_zero(&b.c[r])) continue;  // (not a matrix row: the newer, RegChange::Snap)
      for (size_t j = r; j < r + 4; ++j) {
        const float x = a.c[j], y = b.c[j];
        if (std::isfinite(x) && std::isfinite(y) && std::fabs(x) < 1e7f && std::fabs(y) < 1e7f) out[j] = x + (y - x) * alpha;
      }
    }
    if (b.newer_n) I.carried += interp_carry_matrices(b, out);
    if (b.op < at_op.size()) {
      at_op[b.op] = part + at;
      op_draw[b.op] = bi;
    }
    at += b.bytes;
    // Its user clip planes blended too (a door cut at its wall, issue #25), in a copy of the newer
    // shared block: in theory the newer frame's planes on the blended door cut it where the newer frame
    // has the wall, a frame's motion off (issue #36; the tests saw no difference on screen: the cut
    // rarely shows while the view moves). The planes are in clip coordinates, like the positions:
    // blended the same way, what is left is second order in a frame's change.
    const uint32_t sop = g_vulkan ? b.op : b.sh_op;
    if (!b.shc.empty() && a.shc.size() == b.shc.size() && a.shc[78] == b.shc[78] && sop < sat_op.size() &&
        REXCVAR_GET(gpu_native_interp_clip_planes)) {
      at = (at + 255) & ~255ull;
      if (at + 512 <= kInterpConsts) {
        uint32_t* so = reinterpret_cast<uint32_t*>(base + at);
        std::memcpy(so, b.shc.data(), 512);
        for (uint32_t pl = 0; pl < 6; ++pl) {
          if (!((b.shc[78] >> pl) & 1)) continue;
          for (uint32_t j = 80 + pl * 4; j < 84 + pl * 4; ++j) {
            const float x = std::bit_cast<float>(a.shc[j]), y = std::bit_cast<float>(b.shc[j]);
            if (std::isfinite(x) && std::isfinite(y)) so[j] = std::bit_cast<uint32_t>(x + (y - x) * alpha);
          }
        }
        sat_op[sop] = part + at;
        at += 512;
        ++I.clip_blended;
      }
    }
    g_interp_consts_most = std::max(g_interp_consts_most, at);
  }
  // The draws that came into view this frame: their last-frame places from the camera's turn
  // (interp_fit_view), blended like the pairs'.
  if (I.view_ok && I.verts_ptr && REXCVAR_GET(gpu_native_interp_vertices))
    for (uint32_t bi = 0; bi < I.cur.size(); ++bi) {
      const InterpDraw& b = I.cur[bi];
      if (!b.vest || b.vb_op >= vat_op.size() || vat_op[b.vb_op] != UINT64_MAX) continue;
      vat = (vat + 15) & ~15ull;
      if (vat + b.verts.size() > kInterpVerts) { ++I.voverflow; break; }
      uint8_t* vout = I.verts_ptr + vpart + vat;
      std::memcpy(vout, b.verts.data(), b.verts.size());
      const size_t n = b.verts.size() / b.vstride;
      const double* q = I.view_inv;
      for (size_t v = 0; v < n; ++v) {
        const size_t o = v * b.vstride + b.vpos;
        float pb[4];
        std::memcpy(pb, &b.verts[o], 16);
        if (!(pb[3] > 1e-4f)) continue;  // (behind the eye: the newer)
        const double x = q[0] * pb[0] + q[1] * pb[1] + q[2] * pb[3];
        const double y = q[3] * pb[0] + q[4] * pb[1] + q[5] * pb[3];
        const double w = q[6] * pb[0] + q[7] * pb[1] + q[8] * pb[3];
        if (!(w > 1e-4)) continue;
        const float pa[4] = {float(x), float(y), float(pb[2] + I.view_dz * (w - pb[3])), float(w)};
        float dd = 0, ma = 0, mb = 0;
        for (int r = 0; r < 4; ++r) {
          dd += (pb[r] - pa[r]) * (pb[r] - pa[r]);
          ma += pa[r] * pa[r];
          mb += pb[r] * pb[r];
        }
        if (!(dd <= 0.25f * std::max(ma, mb))) continue;  // (or NaN: the newer)
        float po[4];
        for (int r = 0; r < 4; ++r) po[r] = pa[r] + (pb[r] - pa[r]) * alpha;
        std::memcpy(vout + o, po, 16);
      }
      vat_op[b.vb_op] = vpart + vat;
      vop_draw[b.vb_op] = bi;
      vat += b.verts.size();
      g_interp_verts_most = std::max(g_interp_verts_most, vat);
    }
  RenderCommandList* l = I.lists[s][sub].get();
  l->begin();
  const bool timed = !g_vulkan && I.gpu_times;  // (D3D12: its GPU time, for the lead, the budget and Unlimited)
  if (timed) l->writeTimestamp(I.gpu_times.get(), (s * Interp::kSubMax + sub) * 2);
  if (sub == 0) interp_keep_resolves(l, kKeepSave);
  interp_keep_resolves(l, kKeepLast);
  g_interp_replaying = true;
  for (uint32_t i = 0; i < g_rec.ops.size(); ++i) {
    if (sc_draw[i] != UINT32_MAX) {  // its room's box from both frames (gpu_native_interp_room_boxes)
      l->setScissors(&I.cur[sc_draw[i]].sc_both, 1);
      continue;
    }
    if (vat_op[i] != UINT64_MAX) {  // the blended vertices in place of the draw's own
      const InterpDraw& d = I.cur[vop_draw[i]];
      const RenderVertexBufferView view(RenderBufferReference(I.verts.get(), vat_op[i]), uint32_t(d.verts.size()));
      const RenderInputSlot slot(0, d.vstride);
      l->setVertexBuffers(0, &view, 1, &slot);
      ++I.vswapped;
      continue;
    }
    const uint64_t off = at_op[i];
    if (!g_vulkan && sat_op[i] != UINT64_MAX) {  // the blended clip planes' shared block (D3D12)
      l->setGraphicsRootDescriptor(RenderBufferReference(I.consts.get(), sat_op[i]), 2);
      continue;
    }
    if (off == UINT64_MAX) {
      g_rec.ops[i](l);
    } else if (g_vulkan) {  // the blended block's address in place of the vertex constants'
      const uint64_t push[3] = {I.consts->getDeviceAddress() + off, I.cur[op_draw[i]].push[1],
                                sat_op[i] != UINT64_MAX ? I.consts->getDeviceAddress() + sat_op[i] : I.cur[op_draw[i]].push[2]};
      l->setGraphicsPushConstants(0, push, 0, sizeof(push));
    } else {
      l->setGraphicsRootDescriptor(RenderBufferReference(I.consts.get(), off), 0);
    }
  }
  g_interp_replaying = false;
  RenderTexture* src = front->second.texture.get();
  l->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(src, RenderTextureLayout::COPY_SOURCE));
  if (g_vulkan) {  // into the Vulkan hand-off's next shared frame
    k = pd::native_vk::NextFrame();
    *k_out = k;
    pd::native_vk::RecordCopy(static_cast<VulkanCommandList*>(l)->vk, static_cast<VulkanTexture*>(src)->vk, k);
    l->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(src, RenderTextureLayout::SHADER_READ));
    interp_keep_resolves(l, kKeepRestore);
    l->end();
    const RenderCommandList* vlists[] = {l};
    g.queue->executeCommandLists(vlists, 1, nullptr, 0, nullptr, 0, I.fences[s][sub].get());
    I.pending[s][sub] = true;
    I.replay_ms += now_ms() - t0;
    return true;
  }
#if !PD_NATIVE_D3D12
  return false;
#else
  ID3D12GraphicsCommandList* dl = static_cast<D3D12CommandList*>(l)->d3d;
  D3D12_RESOURCE_BARRIER b = transition(g.out.tex[k], D3D12_RESOURCE_STATE_COMMON, D3D12_RESOURCE_STATE_COPY_DEST);
  dl->ResourceBarrier(1, &b);
  dl->CopyResource(g.out.tex[k], static_cast<D3D12Texture*>(src)->d3d);
  b = transition(g.out.tex[k], D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_COMMON);
  dl->ResourceBarrier(1, &b);
  l->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(src, RenderTextureLayout::SHADER_READ));
  interp_keep_resolves(l, kKeepRestore);
  if (timed) {
    l->writeTimestamp(I.gpu_times.get(), (s * Interp::kSubMax + sub) * 2 + 1);
    I.timed[s] = std::max(I.timed[s], sub + 1);
  }
  l->end();
  ID3D12CommandQueue* q = static_cast<D3D12CommandQueue*>(g.queue.get())->d3d;
  if (g.out.tex_done[k]) q->Wait(g.out.done, g.out.tex_done[k]);  // the presenter has read it
  const RenderCommandList* lists[] = {l};
  g.queue->executeCommandLists(lists, 1, nullptr, 0, nullptr, 0, I.fences[s][sub].get());
  I.pending[s][sub] = true;
  q->Signal(g.out.ready, ++g.out.ready_value);
  g.out.tex_ready[k] = g.out.ready_value;
  I.replay_ms += now_ms() - t0;
  return true;
#endif
}

// The refresh rate of the screen the game's window is on, looked up every 2 s on a thread of its own
// (EnumWindows over every top-level window and EnumDisplaySettings can take milliseconds: never on the
// game thread). 60 until the first look.
double display_refresh_hz_lookup();
#if PD_NATIVE_D3D12
std::atomic<HMONITOR> g_game_monitor{nullptr};  // the screen the game's window is on (VblankClock)
#endif
std::atomic<double> g_refresh_hz{0.0};  // 0 until the first look
double display_refresh_hz() {
  auto& hz = g_refresh_hz;
  static std::once_flag started;
  std::call_once(started, [] {
    std::thread([] {
      SetThreadDescription(GetCurrentThread(), L"PD Plume refresh rate");
      for (;;) {
        hz.store(display_refresh_hz_lookup(), std::memory_order_relaxed);
        std::this_thread::sleep_for(std::chrono::seconds(2));
      }
    }).detach();
  });
  const double v = hz.load(std::memory_order_relaxed);
  return v > 0 ? v : 60.0;
}
#if !PD_NATIVE_D3D12
// Linux: the display of the game's (first) SDL window.
double display_refresh_hz_lookup() {
  static double hz = 0;
  double got = 60.0;
  int count = 0;
  SDL_Window** windows = SDL_GetWindows(&count);
  const SDL_DisplayID display = windows && count > 0 ? SDL_GetDisplayForWindow(windows[0]) : SDL_GetPrimaryDisplay();
  SDL_free(windows);
  if (const SDL_DisplayMode* mode = display ? SDL_GetCurrentDisplayMode(display) : nullptr; mode && mode->refresh_rate > 1)
    got = double(mode->refresh_rate);
  if (got != hz) REXKRNL_INFO("PDNATIVE frame rate: the game's screen refreshes at {} Hz", got);
  hz = got;
  return hz;
}
#else
double display_refresh_hz_lookup() {
  static double hz = 0;
  struct Find { DWORD pid; HWND best; LONG area; } find{GetCurrentProcessId(), nullptr, 0};
  EnumWindows([](HWND h, LPARAM lp) -> BOOL {
    auto* f = reinterpret_cast<Find*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    RECT r;
    if (pid == f->pid && IsWindowVisible(h) && GetWindowRect(h, &r)) {
      const LONG area = (r.right - r.left) * (r.bottom - r.top);
      if (area > f->area) { f->area = area; f->best = h; }
    }
    return TRUE;
  }, reinterpret_cast<LPARAM>(&find));
  MONITORINFOEXW mi{};
  mi.cbSize = sizeof(mi);
  DEVMODEW dm{};
  dm.dmSize = sizeof(dm);
  double got = 60.0;
  const HMONITOR mon = find.best ? MonitorFromWindow(find.best, MONITOR_DEFAULTTONEAREST)
                                 : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
  g_game_monitor.store(mon, std::memory_order_relaxed);
  if (GetMonitorInfoW(mon, &mi) && EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm) &&
      dm.dmDisplayFrequency > 1)
    got = double(dm.dmDisplayFrequency);
  if (got != hz) REXKRNL_INFO("PDNATIVE frame rate: the game's screen refreshes at {} Hz", got);
  hz = got;
  return hz;
}
#endif

// A cvar read by name every 30 frames (the SDK's vsync).
struct CvarPoll {
  const char* name;
  std::string value;
  uint64_t at = UINT64_MAX;
  const std::string& get() {
    if (at == UINT64_MAX || g.frames - at >= 30) { value = rex::cvar::GetFlagByName(name); at = g.frames; }
    return value;
  }
};
CvarPoll g_vsync_cvar{"vsync"};

// The game's own frame rate: always 60 (fixed_guest_vblank; PD has no match-the-screen setting).
constexpr double game_rate_hz() { return 60.0; }

uint32_t interp_parts() { return g_vulkan ? 5u : Interp::kSubMax; }
// Most pictures a game frame: gpu_native_interp_max_pictures (8: 480 a second); Vulkan 4 (its hand-off
// has 12 shared frames and the game thread waits for the hand-off of three frames ago).
uint32_t interp_most() {
  return g.out.vk ? 4u : uint32_t(std::clamp(REXCVAR_GET(gpu_native_interp_max_pictures), 2, int(Interp::kSubMax)));
}

#if PD_NATIVE_D3D12
// The screen's refreshes, for Frame Rate with V-Sync on at the screen's own rate: a thread waits for
// each vertical blank of the output the game's window is on (IDXGIOutput::WaitForVBlank) and keeps a
// refresh's time (phase-locked: its own wake-up delays are smoothed out) and the period. Started when
// first wanted; it idles while no setting uses it.
struct VblankClock {
  std::atomic<double> phase{0};   // a refresh's time (now_ms)
  std::atomic<double> period{0};  // ms; 0 until steady (or no output found)
  std::atomic<bool> wanted{false};
  std::once_flag started;
} g_vblank;
void vblank_thread_main() {
  SetThreadDescription(GetCurrentThread(), L"PD Plume vblanks");
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
  IDXGIFactory1* factory = nullptr;
  IDXGIOutput* output = nullptr;
  HMONITOR monitor = nullptr;
  double next_look = 0, phase = 0, period = 0, last = 0;
  uint32_t steady = 0, fast = 0;
  auto reset = [&] {
    phase = period = last = 0;
    steady = fast = 0;
    g_vblank.period.store(0);
  };
  for (;;) {
    if (!g_vblank.wanted.load(std::memory_order_relaxed)) {
      if (last > 0) reset();
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      continue;
    }
    const double t = now_ms();
    if (t >= next_look) {  // (the window may have moved to another screen, or the screens changed)
      next_look = t + 2000;
      if (factory && !factory->IsCurrent()) {
        if (output) output->Release();
        output = nullptr;
        monitor = nullptr;
        factory->Release();
        factory = nullptr;
      }
      if (!factory && FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) factory = nullptr;
      const HMONITOR m = g_game_monitor.load(std::memory_order_relaxed);
      if (factory && m && m != monitor) {
        if (output) output->Release();
        output = nullptr;
        IDXGIAdapter1* adapter = nullptr;
        for (UINT a = 0; !output && factory->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; ++a) {
          IDXGIOutput* o = nullptr;
          for (UINT i = 0; !output && adapter->EnumOutputs(i, &o) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_OUTPUT_DESC d{};
            if (SUCCEEDED(o->GetDesc(&d)) && d.Monitor == m) output = o;
            else o->Release();
          }
          adapter->Release();
        }
        monitor = output ? m : nullptr;
        reset();
        REXKRNL_INFO("PDNATIVE frame rate: {} the screen's refreshes", output ? "following" : "could not follow");
      }
    }
    if (!output || FAILED(output->WaitForVBlank())) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      continue;
    }
    const double v = now_ms();
    const double nominal = 1000.0 / display_refresh_hz();
    if (period <= 0) period = nominal;
    if (last > 0 && v - last < period * 0.5) {  // (returned at once: no real refreshes to follow)
      if (++fast > 8) {
        steady = 0;
        g_vblank.period.store(0);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
      }
      continue;
    }
    fast = 0;
    if (last > 0) {
      const double iv = v - last;
      if (std::fabs(iv - period) < period * 0.25) period += (iv - period) * 0.02;
    }
    last = v;
    const double predicted = phase > 0 ? phase + std::round((v - phase) / period) * period : v;
    const double err = v - predicted;
    if (phase > 0 && std::fabs(err) < period * 0.25) {
      phase = predicted + err * 0.05;
      ++steady;
    } else {
      phase = v;
      steady = 0;
    }
    g_vblank.phase.store(phase, std::memory_order_relaxed);
    // (Only a period near the screen's own: a variable-refresh screen or a missed wake-up otherwise.)
    g_vblank.period.store(steady >= 60 && std::fabs(period - nominal) < nominal * 0.05 ? period : 0.0,
                          std::memory_order_relaxed);
  }
}
#endif

// What Frame Rate (pd_frame_rate) asks for now, set in g_interp (mode, pictures a frame, grid); returns
// the most pictures a game frame (1: none blended, the path from before Frame Rate). Never more than
// the screen shows with V-Sync on (its refresh rate), never more than interp_most() a frame.
uint32_t interp_mode() {
  Interp& I = g_interp;
  I.target_hz = 60;
  if (I.failed || (!g.out.presenter && !g.out.vk)) return 1;  // (the renderer's own swap chain: not done)
  const int setting = REXCVAR_GET(pd_frame_rate);
  if (setting != 0 && setting != 1 && setting <= 60) return 1;
  const bool vsync = g_vsync_cvar.get() == "true";
  const double refresh = display_refresh_hz();
  const double game = game_rate_hz();
  const uint32_t most = interp_most();
  // The screen's rate: Display, Unlimited with V-Sync on, or a rate the screen can't show with V-Sync on.
  const bool display = setting == 1 || (vsync && (setting == 0 || setting >= refresh * 0.97));
  bool want_vblank = false;
  uint32_t pictures = 1;
  if (setting == 0 && !display) {  // Unlimited, V-Sync off: as many as fit (adapted, interp_adapt)
    I.mode = Interp::kEven;
    I.vblank_grid = false;
    I.frame_n = std::clamp(I.unlimited_n, 2u, most);
    I.target_hz = game * I.frame_n;
    pictures = I.frame_n;
  } else {
    const double rate = std::min(display ? refresh : double(setting), game * most);
    if (rate < game * 1.1) {  // (a 60 Hz screen with V-Sync on: nothing to add)
#if PD_NATIVE_D3D12
      g_vblank.wanted.store(false, std::memory_order_relaxed);
#endif
      return 1;
    }
    I.target_hz = rate;
    const double ratio = rate / game;
    const uint32_t n = uint32_t(std::lround(ratio));
#if PD_NATIVE_D3D12
    if (vsync && display) {
      // On the screen's refreshes. A whole multiple of the game's rate (a 120/180/240 Hz screen):
      // snapped, n a frame. Otherwise mapped onto them (a 90, 100 or 144 Hz screen). Vulkan too (the
      // refreshes are the output's, whichever API draws): pictures timed by our own clock drift
      // against the real refreshes, and while they sit on a refresh's edge mailbox V-Sync drops one
      // here and there (seen: 5 s at 89 of 100 a second, Display, Vulkan, before this).
      want_vblank = true;
      std::call_once(g_vblank.started, [] { std::thread(vblank_thread_main).detach(); });
      const double period = g_vblank.period.load(std::memory_order_relaxed);
      if (period > 0) {
        I.vblank_grid = true;
        I.step_ms = period;
        I.grid_anchor = g_vblank.phase.load(std::memory_order_relaxed) + period * REXCVAR_GET(gpu_native_interp_vblank_phase);
        const double r = 1000.0 / period / game;
        if (std::fabs(r - std::round(r)) < 0.002 * r && std::lround(r) >= 2) {
          I.mode = Interp::kSnapped;
          I.frame_n = uint32_t(std::lround(r));
        } else {
          I.mode = Interp::kMapped;
        }
        pictures = uint32_t(std::ceil(1000.0 / game / period - 1e-6));
      }
    }
#endif
    if (!want_vblank || !I.vblank_grid) {
      I.vblank_grid = false;
      if (std::fabs(ratio - n) < 0.01 * ratio && n >= 2) {  // 120, 180, 240 (a whole multiple)
        I.mode = Interp::kEven;
        I.frame_n = std::min(n, most);
        pictures = I.frame_n;
      } else {  // 90, 144, 165, ...: mapped onto a grid of 1 / rate
        I.mode = Interp::kMapped;
        I.step_ms = 1000.0 / rate;
        I.grid_anchor = 0;
        pictures = uint32_t(std::ceil(ratio - 1e-6));
      }
    }
  }
#if PD_NATIVE_D3D12
  g_vblank.wanted.store(want_vblank, std::memory_order_relaxed);
#endif
  return std::clamp(pictures, 2u, most);
}

// The grid's first time at or after t, and its time nearest t.
double grid_at_or_after(double t) {
  const Interp& I = g_interp;
  return I.grid_anchor + std::ceil((t - I.grid_anchor) / I.step_ms - 1e-6) * I.step_ms;
}
double grid_nearest(double t) {
  const Interp& I = g_interp;
  return I.grid_anchor + std::round((t - I.grid_anchor) / I.step_ms) * I.step_ms;
}

// This frame's pictures in time order: each picture's time and blend amount (alpha 1: the real frame);
// at most `replays` blended ones (the CPU / GPU budget). `blend` false (held: loading, paused, a late
// frame...): the real one only, at the time it maps to (the picture times stay even). Returns how
// many (at least 1); keeps the window for the next frame.
uint32_t interp_schedule(double moment, bool blend, uint32_t replays, Interp::Picture* pics) {
  Interp& I = g_interp;
  const bool keep_cadence = REXCVAR_GET(gpu_native_interp_keep_cadence);
  const double P = 1000.0 / game_rate_hz();
  const double now = now_ms();
  // (A frame after a gap, or the first: its window is one frame long.)
  const bool joined = I.last_moment > 0 && moment - I.last_moment > P * 0.4 && moment - I.last_moment < P * 3.0;
  const double prev_moment = joined ? I.last_moment : moment - P;
  I.last_moment = moment;
  struct Slot { double at; float alpha; };
  Slot slots[64];
  uint32_t count = 0;
  double end = -1;     // the real picture's time (kMapped: -1 if no grid time lands on it)
  double latency = 0;  // from the moment to when the game as it was then is shown
  switch (I.mode) {
    case Interp::kEven: {
      const uint32_t n = I.frame_n;
      end = moment + P * (n - 1) / n + I.lead_ms;
      const double start = joined && I.window_end > 0 && end - I.window_end > P * 0.4 && end - I.window_end < P * 3.0
                               ? I.window_end : end - P;
      // Fewer in-between pictures than asked (the CPU / GPU budget): the ones made are spread evenly
      // over the frame's window (3 a frame at 240 is an even 180, not pictures at 1/4 and 3/4 and the
      // real one: 4, 8 and 4 ms apart, a judder). (None at all: the window's times stay, for
      // keep_cadence below.)
      const uint32_t m = blend && replays > 0 ? std::clamp(replays + 1, 2u, n) : n;
      for (uint32_t i = 1; i < m; ++i) slots[count++] = {start + (end - start) * i / m, float(i) / float(m)};
      latency = end - moment;
      break;
    }
    case Interp::kSnapped: {
      const uint32_t n = I.frame_n;
      const double want = moment + P * (n - 1) / n + I.lead_ms;
      // Keep the last frame's spacing (n refreshes on) while that isn't too early or over a refresh
      // late for this frame; otherwise snap anew (the moments moved).
      const double cand = I.window_end > 0 ? grid_nearest(I.window_end + n * I.step_ms) : 0;
      end = joined && cand >= want - 0.25 * I.step_ms && cand <= want + I.step_ms * 1.25 ? cand : grid_at_or_after(want);
      const double start = joined && I.window_end > 0 && end - I.window_end > P * 0.4 && end - I.window_end < P * 3.0
                               ? grid_nearest(I.window_end) : end - n * I.step_ms;
      for (double t = start + I.step_ms; t < end - I.step_ms * 0.5 && count < 63; t += I.step_ms)
        slots[count++] = {t, float((t - start) / (end - start))};
      latency = end - moment;
      break;
    }
    case Interp::kMapped: {
      // Grid times in (last moment, moment] + D, each showing the game D earlier. D = a frame + the
      // lead: the earliest is due at least the lead after this frame came.
      const double D = P + I.lead_ms;
      const double to = moment + D;
      latency = D;
      if (!blend) {
        end = grid_at_or_after(std::max(to, I.window_end + I.step_ms * 0.5));
        // (The grid times before it, for keep_cadence below.)
        for (double t = grid_at_or_after(std::max(prev_moment + D + 0.01, I.window_end + I.step_ms * 0.5));
             t < end - I.step_ms * 0.5 && count < 63; t += I.step_ms)
          slots[count++] = {t, 1.0f};
        break;
      }
      // (Half a step past the last picture: the screen's grid moves a little as it is followed.)
      const double from = std::max(prev_moment + D + 0.01, I.window_end + I.step_ms * 0.5);
      for (double t = grid_at_or_after(from); t <= to + 1e-6 && count < 63; t += I.step_ms) {
        const float alpha = float(std::clamp((t - D - prev_moment) / (moment - prev_moment), 0.0, 1.0));
        if (alpha >= 0.97f) {  // (all but the real frame: shown as it)
          end = t;
          break;
        }
        slots[count++] = {t, alpha};
      }
      break;
    }
  }
  // Blended pictures: only those still ahead, at most `replays` (spread evenly when fewer).
  uint32_t n = 0;
  if (blend) {
    uint32_t idx[64];
    uint32_t ok = 0;
    for (uint32_t i = 0; i < count; ++i) {
      if (slots[i].at < now + 0.3) {
        ++I.pics_skipped_late;
        continue;
      }
      idx[ok++] = i;
    }
    const uint32_t keep = std::min(ok, replays);
    I.pics_trimmed += ok - keep;
    for (uint32_t j = 0; j < keep; ++j) {
      const Slot& s = slots[idx[keep == ok ? j : ((2 * j + 1) * ok) / (2 * keep)]];
      pics[n++] = {s.at, s.alpha, 0, false};
    }
  }
  if (n == 0 && keep_cadence && end >= 0) {
    // A frame without in-between pictures (a cut, loading, a late frame, paused, none in the budget):
    // the real frame on each of its window's times still ahead, so the screen keeps getting a picture
    // at the asked rate rather than one after a gap of a whole game frame (a G-Sync / FreeSync screen
    // would otherwise drop to 60 Hz for that frame: an uneven refresh). Shown from the window's first
    // time, it is the game's newer frame a little early, not a hold of the older one. (The same shared
    // frame is presented again: Direct3D 12 counts its queued uses; Vulkan's hand-off frame is read
    // again and its last read is what NextFrame waits for before rewriting it.)
    for (uint32_t i = 0; i < count && n < Interp::kSubMax; ++i)
      if (slots[i].at >= now + 0.3) pics[n++] = {slots[i].at, 1.0f, 0, true};
  }
  if (end < 0 && n == 0)  // (nothing else this frame: the real one at the next free time)
    end = I.mode == Interp::kEven ? std::max(now + 0.3, I.window_end + 0.5)
                                  : grid_at_or_after(std::max(now + 0.3, I.window_end + I.step_ms * 0.5));
  if (end >= 0) pics[n++] = {end, 1.0f, 0, true};
  // The frame's real picture shown again (keep_cadence) is a repeat: Show FPS counts only new pictures.
  for (uint32_t i = 0, seen = 0; i < n; ++i)
    if (pics[i].real) pics[i].repeat = seen++ > 0;
  I.window_end = pics[n - 1].at;
  // (Never before a picture already queued: the present thread shows them in order.)
  for (uint32_t i = 0; i < n; ++i) {
    if (pics[i].at < I.last_scheduled + 0.05) pics[i].at = I.last_scheduled + 0.05;
    I.last_scheduled = pics[i].at;
  }
  I.latency_sum += latency;
  return n;
}

// Once a frame: the lead (a frame's moment to its first picture) follows how many pictures came
// before their GPU work was done (the present thread checks each): over 1% of 600 pictures, a
// little more; at most 1 in 1200, a little less (down to the measured GPU and CPU work). A rare late
// picture (the GPU held up by something else) shows only a moment late, so it isn't chased.
// Unlimited's pictures a frame follow what fits.
void interp_adapt() {
  Interp& I = g_interp;
  const double fixed = REXCVAR_GET(gpu_native_interp_lead_ms);
  const double floor = std::clamp(I.real_gpu_ms + I.replay_gpu_ms + I.per_sub_ms + 0.75, 1.5, 10.0);
#if PD_NATIVE_D3D12
  const uint64_t late = g_pq.gpu_late.load(std::memory_order_relaxed);
#else
  const uint64_t late = 0;
#endif
  const uint64_t shown = g_pictures.load(std::memory_order_relaxed);
  if (I.lead_shown0 == 0 || shown < I.lead_shown0) {
    I.lead_shown0 = shown;
    I.late_seen = late;
  } else if (shown - I.lead_shown0 >= 600) {
    const uint64_t l = late - I.late_seen;
    if (l > 6) {
      I.lead_ms = std::min(I.lead_ms + 0.5 * double(std::min<uint64_t>(l / 6, 4)), 12.0);
      I.lead_ok = 0;
      ++I.adapt_bad;
    } else if (l <= 1 && ++I.lead_ok >= 2) {  // (faster from far above the floor: after a stall)
      I.lead_ms = std::max(floor, I.lead_ms - std::max(0.25, (I.lead_ms - floor) * 0.2));
      I.lead_ok = 1;
    } else if (l > 1) {
      I.lead_ok = 0;
    }
    I.lead_shown0 = shown;
    I.late_seen = late;
  }
  if (I.lead_ms < floor) I.lead_ms = floor;
  if (fixed > 0) I.lead_ms = fixed;
  // Unlimited: one more picture a frame after 2 s without trouble if the GPU and the game thread have
  // room for it; one fewer on trouble (the GPU still busy, pictures over the budget or late) in more
  // than 6 frames of the 60 (a few trims from a busy moment on the PC don't drop it a step at once).
  if (REXCVAR_GET(pd_frame_rate) == 0 && I.mode == Interp::kEven) {
    const double P = 1000.0 / game_rate_hz();
    const uint32_t most = interp_most();
    if (++I.adapt_frames >= 60) {
      if (I.adapt_bad > 6 && I.unlimited_n > 2) {
        --I.unlimited_n;
        I.adapt_good = 0;
      } else if (I.adapt_bad == 0 && ++I.adapt_good >= 2 && I.unlimited_n < most &&
                 I.real_gpu_ms + I.replay_gpu_ms * I.unlimited_n < P * 0.7 &&
                 I.work_avg_ms + I.pair_ms + I.per_sub_ms * I.unlimited_n < 9.0) {
        ++I.unlimited_n;
        I.adapt_good = 0;
      } else if (I.adapt_bad) {
        I.adapt_good = 0;
      }
      I.adapt_frames = I.adapt_bad = 0;
    }
  }
}

// Its lists and buffers, made the first time it's wanted.
bool interp_ensure() {
  Interp& I = g_interp;
  if (I.ready) return true;
  if (I.failed) return false;
  bool made = true;
  for (uint32_t i = 0; i < kFrames; ++i)
    for (uint32_t s = 0; s < interp_parts(); ++s) {
      I.lists[i][s] = g.queue->createCommandList();
      I.fences[i][s] = g.device->createCommandFence();
      made = made && I.lists[i][s] && I.fences[i][s];
    }
  I.consts = g.device->createBuffer(RenderBufferDesc::UploadBuffer(kInterpConsts * kFrames * interp_parts(),
      g_vulkan ? RenderBufferFlag::DEVICE_ADDRESSABLE : RenderBufferFlag::NONE));
  I.consts_ptr = I.consts ? static_cast<uint8_t*>(I.consts->map()) : nullptr;
  I.verts = g.device->createBuffer(RenderBufferDesc::UploadBuffer(kInterpVerts * kFrames * interp_parts()));
  I.verts_ptr = I.verts ? static_cast<uint8_t*>(I.verts->map()) : nullptr;
  if (!I.verts_ptr) REXKRNL_WARN("PDNATIVE frame rate: no buffer for blended vertices; CPU-transformed draws step");
  if (!g_vulkan) I.gpu_times = g.device->createQueryPool(kFrames * Interp::kSubMax * 2);
  if (!made || !I.consts_ptr) {
    I.failed = true;
    REXKRNL_WARN("PDNATIVE frame rate: could not make its buffers; staying at 60");
    return false;
  }
  I.ready = true;
  REXKRNL_INFO("PDNATIVE frame rate: blending ready ({} pictures a frame at most)", interp_parts());
  return true;
}

// Direct3D 12: enough shared frames for `pictures` a frame (made as needed, kept): a frame's own, the
// last frame's still queued, the one being shown. False if too few could be made (Frame Rate stays
// at 60).
bool interp_ensure_frames(uint32_t pictures) {
#if PD_NATIVE_D3D12
  if (g_vulkan || !g.out.presenter) return true;
  const uint32_t want = std::min(Native::Out::kOutMax, pictures * 2 + 3);
  if (g.out.count >= want) return true;
  const uint32_t had = g.out.count;
  make_shared_frames(want);
  if (g.out.count != had) REXKRNL_INFO("PDNATIVE frame rate: {} shared frames", g.out.count);
  return g.out.count >= std::min(want, pictures + 3);
#else
  (void)pictures;
  return true;
#endif
}

// After each frame: its draws become the ones the next frame pairs with; two lines every 600 frames.
void interp_frame_done() {
  Interp& I = g_interp;
  I.written.clear();
  I.fed.clear();
  if (!I.on) return;
  I.prev = std::move(I.cur);
  I.cur.clear();
  I.prev_ok = true;
  if (++I.frames % 600 == 0) {
    REXKRNL_INFO("PDNATIVE interp: {} of {} frames had blended pictures ({} cuts, {} not replayable, {} held: loading "
                 "or late, {} paused, {} GPU busy, {} split-screen, {} frames trimmed to the CPU/GPU budget); draws {} "
                 "a frame, {:.1f}% paired, {:.1f}% blended ({:.1f} a frame by their vertices, {:.1f} with new vertices not "
                 "blendable), {:.1f}% jumped; groups paired in order {}, by nearest {}; replay {:.2f} ms a frame on the "
                 "CPU, pairing {:.3f} ms; most used: constants {:.2f} MB, vertices {:.2f} MB{}",
                 I.shown, 600, I.cuts, I.bad, I.held, I.paused, I.busy, I.split, I.trimmed, I.draws / 600,
                 I.draws ? 100.0 * I.paired / I.draws : 0.0, I.draws ? 100.0 * I.blended / I.draws : 0.0,
                 I.vblended / 600.0, I.vstuck / 600.0, I.draws ? 100.0 * I.jumped / I.draws : 0.0, I.match_order,
                 I.match_nearest, I.shown ? I.replay_ms / I.shown : 0.0, I.pair_sum / 600.0,
                 g_interp_consts_most / 1048576.0, g_interp_verts_most / 1048576.0,
                 (I.overflow ? fmt::format(", {} pictures over the constants part", I.overflow) : std::string()) +
                     (I.voverflow ? fmt::format(", {} over the vertices part", I.voverflow) : std::string()) +
                     fmt::format(", {:.1f} draws a picture replayed with blended vertices{}",
                                 I.shown ? double(I.vswapped) / I.shown : 0.0,
                                 I.vno_op ? fmt::format(" ({} without their vertex op)", I.vno_op) : std::string()) +
                     fmt::format(", {:.1f} draws a frame in both frames' room boxes, the turn fitted in {} frames ({:.1f} new "
                                 "draws placed a frame), {} drawn in place (another's texture taken), {:.1f} a picture with blended clip planes",
                                 I.sc_widened / 600.0, I.view_fits, I.view_fits ? double(I.view_placed) / I.view_fits : 0.0,
                                 I.in_place, I.shown ? double(I.clip_blended) / I.shown : 0.0) +
                     fmt::format(", {:.1f} draws a frame blended with matrices that jumped ({:.1f} matrices, {:.1f} a picture "
                                 "carried with their model)",
                                 I.newer_mats / 600.0, I.newer_mat_n / 600.0, I.shown ? double(I.carried) / I.shown : 0.0) +
                     (I.feedback ? fmt::format(", {} frames read the last frame's picture (kept real)", I.feedback)
                                 : std::string()));
    {  // pictures made and shown, and their timing
      static double last_t = 0;
      static uint64_t last_pics = 0, last_new = 0;
      const double t = now_ms();
      const uint64_t pics = g_pictures.load(std::memory_order_relaxed);
      const uint64_t fresh = g_pictures_new.load(std::memory_order_relaxed);
      if (last_t > 0 && t > last_t)
        REXKRNL_INFO("PDNATIVE frame rate: {:.1f} pictures a second shown, {:.1f} of them new (Show FPS; {:.1f} game "
                     "frames), {} blended made, {} not made (due already: {}, over the budget: {}), lead {:.2f} ms, game "
                     "shown {:.2f} ms after its moment on average; GPU {:.2f} ms a frame + {:.2f} a blended picture, "
                     "CPU {:.2f} a blended picture, game thread {:.2f} ms a frame{}",
                     (pics - last_pics) * 1000.0 / (t - last_t), (fresh - last_new) * 1000.0 / (t - last_t),
                     600 * 1000.0 / (t - last_t), I.pics_made, I.pics_skipped_late + I.pics_trimmed,
                     I.pics_skipped_late, I.pics_trimmed, I.lead_ms, I.latency_sum / 600.0, I.real_gpu_ms,
                     I.replay_gpu_ms, I.per_sub_ms, I.work_avg_ms,
                     REXCVAR_GET(pd_frame_rate) == 0 ? fmt::format(", Unlimited at {} a frame", I.unlimited_n)
                                                     : std::string());
      last_t = t;
      last_pics = pics;
      last_new = fresh;
      I.pics_made = I.pics_skipped_late = I.pics_trimmed = 0;
      I.latency_sum = 0;
    }
    I.shown = I.cuts = I.bad = I.held = I.paused = I.busy = I.split = I.trimmed = I.draws = I.paired = I.blended =
        I.jumped = 0;
    I.overflow = I.feedback = I.vblended = I.vstuck = I.voverflow = I.vswapped = I.vno_op = I.sc_widened = I.view_fits = I.view_placed = I.in_place = I.clip_blended = I.newer_mats = I.newer_mat_n = I.carried = 0;
    I.match_order = I.match_nearest = 0;
    I.replay_ms = I.pair_sum = 0;
  }
}

// How many blended pictures fit this frame: the game thread's own work last frame plus the replays'
// measured CPU cost must stay under 11 ms of the 16.7 (a heavy frame is never made late by blending;
// the picture count drops instead), and the GPU's frame plus replays under 85% of a frame.
uint32_t interp_budget_subs() {
  Interp& I = g_interp;
  uint32_t subs = I.subs;
  // (A late frame's own work includes the time the PC held the game thread up: its usual work counts.)
  while (subs > 0 && (I.late ? I.work_avg_ms : I.work_ms) + I.pair_ms + I.per_sub_ms * subs > 11.0) --subs;
  const double P = 1000.0 / game_rate_hz();
  while (subs > 1 && I.real_gpu_ms + I.replay_gpu_ms * subs > P * 0.85) --subs;
  if (subs < I.subs) {
    ++I.trimmed;
    ++I.adapt_bad;
  }
  return subs;
}

// Split-screen views this frame draws: viewports of at most 60% of the screen (a half or a quarter)
// with 20 or more draws. (A film's letterboxed scene, about 75%, and the full-screen HUD over it are
// not.) No map: a few viewports at most.
uint32_t interp_views() {
  uint32_t vp[8], n[8], used = 0;
  for (const InterpDraw& d : g_interp.cur) {
    if (d.vp_area > 0.6f) continue;
    uint32_t i = 0;
    while (i < used && vp[i] != d.vp) ++i;
    if (i == used) {
      if (used == 8) continue;
      vp[used] = d.vp;
      n[used++] = 0;
    }
    ++n[i];
  }
  uint32_t views = 0;
  for (uint32_t i = 0; i < used; ++i) views += n[i] >= 20 ? 1 : 0;
  return views;
}

// Whether this frame's blended pictures are left out: the first quarter of a second of a stage (its
// first frames: nothing to pair with, the loading's last textures; until 2026-12-12 2 s, which the user
// saw as Show FPS climbing slowly after every load - a load's slow frames are held by the next rule), a
// frame that came very late (over 2.5 frames after the last one: a real hitch, whose
// window isn't joined to the last), split-screen, or the GPU still
// busy with the last frame's pictures. The extra work must never make the game late: the game
// catches a late frame up with a bigger step, as at 60, and Frame Rate must never be the cause.
// A frame a little late (20 ms to 2.5 frames: the PC busy with something else for a moment) is
// blended over its longer window while the game thread usually has plenty of room (its average work
// plus the pictures under 8 ms of the 16.7); short of CPU all the time, late frames are held (their
// pictures would make the game thread later still). GoldenEye's lesson 3: before, every frame over
// 20 ms was held, and on a busy PC a frame in ten or so showed a 60 fps step (a stutter).
bool interp_hold(double net_wait_ms) {
  Interp& I = g_interp;
  const double now = now_ms();
  I.frame_interval_ms = I.last_frame_ms > 0 ? now - I.last_frame_ms : 0;
  I.work_ms = I.present_end_ms > 0 && I.swap_arrive_ms > I.present_end_ms
                  ? std::max(0.0, I.swap_arrive_ms - I.present_end_ms - net_wait_ms) : 0;
  if (I.work_ms > 0) I.work_avg_ms += (std::min(I.work_ms, 50.0) - I.work_avg_ms) * 0.1;
  I.last_frame_ms = now;
  const uint32_t stage_frames = g32(0x82648BF8u + 0x0C);  // g_Vars lvframenum, from the stage's start
  I.late = I.frame_interval_ms > 20.0;
  const bool hold = stage_frames < 15 || I.frame_interval_ms > 2.5 * 1000.0 / game_rate_hz() ||
                    (I.late && I.work_avg_ms + I.pair_ms + I.per_sub_ms * I.subs > 8.0);
  if (hold) { ++I.held; return true; }
  // The game's clock stopped (g_Vars lvupdate240, 0x82648C2C, is 0): the menus and the pause menu. The
  // world stands still there but the menus move (dialogs open and close, the highlight pulses, the front
  // end's background drifts), so they are blended too and run at the chosen rate, as the player expects
  // from Show FPS; what didn't move is drawn the same. (Until 2026-12-12 these frames were held: menus at
  // 60. gpu_native_interp_menus = false brings that back.)
  if (g32(0x82648C2Cu) == 0 && !REXCVAR_GET(gpu_native_interp_menus)) { ++I.paused; return true; }
  // An effect reading the last frame's picture (a resolve from an earlier frame sampled: the front
  // end's trails at their first draw): counted only. The replays put back what they rewrite
  // (interp_keep_resolves), so it reads the real frame's picture, as at 60.
  if (I.feedback_frame == g.frames + 1) ++I.feedback;
  // Split-screen: off. Each view draws the same models with its own camera; the pairing key has the
  // viewport, but it couldn't be checked with two players (the test pipe's second pad can't join), so
  // it isn't used there. Two signs: a second player outside a network match (g_Vars players[1], set
  // only for people: simulants aren't players; across a network it's the other PC's player, drawn
  // in no view of this one), or two or more split-sized views in the frame (interp_views).
  const bool local_players = g32(0x82648BF8u + 0x68) != 0 && (g32(0x82648BF8u + 0x730) & 0x00FF0000u) == 0;
  if (const uint32_t views = interp_views(); views > 1 || local_players) {
    static bool logged = false;
    if (!logged) {
      REXKRNL_INFO("PDNATIVE frame rate: no blended pictures in split-screen ({} views in a frame, second local "
                   "player {})", views, local_players ? "yes" : "no");
      logged = true;
    }
    ++I.split;
    return true;
  }
  // Only on spare GPU time: if the last frame's pictures aren't finished yet, blending more would make the
  // GPU fall behind and, three frames on, hold up the game thread (the frame-slot wait): a late frame.
  if (RenderCommandFence* f = I.last_fence) {
#if PD_NATIVE_D3D12
    const bool done = g_vulkan
        ? vkGetFenceStatus(static_cast<VulkanDevice*>(g.device.get())->vk, static_cast<VulkanCommandFence*>(f)->vk) == VK_SUCCESS
        : static_cast<D3D12CommandFence*>(f)->d3d->GetCompletedValue() + 1 >= static_cast<D3D12CommandFence*>(f)->fenceValue;  // (Plume signals fenceValue, then adds 1)
#else
    const bool done =
        vkGetFenceStatus(static_cast<VulkanDevice*>(g.device.get())->vk, static_cast<VulkanCommandFence*>(f)->vk) == VK_SUCCESS;
#endif
    if (!done) {
      ++I.busy;
      ++I.adapt_bad;
      return true;
    }
  }
  return false;
}

// A line when what Frame Rate does changes. (At 60: no string made, no refresh-rate look-up started -
// nothing done a frame that wasn't done before Frame Rate.)
void interp_log_mode(uint32_t want) {
  const Interp& I = g_interp;
  const int setting = REXCVAR_GET(pd_frame_rate);
  const bool at60 = want <= 1 && setting >= 2 && setting <= 60;
  struct Key {
    uint32_t want;
    int setting, mode;
    uint32_t n;
    long step, hz;
    bool vsync, vk;
    bool operator==(const Key&) const = default;
  };
  static Key logged{~0u, 0, 0, 0, 0, 0, false, false};
  const bool vsync = !at60 && g_vsync_cvar.get() == "true";
  const double hz = at60 ? 0.0 : display_refresh_hz();
  const Key key{want, setting, want > 1 ? int(I.mode) : -1, want > 1 ? I.frame_n : 0u,
                want > 1 ? std::lround(I.step_ms * 100.0) : 0L, std::lround(hz * 100.0), vsync, g.out.vk};
  if (key == logged) return;
  logged = key;
  if (at60) {
    REXKRNL_INFO("PDNATIVE frame rate: game frames only (setting {})", setting);
  } else if (want <= 1) {
    REXKRNL_INFO("PDNATIVE frame rate: game frames only (setting {}, screen {:.2f} Hz, V-Sync {})", setting, hz,
                 vsync ? "on" : "off");
  } else {
    const std::string how =
        I.mode == Interp::kEven      ? fmt::format("{} pictures a game frame, evenly spaced", I.frame_n)
        : I.mode == Interp::kSnapped ? fmt::format("{} pictures a game frame on the screen's refreshes", I.frame_n)
                                     : fmt::format("a picture every {:.2f} ms{}, each the game a fixed time before",
                                                   I.step_ms, I.vblank_grid ? " (the screen's refreshes)" : "");
    REXKRNL_INFO("PDNATIVE frame rate: {:.0f} pictures a second: {} (setting {}, screen {:.2f} Hz, V-Sync {}, {})",
                 I.target_hz, how, setting, hz, vsync ? "on" : "off", g.out.vk ? "Vulkan" : "Direct3D 12");
  }
}

// This frame's pictures (Frame Rate above 60): times from interp_schedule; the blended ones replayed
// into free shared frames (Direct3D 12, not in `taken`) or the hand-off's next ones (Vulkan); the
// real one is in `real_k`. A picture whose replay failed gets k = UINT32_MAX (left out).
uint32_t interp_make_pictures(double moment, bool held, Interp::Picture* pics, uint32_t real_k, uint32_t taken,
                              uint32_t* made, uint32_t* last_sub) {
  Interp& I = g_interp;
  const bool blend = !held && I.subs > 0 && !g_rec.bad && !g_rec.ops.empty() && interp_pair();
  if (!held && g_rec.bad) ++I.bad;
  const uint32_t n = interp_schedule(moment, blend, blend ? interp_budget_subs() : 0, pics);
  const double fixed = REXCVAR_GET(gpu_native_interp_alpha);  // (a test: every blended picture at it, or further back)
  uint32_t sub = 0;
  for (uint32_t i = 0; i < n; ++i) {
    Interp::Picture& pic = pics[i];
    if (pic.real) {
      pic.k = real_k;
      continue;
    }
    const double t_sub = now_ms();
    uint32_t k = 0;
#if PD_NATIVE_D3D12
    if (!g_vulkan) {
      k = free_frame((real_k + 1 + sub) % g.out.count, taken);
      taken |= 1u << k;
    }
#endif
    const float alpha = fixed != 0.0 ? float(std::min(fixed, 1.0)) : pic.alpha;
    if (sub >= interp_parts() || !interp_replay(sub, alpha, k, &k)) {
      pic.k = UINT32_MAX;
      continue;
    }
    pic.k = k;
    pic.sub = sub;
    *last_sub = sub;
    ++sub;
    I.per_sub_ms += (now_ms() - t_sub - I.per_sub_ms) * 0.05;
  }
  *made = sub;
  if (sub) ++I.shown;
  I.pics_made += sub;
  return n;
}

void present_frame() {
  if (!ensure_device()) return;
  const double net_wait_ms = PdNetFrameWaitTakeMs();
  const bool interp_held = g_interp.on && interp_hold(net_wait_ms);
  const bool held = hold_this_frame();
  g.pack_waiting = g.pack_started = 0;
  NTRACE("---- end of frame {} ({} draws)", g.frames + 1, g.draws);
  if (REXCVAR_GET(gpu_native_trace_frame) == -1)  // the test pipe's TRACE: the next frame
    rex::cvar::SetFlagByName("gpu_native_trace_frame", std::to_string(g.frames + 2));
  begin_frame();
  const int32_t debug = REXCVAR_GET(gpu_native_debug_clear);
  if (g.draws == 0 && debug) {
    const uint32_t c = uint32_t(debug);
    g.cmd->clearColor(0, RenderColor(((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f, (c & 0xFF) / 255.0f, 1.0f));
  }
  bool have_image = false;
  // Frame Rate above 60: this frame's pictures (blended ones and the real one), timed by interp_schedule
  // from the frame's moment (Swap's vblank, a steady 60 Hz); each in a shared frame (Direct3D 12) or
  // hand-off frame (Vulkan).
  Interp::Picture pics[Interp::kSubMax + 2];
  uint32_t npics = 0;
  bool scheduled = false;
  const double moment = g_interp.vblank_ms > 0 ? g_interp.vblank_ms : now_ms();
  uint32_t interp_made_n = 0;  // blended pictures made
  uint32_t last_sub = 0;       // (the last one's list, whose fence ends this frame's GPU work)
  uint32_t real_k = 0;         // (Direct3D 12: the real frame's shared frame)
  bool via_thread = false;     // (Direct3D 12: presented through the present thread)
  uint32_t vk_frame = UINT32_MAX;  // Vulkan: the shared frame written
  const double p0 = now_ms();
  double p1 = p0, p2 = p0, p3 = p0;
  if (g.out.vk) {
    // The presenter's device reads the shared frame once this frame's GPU work
    // is done: a worker waits for that (present_to_presenter_vk), not the game
    // thread.
    vk_frame = held ? UINT32_MAX : copy_to_presenter_vk();
    have_image = vk_frame != UINT32_MAX;
    close_open_query();
    if (g.timestamps) g.cmd->writeTimestamp(g.timestamps.get(), g.slot * 2 + 1);
    g.cmd->end();
    g.recording = false;
    p1 = p2 = now_ms();
    submit_frame_lists(nullptr, 0, nullptr, 0);
    // Frame Rate on Vulkan: the blended pictures into the hand-off's next shared frames.
    if (have_image && g_interp.on) {
      scheduled = true;
      npics = interp_make_pictures(moment, interp_held, pics, vk_frame, 0, &interp_made_n, &last_sub);
    }
    p3 = now_ms();
  } else {
    // Frame Rate above 60: the shared frames written are ones nothing queued or showing uses (the game
    // thread never waits for the presenter). At 60: as before it.
    via_thread = present_via_thread();
    const uint32_t k = via_thread ? free_frame(g.out.next, 0) : g.out.next;
    real_k = k;
    have_image = !held && copy_to_presenter_texture(k);
    close_open_query();
    if (g.timestamps) g.cmd->writeTimestamp(g.timestamps.get(), g.slot * 2 + 1);
    g.cmd->end();
    g.recording = false;
    p1 = p2 = now_ms();
#if PD_NATIVE_D3D12
    ID3D12CommandQueue* q = static_cast<D3D12CommandQueue*>(g.queue.get())->d3d;
    if (have_image && g.out.tex_done[k]) q->Wait(g.out.done, g.out.tex_done[k]);  // the presenter has read it
#endif
    submit_frame_lists(nullptr, 0, nullptr, 0);
#if PD_NATIVE_D3D12
    if (have_image) {
      q->Signal(g.out.ready, ++g.out.ready_value);
      g.out.tex_ready[k] = g.out.ready_value;
    }
#endif
    if (have_image && via_thread && g_interp.on) {
      scheduled = true;
      npics = interp_make_pictures(moment, interp_held, pics, k, 1u << k, &interp_made_n, &last_sub);
    }
    p3 = now_ms();
  }
  g.pending[g.slot] = true;
  g_occ.submitted[g.slot] = g.frames + 1;
  if (g.prof_active) {  // wait for this frame now and log where its GPU time went
    if (g_vulkan) {  // (not reset: the hand-off's worker waits for it too)
      vkWaitForFences(static_cast<VulkanDevice*>(g.device.get())->vk, 1, &static_cast<VulkanCommandFence*>(g.fence)->vk,
                      VK_TRUE, UINT64_MAX);
    } else {
      g.queue->waitForCommandFence(g.fence);
      g.pending[g.slot] = false;
    }
    g.prof_pool->queryResults();
    const uint64_t* ts = g.prof_pool->getResults();
    std::vector<std::pair<double, size_t>> ops;
    std::unordered_map<std::string, std::pair<double, int>> kinds;
    for (size_t i = 1; i < g.prof_labels.size(); ++i) {
      const double ms = ts[i] > ts[i - 1] ? double(ts[i] - ts[i - 1]) / 1e6 : 0.0;
      ops.emplace_back(ms, i);
      const std::string& l = g.prof_labels[i];
      std::string kind = l.rfind("draw#", 0) == 0 ? l.substr(l.find(" vs ")) : l.substr(0, l.find(' '));
      kinds[kind].first += ms;
      ++kinds[kind].second;
    }
    const double total = g.prof_labels.size() > 1 ? double(ts[g.prof_labels.size() - 1] - ts[0]) / 1e6 : 0.0;
    REXKRNL_INFO("PDNATIVE profile frame {}: {} operations, {:.3f} ms GPU", g.frames + 1, ops.size(), total);
    std::sort(ops.begin(), ops.end(), [](auto& a, auto& b) { return a.first > b.first; });
    for (size_t i = 0; i < ops.size() && i < 25; ++i)
      REXKRNL_INFO("PDNATIVE profile op {:.3f} ms {}", ops[i].first, g.prof_labels[ops[i].second]);
    std::vector<std::pair<double, std::string>> ks;
    for (auto& [k, v] : kinds) ks.emplace_back(v.first, fmt::format("{} x{}", k, v.second));
    std::sort(ks.begin(), ks.end(), [](auto& a, auto& b) { return a.first > b.first; });
    for (size_t i = 0; i < ks.size() && i < 20; ++i)
      REXKRNL_INFO("PDNATIVE profile kind {:.3f} ms {}", ks[i].first, ks[i].second);
    g.prof_active = false;
  }
  bool pictures_noted = false;  // (counted for Show FPS as they are shown: the present thread, the Vulkan loop)
  if (have_image) {
    pace_present();
    // (The Xenos vsync worker keeps reporting vblanks to the presenter's pacing,
    // unlike GoldenEye's port, which had to report them from here.)
    // (gpu_native_interp_debug 1, a test: blended pictures only.)
    const bool show_real = REXCVAR_GET(gpu_native_interp_debug) != 1 || interp_made_n == 0;
    if (scheduled && g.out.vk) {
      // Through the hand-off's worker: each picture waits for its own GPU work and its time there.
      for (uint32_t i = 0; i < npics; ++i) {
        const Interp::Picture& pic = pics[i];
        if (pic.k == UINT32_MAX || (pic.real && !show_real)) continue;
        present_to_presenter_vk(pic.k, pic.real ? nullptr : g_interp.fences[g.slot][pic.sub].get(), std::max(pic.at, 1.0));
        note_picture(pic.repeat);
      }
      pictures_noted = true;
    } else if (g.out.vk) {
      present_to_presenter_vk(vk_frame);
    } else if (via_thread) {
      // On the present thread, each picture at its time (interp_schedule). Back at 60 with pictures
      // still queued: the real frame at its moment, after them.
      uint32_t last_k = real_k;
      if (scheduled) {
        for (uint32_t i = 0; i < npics; ++i) {
          const Interp::Picture& pic = pics[i];
          if (pic.k == UINT32_MAX || (pic.real && !show_real)) continue;
          present_at(pic.at, pic.k, pic.repeat, g.frames, pic.real ? -1 : int32_t(pic.sub), pic.alpha);
          last_k = pic.k;
        }
      } else {
        g_interp.last_scheduled = std::max(now_ms(), g_interp.last_scheduled + 0.05);
        present_at(g_interp.last_scheduled, real_k, false, g.frames);
      }
      pictures_noted = true;
      g.out.next = (last_k + 1) % g.out.count;
    } else {
      g_burst_tag = {g.frames, -1, 1.0f, now_ms()};
      present_to_presenter(g.out.next);
      g.out.next = (g.out.next + 1) % g.out.ring;  // (3, as before Frame Rate)
    }
    note_present();
  }
  // Show FPS: at 60 every frame counts once, shown or held, as before Frame Rate (the old count was
  // the frames Plume drew).
  if (!pictures_noted) note_picture();
  // (What the next frame checks before blending: this frame's last submission.)
  g_interp.last_fence = !g_interp.on ? nullptr : interp_made_n ? g_interp.fences[g.slot][last_sub].get() : g.fence;
  g_interp.present_end_ms = now_ms();
  interp_frame_done();
  // Next frame records into the next slot once the GPU is done with the frame
  // that used it last (kFrames frames ago): the game thread doesn't wait for
  // this frame's GPU work, nor for one GPU clock stall.
  g.slot_pack_bytes[g.slot] = g.pack_commit_bytes;
  g.slot_pack_n[g.slot] = g.pack_commit_n;
  g.slot = (g.slot + 1) % kFrames;
  g.cmd = g.cmds[g.slot].get();
  {  // Frame Rate for the next frame: recorded through g_rec while it's above 60.
    const uint32_t want = interp_mode();
    interp_log_mode(want);
    bool rec = want > 1 && interp_ensure() && interp_ensure_frames(want);
    // Vulkan: 12 shared frames in the hand-off while it's on, 3 (as before) while it's off.
    if (g.out.vk && rec != g_interp.on && !pd::native_vk::SetFrames(rec ? 12 : 3)) rec = false;
    if (rec && !g_interp.on) {
      g_interp.prev_ok = false;  // (the last frame's draws weren't kept)
      g_interp.last_moment = g_interp.window_end = 0;
    }
    if (rec) interp_adapt();
    g_interp.subs = !rec ? 0 : std::min(interp_parts(), g_interp.mode == Interp::kMapped ? want + 1 : want - 1);
    g_interp.on = rec;
    g_rec.rec = rec;
    if (rec) {
      g_rec.real = g.cmd;
      g.cmd = &g_rec;
    }
  }
  g.fence = g.fences[g.slot].get();
  const bool finished = g.pending[g.slot];
  const double p4 = now_ms();
  // (Vulkan: the worker is done with that frame's fence before it is reset.)
  if (g.out.vk && finished) pd::native_vk::WaitPresent(g.out.vk_handoff[g.slot]);
  if (finished) { g.queue->waitForCommandFence(g.fence); g.pending[g.slot] = false; }
  // (The slot's blended frames read its upload ring and constants after the real list.)
  for (uint32_t s = 0; s < Interp::kSubMax; ++s)
    if (g_interp.pending[g.slot][s]) {
      g.queue->waitForCommandFence(g_interp.fences[g.slot][s].get());
      g_interp.pending[g.slot][s] = false;
    }
  if (g_interp.timed[g.slot] && g_interp.gpu_times) {  // their GPU time (Direct3D 12)
    g_interp.gpu_times->queryResults();
    const uint64_t* ts = g_interp.gpu_times->getResults() + g.slot * Interp::kSubMax * 2;  // nanoseconds
    for (uint32_t s = 0; s < g_interp.timed[g.slot]; ++s) {
      const double ms = ts[2 * s + 1] > ts[2 * s] ? double(ts[2 * s + 1] - ts[2 * s]) / 1e6 : -1.0;
      if (ms >= 0 && ms < 50.0) g_interp.replay_gpu_ms += (ms - g_interp.replay_gpu_ms) * 0.05;
    }
    g_interp.timed[g.slot] = 0;
  }
  g.present_ms[0] = p1 - p0; g.present_ms[1] = p3 - p2; g.present_ms[2] = p4 - p3; g.present_ms[3] = now_ms() - p4;
  g.const_used = 0;
  g.const_dedup.clear();
  drain_debug_messages("frame");
  // GPU time of that finished frame's work (submitted at once, so no CPU gaps
  // inside), logged like the Xenos backend's "ge gpu time" line every 600 frames.
  if (g.timestamps && finished) {
    g.timestamps->queryResults();
    const uint64_t* ts = g.timestamps->getResults() + g.slot * 2;  // nanoseconds
    const double ms = ts[1] > ts[0] ? double(ts[1] - ts[0]) / 1e6 : 0.0;
    if (ms > 0 && ms < 50.0) g_interp.real_gpu_ms += (ms - g_interp.real_gpu_ms) * 0.05;
    const uint64_t copy_start = g.timestamps->getResults()[2 * kFrames + g.slot];  // constants copy, just before the frame
    g.copy_ms_sum += ts[0] > copy_start && ts[0] - copy_start < 100000000ull ? double(ts[0] - copy_start) / 1e6 : 0.0;
    g.gpu_ms_sum += ms;
    g.gpu_ms_max = std::max(g.gpu_ms_max, ms);
    if (g.pack_trace) {
      --g.pack_trace;
      REXKRNL_INFO("[texpack] trace: gpu {:.2f} ms, {} pack pictures uploaded ({:.1f} MB), frame {:.1f} ms", ms,
                   g.slot_pack_n[g.slot], double(g.slot_pack_bytes[g.slot]) / double(1 << 20), g.present_ms[3]);
    }
    if (++g.gpu_frames >= 600) {
      REXKRNL_INFO("PDNATIVE gpu time per frame: {:.2f} ms (max {:.2f}) + constants copy {:.2f} ms",
                   g.gpu_ms_sum / g.gpu_frames, g.gpu_ms_max, g.copy_ms_sum / g.gpu_frames);
      g.gpu_ms_sum = g.gpu_ms_max = g.copy_ms_sum = 0;
      g.gpu_frames = 0;
    }
  }
  g.upload_used = 0;
  for (int i = 0; i < 5; ++i) { g.last_sect[i] = g.sect[i]; g.sect[i] = 0; }
  g.last_vdecode_ms = g.vdecode_ms; g.vdecode_ms = 0;
  g.last_flush_ms = g.flush_ms; g.last_alloc_ms = g.alloc_ms; g.last_hash_ms = g.hash_ms; g.flush_ms = g.alloc_ms = g.hash_ms = 0; g.last_flushes = g.flushes; g.flushes = 0;
  g.last_tex_decode_ms = g.tex_decode_ms; g.last_tex_mip_ms = g.tex_mip_ms; g.tex_decode_ms = g.tex_mip_ms = 0;
  g.last_vcache_hits = g.vcache_hits; g.last_vcache_misses = g.vcache_misses; g.vcache_hits = g.vcache_misses = 0;
  // Buffers dropped two or more frames ago are no longer used by the GPU.
  {
    const double t0 = now_ms();
    size_t freed = 0;
    std::erase_if(g.retired_textures, [&](auto& r) {
      if (r.frame + kFrames > g.frames) return false;
      if (r.slot) g.free_slots.push_back(r.slot);
      if (r.texture) g.graveyard.push_back(std::move(r.texture));
      return true;
    });
    // Destroyed on a thread of their own (TextureReaper): a pack's not-resident pictures cost
    // about 1 ms each to release, 7-16 ms for a pack's 40-50 at once on the game thread.
    freed = g.graveyard.size();
    if (freed) g_texture_reaper.push(g.graveyard);
    if (const double ms = now_ms() - t0; ms > 3.0)
      REXKRNL_INFO("[texpack] {} textures released in {:.1f} ms", freed, ms);
  }
  std::erase_if(g.retired, [](const auto& r) {
    if (r.frame + kFrames > g.frames) return false;
    r.pool->free_lists[r.alloc.size_class].push_back(r.alloc);
    return true;
  });
  if ((g.frames % 600) == 0)
    for (auto it = g.vertex_cache.begin(); it != g.vertex_cache.end();) {
      if (g.frames - it->second.last_frame <= 600) { ++it; continue; }
      retire(g.vertex_pool, it->second.buffer);
      it = g.vertex_cache.erase(it);
    }
  if ((g.frames % 600) == 0)
    for (auto it = g.index_cache.begin(); it != g.index_cache.end();) {
      if (g.frames - it->second.last_frame <= 600) { ++it; continue; }
      retire(g.index_pool, it->second.buffer);
      it = g.index_cache.erase(it);
    }
  g.last_pipe_ms = g.pipe_ms; g.last_tex_ms = g.tex_ms; g.last_pipe_n = g.pipe_n; g.last_tex_n = g.tex_n;
  g.pipe_ms = g.tex_ms = 0; g.pipe_n = g.tex_n = 0; g.tex_requests = 0; g.pack_commit_bytes = 0; g.pack_commit_n = 0;
  if ((g.frames % 600) == 299 && (!g.pack.empty() || !g.pack_alt.empty() || !g.pack_next.empty() || !g.classic.empty())) {
    // Texture memory (HANDOVER 4dp): what the pack shown, the standby (the other Texture
    // Pack slot kept ready), a pack being prepared, the N64 pictures and the game's own
    // textures hold; with Direct3D 12 also the process's video memory in use.
    const auto mb = [](const auto& map) {
      uint64_t b = 0;
      for (const auto& [k, t] : map) b += t.texture ? t.bytes : 0;
      return double(b) / double(1 << 20);
    };
    std::string local;
#if PD_NATIVE_D3D12
    if (!g_vulkan) {
      IDXGIAdapter3* a3 = nullptr;
      IDXGIAdapter1* a1 = static_cast<D3D12Device*>(g.device.get())->adapter;
      DXGI_QUERY_VIDEO_MEMORY_INFO info{};
      if (a1 && SUCCEEDED(a1->QueryInterface(IID_PPV_ARGS(&a3)))) {
        if (SUCCEEDED(a3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info)))
          local = fmt::format("; video memory in use {:.0f} MB", double(info.CurrentUsage) / double(1 << 20));
        a3->Release();
      }
    }
#endif
    REXKRNL_INFO("[texpack] memory: pack shown {:.1f} MB ({}), kept ready {:.1f} MB ({}), being prepared {:.1f} MB, "
                 "N64 {:.1f} MB, game textures {:.1f} MB{}", mb(g.pack), g.pack.size(), mb(g.pack_alt), g.pack_alt.size(),
                 mb(g.pack_next), mb(g.classic), mb(g.textures_by_fetch), local);
  }
  if ((g.frames % 600) == 599) {
    auto used = [](const BufferPool& p) {
      uint64_t free_bytes = 0;
      for (uint32_t c = 0; c < kSizeClasses; ++c) free_bytes += p.free_lists[c].size() * class_bytes(c);
      return fmt::format("{} chunks, {:.1f} MB free-listed, {:.1f} MB bump left", p.chunks.size(), free_bytes / 1048576.0,
                         p.bump == UINT64_MAX ? 0.0 : (p.chunk - std::min(p.bump, p.chunk)) / 1048576.0);
    };
    REXKRNL_INFO("PDNATIVE pools: vertex {} ({} entries); index {} ({} entries); constants {:.1f} MB last frame",
                 used(g.vertex_pool), g.vertex_cache.size(), used(g.index_pool), g.index_cache.size(), g.const_used / 1048576.0);
  }
  pd::g_native_frames.store(g.frames + 1, std::memory_order_relaxed);
  if (++g.frames == 1 || (g.frames % 600) == 0) {
    REXKRNL_INFO("PDNATIVE frame {}: {} draws, {} skipped (shader {} decl {} prim {} range {} stream {} pipeline {}), "
                 "{} depth copies in all; occlusion queries {} begun, {} read, {} objects",
                 g.frames, g.draws, g.skipped, g.skip_reason[0], g.skip_reason[1], g.skip_reason[2],
                 g.skip_reason[3], g.skip_reason[4], g.skip_reason[5], g.depth_copies, g_occ.begins, g_occ.reads,
                 g_occ.slot_of.size());
    if (g_occ.begins || g_occ.released || g_occ.handed_on)
      REXKRNL_INFO("PDNATIVE occlusion: {} of the reads visible; {} objects released, {} handed on, {} released "
                   "on another thread; {} waits for last frame's GPU work ({:.2f} ms in all), {} ran out",
                   g_occ.visible_reads, g_occ.released, g_occ.handed_on, g_occ.released_elsewhere, g_occ.waits,
                   g_occ.wait_ms, g_occ.late);
    if (g_vulkan && (g_occ.vk_extra_draws || g_occ.vk_repeats))
      REXKRNL_INFO("PDNATIVE occlusion (Vulkan): {} draws past a query's first not counted, {} second begins in "
                   "one list skipped", g_occ.vk_extra_draws, g_occ.vk_repeats);
    if (g.out.vk) {
      uint64_t queued = 0, done = 0;
      double wait_ms = 0, refresh_ms = 0;
      pd::native_vk::Stats(queued, done, wait_ms, refresh_ms);
      static uint64_t last_done = 0;
      static double last_wait = 0, last_refresh = 0;
      if (done > last_done)
        REXKRNL_INFO("PDNATIVE Vulkan hand-offs: {} so far ({} waiting); per frame {:.2f} ms waiting for the GPU, "
                     "{:.2f} ms handing over", done, queued - done, (wait_ms - last_wait) / double(done - last_done),
                     (refresh_ms - last_refresh) / double(done - last_done));
      last_done = done;
      last_wait = wait_ms;
      last_refresh = refresh_ms;
    }
    g_occ.begins = g_occ.reads = g_occ.visible_reads = g_occ.waits = g_occ.late = g_occ.released = g_occ.handed_on = 0;
    g_occ.released_elsewhere = g_occ.vk_extra_draws = g_occ.vk_repeats = 0;
    g_occ.wait_ms = 0;
  }
}

// Submits what has been recorded this frame, waits, and carries on with an
// empty upload ring (level loads upload far more texture data than fits).
void flush_mid_frame() {
  if (!g.recording) { g.upload_used = 0; return; }
  const double t0 = now_ms();
  struct T { double t0; ~T() { g.flush_ms += now_ms() - t0; } } timer{t0};
  close_open_query();
  g.cmd->end();
  submit_frame_lists(nullptr, 0, nullptr, 0);
  g.queue->waitForCommandFence(g.fence);
  g.upload_used = 0;
  g.const_used = 0;
  g.const_dedup.clear();
  g.cmd->begin();
  g_rec.bad = true;  // (frame interpolation: the first part is gone; this frame isn't replayed)
  g_occ.list_reset = false;
  g.layout_bound = false;
  g.bound_fb = nullptr;
  bind_target();
  ++g.flushes;
}

// Depth resolve (D3DRESOLVE_DEPTHSTENCIL, flag 0x4): the scene's depth into an
// R32F texture the game samples (the ZSprite pass reads it back as depth).
// Sample 0 of each pixel, as the game asks for one fragment. While nothing has
// written depth since its last clear, a 1x1 texture of the clear value is
// enough (and cheaper); otherwise a compute pass copies the whole target.
constexpr char kDepthCopyShader[] = R"(
#ifdef MSAA
Texture2DMS<float> src : register(t0);
#else
Texture2D<float> src : register(t0);
#endif
RWTexture2D<float> dst : register(u1);
[numthreads(8, 8, 1)] void main(uint3 id : SV_DispatchThreadID) {
  uint w, h;
  dst.GetDimensions(w, h);
  if (id.x >= w || id.y >= h) return;
#ifdef MSAA
  dst[id.xy] = src.Load(int2(id.xy), 0);
#else
  dst[id.xy] = src.Load(int3(id.xy, 0));
#endif
}
)";

bool ensure_depth_pass() {
  if (g.depth_pipe) return true;
  if (g.depth_pass_failed) return false;
  g.depth_pass_failed = true;  // until it is up
  std::string source = kDepthCopyShader;
  if (g.msaa.sampleCount > 1) source = "#define MSAA 1\n" + source;
  std::vector<uint8_t> dxil;
  std::string errors;
  if (!pd::native_shaders::CompileDxil(source, L"cs_6_0", dxil, errors)) {
    REXKRNL_WARN("PDNATIVE depth copy shader: {}", errors.substr(0, 300));
    return false;
  }
  RenderDescriptorSetBuilder sb;
  sb.begin();
  sb.addTexture(0);
  sb.addReadWriteTexture(1);
  sb.end();
  RenderPipelineLayoutBuilder lb;
  lb.begin();
  lb.addDescriptorSet(sb);
  lb.end();
  g.depth_layout = lb.create(g.device.get());
  g.depth_shader = g.device->createShader(dxil.data(), dxil.size(), "main",
                                         g_vulkan ? RenderShaderFormat::SPIRV : RenderShaderFormat::DXIL);
  g.depth_view = g.scene_depth->createTextureView(
      RenderTextureViewDesc::Texture2D(g_vulkan ? RenderFormat::D32_FLOAT : RenderFormat::R32_FLOAT));
  g.depth_pipe = g.device->createComputePipeline(RenderComputePipelineDesc(g.depth_layout.get(), g.depth_shader.get(), 8, 8, 1));
  if (!g.depth_pipe) return false;
  g.depth_pass_failed = false;
  return true;
}

void native_depth_resolve(uint32_t dest) {
  if (g.bound_scene) apply_pending_clears();
  ResolvedTexture& r = g.resolved[dest];
  r.written_frame = g.frames + 1;
  if (!g.depth_written || !REXCVAR_GET(gpu_native_depth_copy)) {  // every texel is the clear value
    const float value = g.depth_clear;
    r.depth_pending = false;
    if (r.texture && r.span == 1 && r.content == uint64_t(std::bit_cast<uint32_t>(value))) return;
    if (r.texture) g.retired_textures.push_back({g.frames, std::move(r.texture), r.slot});
    r.texture = g.device->createTexture(RenderTextureDesc::Texture2D(1, 1, 1, RenderFormat::R32_FLOAT));
    r.slot = alloc_texture_slot();
    r.span = 1;
    r.content = std::bit_cast<uint32_t>(value);
    ensure_room(512);
    const uint64_t off = upload_alloc(256, 512);
    if (off == UINT64_MAX) return;
    std::memcpy(g.upload_ptr + off, &value, 4);
    g.cmd->barriers(RenderBarrierStage::COPY, RenderTextureBarrier(r.texture.get(), RenderTextureLayout::COPY_DEST));
    g.cmd->copyTextureRegion(RenderTextureCopyLocation::Subresource(r.texture.get(), 0),
                             RenderTextureCopyLocation::PlacedFootprint(g.upload.get(), RenderFormat::R32_FLOAT, 1, 1, 1, 64, off));
    g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(r.texture.get(), RenderTextureLayout::SHADER_READ));
    g.textures->setTexture(r.slot, r.texture.get(), RenderTextureLayout::SHADER_READ);
    g.bound_fb = nullptr;
    bind_target();
    return;
  }
  if (!ensure_depth_pass()) return;
  if (r.texture && r.span == 0 && r.content == g.depth_gen) return;  // already holds this depth
  if (!r.texture || r.span != 0) {  // full size
    if (r.texture) g.retired_textures.push_back({g.frames, std::move(r.texture), r.slot});
    r.texture = g.device->createTexture(RenderTextureDesc::Texture2D(g_scene_w, g_scene_h, 1, RenderFormat::R32_FLOAT,
                                                                    RenderTextureFlag::UNORDERED_ACCESS));
    r.slot = alloc_texture_slot();
    r.span = 0;
    r.content = 0;
    RenderDescriptorSetBuilder sb;
    sb.begin();
    sb.addTexture(0);
    sb.addReadWriteTexture(1);
    sb.end();
    std::unique_ptr<RenderDescriptorSet>& set = g.depth_sets[dest];
    set = sb.create(g.device.get());
    set->setTexture(0, g.scene_depth.get(), RenderTextureLayout::SHADER_READ, g.depth_view.get());
    set->setTexture(1, r.texture.get(), RenderTextureLayout::GENERAL);
  }
  if (!r.depth_pending) {
    r.depth_pending = true;
    g.depth_pending.push_back(dest);
  }
}

// The copy of a recorded depth resolve: the scene depth as it is now.
void copy_pending_depth(uint32_t dest, ResolvedTexture& r) {
  r.depth_pending = false;
  std::erase(g.depth_pending, dest);
  if (r.content == g.depth_gen) return;
  g.cmd->barriers(RenderBarrierStage::COMPUTE, {RenderTextureBarrier(g.scene_depth.get(), RenderTextureLayout::SHADER_READ),
                                                RenderTextureBarrier(r.texture.get(), RenderTextureLayout::GENERAL)});
  g.cmd->setComputePipelineLayout(g.depth_layout.get());
  g.cmd->setPipeline(g.depth_pipe.get());
  g.cmd->setComputeDescriptorSet(g.depth_sets[dest].get(), 0);
  g.cmd->dispatch((g_scene_w + 7) / 8, (g_scene_h + 7) / 8, 1);
  r.content = g.depth_gen;
  ++g.depth_copies;
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, {RenderTextureBarrier(g.scene_depth.get(), RenderTextureLayout::DEPTH_WRITE),
                                                 RenderTextureBarrier(r.texture.get(), RenderTextureLayout::SHADER_READ)});
  g.textures->setTexture(r.slot, r.texture.get(), RenderTextureLayout::SHADER_READ);
  g.bound_fb = nullptr;
  bind_target();
}

// Before a draw or clear changes the scene depth: recorded depth resolves are
// copied now if their texture has been sampled lately (so it gets the depth as
// it was at the resolve); the rest stay recorded and cost nothing unless a
// draw samples them later (then they get the depth of that moment).
void depth_will_change() {
  for (size_t i = 0; i < g.depth_pending.size();) {
    const uint32_t dest = g.depth_pending[i];
    ResolvedTexture& r = g.resolved[dest];
    if (r.depth_used_frame && r.depth_used_frame + 120 > g.frames + 1)
      copy_pending_depth(dest, r);  // erases it from the list
    else
      ++i;
  }
}

// The half-pixel fill (the classic renderer's resolve_resolution_scale_fill_
// half_pixel_offset). Draws with D3D9 pixel centres move half a guest pixel
// right and down, which at a Render Scale of s is s/2 scene pixels: the first
// (s + 1) / 2 columns and rows of a target are never drawn and stay at the
// clear colour. The 360 has no such gap (its pixels are whole guest pixels), so
// each resolve copies the first surely covered column and row over them. Seen
// as a black band along the top and left of the Perfect Menu's blurred
// backdrop at 3x: the blur chain resolves and re-samples a 128x128 target six
// times, and the gap grows each pass. `dst` holds the resolve (w x h) and is in
// COPY_DEST or RESOLVE_DEST; it comes back in COPY_DEST.
// Per axis since ultrawide: across, half a guest pixel is half the x factor
// (scene_fx = kx / 16: the Render Scale x the widening), so at 21:9 / 32:9 even 1x
// leaves a column (half of 21/16 or of 2 is past the first pixel's centre); down it
// is s / 2 as before. The gap is floor(f / 2 + 0.5) columns or rows for a factor f
// above 1 ((s + 1) / 2 for a whole s, as before), none at a factor of 1 (the first
// pixel's centre is on the edge, and drawn).
void fill_half_pixel_gap(RenderTexture* dst, uint32_t w, uint32_t h) {
  const uint32_t kx = g_scene_scale * g_scale_x16;  // the x factor in 16ths
  const uint32_t cx = kx > 16 ? (kx + 16) / 32 : 0, cy = g_scene_scale > 1 ? (g_scene_scale + 1) / 2 : 0;
  if ((!cx && !cy) || !g.last_draw_half_pixel || !REXCVAR_GET(gpu_native_fill_half_pixel) || w <= cx || h <= cy)
    return;
  if (!g.gap_column || g.gap_w != g_scene_w || g.gap_h != g_scene_h) {
    if (g.gap_column) {
      g.retired_textures.push_back({g.frames, std::move(g.gap_column), 0});
      g.retired_textures.push_back({g.frames, std::move(g.gap_row), 0});
    }
    g.gap_column = g.device->createTexture(RenderTextureDesc::Texture2D(1, g_scene_h, 1, kSceneFormat));
    g.gap_row = g.device->createTexture(RenderTextureDesc::Texture2D(g_scene_w, 1, 1, kSceneFormat));
    g.gap_w = g_scene_w;
    g.gap_h = g_scene_h;
  }
  auto box = [](uint32_t l, uint32_t t, uint32_t r, uint32_t b) {
    RenderBox x;
    x.left = int32_t(l); x.top = int32_t(t); x.front = 0;
    x.right = int32_t(r); x.bottom = int32_t(b); x.back = 1;
    return x;
  };
  auto copy = [&](RenderTexture* to, uint32_t x, uint32_t y, RenderTexture* from, const RenderBox& b) {
    g.cmd->copyTextureRegion(RenderTextureCopyLocation::Subresource(to), RenderTextureCopyLocation::Subresource(from), x, y,
                             0, &b);
  };
  // Column cx and row cy of the resolve, out to the scratch strips (only the ones with a gap).
  g.cmd->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(dst, RenderTextureLayout::COPY_SOURCE),
                                             RenderTextureBarrier(g.gap_column.get(), RenderTextureLayout::COPY_DEST),
                                             RenderTextureBarrier(g.gap_row.get(), RenderTextureLayout::COPY_DEST)});
  const RenderBox col = box(cx, 0, cx + 1, h), row = box(0, cy, w, cy + 1);
  if (cx) copy(g.gap_column.get(), 0, 0, dst, col);
  if (cy) copy(g.gap_row.get(), 0, 0, dst, row);
  // ... and back over the gap: columns 0..cx-1 below row cy, rows 0..cy-1 right of
  // column cx, and the corner from the pixel (cx, cy). (cx = cy: the same copies in
  // the same order as when both were c.)
  g.cmd->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(dst, RenderTextureLayout::COPY_DEST),
                                             RenderTextureBarrier(g.gap_column.get(), RenderTextureLayout::COPY_SOURCE),
                                             RenderTextureBarrier(g.gap_row.get(), RenderTextureLayout::COPY_SOURCE)});
  const RenderBox col_rest = box(0, cy, 1, h), row_rest = box(cx, 0, w, 1), corner = box(0, cy, 1, cy + 1);
  for (uint32_t k = 0; k < std::max(cx, cy); ++k) {
    if (k < cx) copy(dst, k, cy, g.gap_column.get(), col_rest);
    if (k < cy) copy(dst, cx, k, g.gap_row.get(), row_rest);
    if (k < cx)
      for (uint32_t j = 0; j < cy; ++j) copy(dst, k, j, g.gap_column.get(), corner);
  }
}

// Resolve: the bound target's colour into a texture keyed by the guest
// destination (depth: native_depth_resolve); the game resolves each EDRAM tile
// separately, so repeats with no draws in between are skipped. Flags (XDK):
// 0x4 depth/stencil, 0x8 all fragments, 0x10.. one fragment, 0x100 / 0x200
// clear colour / depth afterwards (the game clears explicitly as well).
void native_resolve_copy(uint32_t dest, uint32_t flags, uint32_t src_rect) {
  if (!dest || !ensure_device() || REXCVAR_GET(gpu_native_skip_resolves)) return;
  NTRACE("  resolve copy {:08X}: last {:08X} draws since {} bound scene {} rt {:08X}", dest, g.last_resolve_dest,
         g.draws_since_resolve, g.bound_scene, g.guest_rt);
  if (flags & 0x4) {
    begin_frame();
    native_depth_resolve(dest);
    return;
  }
  begin_frame();
  bind_target();
  if (dest == g.last_resolve_dest && !g.draws_since_resolve) return;
  if (g.bound_scene) apply_pending_clears();
  g.last_resolve_dest = dest;
  g.draws_since_resolve = false;
  // The destination's size (its fetch constant, at the Render Scale) taken from
  // the source rectangle's corner: the Perfect Menu's blur passes draw into the
  // top-left 256x256 and 128x128 of a target and resolve just that. A full-size
  // destination is the whole target (predicated tiles: the first resolve).
  // Guest pixels to scene pixels by scene_x / scene_y (ultrawide: x 21/16 or 2 across). The width
  // comes from the destination's size alone, so a destination keeps one texture size (a new size
  // makes a new texture); it is the source's own span, scene_x(x + width) - scene_x(x), whenever
  // the corner's x is 0 (the blur passes) and always unwidened, else it can be a pixel off that.
  const uint32_t d2 = g32(dest + 36);
  const uint32_t dw = std::min(g_scene_w, scene_x((d2 & 0x1FFF) + 1));
  const uint32_t dh = std::min(g_scene_h, scene_y(((d2 >> 13) & 0x1FFF) + 1));
  uint32_t sx = 0, sy = 0;
  if (src_rect && (dw < g_scene_w || dh < g_scene_h)) {
    sx = std::min(scene_x(uint32_t(std::max(0, int32_t(g32(src_rect))))), g_scene_w - dw);
    sy = std::min(scene_y(uint32_t(std::max(0, int32_t(g32(src_rect + 4))))), g_scene_h - dh);
  }
  ResolvedTexture& r = g.resolved[dest];
  r.written_frame = g.frames + 1;
  // (Frame smoothing: the textures this frame resolves into, saved around its replays.)
  struct NoteWritten {
    ResolvedTexture& r;
    ~NoteWritten() {
      if (!g_interp.on || !r.texture) return;
      for (const auto& w : g_interp.written)
        if (w.tex == r.texture.get()) return;
      g_interp.written.push_back({r.texture.get(), r.w, r.h});
    }
  } note_written{r};
  if (r.texture && r.span == 0 && (r.w != dw || r.h != dh) && !g.depth_sets.count(dest)) {
    g.retired_textures.push_back({g.frames, std::move(r.texture), 0});
    r.swizzled.clear();
  }
  if (!r.texture) {
    r.texture = g.device->createTexture(RenderTextureDesc::Texture2D(dw, dh, 1, kSceneFormat));
    r.w = dw;
    r.h = dh;
    r.slot = g.next_slot < kTextureSlots ? g.next_slot++ : 0;
    g.textures->setTexture(r.slot, r.texture.get(), RenderTextureLayout::SHADER_READ);
    const uint32_t d1 = g32(dest + 32), d2 = g32(dest + 36);
    if (const uint32_t base = d1 & 0xFFFFF000u) g.resolved_base[base] = dest;
    REXKRNL_INFO("PDNATIVE resolve destination {:08X}: memory {:08X}, {}x{}", dest, d1 & 0xFFFFF000u, (d2 & 0x1FFF) + 1,
                 ((d2 >> 13) & 0x1FFF) + 1);
    if (recording_trace()) dump_trace_ring("new resolve destination");
  }
  RenderTexture* src = g.bound_scene ? g.scene.get() : g.bound_color;
  {
    static std::unordered_map<uint32_t, uint32_t> logged;  // the first resolves to each destination
    if (logged[dest]++ < 4)
      REXKRNL_INFO("PDNATIVE resolve {:08X} {}x{} from {},{} of {} (rt {:08X} depth {:08X}), frame {} draw {}", dest, dw, dh,
                   sx, sy, g.bound_scene ? "scene" : "target", g.guest_rt, g.guest_depth, g.frames + 1, g.draws);
  }
  if (dw == g_scene_w && dh == g_scene_h) {
    if (g.bound_scene) {
      copy_scene_to(r.texture.get());
    } else {
      g.cmd->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(src, RenderTextureLayout::COPY_SOURCE),
                                                 RenderTextureBarrier(r.texture.get(), RenderTextureLayout::COPY_DEST)});
      g.cmd->copyTexture(r.texture.get(), src);
    }
  } else if (g.bound_scene && g.msaa.sampleCount != RenderSampleCount::COUNT_1) {
    g.cmd->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(src, RenderTextureLayout::RESOLVE_SOURCE),
                                               RenderTextureBarrier(r.texture.get(), RenderTextureLayout::RESOLVE_DEST)});
    const RenderRect rect(int32_t(sx), int32_t(sy), int32_t(sx + dw), int32_t(sy + dh));
    g.cmd->resolveTextureRegion(r.texture.get(), 0, 0, src, &rect);
  } else {
    g.cmd->barriers(RenderBarrierStage::COPY, {RenderTextureBarrier(src, RenderTextureLayout::COPY_SOURCE),
                                               RenderTextureBarrier(r.texture.get(), RenderTextureLayout::COPY_DEST)});
    RenderBox box;
    box.left = int32_t(sx); box.top = int32_t(sy); box.front = 0;
    box.right = int32_t(sx + dw); box.bottom = int32_t(sy + dh); box.back = 1;
    g.cmd->copyTextureRegion(RenderTextureCopyLocation::Subresource(r.texture.get()),
                             RenderTextureCopyLocation::Subresource(src), 0, 0, 0, &box);
  }
  fill_half_pixel_gap(r.texture.get(), dw, dh);
  g.cmd->barriers(RenderBarrierStage::GRAPHICS, RenderTextureBarrier(r.texture.get(), RenderTextureLayout::SHADER_READ));
  g.bound_fb = nullptr;  // the source left COLOR_WRITE: bind it again
  bind_target();
  prof_mark(fmt::format("resolve {:08X}", dest));
}

// Resolve, then the clears it asks for (D3DRESOLVE_CLEARRENDERTARGET 0x100,
// D3DRESOLVE_CLEARDEPTHSTENCIL 0x200) with its pClearColor (a D3DVECTOR4 of
// big-endian floats) and ClearZ: Perfect Dark clears its targets this way,
// not with Clear (GoldenEye also called Clear, so its port ignored these).
void native_resolve(uint32_t dest, uint32_t flags, uint32_t src_rect, uint32_t clear_color, double clear_z) {
  native_resolve_copy(dest, flags, src_rect);
  if (!(flags & 0x300) || !ensure_device() || !g.bound_scene) return;
  if ((flags & 0x100) && clear_color) {
    float c[4];
    for (int i = 0; i < 4; ++i) { const uint32_t u = g32(clear_color + i * 4); std::memcpy(&c[i], &u, 4); }
    g.pending_color = RenderColor(c[0], c[1], c[2], c[3]);
    g.pending_clear_color = true;
  }
  if (flags & 0x200) {
    g.pending_depth = float(clear_z);
    g.pending_clear_depth = true;
  }
  // (Not counted as new drawing: the game resolves each predicated tile to the
  // same texture with these clears, and a repeat resolve must not copy the
  // cleared target over the picture.)
  NTRACE("  resolve clears {:X} deferred, color {:08X} = {:08X} {:08X} {:08X} {:08X} z {}", flags & 0x300, clear_color,
         clear_color ? g32(clear_color) : 0, clear_color ? g32(clear_color + 4) : 0, clear_color ? g32(clear_color + 8) : 0,
         clear_color ? g32(clear_color + 12) : 0, clear_z);
}

// --- occlusion queries (the flares) -----------------------------------------
//
// Perfect Dark tests each flare with a point draw inside a query and reads the
// result at once (D3DQuery_GetData 0x8233F0F0; the flare code 0x82267468 only
// asks whether any sample passed). Under Xenos that read waited for the GPU to
// finish the frame so far (HANDOVER 4be/4bg: the stutter on Intel hybrid PCs).
// Here each query is a real D3D12 binary occlusion query around the native
// draws. GetData answers with the object's newest result from an earlier frame,
// as the guest's own GetData did after the frame's swap: one frame late, as on
// the console. That frame's GPU work has normally finished by then (1-4 ms of
// GPU time a frame); if not, GetData waits for it, at most kQueryWaitMs, then
// takes the one before. An object with no result yet reads as hidden.
//
// (Until 0.9.0a-test4 every answer was kFrames frames old and a new object read
// as visible, and the 512 slots ran out within a level because released
// objects kept theirs: glows showed through walls and flashed, issue #1.)

bool ensure_occlusion() {
  if (g_occ.ready) return true;
  if (g_occ.failed || !g.device) return false;
  g_occ.failed = true;  // until it is up
  if (g_vulkan) {
    VkQueryPoolCreateInfo qi{};
    qi.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
    qi.queryType = VK_QUERY_TYPE_OCCLUSION;
    qi.queryCount = kMaxQueries * kFrames;
    g_occ.vk_readback = g.device->createBuffer(RenderBufferDesc::ReadbackBuffer(uint64_t(kMaxQueries) * kFrames * 8));
    void* mapped = g_occ.vk_readback ? g_occ.vk_readback->map() : nullptr;
    if (vkCreateQueryPool(static_cast<VulkanDevice*>(g.device.get())->vk, &qi, nullptr, &g_occ.vk_pool) != VK_SUCCESS ||
        !mapped) {
      REXKRNL_WARN("PDNATIVE occlusion queries could not be set up: flares stay hidden");
      return false;
    }
    g_occ.mapped = static_cast<const uint64_t*>(mapped);
    g_occ.vk_used.assign(kMaxQueries, 0);
    g_occ.slots.reserve(kMaxQueries);
    g_occ.failed = false;
    g_occ.ready = true;
    return true;
  }
#if !PD_NATIVE_D3D12
  return false;
#else
  ID3D12Device* dev = static_cast<D3D12Device*>(g.device.get())->d3d;
  D3D12_QUERY_HEAP_DESC qd{};
  qd.Type = D3D12_QUERY_HEAP_TYPE_OCCLUSION;
  qd.Count = kMaxQueries * kFrames;
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_READBACK;
  D3D12_RESOURCE_DESC bd{};
  bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  bd.Width = uint64_t(kMaxQueries) * kFrames * 8;
  bd.Height = 1;
  bd.DepthOrArraySize = 1;
  bd.MipLevels = 1;
  bd.SampleDesc.Count = 1;
  bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  void* mapped = nullptr;
  if (FAILED(dev->CreateQueryHeap(&qd, IID_PPV_ARGS(&g_occ.heap))) ||
      FAILED(dev->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                          IID_PPV_ARGS(&g_occ.readback))) ||
      FAILED(g_occ.readback->Map(0, nullptr, &mapped))) {
    REXKRNL_WARN("PDNATIVE occlusion queries could not be set up: flares stay visible");
    return false;
  }
  g_occ.mapped = static_cast<const uint64_t*>(mapped);
  g_occ.wait_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  g_occ.slots.reserve(kMaxQueries);
  g_occ.failed = false;
  g_occ.ready = true;
  return true;
#endif
}

uint32_t query_slot(uint32_t object) {
  const auto it = g_occ.slot_of.find(object);
  if (it != g_occ.slot_of.end()) return it->second;
  uint32_t slot;
  if (!g_occ.free_slots.empty()) {
    slot = g_occ.free_slots.back();
    g_occ.free_slots.pop_back();
  } else if (g_occ.slots.size() < kMaxQueries) {
    slot = uint32_t(g_occ.slots.size());
    g_occ.slots.emplace_back();
  } else {
    // All taken by live objects (the game releases its query objects as
    // lights come and go, D3DQuery_Release below): hand the oldest slot on.
    slot = g_occ.next_reuse;
    g_occ.next_reuse = (g_occ.next_reuse + 1) % kMaxQueries;
    if (g_occ.open == int32_t(slot)) return UINT32_MAX;
    g_occ.slot_of.erase(g_occ.slots[slot].owner);
    ++g_occ.handed_on;
  }
  // (A result still in flight for the old owner is never read: the new one
  // reads only frames that ended its own queries.)
  g_occ.slots[slot] = Occlusion::Slot{};
  g_occ.slots[slot].owner = object;
  g_occ.slot_of[object] = slot;
  return slot;
}

// The game released a query object for good: its slot goes to the next one.
void query_released(uint32_t object) {
  const auto it = g_occ.slot_of.find(object);
  if (it == g_occ.slot_of.end()) return;
  const uint32_t slot = it->second;
  if (g_occ.open == int32_t(slot)) {
    if (g.recording && !g_vulkan) close_open_query();  // (Vulkan: never left running)
    g_occ.open = -1;
  }
  g_occ.slot_of.erase(it);
  g_occ.slots[slot] = Occlusion::Slot{};
  g_occ.free_slots.push_back(slot);
  ++g_occ.released;
}

// Vulkan: copies the results of the queries this list ended into the readback
// buffer (outside the render pass), made visible to the CPU once the list's
// fence has signalled.
void vk_copy_query_results() {
  if (g_occ.vk_copy.empty()) return;
  auto* l = static_cast<VulkanCommandList*>(real_cmd());
  l->endActiveRenderPass();
  VkBuffer dst = static_cast<VulkanBuffer*>(g_occ.vk_readback.get())->vk;
  std::sort(g_occ.vk_copy.begin(), g_occ.vk_copy.end());
  for (size_t i = 0; i < g_occ.vk_copy.size();) {  // in runs of consecutive queries
    size_t j = i + 1;
    while (j < g_occ.vk_copy.size() && g_occ.vk_copy[j] == g_occ.vk_copy[j - 1] + 1) ++j;
    vkCmdCopyQueryPoolResults(l->vk, g_occ.vk_pool, g_occ.vk_copy[i], uint32_t(j - i), dst,
                              uint64_t(g_occ.vk_copy[i]) * 8, 8, VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT);
    i = j;
  }
  VkMemoryBarrier mb{};
  mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
  mb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  mb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
  vkCmdPipelineBarrier(l->vk, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 1, &mb, 0, nullptr, 0,
                       nullptr);
  g_occ.vk_copy.clear();
}

// Ends a query left open when the list is closed (frame end, mid-frame flush):
// a D3D12 query must begin and end in one command list. (On Vulkan a query
// never stays open past its draw; the list's results are copied here.)
void close_open_query() {
  if (g_vulkan) {
    g_occ.open = -1;
    vk_copy_query_results();
    return;
  }
  if (g_occ.open < 0) return;
#if PD_NATIVE_D3D12
  const UINT index = g.slot * kMaxQueries + uint32_t(g_occ.open);
  static_cast<D3D12CommandList*>(real_cmd())->d3d->EndQuery(g_occ.heap, D3D12_QUERY_TYPE_BINARY_OCCLUSION, index);
#endif
  g_occ.open = -1;  // (not resolved: its old result stays)
}

void query_begin(uint32_t object) {
  if (!ensure_device() || !ensure_occlusion()) return;
  begin_frame();
  close_open_query();
  const uint32_t q = query_slot(object);
  if (q == UINT32_MAX) return;
  if (g_vulkan) {
    // The list's slot range is reset before its first query (here, between
    // draws: the render pass ends and the next draw starts it again).
    if (!g_occ.list_reset) {
      static_cast<VulkanCommandList*>(real_cmd())->endActiveRenderPass();
      vkCmdResetQueryPool(static_cast<VulkanCommandList*>(real_cmd())->vk, g_occ.vk_pool, g.slot * kMaxQueries, kMaxQueries);
      std::fill(g_occ.vk_used.begin(), g_occ.vk_used.end(), uint8_t(0));
      g_occ.list_reset = true;
    }
    if (g_occ.vk_used[q]) {  // begun already in this list: keeps the result it has
      ++g_occ.vk_repeats;
      return;
    }
    g_occ.vk_begun = g_occ.vk_ended = false;  // begun at its draw (vk_query_before_draw)
  } else {
#if PD_NATIVE_D3D12
    static_cast<D3D12CommandList*>(real_cmd())->d3d->BeginQuery(g_occ.heap, D3D12_QUERY_TYPE_BINARY_OCCLUSION,
                                                           g.slot * kMaxQueries + q);
#endif
  }
  g_occ.open = int32_t(q);
  g_occ.thread = GetCurrentThreadId();
  ++g_occ.begins;
}

// Vulkan: the open query begins right before its first draw, in that draw's
// render pass (true: end it right after the draw).
bool vk_query_before_draw() {
  if (g_occ.open < 0 || g_occ.vk_begun) {
    if (g_occ.open >= 0) ++g_occ.vk_extra_draws;  // (Perfect Dark's flare tests draw once)
    return false;
  }
  auto* l = static_cast<VulkanCommandList*>(real_cmd());
  l->checkActiveRenderPass();
  vkCmdBeginQuery(l->vk, g_occ.vk_pool, g.slot * kMaxQueries + uint32_t(g_occ.open), 0);
  g_occ.vk_begun = true;
  g_occ.vk_used[g_occ.open] = 1;
  return true;
}

void vk_query_after_draw() {
  const uint32_t index = g.slot * kMaxQueries + uint32_t(g_occ.open);
  vkCmdEndQuery(static_cast<VulkanCommandList*>(real_cmd())->vk, g_occ.vk_pool, index);
  g_occ.vk_ended = true;
  g_occ.vk_copy.push_back(index);
}

void query_end(uint32_t object) {
  const auto it = g_occ.slot_of.find(object);
  if (g_occ.open < 0 || it == g_occ.slot_of.end() || int32_t(it->second) != g_occ.open || !g.recording) return;
  Occlusion::Slot& q = g_occ.slots[it->second];
  if (g_vulkan) {
    // (Ended after its draw; with no draw, nothing passed: hidden.)
    q.empty[g.slot] = !g_occ.vk_ended;
  } else {
#if PD_NATIVE_D3D12
    const UINT index = g.slot * kMaxQueries + it->second;
    ID3D12GraphicsCommandList* l = static_cast<D3D12CommandList*>(real_cmd())->d3d;
    l->EndQuery(g_occ.heap, D3D12_QUERY_TYPE_BINARY_OCCLUSION, index);
    l->ResolveQueryData(g_occ.heap, D3D12_QUERY_TYPE_BINARY_OCCLUSION, index, 1, g_occ.readback, uint64_t(index) * 8);
#endif
  }
  q.ended[g.slot] = g.frames + 1;
  g_occ.open = -1;
}

// Whether the GPU has finished frame `frame`, recorded in frame slot s (its
// results are then in the readback buffer). Never waits on the slot's own
// event: present_frame's wait needs it.
bool frame_done(uint32_t s, uint64_t frame) {
  if (frame < g_occ.submitted[s] || !g.pending[s]) return true;  // waited for since
  if (g_vulkan)
    return vkGetFenceStatus(static_cast<VulkanDevice*>(g.device.get())->vk,
                            static_cast<VulkanCommandFence*>(g.fences[s].get())->vk) == VK_SUCCESS;
#if PD_NATIVE_D3D12
  const auto* f = static_cast<D3D12CommandFence*>(g.fences[s].get());
  return f->d3d->GetCompletedValue() + 1 >= f->fenceValue;  // fenceValue is one past the last signal
#else
  return true;
#endif
}

// Waits up to `ms` for frame slot s's last submission.
bool wait_for_slot(uint32_t s, uint32_t ms) {
  if (g_vulkan)  // (a fence may be waited for on several threads; only the game thread resets it)
    return vkWaitForFences(static_cast<VulkanDevice*>(g.device.get())->vk, 1,
                           &static_cast<VulkanCommandFence*>(g.fences[s].get())->vk, VK_TRUE,
                           uint64_t(ms) * 1000000ull) == VK_SUCCESS;
#if !PD_NATIVE_D3D12
  return true;
#else
  const auto* f = static_cast<D3D12CommandFence*>(g.fences[s].get());
  const uint64_t value = f->fenceValue - 1;
  const double end = now_ms() + ms;
  // (Checked again after each wake: a wait that ran out earlier leaves the
  // event set when its value is reached.)
  while (f->d3d->GetCompletedValue() < value) {
    const double left = end - now_ms();
    if (left <= 0 || !g_occ.wait_event || FAILED(f->d3d->SetEventOnCompletion(value, g_occ.wait_event))) return false;
    WaitForSingleObject(g_occ.wait_event, DWORD(std::ceil(left)));
  }
  return true;
#endif
}

// GetData's answer for a query object: 1 if any sample passed in its newest
// finished query from an earlier frame, 0 if none did or there is none yet.
uint32_t query_result(uint32_t object) {
  const auto it = g_occ.slot_of.find(object);
  if (it == g_occ.slot_of.end() || !g_occ.mapped) return 0;
  const uint32_t qi = it->second;
  Occlusion::Slot& q = g_occ.slots[qi];
  const uint64_t current = g.frames + 1;
  uint64_t below = UINT64_MAX;  // newer frames not finished in time
  for (;;) {
    uint32_t best = UINT32_MAX;
    for (uint32_t s = 0; s < kFrames; ++s) {
      const uint64_t f = q.ended[s];
      if (f && f < current && f < below && f > q.result_frame && (best == UINT32_MAX || f > q.ended[best])) best = s;
    }
    if (best == UINT32_MAX) break;
    const uint64_t f = q.ended[best];
    bool done = frame_done(best, f);
    if (!done && g_occ.no_wait_frame != current) {
      const double t0 = now_ms();
      done = wait_for_slot(best, kQueryWaitMs);
      g_occ.wait_ms += now_ms() - t0;
      ++g_occ.waits;
      if (!done) { g_occ.no_wait_frame = current; ++g_occ.late; }
    }
    if (done) {
      const uint32_t index = best * kMaxQueries + qi;
      if (g_vulkan && q.empty[best]) {
        q.visible = 0;
      } else {
        if (g_vulkan)  // (readback memory need not be host-coherent)
          vmaInvalidateAllocation(static_cast<VulkanDevice*>(g.device.get())->allocator,
                                  static_cast<VulkanBuffer*>(g_occ.vk_readback.get())->allocation, uint64_t(index) * 8, 8);
        q.visible = g_occ.mapped[index] != 0;
      }
      q.result_frame = f;
      break;
    }
    below = f;
  }
  return q.result_frame ? q.visible : 0;
}

}  // namespace

namespace pd {
// Show FPS under Plume: the different pictures shown (with Frame Rate above 60 the blended ones too;
// a frame's real picture repeated on its other times is left out; at 60 every frame once).
uint64_t NativePicturesShown() { return g_pictures_new.load(std::memory_order_relaxed); }
// The refresh rate of the screen the game's window is on: the Frame Rate row's "Display (N)" and its
// V-Sync rule. The look-up thread isn't running at 60 (nothing new at 60): the first call starts it
// and waits for its first look (a few ms, 250 at most, once, in the menu) - a rule that took the
// 60 it reads until then would turn V-Sync off for 90 on a 100 Hz screen.
double NativeDisplayRefreshHz() {
  display_refresh_hz();
  for (int i = 0; i < 250 && g_refresh_hz.load(std::memory_order_relaxed) <= 0; ++i)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  return display_refresh_hz();
}
}  // namespace pd

// gpu_native as it was at the first D3D call (fixed for the run), and off for
// good once the native device failed to start. (GoldenEye's frame-limiter and
// gamma-ramp hooks have no counterpart: Perfect Dark's game code never calls
// SetGammaRamp, and its pacing comes from the guest vblank.)
bool NativeOn() {
  static const bool on = [] {
    const bool native = REXCVAR_GET(gpu_native);
    // Shaders are queued for translation from the game's first D3D calls on,
    // before the device starts: SPIR-V if the presenter runs on Vulkan
    // (OnPreSetup has set gpu by now; ensure_device confirms it).
    if (native) pd::native_shaders::SetSpirv(rex::cvar::GetFlagByName("gpu") == "vulkan");
    return native;
  }();
  return on && !g.failed;
}
#define NATIVE_ON() NativeOn()

// D3DDevice_CreateVertexShader / CreatePixelShader(pFunction) -> shader object.
extern "C" REX_FUNC(sub_8232F5A0) {
  const uint32_t blob = ctx.r3.u32;
  __imp__sub_8232F5A0(ctx, base);
  if (NATIVE_ON() && ctx.r3.u32) {
    g.created_blobs[ctx.r3.u32] = blob;
    g.shaders.erase(ctx.r3.u32);
    request_translation(ctx.r3.u32, true);
  }
}
extern "C" REX_FUNC(sub_8232F3B8) {
  const uint32_t blob = ctx.r3.u32;
  __imp__sub_8232F3B8(ctx, base);
  if (NATIVE_ON() && ctx.r3.u32) {
    g.created_blobs[ctx.r3.u32] = blob;
    g.shaders.erase(ctx.r3.u32);
    request_translation(ctx.r3.u32, false);
  }
}
// In-place shader registration: forget any host shader cached for that object,
// and watch it for translating ahead (warm_registered_shaders).
extern "C" REX_FUNC(sub_8232F4A8) {
  const uint32_t object = ctx.r3.u32;
  if (NATIVE_ON()) { g.shaders.erase(object); g.created_blobs.erase(object); }
  __imp__sub_8232F4A8(ctx, base);
  if (NATIVE_ON() && object) g.warm[object] = {true, 0, g.frames};
}
extern "C" REX_FUNC(sub_8232D9A0) {
  const uint32_t object = ctx.r3.u32;
  if (NATIVE_ON()) { g.shaders.erase(object); g.created_blobs.erase(object); }
  __imp__sub_8232D9A0(ctx, base);
  if (NATIVE_ON() && object) g.warm[object] = {false, 0, g.frames};
}

// D3DDevice_SetStreamSource(pDevice, Stream, pVB, Offset, Stride).
extern "C" REX_FUNC(sub_823372C0) {
  if (NATIVE_ON() && ctx.r4.u32 < 16) g_streams[ctx.r4.u32] = {ctx.r5.u32, ctx.r6.u32, ctx.r7.u32};
  __imp__sub_823372C0(ctx, base);
}

// D3DDevice_SetTexture(pDevice, Sampler, pTexture).
extern "C" REX_FUNC(sub_8232BB80) {
  if (NATIVE_ON() && ctx.r4.u32 < 32) g_textures[ctx.r4.u32] = ctx.r5.u32;
  __imp__sub_8232BB80(ctx, base);
}

// D3DDevice_DrawIndexedVertices(pDevice, PrimType, BaseVertexIndex, StartIndex, IndexCount).
extern "C" REX_FUNC(sub_823333F0) {
  if (NATIVE_ON()) {
    const uint32_t dev = ctx.r3.u32, prim = ctx.r4.u32, count = ctx.r7.u32, start = ctx.r6.u32;
    const int32_t base_vertex = ctx.r5.s32;
    const uint32_t ibo = g32(dev + 12612);
    if (ibo && count) {
      const bool wide = (g32(ibo) & 0x80000000u) != 0;
      const uint32_t addr = gpu_view(g32(ibo + 24) & ~3u);  // 0xE0000000+ buffers: data is 4 KB on
      native_draw(dev, prim, count, nullptr, base_vertex, 0, 0, 0, !wide, addr + start * (wide ? 4 : 2), wide);
    }
  }
  __imp__sub_823333F0(ctx, base);
}

// D3DDevice_DrawVerticesUP(pDevice, PrimType, VertexCount, pData, Stride). It
// draws through BeginVertices and ends inline (Perfect Dark's game code calls
// neither BeginVertices nor EndVertices itself).
extern "C" REX_FUNC(sub_82332DF0) {
  if (NATIVE_ON()) native_draw(ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, nullptr, 0, 0, ctx.r6.u32, ctx.r7.u32);
  __imp__sub_82332DF0(ctx, base);
}

// D3DDevice_DrawIndexedVerticesUP(pDevice, PrimType, MinVertexIndex, NumVertices,
// IndexCount, pIndexData, IndexDataFormat, pVertexStreamZeroData,
// VertexStreamZeroStride): read from its code (0x82333350, which copies the
// vertices and indices into the space 0x82332E38 reserves; the stride is the
// ninth argument, on the stack at r1+84). IndexDataFormat bit 2 = 32-bit
// indices. Perfect Dark's quads (6 indices each) all come this way.
extern "C" REX_FUNC(sub_82333350) {
  if (NATIVE_ON() && ctx.r7.u32 && ctx.r8.u32 && ctx.r10.u32) {
    const uint32_t stride = g32(ctx.r1.u32 + 84);
    native_draw(ctx.r3.u32, ctx.r4.u32, ctx.r7.u32, nullptr, 0, 0, ctx.r10.u32, stride, true, ctx.r8.u32,
                (ctx.r9.u32 & 4) != 0);
  }
  __imp__sub_82333350(ctx, base);
}

// D3DDevice_Clear(pDevice, Count, pRects, Flags, Color, Z, Stencil).
extern "C" REX_FUNC(sub_82339480) {
  if (NATIVE_ON() && ensure_device()) {
    begin_frame();
    bind_target();
    if (g.bound_scene) apply_pending_clears();
    g.draws_since_resolve = true;
    const uint32_t flags = ctx.r6.u32, c = ctx.r7.u32;
    if (flags & 1) {
      g_clear_color.store(c);
      g.cmd->clearColor(0, RenderColor(((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f,
                                       (c & 0xFF) / 255.0f, ((c >> 24) & 0xFF) / 255.0f));
    }
    if ((flags & 0x30) && g.bound_scene) {
      depth_will_change();
      g.cmd->clearDepthStencil(true, true, float(ctx.f1.f64), ctx.r9.u32 & 0xFF);
      g.depth_clear = float(ctx.f1.f64);
      g.depth_written = false;
      ++g.depth_gen;
    }
    prof_mark(fmt::format("clear {:X}", flags));
    NTRACE("clear flags {:X} color {:08X} z {}", flags, c, ctx.f1.f64);
  }
  __imp__sub_82339480(ctx, base);
}

// D3DDevice_Resolve(pDevice, Flags, pSourceRect, pDestTexture, pDestPoint, DestLevel,
// DestSliceOrFace, pClearColor, ClearZ (f1), ClearStencil, pParameters): copy the scene.
extern "C" REX_FUNC(sub_8233B638) {
  if (NATIVE_ON()) {
    NTRACE("resolve flags {:X} dest {:08X}", ctx.r4.u32, ctx.r6.u32);
    native_resolve(ctx.r6.u32, ctx.r4.u32, ctx.r5.u32, ctx.r10.u32, ctx.f1.f64);
  }
  __imp__sub_8233B638(ctx, base);
}

// D3DDevice_SetRenderTarget / SetDepthStencilSurface: traced only (one scene target for now).
extern "C" REX_FUNC(sub_82337B78) {
  if (NATIVE_ON() && tracing()) {
    std::string w;
    for (uint32_t i = 0; ctx.r5.u32 && i < 16; ++i) w += fmt::format(" {:08X}", g32(ctx.r5.u32 + i * 4));
    NTRACE("set rt{} {:08X}:{}", ctx.r4.u32, ctx.r5.u32, w);
  }
  const uint32_t dev = ctx.r3.u32;
  if (NATIVE_ON() && ctx.r4.u32 == 0) g.guest_rt = ctx.r5.u32;
  __imp__sub_82337B78(ctx, base);
  if (NATIVE_ON()) NTRACE("  after set rt: dev+10936 {:08X} {:08X} {:08X}", g32(dev + 10936), g32(dev + 10940), g32(dev + 10944));
}
extern "C" REX_FUNC(sub_82337EC8) {
  if (NATIVE_ON()) { NTRACE("set depth {:08X}", ctx.r4.u32); g.guest_depth = ctx.r4.u32; }
  __imp__sub_82337EC8(ctx, base);
}

// D3DDevice_Swap(pDevice, pFrontBuffer, pParameters).
// Frame-time log for comparing the renderers: guest Swap-to-Swap intervals and
// the time spent inside Swap (guest D3D + native present) on the game thread.
void frame_stats(double interval_ms, double swap_ms) {
  static std::vector<double> intervals;
  static double swap_total = 0, swap_max = 0;
  const int32_t every = REXCVAR_GET(gpu_native_frame_stats);
  if (every <= 0) return;
  if (interval_ms > 0) intervals.push_back(interval_ms);
  if (interval_ms > double(REXCVAR_GET(gpu_native_long_frame_ms)))
    REXKRNL_INFO("PDNATIVE long frame {:.1f} ms (swap {:.1f}; present: acquire {:.1f} submit {:.1f} present {:.1f} "
                 "fence {:.1f}): {} pipelines {:.1f} ms, {} textures {:.1f} ms; draws: "
                 "parse {:.1f} indices {:.1f} decode {:.1f} total {:.1f} ms; vertex cache {} hits {} misses; texture decode {:.1f} "
                 "mips {:.1f} ms; vertex decode {:.1f} ms; {} mid-frame flushes {:.1f} ms; pool alloc {:.1f} ms; vertex hash {:.1f} ms",
                 interval_ms,
                 swap_ms, g.present_ms[0], g.present_ms[1], g.present_ms[2], g.present_ms[3], g.last_pipe_n, g.last_pipe_ms, g.last_tex_n, g.last_tex_ms, g.last_sect[0], g.last_sect[1],
                 g.last_sect[2], g.last_sect[4], g.last_vcache_hits, g.last_vcache_misses, g.last_tex_decode_ms,
                 g.last_tex_mip_ms, g.last_vdecode_ms, g.last_flushes, g.last_flush_ms, g.last_alloc_ms, g.last_hash_ms);
  swap_total += swap_ms;
  swap_max = std::max(swap_max, swap_ms);
  if (intervals.size() < size_t(every)) return;
  std::vector<double> v = intervals;
  std::sort(v.begin(), v.end());
  double sum = 0;
  for (double x : v) sum += x;
  const auto pct = [&](double q) { return v[std::min(v.size() - 1, size_t(q * double(v.size())))]; };
  REXKRNL_INFO("PDNATIVE frame_stats {} {} frames: avg {:.3f} ms p50 {:.3f} p99 {:.3f} max {:.3f} | swap avg {:.3f} "
               "max {:.3f} ms | thread {}", NATIVE_ON() ? "native" : "xenos", v.size(), sum / double(v.size()),
               pct(0.5), pct(0.99), v.back(), swap_total / double(v.size()), swap_max, GetCurrentThreadId());
  // Spread of the intervals: <15.7, 15.7-16.2, 16.2-16.7, 16.7-17.2, 17.2-17.7, 17.7-19, 19-25, >25 ms.
  int hist[8] = {};
  for (double x : v) {
    const double edges[] = {15.7, 16.2, 16.7, 17.2, 17.7, 19.0, 25.0};
    int b = 0;
    while (b < 7 && x >= edges[b]) ++b;
    ++hist[b];
  }
  REXKRNL_INFO("PDNATIVE frame_hist {} {} {} {} {} {} {} {}", hist[0], hist[1], hist[2], hist[3], hist[4], hist[5], hist[6],
               hist[7]);
  if (!g.present_intervals.empty()) {
    int phist[8] = {};
    double pmax = 0;
    for (double x : g.present_intervals) {
      const double edges[] = {15.7, 16.2, 16.7, 17.2, 17.7, 19.0, 25.0};
      int b = 0;
      while (b < 7 && x >= edges[b]) ++b;
      ++phist[b];
      pmax = std::max(pmax, x);
    }
    double psum = 0, psq = 0;
    for (double x : g.present_intervals) { psum += x; psq += x * x; }
    const double pmean = psum / g.present_intervals.size();
    REXKRNL_INFO("PDNATIVE present_hist {} {} {} {} {} {} {} {} | interval mean {:.3f} sd {:.3f} max {:.2f} ms | pacing "
                 "wait avg {:.2f} ms, period {:.3f} ms | {} double steps", phist[0], phist[1], phist[2], phist[3], phist[4],
                 phist[5], phist[6], phist[7], pmean, std::sqrt(std::max(0.0, psq / g.present_intervals.size() - pmean * pmean)),
                 pmax, g.pace_wait_sum / g.present_intervals.size(), g.pace_period, g.double_steps);
    g.present_intervals.clear();
    g.pace_wait_sum = 0;
    g.double_steps = 0;
  }
  intervals.clear();
  swap_total = swap_max = 0;
}

// rngSetSeed(seed): the global random seed (0x825F4050) = seed + 1; called at
// boot with the clock and at a match's start with the match's seed. Test runs
// fix it (pd_test_rng_seed) so both renderers' runs pick the same spawns.
extern "C" REX_FUNC(sub_82250B98) {
  if (const int32_t seed = REXCVAR_GET(pd_test_rng_seed)) ctx.r3.u64 = uint32_t(seed);
  __imp__sub_82250B98(ctx, base);
}

// random() (the global seed at 0x825F4050; a second one at 0x825F4058): the
// menus draw numbers every frame, so a seed set there drifts with timing. With
// pd_test_rng_seed set both seeds are reset by the first call of each new
// stage, so a level's first draws (Combat Simulator spawns) are the same.
extern "C" REX_FUNC(sub_82250B30) {
  if (const int32_t seed = REXCVAR_GET(pd_test_rng_seed)) {
    static uint32_t last_stage = UINT32_MAX;
    if (const uint32_t stage = g32(kStageNum); stage != last_stage) {
      last_stage = stage;
      const uint64_t be = __builtin_bswap64(uint64_t(uint32_t(seed)) + 1);
      std::memcpy(gmem() + 0x825F4050u, &be, 8);
      std::memcpy(gmem() + 0x825F4058u, &be, 8);
    }
  }
  __imp__sub_82250B30(ctx, base);
}

// cheatsInit, at each stage's start: the active cheat masks (0x82638300 ids
// 0-31, 0x826382F8 ids 32+) become the enabled ones (0x82638304, 0x826382FC).
// pd_test_cheats ("<bank0 hex>[:<bank1 hex>]") adds to the enabled masks first,
// so a scenario can play with cheats on (Perfect Darkness, item cheats).
extern "C" REX_FUNC(sub_8219D5E0) {
  if (const std::string mask = REXCVAR_GET(pd_test_cheats); !mask.empty()) {
    const size_t colon = mask.find(':');
    const uint32_t add0 = uint32_t(std::strtoul(mask.substr(0, colon).c_str(), nullptr, 16));
    const uint32_t add1 = colon == std::string::npos ? 0 : uint32_t(std::strtoul(mask.c_str() + colon + 1, nullptr, 16));
    for (const auto& [addr, add] : {std::pair{0x82638304u, add0}, std::pair{0x826382FCu, add1}}) {
      const uint32_t be = __builtin_bswap32(g32(addr) | add);
      std::memcpy(gmem() + addr, &be, 4);
    }
    REXKRNL_INFO("PDNATIVE test cheats: stage {} enabled {:08X} {:08X}", g32(kStageNum), g32(0x82638304u), g32(0x826382FCu));
  }
  __imp__sub_8219D5E0(ctx, base);
}

// D3DQuery_Issue(pQuery, dwIssueFlags): D3DISSUE_BEGIN 2, D3DISSUE_END 1.
extern "C" REX_FUNC(sub_8233EE68) {
  if (NATIVE_ON() && g.out.presenter) {
    if (ctx.r4.u32 & 2) query_begin(ctx.r3.u32);
    if (ctx.r4.u32 & 1) query_end(ctx.r3.u32);
  }
  __imp__sub_8233EE68(ctx, base);
}

// D3DQuery_GetData(pQuery, pData, dwSize, dwGetDataFlags): S_OK with the
// object's newest result from an earlier frame (1 or 0 samples passed; see
// query_result). The guest's own GetData is not run in native mode.
extern "C" REX_FUNC(sub_8233F0F0) {
  if (NATIVE_ON() && g.out.presenter && g_occ.ready) {
    const uint32_t visible = query_result(ctx.r3.u32);
    g_occ.visible_reads += visible;
    if (ctx.r4.u32 && ctx.r5.u32 >= 4) {
      const uint32_t be = __builtin_bswap32(visible);
      std::memcpy(gmem() + ctx.r4.u32, &be, 4);
    }
    ++g_occ.reads;
    ctx.r3.u64 = 0;  // S_OK
    return;
  }
  __imp__sub_8233F0F0(ctx, base);
}

// D3DQuery_Release(pQuery): the reference count is at +12; the last one frees
// the object, so its slot goes back for the next query object. (Releases come
// from the thread that issues queries; one from elsewhere is only counted.)
extern "C" REX_FUNC(sub_8233ECF8) {
  if (NATIVE_ON() && g_occ.ready && ctx.r3.u32 && g32(ctx.r3.u32 + 12) == 1) {
    if (GetCurrentThreadId() == g_occ.thread) query_released(ctx.r3.u32);
    else ++g_occ.released_elsewhere;
  }
  __imp__sub_8233ECF8(ctx, base);
}

// The guest's GPU interrupt callback (D3D_GraphicsInterruptCallback, the
// address every log prints in SetInterruptCallback): the SDK's vsync worker
// calls it with source 0 on every guest vblank. Counted here, so Swap can wait
// for the vblank as the guest's presentation interval did through the GPU.
std::atomic<uint64_t> g_vblanks{0};
std::mutex g_vblank_mutex;
std::condition_variable g_vblank_cv;
extern "C" REX_FUNC(sub_8233C8D8) {
  if (ctx.r3.u32 == 0) {
    { std::lock_guard<std::mutex> lock(g_vblank_mutex); g_vblanks.fetch_add(1, std::memory_order_release); }
    g_vblank_cv.notify_all();
  }
  __imp__sub_8233C8D8(ctx, base);
}

// In hung mode the guest's Swap no longer waits for the GPU, which is what held
// the game to the display rate (the first run swapped ~800 times a second): wait
// for a guest vblank after the last Swap, as presentation interval 1 did. (The
// game's simulation runs on vblanks either way.) A missing vblank never holds
// the game for more than 50 ms.
void wait_for_vblank() {
  static uint64_t last = 0;
  std::unique_lock<std::mutex> lock(g_vblank_mutex);
  g_vblank_cv.wait_for(lock, std::chrono::milliseconds(50),
                       [] { return g_vblanks.load(std::memory_order_acquire) > last; });
  last = g_vblanks.load(std::memory_order_acquire);
}

// Test: with RenderDoc attached (renderdoccmd capture), the test pipe's
// "cvar gpu_native_rdc_capture true" captures the next whole frame: the native
// renderer's device Swap to Swap in native mode, the next presented frame (the
// Xenos path's) otherwise. As in the GoldenEye port (b2f09b5).
#if PD_HAS_RENDERDOC
RENDERDOC_API_1_0_1* renderdoc_api() {
  static RENDERDOC_API_1_0_1* api = []() -> RENDERDOC_API_1_0_1* {
    HMODULE m = GetModuleHandleA("renderdoc.dll");
    if (!m) return nullptr;
    auto get = reinterpret_cast<pRENDERDOC_GetAPI>(GetProcAddress(m, "RENDERDOC_GetAPI"));
    RENDERDOC_API_1_0_1* a = nullptr;
    if (!get || get(eRENDERDOC_API_Version_1_0_1, reinterpret_cast<void**>(&a)) != 1) return nullptr;
    return a;
  }();
  return api;
}

void renderdoc_tick() {
  static bool capturing = false;
  static void* device = nullptr;
  RENDERDOC_API_1_0_1* api = renderdoc_api();
  if (!api) return;
  if (capturing) {
    const uint32_t ok = api->EndFrameCapture(device, nullptr);
    capturing = false;
    REXKRNL_INFO("PDNATIVE RenderDoc capture {}", ok ? "written" : "FAILED");
  }
  if (!REXCVAR_GET(gpu_native_rdc_capture)) return;
  rex::cvar::SetFlagByName("gpu_native_rdc_capture", "false");
  api->MaskOverlayBits(0, 0);  // keep RenderDoc's overlay out of test screenshots
  device = NATIVE_ON() && g.device && !g_vulkan ? static_cast<void*>(static_cast<D3D12Device*>(g.device.get())->d3d) : nullptr;
  if (device) {
    api->StartFrameCapture(device, nullptr);
    capturing = true;
  } else {
    api->TriggerCapture();  // the Xenos path draws on its own thread: next present to present
  }
  REXKRNL_INFO("PDNATIVE RenderDoc capture started ({})", device ? "native device, swap to swap" : "next presented frame");
}
#else
void renderdoc_tick() {}
#endif

extern "C" REX_FUNC(sub_82339D50) {
  static LARGE_INTEGER freq{}, last{};
  if (!freq.QuadPart) QueryPerformanceFrequency(&freq);
  LARGE_INTEGER t0, t1;
  QueryPerformanceCounter(&t0);
  // Once the native device is up, the game's own "GPU hung" mode goes on
  // (device+10941 bit 2, as D3D_GpuHangBreak 0x82341430 sets it: fences are
  // faked on the CPU, D3D_CBlocker_Check 0x82329E08 returns at once and the
  // ring is no longer kicked), so the Xenos command processor goes idle and the
  // native renderer takes the frame at the D3D calls. Before that (or if the
  // device never starts) Xenos draws as usual.
  if (NATIVE_ON() && ctx.r3.u32 && ensure_device() && !(gmem()[ctx.r3.u32 + 10941] & 0x02)) {
    gmem()[ctx.r3.u32 + 10941] |= 0x02;
    REXKRNL_INFO("PDNATIVE native renderer on: guest D3D in its GPU-hung mode, Xenos idle from frame {}", g.frames + 1);
  }
  g_interp.swap_arrive_ms = now_ms();
  if (NATIVE_ON() && g.out.presenter) wait_for_vblank();
  g_interp.vblank_ms = now_ms();
  if (NATIVE_ON()) { g.front_buffer = ctx.r4.u32; NTRACE("swap front {:08X}", ctx.r4.u32); }
  __imp__sub_82339D50(ctx, base);
  if (NATIVE_ON()) present_frame();
  renderdoc_tick();
  QueryPerformanceCounter(&t1);
  const auto ms = [&](int64_t ticks) { return double(ticks) * 1000.0 / double(freq.QuadPart); };
  frame_stats(last.QuadPart ? ms(t0.QuadPart - last.QuadPart) : 0.0, ms(t1.QuadPart - t0.QuadPart));
  last = t0;
}

// N64 mode: the display-list interpreter binds a texture only when the game loaded it
// (index entry +50 = 1 or 3); the N64 models' textures never are (the remaster loads
// its own meshes' instead). Plume draws an N64 id from the ROM, without the game's
// copy, so those ids count as loaded while N64 textures are on (PdHookN64TextureLoaded).
bool PdN64TextureDrawable(int id) {
  if (!pd::n64tex::Active()) return false;
  const bool ok = id >= 0 && (id < pd::n64tex::kTextureCount || pd::n64tex::IsModelTexture(id)) &&
                  !remaster_only_id(id) && pd::n64tex::Get(id) != nullptr;
  if (REXCVAR_GET(pd_n64_trace)) {
    static std::mutex mutex;
    static std::unordered_set<int> seen;
    std::lock_guard<std::mutex> lock(mutex);
    if (seen.insert(id).second)
      REXKRNL_INFO("[n64] texture {} not loaded by the game: {}", id,
                   ok ? "drawn from the ROM" : (remaster_only_id(id) ? "remaster-only id, not drawn" : "no N64 picture"));
  }
  return ok;
}

// Dump All Textures (pd_texture_dump.cpp): one DXT1/3/5 block (fmt 18/19/20, already in
// little-endian order) to 16 RGBA texels, with Plume's own decoder.
void PdDecodeTextureBlock(uint32_t fmt, const uint8_t* block, uint8_t out[16][4]) {
  decode_block(fmt, block, out);
}
