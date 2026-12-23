// perfect_dark - ReXGlue Recompiled Project

#include "generated/default/perfect_dark_init.h"

#include "perfect_dark_app.h"

#include <rex/chrono/clock.h>
#include <rex/diag_timing.h>
#include <rex/system/kernel_state.h>
#include <rex/system/thread_state.h>

#if defined(_WIN32)
#include <dbghelp.h>
#else
#include <dlfcn.h>
#include <execinfo.h>
#include <signal.h>
#include <sys/syscall.h>
#include <unistd.h>

#include <rex/memory/utils.h>
#endif

#include <algorithm>
#include <csignal>
#include <filesystem>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>
#include <vector>

#pragma comment(lib, "dbghelp.lib")

// Developer F-key diagnostics (see PerfectDarkInputTracker::OnDraw). Players
// never need these; set pd_dev_hotkeys = true in perfect_dark.toml to enable.
REXCVAR_DEFINE_BOOL(pd_dev_hotkeys, false, "PerfectDark",
                    "Enable developer diagnostic hotkeys (F1, F2, F5, F6, F8, F10-F12)");
REXCVAR_DEFINE_BOOL(pd_trace_stick_look, false, "PerfectDark",
                    "Test: log the CamSpy's turn and height every drawn frame while it is steered");
REXCVAR_DEFINE_BOOL(pd_test_camspy_mouse, false, "PerfectDark",
                    "Test: treat the test pipe's right stick Y as mouse movement on the CamSpy (height kicks)");
REXCVAR_DEFINE_BOOL(pd_keyboard_prompts, true, "PerfectDark",
                    "With no gamepad connected, show the bound key (\"[E]\") where the game's text has a "
                    "button icon");
REXCVAR_DEFINE_BOOL(pd_frame_stats, false, "PerfectDark",
                    "Log presented frame rate and slow frames every five seconds (developer "
                    "aid for performance work)");

// Setup extras (Install-PerfectDark.ps1). Each is read by patched game code:
// cheatIsUnlocked in generated/default/perfect_dark_recomp.7.cpp, the
// multiplayer feature check, and PerfectDarkApp::TickStoryComplete.
REXCVAR_DEFINE_BOOL(pd_unlock_all_cheats, false, "PerfectDark",
                    "Every cheat is available in the Cheats menu (each still has to be switched "
                    "on)");
REXCVAR_DEFINE_BOOL(pd_story_complete, false, "PerfectDark",
                    "Mark every solo mission complete on every difficulty, unlocking the "
                    "special missions and Perfect Dark difficulty (missions keep any real best "
                    "time)");
REXCVAR_DEFINE_BOOL(pd_unlock_all_multiplayer, false, "PerfectDark",
                    "Unlock every Combat Simulator arena, weapon, character and option");
// The launcher's "Auto-Aim on" extra (HANDOVER 4az). The port starts new and default
// control settings with Auto-Aim off (PdHookAutoAimOff*); this keeps the Xbox's on.
// Settings a player already has are not changed: Player Setup > Control sets those.
REXCVAR_DEFINE_BOOL(pd_default_auto_aim, false, "PerfectDark",
                    "New and default control settings start with Auto-Aim on");

// Settings > Video > Render Scale (PerfectDarkApp::OnPreSetup, HANDOVER 4ai).
REXCVAR_DEFINE_STRING(pd_render_scale, "1", "PerfectDark",
                      "Internal rendering sharpness: 1, 2 or 3 times the Xbox's 1280 x 720; "
                      "applied when the game starts (an old \"auto\" is 1)")
    .allowed({"1", "2", "3", "auto"});

// Settings > Video > Aspect Ratio (PerfectDarkApp::ApplyAspectRatioIndex, HANDOVER 4ay).
// The game still has the N64's screen-ratio switch (optionsGetScreenRatio,
// sub_821DC2E0): every view's aspect is its width over its height times 0.75,
// and times 4/3 again when the ratio is 16:9, which the Xbox version always
// returns. For 4:3 the hook answers "normal", so the 3D view gets the N64's
// 4:3 field of view, and the SDK presenter shows the 16:9 frame squeezed to a
// 4:3 box with bars at the sides (present_aspect_ratio). Both apply at once.
// 21:9 and 32:9 (issue #47, pd_ultrawide.cpp): the game's screen is made wider and Plume renders
// the frame at that width; fixed when the game starts (Plume only).
REXCVAR_DEFINE_STRING(pd_aspect_ratio, "16:9", "PerfectDark",
                      "Picture shape: 16:9 (the Xbox version), 4:3 (the N64's field of view, "
                      "with bars at the sides), or 21:9 / 32:9 (ultrawide; Plume only, applied when the game starts)")
    .allowed({"16:9", "4:3", "21:9", "32:9"});

// The game's text lookup (sub_8226C9F0), as it returns: button icons in the
// string become the bound keys while no gamepad is connected (PerfectDarkApp::
// KeyboardTextFor).
uint32_t PdTextForDisplay(uint32_t text) {
  return PerfectDarkApp::KeyboardTextFor(text);
}

// This run's picture is 4:3: Aspect Ratio 4:3, read live as before. Never in an ultrawide run (its
// views keep the game's 16:9 answer and get their width from the wider screen, pd_ultrawide.h); a
// 21:9 / 32:9 choice waiting for the next start (or refused under Classic) leaves the run's shape as
// it was (PerfectDarkApp::SyncPresentAspect).
bool PdAspect43() {
  if (pd::uw::Active()) return false;
  const auto& value = REXCVAR_GET(pd_aspect_ratio);
  if (value == "4:3") return true;
  if (value == "16:9") return false;
  return PerfectDarkApp::LastLive43();
}

// Which one-time updates of an older release's perfect_dark.toml this file
// has had (PerfectDarkApp::MigrateSettings, HANDOVER 4ak).
REXCVAR_DEFINE_INT32(pd_settings_revision, 0, "PerfectDark",
                     "Which one-time updates of older settings this file has had (set by the "
                     "game; leave it alone)");

REXCVAR_DEFINE_DOUBLE(pd_dark_room_visibility, 0.37, "PerfectDark",
                      "How much of a room stays visible with its lights switched off: 0 is "
                      "fully black (original), 0.37 dark but visible")
    .range(0.0, 0.6);
REXCVAR_DEFINE_DOUBLE(pd_dark_room_object_visibility, 0.03, "PerfectDark",
                      "How much of their colour objects, characters and your gun keep in a room "
                      "with its lights switched off: 0.03 leaves them almost black, as the user "
                      "chose, 1 leaves them fully lit")
    .range(0.0, 0.6);

// Dark rooms, kept as two settings because they are two different things in
// the game. Objects, characters and weapons are darkened by the shade alpha
// (PdShadeAlpha, perfect_dark_recomp.13.cpp), capped at 1 - object visibility.
// Walls and floors are lit by lights_set_for_room (sub_821519C8) from the
// room's brightness, 0-255, with lit rooms far above this floor: raised to at
// least room visibility x 255.
float PdDarkRoomVisibility() {
  return float(REXCVAR_GET(pd_dark_room_visibility));
}

float PdDarkRoomObjectVisibility() {
  return float(REXCVAR_GET(pd_dark_room_object_visibility));
}

uint32_t PdRoomBrightnessFloor(uint32_t brightness) {
  const uint32_t value = brightness & 0xFF;
  const uint32_t floor = uint32_t(REXCVAR_GET(pd_dark_room_visibility) * 255.0 + 0.5);
  return value < floor ? floor : value;
}

// Camera Bob (Settings > Display Interface, pd_view_bob). The head update sub_820F0150 (the
// N64's bheadUpdate) builds the eye's offset (r1+80), look (r1+112) and up (r1+96)
// vectors from Joanna's walk animation and idle breathing, then hands them on at
// 0x820F068C (smoothed into player+968/+980/+992). Head Roll only decides whether
// the camera turns by the look and up vectors (sub_820F26D0), so with it off the eye
// still bobs. Off, the eye stays at the resting height (player+1052, its value
// standing still) looking straight ahead with no roll; the offset's x and z stay, as
// they are what moves Joanna (the walk code sub_820EF018 reads player+968/+976).
REXCVAR_DEFINE_BOOL(pd_view_bob, true, "PerfectDark",
                    "Camera bob while walking (off = the camera stays level and steady)");

// N64 models (Experimental, N64-NOTES.md). Every file the game loads goes through
// sub_822549C0 (PackedSegFile, file id, destination): its address -> id map tells
// the model renderer which model file a node belongs to (model+8 = the modeldef =
// the loaded file).
namespace {
std::mutex g_file_mutex;
std::unordered_map<uint32_t, uint16_t> g_file_at;  // load address -> file id
}  // namespace

void PdNoteFileLoad(uint32_t fileid, uint32_t dst) {
  std::lock_guard<std::mutex> lock(g_file_mutex);
  g_file_at[dst] = uint16_t(fileid);
}

// Also read by pd_n64_models.cpp (PdFileIdAt).
int PdFileAt(uint32_t address) {
  std::lock_guard<std::mutex> lock(g_file_mutex);
  auto it = g_file_at.find(address);
  return it == g_file_at.end() ? -1 : int(it->second);
}

// The model renderer's per-node choice: `link` is the node's u16 link sign-extended
// (-1 = no remastered mesh), `model` the guest model. True draws the N64 display
// list instead of the remaster's companion mesh. pd_n64_trace logs each model file
// the first time one of its remastered meshes is drawn in a stage.
REXCVAR_DECLARE(bool, pd_n64_trace);
bool PdN64ModelLink(uint8_t* base, uint32_t link, uint32_t model) {
  // -1: no remastered part (the N64 display list is drawn anyway). 0: a part of a
  // remastered mesh drawn at another node (the remaster draws nothing here); the N64
  // files had 0 everywhere, so in N64 mode these are drawn too.
  const int16_t value = int16_t(link);
  if (value == -1) return false;
  const bool trace = REXCVAR_GET(pd_n64_trace);
  if (!trace && !pd::n64tex::ModelsActive()) return false;
  auto load = [&](uint32_t a) { return _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + a)); };
  const int file = model ? PdFileAt(load(model + 8)) : -1;
  if (trace) {
    static std::mutex mutex;
    static std::set<uint64_t> seen;
    const uint32_t stage = load(0x826492E0u);
    std::lock_guard<std::mutex> lock(mutex);
    if (seen.insert((uint64_t(stage) << 32) | uint32_t(file & 0xFFFF)).second)
      REXLOG_INFO("[n64] model: file {} (0x{:X}) has remastered meshes, drawn in stage {}{}", file, file & 0xFFFF,
                  stage, pd::n64tex::RemasterOnlyModel(file) ? "; kept remastered" : "");
  }
  return pd::n64tex::ModelsActive() && !pd::n64tex::RemasterOnlyModel(file);
}

// The N64 DL node renderer (sub_82193B68) after it fetched the node's rwdata (r3) and
// its display list (r11 = rwdata->gdl): the remaster leaves the rwdata of nodes that
// have a remastered mesh empty, so in N64 mode it is set up as the N64 does on first
// use (vertices, opagdl, colours after the vertices; model_init_rw_data). Returns the
// display list to use.
uint32_t PdN64ModelRwData(uint8_t* base, uint32_t rwdata, uint32_t gdl, uint32_t rodata, uint32_t node) {
  if (!rwdata || !rodata || !node || !pd::n64tex::ModelsActive()) return gdl;
  auto load = [&](uint32_t a) { return _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + a)); };
  auto store = [&](uint32_t a, uint32_t v) { *reinterpret_cast<uint32_t*>(base + a) = _byteswap_ulong(v); };
  const int16_t link = int16_t(_byteswap_ushort(*reinterpret_cast<const uint16_t*>(base + node + 2)));
  if (link == -1) return gdl;  // the game's own N64 node: left alone
  const uint32_t opagdl = load(rodata + 0), vertices = load(rodata + 12);
  const int16_t numvertices = int16_t(_byteswap_ushort(*reinterpret_cast<const uint16_t*>(base + rodata + 16)));
  if (REXCVAR_GET(pd_n64_trace)) {
    static int logged = 0;
    if (logged++ < 40)
      REXLOG_INFO("[n64] model rwdata 0x{:08X} for node 0x{:08X} (link {:04X}): {:08X} {:08X} {:08X}; rodata gdl {:08X} xlu {:08X} vtx {:08X} n {} mode {}",
                  rwdata, node, uint16_t(link), load(rwdata), load(rwdata + 4), load(rwdata + 8), opagdl,
                  load(rodata + 4), vertices, numvertices, int16_t(_byteswap_ushort(*reinterpret_cast<const uint16_t*>(base + rodata + 18))));
  }
  if (gdl || !opagdl) return gdl;
  store(rwdata + 0, vertices);
  store(rwdata + 4, opagdl);
  store(rwdata + 8, (vertices + uint32_t(std::max<int16_t>(numvertices, 0)) * 12 + 7) & ~7u);
  return opagdl;
}

void PdViewBobHold(uint8_t* base, uint32_t sp) {
  if (REXCVAR_GET(pd_view_bob)) return;
  auto load = [base](uint32_t a) {
    uint32_t v;
    std::memcpy(&v, base + a, 4);
    return __builtin_bswap32(v);
  };
  auto store = [base](uint32_t a, float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    v = __builtin_bswap32(v);
    std::memcpy(base + a, &v, 4);
  };
  const uint32_t player = load(0x82648BF8u + 1188);  // g_Vars.currentplayer
  if (!player) return;
  const uint32_t rest = load(player + 1052);
  float height;
  std::memcpy(&height, &rest, 4);
  store(sp + 84, height);
  store(sp + 112, 0.0f);
  store(sp + 116, 0.0f);
  store(sp + 120, 1.0f);
  store(sp + 96, 0.0f);
  store(sp + 100, 1.0f);
  store(sp + 104, 0.0f);
}

// Lighting capture for bug reports (perfect_dark_app.h, F9 or Insert): off by default.
REXCVAR_DEFINE_BOOL(pd_light_capture, false, "PerfectDark",
                    "F9 or Insert logs one frame's draws and lighting constants (for lighting bug reports)");
REXCVAR_DEFINE_STRING(pd_light_watch, "", "PerfectDark",
                      "With pd_light_capture: F9 watches writes to this hex byte pattern in the game's memory, "
                      "F9 again lists the code that made them (lighting investigation)");

REXCVAR_DEFINE_BOOL(pd_menu_mouse, true, "PerfectDark",
                    "Use the mouse in menus: point at a row to highlight it, left button "
                    "selects, right button goes back");

REXCVAR_DEFINE_INT32(pd_mp_update_rate, 30, "PerfectDark",
                     "Most player updates a second each PC sends in Combat Simulator. The game "
                     "shipped 15 (Co-Operative uses 30); higher is smoother")
    .range(15, 30);

// Combat Simulator's player update cap (sub_822848F8 sets the network rate
// range: lockstep modes 30..30, Combat Simulator 5..15). The network tick
// runs 30 times a second, so 30 is the most that can go out.
int64_t PdMpUpdateRate() {
  return REXCVAR_GET(pd_mp_update_rate);
}

// The game's adaptive send rate (sub_822C8E58, per connection) starts a match
// at about 16 updates a second and climbs 10% every five seconds, takes 20%
// off whenever it thinks the link is congested, and falls to its minimum of
// 5 when more than 8% of packets go missing - a minute and a half back to 30.
// Measured on two copies: the joiner skipped 220 send slots while moving in
// one short match. With the floor on, the minimum is the cap, as the game
// already does for its lockstep modes, so the other players always get the
// full rate. At a few kilobytes a second that costs nothing on any modern link.
REXCVAR_DEFINE_BOOL(pd_mp_rate_floor, true, "PerfectDark",
                    "Keep Combat Simulator sending pd_mp_update_rate updates a second, "
                    "instead of letting the game throttle to as few as 5 after packet loss "
                    "and climb back over a minute");

int64_t PdMpUpdateRateMin() {
  return REXCVAR_GET(pd_mp_rate_floor) ? REXCVAR_GET(pd_mp_update_rate) : 5;
}

// How far behind their newest update the other players' facing and aim are
// drawn. sub_822BA128 interpolates them from the last 15 updates at "now -
// half the round trip - this" (the game shipped 200; generated/default/
// perfect_dark_recomp.16.cpp). Updates come about every 33 ms, so anything
// above that still interpolates smoothly; below it the facing holds and then
// jumps with each update. Their body position is not affected: it is
// predicted ahead, not delayed. Read every frame, so it can change mid-match.
// 50 was the best of 200/100/50/0 in a real match over Radmin (2026-10-04):
// turning shows ~150 ms sooner and still interpolates smoothly. A link with
// more jitter than that (internet play) may look smoother at 100 (F9 panel).
REXCVAR_DEFINE_INT32(pd_mp_facing_delay_ms, 50, "PerfectDark",
                     "How many milliseconds behind their newest update other players' "
                     "facing and aim are drawn, on top of half the ping. The game "
                     "shipped 200; lower shows their turning sooner, and below about 35 "
                     "it turns in steps. 100 can look smoother on a jittery internet link")
    .range(0, 200);

// Scale with Zoom (issue #37): mouse look turns the view by a fixed angle per count, so a 4x
// sniper scope turned as fast as no zoom. The game slows a controller's aim by the field of view
// over 60 (bondmove.c, vi_get_fov_y() / 60: 2x zoom half speed, 4x a quarter); this does the
// same for the mouse, from the player's zoom field of view (perfect_dark_app.h OnMouseLookDelta).
// Offline play only (solo, co-op, local Combat Simulator): network matches send the mouse's turn
// as it was, unchanged. Settings > Keyboard & Mouse.
REXCVAR_DEFINE_BOOL(pd_zoom_look_scale, true, "PerfectDark",
                    "Mouse look slows down while zoomed (sniper rifle, scopes, Farsight) by the same "
                    "amount the game slows a controller: 2x zoom half speed, 4x a quarter");

// Controller stick dead zones (issue #23): the game ignores each stick axis
// up to 10000 of 32767, about 30%, which makes precise aiming hard. These
// replace that for controllers, in percent of the stick's travel; 30 is the
// game's own and changes nothing. Keyboard and mouse are not affected.
// Settings > Gamepad Controls (perfect_dark_app.h, "Stick dead zones").
REXCVAR_DEFINE_INT32(pd_deadzone_right, 30, "PerfectDark",
                     "Controller right stick dead zone, percent of its travel (0-30). "
                     "30 is the game's own; lower reacts to smaller movements")
    .range(0, 30);
REXCVAR_DEFINE_INT32(pd_deadzone_left, 30, "PerfectDark",
                     "Controller left stick dead zone, percent of its travel (0-30). "
                     "30 is the game's own; lower reacts to smaller movements")
    .range(0, 30);
// Stick response (issue #26): a curve on each controller stick's travel past
// its dead zone, in tenths of a power (10 = 1.0 = the game's own linear
// response, 20 = squared like the N64's turning: finer near the centre). Full
// deflection is unchanged.
// Settings > Gamepad Controls > Stick Settings (perfect_dark_app.h, "Stick dead zones").
REXCVAR_DEFINE_INT32(pd_stick_response_right, 10, "PerfectDark",
                     "Controller right stick response curve, tenths (10-20). 10 is the game's own; "
                     "higher is slower near the centre, full tilt unchanged")
    .range(10, 20);
// Advanced Control Options (Rare's 2010 title update, re-created on 1.3: TU-NOTES.md,
// HANDOVER 4co). Controllers only; keyboard and mouse are not affected.
// Settings > Gamepad Controls > Advanced Control (perfect_dark_app.h, "Advanced Control").
REXCVAR_DEFINE_BOOL(pd_southpaw, false, "PerfectDark",
                    "Controller Southpaw: the two sticks swapped (move and strafe on the right)");
REXCVAR_DEFINE_BOOL(pd_legacy_controls, false, "PerfectDark",
                    "Controller Legacy: left stick moves and turns, right stick strafes and looks up/down "
                    "(with Southpaw too: only the up/down axes swapped)");
REXCVAR_DEFINE_BOOL(pd_swap_triggers, false, "PerfectDark",
                    "Controller: the left and right triggers swapped in play");
REXCVAR_DEFINE_BOOL(pd_secondary_fire_reset, true, "PerfectDark",
                    "Weapons go back to their primary function at the points the game resets them "
                    "(true, the original); false keeps each weapon's chosen function");
REXCVAR_DEFINE_BOOL(pd_lock_sight, false, "PerfectDark",
                    "Lock Sight (the title update's option): when not aiming, the crosshair stays in the centre "
                    "(or on an auto-aim target) instead of swinging as you turn");
REXCVAR_DEFINE_INT32(pd_aim_sensitivity, -1, "PerfectDark",
                     "Aim Sensitivity (the title update's slider): the look speed while aiming, 0-255 "
                     "(128 = the update's default); -1 = this version's own fixed speed")
    .range(-1, 255);
// Explosion durations as on the N64 (title update fix, HANDOVER 4cp; perfect_dark_app.h
// TickExplosionDurations). This version shows explosions for about a quarter of the time.
REXCVAR_DEFINE_BOOL(pd_n64_explosions, true, "PerfectDark",
                    "Explosions last as long as on the N64 (the 2010 title update's fix); false: as in "
                    "the original release");
REXCVAR_DEFINE_INT32(pd_stick_response_left, 10, "PerfectDark",
                     "Controller left stick response curve, tenths (10-20). 10 is the game's own; "
                     "higher is slower near the centre, full tilt unchanged")
    .range(10, 20);

int64_t PdMpFacingDelayMs() {
  return REXCVAR_GET(pd_mp_facing_delay_ms);
}

REXCVAR_DEFINE_DOUBLE(pd_shine, 1.15, "PerfectDark",
                      "Shine on reflective surfaces (suit, guns, signs, ships): 1.0 is the "
                      "original, 1.15 a little more")
    .range(1.0, 3.0);

bool PdExtraAllCheats() {
  return REXCVAR_GET(pd_unlock_all_cheats);
}

bool PdExtraAllMultiplayer() {
  return REXCVAR_GET(pd_unlock_all_multiplayer);
}

bool PdDefaultAutoAim() {
  return REXCVAR_GET(pd_default_auto_aim);
}

// CPU use (HANDOVER 4ah). Three game threads waited by spinning: on the Xbox
// 360 they shared a core with other hardware threads, on a PC each burned a
// whole core (measured: the main thread, a 10 ms timer and a worker, ~100%
// each). Called from the game code in generated/default:
//  - the GPU-completion poll (perfect_dark_recomp.19.cpp sub_82329E08), which
//    all six of the game's GPU waits loop on: yield for the first 0.5 ms of a
//    wait, then sleep in 0.5 ms high-resolution steps;
//  - Sleep(0) in the timer thread's wait for its next 10 ms tick and at the
//    end of each pass of the worker it drives (perfect_dark_recomp.13.cpp
//    sub_8226D308 and sub_8226D520): a 0.5 ms sleep instead.
REXCVAR_DEFINE_BOOL(pd_sleep_in_waits, true, "PerfectDark",
                    "Let the game's busy-waiting threads (GPU waits, a 10 ms timer, a worker) "
                    "sleep in 0.5 ms steps instead of spinning a CPU core each");

namespace {
#if !defined(_WIN32)
void SleepHalfMillisecond() { std::this_thread::sleep_for(std::chrono::microseconds(500)); }
#else
void SleepHalfMillisecond() {
  struct Timer {
    HANDLE handle = CreateWaitableTimerExW(nullptr, nullptr,
                                           0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */,
                                           TIMER_ALL_ACCESS);
    ~Timer() {
      if (handle) CloseHandle(handle);
    }
  };
  thread_local Timer timer;
  LARGE_INTEGER due;
  due.QuadPart = -5000;  // 0.5 ms, relative, in 100 ns units
  if (timer.handle && SetWaitableTimer(timer.handle, &due, 0, nullptr, nullptr, FALSE)) {
    WaitForSingleObject(timer.handle, INFINITE);
  } else {
    SwitchToThread();
  }
}
#endif
}  // namespace

// Crash report. A crash in the PC side of the game used to leave the log
// stopping mid-line with no reason given. Now an unhandled exception writes a
// [crash] line - the exception, and the module and offset it happened at - and
// a small dump (stacks and modules, no game memory) beside the logs, for a
// player to send in with the log. abort() (the runtime's own fatal errors, an
// uncaught C++ exception) gets a line too. The newest five dumps are kept.
#if defined(_WIN32)
namespace {
std::wstring CrashLogsFolder() {
  wchar_t exe[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring dir(exe, n);
  return dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"logs";
}

void KeepNewestDumps(const std::wstring& dir, size_t keep) {
  std::vector<std::filesystem::path> dumps;
  std::error_code ec;
  for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
    const auto name = entry.path().filename().wstring();
    if (name.rfind(L"crash-", 0) == 0 && entry.path().extension() == L".dmp") {
      dumps.push_back(entry.path());
    }
  }
  std::sort(dumps.begin(), dumps.end());  // names carry the date and time
  for (size_t i = 0; i + keep < dumps.size(); ++i) std::filesystem::remove(dumps[i], ec);
}

LONG WINAPI PdCrashFilter(EXCEPTION_POINTERS* info) {
  static std::atomic<bool> once{false};
  if (once.exchange(true)) return EXCEPTION_CONTINUE_SEARCH;
  const EXCEPTION_RECORD* record = info ? info->ExceptionRecord : nullptr;
  const uintptr_t address = record ? uintptr_t(record->ExceptionAddress) : 0;
  HMODULE module = nullptr;
  wchar_t module_path[MAX_PATH] = L"?";
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(address), &module);
  if (module) GetModuleFileNameW(module, module_path, MAX_PATH);
  std::wstring module_name(module_path);
  module_name = module_name.substr(module_name.find_last_of(L"\\/") + 1);
  REXLOG_CRITICAL("[crash] exception 0x{:08X} at {}+0x{:X} (thread {}){}",
                  record ? uint32_t(record->ExceptionCode) : 0u,
                  std::string(module_name.begin(), module_name.end()),
                  module ? address - uintptr_t(module) : address, GetCurrentThreadId(),
                  record && record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
                          record->NumberParameters >= 2
                      ? fmt::format(", {} address 0x{:X}",
                                    record->ExceptionInformation[0] ? "writing" : "reading",
                                    record->ExceptionInformation[1])
                      : std::string());
  // A guest thread: its registers and the return addresses up its stack (each frame's
  // back chain at 0(r1), the caller's saved LR 8 bytes below the next frame), read only
  // from committed guest pages.
  if (rex::runtime::ThreadState* ts = rex::runtime::ThreadState::Get(); ts && ts->context()) {
    const PPCContext& c = *ts->context();
    uint8_t* mem = rex::system::kernel_state() && rex::system::kernel_state()->memory()
                       ? rex::system::kernel_state()->memory()->virtual_membase()
                       : nullptr;
    const auto load = [mem](uint32_t address, uint32_t& value) {
      MEMORY_BASIC_INFORMATION mbi{};
      if (!mem || !address || !VirtualQuery(mem + address, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return false;
      std::memcpy(&value, mem + address, 4);
      value = __builtin_bswap32(value);
      return true;
    };
    std::string callers;
    uint32_t frame = c.r1.u32, back = 0, lr = 0;
    for (int i = 0; i < 8 && load(frame, back) && back > frame; ++i, frame = back) {
      if (load(back - 8, lr)) callers += fmt::format(" {:08X}", lr);
    }
    REXLOG_CRITICAL("[crash] guest lr {:08X} ctr {:08X} r1 {:08X} r3 {:08X} r4 {:08X} r5 {:08X} r11 {:08X} r30 {:08X} "
                    "r31 {:08X}; callers{}",
                    uint32_t(c.lr), c.ctr.u32, c.r1.u32, c.r3.u32, c.r4.u32, c.r5.u32, c.r11.u32, c.r30.u32, c.r31.u32,
                    callers);
  }
  const std::wstring dir = CrashLogsFolder();
  SYSTEMTIME now;
  GetLocalTime(&now);
  wchar_t name[64];
  swprintf(name, 64, L"\\crash-%04u%02u%02u-%02u%02u%02u.dmp", now.wYear, now.wMonth, now.wDay,
           now.wHour, now.wMinute, now.wSecond);
  const std::wstring dump_path = dir + name;
  HANDLE file = CreateFileW(dump_path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file != INVALID_HANDLE_VALUE) {
    MINIDUMP_EXCEPTION_INFORMATION exception{GetCurrentThreadId(), info, FALSE};
    const BOOL ok = MiniDumpWriteDump(
        GetCurrentProcess(), GetCurrentProcessId(), file,
        MINIDUMP_TYPE(MiniDumpNormal | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules),
        info ? &exception : nullptr, nullptr, nullptr);
    CloseHandle(file);
    const std::wstring file_name(name + 1);
    REXLOG_CRITICAL("[crash] {}: logs\\{}", ok ? "crash dump written" : "crash dump failed",
                    std::string(file_name.begin(), file_name.end()));
    KeepNewestDumps(dir, 5);
  }
  rex::FlushLogging();
  return EXCEPTION_CONTINUE_SEARCH;
}

void PdAbortHandler(int) {
  REXLOG_CRITICAL("[crash] the game stopped itself (abort); the lines above say why");
  rex::FlushLogging();
}
}  // namespace

void PdInstallCrashReport() {
  SetUnhandledExceptionFilter(PdCrashFilter);
  std::signal(SIGABRT, PdAbortHandler);
}
#else
// Linux: the same [crash] lines, from a signal handler installed before the SDK's own (OnPreSetup),
// which passes on the faults none of its handlers take (guest MMIO and the like are theirs). No
// dump file: the system's core dump handling (systemd-coredump) has the process if it is on.
namespace {
void PdCrashSignal(int signal_number, siginfo_t* info, void*) {
  static std::atomic<bool> once{false};
  if (once.exchange(true)) return;
  const uintptr_t address = info ? uintptr_t(info->si_addr) : 0;
  void* frames[24];
  const int depth = backtrace(frames, 24);
  // frames[0] is this handler, [1] the signal trampoline; the faulting code follows.
  const uintptr_t pc = depth > 2 ? uintptr_t(frames[2]) : 0;
  Dl_info where{};
  const bool known = pc && dladdr(reinterpret_cast<void*>(pc), &where) && where.dli_fname;
  std::string module = known ? where.dli_fname : "?";
  module = module.substr(module.find_last_of('/') + 1);
  REXLOG_CRITICAL("[crash] signal {} ({}) at {}+0x{:X} (thread {}), address 0x{:X}", signal_number,
                  strsignal(signal_number), module, known ? pc - uintptr_t(where.dli_fbase) : pc,
                  long(syscall(SYS_gettid)), address);
  std::string stack;
  for (int i = 2; i < depth; ++i) {
    Dl_info d{};
    if (dladdr(frames[i], &d) && d.dli_fname) {
      std::string m = d.dli_fname;
      stack += fmt::format(" {}+0x{:X}", m.substr(m.find_last_of('/') + 1),
                           uintptr_t(frames[i]) - uintptr_t(d.dli_fbase));
    } else {
      stack += fmt::format(" 0x{:X}", uintptr_t(frames[i]));
    }
  }
  REXLOG_CRITICAL("[crash] host stack:{}", stack);
  // A guest thread: its registers and return addresses, as on Windows.
  if (rex::runtime::ThreadState* ts = rex::runtime::ThreadState::Get(); ts && ts->context()) {
    const PPCContext& c = *ts->context();
    uint8_t* mem = rex::system::kernel_state() && rex::system::kernel_state()->memory()
                       ? rex::system::kernel_state()->memory()->virtual_membase()
                       : nullptr;
    const auto load = [mem](uint32_t address, uint32_t& value) {
      size_t length = 4;
      rex::memory::PageAccess access = rex::memory::PageAccess::kNoAccess;
      if (!mem || !address || !rex::memory::QueryProtect(mem + address, length, access) ||
          access == rex::memory::PageAccess::kNoAccess)
        return false;
      std::memcpy(&value, mem + address, 4);
      value = __builtin_bswap32(value);
      return true;
    };
    std::string callers;
    uint32_t frame = c.r1.u32, back = 0, lr = 0;
    for (int i = 0; i < 8 && load(frame, back) && back > frame; ++i, frame = back) {
      if (load(back - 8, lr)) callers += fmt::format(" {:08X}", lr);
    }
    REXLOG_CRITICAL("[crash] guest lr {:08X} ctr {:08X} r1 {:08X} r3 {:08X} r4 {:08X} r5 {:08X} r11 {:08X} r30 {:08X} "
                    "r31 {:08X}; callers{}",
                    uint32_t(c.lr), c.ctr.u32, c.r1.u32, c.r3.u32, c.r4.u32, c.r5.u32, c.r11.u32, c.r30.u32, c.r31.u32,
                    callers);
  }
  rex::FlushLogging();
}

void PdAbortHandler(int) {
  REXLOG_CRITICAL("[crash] the game stopped itself (abort); the lines above say why");
  rex::FlushLogging();
}
}  // namespace

void PdInstallCrashReport() {
  struct sigaction action;
  std::memset(&action, 0, sizeof(action));
  action.sa_sigaction = PdCrashSignal;
  action.sa_flags = SA_SIGINFO;
  for (const int s : {SIGSEGV, SIGILL, SIGBUS, SIGFPE}) {
    struct sigaction before;
    if (sigaction(s, nullptr, &before) == 0 && !(before.sa_flags & SA_SIGINFO) && before.sa_handler == SIG_DFL)
      sigaction(s, &action, nullptr);  // (never over a handler that is already there: the SDK's)
  }
  std::signal(SIGABRT, PdAbortHandler);
}

namespace {
// Installed before main (a static constructor), so it is in place before the SDK's own fault
// handler, which then passes it the faults none of its handlers take. (From OnPreSetup it came
// too late: the SDK's was already there and this one was left out.)
__attribute__((constructor)) void PdInstallCrashReportEarly() { PdInstallCrashReport(); }
}  // namespace
#endif

// Hybrid CPUs (HANDOVER 4ba). Intel 12th gen and later mix fast performance cores
// with slow efficiency cores, and Windows 10 does not tell them apart: the game's
// threads, which sleep between frames, woke on efficiency cores and missed vblanks
// (an i9-12900K on Windows 10 ran ~46 fps with the GPU 45% busy). The process is
// kept on the cores of the highest efficiency class; on a CPU with one kind of
// core this does nothing.
REXCVAR_DEFINE_BOOL(prefer_performance_cores, true, "PerfectDark",
                    "On a CPU with performance and efficiency cores, keep the game on the "
                    "performance cores");

void PdPreferPerformanceCores() {
#if !defined(_WIN32)
  // (Linux schedules hybrid CPUs' cores by itself: nothing to do.)
}
#else
  ULONG size = 0;
  GetSystemCpuSetInformation(nullptr, 0, &size, GetCurrentProcess(), 0);
  std::vector<uint8_t> buffer(size);
  if (size == 0 ||
      !GetSystemCpuSetInformation(reinterpret_cast<PSYSTEM_CPU_SET_INFORMATION>(buffer.data()),
                                  size, &size, GetCurrentProcess(), 0)) {
    REXLOG_INFO("[system] CPU sets not available: cores left to Windows");
    return;
  }
  std::vector<std::pair<ULONG, BYTE>> sets;  // id, efficiency class
  BYTE top = 0, bottom = 255;
  for (ULONG offset = 0; offset < size;) {
    const auto* entry = reinterpret_cast<const SYSTEM_CPU_SET_INFORMATION*>(buffer.data() + offset);
    if (entry->Size == 0) break;
    if (entry->Type == CpuSetInformation) {
      const BYTE efficiency = entry->CpuSet.EfficiencyClass;
      sets.emplace_back(entry->CpuSet.Id, efficiency);
      top = std::max(top, efficiency);
      bottom = std::min(bottom, efficiency);
    }
    offset += entry->Size;
  }
  if (sets.empty() || top == bottom) {
    REXLOG_INFO("[system] CPU cores: one kind ({} logical processors), no core preference",
                sets.size());
    return;
  }
  std::vector<ULONG> fast;
  for (const auto& [id, efficiency] : sets) {
    if (efficiency == top) fast.push_back(id);
  }
  if (!REXCVAR_GET(prefer_performance_cores)) {
    REXLOG_INFO("[system] hybrid CPU: {} of {} logical processors are performance cores; "
                "prefer_performance_cores is off, so all are used",
                fast.size(), sets.size());
    return;
  }
  if (SetProcessDefaultCpuSets(GetCurrentProcess(), fast.data(), ULONG(fast.size()))) {
    REXLOG_INFO("[system] hybrid CPU: game kept on the {} performance-core logical processors "
                "of {}",
                fast.size(), sets.size());
  } else {
    REXLOG_WARN("[system] hybrid CPU: keeping the game on the performance cores failed ({})",
                GetLastError());
  }
}
#endif

namespace {
// The game thread's time in the GPU-completion poll, for its frame split in the
// stutter log (PdNoteGameFrame). Counted per thread: six waits share the poll.
thread_local int64_t t_gpu_poll_ticks = 0;
thread_local uint64_t t_gpu_poll_cycles = 0;
thread_local uint32_t t_gpu_poll_waits = 0;
}  // namespace

void PdGpuWaitBackoff() {
  if (!REXCVAR_GET(pd_sleep_in_waits)) return;
  thread_local int64_t wait_start = 0;
  thread_local int64_t last_poll = 0;
  thread_local uint64_t last_poll_cycles = 0;
  static const int64_t freq = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f.QuadPart;
  }();
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  const int64_t start = now.QuadPart;
  const bool timing = rex::diag::TimingLogOn();
  const uint64_t cycles = timing ? rex::diag::ThreadCycles() : 0;
  // Polls within one wait come microseconds apart; a gap over 2 ms means a new wait.
  if (now.QuadPart - last_poll > freq / 500) {
    wait_start = now.QuadPart;
    ++t_gpu_poll_waits;
  } else if (timing && last_poll && last_poll_cycles) {
    // The guest's own poll code between two calls is part of the wait too.
    t_gpu_poll_ticks += now.QuadPart - last_poll;
    t_gpu_poll_cycles += cycles - last_poll_cycles;
  }
  if (now.QuadPart - wait_start < freq / 2000) {
    SwitchToThread();
  } else {
    SleepHalfMillisecond();
  }
  QueryPerformanceCounter(&now);
  last_poll = now.QuadPart;
  last_poll_cycles = 0;
  if (timing) {
    last_poll_cycles = rex::diag::ThreadCycles();
    t_gpu_poll_ticks += now.QuadPart - start;
    t_gpu_poll_cycles += last_poll_cycles - cycles;
  }
}

// Game clock (HANDOVER 4aj). The port's osGetCount (perfect_dark_recomp.12.cpp
// sub_8224FB60, called once at the start of every frame) turns the time since
// the previous frame into N64 counter units, but never less than one frame
// (781250 units) - so the frame-wait loop that reads it can never spin forever.
// On the Xbox each frame starts on the vblank, so that floor never mattered. On a
// PC the main loop sometimes resumes a little early; each early start was still
// counted as a whole frame, the game clock ran ~2% fast (measured: 47.7 MHz where
// the N64 count is 46.875) and about once a second a frame advanced two steps
// (g_Vars diffframe60 = 2). Now an early call still advances one frame, but the
// difference is owed and taken off the next call. The debt is capped at one frame,
// so a game that really runs faster than the vblank (the network clock sync) is
// counted exactly as before. Network matches take their time from the network
// clock, not from here.
REXCVAR_DEFINE_BOOL(pd_smooth_game_clock, true, "PerfectDark",
                    "Keep the game's frame clock from running fast when a frame starts a "
                    "little early (removes a double step about once a second)");

int PdHighFpsRate();
bool PdSmoothGameClock() {
  // pd_high_fps needs the smoothed step: its floor is the one that changes.
  return REXCVAR_GET(pd_smooth_game_clock) || PdHighFpsRate() != 0;
}

// High frame rate (experimental, pd-fps-wt FPS-NOTES.md). The engine steps the game in
// 240ths of a second (g_Vars lvupdate240; the N64 ran at 4-16 of them a frame, the
// XBLA at a fixed 4), so it can step 2 a frame (120 fps) or 1 (240 fps). Three
// things held it to 60: the guest vblank (each Plume Swap waits for one), the floor
// of one 60 Hz frame in osGetCount below, and the frame timer's wait for a whole
// 60 Hz frame (mininc60, PdHookNetFrameWait). With pd_high_fps set the vblank runs
// at that rate (the SDK's guest_vblank_multiplier), the floor is one frame of that
// rate, and the frame timer goes on with diffframe60 = 0 when less than half a
// 60 Hz frame has passed (its 60 Hz counters then step on every second or fourth
// frame, on average exactly as before). Never in a network session: the match
// clock and the lockstep input are per 60 Hz frame and every PC must agree.
REXCVAR_DEFINE_INT32(pd_high_fps, 0, "PerfectDark",
                     "Experimental: frames a second for the game itself, 120, 180 or 240 (it "
                     "steps in 240ths of a second); 0 = the normal 60. Not in network play.")
    .range(0, 240);

namespace {
std::atomic<int> g_high_fps_rate{0};  // the rate in use now (0 = 60)
bool first_high_fps_frame = true;      // (game thread only)
}  // namespace

int PdHighFpsRate() { return g_high_fps_rate.load(std::memory_order_relaxed); }

// Every frame (from PdNoteGameFrame): the rate wanted now, and the guest vblank to match.
void PdHighFpsFrame(uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  int want = REXCVAR_GET(pd_high_fps);
  if (want != 120 && want != 180 && want != 240) want = 0;
  // (Only asked with a rate set: the session checks take netplay's lock, twice a frame otherwise.)
  const bool network = want != 0 && (base[0x82648BF8 + 0x731] != 0 || netplay::IsHostingSession() ||
                                     netplay::IsJoinedSession());
  if (network) want = 0;
  const int had = g_high_fps_rate.exchange(want, std::memory_order_relaxed);
  if (had == want && !first_high_fps_frame) return;
  // Also on the first frame: a multiplier saved in perfect_dark.toml by an earlier run
  // would otherwise run the 60 Hz game on a faster vblank (each frame a full step).
  {
    first_high_fps_frame = false;
    rex::cvar::SetFlagByName("guest_vblank_multiplier", std::to_string(want ? want / 60 : 1));
    REXLOG_INFO("[fps] game frame rate {} ({})", want ? want : 60,
                network ? "network session: 60" : want ? "pd_high_fps" : "normal");
  }
}

// The sound system's pool of parameter updates (512 at the audio init, at start-up):
// at a higher frame rate the game posts more of them between two audio frames, and at
// 240 fps it ran dry (the pop traps and the game hangs). Sized for the rate set at
// start-up, times two for headroom; 32 bytes each from the guest heap.
uint32_t PdAudioUpdatePool(uint32_t count) {
  const int rate = REXCVAR_GET(pd_high_fps);
  if (rate != 120 && rate != 180 && rate != 240) return count;
  const uint32_t bigger = count * uint32_t(rate / 60) * 2;
  REXLOG_INFO("[fps] sound update pool {} -> {} (pd_high_fps {})", count, bigger, rate);
  return bigger;
}

// Defection's intro script waits for its music in a loop with no yield: "music event
// queue empty? go on; tick the queue (configure_environment AIENVCMD_TICKMUSICQUEUE);
// again" (the N64 decomp's setupame.c func0422_intro; Rare's PAL final dropped the loop).
// When the intro track needs a music player that is still busy, each tick stops that
// player again (the play-event handler, sub_8223FE80) and returns "not yet". On the N64
// the audio thread preempted the loop. Here the game thread went round thousands of times
// a millisecond: the stop events filled the player's 512-entry event queue, the player's
// own STOP and tick events were dropped, and the game thread and the audio thread both
// spun for ever. That is the hang on Retry after Exit Game in Defection (every time, at
// any frame rate, in 0.9.2a too; the log fills with "tw/td trap hit (type 22)").
REXCVAR_DEFINE_BOOL(pd_music_loop_fix, true, "PerfectDark",
                    "Defection's intro waits for its music without flooding the music player's "
                    "event queue (the hang on Retry after Exit Game)");

// AIENVCMD_TICKMUSICQUEUE, before the tick: a tick that follows another within 100 ms
// (the loop going round) first sleeps 0.5 ms, so the audio thread runs in between, as it
// did on the N64. The first tick of a wait doesn't sleep. Game thread only. A wait still
// going after 1 s is logged each second (a hang would show here).
namespace {
std::atomic<uint32_t> g_music_restops_skipped{0};
}
void PdMusicQueueTickWait() {
  if (!REXCVAR_GET(pd_music_loop_fix)) return;
  using clock = std::chrono::steady_clock;
  static clock::time_point start{}, last{};
  static uint32_t sleeps = 0, waits = 0;
  static int64_t logged_s = 0;
  const clock::time_point now = clock::now();
  if (last != clock::time_point{} && now - last < std::chrono::milliseconds(100)) {
    if (sleeps++ == 0 && waits++ < 20)
      REXLOG_INFO("[music] the intro waits for a music player to stop (pd_music_loop_fix)");
    SleepHalfMillisecond();
    const int64_t s = std::chrono::duration_cast<std::chrono::seconds>(clock::now() - start).count();
    if (s >= 1 && s != logged_s) {
      logged_s = s;
      REXLOG_WARN("[music] the intro has waited {} s for a music player to stop ({} ticks, {} repeated stops skipped)",
                  s, sleeps + 1, g_music_restops_skipped.load());
    }
  } else {
    start = now;
    sleeps = 0;
    logged_s = 0;
    g_music_restops_skipped = 0;
  }
  last = clock::now();
}

// The play-event handler is about to stop a busy music player (sub_8224E270): true skips
// it while the player is already stopping (state 2 at +40; 0 stopped, 1 playing). The
// player's handler acts on a stop only while playing (sub_82270498, event 17), so this
// stop would do nothing but take a place in the player's event queue.
bool PdMusicSkipRestop(uint8_t* base, uint32_t seqp) {
  if (!REXCVAR_GET(pd_music_loop_fix) || seqp == 0) return false;
  const uint32_t state = _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + seqp + 40));
  if (state != 2) return false;
  ++g_music_restops_skipped;
  return true;
}

// Bloom (Settings > Graphics; issue #35). The milky full-screen glow over bright lights is the
// game's "overexposure" (N64 sky_render_overexposure, sub_8223AB58 here): the sun's and every
// lamp's glare add to the player's overexposure values (sky_set_overexposure, sub_8223AA70) and
// a nearly see-through rectangle over the whole view shows them, easing by 8 a frame - so it
// pulses as flares come and go behind walls. Off skips only that rectangle: the flare sprites
// stay, and the values are still kept and cleared as before. Night vision and the IR scanner
// keep it (their white-out in bright light is the gadget's own effect, bondview.c).
REXCVAR_DEFINE_BOOL(pd_bloom, true, "PerfectDark",
                    "The milky full-screen glow over bright lights and lens flares (the game's overexposure); "
                    "night vision and the IR scanner keep theirs when off");

// Before the overexposure rectangle is drawn (r11 = the current player): true skips it.
bool PdSkipOverexposure(uint8_t* base, uint32_t player) {
  if (REXCVAR_GET(pd_bloom) || player == 0) return false;
  auto load = [&](uint32_t a) { return _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + a)); };
  // USINGDEVICE: not dead (+224), devicesactive (+196) & ~devicesinhibit (+7292);
  // DEVICE_NIGHTVISION 0x1, DEVICE_IRSCANNER 0x8.
  const bool gadget = load(player + 224) == 0 && (load(player + 196) & ~load(player + 7292) & 0x9) != 0;
  return !gadget;
}

// Settings > Start-Up > Title Prompt (issue #40). The title film's "Press START To Play" is entry
// 13 of the game's footer-prompt table (0x82603AE8, 20-byte entries; text id 0x8C48, no button
// icon), drawn by the footer drawer sub_822BC248 through sub_822C0520 -> sub_822C0240, which
// passes the text renderer (sub_82236F38) a fixed white. Bottom Bar draws it in grey and moves it
// down into the middle of the film's lower black bar; Original leaves it over the picture; Off
// leaves it out (the footer drawer's call skipped; the user asked, 2026-12-20). A button still
// starts the game.
// The prompt slides up from y 242 to 178 over its first eight frames (the footer's 640x220
// space, 3.27 pixels a unit at 720p). Moved, it rests at 213: the lowest the text renderer
// allows (from 214 it draws the line 8 higher), where the whole line, the "y" of "Play"
// included, is centred on the bar and the capitals' middle is 2.5 pixels above the bar's at
// 720p (684.5 / 687; HANDOVER 4eq). There is no room below the bar to slide in from, so it is
// drawn 35 lower but never past 213: it simply appears in the bar.
// The grey: #737373 on screen, as asked. The game's text path darkens mid greys (0x73 itself
// showed as 101; white stays 255), so the colour given is 0x81, measured as 116 at the
// default colour settings.
REXCVAR_DEFINE_STRING(pd_title_prompt, "original", "PerfectDark",
                      "Title film's 'Press START To Play': original, bottom_bar (grey, centred in the bottom "
                      "black bar) or off (issue #40)");
// The version number in the corner of the title film (DrawTitleVersion).
REXCVAR_DEFINE_BOOL(pd_show_version, true, "PerfectDark",
                    "The version number in the bottom-left corner of the title film");
// Test aids: where the moved prompt rests (y in the footer's 640x220 space), and its colour.
REXCVAR_DEFINE_INT32(pd_title_prompt_y, 0, "PerfectDark",
                     "Test aid: the y the moved title prompt rests at (0 = built in)");
REXCVAR_DEFINE_INT32(pd_title_prompt_rgba, 0, "PerfectDark",
                     "Test aid: the moved title prompt's colour as 0xRRGGBBAA (0 = built in)");

constexpr int32_t kTitlePromptRestY = 178;         // where the game's prompt rests
constexpr int32_t kTitlePromptBarY = 213;          // the middle of the lower bar
constexpr uint32_t kTitlePromptGrey = 0x818181FFu;  // shows as #737373
static bool g_title_prompt_draw = false;            // set for the one sub_822C0240 call that follows

constexpr uint32_t kTitlePromptTid = 0x8C48;
// Before the footer drawer's `bl sub_822C0520` (r5 = the entry's text id): true skips the call.
bool PdTitlePromptHidden(uint32_t text_id) {
  return text_id == kTitlePromptTid && REXCVAR_GET(pd_title_prompt) == "off";
}

// Before the footer drawer's `bl sub_822C0520` (r5 = the entry's text id, r7 = its y).
uint32_t PdTitlePromptY(uint32_t text_id, uint32_t y) {
  g_title_prompt_draw = false;
  if (text_id != kTitlePromptTid) return y;
  if (REXCVAR_GET(pd_title_prompt) != "bottom_bar") return y;
  g_title_prompt_draw = true;
  const int32_t test_y = REXCVAR_GET(pd_title_prompt_y);
  const int32_t rest = test_y ? test_y : kTitlePromptBarY;
  return uint32_t(std::min(int32_t(y) + rest - kTitlePromptRestY, rest));
}

// Before sub_822C0240's `bl` to the text renderer (r9 = the colour, 0xRRGGBBAA).
uint32_t PdTitlePromptColour(uint32_t colour) {
  if (!g_title_prompt_draw) return colour;
  g_title_prompt_draw = false;
  const int32_t test = REXCVAR_GET(pd_title_prompt_rgba);
  return test ? uint32_t(test) : kTitlePromptGrey;
}

// Settings > Display Interface > Subtitles > Cutscene Position and Cutscene Colours (issue #39): cut-scene subtitles, hudmsg
// type 11 (the type table 0x825D94E8, 36-byte entries; entry 11 centred, "below the viewport").
// With cut-scene subtitles on, the game raises the film's picture to leave a tall black bar under
// it and hangs the subtitle from the bar's top edge: y 180 in the 640x220 HUD space (3.27 pixels
// a unit at 720p; the picture ends at 588 px), 17 units of height a line, up to two lines.
// Bottom Bar centres the lines in the bar (y to 220): measured at 720p, a line's letters run from
// 2.3 units below y (capitals) to 8.1 (descenders), and a second line comes 8 units lower, so the
// block's middle is y + 5.2 (+ 4 for two lines). y becomes 195 for one line, 191 for two: the
// middle at 655 / 654 px, the bar's at 654.5.
// Subtitle Colours: the palette (0x825D93A4, N64 g_HudmsgColours) is drawn at alpha 0xA0 and
// shows the grey (entry 6, CCCCCC) as #737373, the blue (9, 55AAFF, Joanna) as #255D96, the
// yellow (4, FFFF55) as #969625, the red (3, FF7777) as #963C3C and the green (0 and 5, 00FF00)
// as #009600. Matched draws the blue as #2F77BF, the yellow as #76761D, the red as #BE4C4C and
// the green as #008600, the reporter's values at the grey's brightness (red and green asked for
// on 2026-12-20; the text path's response measured with scen\opt\subs-cal-grey.txt). The blue is out of reach at alpha 0xA0, so both
// are drawn at full alpha (scaled by the subtitle's fade as before), with the colours measured to
// show those values (3F83C6, 82822D, C55B5B, 009100; the text path is not linear: 55AAFF at 0xA0, (53, 107,
// 160) in effect, shows as (37, 93, 150)). Other colours are left as they are.
// Hooked in the hudmsg drawing (sub_821A8F28) at 0x821A9168, where the message's y is in r4 and
// on the stack (r1 + 116), r30 is the text colour with its fade applied and r31 the message
// (XBLA layout: +28 x, +30 y, +32 width, +34 height, +36 text, +840 type).
REXCVAR_DEFINE_BOOL(pd_subtitle_bar, false, "PerfectDark",
                    "Cut-scene subtitles centred in the bottom black bar (issue #39)");
REXCVAR_DEFINE_BOOL(pd_subtitle_colours, false, "PerfectDark",
                    "Cut-scene subtitles: blue, yellow, red and green at the grey's brightness (issue #39)");
// Test aids: a y for every cut-scene subtitle, and a colour.
REXCVAR_DEFINE_INT32(pd_subtitle_y, 0, "PerfectDark", "Test aid: the y of cut-scene subtitles (0 = built in)");
REXCVAR_DEFINE_INT32(pd_subtitle_rgba, 0, "PerfectDark",
                     "Test aid: cut-scene subtitles' colour as 0xRRGGBBAA (0 = built in)");

void PdSubtitleDraw(uint8_t* base, uint32_t sp, uint32_t msg, uint32_t& y, uint32_t& colour) {
  constexpr uint32_t kCutsceneSubtitle = 11;
  constexpr int32_t kHudBottom = 220;  // the HUD space's height
  constexpr int32_t kLineHeight = 17;  // the message's height a line
  auto load32 = [&](uint32_t a) { return _byteswap_ulong(*reinterpret_cast<uint32_t*>(base + a)); };
  auto load16 = [&](uint32_t a) { return int32_t(_byteswap_ushort(*reinterpret_cast<uint16_t*>(base + a))); };
  if (load32(msg + 840) != kCutsceneSubtitle) return;

  const int32_t test_y = REXCVAR_GET(pd_subtitle_y);
  if (test_y || REXCVAR_GET(pd_subtitle_bar)) {
    const int32_t from = int32_t(y);
    const int32_t lines = std::clamp((load16(msg + 34) + kLineHeight / 2) / kLineHeight, 1, 2);
    int32_t to = test_y ? test_y : (from + kHudBottom) / 2 - 5 - 4 * (lines - 1);
    if (!test_y && (from >= kHudBottom || to < from)) to = from;  // not in a bar: left alone
    if (to != from) {
      y = uint32_t(to);
      *reinterpret_cast<uint32_t*>(base + sp + 116) = _byteswap_ulong(y);
      static bool logged[3] = {};  // once a run for one line, once for two
      if (!logged[lines]) {
        logged[lines] = true;
        REXLOG_INFO("[subtitle] cut-scene subtitle of {} line(s) moved into the bar: y {} -> {}", lines, from, to);
      }
    }
  }

  const int32_t test_c = REXCVAR_GET(pd_subtitle_rgba);
  if (test_c) {
    colour = uint32_t(test_c);
  } else if (REXCVAR_GET(pd_subtitle_colours)) {
    const uint32_t rgb = colour >> 8, alpha = colour & 0xFF;
    uint32_t matched = 0;
    if (rgb == 0x55AAFFu) matched = 0x3F83C6u;       // blue -> #2F77BF on screen
    else if (rgb == 0xFFFF55u) matched = 0x82822Du;  // yellow -> #76761D
    else if (rgb == 0xFF7777u) matched = 0xC55B5Bu;  // red -> #BE4C4C
    else if (rgb == 0x00FF00u) matched = 0x009100u;  // green -> #008600
    if (matched) colour = (matched << 8) | std::min<uint32_t>(255, alpha * 255 / 0xA0);
  }
}

// Settings > Display Interface > Crosshair (issue #43): Original / Square. A HUD unit (the 640x220 space the
// sight is drawn in) is 2 px across and 3.27 px down at 720p on a 16:9 picture, k = 640 / (220 x
// aspect) x-units per y-unit (1.64 at 16:9, 2.18 at Aspect Ratio 4:3). 4J doubled the N64's
// horizontal sizes for the 640-wide space, which leaves the sight about a fifth wider than tall
// on 16:9. Two parts of it are made square:
//  - the small cross, sub_821E8790 (the N64's sight_draw_target): eight thin rectangles around
//    the cross's position (x, y), each arm twice (a long faint one and a short one over it):
//      right x+4..x+13 / x+4..x+9, left x-12..x-3 / x-8..x-3 (rows y..y+1),
//      down y+2..y+7 / y+2..y+5, up y-6..y-1 / y-4..y-1 (columns x..x+1).
//    Its horizontal arms start 7 px from the middle against 4.9, reach 26 px against 21.3 and
//    are 3.3 px thick against 2. Square keeps the vertical arms and gives the horizontal ones
//    their gap, reach and thickness in pixels.
//  - the aiming box while aiming, sub_821E62A8 (the N64's sight_draw_aimer; r4 = x, r5 = y,
//    r6 = radius, 8 or 6 on a target): 16 rectangles, the four long lines towards the screen
//    edges, the box (x +-2 radius, y +-radius, so 66 x 56 px at 720p) and its corner marks.
//    Square scales its x positions near the box (within 2 radius + 1.5) around the middle by
//    k / 2, keeps the vertical lines one x-unit wide and thins the horizontal lines to match;
//    the long lines keep their outer ends.
// Both go through the HUD rectangle routine sub_8224FD20 (an N64 G_FILLRECT, 10.2 fixed point,
// always given whole units), hooked at its start: while they are drawn it writes their
// rectangles itself, at quarter-unit precision. A cross rectangle other than the expected one
// ends the cross's replacement and is drawn as the game asked. Other sights (zoom-range frame,
// Classic, Skedar, Maian) are left as they are.
REXCVAR_DEFINE_BOOL(pd_square_crosshair, false, "PerfectDark",
                    "The crosshair and the aiming box unstretched (as tall as wide; issue #43)");

namespace {
int g_cross_rect = -1;  // which of the cross's eight rectangles comes next (-1: not drawing it)
int32_t g_cross_x = 0, g_cross_y = 0;
int g_aim_rects = 0;  // the aiming box's rectangles still to come
int32_t g_aim_x = 0, g_aim_y = 0, g_aim_radius = 0;

// k: HUD x-units per y-unit, in pixels = the HUD space's width / (its height x the picture's
// shape). An ultrawide run's space is wider in the same proportion as its picture (840 units on
// 21:9, 1280 on 32:9; pd_ultrawide.h), so k there is 16:9's.
float PdHudUnitRatio() {
  const float aspect = pd::uw::Active() ? pd::uw::FrameAspect() : PdAspect43() ? 4.0f / 3.0f : 16.0f / 9.0f;
  return float(pd::uw::UnitsWidth()) / (220.0f * aspect);
}

void PdWriteHudRect(uint8_t* base, uint32_t gdl, float x1, float y1, float x2, float y2) {
  auto q = [](float v) { return uint32_t(std::clamp(std::lround(v * 4.0f), 0L, 4095L)); };
  // x as the rectangle commands hold it: quarter units, half units at 32:9 (pd_ultrawide.h).
  const float xs = float(pd::uw::RectXPerUnit());
  auto qx = [xs](float v) { return uint32_t(std::clamp(std::lround(v * xs), 0L, 4095L)); };
  const uint32_t w0 = 0xF6000000u | (qx(x2) << 12) | q(y2);
  const uint32_t w1 = (qx(x1) << 12) | q(y1);
  *reinterpret_cast<uint32_t*>(base + gdl) = _byteswap_ulong(w0);
  *reinterpret_cast<uint32_t*>(base + gdl + 4) = _byteswap_ulong(w1);
}

bool PdCrossRect(uint8_t* base, uint32_t gdl, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
  struct Rect {
    int32_t x1, y1, x2, y2;
  };
  static constexpr Rect kGame[8] = {{4, 0, 13, 1},  {4, 0, 9, 1},   {-12, 0, -3, 1}, {-8, 0, -3, 1},
                                    {0, 2, 1, 7},   {0, 2, 1, 5},   {0, -6, 1, -1},  {0, -4, 1, -1}};
  const int i = g_cross_rect;
  const Rect& want = kGame[i];
  if (x1 - g_cross_x != want.x1 || y1 - g_cross_y != want.y1 || x2 - g_cross_x != want.x2 ||
      y2 - g_cross_y != want.y2) {
    g_cross_rect = -1;
    return false;
  }
  g_cross_rect = i == 7 ? -1 : i + 1;
  if (i >= 4) return false;  // a vertical arm: as the game draws it
  const float k = PdHudUnitRatio();
  const float cx = float(g_cross_x) + 0.5f, cy = float(g_cross_y) + 0.5f;
  // Horizontal arm: the vertical arm's gap (1.5) and ends (4.5 short, 6.5 long), in x-units, as
  // thick as a vertical arm is wide (one x-unit: 1/k y-units), around the cross's middle.
  const float in = 1.5f * k, out = ((i & 1) ? 4.5f : 6.5f) * k;
  PdWriteHudRect(base, gdl, i < 2 ? cx + in : cx - out, cy - 0.5f / k, i < 2 ? cx + out : cx - in,
                 cy + 0.5f / k);
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("[crosshair] square cross drawn (k {:.3f})", k);
  }
  return true;
}

bool PdAimRect(uint8_t* base, uint32_t gdl, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
  --g_aim_rects;
  if (x2 <= x1 || y2 <= y1) return false;
  const float k = PdHudUnitRatio(), s = k / 2.0f;  // the box's x radius is twice its y radius
  const float cx = float(g_aim_x) + 0.5f, reach = 2.0f * float(g_aim_radius) + 1.5f;
  auto tx = [&](float x) { return std::fabs(x - cx) <= reach ? cx + (x - cx) * s : x; };
  float fx1, fx2, fy1 = float(y1), fy2 = float(y2);
  if (x2 - x1 == 1) {
    // A vertical line: one x-unit wide, its middle moved; its ends meet the thinned lines.
    const float c = tx(float(x1) + 0.5f);
    fx1 = c - 0.5f;
    fx2 = c + 0.5f;
    if (y2 - y1 > 1) {
      fy1 += 0.5f - 0.5f / k;
      fy2 -= 0.5f - 0.5f / k;
    }
  } else {
    fx1 = tx(float(x1) + 0.5f) - 0.5f;
    fx2 = tx(float(x2) - 0.5f) + 0.5f;
  }
  if (y2 - y1 == 1) {
    // A horizontal line: as thick as a vertical line is wide.
    fy1 = float(y1) + 0.5f - 0.5f / k;
    fy2 = float(y1) + 0.5f + 0.5f / k;
  }
  PdWriteHudRect(base, gdl, fx1, fy1, fx2, fy2);
  static bool logged = false;
  if (!logged && g_aim_rects == 0) {
    logged = true;
    REXLOG_INFO("[crosshair] square aiming box drawn (radius {}, k {:.3f})", g_aim_radius, k);
  }
  return true;
}
}  // namespace

// Before sub_821E8790's first call (r31 = the cross's x, r30 = its y, HUD units).
void PdCrosshairStart(int32_t x, int32_t y) {
  g_aim_rects = 0;  // (the box draws 16 on every path; drawn before the cross)
  g_cross_rect = REXCVAR_GET(pd_square_crosshair) ? 0 : -1;
  g_cross_x = x;
  g_cross_y = y;
}

// At the start of sub_821E62A8, the aiming box (r4 = x, r5 = y, r6 = radius).
void PdAimBoxStart(int32_t x, int32_t y, int32_t radius) {
  const bool on = REXCVAR_GET(pd_square_crosshair) && radius > 0 && radius < 40;
  g_aim_rects = on ? 16 : 0;
  g_aim_x = x;
  g_aim_y = y;
  g_aim_radius = radius;
}

// At the start of sub_8224FD20 (r3 = where the command goes, r4..r7 = x1, y1, x2, y2): true when
// the command was written here.
bool PdCrosshairRect(uint8_t* base, uint32_t gdl, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
  if (g_aim_rects > 0) return PdAimRect(base, gdl, x1, y1, x2, y2);
  if (g_cross_rect >= 0) return PdCrossRect(base, gdl, x1, y1, x2, y2);
  return false;
}

// Settings > Graphics > Colour & Effects > Shield Shimmer (issue #41): On / Off. A character with a shield (body
// armour, Jo Shield, Dr. Caroll in Extraction, Enemy Shields...) shows see-through boxes over a
// few body parts for 10 frames in every 301 it is drawn: chr_render_shield (sub_8210F610) counts
// the chr's cmcount (u16 at +392, as the N64's) up to 300 and back to 0, and draws the shield
// while it is under 10; the boxes' colour (shieldhit_render_component, sub_8210D198) is also
// see-through unless it is under 10. A bullet hit (CHRH2FLAG_SHIELDHIT, +402) draws the shield
// too. Off keeps the count at 10 or more (hook at loc_8210F678, after the count, r31 = the chr),
// so the shimmer never starts and a hit looks as it does outside the shimmer in the original.
// Nothing else reads the count (the set-up sub_821115D0 writes a random start).
REXCVAR_DEFINE_BOOL(pd_shield_shimmer, true, "PerfectDark",
                    "The shield's periodic shimmer on shielded characters (Off: only bullet hits show; issue #41)");

void PdShieldShimmerTick(uint8_t* base, uint32_t chr) {
  if (REXCVAR_GET(pd_shield_shimmer) || !chr) return;
  uint16_t* count = reinterpret_cast<uint16_t*>(base + chr + 392);
  if (_byteswap_ushort(*count) >= 10) return;
  *count = _byteswap_ushort(uint16_t(10));
  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("[shield] shimmer left out (chr {:08X})", chr);
  }
}

// Crouch Keys (issue #44; HANDOVER 4es): with Hold (default since 2026-12-20, the user's choice;
// was Toggle) or Toggle the keyboard's Crouch key is the half crouch and Full Crouch (Z) the full
// one; One Key keeps the 360's single key that
// steps through both. Controllers are unchanged. PerfectDarkApp::CrouchKeysTick, from a hook in
// the walking code (0x8210471C, just before the game reads the left stick's click).
REXCVAR_DEFINE_STRING(pd_crouch_keys, "hold", "PerfectDark",
                      "Keyboard crouch: hold (Crouch = half crouch, Full Crouch = full crouch, while "
                      "held), toggle (press again to stand) or one_key (Crouch steps through both, as "
                      "on the Xbox 360)");
REXCVAR_DEFINE_STRING(pd_key_full_crouch, "Z", "PerfectDark",
                      "The Full Crouch key(s), comma-separated (Settings > Keyboard & Mouse)");
void PdCrouchKeysTick(uint8_t* base) {
  PerfectDarkApp::CrouchKeysTick(base);
}

uint32_t PdOsCountStep(uint32_t real_step) {
  const int rate = PdHighFpsRate();
  // one frame of the N64 count (46.875 MHz): 781250 at 60 Hz
  const int64_t kFrame = rate ? 46875000 / rate : 781250;
  constexpr int64_t kMaxStep = 3125000;   // the game's own cap: four 60 Hz frames
  static int64_t debt = 0;                // counted ahead of real time
  int64_t step = int64_t(real_step) - debt;
  if (step < kFrame) {
    debt = std::min<int64_t>(kFrame - step, kFrame);
    step = kFrame;
  } else {
    debt = 0;
  }
  return uint32_t(std::min(step, kMaxStep));
}

// The game's timer object (sub_822B7700 seconds, sub_822B7750 milliseconds,
// sub_822B7790 microseconds; perfect_dark_recomp.16.cpp, HANDOVER 4ap) turns
// timebase ticks into time with the Xbox 360's rate built in: ticks * 1250 /
// 62347, 49.8776 ticks a microsecond. The guest timebase here runs at 50 MHz,
// so that time ran 0.245% fast. It is the network clock a match runs on
// (sub_82287538 via sub_822F6930), so in every network match the game stepped
// 0.25% fast with a double step every 6-7 s on every PC (measured in a
// two-PC match, 2026-10-25). Converting with the real guest tick rate makes it
// exact; nothing else in the game has the constant. Every PC in a match needs
// the same setting.
REXCVAR_DEFINE_BOOL(pd_exact_timer, true, "PerfectDark",
                    "Convert the game's own timer (the network match clock) with the real "
                    "guest tick rate instead of the Xbox 360's built-in 49.875 MHz");

uint64_t PdTimerMicroseconds(uint64_t ticks) {
  const uint64_t frequency = rex::chrono::Clock::guest_tick_frequency();
  if (!REXCVAR_GET(pd_exact_timer) || frequency == 0) {
    return ticks * 1250 / 62347;  // the game's own conversion
  }
  return ticks / frequency * 1000000 + ticks % frequency * 1000000 / frequency;
}

// The Xbox LIVE Arcade logo (DataFiles\XBLA\ArcadeWide.ptc / ArcadeNormal.ptc) is
// a loading screen: sub_82251360 (perfect_dark_recomp.12.cpp) fades it in, keeps
// drawing it until the game has loaded (byte 0x82652141), and sub_822511D8 fades
// it out. Skipping its three draws leaves that loop as it is - frames are still
// presented and loading is not touched - with nothing on screen (user, 2026-10-25;
// HANDOVER 4aq).
REXCVAR_DEFINE_BOOL(pd_skip_arcade_logo, true, "PerfectDark",
                    "Show a black screen instead of the Xbox LIVE Arcade logo while the game "
                    "loads");

bool PdSkipArcadeLogo() {
  return REXCVAR_GET(pd_skip_arcade_logo);
}

// Lock Sight (Advanced Control; the title update's option bit 0x100000, HANDOVER 4df).
// When not aiming, the main control function either moves the crosshair towards an
// auto-aim target (bgun_swivel to autoaimx / autoaimy; also the CMP150's follow lock-on,
// weapon 10 with its secondary function) or lets it swing with the turn speed and the
// gun's extra aim and drift back to the centre. The update, with the option on, always
// takes the first path: with no target autoaimx / autoaimy are 0, so the crosshair stays
// in the centre while turning. Re-created at 1.3 0x820F4BA0 (the CMP150 test's branch).
bool PdLockSightOn() {
  return REXCVAR_GET(pd_lock_sight);
}

// Secondary Fire Reset (Advanced Control, HANDOVER 4co): off keeps each weapon's
// chosen function where the game would set it back to the primary one.
bool PdKeepGunFunctions() {
  return !REXCVAR_GET(pd_secondary_fire_reset);
}

// Aim Sensitivity (Advanced Control; the title update's slider at player config +122,
// HANDOVER 4dd). The look speed while aiming (player +296 set) is scaled by a fixed
// 0.25, or 0.5 with the Farsight (weapon 22), in two places: the main control function
// (stored at player +336) and sub_820F1EA8. The update replaces that factor with
// sens / 255 * 0.12 + 0.2 (Farsight: * 0.2 + 0.4), sens 0-255, default 128 (0.260 /
// 0.500). Computed as the update does, in single precision (the reciprocal 1/255 and
// the constants are the update's floats). -1 keeps 1.3's fixed factor (returns false).
bool PdAimSensitivityFactor(uint32_t weapon, double* factor) {
  const int sens = REXCVAR_GET(pd_aim_sensitivity);
  if (sens < 0) return false;
  const bool farsight = weapon == 22;
  const float scale = 0.003921568859368563f;  // 1/255 as a float
  const float a = farsight ? 0.20000001788139343f : 0.11999998986721039f;
  const float b = farsight ? 0.4000000059604645f : 0.20000000298023224f;
  const float f8 = float(std::min(sens, 255)) * scale;
  *factor = double(float(double(f8) * double(a) + double(b)));  // fmadds: one rounding
  return true;
}

// Legacy's look input (Advanced Control, issue #30; HANDOVER 4dh). The stick swap
// (FilterGamepad) is only half of the title update's Legacy: its main control function
// also picks which of the controller slot's processed sticks drive the look (turn /
// pitch, and the crosshair while aiming), where 1.3 always takes the right stick's
// (slot +36 / +38). Slot n at 0x826540E0 + 68 n, filled by sub_8225D9F8 from the
// (swapped) raw state: s16 +36 right X, +38 right Y, +40 left X, +42 left Y. The update:
//   Legacy:            X +36, Y +38 - or Y +42 while aiming (the left stick aims, as the
//                      N64's one-stick styles did)
//   Legacy + Southpaw: X +40, Y +38 - or X +36, Y +42 while aiming
//   otherwise:         unchanged
// Aiming = the current player's +296. Called at 1.3 0x820F2C3C with the two values the
// game just stored at r1+296 (X) and r1+300 (Y); r23 is the controller.
void PdLegacyLook(uint8_t* base, uint32_t sp, uint32_t controller) {
  const bool legacy = REXCVAR_GET(pd_legacy_controls);
  if (!legacy || controller >= 4) return;
  const bool southpaw = REXCVAR_GET(pd_southpaw);
  const auto rd32 = [&](uint32_t a) { return _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + a)); };
  const auto rd16 = [&](uint32_t a) {
    return int16_t(_byteswap_ushort(*reinterpret_cast<const uint16_t*>(base + a)));
  };
  const auto wr32 = [&](uint32_t a, int32_t v) {
    *reinterpret_cast<uint32_t*>(base + a) = _byteswap_ulong(uint32_t(v));
  };
  constexpr uint32_t kPadSlots = 0x826540E0, kPadSlotSize = 68;
  constexpr uint32_t kGVars = 0x82648BF8, kCurrentPlayer = 1188, kPlayerAiming = 296;
  const uint32_t slot = kPadSlots + controller * kPadSlotSize;
  const uint32_t player = rd32(kGVars + kCurrentPlayer);
  const bool aiming = player >= 0x40000000 && player < 0xA0000000 && rd32(player + kPlayerAiming) != 0;
  if (aiming) {
    wr32(sp + 296, rd16(slot + 36));
    wr32(sp + 300, rd16(slot + 42));
  } else if (southpaw) {
    wr32(sp + 296, rd16(slot + 40));
    wr32(sp + 300, rd16(slot + 38));
  }
}

// The smoke pool (title update, HANDOVER / TU-NOTES "Smoke"): sub_82160E30 sizes it at
// each stage load, 30 or 60 smokes of 1612 bytes from the stage memory pool. Explosions
// that last as long as on the N64 (pd_n64_explosions) leave more smoke alive at once, so
// the update doubled it (60 / 120) with them; so does this, while they are on. Read at
// the next stage load.
uint32_t PdSmokePoolSize(uint32_t count) {
  return REXCVAR_GET(pd_n64_explosions) ? count * 2 : count;
}

// The blue "Xbox 360 Product Identification" screen is the N64 game's legal
// screen (titleTickLegal = sub_8224A3E8, perfect_dark_recomp.12.cpp): it moves
// on once the title timer passes 180 ticks of 60 Hz and the game has finished
// loading: about 3.2 s with the fade, which the user chose to keep (2026-10-25;
// HANDOVER 4aq). The setting is there to shorten it.
REXCVAR_DEFINE_INT32(pd_legal_screen_ticks, 180, "PerfectDark",
                     "How long the Product Identification screen at start-up stays up, in "
                     "60ths of a second (the game's own is 180)")
    .range(0, 600);

// Settings > Start-Up: the start-up screens, each can be left out (issue #38). The title
// sequence is a chain of title modes (mode 0x825EC20C, next 0x825EC210, delayed 0x825EC218;
// the tick sub_8224AED8, the mode switch in sub_8224AB38, drawing sub_8224A348). Seen on
// screen (HANDOVER 4eq): 0 the Product Identification screen ("Game Info"), 1 a controller
// check (an instant), 5 the Rare logo, 3 the Microsoft Game Studios logo, 4 the 4J Studios logo
// turning into the Perfect Dark logo, then 6, which loads the intro film (stage 48), or the
// Carrington Institute (38) once a button has been pressed. Title words at 0x82649828 + (the
// code's `lis -32155` = 0x8265): 0x8264982C the film word (set by the Rare logo's start-up,
// cleared by a button press; mode 6 plays the film while it is set), 0x82649830 "pressed",
// 0x82649834 "fast forward" (cleared as each mode starts), 0x8264983C the title timer.
REXCVAR_DEFINE_BOOL(pd_show_game_info, true, "PerfectDark",
                    "Start-up: the Xbox 360 Product Identification screen (off: black until loaded)");
REXCVAR_DEFINE_BOOL(pd_show_rare_logo, true, "PerfectDark", "Start-up: the Rare logo");
REXCVAR_DEFINE_BOOL(pd_show_mgs_logo, true, "PerfectDark", "Start-up: the Microsoft Game Studios logo");
REXCVAR_DEFINE_BOOL(pd_show_4j_logo, true, "PerfectDark",
                    "Start-up: the 4J Studios logo (off: straight to the finished Perfect Dark logo)");
REXCVAR_DEFINE_BOOL(pd_show_pd_logo, true, "PerfectDark", "Start-up: the Perfect Dark logo");
REXCVAR_DEFINE_BOOL(pd_show_intro_film, true, "PerfectDark",
                    "Start-up: the intro film with Press START (off: straight to the menus)");
// After Intro Film (issue #46): what follows the film when nobody presses a button. The film is
// the title demo (the N64's g_IsTitleDemo, the film word 0x8264982C: Defection's opening
// cut-scene, stage 48); when it ends the game returns to the title (stage 90) and applies the
// next mode the skip mode queued, 5, so the Rare logo, the other logos and the film come round
// again (seen, `scen\i46\film-end.txt`: every 84 s, the film word counting 1, 2, 3...). A press
// during the film queues the skip mode and clears the word (N64 lv.c), and the skip mode then
// loads the Carrington Institute: Main Menu takes that path when the film ends.
REXCVAR_DEFINE_BOOL(pd_intro_to_menu, false, "PerfectDark",
                    "Start-up: when the intro film ends with no button pressed, go to the main menu "
                    "(off: the logos and the film loop, as on the Xbox 360)");

// Game Info off: the screen still waits for the game to finish loading (the legal tick's
// other test), only not 180 ticks, and draws nothing.
int32_t PdLegalScreenTicks() {
  return REXCVAR_GET(pd_show_game_info) ? REXCVAR_GET(pd_legal_screen_ticks) : 0;
}
bool PdSkipLegalDraw() {
  return !REXCVAR_GET(pd_show_game_info);
}

// The Rare logo is not left out by its mode: its start-up sets the film word and its first
// tick starts the title music, which plays on under the other logos. Off, it is not drawn
// and each tick sets "fast forward", so it hands over to the next logo as soon as the music
// has started (the N64 title_tick_rare_logo: a few frames).
// With the Microsoft, 4J and Perfect Dark logos off too, no logo is left for the music to play
// under: it played only while the film (or the Institute) loaded, about half a second of the
// logo music before the film's own (the user, 2026-12-20). The tick starts it when the title
// timer (0x8264983C) is 0 (sub_8223EA80, track 107, after `bne cr6`; below 0 it counts up
// first): a timer of 1 at the tick's start leaves it out, and nothing else reads the timer in
// this mode before the hand-over.
bool PdSkipRareLogoDraw() {
  return !REXCVAR_GET(pd_show_rare_logo);
}
void PdRareLogoTick(uint8_t* base) {
  if (REXCVAR_GET(pd_show_rare_logo)) return;
  *reinterpret_cast<uint32_t*>(base + 0x82649834) = _byteswap_ulong(1u);
  if (REXCVAR_GET(pd_show_mgs_logo) || REXCVAR_GET(pd_show_4j_logo) || REXCVAR_GET(pd_show_pd_logo)) return;
  auto* timer = reinterpret_cast<uint32_t*>(base + 0x8264983C);
  if (*timer != 0) return;
  *timer = _byteswap_ulong(1u);
  REXLOG_INFO("[title] every logo left out: no title music before the film");
}

// Where the next title mode is applied (r11, 0x8224AD18): the Microsoft logo off passes to
// mode 4. 4J off with the Perfect Dark logo on starts mode 4 as a button press would ("pressed"),
// which its tick turns into the skip to the finished logo (N64 title_skip_to_pd_title); the
// film still follows, as only a real press clears the film word. Both off: mode 6. 4J on with
// the Perfect Dark logo off: a press restarts mode 4 with "pressed" set (the skip to the
// finished logo), which goes to mode 6 instead; without a press PdFourJLogoTick ends it.
uint32_t PdTitleNextMode(uint8_t* base, uint32_t mode) {
  const uint32_t asked = mode;
  // The film ended (the Rare logo next with the film word still set: at start-up the Rare
  // logo's own start-up sets it, after this point).
  auto* film = reinterpret_cast<uint32_t*>(base + 0x8264982C);
  if (mode == 5 && *film != 0 && REXCVAR_GET(pd_intro_to_menu)) {
    *film = 0;
    REXLOG_INFO("[title] intro film over: to the main menu (After Intro Film)");
    return 6;
  }
  if (mode == 3 && !REXCVAR_GET(pd_show_mgs_logo)) mode = 4;
  if (mode == 4 && REXCVAR_GET(pd_show_4j_logo) && !REXCVAR_GET(pd_show_pd_logo) &&
      _byteswap_ulong(*reinterpret_cast<uint32_t*>(base + 0x82649830)) != 0) {
    mode = 6;
  }
  if (mode == 4 && !REXCVAR_GET(pd_show_4j_logo)) {
    if (!REXCVAR_GET(pd_show_pd_logo)) {
      mode = 6;
    } else {
      *reinterpret_cast<uint32_t*>(base + 0x82649830) = _byteswap_ulong(1u);
      REXLOG_INFO("[title] 4J Studios logo left out: mode 4 starts as if a button was pressed");
    }
  }
  if (mode != asked) REXLOG_INFO("[title] start-up screen {} left out: mode {}", asked, mode);
  return mode;
}

// The start of the 4J / Perfect Dark logo's tick (sub_8224A528): with "pressed" set it skips to
// the finished logo once the title timer passes 60 (the byte 0x82649829 notes the skip is
// done). 4J off: the timer is put at 60 until then, so the skip comes on the first tick and
// the 4J logo is never seen.
// 4J on, Perfect Dark off: the 4J cube starts turning into the Perfect Dark mark at timer
// 327-333 (seen, `scen\opt\boot-4j-timer.txt`), so at 320 the mode ends the way it does when
// the logo is over: the flag 0x8264988C, which the logo's drawing (sub_82246E18) sets 60 ticks
// after the logo is complete (and the tick itself past timer 950 when the word 0x825D3570 is
// set; it was 0 in the tests). The tick then asks for mode 6: the film.
constexpr int32_t kFourJLogoEnd = 320;
void PdFourJLogoTick(uint8_t* base) {
  auto* words = base + 0x82649828;
  if (REXCVAR_GET(pd_show_4j_logo)) {
    if (REXCVAR_GET(pd_show_pd_logo)) return;
    const int32_t timer = int32_t(_byteswap_ulong(*reinterpret_cast<uint32_t*>(words + 0x14)));
    auto* time_up = reinterpret_cast<uint32_t*>(base + 0x8264988C);
    if (timer < kFourJLogoEnd || *time_up != 0) return;
    *time_up = _byteswap_ulong(1u);
    REXLOG_INFO("[title] Perfect Dark logo left out: mode 4 ends after the 4J logo (timer {})", timer);
    return;
  }
  if (!REXCVAR_GET(pd_show_pd_logo)) return;
  const bool pressed = _byteswap_ulong(*reinterpret_cast<uint32_t*>(words + 8)) != 0;
  if (!pressed || words[1] != 0) return;
  auto* timer = reinterpret_cast<uint32_t*>(words + 0x14);
  if (int32_t(_byteswap_ulong(*timer)) < 60) *timer = _byteswap_ulong(60u);
}

// In mode 6's start-up (sub_82249D40, r11 = the film word): 0 loads the Institute, not the film.
// The word itself is cleared too, as a button press clears it: a stage loaded while it is set
// counts as the attract demo and goes back to the title after 5 s (seen: the Institute and the
// title in turn every 5 s).
uint32_t PdTitleFilmCount(uint8_t* base, uint32_t count) {
  if (REXCVAR_GET(pd_show_intro_film)) return count;
  *reinterpret_cast<uint32_t*>(base + 0x8264982C) = 0;
  return 0;
}

// Multiplayer music (HANDOVER 4ar). Every PC picks the Combat Simulator track
// itself: mpChooseTrack (sub_821CE2D0, perfect_dark_recomp.8.cpp) rolls random()
// over its own soundtrack settings and never the track it just played, at the
// start of a match and whenever a track runs out (the music tick, sub_82240598
// in .12.cpp). The game does not send it, so in a network match each player
// heard something different (user, 2026-10-27). Now the host's pick rules:
//  - the host publishes the track slot it chose (netplay::SetHostValue; joined
//    PCs ask for it twice a second);
//  - a joined PC plays the host's pick from the last 10 s instead of its own.
//    At a match's start (both PCs pick as the stage starts, the host's arriving
//    a few hundred ms later) it waits up to 1.5 s for it;
//  - with track changes during the match (the music tick's switch, kMpMusicOn,
//    set by match setup sub_821D28A0; off in the network matches tested, which
//    keep one track all match), a new host pick that arrives after a joined
//    PC's own runs its track out (elapsed = length) so the game picks again,
//    and near the end of a track a joined PC holds it for up to 3 s while it
//    waits for the host's next pick (HANDOVER 4ar, 4bj).
// Both PCs need this build; a host without it never answers, and nothing changes.
REXCVAR_DEFINE_BOOL(pd_mp_music_sync, true, "PerfectDark",
                    "In a network match, play the host's multiplayer music track on every PC "
                    "instead of each PC picking its own");

namespace {
constexpr uint32_t kGVarsMpRunning = 0x82648BF8 + 1336;  // g_Vars normmplayerisrunning
constexpr uint32_t kMpMusicOn = 0x82642078;     // the music tick's MP track switch
constexpr uint32_t kTrackElapsed = 0x82644C38;  // 60ths of a second into the track
constexpr uint32_t kTrackLength = 0x825EA178;   // its length, 60ths
constexpr uint32_t kTrackSlot = 0x82641904;     // slot of the track playing (the last pick)
constexpr uint32_t kTrackTable = 0x825DD138;    // 6 bytes a slot: u16 music id << 9 | seconds
constexpr uint32_t kTrackSlots = 48;            // the soundtrack bitmask holds 48
constexpr auto kHostPickFresh = std::chrono::seconds(10);
constexpr auto kMostHold = std::chrono::seconds(3);

constexpr uint32_t kGVarsLevelFrames = 0x82648BF8 + 0x0C;  // g_Vars lvframenum
// At a match's start the game picks while both PCs start the stage together; the
// host's pick reaches a joined PC within a few hundred ms (it asks twice a second).
constexpr auto kStartWait = std::chrono::milliseconds(1500);
constexpr uint32_t kStartFrames = 600;  // "the start": the first 10 s of the stage

uint32_t mp_music_used_seq = 0;  // the host pick this PC last played
std::chrono::steady_clock::time_point mp_music_hold_since;

uint32_t GuestU32(const uint8_t* base, uint32_t address) {
  return _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + address));
}
void SetGuestU32(uint8_t* base, uint32_t address, uint32_t value) {
  *reinterpret_cast<uint32_t*>(base + address) = _byteswap_ulong(value);
}

// The host's pick, set within the last few seconds (used before or not).
bool RecentHostPick(rex::kernel::xam::netplay::HostValue* host) {
  if (!rex::kernel::xam::netplay::LatestHostValue(host)) return false;
  return host->value < kTrackSlots && std::chrono::steady_clock::now() - host->set_at < kHostPickFresh;
}

// A recent pick of the host's that this PC has not played yet.
bool NewHostPick(rex::kernel::xam::netplay::HostValue* host) {
  return RecentHostPick(host) && host->seq != mp_music_used_seq;
}
}  // namespace

void PdMpChooseTrack(PPCContext& ctx, uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  sub_821CE2D0(ctx, base);
  if (!REXCVAR_GET(pd_mp_music_sync)) return;
  const uint32_t own = GuestU32(base, kTrackSlot);
  if (netplay::IsHostingSession()) {
    netplay::SetHostValue(own);
    REXLOG_INFO("[mp_music] host: track slot {} (music {})", own, ctx.r3.u32);
    return;
  }
  if (!netplay::IsJoinedSession()) return;
  netplay::HostValue host;
  bool found = RecentHostPick(&host);
  if (!found && GuestU32(base, kGVarsLevelFrames) < kStartFrames) {
    // The match is starting: the host is picking now too; its pick is on the way.
    const auto until = std::chrono::steady_clock::now() + kStartWait;
    while (!found && std::chrono::steady_clock::now() < until) {
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
      found = RecentHostPick(&host);
    }
  }
  if (!found) {
    REXLOG_INFO("[mp_music] own pick, slot {}, until the host's arrives", own);
    return;
  }
  mp_music_used_seq = host.seq;
  const uint32_t slot = host.value;
  const uint32_t entry = uint32_t(_byteswap_ushort(
      *reinterpret_cast<const uint16_t*>(base + kTrackTable + slot * 6)));
  ctx.r3.u64 = entry >> 9;
  SetGuestU32(base, kTrackLength, (entry & 0x1FF) * 60);
  SetGuestU32(base, kTrackSlot, slot);
  REXLOG_INFO("[mp_music] host's pick #{}: track slot {} (music {}; own pick was {})", host.seq,
              slot, entry >> 9, own);
}

// Each frame on a joined PC (from PdNoteGameFrame).
void PdMpMusicFrame(uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  if (!REXCVAR_GET(pd_mp_music_sync) || !netplay::IsJoinedSession()) return;
  netplay::HostValue host;
  const bool new_pick = NewHostPick(&host);  // also keeps the polling going in the lobby
  if (!GuestU32(base, kGVarsMpRunning) || !GuestU32(base, kMpMusicOn)) return;
  const uint32_t length = GuestU32(base, kTrackLength);
  const uint32_t elapsed = GuestU32(base, kTrackElapsed);
  const auto now = std::chrono::steady_clock::now();
  if (new_pick) {
    if (GuestU32(base, kTrackSlot) == host.value) {
      mp_music_used_seq = host.seq;  // already playing it
    } else if (int32_t(elapsed) <= int32_t(length)) {
      SetGuestU32(base, kTrackElapsed, length);  // the next music tick changes track
    }
    mp_music_hold_since = {};
    return;
  }
  // Close to the end with no new pick from the host yet: wait for it.
  if (length > 8 && int32_t(elapsed) >= int32_t(length) - 8 && int32_t(elapsed) <= int32_t(length)) {
    if (mp_music_hold_since == std::chrono::steady_clock::time_point{}) mp_music_hold_since = now;
    if (now - mp_music_hold_since < kMostHold) {
      SetGuestU32(base, kTrackElapsed, length - 8);
    }
  } else if (int32_t(elapsed) < int32_t(length) - 8) {
    mp_music_hold_since = {};
  }
}

// Game steps in the stutter log (vblank_timing_log, HANDOVER 4al). Called at the
// start of every frame, where g_Vars diffframe60 still holds the step count of
// the frame that just ended. A frame that took under 20 ms but stepped the game
// twice or more is a double step: the game jumps ahead on screen, which is what
// the 4aj clock fault looked like. Every 10 s one line also gives game time
// against real time (100% = the game runs at its own speed).
// ---- Frame script (pd-fps-wt FPS-NOTES.md: the same-state checks) --------------------------
// Test pipe verbs farm / fin / fpeek: inputs and state snapshots at exact game frames, counted from
// the first frame the player has control after `farm`, run here at each frame's start on the game
// thread. Two runs with the same seed and script then see the same inputs on the same frames, so
// their snapshots can be compared exactly (frame smoothing Off / 2x / 4x).
namespace {
struct FsInput { int64_t at, frames; int16_t lx, ly, rx, ry; uint16_t buttons; };
struct FsPeek { int64_t at; std::string tag; };
struct FrameScript {
  std::mutex m;
  bool armed = false;
  int64_t mark = -1;
  bool next_stage = false;   // farm next: the mark is the first frame of the next stage
  uint32_t armed_stage = 0;
  bool reseeded = false;
  std::vector<FsInput> in;
  std::vector<FsPeek> peeks;
} g_fs;
std::atomic<bool> g_fs_on{false};

uint32_t Be32(const uint8_t* base, uint32_t a) { return _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + a)); }
float BeF(const uint8_t* base, uint32_t a) {
  const uint32_t v = Be32(base, a);
  float f;
  std::memcpy(&f, &v, 4);
  return f;
}
bool GuestPtr(uint32_t p) { return p >= 0x40000000 && p < 0xA0000000; }

void FrameScriptSnapshot(uint8_t* base, const std::string& tag, int64_t rel) {
  constexpr uint32_t kG = 0x82648BF8;
  const uint32_t player = Be32(base, kG + 0x64);
  std::string s = fmt::format("[fstate] {} rel {} lvframe240 {} lvframe60 {} rng {:08X}{:08X} {:08X}{:08X}", tag, rel,
                              int32_t(Be32(base, kG + 0x30)), int32_t(Be32(base, kG + 0x08)), Be32(base, 0x825F4050),
                              Be32(base, 0x825F4054), Be32(base, 0x825F4058), Be32(base, 0x825F405C));
  uint64_t props_hash = 1469598103934665603ull;
  uint32_t props = 0;
  if (GuestPtr(player)) {
    const uint32_t prop = Be32(base, player + 0xBC);
    if (GuestPtr(prop))
      s += fmt::format(" pos {:.4f} {:.4f} {:.4f}", BeF(base, prop + 8), BeF(base, prop + 12), BeF(base, prop + 16));
    s += fmt::format(" theta {:.4f} verta {:.4f} health {:08X} {:08X}", BeF(base, player + 0x14C), BeF(base, player + 0x15C),
                     Be32(base, player + 0xDC), Be32(base, player + 0xE4));
    // Every active prop (guards, objects, doors, the player): its type and place, hashed. g_Vars'
    // activeprops list (the N64's +0x33C; the XBLA's g_Vars is laid out differently there): found once
    // as the first word of g_Vars from +0x300 whose prop list (next at +0x20) reaches the player's prop.
    static int list_off = -1;
    auto reaches = [&](uint32_t head) {
      int n = 0;
      for (uint32_t q = head; GuestPtr(q) && n < 4000; q = Be32(base, q + 0x20), ++n)
        if (q == prop) return true;
      return false;
    };
    if (list_off < 0 && GuestPtr(prop))
      for (int off = 0x300; off < 0x1000 && list_off < 0; off += 4)
        if (GuestPtr(Be32(base, kG + off)) && reaches(Be32(base, kG + off))) {
          list_off = off;
          REXLOG_INFO("[fstate] active prop list at g_Vars+0x{:X}", off);
        }
    uint32_t p = list_off >= 0 ? Be32(base, kG + list_off) : 0;
    bool has_player = false;
    for (int guard = 0; GuestPtr(p) && guard < 4000; ++guard, p = Be32(base, p + 0x20)) {
      if (p == prop) has_player = true;
      const uint8_t* b = base + p;
      for (int i = 0; i < 13; ++i) props_hash = (props_hash ^ b[i == 0 ? 0 : 7 + i]) * 1099511628211ull;  // type, pos
      ++props;
    }
    if (!has_player) { props = 0; props_hash = 0; }
  }
  s += fmt::format(" props {} hash {:016X}", props, props_hash);
  REXLOG_INFO("{}", s);
}

void FrameScriptFrame(uint8_t* base) {
  if (!g_fs_on.load(std::memory_order_relaxed)) return;
  std::lock_guard<std::mutex> lock(g_fs.m);
  const int64_t frame = int32_t(Be32(base, 0x82648BF8 + 0x0C));  // lvframenum
  // The player has control and no cutscene is playing (the intro skipped): the mark. The random
  // seeds are set again there (pd_test_rng_seed), as the intro draws a number of them that
  // depends on when it was skipped.
  const bool control = base[0x82656740] != 0 && Be32(base, 0x82648BF8 + 1788) == 0;
  if (g_fs.armed && g_fs.mark < 0 && g_fs.next_stage && Be32(base, 0x826492E0) != g_fs.armed_stage) {
    g_fs.mark = frame;  // (the stage's first frame: an intro skipped by the script lands on the same frame)
    g_fs.armed = false;
    REXLOG_INFO("[fstate] mark at stage {}'s game frame {}", Be32(base, 0x826492E0), frame);
  }
  if (g_fs.mark >= 0 && !g_fs.reseeded && control) {  // the random seeds again once the player has control
    g_fs.reseeded = true;
    const int seed = std::atoi(rex::cvar::GetFlagByName("pd_test_rng_seed").c_str());
    if (seed) {
      const uint64_t be = _byteswap_uint64(uint64_t(uint32_t(seed)) + 1);
      std::memcpy(base + 0x825F4050u, &be, 8);
      std::memcpy(base + 0x825F4058u, &be, 8);
    }
    REXLOG_INFO("[fstate] control at frame {} of the script{}", frame - g_fs.mark, seed ? ", random seeds reset" : "");
  }
  if (g_fs.armed && g_fs.mark < 0 && !g_fs.next_stage && control) {
    g_fs.mark = frame;
    g_fs.armed = false;
    g_fs.reseeded = true;
    const int seed = std::atoi(rex::cvar::GetFlagByName("pd_test_rng_seed").c_str());
    if (seed) {
      const uint64_t be = _byteswap_uint64(uint64_t(uint32_t(seed)) + 1);
      std::memcpy(base + 0x825F4050u, &be, 8);
      std::memcpy(base + 0x825F4058u, &be, 8);
    }
    REXLOG_INFO("[fstate] mark at game frame {}{}", frame, seed ? ", random seeds reset" : "");
  }
  if (g_fs.mark < 0) return;
  const int64_t rel = frame - g_fs.mark;
  const FsInput* cur = nullptr;
  for (const FsInput& in : g_fs.in)
    if (rel >= in.at && rel < in.at + in.frames) cur = &in;
  if (cur) pd::TestInputDriver::SetFrameInput(true, cur->lx, cur->ly, cur->rx, cur->ry, cur->buttons);
  else pd::TestInputDriver::SetFrameInput(true);  // (nothing held: centred sticks, no buttons)
  for (const FsPeek& p : g_fs.peeks)
    if (p.at == rel) FrameScriptSnapshot(base, p.tag, rel);
}
}  // namespace

void PdFrameScriptArm(bool next_stage, uint32_t stage_now) {
  std::lock_guard<std::mutex> lock(g_fs.m);
  g_fs.armed = true;
  g_fs.next_stage = next_stage;
  g_fs.armed_stage = stage_now;
  g_fs.reseeded = false;
  g_fs.mark = -1;
  g_fs.in.clear();
  g_fs.peeks.clear();
  g_fs_on = true;
}
void PdFrameScriptInput(int64_t at, int64_t frames, int16_t lx, int16_t ly, int16_t rx, int16_t ry, uint16_t buttons) {
  std::lock_guard<std::mutex> lock(g_fs.m);
  g_fs.in.push_back({at, frames, lx, ly, rx, ry, buttons});
}
void PdFrameScriptPeek(int64_t at, const std::string& tag) {
  std::lock_guard<std::mutex> lock(g_fs.m);
  g_fs.peeks.push_back({at, tag});
}
void PdFrameScriptEnd() {
  std::lock_guard<std::mutex> lock(g_fs.m);
  g_fs_on = false;
  g_fs.mark = -1;
  pd::TestInputDriver::SetFrameInput(false);
}

void PdNoteGameFrame(uint8_t* base) {
  PdHighFpsFrame(base);
  FrameScriptFrame(base);
  PdMpMusicFrame(base);
  PerfectDarkApp::NoteGameStage(
      _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + 0x826492E0)),   // stage
      _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + 0x82648BF8 + 0x0C)),  // level frames
      *(base + 0x82656740),  // the player has control
      _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + 0x82648BF8 + 1228)));  // tick mode
  if (!rex::diag::TimingLogOn()) return;
  constexpr uint32_t kGVars = 0x82648BF8;
  static const int64_t freq = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return f.QuadPart;
  }();
  static int64_t window_start = 0, last_frame = 0;
  static uint64_t frames = 0, steps = 0, doubles = 0, long_frames = 0, network_frames = 0;
  static uint32_t most = 0;
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  const uint32_t step = _byteswap_ulong(*reinterpret_cast<const uint32_t*>(base + kGVars));
  const bool network_clock = base[kGVars + 0x731] != 0;
  if (last_frame && now.QuadPart - last_frame < freq) {
    const double ms = double(now.QuadPart - last_frame) * 1000.0 / double(freq);
    ++frames;
    steps += step;
    most = std::max(most, step);
    if (step >= 2) ++(ms < 20.0 ? doubles : long_frames);
    if (network_clock) ++network_frames;
  }
  last_frame = now.QuadPart;
  // The game thread's own split over the window (issue #1): how much of each
  // frame it spent in the GPU-completion poll, and how much it was on a CPU.
  static uint64_t window_tsc = 0, window_cycles = 0;
  if (!window_start) {
    window_start = now.QuadPart;
    window_tsc = rex::diag::TscNow();
    window_cycles = rex::diag::ThreadCycles();
    t_gpu_poll_ticks = 0;
    t_gpu_poll_cycles = 0;
    t_gpu_poll_waits = 0;
  }
  if (now.QuadPart - window_start >= 10 * freq) {
    const double seconds = double(now.QuadPart - window_start) / double(freq);
    REXLOG_INFO("[timing] game steps: {} frames, game time {:.2f}% of real time, {} double "
                "steps (2+ steps in a frame under 20 ms), {} long frames with 2+ steps, most {} "
                "in one frame{}",
                frames, double(steps) / (seconds * 60.0) * 100.0, doubles, long_frames, most,
                network_frames ? fmt::format(", network clock for {} frames", network_frames)
                               : std::string());
    const uint64_t tsc = rex::diag::TscNow();
    const uint64_t cycles = rex::diag::ThreadCycles();
    if (frames && tsc > window_tsc) {
      const double wall_ms = seconds * 1000.0;
      const double tsc_per_ms = double(tsc - window_tsc) / wall_ms;
      const double n = double(frames);
      const double poll_ms = double(t_gpu_poll_ticks) * 1000.0 / double(freq);
      const double cpu_ms = double(cycles - window_cycles) / tsc_per_ms;
      const double poll_cpu_ms = double(t_gpu_poll_cycles) / tsc_per_ms;
      REXLOG_INFO("[timing] game thread per frame: {:.2f} ms = waiting for the GPU {:.2f} ms (on a "
                  "CPU {:.2f} ms, {:.1f} waits a frame), the rest {:.2f} ms (on a CPU {:.2f} ms)",
                  wall_ms / n, poll_ms / n, poll_cpu_ms / n, double(t_gpu_poll_waits) / n,
                  (wall_ms - poll_ms) / n, (cpu_ms - poll_cpu_ms) / n);
    }
    window_tsc = tsc;
    window_cycles = cycles;
    t_gpu_poll_ticks = 0;
    t_gpu_poll_cycles = 0;
    t_gpu_poll_waits = 0;
    window_start = now.QuadPart;
    frames = steps = doubles = long_frames = network_frames = 0;
    most = 0;
  }
}

bool PdIdleSleep() {
  if (!REXCVAR_GET(pd_sleep_in_waits)) return false;
  SleepHalfMillisecond();
  return true;
}

// A network match's frame wait (sub_8214D6C8, the loop at 0x8214D8A8 that reads the
// match clock until the next frame is due), each time it is about to go round again.
// Under Xenos the game thread has spent the frame waiting for the GPU before it gets
// here, so the loop seldom turns; with gpu_native nothing else waits and it spun
// through most of every frame (a native host: 16.6 ms on a CPU per 16.7 ms frame,
// 2026-11-03). Yield for the first 0.5 ms of a wait, then sleep in 0.5 ms steps.
// Time slept or yielded in that wait, for Plume's Frame Smoothing budget (pd_native_gpu.cpp
// interp_hold): in a match the game thread's spare time is spent here, not in the Swap's
// vblank wait, and it must not count as the game thread's work.
static std::atomic<int64_t> g_net_frame_wait_ticks{0};
static const int64_t g_qpc_freq = [] {
  LARGE_INTEGER f;
  QueryPerformanceFrequency(&f);
  return f.QuadPart;
}();
double PdNetFrameWaitTakeMs() {
  return double(g_net_frame_wait_ticks.exchange(0, std::memory_order_relaxed)) * 1000.0 / double(g_qpc_freq);
}

void PdNetFrameWaitBackoff() {
  if (!REXCVAR_GET(pd_sleep_in_waits)) return;
  thread_local int64_t wait_start = 0;
  thread_local int64_t last_poll = 0;
  const int64_t freq = g_qpc_freq;
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  if (now.QuadPart - last_poll > freq / 500) wait_start = now.QuadPart;  // a new wait
  const int64_t before = now.QuadPart;
  if (now.QuadPart - wait_start < freq / 2000) {
    SwitchToThread();
  } else {
    SleepHalfMillisecond();
  }
  QueryPerformanceCounter(&now);
  g_net_frame_wait_ticks.fetch_add(now.QuadPart - before, std::memory_order_relaxed);
  last_poll = now.QuadPart;
}

// Menu rows the game skips (greyed out or hidden): called from the dialog tick in
// generated/default (perfect_dark_recomp.8.cpp sub_821C7198). See
// PerfectDarkApp::MenuItemSkipped.
bool PdMenuSkipScanWanted(uint32_t dialog) {
  return PerfectDarkApp::MenuSkipScanWanted(dialog);
}

void PdMenuSkipNote(uint32_t item, uint32_t skipped) {
  PerfectDarkApp::MenuSkipNote(item, skipped != 0);
}

// Mouse look in networked matches: called from the game's input code in
// generated/default (perfect_dark_recomp.15.cpp sub_82294F00, .13.cpp
// sub_8225D9F8, .6.cpp sub_82187900). See PerfectDarkApp::NetLookSend.
void PdNetLookSend(uint32_t input, uint32_t frame) {
  PerfectDarkApp::NetLookSend(input, frame);
}

void PdNetLookReceive(uint32_t record, uint32_t input) {
  PerfectDarkApp::NetLookReceive(record, input);
}

void PdNetLookApply(uint32_t pad) {
  PerfectDarkApp::NetLookApply(pad);
}

uint32_t PdNetLocalInput(uint32_t input) {
  return PerfectDarkApp::NetLocalInput(input);
}

REX_DEFINE_APP(perfect_dark, PerfectDarkApp::Create)
