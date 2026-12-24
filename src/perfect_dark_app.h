// perfect_dark - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once


#if defined(_WIN32)
#include <windows.h>
#include <xinput.h>

#include <dbghelp.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <intrin.h>
#include <wincodec.h>
#include <shellapi.h>
#include <shobjidl.h>
#pragma comment(lib, "windowscodecs.lib")
#else
#include "pd_platform_posix.h"
#include "pd_linux_shell.h"  // file pickers, opening folders, restarting, message boxes
#include "pd_image_posix.h"  // screenshots' PNG
#include <SDL3/SDL.h>
#include <sys/mman.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <random>
#include <cfloat>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <deque>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <vector>

#include <fmt/format.h>

#include <imgui.h>

// xinput.h #defines XINPUT_DEVTYPE_GAMEPAD/KEYBOARD, which collide with the
// enum of the same names in rex/input/input.h. Drop the macros before
// pulling in any rex input header.
#undef XINPUT_DEVTYPE_GAMEPAD
#undef XINPUT_DEVTYPE_KEYBOARD
#include <rex/input/mnk/mnk_input_driver.h>
#include "pd_test_input.h"  // native-renderer branch: test pipe input
#include "pd_native_vk_out.h"  // Graphics API: pd::native_vk::VulkanUsable
#include "pd_update.h"         // Check for Updates
#include "pd_paths.h"          // the saves folder (userdata-location.txt)
#include "pd_n64_textures.h"   // N64 textures from the player's N64 ROM
#include "pd_texture_packs.h"  // texture packs (Settings > Graphics > Texture Packs)
#include "pd_texture_dump.h"   // Dump Game Textures (same page, Texture Tools)
#include "pd_ultrawide.h"       // ultrawide 21:9 / 32:9 (issue #47)
#include "pd_pack_download.h"  // Download Texture Packs (pinned, HANDOVER 4ec)
#include "pd_assets_import.h"  // importing the N64 ROM and texture packs
#include <rex/input/sdl/sdl_input_driver.h>
#include <rex/cvar.h>
#include <rex/diag_timing.h>
#include <rex/graphics/graphics_system.h>
#include <rex/kernel/xam/netplay.h>
#include <rex/system/kernel_state.h>
#include <rex/ui/keybinds.h>
#include <rex/ui/window_listener.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <vector>

// Developer diagnostics: the F1/F2/F5/F6/F8/F10-F12 hotkeys, the menu memory
// probe and the look-timing log. Off by default so a player pressing F-keys
// cannot trigger memory scans or image dumps. Defined in main.cpp.
REXCVAR_DECLARE(bool, pd_dev_hotkeys);
// A crash writes a [crash] line and a small dump into logs\ (main.cpp).
void PdInstallCrashReport();
// Keeps the game on a hybrid CPU's performance cores (main.cpp, HANDOVER 4ba).
void PdPreferPerformanceCores();
// The game's frame rate in use now with pd_high_fps, 0 = the normal 60 (main.cpp).
int PdHighFpsRate();
// This run's picture is 4:3: Aspect Ratio 4:3, live; never in an ultrawide run (main.cpp).
bool PdAspect43();
// Frame script for the same-state checks (main.cpp; test pipe farm / fin / fpeek / fend).
void PdFrameScriptArm(bool next_stage, uint32_t stage_now);
void PdFrameScriptInput(int64_t at, int64_t frames, int16_t lx, int16_t ly, int16_t rx, int16_t ry, uint16_t buttons);
void PdFrameScriptPeek(int64_t at, const std::string& tag);
void PdFrameScriptEnd();
REXCVAR_DECLARE(bool, pd_story_complete);
REXCVAR_DECLARE(bool, pd_frame_stats);
REXCVAR_DECLARE(bool, pd_trace_stick_look);
REXCVAR_DECLARE(bool, pd_test_camspy_mouse);
REXCVAR_DECLARE(bool, pd_keyboard_prompts);
REXCVAR_DECLARE(bool, pd_menu_mouse);
REXCVAR_DECLARE(bool, pd_show_version);
REXCVAR_DECLARE(int32_t, pd_mp_facing_delay_ms);
REXCVAR_DECLARE(int32_t, pd_deadzone_right);
REXCVAR_DECLARE(bool, pd_zoom_look_scale);
REXCVAR_DECLARE(int32_t, pd_deadzone_left);
REXCVAR_DECLARE(int32_t, pd_stick_response_right);
REXCVAR_DECLARE(int32_t, pd_stick_response_left);
REXCVAR_DECLARE(bool, pd_n64_textures_pad);
REXCVAR_DECLARE(bool, pd_southpaw);
REXCVAR_DECLARE(int32_t, pd_aim_sensitivity);
REXCVAR_DECLARE(bool, pd_legacy_controls);
REXCVAR_DECLARE(bool, pd_swap_triggers);
REXCVAR_DECLARE(bool, pd_secondary_fire_reset);
REXCVAR_DECLARE(bool, pd_n64_explosions);
REXCVAR_DECLARE(double, pd_shine);
REXCVAR_DECLARE(bool, pd_view_bob);
REXCVAR_DECLARE(bool, pd_light_capture);
REXCVAR_DECLARE(bool, pd_bodies_stay);
// pd_dabs.cpp: Bodies Stay and Start Armed (DABS-NOTES.md)
bool PdStartArmedMenuGet();
void PdStartArmedMenuSet(bool on);
void PdDabsRequestKills(int count, int mode);
void PdDabsTestScratch(uint32_t address);
void PdDabsLogChrs(const char* tag);
void PdDabsLookAt(const std::string& which, float extra_deg, bool mirror);
#include <rex/logging/api.h>
#include <rex/logging/macros.h>
#include <rex/rex_app.h>

#include "version.h"

#include <rex/system/function_dispatcher.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/window.h>
#include <rex/ui/window_sdl.h>

class PerfectDarkApp;

namespace pd {
uint64_t NativeFramesShown();  // pd_native_gpu.cpp: frames shown by Plume
uint64_t NativePicturesShown();   // ... and the different pictures (Show FPS; Frame Rate above 60)
double NativeDisplayRefreshHz();  // the game's screen's refresh rate (Frame Rate row)
}

// TEMP_MENU_SCAN: a self-contained, in-process guest-memory write-watch,
// triggered by F8 (arm) / F6 (disarm + report) - see PerfectDarkInputTracker.
// The problem this solves: the game's menu backdrop and UI chrome (spinning
// loading icon, row-highlight glow) animate constantly, so a before/after
// memory *diff* is swamped by irrelevant noise no matter how the window is
// narrowed (tried: full range, narrowed to the UI heap, paused mid-mission -
// see HANDOVER.md). A write-watch sidesteps this entirely: instead of asking
// "what changed", it asks "what code writes to *this exact address*",
// which is unaffected by how much unrelated memory is also changing.
//
// Implementation: this is a software watchpoint built the same way
// debuggers build one without hardware breakpoint registers - mark the
// containing page PAGE_READONLY (reads still succeed silently; only writes
// fault), catch the resulting SEH access violation via a vectored exception
// handler, resolve the faulting instruction's address to a symbol with
// DbgHelp (dbghelp.lib is already linked; ReXGlue names recompiled guest
// functions "sub_<guest address>", so the resolved symbol *is* the guest
// PowerPC function responsible - no manual disassembly needed), then
// single-step the one faulting instruction (page temporarily restored
// read-write, trap flag set) and re-arm PAGE_READONLY on the subsequent
// single-step trap. Repeats for every write for as long as it's armed.
namespace pd_watch {

#if defined(_WIN32)
struct WatchState {
  std::mutex mutex;
  std::unordered_map<uintptr_t, DWORD> old_protect_by_page;
  std::unordered_map<DWORD, uintptr_t> single_step_page_by_thread;
  std::vector<uint32_t> watched_guest_addrs;
  uint8_t* virtual_membase = nullptr;
  bool veh_installed = false;
  PVOID veh_handle = nullptr;
  bool sym_initialized = false;
  int hits_logged = 0;
  std::map<std::string, int> hits_by_symbol;  // writer function + offset -> writes
};

inline WatchState& State() {
  static WatchState s;
  return s;
}
#endif

// The recompiled guest function a host address lies in (the build has no
// symbol file): the nearest function start below it in the generated
// guest -> host table. Built when a watch is armed, not in the handler.
inline const std::vector<std::pair<uintptr_t, uint32_t>>& HostFunctionTable() {
  static const std::vector<std::pair<uintptr_t, uint32_t>> table = [] {
    std::vector<std::pair<uintptr_t, uint32_t>> t;
    for (const PPCFuncMapping* m = PPCFuncMappings; m->guest; ++m)
      t.emplace_back(reinterpret_cast<uintptr_t>(m->host), uint32_t(m->guest));
    std::sort(t.begin(), t.end());
    return t;
  }();
  return table;
}
inline std::string GuestFunctionAt(uintptr_t host) {
  const auto& t = HostFunctionTable();
  auto it = std::upper_bound(t.begin(), t.end(), std::make_pair(host, UINT32_MAX));
  if (it == t.begin()) return "?";
  --it;
  return fmt::format("sub_{:08X}+0x{:X}", it->second, host - it->first);
}

#if defined(_WIN32)
inline LONG CALLBACK VectoredHandler(EXCEPTION_POINTERS* info) {
  auto* rec = info->ExceptionRecord;
  auto& st = State();
  if (rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION) {
    uintptr_t fault_addr = static_cast<uintptr_t>(rec->ExceptionInformation[1]);
    bool is_write = rec->ExceptionInformation[0] == 1;
    uintptr_t page = fault_addr & ~static_cast<uintptr_t>(0xFFF);

    std::lock_guard<std::mutex> lock(st.mutex);
    auto it = st.old_protect_by_page.find(page);
    if (it == st.old_protect_by_page.end()) {
      return EXCEPTION_CONTINUE_SEARCH;
    }
    if (is_write) {
      uint32_t guest_addr =
          static_cast<uint32_t>(fault_addr - reinterpret_cast<uintptr_t>(st.virtual_membase));
      bool exact = std::find(st.watched_guest_addrs.begin(), st.watched_guest_addrs.end(),
                             guest_addr) != st.watched_guest_addrs.end();
      DWORD64 rip = info->ContextRecord->Rip;
      char sym_buf[sizeof(SYMBOL_INFO) + 256] = {};
      PSYMBOL_INFO sym = reinterpret_cast<PSYMBOL_INFO>(sym_buf);
      sym->SizeOfStruct = sizeof(SYMBOL_INFO);
      sym->MaxNameLen = 256;
      DWORD64 disp = 0;
      IMAGEHLP_LINE64 line = {};
      line.SizeOfStruct = sizeof(line);
      DWORD line_disp = 0;
      bool have_line = SymGetLineFromAddr64(GetCurrentProcess(), rip, &line_disp, &line);
      st.hits_by_symbol[GuestFunctionAt(rip)]++;
      if (st.hits_logged >= 60) {
        // (counted per function above; DisarmMemoryWriteWatch lists them)
      } else if (SymFromAddr(GetCurrentProcess(), rip, &disp, sym)) {
        if (have_line) {
          REXLOG_INFO(
              "[menu_watch] {}write to guest 0x{:08X} from {}+0x{:X} at {}:{} (host rip=0x{:X})",
              exact ? "*** EXACT MATCH *** " : "", guest_addr, sym->Name,
              static_cast<unsigned long long>(disp), line.FileName, line.LineNumber,
              static_cast<unsigned long long>(rip));
        } else {
          REXLOG_INFO("[menu_watch] {}write to guest 0x{:08X} from {}+0x{:X} (host rip=0x{:X})",
                      exact ? "*** EXACT MATCH *** " : "", guest_addr, sym->Name,
                      static_cast<unsigned long long>(disp), static_cast<unsigned long long>(rip));
        }
      } else {
        REXLOG_INFO("[menu_watch] {}write to guest 0x{:08X} from host rip=0x{:X} (no symbol)",
                    exact ? "*** EXACT MATCH *** " : "", guest_addr,
                    static_cast<unsigned long long>(rip));
      }
      st.hits_logged++;
    }

    DWORD old_prot = 0;
    VirtualProtect(reinterpret_cast<void*>(page), 4096, PAGE_READWRITE, &old_prot);
    info->ContextRecord->EFlags |= 0x100;  // Trap flag: single-step the next instruction.
    st.single_step_page_by_thread[GetCurrentThreadId()] = page;
    return EXCEPTION_CONTINUE_EXECUTION;
  }
  if (rec->ExceptionCode == EXCEPTION_SINGLE_STEP) {
    std::lock_guard<std::mutex> lock(st.mutex);
    auto it = st.single_step_page_by_thread.find(GetCurrentThreadId());
    if (it == st.single_step_page_by_thread.end()) {
      return EXCEPTION_CONTINUE_SEARCH;
    }
    uintptr_t page = it->second;
    st.single_step_page_by_thread.erase(it);
    DWORD old_prot = 0;
    VirtualProtect(reinterpret_cast<void*>(page), 4096, PAGE_READONLY, &old_prot);
    return EXCEPTION_CONTINUE_EXECUTION;
  }
  return EXCEPTION_CONTINUE_SEARCH;
}

inline void ArmMemoryWriteWatch(rex::memory::Memory* mem, const std::vector<uint32_t>& guest_addrs) {
  auto& st = State();
  std::lock_guard<std::mutex> lock(st.mutex);
  st.virtual_membase = mem->virtual_membase();
  st.watched_guest_addrs = guest_addrs;
  st.hits_logged = 0;

  if (!st.sym_initialized) {
    SymSetOptions(SymGetOptions() | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    st.sym_initialized = true;
  }
  if (!st.veh_installed) {
    st.veh_handle = AddVectoredExceptionHandler(1, VectoredHandler);
    st.veh_installed = true;
  }

  std::unordered_map<uintptr_t, bool> pages_to_protect;
  for (uint32_t addr : guest_addrs) {
    uint8_t* host = mem->TranslateVirtual<uint8_t*>(addr);
    uintptr_t page = reinterpret_cast<uintptr_t>(host) & ~static_cast<uintptr_t>(0xFFF);
    pages_to_protect[page] = true;
  }
  int newly_watched = 0;
  for (const auto& kv : pages_to_protect) {
    uintptr_t page = kv.first;
    if (st.old_protect_by_page.count(page)) continue;
    DWORD old_prot = 0;
    if (VirtualProtect(reinterpret_cast<void*>(page), 4096, PAGE_READONLY, &old_prot)) {
      st.old_protect_by_page[page] = old_prot;
      newly_watched++;
    }
  }
  REXLOG_INFO("[menu_watch] Watching {} page(s) covering {} addresses ({} newly armed).",
              pages_to_protect.size(), guest_addrs.size(), newly_watched);
}

// Watches a raw guest address *range* rather than a discrete address list -
// used to watch the game's static image (.data/.bss, where real persistent
// state like "current screen split value" almost certainly lives) rather
// than the transient per-frame UI rendering scratch heap, which turned out
// to be the wrong target (see the "packed color/attribute word" finding
// documented in HANDOVER.md - that heap is reused for whatever the current
// draw call needs, unrelated to any specific menu item). Safe to mark the
// whole image PAGE_READONLY: ReXGlue statically recompiles guest PowerPC
// into host x64 ahead of time, so guest memory (code included) is only ever
// *read* by REX_LOAD operations, never CPU-fetched as instructions - the
// actual executable code lives entirely in this host process's own code
// section, a completely separate address range.
inline void ArmMemoryWriteWatchRange(rex::memory::Memory* mem, uint32_t start, uint32_t end) {
  HostFunctionTable();
  auto& st = State();
  std::lock_guard<std::mutex> lock(st.mutex);
  st.virtual_membase = mem->virtual_membase();
  st.watched_guest_addrs.clear();
  st.hits_logged = 0;

  if (!st.sym_initialized) {
    SymSetOptions(SymGetOptions() | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    SymInitialize(GetCurrentProcess(), nullptr, TRUE);
    st.sym_initialized = true;
  }
  if (!st.veh_installed) {
    st.veh_handle = AddVectoredExceptionHandler(1, VectoredHandler);
    st.veh_installed = true;
  }

  int newly_watched = 0;
  int total_pages = 0;
  for (uint32_t addr = start & ~0xFFFu; addr < end; addr += 0x1000) {
    uint8_t* host = mem->TranslateVirtual<uint8_t*>(addr);
    uintptr_t page = reinterpret_cast<uintptr_t>(host) & ~static_cast<uintptr_t>(0xFFF);
    total_pages++;
    if (st.old_protect_by_page.count(page)) continue;
    DWORD old_prot = 0;
    if (VirtualProtect(reinterpret_cast<void*>(page), 4096, PAGE_READONLY, &old_prot)) {
      st.old_protect_by_page[page] = old_prot;
      newly_watched++;
    }
  }
  REXLOG_INFO("[menu_watch] Watching range 0x{:08X}-0x{:08X}: {} page(s) ({} newly armed).", start,
              end, total_pages, newly_watched);
}

inline void DisarmMemoryWriteWatch() {
  auto& st = State();
  std::lock_guard<std::mutex> lock(st.mutex);
  size_t page_count = st.old_protect_by_page.size();
  for (const auto& kv : st.old_protect_by_page) {
    DWORD unused = 0;
    VirtualProtect(reinterpret_cast<void*>(kv.first), 4096, kv.second, &unused);
  }
  st.old_protect_by_page.clear();
  st.single_step_page_by_thread.clear();
  REXLOG_INFO("[menu_watch] Disarmed ({} page(s) unprotected). {} write hit(s) were logged above.",
              page_count, st.hits_logged);
  for (const auto& [name, count] : st.hits_by_symbol)
    REXLOG_INFO("[menu_watch]   {} writes from {}", count, name);
  st.hits_by_symbol.clear();
}
#else
// (A development tool for finding the code that writes a guest address: Windows only.)
inline void ArmMemoryWriteWatch(rex::memory::Memory*, const std::vector<uint32_t>&) {
  REXLOG_INFO("[menu_watch] write watches are Windows only");
}
inline void ArmMemoryWriteWatchRange(rex::memory::Memory*, uint32_t, uint32_t) {
  REXLOG_INFO("[menu_watch] write watches are Windows only");
}
inline void DisarmMemoryWriteWatch() {}
#endif

}  // namespace pd_watch

// Drawing palette for the PC settings panel, matching the recompiled game's
// own "Display Options" screen (dark navy card, cyan headings/accent line,
// red/cyan toggle squares) rather than inventing a new look.
namespace pd_ui {

constexpr ImU32 kCardTop = IM_COL32(0x10, 0x18, 0x26, 255);
constexpr ImU32 kCardBottom = IM_COL32(0x1C, 0x2E, 0x40, 255);
constexpr ImU32 kCardBorder = IM_COL32(0x3F, 0xD0, 0xE8, 255);
constexpr ImU32 kAccentCyan = IM_COL32(0x3F, 0xD0, 0xE8, 255);
constexpr ImU32 kRowIdle = IM_COL32(0x14, 0x1E, 0x2E, 190);
constexpr ImU32 kRowIdleBorder = IM_COL32(0x2E, 0x6F, 0x8A, 160);
constexpr ImU32 kRowSelectedTop = IM_COL32(0x1E, 0x6E, 0x8A, 255);
constexpr ImU32 kRowSelectedBottom = IM_COL32(0x10, 0x40, 0x50, 255);
constexpr ImU32 kRowSelectedBorder = IM_COL32(0x3F, 0xD0, 0xE8, 255);
constexpr ImU32 kTextNormal = IM_COL32(0xE6, 0xEA, 0xF7, 255);
constexpr ImU32 kTextDim = IM_COL32(0x8E, 0x9A, 0xB0, 255);
constexpr ImU32 kTextSelected = IM_COL32(0xFF, 0xFF, 0xFF, 255);
constexpr ImU32 kChevron = IM_COL32(0x3F, 0xD0, 0xE8, 255);
constexpr ImU32 kChevronDim = IM_COL32(0x50, 0x60, 0x74, 255);

inline void DrawChevron(ImDrawList* draw_list, ImVec2 center, float size, bool pointing_right,
                        ImU32 color) {
  ImVec2 a, b, c;
  if (pointing_right) {
    a = ImVec2(center.x - size * 0.5f, center.y - size);
    b = ImVec2(center.x - size * 0.5f, center.y + size);
    c = ImVec2(center.x + size * 0.6f, center.y);
  } else {
    a = ImVec2(center.x + size * 0.5f, center.y - size);
    b = ImVec2(center.x + size * 0.5f, center.y + size);
    c = ImVec2(center.x - size * 0.6f, center.y);
  }
  draw_list->AddTriangleFilled(a, b, c, color);
}

}  // namespace pd_ui

// Typing a player name. The guest menus have no text entry of their own (the
// console asked the dashboard for its keyboard), so Settings > Online >
// Player Name opens this instead: a small box in the same style as the F9
// panel that takes typed characters straight from ImGui's input queue.
//
// While it is open mnk_mode is off, the same trick key rebinding uses, so the
// menu underneath does not also act on what is being typed.
class PdNameEntryDialog : public rex::ui::ImGuiDialog {
 public:
  // kind 0: player name. kind 1: Direct Connect host address.
  PdNameEntryDialog(rex::ui::ImGuiDrawer* imgui_drawer, PerfectDarkApp* app, std::string initial,
                    int kind = 0)
      : rex::ui::ImGuiDialog(imgui_drawer), app_(app), text_(std::move(initial)), kind_(kind) {}

  void OnDraw(ImGuiIO& io) override;

 protected:
  void OnClose() override;

 private:
  static constexpr size_t kMaxName = 15;     // the lobby's name column
  static constexpr size_t kMaxAddress = 63;  // an IPv4 address or a hostname

  PerfectDarkApp* app_;
  std::string text_;
  int kind_ = 0;
  bool has_opened_shown_ = false;
  bool saved_ = false;
  bool input_primed_ = false;
  bool key_was_down_[3] = {};  // Enter, Escape, Backspace
  int64_t repeat_at_ms_ = 0;
  int64_t opened_at_ms_ = 0;
};

// Native-feeling PC display settings panel. There is no in-game menu item
// that opens this - Perfect Dark's own "Display Options" screen (Help &
// Options > Settings > Display) only exposes HUD toggles (crosshair,
// ammo/gun-function display, subtitles, mission timer); the Xbox 360 never
// had a per-game resolution setting since output resolution was a dashboard-
// level concern, not something any title's own menu controlled. Opened with
// F9 instead (see PerfectDarkInputTracker), styled to match that same
// Display Options screen's dark navy/cyan look rather than looking like an
// unrelated debug overlay.
class PerfectDarkSettingsDialog : public rex::ui::ImGuiDialog {
 public:
  explicit PerfectDarkSettingsDialog(rex::ui::ImGuiDrawer* imgui_drawer, PerfectDarkApp* app)
      : rex::ui::ImGuiDialog(imgui_drawer), app_(app) {}

  void OnDraw(ImGuiIO& io) override;

 protected:
  void OnClose() override;

 private:
  enum Row : int {
    kRowFullscreen = 0,
    kRowResolution,
    kRowShowFps,
    kRowFacingDelay,
    kRowDone,
    kRowCount,
  };

  struct InputEdges {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool confirm = false;
    bool back = false;
  };

  InputEdges PollInput();
  void MoveSelection(int delta);
  void CycleRow(int row, int delta);
  void ActivateRow(int row);
  void DrawRow(ImDrawList* draw_list, ImVec2 pos, ImVec2 size, int row, bool selected,
              const char* label, const char* value, bool has_value);

  PerfectDarkApp* app_;
  bool has_opened_shown_ = false;
  int selected_row_ = kRowFullscreen;

  bool key_was_down_[6] = {};
  WORD pad_buttons_prev_ = 0;
  bool pad_was_connected_ = false;
  // The first PollInput() call only seeds key_was_down_/pad_buttons_prev_ and
  // reports no edges - the key that opened this dialog (F9) is often still
  // physically held on that first polled frame, and without priming it would
  // read as a fresh edge here too, immediately cycling the first row.
  bool input_primed_ = false;
};

// Join Online Match heard more than one hosted match: a modal list, styled
// like the settings panel, to choose whose match to join (or cancel and stay
// in this PC's own lobby). The modal popup keeps the game from seeing the
// keys; the choice is acted on only once the confirm/back key is released,
// so the game never sees it held when the list closes.
class PerfectDarkMatchPicker : public rex::ui::ImGuiDialog {
 public:
  PerfectDarkMatchPicker(rex::ui::ImGuiDrawer* imgui_drawer, PerfectDarkApp* app);

  void OnDraw(ImGuiIO& io) override;

 protected:
  void OnClose() override;

 private:
  enum Key : int { kUp, kDown, kConfirm, kBack, kKeyCount };
  void PollInput(bool edges[kKeyCount], bool* any_held);

  PerfectDarkApp* app_;
  std::vector<rex::kernel::xam::netplay::FoundMatch> matches_;
  int selected_ = 0;
  bool opened_ = false;
  bool primed_ = false;
  bool was_down_[kKeyCount] = {};
  // -1 none yet; otherwise the row to act on once every key is released.
  int chosen_ = -1;
};

enum class PdUpdateState { kIdle, kChecking, kUpToDate, kAvailable, kFailed, kNoLauncher, kRecompLauncher };
struct PdUpdateStatus {
  PdUpdateState state = PdUpdateState::kIdle;
  std::string latest, error;  // the latest release's version; why a check failed
  uint64_t size = 0;          // its ZIP's size in bytes (0 unknown)
};

// Settings > Check for Updates (HANDOVER 4bs): asks GitHub for the
// latest release on a worker (PerfectDarkApp::StartUpdateCheck) and shows the
// answer; "Update now" closes the game and opens the launcher's update window
// (Perfect Dark.exe --update), which downloads and installs it. Same look and
// keys as the match picker.
class PerfectDarkUpdateDialog : public rex::ui::ImGuiDialog {
 public:
  PerfectDarkUpdateDialog(rex::ui::ImGuiDrawer* imgui_drawer, PerfectDarkApp* app)
      : rex::ui::ImGuiDialog(imgui_drawer), app_(app) {}
  void OnDraw(ImGuiIO& io) override;

 protected:
  void OnClose() override;

 private:
  enum Key : int { kUp, kDown, kConfirm, kBack, kKeyCount };
  void PollInput(bool edges[kKeyCount], bool* any_held);

  PerfectDarkApp* app_;
  int selected_ = 0;
  bool opened_ = false;
  bool primed_ = false;
  bool was_down_[kKeyCount] = {};
  int chosen_ = -1;          // the row to act on once every key is released
  bool blocked_ = false;     // Update now chosen where restarting is not safe
};

// Persistent, invisible background dialog whose only purpose is a per-frame
// hook: ImGuiDrawer::Draw() only calls OnDraw() for dialogs that exist in its
// list (it early-returns entirely when the list is empty), so without this
// there would be no way to poll for the F9 press that opens the settings
// panel above. Draws nothing, never closes itself. Same technique as
// hexic-hd-recomp's HexicScoreTracker.
class PerfectDarkInputTracker : public rex::ui::ImGuiDialog {
 public:
  explicit PerfectDarkInputTracker(rex::ui::ImGuiDrawer* imgui_drawer, PerfectDarkApp* app)
      : rex::ui::ImGuiDialog(imgui_drawer), app_(app) {}

  void OnDraw(ImGuiIO& io) override;

  // Draws nothing of its own, so it never asks for extra repaints: the window
  // repaints when the game shows a frame (60 a second) instead of at the
  // monitor's full rate all the time (SDK ImGuiDialog::WantsContinuousRedraw).
  bool WantsContinuousRedraw() const override { return false; }

 private:
  PerfectDarkApp* app_;
  bool f9_was_down_ = false;
  bool f12_shot_was_down_ = false;
  bool n64_key_was_down_ = false;
  // TEMP_MENU_SCAN: F10 triggers a one-shot guest-memory scan for known
  // Video Options menu strings, to locate the real menu-item table for the
  // native-menu injection work. Remove once that table's address is known.
  bool f10_was_down_ = false;
  // TEMP_MENU_SCAN: F11 toggles a before/after guest-memory snapshot+diff,
  // to find the exact byte backing "2-Player Screen Split" by pressing F11,
  // toggling the option in-game, then pressing F11 again.
  bool f11_was_down_ = false;
  // TEMP_MENU_SCAN: F12 searches for pointers to the shared UI string
  // table's guest address, to find a fixed .data global the recompiled
  // source can be grepped for statically.
  bool f12_was_down_ = false;
  // TEMP_MENU_SCAN: F8 arms / F6 disarms the write-watch (see pd_watch).
  bool f8_was_down_ = false;
  bool f6_was_down_ = false;
  // TEMP_MENU_SCAN: F7 arms a write-watch on the static image instead.
  bool f7_was_down_ = false;
  // TEMP_MENU_MOUSE: F3 dumps the live menu dialog state.
  bool f3_was_down_ = false;
  // TEMP_MENU_SCAN: F5 triggers the sub_82343458 register trace.
  bool f5_was_down_ = false;
  // TEMP_LIGHT_DIAG: Insert arms the pixel-constant draw capture.
  bool ins_was_down_ = false;
  // Insert with pd_light_capture: one frame's lighting capture.
  bool capture_was_down_ = false;
  // TEMP_MENU_SCAN: F4 triggers the second (item-base) trace point.
  bool f4_was_down_ = false;
  // TEMP_MENU_SCAN: F1 arms a write-watch on a narrow range around the
  // sub_82343458 r3/r11 candidates (both proved byte-identical between
  // Horizontal/Vertical - watching for the actual write is the fallback).
  bool f1_was_down_ = false;
};

class PerfectDarkApp : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    WaitForRestartingGame();
    auto app = std::unique_ptr<PerfectDarkApp>(new PerfectDarkApp(ctx, "perfect_dark",
        PPCImageConfig));
    current_instance_ = app.get();
    return app;
  }

  // A settings restart (RestartGame) starts this game first and then ends the one before it, and
  // that one can take a few seconds to close (its GPU work ends first). Until it has, it still
  // holds its files: once (2026-12-24) the new game could not open the Classic renderer's pipeline
  // storage for writing and ran that session without it. So the game that restarts names itself in
  // PD_RESTART_FROM, and the new one waits for it to be gone (10 s at most) before it opens
  // anything. Logged in OnPreSetup. Linux needs none of this: there the old game ends with _exit
  // straight after starting the new one, and files have no sharing locks.
  static inline uint32_t restart_from_ = 0;  // the old game's process id (0: not a restart)
  // 1 closed while waiting, 2 already closed, 3 still closing after 10 s, 4 that id belongs to a
  // newer process (the old game long gone).
  static inline int restart_result_ = 0;
  static inline int64_t restart_waited_ms_ = 0;
  static void WaitForRestartingGame() {
#if defined(_WIN32)
    wchar_t text[32] = {};
    const DWORD length = GetEnvironmentVariableW(L"PD_RESTART_FROM", text, 32);
    if (length == 0 || length >= 32) return;
    SetEnvironmentVariableW(L"PD_RESTART_FROM", nullptr);  // not passed on to anything this game starts
    const DWORD pid = wcstoul(text, nullptr, 10);
    if (pid == 0 || pid == GetCurrentProcessId()) return;
    restart_from_ = pid;
    HANDLE old_game = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!old_game) {
      restart_result_ = 2;
      return;
    }
    // A process id is reused once its process is gone: the old game started before this one did.
    FILETIME old_start, own_start, exit_time, kernel_time, user_time;
    if (GetProcessTimes(old_game, &old_start, &exit_time, &kernel_time, &user_time) &&
        GetProcessTimes(GetCurrentProcess(), &own_start, &exit_time, &kernel_time, &user_time) &&
        CompareFileTime(&old_start, &own_start) > 0) {
      CloseHandle(old_game);
      restart_result_ = 4;
      return;
    }
    const auto t0 = std::chrono::steady_clock::now();
    const DWORD wait = WaitForSingleObject(old_game, 10000);
    restart_waited_ms_ =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    restart_result_ = wait == WAIT_TIMEOUT ? 3 : 1;
    CloseHandle(old_game);
#endif
  }
  static void LogRestartWait() {
    if (restart_from_ == 0) return;
    if (restart_result_ == 1)
      REXLOG_INFO("[system] restarted: waited {} ms for the game before (process {}) to close", restart_waited_ms_,
                  restart_from_);
    else if (restart_result_ == 2)
      REXLOG_INFO("[system] restarted: the game before (process {}) had already closed", restart_from_);
    else if (restart_result_ == 3)
      REXLOG_WARN("[system] restarted: the game before (process {}) was still closing after {} ms; starting anyway",
                  restart_from_, restart_waited_ms_);
    else if (restart_result_ == 4)
      REXLOG_INFO("[system] restarted: the game before (process {}) had already closed (its id is in use again)",
                  restart_from_);
  }

  // Keep the game fully portable: game data, saves and cache all live beside
  // the executable rather than under the user's profile, so the installed
  // folder can be moved or backed up as a single unit.
  //
  // Release layout: the game program sits in <release>\resources\runtime and
  // its data beside that folder - resources\assets (imported by "Perfect
  // Dark.exe" in the release root from the player's own XBLA package) and
  // resources\userdata (or the folder chosen in setup, pd_paths.h), which also
  // holds perfect_dark.toml. Any other place
  // (a dev build, or an older release's Game folder) keeps assets, userdata
  // and perfect_dark.toml beside the exe, as before.
  void OnConfigurePaths(rex::PathConfig& paths) override {
#if defined(_WIN32)
    std::vector<wchar_t> exe_path(32768);
    const DWORD exe_length = GetModuleFileNameW(nullptr, exe_path.data(), static_cast<DWORD>(exe_path.size()));
    const auto app_directory = std::filesystem::path(std::wstring(exe_path.data(), exe_length)).parent_path();

    const bool release_layout = _wcsicmp(app_directory.filename().c_str(), L"runtime") == 0;
#else
    const auto app_directory = pd_paths::ExeFolder();
    const bool release_layout = app_directory.filename() == "runtime";
#endif
    const auto data_root = release_layout ? app_directory.parent_path() : app_directory;

    const auto assets_path = data_root / "assets";
    if (!std::filesystem::is_directory(assets_path)) {
      // Preempt the SDK's generic "--game_data_root does not exist" message
      // (written for a CLI flag the player never typed) with one that tells
      // them what to actually do.
#if defined(_WIN32)
      if (release_layout) {
        MessageBoxW(nullptr,
                    L"Perfect Dark's game data has not been imported yet.\n\n"
                    L"Open \"Perfect Dark.exe\" in the main Perfect Dark folder "
                    L"and select your Xbox 360 Perfect Dark package.",
                    L"Perfect Dark", MB_OK | MB_ICONERROR);
      } else {
        MessageBoxW(nullptr,
                    L"Perfect Dark's game data was not found.\n\n"
                    L"The \"assets\" folder with the game data must be beside "
                    L"the program.",
                    L"Perfect Dark", MB_OK | MB_ICONERROR);
      }
      ExitProcess(1);
#else
      pd_linux::ErrorBox(release_layout
                             ? "Perfect Dark's game data has not been imported yet.\n\n"
                               "Open \"Perfect Dark.sh\" in the main Perfect Dark folder "
                               "and select your Xbox 360 Perfect Dark package."
                             : "Perfect Dark's game data was not found.\n\n"
                               "The \"assets\" folder with the game data must be beside the program.");
      _exit(1);
#endif
    }

    paths.game_data_root = assets_path;

    const auto custom = release_layout ? pd_paths::CustomUserDataRoot() : std::filesystem::path();
    std::error_code ec;
    if (!custom.empty() && !std::filesystem::is_directory(custom, ec)) {
      // A saves folder chosen in setup that is gone (a drive not connected,
      // say): never start with empty saves in its place.
#if defined(_WIN32)
      const std::wstring text = L"Perfect Dark can't find your saves and settings folder:\n\n" + custom.wstring() +
                                L"\n\nConnect the drive it is on, or hold Shift while opening \"Perfect Dark.exe\" "
                                L"to open setup and choose another folder.";
      MessageBoxW(nullptr, text.c_str(), L"Perfect Dark", MB_OK | MB_ICONERROR);
      ExitProcess(1);
#else
      pd_linux::ErrorBox("Perfect Dark can't find your saves and settings folder:\n\n" + custom.string() +
                         "\n\nConnect the drive it is on, or remove resources/userdata-location.txt to keep "
                         "them in resources/userdata.");
      _exit(1);
#endif
    }
    const auto user_data_path = custom.empty() ? data_root / "userdata" : custom;
    paths.user_data_root = user_data_path;
    paths.cache_root = user_data_path / "cache";
    if (release_layout) paths.config_path = user_data_path / "perfect_dark.toml";
    ApplySteamDeckDefaults();
  }

  // ---- Steam Deck defaults (HANDOVER 4ea) -----------------------------------
  // "Steam Deck LCD" / "Steam Deck OLED" / "Steam Deck", or empty. Native Linux reads the board's
  // DMI name; under Proton the same file through Wine's Z: drive (Z: = /), or Steam's SteamDeck=1.
  static std::string SteamDeckModel() {
    static const std::string model = [] {
      const auto read = [](const std::filesystem::path& path) {
        std::ifstream in(path, std::ios::binary);
        std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        while (!text.empty() && (text.back() == '\n' || text.back() == ' ')) text.pop_back();
        return text;
      };
#if defined(_WIN32)
      if (!RunningUnderWine()) return std::string();
      const std::filesystem::path dmi = L"Z:\\sys\\class\\dmi\\id";
#else
      const std::filesystem::path dmi = "/sys/class/dmi/id";
#endif
      const std::string vendor = read(dmi / "board_vendor");
      const std::string board = read(dmi / "board_name");
      if (vendor == "Valve" && board == "Jupiter") return std::string("Steam Deck LCD");
      if (vendor == "Valve" && board == "Galileo") return std::string("Steam Deck OLED");
      const char* steam_deck = std::getenv("SteamDeck");
      if (steam_deck && std::string_view(steam_deck) == "1") return std::string("Steam Deck");
      return std::string();
    }();
    return model;
  }

  // On a Steam Deck the right stick defaults to response 1.2 (pd_stick_response_right = 12): the
  // user's feel test on the Deck, where 1.0 turned too quickly near the centre. The registry's
  // default is changed as well as the value, so 12 is not written to the settings file, "Restore
  // Default" gives 12, and a player who picks 1.0 gets 10 written and kept. This runs before the
  // settings file is read, so a value in the file or on the command line still wins.
  static inline bool deck_stick_default_ = false;
  static void ApplySteamDeckDefaults() {
    if (SteamDeckModel().empty()) return;
    constexpr std::string_view kName = "pd_stick_response_right";
#if defined(_WIN32)
    const bool on_command_line = std::wstring_view(GetCommandLineW()).find(L"pd_stick_response_right") !=
                                 std::wstring_view::npos;
#else
    bool on_command_line = false;
    for (const std::string& arg : pd_linux::CommandLine()) {
      if (arg.find(kName) != std::string::npos) on_command_line = true;
    }
#endif
    for (rex::cvar::FlagEntry& entry : rex::cvar::GetRegistry()) {
      if (entry.name != kName) continue;
      const bool at_default = entry.getter() == entry.default_value;
      entry.default_value = "12";
      if (at_default && !on_command_line) entry.setter(entry.default_value);
      deck_stick_default_ = true;
      break;
    }
  }

  std::string GetWindowTitle() const override { return "Perfect Dark"; }

  // window() is a protected ReXApp accessor; the settings dialog/tracker
  // aren't part of this class hierarchy so they need a public way to check
  // focus before trusting GetAsyncKeyState/XInput, which both read
  // system-wide input state rather than state scoped to this window.
  bool HasWindowFocus() const { return window() && window()->HasFocus(); }

  // The game ended itself (Exit Game on the main menu): its main thread has
  // returned. The SDK then quits the UI loop and tears everything down, and
  // that teardown never finished: the window went, the process stayed (seen
  // twice in the user's play test of 0.9.1b; a hidden leftover each time a
  // player quits from the menu). Closing the window has always hard-exited
  // instead (ReXApp::OnClosing: the teardown "can deadlock on a host lock still
  // held by a straggler"), so this does the same. Settings and saves are
  // written when they change, not at exit, so nothing is lost.
  void OnGuestThreadExit(rex::system::XThread* thread) override {
    (void)thread;
    REXLOG_INFO("The game has ended; exiting the process.");
    rex::FlushLogging();
    std::_Exit(0);
  }

  // The guest's own "Gamer profile not online" screen (Connect to Xbox LIVE /
  // Continue playing offline) gates on the local profile's signin state; the
  // player is never going to sign in to Xbox LIVE through this runtime, so
  // there's nothing to gain by making them dismiss that prompt on every
  // launch. Marking the profile signed-in-locally (state 2 - present, but not
  // connected to Live) satisfies the guest's check the same way manually
  // picking "Continue playing offline" would, without showing the dialog at
  // all. kernel_state()/user_profile() already exist by this point (XEX image
  // is loaded before OnPostSetup runs; see ReXApp::Setup), unlike
  // OnCreateDialogs, which runs too early for this.
  void OnPostSetup() override {
    REXLOG_INFO("Perfect Dark PC v{}", PD_VERSION);
    LogSystemInfo();
    MigrateSettings();
    auto* kernel_state = REX_KERNEL_STATE();
    auto* profile = kernel_state ? kernel_state->user_profile() : nullptr;
    if (profile) {
      profile->set_signin_state(2);
    }
    // The game's speed follows vblanks, so keep them at 60 Hz whatever the
    // Vsync setting (SDK fixed_guest_vblank; see HANDOVER 4a). Vsync off then
    // only lets frames tear instead of running the game two to four times too
    // fast.
    rex::cvar::SetFlagByName("fixed_guest_vblank", "true");
    // pd_high_fps sets the vblank multiplier once the game runs (PdHighFpsFrame); one a
    // saved file kept from an earlier run must not speed up the 60 Hz start.
    rex::cvar::SetFlagByName("guest_vblank_multiplier", "1");
    // Mouse and keyboard are always on here (there is no option for them), so
    // they must not depend on a line in perfect_dark.toml: the SDK's own
    // default is false, and anything that saves the config while a screen has
    // mnk_mode switched off - key rebinding, the Online page - would otherwise
    // leave the next run with no keyboard.
    rex::cvar::SetFlagByName("mnk_mode", "true");
    // The same for direct look (the mouse turns the view itself rather than
    // pushing an emulated right stick; HANDOVER 4cn). It also feeds the menu
    // pointer, so without it the mouse did nothing in menus and barely turned
    // the view through the stick's dead zone: a copy whose toml had lost the
    // line looked like a frozen mouse (the 2026-11-14 N64 test copy). Setup
    // writes it, but a file rebuilt after a parse error wouldn't have it.
    rex::cvar::SetFlagByName("mnk_direct_look", "true");
    // Internet play: the built-in online server (tools/relay/pd_relay.py).
    // Empty until one is deployed; a net_relay_server line in the toml or on
    // the command line wins.
    if (kOnlineServer[0] && rex::cvar::GetFlagByName("net_relay_server").empty()) {
      rex::cvar::SetFlagByName("net_relay_server", kOnlineServer);
    }
    // Show FPS: the SDK's counter counts the frames the Xenos command processor
    // swaps, which stays at 0 under Plume (the counter never appeared). Count
    // the game's frames from either renderer instead.
    SetGuestFrameStats([last_time = std::chrono::steady_clock::now(), last_frames = uint64_t(0),
                        fps = 0.0]() mutable {
      rex::ui::FrameStats stats;
      const uint64_t frames = PicturesShown();
      const auto now = std::chrono::steady_clock::now();
      const double elapsed = std::chrono::duration<double>(now - last_time).count();
      if (last_frames == 0 || frames < last_frames) {
        last_frames = frames;
        last_time = now;
      } else if (elapsed >= 0.25) {
        fps = double(frames - last_frames) / elapsed;
        last_frames = frames;
        last_time = now;
      }
      stats.frame_count = frames;
      stats.fps = fps;
      stats.frame_time_ms = fps > 0.0 ? 1000.0 / fps : 0.0;
      return stats;
    });
  }

  // Show FPS: the different pictures shown so far - under Plume with Frame Rate above 60 the blended
  // ones too (repeats of a frame's real picture left out); at 60 the game's frames, as before.
  static uint64_t PicturesShown() {
    PerfectDarkApp* app = current_instance_;
    auto* gs = (app && app->runtime()) ? app->runtime()->graphics_system() : nullptr;
    return (gs ? gs->guest_frame_count() : 0) + pd::NativePicturesShown();
  }

  // The game's frames so far: the Xenos command processor's swaps (Classic)
  // plus the frames Plume showed (only one of them counts in a run).
  static uint64_t GameFramesShown() {
    PerfectDarkApp* app = current_instance_;
    auto* gs = (app && app->runtime()) ? app->runtime()->graphics_system() : nullptr;
    return (gs ? gs->guest_frame_count() : 0) + pd::NativeFramesShown();
  }

  // Frame Smoothing (0.9.2b-0.9.2a, pd_frame_smoothing) became Frame Rate (pd_frame_rate) in 0.9.3:
  // 1 Auto = the screen's rate (Display), 2x = 120, 3x = 180, 4x = 240. Done in memory at each start
  // while the old line is still in perfect_dark.toml (and Frame Rate is at its default); the next save
  // writes pd_frame_rate and drops pd_frame_smoothing (0, the default, isn't written).
  static void MigrateFrameSmoothing() {
    const int old = std::atoi(rex::cvar::GetFlagByName("pd_frame_smoothing").c_str());
    if (old <= 0) return;
    rex::cvar::SetFlagByName("pd_frame_smoothing", "0");
    if (std::atoi(rex::cvar::GetFlagByName("pd_frame_rate").c_str()) != 60) return;
    const int rate = old == 1 ? 1 : old * 60;
    rex::cvar::SetFlagByName("pd_frame_rate", std::to_string(rate));
    REXLOG_INFO("[settings] Frame Smoothing {} carried over as Frame Rate {}", old, rate == 1 ? "Display" : std::to_string(rate));
  }

  // Shader template fix-ups, applied right after default.xex is loaded and
  // before the game compiles its HLSL templates (both live in read-only data,
  // so each write flips the page writable first - a direct write faults).
  //
  // Deliberately NOT applied: xenia-canary's "Fix texture noise on NVIDIA
  // GPUs" patch (0x30 at 0x82014B7B). That byte is the register digit in the
  // vertex template's "float4 FogNearFar:register(c1)"; the patch turns it
  // into c0, which aliases FogNearFar onto UVScaleOffset. The engine writes
  // FogNearFar (w = -1 means "shade with pixel constant c4") to c1, so with the
  // patch the shade flag never reached the shader: props, bodies and the gun
  // stayed fully lit when a room's lights went off (HANDOVER 4i). The noise
  // that patch hid is fixed properly by the FL threshold patch below.
  void OnPostLoadXexImage() override {
    if (auto* mem = runtime() ? runtime()->memory() : nullptr) {
      // Ultrawide 21:9 / 32:9 (pd_ultrawide.cpp): the game's screen made wider, once the image is in.
      pd::uw::ApplyGameSide(mem->virtual_membase());
      const uint8_t* fog_register = mem->TranslateVirtual<uint8_t*>(0x82014B7B);
      REXLOG_INFO("[shaderfix] FogNearFar register digit is '{}' (c1 expected)",
                  fog_register ? static_cast<char>(*fog_register) : '?');

      // Shade-mode comparison in the runtime pixel-shader template.
      //
      // Characters and objects are darkened by blending toward a per-object
      // shade colour (the N64 fog-colour register, FogCol / c4 here). The
      // vertex shader flags "use the shade alpha" by writing exactly -1 to the
      // FL varying, and the generated pixel shader tests it with == -1:
      //     float foglevel = In.FL;
      //     if( In.FL == -1 ) foglevel = FogCol.a;
      // FL is interpolated, and NVIDIA's interpolation hands some pixels
      // -0.9999... instead of -1 (Triang3l, xenia game-compatibility #316), so
      // the test fails on those pixels. They then blend by ~-1 instead of the
      // shade alpha, giving roughly 2*colour - FogCol. That single comparison
      // produced objects and guards staying lit in dark rooms, the "noise" on
      // models, and the IR scanner failing to highlight hidden objects (it uses
      // the same FogCol path). Distance-fog values are never negative, so a
      // threshold of -0.5 cannot misfire. Same length, so nothing shifts.
      static const char kFind[] = "if( In.FL == -1 )";
      static const char kRepl[] = "if( In.FL < -0.5)";
      static_assert(sizeof(kFind) == sizeof(kRepl), "shader patch must not change length");
      uint8_t* fl = mem->TranslateVirtual<uint8_t*>(0x8201864E);
      if (fl && memcmp(fl, kFind, sizeof(kFind) - 1) == 0) {
        DWORD fl_old = 0;
        if (VirtualProtect(fl, sizeof(kFind) - 1, PAGE_READWRITE, &fl_old)) {
          memcpy(fl, kRepl, sizeof(kRepl) - 1);
          DWORD unused = 0;
          VirtualProtect(fl, sizeof(kFind) - 1, fl_old, &unused);
          REXLOG_INFO("[shaderfix] FL shade-mode comparison patched: == -1  ->  < -0.5");
        } else {
          REXLOG_INFO("[shaderfix] FL patch: could not unprotect page");
        }
      } else {
        // Different XEX build/title update, or already patched - leave it.
        REXLOG_INFO("[shaderfix] FL patch skipped: expected text not found at 0x8201864E");
      }

      PatchShine(mem);
    }
  }

  // Shine on reflective surfaces (Joanna's suit, guns, signs, ships). The
  // runtime pixel-shader template has two terms, both gated per material by
  // reflParams.x (c38), so surfaces without reflectivity never change:
  //   specular glints  reflLight += 1.0f * lightColour[l] * pow(...,60.0f);
  //   reflection       stage.rgb = stage.rgb*(1-reflParams.x) + reflCube*reflParams.x;
  // pd_shine scales both: the glint strength, and the reflection mix (the
  // same blend written as lerp, with the amount clamped to 1). The lines are
  // rewritten in place before the game compiles its shaders; each new line is
  // no longer than the original and is padded with spaces.
  static void PatchShine(rex::memory::Memory* mem) {
    double k = REXCVAR_GET(pd_shine);
    if (!(k >= 1.0)) k = 1.0;
    if (k > 3.0) k = 3.0;
    auto patch_line = [&](uint32_t addr, const std::string& find, std::string repl) {
      uint8_t* at = mem->TranslateVirtual<uint8_t*>(addr);
      if (!at || memcmp(at, find.data(), find.size()) != 0 || repl.size() > find.size()) {
        return false;
      }
      repl.insert(repl.size() - 1, find.size() - repl.size(), ' ');  // pad before the newline
      DWORD old = 0;
      if (!VirtualProtect(at, find.size(), PAGE_READWRITE, &old)) return false;
      memcpy(at, repl.data(), repl.size());
      DWORD unused = 0;
      VirtualProtect(at, find.size(), old, &unused);
      return true;
    };
    if (k == 1.0) {
      REXLOG_INFO("[shaderfix] shine left as the original (pd_shine = 1)");
      return;
    }
    const std::string num = fmt::format("{:.2f}", k);
    const bool glint = patch_line(
        0x820187D8, "     reflLight += 1.0f * lightColour[l] * pow(saturate(dp),60.0f);\n",
        "     reflLight += " + num + " * lightColour[l] * pow(saturate(dp),60.0f);\n");
    const bool reflection = patch_line(
        0x820186D0,
        "  stage%d.rgb = stage%d.rgb * ( 1 - reflParams.x ) + reflCube * reflParams.x;\n",
        "  stage%d.rgb = lerp(stage%d.rgb, reflCube, saturate(reflParams.x*" + num + "));\n");
    REXLOG_INFO("[shaderfix] shine x{}: glints {}, reflections {}", num,
                glint ? "patched" : "NOT patched", reflection ? "patched" : "NOT patched");
  }

  // Register the always-on input tracker that opens the PC settings panel on
  // F9 (see PerfectDarkInputTracker/PerfectDarkSettingsDialog).
  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    rex::input::mnk::MnkInputDriver::SetLookDeltaSink(&PerfectDarkApp::OnMouseLookDelta);
    rex::input::mnk::MnkInputDriver::SetStickLookQuery(&PerfectDarkApp::StickLookActive);
    // Highest z-order, so key rebinding sees every wheel notch first; it never
    // marks an event handled, so the rest of the chain still gets them.
    if (window()) window()->AddInputListener(&rebind_wheel_listener_, 0x7FFF);
    imgui_drawer_ = drawer;
    imgui_drawer_->AddDialog(new PerfectDarkInputTracker(imgui_drawer_, this));
  }

  void OnSettingsDialogClosed() { settings_dialog_open_ = false; }

  void OpenSettingsDialog() {
    if (imgui_drawer_ && !settings_dialog_open_) {
      settings_dialog_open_ = true;
      imgui_drawer_->AddDialog(new PerfectDarkSettingsDialog(imgui_drawer_, this));
    }
  }

  // Settings > Online > Player Name. Asked for from the guest thread, so the
  // dialog is created on the next UI frame (TickNameEntry).
  static void RequestNameEntry() { name_entry_wanted_ = true; }
  static void RequestAddressEntry() { address_entry_wanted_ = true; }

  // True while the player is typing (the name / address box, or any ImGui text
  // field has the keyboard): letter keys such as the Switch Graphics key G
  // are text then. UI thread, inside the ImGui frame.
  static bool TypingText() { return name_entry_open_ || ImGui::GetIO().WantTextInput; }

  static void TickNameEntry() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->imgui_drawer_) return;
    const bool address = address_entry_wanted_.exchange(false);
    const bool name = name_entry_wanted_.exchange(false);
    if ((!address && !name) || name_entry_open_) return;
    name_entry_open_ = true;
    // The name is typed, so the game must not see the keys: mnk_mode off for
    // the duration, exactly as key rebinding does it.
    name_entry_prev_mnk_ = rex::cvar::GetFlagByName("mnk_mode");
    rex::cvar::SetFlagByName("mnk_mode", "false");
    app->imgui_drawer_->AddDialog(address ? new PdNameEntryDialog(app->imgui_drawer_, app,
                                                                   last_direct_address_, 1)
                                          : new PdNameEntryDialog(app->imgui_drawer_, app,
                                                                   OnlineName()));
  }

  static void OnNameEntryClosed(bool saved, const std::string& text, int kind) {
    // mnk_mode goes back first: SaveConfig writes only the cvars that differ
    // from their default, and mnk_mode's default is false - saving while it is
    // switched off for typing would drop the line and leave the next run with
    // no keyboard or mouse. (Key rebinding restores it before saving too.)
    if (!name_entry_prev_mnk_.empty()) {
      rex::cvar::SetFlagByName("mnk_mode", name_entry_prev_mnk_);
      name_entry_prev_mnk_.clear();
    }
    if (saved && kind == 1) {
      // Direct Connect: ask that one host; the Multiplayer rows join it once
      // it answers (see PdMultiplayerRowImpl).
      namespace netplay = rex::kernel::xam::netplay;
      last_direct_address_ = text;
      netplay::SetOnlineMode(false);
      netplay::SetEnabled(true);
      netplay::BrowseDirect(text);
      netplay::ShowNotice("Connecting to " + text + "...");
      direct_join_pending_ = true;
    } else if (saved) {
      const std::string old_name = OnlineName();
      rex::cvar::SetFlagByName("net_player_name", text);
      SavePcSettings();
      REXLOG_INFO("[online] player name is now \"{}\"", text);
      ReplaceGuestPlayerName(old_name, OnlineName());
      // The game sends names only when a player joins, so the others keep the
      // old one until this player leaves the lobby and comes back.
      namespace netplay = rex::kernel::xam::netplay;
      if (old_name != OnlineName() &&
          (netplay::IsHostingSession() || netplay::IsJoinedSession())) {
        netplay::ShowNotice(netplay::IsHostingSession()
                                ? "Name changed - players already here see it after they rejoin"
                                : "Name changed - other players see it once you rejoin");
      }
    }
    name_entry_open_ = false;
  }

  // The game asks for the profile name (XUserGetName) only at certain moments -
  // opening Combat Simulator, starting a match - and keeps its own copies: the
  // player table at 0x82641950 (216 bytes a player, the name at +75, 24 bytes)
  // and the lobby's. So a new Player Name used to show only after leaving
  // Combat Simulator and coming back (user, 2026-10-27). The copies of the old
  // name in the game's data are rewritten at once instead. Names are at most 15
  // characters, and every field that holds one has room for 16.
  static constexpr uint32_t kNameScanStart = 0x82630000;
  static constexpr uint32_t kNameScanEnd = 0x82678000;
  static void ReplaceGuestPlayerName(const std::string& old_name, const std::string& new_name) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || old_name.empty() || old_name == new_name || old_name.size() > 15) return;
    const std::string name = new_name.substr(0, 15);
    uint8_t* data = mem->TranslateVirtual<uint8_t*>(kNameScanStart);
    const size_t size = kNameScanEnd - kNameScanStart;
    const size_t n = old_name.size();
    int replaced = 0;
    for (size_t i = 1; i + 16 <= size; ++i) {
      if (data[i] != uint8_t(old_name[0]) || data[i - 1] != 0 || data[i + n] != 0 ||
          std::memcmp(data + i, old_name.data(), n) != 0) {
        continue;
      }
      std::memset(data + i, 0, std::max(n, name.size()) + 1);
      std::memcpy(data + i, name.data(), name.size());
      REXLOG_INFO("[online] player name updated in the game at 0x{:08X}",
                  kNameScanStart + uint32_t(i));
      ++replaced;
      i += 15;
    }
    if (!replaced) REXLOG_INFO("[online] no copy of the old player name in the game's data");
  }

  // TEMP_MENU_SCAN: diagnostic guest-memory scan for the native "Video
  // Options" menu-item table, triggered by F10 (see PerfectDarkInputTracker).
  // No symbols exist for this XBLA binary, so the table's address is found
  // empirically: search committed guest memory for the exact menu strings
  // (confirmed byte-for-byte identical to the N64 decompilation's text
  // tables, e.g. "2-Player Screen Split"), then search again for 32-bit
  // big-endian pointers to any string found - those pointer locations are
  // candidate menuitem struct fields. Remove this whole block (and the F10
  // wiring in PerfectDarkInputTracker::OnDraw) once the table is found.
  static void DebugScanForMenuStrings() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_scan] runtime/memory not ready");
      return;
    }
    auto* mem = app->runtime()->memory();

    struct Needle {
      std::string label;
      std::vector<uint8_t> bytes;
    };
    std::vector<Needle> needles;
    auto add_ascii = [&](const char* text) {
      std::vector<uint8_t> b(text, text + strlen(text));
      needles.push_back({std::string(text) + " (ascii)", std::move(b)});
    };
    auto add_utf16be = [&](const char* text) {
      std::vector<uint8_t> b;
      for (const char* p = text; *p; ++p) {
        b.push_back(0);
        b.push_back(static_cast<uint8_t>(*p));
      }
      needles.push_back({std::string(text) + " (utf16be)", std::move(b)});
    };
    auto add_utf16le = [&](const char* text) {
      std::vector<uint8_t> b;
      for (const char* p = text; *p; ++p) {
        b.push_back(static_cast<uint8_t>(*p));
        b.push_back(0);
      }
      needles.push_back({std::string(text) + " (utf16le)", std::move(b)});
    };

    static const char* kStrings[] = {
        "2-Player Screen Split", "Screen Split", "Video Options", "Hi-Res", "Screen Size",
    };
    for (const char* s : kStrings) {
      add_ascii(s);
      add_utf16be(s);
      add_utf16le(s);
    }

    REXLOG_INFO("[menu_scan] Starting scan for {} needles...", needles.size());

    std::unordered_map<uint32_t, std::string> hit_map;
    const uint32_t kScanStart = 0x00010000;
    const uint32_t kScanEnd = 0xC0000000u;
    int regions_scanned = 0;

    auto for_each_committed_region = [&](auto&& visit) {
      uint32_t addr = kScanStart;
      while (addr < kScanEnd) {
        auto* heap = mem->LookupHeap(addr);
        if (!heap) {
          addr += 0x10000;
          continue;
        }
        rex::memory::HeapAllocationInfo info{};
        if (!heap->QueryRegionInfo(addr, &info) || info.region_size == 0) {
          addr += 0x10000;
          continue;
        }
        bool committed = (info.state & rex::memory::kMemoryAllocationCommit) != 0;
        bool readable = (info.protect & rex::memory::kMemoryProtectRead) != 0;
        if (committed && readable) {
          visit(addr, info.region_size);
        }
        addr += info.region_size;
      }
    };

    // Phase 1: find the raw string data.
    for_each_committed_region([&](uint32_t region_addr, uint32_t region_size) {
      if (hit_map.size() >= 200) return;
      regions_scanned++;
      uint8_t* host = mem->TranslateVirtual<uint8_t*>(region_addr);
      for (const auto& needle : needles) {
        if (needle.bytes.size() > region_size) continue;
        size_t limit = region_size - needle.bytes.size();
        for (size_t off = 0; off <= limit; ++off) {
          if (memcmp(host + off, needle.bytes.data(), needle.bytes.size()) == 0) {
            uint32_t hit_addr = region_addr + static_cast<uint32_t>(off);
            hit_map[hit_addr] = needle.label;
            REXLOG_INFO("[menu_scan] STRING HIT: {} at 0x{:08X}", needle.label, hit_addr);
          }
        }
      }
    });
    REXLOG_INFO("[menu_scan] Scanned {} committed regions, found {} string hits.", regions_scanned,
                hit_map.size());

    if (hit_map.empty()) {
      REXLOG_INFO(
          "[menu_scan] No string hits - menu text may use a different encoding or be "
          "compressed until first shown.");
      return;
    }

    // Phase 2: find 32-bit big-endian pointers to any string hit.
    REXLOG_INFO("[menu_scan] Phase 2: searching for pointers to string hits...");
    std::vector<uint32_t> ptr_hit_addrs;
    for_each_committed_region([&](uint32_t region_addr, uint32_t region_size) {
      if (ptr_hit_addrs.size() >= 200 || region_size < 4) return;
      uint8_t* host = mem->TranslateVirtual<uint8_t*>(region_addr);
      for (size_t off = 0; off + 4 <= region_size; off += 4) {
        uint32_t value = (uint32_t(host[off]) << 24) | (uint32_t(host[off + 1]) << 16) |
                         (uint32_t(host[off + 2]) << 8) | uint32_t(host[off + 3]);
        auto it = hit_map.find(value);
        if (it != hit_map.end()) {
          uint32_t ptr_addr = region_addr + static_cast<uint32_t>(off);
          REXLOG_INFO("[menu_scan] POINTER HIT: 0x{:08X} -> \"{}\" string at 0x{:08X}", ptr_addr,
                      it->second, value);
          ptr_hit_addrs.push_back(ptr_addr);
        }
      }
    });
    REXLOG_INFO("[menu_scan] Done. {} pointer hits logged.", ptr_hit_addrs.size());

    // TEMP_MENU_SCAN: cache for the F8/F6 write-watch feature below, so it
    // can watch "whatever F10 last found" without needing hardcoded
    // addresses (which shift between runs since this is heap-allocated).
    last_scan_string_addrs_.clear();
    for (const auto& kv : hit_map) last_scan_string_addrs_.push_back(kv.first);
    last_scan_ptr_addrs_ = ptr_hit_addrs;

    // Phase 3: hex-dump the surrounding memory around each cluster of >=2
    // adjacent (stride-4) pointer hits - this is almost certainly the real
    // menuitem/label table, and the dump lets us read out its exact struct
    // layout (type/flags/handler fields) by eye.
    std::sort(ptr_hit_addrs.begin(), ptr_hit_addrs.end());
    size_t i = 0;
    while (i < ptr_hit_addrs.size()) {
      size_t j = i;
      while (j + 1 < ptr_hit_addrs.size() && ptr_hit_addrs[j + 1] - ptr_hit_addrs[j] == 4) {
        ++j;
      }
      if (j > i) {
        uint32_t dump_start = ptr_hit_addrs[i] >= 48 ? ptr_hit_addrs[i] - 48 : 0;
        uint32_t dump_end = ptr_hit_addrs[j] + 160;
        REXLOG_INFO("[menu_scan] Cluster of {} adjacent pointers at 0x{:08X}..0x{:08X}, dumping 0x{:08X}..0x{:08X}:",
                    j - i + 1, ptr_hit_addrs[i], ptr_hit_addrs[j], dump_start, dump_end);
        for (uint32_t a = dump_start; a < dump_end; a += 16) {
          uint8_t* row = mem->TranslateVirtual<uint8_t*>(a);
          std::string hex;
          std::string words;
          for (int k = 0; k < 16; k += 4) {
            uint32_t w = (uint32_t(row[k]) << 24) | (uint32_t(row[k + 1]) << 16) |
                         (uint32_t(row[k + 2]) << 8) | uint32_t(row[k + 3]);
            words += fmt::format("{:08X} ", w);
          }
          for (int k = 0; k < 16; ++k) {
            hex += (row[k] >= 0x20 && row[k] < 0x7f) ? static_cast<char>(row[k]) : '.';
          }
          REXLOG_INFO("[menu_scan]   0x{:08X}: {} | {}", a, words, hex);
        }
      }
      i = j + 1;
    }

    // Phase 4: the table itself is a heap allocation whose address varies
    // run to run, so it can't be grepped for directly in the recompiled
    // source. But IF some fixed .data/.bss global in the static image
    // (0x82000000-0x826E0000) holds a pointer to it, that global's address
    // IS stable and CAN be grepped for. Search freshly-discovered table
    // slot addresses (not hardcoded ones) for exactly that.
    REXLOG_INFO("[menu_scan] Phase 4: searching for pointers to the table slots themselves...");
    const uint32_t kImageStart = 0x82000000;
    const uint32_t kImageEnd = 0x826E0000;
    std::unordered_map<uint32_t, int> slot_targets;
    for (uint32_t a : ptr_hit_addrs) slot_targets[a] = 0;
    int slot_ptr_hits = 0;
    int slot_ptr_image_hits = 0;
    for_each_committed_region([&](uint32_t region_addr, uint32_t region_size) {
      if (region_size < 4) return;
      uint8_t* host = mem->TranslateVirtual<uint8_t*>(region_addr);
      for (size_t off = 0; off + 4 <= region_size; off += 4) {
        uint32_t value = (uint32_t(host[off]) << 24) | (uint32_t(host[off + 1]) << 16) |
                         (uint32_t(host[off + 2]) << 8) | uint32_t(host[off + 3]);
        if (slot_targets.find(value) == slot_targets.end()) continue;
        uint32_t ptr_addr = region_addr + static_cast<uint32_t>(off);
        bool in_image = ptr_addr >= kImageStart && ptr_addr < kImageEnd;
        REXLOG_INFO("[menu_scan] {} SLOT-POINTER at 0x{:08X} -> table slot 0x{:08X}",
                    in_image ? "IMAGE" : "heap", ptr_addr, value);
        slot_ptr_hits++;
        if (in_image) slot_ptr_image_hits++;
      }
    });
    REXLOG_INFO("[menu_scan] Phase 4 done. {} slot-pointer hits, {} in the static image range.",
                slot_ptr_hits, slot_ptr_image_hits);
  }

  // TEMP_MENU_SCAN: shared region-walker, factored out of
  // DebugScanForMenuStrings so DebugDumpStringTable's reverse-pointer search
  // can reuse it without duplicating the heap-info plumbing.
  //
  // Reading what it reports is only safe for memory nobody frees: the game
  // thread can decommit a block between QueryRegionInfo and the read. That
  // crashed the start-up menu clean-up once in about 60 test runs (0.9.3b
  // RC3, HANDOVER 4fd), so whatever runs while the game does (the menu
  // patches, the lobby wording) walks ForEachImageRegion / the text blocks
  // instead; the whole-memory walk is left to developer tools.
  template <typename Visit>
  static void ForEachCommittedRegionIn(rex::memory::Memory* mem, uint32_t start, uint32_t end,
                                       Visit&& visit) {
    uint32_t addr = start;
    while (addr < end) {
      auto* heap = mem->LookupHeap(addr);
      if (!heap) {
        addr += 0x10000;
        continue;
      }
      rex::memory::HeapAllocationInfo info{};
      if (!heap->QueryRegionInfo(addr, &info) || info.region_size == 0) {
        addr += 0x10000;
        continue;
      }
      const uint32_t size = uint32_t(std::min<uint64_t>(info.region_size, uint64_t(end) - addr));
      bool committed = (info.state & rex::memory::kMemoryAllocationCommit) != 0;
      bool readable = (info.protect & rex::memory::kMemoryProtectRead) != 0;
      if (committed && readable) {
        visit(addr, size);
      }
      if (uint64_t(addr) + info.region_size >= end) break;
      addr += info.region_size;
    }
  }
  template <typename Visit>
  static void ForEachCommittedRegion(rex::memory::Memory* mem, Visit&& visit) {
    ForEachCommittedRegionIn(mem, 0x00010000, 0xC0000000u, visit);
  }

  // The game's own image (0x82000000 + REX_IMAGE_SIZE: code, data and bss) is
  // mapped once and never freed, so it can be read while the game runs. Every
  // dialog, item array and menu row the menu patches look for is in it (their
  // log lines are the same as with the whole-memory walk); the dialogs and
  // arrays the port builds in the system heap are not looked for.
  static constexpr uint32_t kGuestImageStart = 0x82000000;
  static constexpr uint32_t kGuestImageEnd = 0x826E0000;
  template <typename Visit>
  static void ForEachImageRegion(rex::memory::Memory* mem, Visit&& visit) {
    ForEachCommittedRegionIn(mem, kGuestImageStart, kGuestImageEnd, visit);
  }

  // Finds `hex` (a byte pattern, 4-byte aligned) in the game's memory and
  // watches writes to [match, match + span) for up to 4 matches (pd_watch).
  static int WatchPattern(const std::string& hex, uint32_t span) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return 0;
    auto* mem = app->runtime()->memory();
    std::vector<uint8_t> pattern;
    for (size_t i = 0; i + 1 < hex.size(); i += 2)
      pattern.push_back(uint8_t(std::strtoul(hex.substr(i, 2).c_str(), nullptr, 16)));
    std::vector<uint32_t> found;
    ForEachCommittedRegion(mem, [&](uint32_t region, uint32_t size) {
      const uint8_t* p = mem->TranslateVirtual<uint8_t*>(region);
      if (!p || pattern.empty() || found.size() >= 4) return;
      for (uint32_t i = 0; i + pattern.size() <= size && found.size() < 4; i += 4)
        if (std::memcmp(p + i, pattern.data(), pattern.size()) == 0) found.push_back(region + i);
    });
    for (uint32_t a : found) {
      REXLOG_INFO("[watch] pattern at {:08X}", a);
      pd_watch::ArmMemoryWriteWatchRange(mem, a, a + span);
    }
    if (found.empty()) REXLOG_INFO("[watch] pattern not found");
    return int(found.size());
  }

  // Lighting capture (pd_light_capture): the game's memory as it is now, every
  // committed readable region below 0xC0000000, to userdata\captures\mem-<n>.bin
  // as records of {u32 address, u32 size, bytes} (little-endian header). Two of
  // them (lights on, lights off) diffed show what the switch changed. The game
  // keeps running while it is copied. Test copies only: never ship one.
  static void DumpGuestMemory(int index) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory() || app->config_path().empty()) return;
    auto* mem = app->runtime()->memory();
    const std::filesystem::path folder = std::filesystem::path(app->config_path()).parent_path() / "captures";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path path = folder / fmt::format("mem-{}.bin", index);
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) { REXLOG_INFO("[light_capture] could not write {}", path.string()); return; }
    constexpr uint64_t kCap = 768ull << 20;
    uint64_t total = 0;
    int regions = 0;
    ForEachCommittedRegion(mem, [&](uint32_t addr, uint32_t size) {
      if (total + size > kCap) return;
      const uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
      if (!p) return;
      const uint32_t header[2] = {addr, size};
      fwrite(header, 4, 2, f);
      fwrite(p, 1, size, f);
      total += size;
      ++regions;
    });
    fclose(f);
    REXLOG_INFO("[light_capture] memory: {} regions, {:.1f} MB to {}", regions, total / 1048576.0, path.string());
  }

  // TEMP_MENU_SCAN: manual big-endian 32-bit read, matching the pattern
  // DebugScanForMenuStrings already uses - REX_LOAD_U32 isn't usable here
  // since it expands to something relying on a `base` variable that only
  // exists inside generated DEFINE_REX_FUNC bodies, not this app-side code.
  static uint32_t ReadGuestU32(rex::memory::Memory* mem, uint32_t addr) {
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
    if (!p) return 0;
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) |
           uint32_t(p[3]);
  }

  // TEMP_MENU_SCAN: does this guest address look like a pointer into a
  // printable string in the shared UI string blob found by
  // DebugScanForMenuStrings? Used to find the extent of the pointer table by
  // walking outward from a known-good slot. Note: entries are terminated by
  // '\n' (0x0A), not '\0' - confirmed empirically (byte 13 after "Video
  // Options" is 0x0A) - this is a newline-separated text blob, not a set of
  // C strings.
  static bool LooksLikeAsciiStringPointer(rex::memory::Memory* mem, uint32_t ptr) {
    if (ptr < 0x00010000 || ptr >= 0xC0000000u) return false;
    if (!mem->LookupHeap(ptr)) return false;
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(ptr);
    if (!p) return false;
    int len = 0;
    for (; len < 256; ++len) {
      uint8_t c = p[len];
      if (c == 0 || c == '\n') break;
      if (c < 0x20 || c >= 0x7f) return false;
    }
    return len >= 1 && len < 256;
  }

  // TEMP_MENU_SCAN: F1 walks outward from the last F10 scan's pointer hits
  // to find the full extent of the shared UI string table, then dumps every
  // entry (index, address, decoded text) - including entries far from any
  // string we explicitly searched for, i.e. potentially unused/hidden menu
  // items or other screens' labels sitting in the same pooled table.
  // ---------------------------------------------------------------- menus --
  //
  // Mouse in menus (pd_menu_mouse). The game's menus are built for a pad: the
  // highlight moves a row at a time and A selects. Everything needed to point
  // at a row instead is in the menu's own state, which lives at fixed
  // addresses in this build:
  //
  //   0x82639B44  how many dialogs are open (0 = no menu on screen)
  //   0x82639B48  the dialog on top, the one being driven
  //   0x82639B4C  the rows it laid out, four bytes each: height (s16), which
  //               item the row shows (u8), block index (s8)
  //   0x82639CDC  how many rows are in that table
  //
  // A dialog carries the menu it was opened from at +0x00 (its item list is at
  // +0x08 of that, twenty bytes per item), the item the highlight is on at
  // +0x08, and its box at +0x14: x, y, width, height, then the width and
  // height of its contents. The numbers are in the menu's own 640 x 240 space
  // (wider in an ultrawide run: MenuSpaceWidth), which is stretched over the picture.
  //
  // Rows are laid out for every open dialog in one table, innermost last, so
  // the rows of the dialog on top are the last run - it starts where the row's
  // item index last goes back to 0.
  struct MenuRow {
    uint32_t item;        // guest address of the menu item this row shows
    uint32_t type;        // MENUITEMTYPE_*
    float left, right;    // the column it sits in, in the menu's own space
    float top, bottom;    // where the game draws it, scrolling included
    int32_t block;        // the item's own data (list position etc.), -1 for none
    bool focusable;       // the game's highlight can sit on it
    bool blocked = false; // a kind of row it can sit on, but the game skips this one right now
  };
  struct MenuLayout {
    uint32_t dialog;
    float x, y, width, height;
    bool dimmed;          // a dropdown is open over the dialog
    bool tabs;            // the page is one of several, with chevrons either side
    std::vector<MenuRow> rows;
  };

  // g_Vars (0x82648BF8) + 1768 is the stage being played; the title screen is
  // a stage of its own.
  static constexpr uint32_t kStageNum = 0x826492E0;
  static constexpr uint32_t kStageTitle = 90;
  // The game's own "this player is in control" flag (the decompilation's
  // g_PlayersWithControl[0]): cleared while a menu, briefing or cutscene has
  // the screen, set while the player is playing. Found by watching .bss across
  // front end and play.
  static constexpr uint32_t kPlayerHasControl = 0x82656740;

  // The menu system's state, laid out as in the N64 game (struct menu in the
  // decompilation) with this build's larger tables. Every screen of the front
  // end, the pause menus and the Combat Simulator lobby go through it:
  //   +0x4F4 depth (s16), +0x4F8 the dialog on top,
  //   +0x4FC rows: 100 x {height s16, item index u8, data block s8}, then rowend,
  //   +0x690 columns: 18 x 10 bytes {width s16, height s16, -, -, rowstart u16,
  //          row count u8, -}, then colend,
  //   +0x748 blocks: the per-item data (list scroll and selection) rows point into.
  // A dialog names its own columns (+0x04 first column, +0x05 how many), so
  // the rows that belong to the page on screen are never guessed at.
  static constexpr uint32_t kMenuBase = 0x82639650;
  // The open layers, one per level of menu (indexed by depth), 0x48 bytes
  // each: the dialogs that are pages of the same layer, then how many there
  // are and which one is showing. Pages of one layer are what the chevrons
  // either side of a dialog move between. Found by following the one other
  // place the open dialog is pointed at from; the N64's own layout does not
  // survive into this build (its layers sit where this build has zeroes).
  static constexpr uint32_t kMenuDepth = kMenuBase + 0x4F4;
  static constexpr uint32_t kMenuCurDialog = kMenuBase + 0x4F8;
  static constexpr uint32_t kMenuRows = kMenuBase + 0x4FC;
  static constexpr uint32_t kMenuRowEnd = kMenuBase + 0x68C;
  static constexpr uint32_t kMenuCols = kMenuBase + 0x690;
  static constexpr uint32_t kMenuColEnd = kMenuBase + 0x744;
  static constexpr uint32_t kMenuBlocks = kMenuBase + 0x748;
  static constexpr int kMenuRowSlots = 100;
  static constexpr int kMenuColSlots = 18;
  static constexpr int kMenuBlockSlots = 80;
  static constexpr uint32_t kMenuLayerBase = 0x826395EC;  // layer `depth` is + depth * 0x48
  static constexpr uint32_t kMenuLayerSize = 0x48;
  static constexpr uint32_t kMenuLayerCount = 0x44;  // u8 how many pages, then u8 which
  static constexpr int kMenuLayerSlots = 17;
  static uint32_t kMenuLayerAt(int32_t depth) {
    return kMenuLayerBase + uint32_t(depth) * kMenuLayerSize;
  }
  static constexpr uint32_t kMenuColSize = 10;
  // A dialog's rows start under its title strip (LINEHEIGHT + 1).
  static constexpr float kMenuTitleStrip = 12.0f;
  // The menus are drawn in a 640-wide space, and down the screen in the N64's
  // 220 lines: the whole picture, top to bottom, with no offset. In an
  // ultrawide run (pd::uw, 21:9 / 32:9) the game's screen is wider - 840 or
  // 1280 units, a unit keeping its 16:9 shape - and the menus are centred in it.
  static float MenuSpaceWidth() { return float(pd::uw::UnitsWidth()); }
  static constexpr float kMenuSpaceHeight = 220.0f;
  // A dialog box is believed only if it fits this (some sit a little lower).
  static constexpr float kMenuSaneHeight = 240.0f;

  static uint8_t ReadGuestU8(rex::memory::Memory* mem, uint32_t addr) {
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
    return p ? p[0] : 0;
  }
  static int16_t ReadGuestS16(rex::memory::Memory* mem, uint32_t addr) {
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
    return p ? int16_t((uint16_t(p[0]) << 8) | uint16_t(p[1])) : 0;
  }
  static void WriteGuestS16(rex::memory::Memory* mem, uint32_t addr, int16_t value) {
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
    if (!p) return;
    p[0] = uint8_t(uint16_t(value) >> 8);
    p[1] = uint8_t(uint16_t(value) & 0xFF);
  }

  // Is this a dialog on screen? A dialog points at the menu definition it was
  // opened from and carries a box that fits on screen.
  static bool MenuDialogLooksLive(rex::memory::Memory* mem, uint32_t dialog) {
    if (dialog < 0x82000000 || dialog >= 0x82800000) return false;
    // The definition and its item list can live anywhere in guest memory:
    // pages built at run time - Settings and the controls pages by the game,
    // Achievements, the server browser and the Online page by this port -
    // keep theirs on the heap rather than in the game's image.
    const uint32_t def = ReadGuestU32(mem, dialog + 0x00);
    if (def < 0x10000 || def >= 0xA0000000) return false;
    const uint32_t items = ReadGuestU32(mem, def + 0x08);
    if (items < 0x10000 || items >= 0xA0000000) return false;
    const int32_t x = int32_t(ReadGuestU32(mem, dialog + 0x14));
    const int32_t y = int32_t(ReadGuestU32(mem, dialog + 0x18));
    const int32_t w = int32_t(ReadGuestU32(mem, dialog + 0x1C));
    const int32_t h = int32_t(ReadGuestU32(mem, dialog + 0x20));
    if (x < 0 || y < 0 || w <= 8 || h <= 8) return false;
    const int32_t space = int32_t(MenuSpaceWidth());
    return x <= space && y <= int32_t(kMenuSaneHeight) && w <= space && h <= int32_t(kMenuSaneHeight);
  }

  // The dialog on top, or 0 when no menu is open. The depth and the row count
  // are checked with it - a dialog that has been closed still looks like a
  // dialog in memory, and acting on one of those would take the mouse away
  // from the game with no menu on screen.
  static uint32_t MenuFindDialog(rex::memory::Memory* mem) {
    const int32_t depth = int16_t(ReadGuestU32(mem, kMenuDepth) >> 16);
    if (depth <= 0 || depth > 16) return 0;
    const int32_t rowend = int32_t(ReadGuestU32(mem, kMenuRowEnd));
    if (rowend < 0 || rowend > kMenuRowSlots) return 0;
    const uint32_t dialog = ReadGuestU32(mem, kMenuCurDialog);
    return MenuDialogLooksLive(mem, dialog) ? dialog : 0;
  }

  // Rows the game itself will not leave the highlight on: greyed out (the
  // Combat Simulator lobby's Ready once pressed) or hidden. Its tick moves the
  // highlight off such a row on the next frame and plays the focus sound as it
  // does, so writing the highlight there with the pointer made the sound go
  // off over and over as the mouse moved across the row. The game answers
  // "would I skip this row?" with sub_821C1F38, which calls the row's own
  // handler, so it can only be asked on the game thread: a hook in the dialog
  // tick (sub_821C7198, via main.cpp) asks about every row and records the
  // answers here with MenuSkipNote.
  static inline std::mutex menu_skip_mutex_;
  static inline std::unordered_map<uint32_t, bool> menu_skip_;
  static inline std::unordered_map<uint32_t, std::chrono::steady_clock::time_point> menu_skip_at_;

  static bool MenuItemSkipped(uint32_t item) {
    std::lock_guard<std::mutex> lock(menu_skip_mutex_);
    auto it = menu_skip_.find(item);
    return it != menu_skip_.end() && it->second;
  }

  // Game thread, before each dialog tick: is it time to ask about this
  // dialog's rows again? (At once for a dialog not seen yet, then every 50 ms.)
  static bool MenuSkipScanWanted(uint32_t dialog) {
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(menu_skip_mutex_);
    auto it = menu_skip_at_.find(dialog);
    if (it != menu_skip_at_.end() && now - it->second < std::chrono::milliseconds(50)) return false;
    menu_skip_at_[dialog] = now;
    return true;
  }
  static void MenuSkipNote(uint32_t item, bool skipped) {
    std::lock_guard<std::mutex> lock(menu_skip_mutex_);
    menu_skip_[item] = skipped;
  }

  // Which kinds of row the game's own highlight will sit on. A menu is mostly
  // made of things that are not choices - the title, separators, the
  // description panel at the bottom of the Combat Simulator lobby - and
  // putting the highlight on one of those leaves nothing highlighted at all.
  // The numbering is the N64 game's (MENUITEMTYPE_*), which this port kept,
  // plus three of its own before the end marker.
  static bool MenuItemTakesFocus(uint32_t type) {
    switch (type) {
      case 0x00:
      case 0x01:  // label (a title, a line of text)
      case 0x06:  // objectives
      case 0x0B:  // separator
      case 0x0E:  // ranking
      case 0x12:  // model
      case 0x15:  // meter
      case 0x17:  // marquee
      case 0x1A:  // this port's own additions: panels and the end marker
      case 0x1B:
      case 0x1C:
      case 0x1D:
        return false;
      default:
        return true;
    }
  }

  // Does clicking this kind of row do something in its own right? These beat
  // the chevrons at the sides of a page; a panel of text or a picture does
  // not, so a click on the blue either side of it turns the page.
  static bool MenuItemActsOnClick(uint32_t type) {
    switch (type) {
      case 0x03:
      case 0x04:  // selectable
      case 0x08:  // slider
      case 0x09:  // checkbox
      case 0x0A:
      case 0x0C:  // dropdown
      case 0x0D:  // keyboard
      case 0x11:  // carousel
      case 0x19:  // controller
        return true;
      default:
        return false;
    }
  }

  // Items that keep a selection of their own inside them: a list, the player
  // stats list, and a dropdown while it is open.
  static bool MenuItemIsList(uint32_t type) { return type == 0x02 || type == 0x0F; }
  static constexpr uint32_t kMenuItemDropdown = 0x0C;
  static constexpr uint32_t kMenuItemSlider = 0x08;
  static constexpr uint32_t kMenuItemCarousel = 0x11;

  // Rows for a screen with no columns laid out: the choices in the menu,
  // evenly spaced down the box under its title strip.
  static void MenuRowsFromItems(rex::memory::Memory* mem, uint32_t items, MenuLayout* out) {
    constexpr int kMaxItems = 40;
    std::vector<uint32_t> choices;
    for (int i = 0; i < kMaxItems; ++i) {
      const uint32_t item = items + uint32_t(i) * 20;
      const uint32_t type = ReadGuestU32(mem, item) >> 24;
      if (type == 0x1D || type == 0x00) break;
      if (MenuItemTakesFocus(type)) choices.push_back(item);
    }
    if (choices.empty()) return;
    const float top = out->y + kMenuTitleStrip;
    const float height = (out->height - kMenuTitleStrip) / float(choices.size());
    for (size_t i = 0; i < choices.size(); ++i) {
      out->rows.push_back({choices[i], ReadGuestU32(mem, choices[i]) >> 24, out->x,
                           out->x + out->width, top + height * float(i),
                           top + height * float(i + 1), -1, true, false});
    }
  }

  // Fills in the dialog on top and every row it shows, placed exactly where
  // the game draws them: the same walk as its renderer (dialog_render in the
  // decompilation) - column by column from the dialog's left edge, the last
  // column stretched to the box, rows stacked under the title strip and moved
  // by the dialog's scroll, rows scrolled out of the box left out. Returns
  // false when no menu is open; every field is checked before it is used.
  static bool MenuMouseLayout(rex::memory::Memory* mem, MenuLayout* out) {
    if (!mem) return false;
    const uint32_t dialog = MenuFindDialog(mem);
    if (!dialog) return false;
    const uint32_t def = ReadGuestU32(mem, dialog + 0x00);
    const uint32_t items = ReadGuestU32(mem, def + 0x08);

    const int32_t x = int32_t(ReadGuestU32(mem, dialog + 0x14));
    const int32_t y = int32_t(ReadGuestU32(mem, dialog + 0x18));
    const int32_t w = int32_t(ReadGuestU32(mem, dialog + 0x1C));
    const int32_t h = int32_t(ReadGuestU32(mem, dialog + 0x20));
    out->dialog = dialog;
    out->x = float(x);
    out->y = float(y);
    out->width = float(w);
    out->height = float(h);
    out->dimmed = ReadGuestU32(mem, dialog + 0x0C) != 0;
    out->rows.clear();

    // Pages that are one of a set (How To Play, the briefing screens) show a
    // chevron either side, and the pad moves between them with left and right.
    const int32_t depth = int16_t(ReadGuestU32(mem, kMenuDepth) >> 16);
    const uint32_t layer = kMenuLayerAt(depth);
    const int siblings = int8_t(ReadGuestU8(mem, layer + kMenuLayerCount));
    const int cursibling = int8_t(ReadGuestU8(mem, layer + kMenuLayerCount + 1));
    out->tabs = siblings >= 2 && siblings <= kMenuLayerSlots && cursibling >= 0 &&
                cursibling < siblings &&
                ReadGuestU32(mem, layer + uint32_t(cursibling) * 4) == dialog;

    const int colstart = ReadGuestU8(mem, dialog + 0x04);
    const int numcols = ReadGuestU8(mem, dialog + 0x05);
    const int32_t colend = int32_t(ReadGuestU32(mem, kMenuColEnd));
    const int32_t rowend = int32_t(ReadGuestU32(mem, kMenuRowEnd));
    if (numcols <= 0 || colend <= 0 || colend > kMenuColSlots || colstart + numcols > colend ||
        rowend <= 0) {
      MenuRowsFromItems(mem, items, out);
      return true;
    }

    const int32_t scroll = int32_t(ReadGuestU32(mem, dialog + 0x64));
    const float view_top = float(y) + kMenuTitleStrip;
    const float view_bottom = float(y + h);
    float curx = float(x);
    int32_t sumwidth = 0;
    for (int c = 0; c < numcols; ++c) {
      const uint32_t col = kMenuCols + uint32_t(colstart + c) * kMenuColSize;
      const int32_t colwidth = ReadGuestS16(mem, col + 0);
      const int rowstart = uint16_t(ReadGuestS16(mem, col + 6));
      const int numrows = ReadGuestU8(mem, col + 8);
      int32_t width = colwidth;
      sumwidth += colwidth;
      if (c == numcols - 1 && sumwidth < w - 2) width += (w - 2) - sumwidth;

      float cury = view_top + float(scroll);
      for (int r = 0; r < numrows; ++r) {
        const int index = rowstart + r;
        if (index < 0 || index >= rowend || index >= kMenuRowSlots) break;
        const uint32_t word = ReadGuestU32(mem, kMenuRows + uint32_t(index) * 4);
        const float row_h = float(int16_t(word >> 16));
        const uint32_t item = items + ((word >> 8) & 0xFF) * 20;
        const int32_t block = int8_t(word & 0xFF);
        const bool on_screen = row_h > 0.0f && cury + row_h >= view_top && cury <= view_bottom;
        if (on_screen) {
          const uint32_t type = ReadGuestU32(mem, item) >> 24;
          const bool kind_ok = MenuItemTakesFocus(type);
          const bool blocked = kind_ok && MenuItemSkipped(item);
          out->rows.push_back({item, type, curx, curx + float(width), cury, cury + row_h,
                               block >= 0 && block < kMenuBlockSlots ? block : -1,
                               kind_ok && !blocked, blocked});
        }
        cury += row_h;
      }
      curx += float(colwidth);
    }
    return true;  // a menu is open; it may have no rows the pointer can use
  }

  // The chevrons sit just outside the box, halfway down it (menu_render_dialog
  // draws them at the left and right edges). Their hit areas are a good deal
  // bigger than the marks themselves, and reach over the page title printed
  // sideways beside them, which reads as part of the same control.
  static int MenuTabArrowAt(const MenuLayout& layout, float px, float py) {
    if (!layout.tabs) return 0;
    // Well beyond the marks themselves: the strip they sit in, the sideways
    // page title beside them, and a good way into the panel, since that empty
    // blue margin either side of the text is where a hand naturally goes.
    // Rows that do something when clicked still win (MenuItemActsOnClick).
    constexpr float kOut = 50.0f;
    constexpr float kIn = 70.0f;
    constexpr float kTall = 60.0f;
    const float middle = layout.y + layout.height * 0.5f;
    if (py < middle - kTall || py > middle + kTall) return 0;
    if (px >= layout.x - kOut && px < layout.x + kIn) return -1;
    if (px > layout.x + layout.width - kIn && px <= layout.x + layout.width + kOut) return 1;
    return 0;
  }

  // The chevron itself and a margin round it: here the chevron wins even over a
  // row that acts on a click. Rows reach the box's edges, so a click on the
  // inner half of a chevron used to select the row beside it instead (the
  // pause menu's Leaderboards, user 2026-10-27). The rows' text starts about
  // 55 units in, well clear of this.
  static bool MenuTabArrowCoreAt(const MenuLayout& layout, float px, float py) {
    constexpr float kCoreIn = 32.0f;
    if (MenuTabArrowAt(layout, px, py) == 0) return false;
    return px < layout.x + kCoreIn || px > layout.x + layout.width - kCoreIn;
  }

  // The focusable row under a point, or -1. Inside a column, a point in the
  // gap between two rows (a separator, a label) goes to the nearer one, so the
  // highlight does not flicker off as the pointer crosses a thin line.
  // A carousel - the body and head on the Combat Simulator's Character page,
  // and anything else that steps through choices - draws an arrow at each end
  // of its row (menuitem_carousel_render), right on the box's border. Clicks
  // used to count only inside the row and within 30 units of its end, so a
  // click on an arrow, or just past one, often did nothing (user, 2026-10-25).
  // Each arrow now takes the outer quarter of its row, a margin outside the
  // box, and a little above and below the row. Returns -1 (left), 1 (right) or
  // 0, and the carousel row in *row_index.
  static constexpr float kCarouselEndShare = 0.25f;  // of the row's width
  static constexpr float kCarouselEndMin = 30.0f;
  static constexpr float kCarouselOutside = 24.0f;   // beyond the box edge
  static constexpr float kCarouselReach = 6.0f;      // above and below the row
  static int CarouselArrowAt(const MenuLayout& layout, float px, float py, int* row_index) {
    int best = -1;
    int best_side = 0;
    float best_distance = kCarouselReach + 0.001f;
    for (size_t i = 0; i < layout.rows.size(); ++i) {
      const MenuRow& row = layout.rows[i];
      if (!row.focusable || row.type != kMenuItemCarousel) continue;
      const float ends = std::max(kCarouselEndMin, (row.right - row.left) * kCarouselEndShare);
      int side = 0;
      if (px >= row.left - kCarouselOutside && px <= row.left + ends) {
        side = -1;
      } else if (px >= row.right - ends && px <= row.right + kCarouselOutside) {
        side = 1;
      }
      if (side == 0) continue;
      const float distance = py < row.top ? row.top - py : (py > row.bottom ? py - row.bottom : 0.0f);
      if (distance < best_distance) {
        best_distance = distance;
        best = int(i);
        best_side = side;
      }
    }
    if (row_index) *row_index = best;
    return best >= 0 ? best_side : 0;
  }

  static int MenuRowAt(const MenuLayout& layout, float px, float py) {
    if (px < layout.x || px > layout.x + layout.width || py < layout.y ||
        py > layout.y + layout.height) {
      return -1;
    }
    constexpr float kGapReach = 6.0f;
    int best = -1;
    float best_distance = kGapReach;
    for (size_t i = 0; i < layout.rows.size(); ++i) {
      const MenuRow& row = layout.rows[i];
      if (row.blocked && px >= row.left && px < row.right && py >= row.top && py < row.bottom) {
        return -1;  // pointing at a row the game skips: highlight nothing, not its neighbour
      }
      if (!row.focusable || px < row.left || px >= row.right) continue;
      if (py >= row.top && py < row.bottom) return int(i);
      const float distance = py < row.top ? row.top - py : py - row.bottom;
      if (distance < best_distance) {
        best_distance = distance;
        best = int(i);
      }
    }
    return best;
  }

  // A list's own state, in the data block its row points at (the N64's
  // menuitemdata_list): how far it has scrolled, the entry selected, where it
  // is scrolling to, and how tall its window is.
  struct MenuListState {
    uint32_t at;
    int16_t curoffsety, index, targetoffsety, viewheight;
  };
  static bool MenuReadList(rex::memory::Memory* mem, const MenuRow& row, MenuListState* out) {
    if (row.block < 0) return false;
    out->at = kMenuBlocks + uint32_t(row.block) * 4;
    out->curoffsety = ReadGuestS16(mem, out->at + 0);
    out->index = ReadGuestS16(mem, out->at + 2);
    out->targetoffsety = ReadGuestS16(mem, out->at + 4);
    out->viewheight = ReadGuestS16(mem, out->at + 6);
    return out->index >= 0 && out->viewheight > 0 && out->viewheight <= 480;
  }

  // Does this list stay put, so that pointing at an entry means anything?
  // Every list keeps its selection in the middle of its window and scrolls the
  // entries past it, so on all but one kind the entry under the pointer moves
  // the moment anything is selected. The exception is a dropdown whose options
  // all fit: the game holds its scroll at the top end, which its target offset
  // gives away - it stays at the halfway mark whichever option is picked. (A
  // plain list is never still: its target is simply where its selection is,
  // which can equal that mark by chance.)
  static bool MenuListStandsStill(const MenuListState& list, int line, bool dropdown) {
    if (!dropdown) return false;
    const int halfheight = (list.viewheight / 2) / line * line;
    return list.targetoffsety == halfheight;
  }

  // Which entry of a list is under the pointer, or -1. Entries are drawn one
  // line apart, the list scrolled so that entry `i` sits at
  //   top + halfheight - curoffsety + i * line
  // (menuitem_list_render). An open dropdown is the same list drawn over the
  // dialog, starting a line under its row or pulled up to fit the box
  // (menuitem_dropdown_overlay). A line is 12 units in this version (11 on
  // the N64) unless the list says otherwise, which it shows by how far down
  // its selection sits.
  static int MenuListEntryAt(rex::memory::Memory* mem, const MenuLayout& layout,
                             const MenuRow& row, bool dropdown, float py) {
    MenuListState list;
    if (!MenuReadList(mem, row, &list)) return -1;
    int line = 12;
    if (!dropdown && list.index > 0 && list.targetoffsety > 0 &&
        list.targetoffsety % list.index == 0) {
      const int guess = list.targetoffsety / list.index;
      if (guess >= 8 && guess <= 40) line = guess;
    }
    float top = row.top;
    if (dropdown) {
      top = row.top + 1.0f;
      if (top + float(list.viewheight) > layout.y + layout.height + 2.0f) {
        top = layout.y + layout.height - float(list.viewheight) + 2.0f;
      }
    }
    if (py < top || py >= top + float(list.viewheight)) return -1;
    const int halfheight = (list.viewheight / 2) / line * line;
    if (!MenuListStandsStill(list, line, dropdown)) return -1;
    // A plain list is placed by its selection (its target is exactly where the
    // selection sits, group headings included); a dropdown's target is held
    // inside its ends, so it is placed from the top.
    float entry0 = top + float(halfheight) - float(list.curoffsety);
    int base = 0;
    if (!dropdown) {
      entry0 += float(list.targetoffsety);
      base = list.index;
    }
    const int entry = base + int(std::floor((py - entry0) / float(line)));
    if (entry < 0) return -1;
    if (dropdown && list.viewheight % line == 0 && entry >= list.viewheight / line &&
        list.curoffsety == list.targetoffsety) {
      // The whole list fits its window, so this is past the last entry.
      return -1;
    }
    return entry;
  }

  // The picture's place in the window: the presenter fits it whole, with bars
  // where the shapes differ (Aspect Ratio 4:3, 16:9 on an ultrawide screen, or
  // a 21:9 / 32:9 picture in a narrower window). Its shape is this run's: an
  // ultrawide one is fixed for the run (pd::uw), 4:3 / 16:9 follow the row live.
  struct PictureRect {
    float x, y, w, h;
  };
  static PictureRect PicturePixels(const ImGuiIO& io) {
    const float aspect = pd::uw::Active() ? pd::uw::FrameAspect() : PdAspect43() ? 4.0f / 3.0f : 16.0f / 9.0f;
    const float win_w = io.DisplaySize.x, win_h = io.DisplaySize.y;
    if (win_w <= 0.0f || win_h <= 0.0f) return {0.0f, 0.0f, win_w, win_h};
    if (win_w / win_h > aspect) {
      const float w = win_h * aspect;
      return {(win_w - w) * 0.5f, 0.0f, w, win_h};
    }
    const float h = win_w / aspect;
    return {0.0f, (win_h - h) * 0.5f, win_w, h};
  }

  // Menu space to window pixels, for drawing the pointer: the menus span the
  // picture, 640 across (840 / 1280 in an ultrawide run) and 220 down.
  static float MenuPixelsY(const ImGuiIO& io, float menu_y) {
    const PictureRect pic = PicturePixels(io);
    return pic.y + pic.h * menu_y / kMenuSpaceHeight;
  }

  static ImVec2 MenuCursorPixels(const ImGuiIO& io) {
    const PictureRect pic = PicturePixels(io);
    return ImVec2(pic.x + menu_cursor_x_ * pic.w / MenuSpaceWidth(),
                  MenuPixelsY(io, menu_cursor_y_));
  }

  // The menus are driven by the mouse but the game draws no pointer, so this
  // draws one: the usual arrow, outlined so it shows against both the bright
  // and the dark parts of a menu.
  static void DrawMenuCursor() {
    ImGuiIO& io = ImGui::GetIO();
    // Keep the pointer's speed the same across and down: a menu unit is a
    // different number of pixels each way, depending on the window's shape.
    {
      const PictureRect pic = PicturePixels(io);
      if (pic.w > 0.0f && pic.h > 0.0f) {
        menu_dy_scale_.store((pic.w / MenuSpaceWidth()) / (pic.h / kMenuSpaceHeight));
      }
    }
    if (!menu_mouse_active_) return;
    const ImVec2 at = MenuCursorPixels(io);
    const float scale = io.DisplaySize.y / 720.0f;
    const float w = 11.0f * scale;
    const float h = 18.0f * scale;
    ImDrawList* draw = ImGui::GetForegroundDrawList();

    const ImVec2 tip(at.x, at.y);
    const ImVec2 left(at.x, at.y + h);
    const ImVec2 right(at.x + w, at.y + h * 0.72f);
    draw->AddTriangleFilled(tip, left, right, IM_COL32(255, 255, 255, 235));
    draw->AddTriangle(tip, left, right, IM_COL32(0, 0, 0, 200), 1.5f * scale);

    // TEMP_MENU_MOUSE: with developer hotkeys on, outline the box and every
    // row the pointer can use, the one under it in green, to check the maths
    // against what the game drew.
    if (REXCVAR_GET(pd_dev_hotkeys) && menu_layout_.dialog) {
      const float sx = io.DisplaySize.x / MenuSpaceWidth();
      draw->AddRect(ImVec2(menu_layout_.x * sx, MenuPixelsY(io, menu_layout_.y)),
                    ImVec2((menu_layout_.x + menu_layout_.width) * sx,
                           MenuPixelsY(io, menu_layout_.y + menu_layout_.height)),
                    IM_COL32(255, 80, 80, 200), 0.0f, 0, 2.0f);
      if (menu_layout_.tabs) {
        const float middle = menu_layout_.y + menu_layout_.height * 0.5f;
        for (int side = -1; side <= 1; side += 2) {
          const float near_x = side < 0 ? menu_layout_.x - 26.0f : menu_layout_.x + menu_layout_.width;
          draw->AddRect(ImVec2(near_x * sx, MenuPixelsY(io, middle - 30.0f)),
                        ImVec2((near_x + 26.0f) * sx, MenuPixelsY(io, middle + 30.0f)),
                        IM_COL32(120, 180, 255, 160), 0.0f, 0, 1.5f);
        }
      }
      for (size_t i = 0; i < menu_layout_.rows.size(); ++i) {
        const MenuRow& row = menu_layout_.rows[i];
        if (!row.focusable) continue;
        if (row.type == kMenuItemCarousel) {
          const float ends = std::max(kCarouselEndMin, (row.right - row.left) * kCarouselEndShare);
          for (int side = 0; side < 2; ++side) {
            const float x0 = side ? row.right - ends : row.left - kCarouselOutside;
            const float x1 = side ? row.right + kCarouselOutside : row.left + ends;
            draw->AddRect(ImVec2(x0 * sx, MenuPixelsY(io, row.top - kCarouselReach)),
                          ImVec2(x1 * sx, MenuPixelsY(io, row.bottom + kCarouselReach)),
                          IM_COL32(120, 180, 255, 160), 0.0f, 0, 1.5f);
          }
        }
        const bool hot = int(i) == menu_hover_row_;
        draw->AddRect(ImVec2(row.left * sx + 2.0f, MenuPixelsY(io, row.top) + 1.0f),
                      ImVec2(row.right * sx - 2.0f, MenuPixelsY(io, row.bottom) - 1.0f),
                      hot ? IM_COL32(80, 255, 80, 220) : IM_COL32(255, 220, 80, 120), 0.0f, 0,
                      hot ? 2.0f : 1.0f);
      }
    }
  }

  // Cutscenes: left click and the pad's A skip them too, as START (Enter, or
  // the pad's START) does. In a cutscene g_Vars+1788 (the N64's in_cutscene)
  // is set and the tick mode (g_Vars+1228) is 6; in play and in the pause menu
  // they are 0 and 1, so there a click still fires and A does what it does.
  // A press counts only if it starts during the cutscene (a click held from
  // the menu that started the mission does not skip its intro). The title and
  // its attract film have their own rule (TickMenuMouse).
  static constexpr uint32_t kInCutscene = 0x82648BF8 + 1788;
  static constexpr uint32_t kTickMode = 0x82648BF8 + 1228;
  static constexpr uint32_t kTickModeCutscene = 6;
  // g_Vars.tickmode values (the decompilation's TICKMODE_*): 1 is ordinary
  // play; 7 (AUTOWALK) is the game walking the player itself, as in the Duel's
  // paces, where it replaces the stick's turn and pitch with its own.
  static constexpr uint32_t kTickModeNormal = 1;
  static constexpr uint32_t kTickModeAutowalk = 7;
  // True while the game takes the player's turn and pitch from the stick
  // (tick mode NORMAL). Logs each change of tick mode (a handful per mission).
  static bool PlayerSteersView(rex::memory::Memory* mem) {
    static std::atomic<uint32_t> last{0xFFFFFFFF};
    const uint32_t mode = ReadGuestU32(mem, kTickMode);
    if (last.exchange(mode) != mode) {
      REXLOG_INFO("[input] tick mode {}{}", mode,
                  mode == kTickModeNormal     ? " (play: mouse aims)"
                  : mode == kTickModeAutowalk ? " (the game walks the player: no mouse look)"
                  : mode == kTickModeCutscene ? " (cutscene)"
                                              : "");
    }
    return mode == kTickModeNormal;
  }
  static void TickCutsceneSkip() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    static bool lmb_was_down = true, pad_a_was_down = true;
    const uint32_t stage = ReadGuestU32(mem, kStageNum);
    if (stage != kStageTitle) PlayerSteersView(mem);  // logs tick mode changes, whatever the input
    const bool cutscene = app->HasWindowFocus() && stage != kStageTitle && !menu_attract_ &&
                          ReadGuestU32(mem, kInCutscene) != 0 &&
                          ReadGuestU32(mem, kTickMode) == kTickModeCutscene;
    if (!cutscene) {
      lmb_was_down = pad_a_was_down = true;  // to count, a press starts in the cutscene
      return;
    }
    const bool lmb = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    bool pad_a = false;
    for (DWORD i = 0; i < 4 && !pad_a; ++i) {
      XINPUT_STATE state{};
      pad_a = XInputGetState(i, &state) == ERROR_SUCCESS && (state.Gamepad.wButtons & XINPUT_GAMEPAD_A);
    }
    if ((lmb && !lmb_was_down) || (pad_a && !pad_a_was_down)) {
      namespace mnk = rex::input::mnk;
      mnk::MnkInputDriver::InjectButtons(0x0010, 90);   // X_INPUT_GAMEPAD_START
      mnk::MnkInputDriver::InjectPadKeystroke(0x5814);  // pad START
      REXLOG_INFO("[cutscene] {} skips (stage {})", lmb && !lmb_was_down ? "left click" : "pad A", stage);
    }
    lmb_was_down = lmb;
    pad_a_was_down = pad_a;
  }

  // Runs once per drawn frame. One set of rules for every menu that goes
  // through the game's menu system:
  //   pointer over a row      -> that row is highlighted (only when the mouse
  //                              moves, so keys and pads keep working)
  //   pointer over a list     -> the entry under it is selected
  //   left click              -> select what is under the pointer (A)
  //   right click             -> back (B); Esc does the same (input driver)
  //   wheel                   -> selection up / down, a step per notch
  // Does nothing at all while no menu is open, so playing is untouched.
  static void TickMenuMouse() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    namespace mnk = rex::input::mnk;

    if (!REXCVAR_GET(pd_menu_mouse)) {
      if (menu_mouse_active_) {
        menu_mouse_active_ = false;
        mnk::MnkInputDriver::SetMenuMouseMode(false);
      }
      return;
    }

    MenuLayout layout = {0, 0.0f, 0.0f, 0.0f, 0.0f, false, false, {}};
    const bool open = MenuMouseLayout(mem, &layout);
    const auto now = std::chrono::steady_clock::now();
    if (open) {
      menu_open_at_ = now;
      menu_ever_open_ = true;
      if (institute_menu_pending_.exchange(false)) REXLOG_INFO("[input] a menu opened: mouse aim allowed again");
    }
    if (!open) {
      // Menus swap dialogs as you move through them, and for a frame or two
      // there may be nothing to find. Hold on to the mouse briefly so a click
      // in that gap still goes to the menu rather than to the game.
      if (menu_mouse_active_ && now - menu_open_at_ < std::chrono::milliseconds(250)) return;
      if (menu_mouse_active_) {
        menu_mouse_active_ = false;
        mnk::MnkInputDriver::SetMenuMouseMode(false);
      }
      // "Press START To Play" has no menu of its own, and reaching for a key
      // to get past it with a mouse in hand is a nuisance, so a left click is
      // START there, and during the attract film the title plays behind it.
      //
      // Telling that film from someone actually playing takes a little care:
      // it runs a real stage with a real player, exactly like a mission. What
      // separates them is how they were reached - a mission is always started
      // from a menu, the film is not. So the film is "still showing" until a
      // menu opens, and only then does a click stop being START (it would
      // pause the game on every shot otherwise).
      const uint32_t stage = ReadGuestU32(mem, kStageNum);
      if (stage == kStageTitle) menu_attract_ = true;
      const bool front_end = stage == kStageTitle || menu_attract_;
      const bool focused = app->HasWindowFocus();
      const bool lmb = focused && front_end && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
      const bool any_key = TitleAnyKeyPressed(focused && front_end);
      if ((lmb && !menu_lmb_was_down_) || any_key) {
        title_start_pressed_ = true;  // the version label goes (DrawTitleVersion)
        mnk::MnkInputDriver::InjectButtons(0x0010, 90);   // X_INPUT_GAMEPAD_START
        mnk::MnkInputDriver::InjectPadKeystroke(0x5814);  // pad START
      }
      menu_lmb_was_down_ = lmb;
      menu_rmb_was_down_ = false;
      return;
    }

    const uint32_t focus = ReadGuestU32(mem, layout.dialog + 0x08);
    menu_attract_ = false;
    if (!menu_mouse_active_) {
      menu_mouse_active_ = true;
      mnk::MnkInputDriver::SetMenuMouseMode(true);
      // Start the pointer on the row the pad left the highlight on, so it does
      // not jump somewhere else the moment a menu opens.
      menu_cursor_x_ = layout.x + layout.width * 0.5f;
      menu_cursor_y_ = layout.y + layout.height * 0.5f;
      for (const MenuRow& row : layout.rows) {
        if (row.item == focus && row.focusable) {
          menu_cursor_x_ = (row.left + row.right) * 0.5f;
          menu_cursor_y_ = (row.top + row.bottom) * 0.5f;
          break;
        }
      }
      menu_wheel_.store(0);
      menu_list_steps_ = 0;
      menu_slider_drag_ = false;
      menu_slider_paying_ = false;
      menu_slider_close_ = false;
      menu_slider_owed_ = 0.0f;
      // Buttons already down (the click that opened this menu) are not clicks.
      menu_lmb_was_down_ = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
      menu_rmb_was_down_ = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    }

    // Motion collected by OnMouseLookDelta while a menu is open. Whether the
    // mouse moved at all matters: the highlight follows the pointer only when
    // the pointer moves, so pressing W or S (or a pad) moves it and it stays
    // there. Writing the pointer's row every frame would undo every key press
    // the moment it happened.
    bool pointer_moved = false;
    float moved_dx = 0.0f;
    {
      std::lock_guard<std::mutex> lock(net_look_mutex_);
      pointer_moved = menu_cursor_dx_ != 0.0f || menu_cursor_dy_ != 0.0f;
      moved_dx = menu_cursor_dx_;
      menu_cursor_x_ += menu_cursor_dx_;
      menu_cursor_y_ += menu_cursor_dy_;
      menu_cursor_dx_ = 0.0f;
      menu_cursor_dy_ = 0.0f;
    }
    // The pointer goes anywhere on screen, like a pointer should.
    menu_cursor_x_ = std::clamp(menu_cursor_x_, 0.0f, MenuSpaceWidth() - 1.0f);
    menu_cursor_y_ = std::clamp(menu_cursor_y_, 0.0f, kMenuSpaceHeight - 1.0f);

    // The row the highlight is on, and whether it keeps a list of its own that
    // is taking the input: a list page's list, or a dropdown that is open.
    int focus_row = -1;
    for (size_t i = 0; i < layout.rows.size(); ++i) {
      if (layout.rows[i].item == focus) focus_row = int(i);
    }
    const uint32_t focus_type = focus_row >= 0 ? ReadGuestU32(mem, focus) >> 24 : 0;
    const bool dropdown_open = layout.dimmed && focus_type == kMenuItemDropdown;
    const bool slider_active = layout.dimmed && focus_type == kMenuItemSlider;
    const bool focus_is_list = MenuItemIsList(focus_type) || dropdown_open;

    const int hovered =
        (dropdown_open || slider_active) ? -1 : MenuRowAt(layout, menu_cursor_x_, menu_cursor_y_);
    const uint32_t hovered_type = hovered >= 0 ? layout.rows[size_t(hovered)].type : 0;

    // ---- pointing ---------------------------------------------------------
    // Highlight the row under the pointer; over a list (or an open dropdown)
    // select the entry under it too. A list centres its selection as it
    // scrolls, which moves the entries under a pointer that has not moved, so
    // a new entry is only taken once the list has finished moving.
    int list_row = -1;
    if (dropdown_open) {
      list_row = focus_row;
    } else if (hovered >= 0 && MenuItemIsList(hovered_type)) {
      list_row = hovered;
    } else if (hovered < 0 && focus_is_list) {
      // Pages built around one list (the weapons and people pages of How To
      // Play) fill the rest of the box with a picture and a description, and
      // there is nothing else to point at. The list follows the mouse there
      // wherever the pointer happens to be.
      list_row = focus_row;
    }
    // Achievements and Keyboard & Mouse are long columns of rows that scroll
    // whenever the highlight reaches their top or bottom row, so a pointer
    // resting there kept them scrolling and the rows between were hard to pick.
    // There only the wheel, keys and pad move the highlight (user, 2026-10-27);
    // a click still acts on the row it is on.
    const uint32_t page_def = ReadGuestU32(mem, layout.dialog);
    const bool wheel_only_page = page_def != 0 && (page_def == achievements_dialog_ ||
                                                   page_def == pc_controls_dialog_);
    if (pointer_moved) {
      if (hovered >= 0 && !dropdown_open && !wheel_only_page) {
        const uint32_t item = layout.rows[size_t(hovered)].item;
        if (focus != item) WriteGuestU32(mem, layout.dialog + 0x08, item);
      }
      MenuListState list;
      if (list_row >= 0 && MenuReadList(mem, layout.rows[size_t(list_row)], &list)) {
        const int entry =
            list.curoffsety == list.targetoffsety
                ? MenuListEntryAt(mem, layout, layout.rows[size_t(list_row)], dropdown_open,
                                  menu_cursor_y_)
                : -1;
        if (entry >= 0 && entry != list.index) {
          // A list that stands still: take the entry the pointer is on. The
          // list's own tick keeps it in range and confirms it on A.
          WriteGuestS16(mem, list.at + 2, int16_t(entry));
        }
        // A list that scrolls keeps its selection in the middle of its window,
        // so there is nothing under the pointer to point at and moving the
        // mouse leaves it alone. The wheel steps it instead (below), which is
        // what the weapons and people pages of How To Play use.
      }
    }

    // Steps waiting to go into a list, one at a time: they are given to the
    // game as pad presses so it scrolls, plays its sound and tells the page
    // which entry is now picked (the model and description on the weapons
    // page come from that).
    if (menu_list_steps_ != 0 && now >= menu_list_step_at_) {
      const bool down = menu_list_steps_ > 0;
      menu_list_steps_ += down ? -1 : 1;
      // Far enough apart that the game sees each one as its own press: it
      // reads the pad once a frame, so the gap between holds has to last
      // several frames. Closer together and it reads a queue of steps as one
      // press being held, which it answers with its own slow key repeat.
      menu_list_step_at_ = now + std::chrono::milliseconds(120);
      mnk::MnkInputDriver::InjectStick(0, int16_t(down ? -32000 : 32000), 50);
    }

    // ---- dragging a slider -------------------------------------------------
    // A slider only moves while it is the thing taking the input - press A on
    // it and the dialog dims, exactly as the pad does - and its value lives
    // inside the game's own handler, out of reach. So a click opens it and
    // holding the button turns sideways movement of the mouse into the stick,
    // which is what moves the marker; letting go closes it again. The stick is
    // pushed as far as the mouse is moving, so a nudge is a nudge and a sweep
    // is a sweep.
    // The game reads the stick as a speed, not a place, and that speed has a
    // ceiling: a quick sweep of the hand asks for more travel than the slider
    // can make while the hand is moving, so it used to fall short - the same
    // sweep moved it half as far as a slow one. What the mouse asked for is
    // therefore kept as a debt in menu_slider_owed_ and paid off over the
    // frames that follow, as fast as the game will take it, so a movement
    // always ends up worth the same whatever speed it was made at.
    constexpr float kFullTilt = 3.9f;      // menu units of mouse per frame, flat out
    constexpr float kDeadzone = 7000.0f;   // under this the game ignores the stick
    if (menu_slider_drag_ && slider_active && moved_dx != 0.0f) {
      menu_slider_owed_ += moved_dx;
      menu_slider_moved_ = true;
    }
    if (slider_active && (menu_slider_drag_ || menu_slider_paying_)) {
      const float seconds =
          std::chrono::duration<float>(now - menu_slider_paid_at_).count();
      menu_slider_paid_at_ = now;
      const float frames = std::clamp(seconds, 0.005f, 0.05f) * 60.0f;
      const float most = kFullTilt * frames;
      const float owed = std::fabs(menu_slider_owed_);
      const float pay = std::min(owed, most);
      if (pay > 0.05f) {
        const float push = kDeadzone + (32000.0f - kDeadzone) * (pay / most);
        const int hold = int(frames * 16.6f) + 20;
        mnk::MnkInputDriver::InjectStick(
            int16_t(menu_slider_owed_ < 0.0f ? -push : push), 0, hold);
        menu_slider_owed_ -= menu_slider_owed_ < 0.0f ? -pay : pay;
      } else {
        menu_slider_owed_ = 0.0f;
      }
    }

    // ---- buttons ----------------------------------------------------------
    // Both ways: the pad state for the menus that read it, and a keystroke for
    // the screens that read those instead.
    const bool focused = app->HasWindowFocus();
    const bool lmb_now = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    const bool rmb_now = focused && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    if (lmb_now && !menu_lmb_was_down_) {
      // A click selects what is under the pointer. Over a row, make sure that
      // row is the one highlighted first (the mouse may not have moved since
      // a key moved the highlight). Pages the pointer cannot see into - one
      // big panel with no rows, an open dropdown - take the click as it is.
      bool press = true;
      bool has_rows = false;
      for (const MenuRow& row : layout.rows) has_rows = has_rows || row.focusable;
      const bool row_wins = hovered >= 0 && MenuItemActsOnClick(hovered_type) &&
                            !MenuTabArrowCoreAt(layout, menu_cursor_x_, menu_cursor_y_);
      const int arrow = (dropdown_open || slider_active || row_wins)
                            ? 0
                            : MenuTabArrowAt(layout, menu_cursor_x_, menu_cursor_y_);
      if (slider_active || (hovered >= 0 && hovered_type == kMenuItemSlider)) {
        // A slider takes the button for as long as it is held: pressing opens
        // it if it was shut, dragging moves it, and letting go settles it.
        // Pressing and letting go without moving is a plain click, which
        // opens a shut slider and shuts an open one.
        menu_slider_drag_ = true;
        menu_slider_moved_ = false;
        menu_slider_was_open_ = slider_active;
        menu_slider_owed_ = 0.0f;
        menu_slider_paying_ = false;
        menu_slider_paid_at_ = now;
      }
      // A carousel arrow (CarouselArrowAt) is the pad's left or right on its
      // row. Its area reaches past the box, so outside the box a page chevron
      // there wins.
      int carousel = 0;
      if (!dropdown_open && !slider_active && (hovered < 0 || hovered_type == kMenuItemCarousel)) {
        int carousel_row = -1;
        carousel = CarouselArrowAt(layout, menu_cursor_x_, menu_cursor_y_, &carousel_row);
        const bool outside_box = menu_cursor_x_ < layout.x || menu_cursor_x_ > layout.x + layout.width;
        if (carousel != 0 && outside_box &&
            MenuTabArrowAt(layout, menu_cursor_x_, menu_cursor_y_) != 0) {
          carousel = 0;
        }
        if (carousel != 0) {
          WriteGuestU32(mem, layout.dialog + 0x08, layout.rows[size_t(carousel_row)].item);
        }
      }
      if (carousel != 0) {
        mnk::MnkInputDriver::InjectStick(int16_t(carousel > 0 ? 32000 : -32000), 0, 90);
        press = false;
      } else if (arrow != 0) {
        // A chevron: the page either side, as left and right do on the pad.
        mnk::MnkInputDriver::InjectStick(int16_t(arrow > 0 ? 32000 : -32000), 0, 90);
        press = false;
      } else if (slider_active) {
        press = false;  // settled when the button is let go
      } else if (!dropdown_open && has_rows) {
        if (hovered >= 0) {
          WriteGuestU32(mem, layout.dialog + 0x08, layout.rows[size_t(hovered)].item);
        } else {
          press = false;  // a click on nothing does nothing
        }
      }
      if (press) {
        mnk::MnkInputDriver::InjectButtons(0x1000, 20);   // X_INPUT_GAMEPAD_A
        mnk::MnkInputDriver::InjectPadKeystroke(0x5800);  // pad A
      }
    }
    if (rmb_now && !menu_rmb_was_down_) {
      if (slider_active) {
        // Back out of a slider rather than out of the page it is on: the game
        // leaves a slider the same way it entered, with A.
        menu_slider_drag_ = false;
        mnk::MnkInputDriver::InjectButtons(0x1000, 20);
        mnk::MnkInputDriver::InjectPadKeystroke(0x5800);
      } else {
        mnk::MnkInputDriver::InjectButtons(0x2000, 20);   // X_INPUT_GAMEPAD_B
        mnk::MnkInputDriver::InjectPadKeystroke(0x5801);  // pad B
      }
    }
    if (!lmb_now && menu_lmb_was_down_ && menu_slider_drag_) {
      // Letting go after dragging leaves the slider where it was put. A click
      // that moved nothing leaves it open instead, so it can be nudged with
      // the wheel or dragged from there; clicking it again closes it.
      menu_slider_drag_ = false;
      menu_slider_close_ = menu_slider_moved_ || menu_slider_was_open_;
      // Whatever the last of the movement still owes is paid off first, or
      // letting go of a quick sweep would cut it short.
      menu_slider_paying_ = std::fabs(menu_slider_owed_) > 0.05f;
      menu_slider_paying_until_ = now + std::chrono::milliseconds(500);
    }
    if (menu_slider_paying_ &&
        (std::fabs(menu_slider_owed_) <= 0.05f || now > menu_slider_paying_until_ ||
         !slider_active)) {
      menu_slider_paying_ = false;
      menu_slider_owed_ = 0.0f;
    }
    if (menu_slider_close_ && !menu_slider_paying_) {
      menu_slider_close_ = false;
      mnk::MnkInputDriver::InjectButtons(0x1000, 20);   // X_INPUT_GAMEPAD_A
      mnk::MnkInputDriver::InjectPadKeystroke(0x5800);  // pad A
    }
    menu_lmb_was_down_ = lmb_now;
    menu_rmb_was_down_ = rmb_now;

    // ---- wheel ------------------------------------------------------------
    // A notch moves the selection one step. In a list (or an open dropdown)
    // that is the list's own step, done the way a pad does it so the list
    // scrolls and plays its sound; on a page of rows it is the next row that
    // can take the highlight. Pages with neither get the pad's step too.
    const int wheel = menu_wheel_.exchange(0);
    if (wheel != 0 && slider_active) {
      // A notch is one step of an open slider: up to the right, down to the
      // left, which is the pad's own step.
      mnk::MnkInputDriver::InjectStick(int16_t(wheel > 0 ? 12000 : -12000), 0, 50);
    } else if (wheel != 0) {
      bool has_rows = false;
      for (const MenuRow& row : layout.rows) has_rows = has_rows || row.focusable;
      if (focus_is_list || !has_rows) {
        menu_list_steps_ = std::clamp(menu_list_steps_ - wheel, -4, 4);
      } else {
        int at = focus_row;
        if (at < 0 || !layout.rows[size_t(at)].focusable) {
          at = hovered >= 0 ? hovered : -1;
        }
        const int step = wheel > 0 ? -1 : 1;
        int to = at;
        bool past_edge = false;
        for (int n = 0; n < std::abs(wheel); ++n) {
          int next = to < 0 ? (step > 0 ? 0 : int(layout.rows.size()) - 1) : to + step;
          while (next >= 0 && next < int(layout.rows.size()) &&
                 !layout.rows[size_t(next)].focusable) {
            next += step;
          }
          if (next < 0 || next >= int(layout.rows.size())) {
            past_edge = true;
            break;
          }
          to = next;
        }
        if (to >= 0 && to != at) {
          WriteGuestU32(mem, layout.dialog + 0x08, layout.rows[size_t(to)].item);
        } else if (past_edge && to == at) {
          // Nothing further on screen: a page that scrolls has more rows out
          // of sight, so let the game take the step - it scrolls to show it
          // (and wraps round, as it does for the pad).
          menu_list_steps_ = std::clamp(menu_list_steps_ - wheel, -4, 4);
        }
      }
    }

    menu_hover_row_ = hovered;
    menu_layout_ = layout;
  }

  // TEMP_MENU_MOUSE: dump the menu system's own state for one player's menu.
  // The layout is the N64 game's (see the decompilation): a menu holds ten
  // dialogs of 0x70 bytes, then numdialogs (+0x460), depth (+0x4F4), a pointer
  // to the open dialog (+0x4F8), the rows it laid out (+0x4FC, 4 bytes each:
  // height, item index, block index) up to rowend (+0x65C), and the columns
  // (+0x660, 8 bytes each: width, height, unk, rowstart, numrows) up to colend
  // (+0x6D8). A dialog carries its box at +0x14 (x, y, width, height) and the
  // item under the cursor at +0x08.
  static void DumpMenuState(uint32_t base) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();

    const int32_t numdialogs = int16_t(ReadGuestU32(mem, base + 0x460) >> 16);
    const int32_t depth = int16_t(ReadGuestU32(mem, base + 0x4F4) >> 16);
    const uint32_t curdialog = ReadGuestU32(mem, base + 0x4F8);
    const int32_t rowend = int32_t(ReadGuestU32(mem, base + 0x65C));
    const int32_t colend = int32_t(ReadGuestU32(mem, base + 0x6D8));
    REXLOG_INFO("[menudump] 0x{:08X}: {} dialog(s), depth {}, open 0x{:08X}, {} row(s), {} col(s)",
                base, numdialogs, depth, curdialog, rowend, colend);
    if (curdialog < 0x82000000 || curdialog >= 0x82800000) return;

    REXLOG_INFO("[menudump]   dialog: def 0x{:08X}, focus 0x{:08X}, box x {} y {} w {} h {}, "
                "content {}x{}, scroll {}",
                ReadGuestU32(mem, curdialog + 0x00), ReadGuestU32(mem, curdialog + 0x08),
                int32_t(ReadGuestU32(mem, curdialog + 0x14)),
                int32_t(ReadGuestU32(mem, curdialog + 0x18)),
                int32_t(ReadGuestU32(mem, curdialog + 0x1C)),
                int32_t(ReadGuestU32(mem, curdialog + 0x20)),
                int32_t(ReadGuestU32(mem, curdialog + 0x24)),
                int32_t(ReadGuestU32(mem, curdialog + 0x28)),
                int32_t(ReadGuestU32(mem, curdialog + 0x64)));

    std::string rows;
    for (int i = 0; i < rowend && i < 24; ++i) {
      const uint32_t w = ReadGuestU32(mem, base + 0x4FC + uint32_t(i) * 4);
      rows += fmt::format(" [{}] h{} item{}", i, int16_t(w >> 16), (w >> 8) & 0xFF);
    }
    REXLOG_INFO("[menudump]   rows:{}", rows);

    std::string cols;
    for (int i = 0; i < colend && i < 8; ++i) {
      const uint32_t a = base + 0x660 + uint32_t(i) * 8;
      const uint32_t w0 = ReadGuestU32(mem, a);
      const uint32_t w1 = ReadGuestU32(mem, a + 4);
      cols += fmt::format(" [{}] w{} h{} rowstart{} numrows{}", i, int16_t(w0 >> 16),
                          int16_t(w0 & 0xFFFF), (w1 >> 8) & 0xFFFF, w1 & 0xFF);
    }
    REXLOG_INFO("[menudump]   cols:{}", cols);
  }

  // TEMP_MENU_MOUSE: raw words, eight to a line, so the shape of the menu
  // block can be read out of the log.
  static void DumpMenuRaw(uint32_t from, uint32_t to) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    for (uint32_t a = from; a < to; a += 32) {
      std::string line;
      for (int i = 0; i < 8; ++i) {
        line += fmt::format(" {:08X}", ReadGuestU32(mem, a + uint32_t(i) * 4));
      }
      REXLOG_INFO("[menuraw] {:08X}:{}", a, line);
    }
  }

  // TEMP_TID_SCAN: the text bank is a run of strings in load order, so a
  // string's id can be counted off a known one ("Show Crouch" = 0x8D47).
  // TEMP_TID_SCAN: find the slots that point at two known strings; the gap
  // between them is the gap between their text ids, so the unknown one can be
  // read off the known "Show Crouch" = 0x8D47.
  // TEMP_TID_SCAN: every place the prompt's text id (0x8C66) is stored, with
  // the words around it, to find the table the footer buttons come from.
  static void DebugFindMenuState() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    MenuLayout layout = {0, 0.0f, 0.0f, 0.0f, 0.0f, false, false, {}};
    if (!MenuMouseLayout(mem, &layout)) {
      REXLOG_INFO("[menumouse] no menu open (stage {}, depth {}, dialog 0x{:08X}, rows {})",
                  ReadGuestU32(mem, kStageNum),
                  int16_t(ReadGuestU32(mem, kMenuDepth) >> 16), ReadGuestU32(mem, kMenuCurDialog),
                  int32_t(ReadGuestU32(mem, kMenuRowEnd)));
      return;
    }
    const uint32_t focus = ReadGuestU32(mem, layout.dialog + 0x08);
    REXLOG_INFO("[menumouse] pointer {:.0f},{:.0f}, stage {}", menu_cursor_x_, menu_cursor_y_,
                ReadGuestU32(mem, kStageNum));
    {  // which page this is, for looking it up in the game's own tables
      const uint32_t def = ReadGuestU32(mem, layout.dialog);
      REXLOG_INFO("[menumouse] def 0x{:08X} title {:04X} items 0x{:08X} flags {:08X}", def,
                  ReadGuestU32(mem, def + 4), ReadGuestU32(mem, def + 8),
                  ReadGuestU32(mem, def + 16));
    }
    REXLOG_INFO("[menumouse] dialog 0x{:08X} box {} {} {}x{}, {} row(s), focus 0x{:08X}{}{}",
                layout.dialog, layout.x, layout.y, layout.width, layout.height,
                layout.rows.size(), focus, layout.tabs ? ", tabs" : "",
                layout.dimmed ? ", dimmed" : "");
    for (const MenuRow& row : layout.rows) {
      std::string list_info;
      MenuListState list;
      if (MenuReadList(mem, row, &list)) {
        list_info = fmt::format(" list cur {} index {} target {} view {}", list.curoffsety,
                                list.index, list.targetoffsety, list.viewheight);
      }
      REXLOG_INFO("[menumouse]   x {:.0f}..{:.0f} y {:.0f}..{:.0f} item 0x{:08X} type {:02X} "
                  "block {}{}{}{}", row.left, row.right, row.top, row.bottom, row.item,
                  ReadGuestU32(mem, row.item) >> 24, row.block, row.focusable ? "" : " (no focus)",
                  list_info, row.item == focus ? "  <- focus" : "");
    }
  }

  static void DebugDumpStringTable() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[str_table] runtime/memory not ready");
      return;
    }
    if (last_scan_ptr_addrs_.empty()) {
      REXLOG_INFO("[str_table] No cached pointer hits - press F10 first, then F1.");
      return;
    }
    auto* mem = app->runtime()->memory();
    uint32_t anchor = *std::min_element(last_scan_ptr_addrs_.begin(), last_scan_ptr_addrs_.end());
    anchor -= (anchor % 4);

    uint32_t table_start = anchor;
    while (LooksLikeAsciiStringPointer(mem, ReadGuestU32(mem, table_start - 4))) {
      table_start -= 4;
    }
    uint32_t table_end = anchor;
    while (LooksLikeAsciiStringPointer(mem, ReadGuestU32(mem, table_end))) {
      table_end += 4;
    }

    int count = static_cast<int>((table_end - table_start) / 4);
    REXLOG_INFO(
        "[str_table] Table spans 0x{:08X}..0x{:08X} ({} entries), anchored from the last F10 "
        "scan's pointer hits:",
        table_start, table_end, count);
    for (uint32_t addr = table_start, idx = 0; addr < table_end; addr += 4, ++idx) {
      uint32_t str_ptr = ReadGuestU32(mem, addr);
      char buf[256];
      uint8_t* p = mem->TranslateVirtual<uint8_t*>(str_ptr);
      size_t n = 0;
      for (; n < sizeof(buf) - 1 && p[n] != 0 && p[n] != '\n'; ++n) buf[n] = static_cast<char>(p[n]);
      buf[n] = 0;
      REXLOG_INFO("[str_table]   [{}] slot=0x{:08X} -> 0x{:08X} \"{}\"", idx, addr, str_ptr, buf);
    }
    REXLOG_INFO("[str_table] Done - {} entries.", count);

    // TEMP_MENU_SCAN: now the real target - find whatever per-item struct(s)
    // reference these table entries, so their handler field (see the N64
    // struct menuitem's trailing function pointer) can be located. A menu
    // item could plausibly store either (a) a copy of the string pointer
    // itself, or (b) a pointer to the table slot (&table[index]) which it
    // dereferences each frame. Search all of memory for both, excluding the
    // table's own memory (every slot trivially "points to" its own string -
    // that's not an external reference, just the table being the table).
    std::unordered_map<uint32_t, uint32_t> strptr_to_slot;   // string addr -> slot addr
    std::unordered_map<uint32_t, uint32_t> slotaddr_to_slot; // slot addr -> slot addr (self)
    for (uint32_t addr = table_start; addr < table_end; addr += 4) {
      uint32_t str_ptr = ReadGuestU32(mem, addr);
      strptr_to_slot[str_ptr] = addr;
      slotaddr_to_slot[addr] = addr;
    }

    const uint32_t kImageStart = 0x82000000;
    const uint32_t kImageEnd = 0x826E0000;
    int strptr_hits = 0, slotptr_hits = 0;
    ForEachCommittedRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      // Skip the table's own backing region entirely - see note above.
      bool overlaps_table = region_addr < table_end && region_addr + region_size > table_start;
      uint8_t* host = mem->TranslateVirtual<uint8_t*>(region_addr);
      for (size_t off = 0; off + 4 <= region_size; off += 4) {
        uint32_t addr = region_addr + static_cast<uint32_t>(off);
        if (overlaps_table && addr >= table_start && addr < table_end) continue;
        uint32_t value = (uint32_t(host[off]) << 24) | (uint32_t(host[off + 1]) << 16) |
                         (uint32_t(host[off + 2]) << 8) | uint32_t(host[off + 3]);
        bool in_image = addr >= kImageStart && addr < kImageEnd;
        if (auto it = strptr_to_slot.find(value); it != strptr_to_slot.end()) {
          uint32_t idx = (it->second - table_start) / 4;
          REXLOG_INFO(
              "[str_table] {} STRPTR-REF at 0x{:08X} -> table[{}] (slot 0x{:08X})",
              in_image ? "IMAGE" : "heap ", addr, idx, it->second);
          strptr_hits++;
        }
        if (auto it = slotaddr_to_slot.find(value); it != slotaddr_to_slot.end()) {
          uint32_t idx = (it->second - table_start) / 4;
          REXLOG_INFO(
              "[str_table] {} SLOTPTR-REF at 0x{:08X} -> table[{}] (slot 0x{:08X})",
              in_image ? "IMAGE" : "heap ", addr, idx, it->second);
          slotptr_hits++;
        }
      }
    });
    REXLOG_INFO("[str_table] Reverse-pointer search done: {} string-pointer refs, {} slot-pointer refs.",
                strptr_hits, slotptr_hits);
  }

  // TEMP_MENU_SCAN: two-stage F11 snapshot/diff to find the exact guest byte
  // backing "2-Player Screen Split" (or any other live toggle). Usage: (1)
  // F11 on the Video Options screen -> captures a baseline. (2) Toggle the
  // option in-game, then F11 again -> diffs against the baseline. The
  // game's animated menu backdrop touches huge swaths of memory every
  // frame (skinned animation, physics, timers), so a raw byte diff is
  // useless (millions of hits) - instead this filters for the one pattern
  // an enum-like state byte actually produces: old value and new value
  // both small (<=3) and different from each other. That collapses the
  // noise to a short, actionable list. Once the real address is found, the
  // recompiled source can be grepped for its hex value to find the actual
  // getter/setter/handler guest functions.
  // TEMP_MENU_SCAN: F2 arms a write-watch on the two exact stack slots the
  // string-table reverse-pointer search (F1) found repeatedly refreshed
  // while rendering the "2-Player Screen Split" row: 0x7018EBDC (copy of
  // the row-label pointer, table[125]) and 0x7018EBE4 (copy of the current
  // *value* label pointer - table[132]="Horizontal" or table[133]="Vertical"
  // depending on state). These are confirmed transient per-frame scratch,
  // not the real persistent state, but watching them narrowly (unlike the
  // whole-page/whole-image attempts that flooded or crashed) should reveal
  // *which function* writes the current value there each frame - then a few
  // lines before that store, in the generated source, should show where it
  // reads the value index/pointer from, which is the actual target. Empirically
  // stable across the last several relaunches, but if it ever comes up empty,
  // re-run F10+F1 first to get fresh addresses for the current process.
  static void ArmWriteWatchOnScreenSplitValueSlot() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_watch] runtime/memory not ready");
      return;
    }
    std::vector<uint32_t> targets = {0x7018EBDC, 0x7018EBE4};
    pd_watch::ArmMemoryWriteWatch(app->runtime()->memory(), targets);
    REXLOG_INFO(
        "[menu_watch] Armed on the 2-Player Screen Split value-label stack slots. Toggle the "
        "option in-game, then F6.");
  }

  // TEMP_MENU_SCAN: F8 arms a write-watch (see pd_watch namespace above) on
  // whatever addresses the last F10 scan found - the string-table pointer
  // slots and the raw string bytes. Toggle the option in-game afterward,
  // then press F6 to see which guest function(s) wrote there and disarm.
  static void ArmWriteWatchOnLastScan() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_watch] runtime/memory not ready");
      return;
    }
    if (last_scan_ptr_addrs_.empty() && last_scan_string_addrs_.empty()) {
      REXLOG_INFO(
          "[menu_watch] No cached addresses - press F10 first while on the Video Options "
          "screen, then F8.");
      return;
    }
    std::vector<uint32_t> targets;
    targets.insert(targets.end(), last_scan_ptr_addrs_.begin(), last_scan_ptr_addrs_.end());
    targets.insert(targets.end(), last_scan_string_addrs_.begin(), last_scan_string_addrs_.end());
    pd_watch::ArmMemoryWriteWatch(app->runtime()->memory(), targets);
    REXLOG_INFO(
        "[menu_watch] Armed on {} addresses ({} pointer slots + {} string bytes). Toggle the "
        "option in-game, then press F6.",
        targets.size(), last_scan_ptr_addrs_.size(), last_scan_string_addrs_.size());
  }

  static void DisarmWriteWatchAndReport() { pd_watch::DisarmMemoryWriteWatch(); }

  // TEMP_MENU_SCAN: F7 arms a write-watch on the game's static image
  // (0x82000000-0x826E0000: code+rodata+data+bss) instead of the transient
  // UI rendering scratch heap that F8 watches. Real persistent state (the
  // actual current screen-split value) is expected to live here. Toggle
  // the option in-game, then F6 to see results (same disarm as F8's).
  static void ArmWriteWatchOnImage() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_watch] runtime/memory not ready");
      return;
    }
    pd_watch::ArmMemoryWriteWatchRange(app->runtime()->memory(), 0x82000000, 0x826E0000);
    REXLOG_INFO("[menu_watch] Armed on the static image. Toggle the option in-game, then F6.");
  }

  // TEMP_MENU_SCAN: F1 arms a write-watch on a narrow range (one guest page)
  // covering both the sub_82343458 r3 (0x4005F1B0) and computed-r11
  // (0x4005F604) candidates - both were proved byte-identical between
  // Horizontal/Vertical via direct dumps (F5/F2), so neither is the real
  // state; this catches whatever address the toggle actually writes to,
  // if it's nearby. Toggle the option in-game, then F6 to see results.
  static void ArmWriteWatchOnItemStruct() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_watch] runtime/memory not ready");
      return;
    }
    pd_watch::ArmMemoryWriteWatchRange(app->runtime()->memory(), 0x4005F000, 0x40060000);
    REXLOG_INFO(
        "[menu_watch] Armed on 0x4005F000-0x40060000 (item struct page). Toggle the option "
        "in-game, then F6.");
  }

  static void DebugSnapshotOrDiffMemory() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_diff] runtime/memory not ready");
      return;
    }
    auto* mem = app->runtime()->memory();

    static int stage = 0;
    static std::vector<std::pair<uint32_t, std::vector<uint8_t>>> snapshot;

    // Narrowed to the UI/menu heap arena where the string table (see
    // DebugScanForMenuStrings) actually lives - the 0x400C4xxx-0x401CBxxx
    // range we've observed it in across runs. Restricting to this ~32MB
    // window instead of the full address space cuts out essentially all
    // gameplay/animation noise (character skinning, physics, audio), which
    // lives in an entirely different heap region and was the reason the
    // full-range diff produced hundreds of thousands of irrelevant hits.
    const uint32_t kScanStart = 0x40000000;
    const uint32_t kScanEnd = 0x42000000u;
    auto for_each_committed_region = [&](auto&& visit) {
      uint32_t addr = kScanStart;
      while (addr < kScanEnd) {
        auto* heap = mem->LookupHeap(addr);
        if (!heap) {
          addr += 0x10000;
          continue;
        }
        rex::memory::HeapAllocationInfo info{};
        if (!heap->QueryRegionInfo(addr, &info) || info.region_size == 0) {
          addr += 0x10000;
          continue;
        }
        bool committed = (info.state & rex::memory::kMemoryAllocationCommit) != 0;
        bool readable = (info.protect & rex::memory::kMemoryProtectRead) != 0;
        if (committed && readable) {
          visit(addr, info.region_size);
        }
        addr += info.region_size;
      }
    };

    if (stage == 0) {
      snapshot.clear();
      for_each_committed_region([&](uint32_t addr, uint32_t size) {
        uint8_t* host = mem->TranslateVirtual<uint8_t*>(addr);
        snapshot.emplace_back(addr, std::vector<uint8_t>(host, host + size));
      });
      stage = 1;
      REXLOG_INFO(
          "[menu_diff] Baseline captured ({} regions). Now TOGGLE the option in-game, then "
          "press F11 again.",
          snapshot.size());
    } else {
      std::vector<std::tuple<uint32_t, uint8_t, uint8_t>> candidates;
      for (const auto& region : snapshot) {
        uint32_t addr = region.first;
        const auto& bytes = region.second;
        auto* heap = mem->LookupHeap(addr);
        if (!heap) continue;
        rex::memory::HeapAllocationInfo info{};
        if (!heap->QueryRegionInfo(addr, &info)) continue;
        bool committed = (info.state & rex::memory::kMemoryAllocationCommit) != 0;
        bool readable = (info.protect & rex::memory::kMemoryProtectRead) != 0;
        if (!committed || !readable) continue;
        size_t n = std::min<size_t>(bytes.size(), info.region_size);
        uint8_t* host = mem->TranslateVirtual<uint8_t*>(addr);
        for (size_t i = 0; i < n; ++i) {
          if (host[i] != bytes[i]) {
            candidates.emplace_back(addr + static_cast<uint32_t>(i), bytes[i], host[i]);
          }
        }
      }
      REXLOG_INFO(
          "[menu_diff] {} total byte diffs in the narrowed 0x40000000-0x42000000 range:",
          candidates.size());
      int logged = 0;
      for (const auto& [a, old_v, new_v] : candidates) {
        if (logged >= 300) {
          REXLOG_INFO("[menu_diff]   ... {} more not shown.", candidates.size() - logged);
          break;
        }
        REXLOG_INFO("[menu_diff]   DIFF at 0x{:08X}: {} -> {}", a, old_v, new_v);
        logged++;
      }
      snapshot.clear();
      snapshot.shrink_to_fit();
      stage = 0;
    }
  }

  // TEMP_MENU_SCAN: F12 repurposed - search all committed guest memory for
  // the literal filename "XStr" / "XStr_Original" / ".cmp" (the likely
  // on-disk resource behind the heap-resident UI string table found by
  // DebugScanForMenuStrings - see HANDOVER.md). If the guest code opens this
  // file by name (rather than a precomputed file ID/hash), the filename
  // bytes should be sitting in memory near whatever function loads and
  // decompresses it, and a hex dump around the hit may reveal that
  // function's calling context (return address on the stack, or a
  // neighboring file-table struct).
  // TEMP_MENU_SCAN: resolution table shared with the F9 panel (kRowResolution)
  // so the native menu row and the overlay stay in lockstep. Scale rises with
  // resolution, which is what makes the internal render target sharpen as you
  // go up - applied live, no restart.
  static constexpr int kResCount = 4;
  static constexpr int32_t kResWidths[kResCount] = {1280, 1920, 2560, 3840};
  static constexpr int32_t kResHeights[kResCount] = {720, 1080, 1440, 2160};

  // The window's width for a Resolution of width x height: the same at 16:9 and
  // 4:3 (4:3 has its bars inside the window). In an ultrawide run (pd::uw) the
  // window takes the picture's own shape at that height, so it shows the whole
  // picture with no bars: 21:9 at 1080 is 2520 x 1080, 32:9 3840 x 1080. The game's
  // video mode stays the 16:9 one (video_mode_width / height), so its frame (1080
  // only at exactly 1920 x 1080, HANDOVER 4ce) and the picture's height are as at 16:9.
  static int32_t WindowWidthFor(int32_t width, int32_t height) {
    if (!pd::uw::Active() || height <= 0) return width;
    const int32_t wide = int32_t(std::lround(double(height) * double(pd::uw::ScaleX16()) / 9.0));
    return (wide + 1) & ~1;  // (even)
  }

  static void ApplyPcResolutionIndex(int32_t index) {
    const int32_t* kW = kResWidths;
    const int32_t* kH = kResHeights;
    if (index < 0 || index >= kResCount) return;

    // Deliberately does NOT drive resolution_scale off the resolution.
    //
    // Changing resolution_scale forces GraphicsSystem::ReinitializeContext(),
    // a full GPU teardown (the scale is baked into the texture cache at
    // construction, so there is no live path for it). Live-rendered content
    // survives that fine, but the menu backdrop that is already on screen goes
    // black until the menu is re-entered - which is exactly when someone is
    // changing resolution. Keeping the scale out of this path means the four
    // resolutions switch instantly with no artifact at all.
    //
    // resolution_scale remains a separate setting, read once at startup from
    // perfect_dark.toml, so the internal render resolution is whatever the user
    // picked and never changes underneath a running frame.
    const std::string scale = rex::cvar::GetFlagByName("resolution_scale");
    SetPcResolution(kW[index], kH[index], scale.empty() ? 1 : std::atoi(scale.c_str()));
  }

  // TEMP_MENU_SCAN: guest addresses of the strings we write into writable
  // scratch. All are "text\n\0" to match the game's own format, and each slot
  // is 16 bytes so nothing here may exceed 15 characters.
  static constexpr uint32_t kResOptionStrings = 0x82675000;  // 4 x 16
  static constexpr uint32_t kStrWindowed = 0x82675040;
  static constexpr uint32_t kStrFullscreen = 0x82675050;
  static constexpr uint32_t kStrOff = 0x82675060;
  static constexpr uint32_t kStrOn = 0x82675070;
  static constexpr uint32_t kLblResolution = 0x82675080;
  static constexpr uint32_t kLblGameDisplay = 0x82675090;
  static constexpr uint32_t kLblVsync = 0x826750A0;
  static constexpr uint32_t kLblShowFps = 0x826750B0;
  // 32-byte slots from here on - these labels exceed 15 characters.
  static constexpr uint32_t kLblGamepadControls = 0x826750C0;
  static constexpr uint32_t kLblPcControls = 0x826750E0;
  static constexpr uint32_t kLblMouseSens = 0x82675100;
  static constexpr uint32_t kLblInvertLook = 0x82675120;
  // Render Scale row: its label, the three values (1x 2x 3x) as shown for the
  // scale this run renders at, and the same marked "(requires restart)" for
  // the others (32-byte slots, after "Press ANY KEY To Play" at 0x826752D0).
  static constexpr uint32_t kLblRenderScale = 0x82675200;
  static constexpr uint32_t kRenderScaleStrings = 0x82675210;         // 3 x 16
  static constexpr uint32_t kRenderScaleRestartStrings = 0x826752F0;  // 3 x 32
  // Upscaling row (HANDOVER 4an): its label and three values.
  static constexpr uint32_t kLblUpscaling = 0x82675290;
  static constexpr uint32_t kUpscalingStrings = 0x826752A0;  // 3 x 16
  // Aspect Ratio row (HANDOVER 4ay): its label and two values (16:9, 4:3; the row's
  // four values with 21:9 / 32:9 are in aspect_strings_, these are its fallback).
  static constexpr uint32_t kLblAspectRatio = 0x82675350;
  static constexpr uint32_t kAspectStrings = 0x82675360;  // 2 x 16
  // Keyboard binding rows: label and value strings, 32-byte slots so a long
  // action name or a two-key bind ("2,WheelUp") fits.
  static constexpr uint32_t kBindRowStride = 32;
  static constexpr int kBindRowSlots = 24;
  // Guest heap blocks, allocated once by the menu patch before any row exists.
  static inline std::atomic<uint32_t> bind_label_strings_{0};
  static inline std::atomic<uint32_t> bind_value_strings_{0};
  static uint32_t BindLabelStrings() { return bind_label_strings_.load(); }
  static uint32_t BindValueStrings() { return bind_value_strings_.load(); }

  // TEMP_MENU_SCAN: a menuitem's param2 is either a text ID or a function that
  // returns the label as a char* - the stock "2-Player Screen Split" row uses
  // the latter (0x821AE370 is `li r3,0x56DA; b <lang_get>`). Using thunks lets
  // a row carry an arbitrary label without touching the game's string table.
  static void PdLabelResolution(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblResolution; }
  static void PdLabelGameDisplay(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblGameDisplay; }
  static void PdLabelVsync(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblVsync; }
  static void PdLabelShowFps(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblShowFps; }
  static void PdLabelRenderScale(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblRenderScale; }
  static void PdLabelUpscaling(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblUpscaling; }
  static void PdLabelAspectRatio(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblAspectRatio; }
  static void PdLabelGamepadControls(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = kLblGamepadControls;
  }
  static void PdLabelPcControls(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblPcControls; }
  static void PdLabelMouseSens(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblMouseSens; }
  static void PdLabelInvertLook(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = kLblInvertLook; }

  // TEMP_MENU_SCAN: shared body for the two-state (Off/On style) rows. Same op
  // protocol as PdResolutionMenuHandler - see the comment there.
  static void PdTwoStateHandler(PPCContext& ctx, uint32_t off_str, uint32_t on_str,
                                bool (*get)(), void (*set)(bool)) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, 2);
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        ret = (i == 1) ? on_str : off_str;
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        set(i == 1);
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, get() ? 1u : 0u);
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // PC Controls rows. mnk_sensitivity is a double cvar in the SDK's MnK
  // driver; Mouse Sensitivity is a slider (PdMouseSensHandler, issue #20).

  // Combat Simulator > Match Type lists Local Multiplayer, Xbox LIVE Private
  // Match and Xbox LIVE Quick Match (text ids 0x8CC2, 0x8CC1, 0x8CC0; indices
  // 0, 1, 2). Quick Match needs Microsoft's matchmaking service, so its slot is
  // reused: TickLobbyLabels renames the entries Host / Find Online Match and
  // this wrapper around the row's handler (sub_8227E9A0) gives Find its
  // behaviour - it starts a search and opens the server browser dialog (see
  // "Server browser" below); the Match Type itself stays as it was. The
  // handler's ops: 1 count, 3 label for the index at [r5] (char* in r3),
  // 6 set the index at [r5], 7 current index. Host and Find need online play
  // (net_private_match); without it a banner says how to turn it on, instead
  // of the game's "Connection to Xbox LIVE has been lost".
  static constexpr uint32_t kMatchTypeItem = 0x825FA244;
  static constexpr uint32_t kMatchTypeHandler = 0x8227E9A0;
  static constexpr uint32_t kMatchTypeLabelTid = 0x8CBF;
  static constexpr uint32_t kMatchTypeHost = 1;
  static constexpr uint32_t kMatchTypeJoin = 2;
  // "Joined Online Match" - index 1's label while this PC is a guest.
  static constexpr uint32_t kStrJoinedMatch = 0x82675480;

  // ---- Server browser (Match Type > Find Online Match) ---------------------
  // A native dialog like PC Controls, titled with the Quick Match tid (0x8CC0,
  // renamed "Find Online Match"). One spinner row per match found - its label
  // the host's match, its value mode, arena, players and ping - then a
  // Refresh row. Pressing a row opens the game's own dropdown: option 0 is
  // the details (what the row shows), option 1 "Join this match" /
  // "Search again". Empty match rows answer op 24 (the N64 menu's
  // MENUOP_CHECKHIDDEN) so only real matches show; row 0 says "Searching..."
  // or "No online matches found" when there are none. The dialog is pushed
  // with sub_821C2838 (menuPushDialog, what a row with the opens-a-dialog
  // flag 0x04 calls) one frame after Find is picked, once the dropdown list
  // has closed. Its items, strings and a scratch word live in a guest heap
  // block (SystemHeapAlloc), clear of the item-array scratch.
  static constexpr int kBrowserRows = 8;             // match rows; row 8 is Refresh
  static constexpr uint32_t kBrowserStride = 160;    // one line of row text
  static inline uint32_t browser_dialog_ = 0;
  static inline uint32_t browser_strings_ = 0;
  static inline uint32_t browser_word_ = 0;
  static inline std::atomic<bool> browser_open_pending_{false};

  static void WriteMenuText(rex::memory::Memory* mem, uint32_t addr, const std::string& text,
                            size_t cap) {
    std::string s = text.substr(0, cap - 2);
    s += "\n";
    WriteGuestBytes(mem, addr, s.c_str(), s.size() + 1);
  }

  // What a match row shows beside its name: players and ping, short enough
  // not to run into the name.
  static std::string BrowserSummary(const rex::kernel::xam::netplay::BrowserMatch& m) {
    std::string text;
    if (m.players > 0) {
      text = std::to_string(m.players) +
             (m.max_players > 0 ? "/" + std::to_string(m.max_players) : "") + "  ";
    }
    return text + std::to_string(m.ping_ms) + " ms";
  }

  // The dropdown's middle line: mode and arena (and whether it has started).
  static std::string BrowserDetails(const rex::kernel::xam::netplay::BrowserMatch& m) {
    std::string text = m.mode.empty() ? std::string("Match") : m.mode;
    if (!m.arena.empty()) text += " on " + m.arena;
    if (m.in_progress) text += ", playing";
    return text;
  }

  // Formats a row's single line into its guest buffer and returns the address.
  // A match row reads "Alpha's match   Combat on Skedar   2/8  12 ms".
  static uint32_t BrowserString(int row) {
    namespace netplay = rex::kernel::xam::netplay;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !browser_strings_) return 0;
    const uint32_t addr = browser_strings_ + uint32_t(row) * kBrowserStride;
    const auto matches = netplay::BrowseResults();
    const bool searching = netplay::BrowseSearching();
    std::string text;
    if (row == kBrowserRows) {
      text = searching ? "Refresh   (searching...)"
                       : "Refresh   (" + std::to_string(matches.size()) +
                             (matches.size() == 1 ? " match)" : " matches)");
    } else if (row < int(matches.size())) {
      const auto& m = matches[size_t(row)];
      text = m.name + "'s match   " + BrowserDetails(m) + "   " + BrowserSummary(m);
    } else if (row == 0) {
      text = searching ? "Searching your network..."
                       : "No games found - Refresh, or use Direct Connect";
    }
    WriteMenuText(mem, addr, text, kBrowserStride);
    return addr;
  }

  // Joins browser result `row`: the invite first (so the lobby opened next
  // stays quiet), then the online lobby via Match Type's Private Match slot,
  // exactly as the old Join did, and the game takes the invite from there.
  static void BrowserJoin(PPCContext& ctx, uint8_t* base, int row) {
    namespace netplay = rex::kernel::xam::netplay;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !browser_word_ || !netplay::BrowseJoin(size_t(row), 0)) return;
    WriteGuestU32(mem, browser_word_, kMatchTypeHost);
    ctx.r3.u64 = 6;
    ctx.r4.u64 = kMatchTypeItem;
    ctx.r5.u64 = browser_word_;
    sub_8227E9A0(ctx, base);
  }

  // Rows are plain selectable items (type 0x04): one press joins a match or
  // searches again. Op 6 is the press; op 24 asks whether the row is hidden.
  static void PdBrowserRowImpl(PPCContext& ctx, uint8_t* base, int row) {
    namespace netplay = rex::kernel::xam::netplay;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    if (!mem) {
      ctx.r3.u64 = 0;
      return;
    }
    const bool refresh = row == kBrowserRows;
    const bool match = !refresh && row < int(netplay::BrowseResults().size());
    if (op == 6) {
      if (refresh) {
        netplay::BrowseRefresh();
      } else if (match) {
        BrowserJoin(ctx, base, row);
      }
      ctx.r3.u64 = 0;
      return;
    }
    if (op == 24) {  // hidden: unused match rows (row 0 carries the status instead)
      ctx.r3.u64 = (!match && !refresh && row > 0) ? 1 : 0;
      return;
    }
    ctx.r3.u64 = 0;
  }

  template <int N>
  static void PdBrowserRowLabel(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = BrowserString(N);
  }
  template <int N>
  static void PdBrowserRowHandler(PPCContext& ctx, uint8_t* base) {
    PdBrowserRowImpl(ctx, base, N);
  }

  // ---- Achievements list (main menu > Achievements) ------------------------
  // The stock item calls XamShowAchievementsUI, the Xbox dashboard's own
  // viewer, which this port has no equivalent of - so the item did nothing.
  // It now opens a native dialog listing the title's achievements from the
  // runtime's store (which already records unlocks): the row is the name,
  // its value "Unlocked 25G" or "Locked 25G", and its dropdown adds the
  // description. F7 still opens the SDK's own overlay.
  static constexpr int kAchievementRows = 24;
  static constexpr uint32_t kAchievementStride = 160;  // name 48, status 32, description 80
  static inline uint32_t achievements_dialog_ = 0;
  static inline uint32_t pc_controls_dialog_ = 0;  // Settings > Keyboard & Mouse
  // Player Setup's rebuilt rows (0 until they are built).
  static inline uint32_t setup_items_ = 0;
  static inline uint32_t achievements_strings_ = 0;

  // Re-read twice a second, so an unlock during play shows up without asking
  // the store on every menu frame.
  static const std::vector<rex::system::AchievementInfo>& AchievementList() {
    static std::vector<rex::system::AchievementInfo> cache;
    static uint64_t refreshed_ms = 0;
    const uint64_t now = NowMs();
    if (cache.empty() || now - refreshed_ms > 500) {
      auto* kernel_state = REX_KERNEL_STATE();
      if (kernel_state) cache = kernel_state->achievements().ListAchievements();
      refreshed_ms = now;
    }
    return cache;
  }

  // which: 0 name, 1 status (option 0), 2 description (option 1).
  static uint32_t AchievementString(int row, int which) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !achievements_strings_) return 0;
    static constexpr uint32_t kOffset[3] = {0, 48, 80};
    static constexpr size_t kCap[3] = {48, 32, 80};
    const uint32_t addr =
        achievements_strings_ + uint32_t(row) * kAchievementStride + kOffset[which];
    const auto& list = AchievementList();
    auto* kernel_state = REX_KERNEL_STATE();
    std::string text;
    if (row < int(list.size())) {
      const auto& a = list[size_t(row)];
      const bool unlocked = kernel_state && kernel_state->achievements().IsUnlocked(a.id);
      if (which == 0) text = a.label;
      if (which == 1) {
        text = (unlocked ? "Unlocked  " : "Locked  ") + std::to_string(a.gamerscore) + "G";
      }
      if (which == 2) {
        text = (unlocked || a.unachieved_description.empty()) ? a.description
                                                              : a.unachieved_description;
      }
    } else if (row == 0 && which == 0) {
      text = "No achievements loaded";
    }
    WriteMenuText(mem, addr, text, kCap[which]);
    return addr;
  }

  static void PdAchievementRowImpl(PPCContext& ctx, int row) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    if (!mem) {
      ctx.r3.u64 = 0;
      return;
    }
    const bool real = row < int(AchievementList().size());
    switch (op) {
      case 1:  // status, then description
        if (data) WriteGuestU32(mem, data, real ? 2 : 1);
        ctx.r3.u64 = 0;
        return;
      case 3: {
        const uint32_t index = data ? ReadGuestU32(mem, data) : 0;
        ctx.r3.u64 = AchievementString(row, index == 1 ? 2 : 1);
        return;
      }
      case 7:
        if (data) WriteGuestU32(mem, data, 0);
        ctx.r3.u64 = 0;
        return;
      case 24:  // hidden: rows past the last achievement
        ctx.r3.u64 = (!real && row > 0) ? 1 : 0;
        return;
      default:
        ctx.r3.u64 = 0;
        return;
    }
  }

  template <int N>
  static void PdAchievementRowLabel(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = AchievementString(N, 0);
  }
  template <int N>
  static void PdAchievementRowHandler(PPCContext& ctx, uint8_t*) {
    PdAchievementRowImpl(ctx, N);
  }
  template <std::size_t... I>
  static void FillAchievementThunks(std::index_sequence<I...>, PPCFunc** labels,
                                    PPCFunc** handlers) {
    ((labels[I] = &PdAchievementRowLabel<int(I)>,
      handlers[I] = &PdAchievementRowHandler<int(I)>),
     ...);
  }

  // ---- Your Address (the host's lobby, and Settings > Online) ---------------
  // Where a host's game can be reached, so they can tell friends. Each of this
  // PC's addresses is named by its network (LAN, Wi-Fi, Hamachi, ZeroTier...,
  // netplay::LocalAddresses). Closed, the row shows the first; its dropdown
  // lists them all, and picking one copies it to the clipboard.
  //
  // In the Combat Simulator lobby the row reuses item 0x15 of the lobby's item
  // array: one of six rows that only ever showed for Xbox LIVE Quick Match,
  // which the port never enters, so nothing is inserted and the game's item
  // IDs stay where they were. It is hidden except while hosting.
  static constexpr uint32_t kHostAddressItem = 0x825FA280;      // lobby row, id 0x15
  static constexpr uint32_t kHostAddressItemWord = 0x0C150000;  // what must be there
  static constexpr int kAddressSlots = 8;
  static constexpr uint32_t kAddressStride = 48;
  static inline uint32_t address_strings_ = 0;  // label (32), then kAddressSlots x 48

  static std::vector<rex::kernel::xam::netplay::LocalAddress> ShareableAddresses() {
    auto list = rex::kernel::xam::netplay::LocalAddresses();
    if (list.size() > size_t(kAddressSlots)) list.resize(kAddressSlots);
    return list;
  }

  static uint32_t AddressLabelString() {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !address_strings_) return 0;
    WriteMenuText(mem, address_strings_, "Your Address", 32);
    return address_strings_;
  }

  // "LAN  192.168.1.20" for entry `index`.
  static uint32_t AddressEntryString(uint32_t index) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !address_strings_) return 0;
    const auto list = ShareableAddresses();
    const uint32_t slot = std::min<uint32_t>(index, kAddressSlots - 1);
    const uint32_t addr = address_strings_ + 32 + slot * kAddressStride;
    std::string text = index < list.size() ? list[index].label + "  " + list[index].address
                                           : std::string("No network found");
    WriteMenuText(mem, addr, text, kAddressStride);
    return addr;
  }

#if !defined(_WIN32)
  static void CopyToClipboard(const std::string& text) { pd_linux::SetClipboard(text); }
#else
  static void CopyToClipboard(const std::string& text) {
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    if (HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1)) {
      if (void* dest = GlobalLock(block)) {
        memcpy(dest, text.c_str(), text.size() + 1);
        GlobalUnlock(block);
        if (!SetClipboardData(CF_TEXT, block)) GlobalFree(block);
      } else {
        GlobalFree(block);
      }
    }
    CloseClipboard();
  }
#endif

  // Answers the address ops for a row; false for ops the caller handles.
  static bool AddressRowOp(rex::memory::Memory* mem, PPCContext& ctx, uint32_t op, uint32_t data) {
    switch (op) {
      case 1:
        if (data) WriteGuestU32(mem, data, std::max<uint32_t>(1, uint32_t(ShareableAddresses().size())));
        ctx.r3.u64 = 0;
        return true;
      case 3:
        ctx.r3.u64 = AddressEntryString(data ? ReadGuestU32(mem, data) : 0);
        return true;
      case 6: {
        const uint32_t index = data ? ReadGuestU32(mem, data) : 0;
        const auto list = ShareableAddresses();
        if (index < list.size()) {
          CopyToClipboard(list[index].address);
          rex::kernel::xam::netplay::ShowNotice("Copied " + list[index].address +
                                                " - friends choose Join Match > Direct Connect");
        }
        ctx.r3.u64 = 0;
        return true;
      }
      case 7:
        if (data) WriteGuestU32(mem, data, 0);
        ctx.r3.u64 = 0;
        return true;
      default:
        return false;
    }
  }

  static void PdHostAddressLabel(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = AddressLabelString();
  }

  // The lobby's Your Address row is switched off (2026-09-17): players get the
  // host's address from their VPN (Radmin VPN) instead. Set true to show it
  // to the host again.
  static constexpr bool kShowHostAddressRow = false;

  static void PdHostAddressHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    if (!mem) {
      ctx.r3.u64 = 0;
      return;
    }
    if (op == 24) {  // hidden: players share addresses from Radmin VPN or similar
      ctx.r3.u64 = (kShowHostAddressRow && rex::kernel::xam::netplay::IsHostingSession()) ? 0 : 1;
      return;
    }
    if (!AddressRowOp(mem, ctx, op, data)) ctx.r3.u64 = 0;
  }

  // ---- Multiplayer (Combat Simulator > Match Type > Join Match) -------------
  // LAN and DIRECT CONNECT: two plain selectable rows (item type 0x04, the
  // game's own "press to do it" row), so one press opens the screen. The game
  // calls a row handler with op 6 when pressed, and with the hidden/disabled
  // checks (ops 24, 15) every frame, which is where pending screens open. The
  // network is only switched on by a pick, so opening this screen does not
  // touch it. ONLINE (the relay server) is hidden until one is deployed.
  //   LAN             the server browser, searching this PC's own networks -
  //                   a home network, or a virtual LAN the players run
  //                   themselves (Hamachi, ZeroTier, Radmin...).
  //   DIRECT CONNECT  type a host address; that host alone is asked, and its
  //                   match is joined through the browser's own join path.
  // Screens open one frame after the pick, once the dropdown has closed - the
  // same way Match Type opens this screen.
  static constexpr int kMultiplayerRows = 2;
  static constexpr uint32_t kMultiplayerStride = 96;  // label 32, value 64
  static inline uint32_t multiplayer_dialog_ = 0;
  static inline uint32_t multiplayer_strings_ = 0;
  static inline std::atomic<bool> multiplayer_open_pending_{false};
  static inline std::atomic<bool> address_entry_wanted_{false};
  static inline std::atomic<bool> direct_join_pending_{false};
  static inline std::string last_direct_address_;

  static uint32_t MultiplayerString(int row, int which) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !multiplayer_strings_) return 0;
    static constexpr const char* kLabels[kMultiplayerRows] = {"LAN", "Direct Connect"};
    static constexpr const char* kValues[kMultiplayerRows] = {"Browse local games",
                                                              "Enter host address..."};
    const uint32_t addr = multiplayer_strings_ + uint32_t(row) * kMultiplayerStride +
                          (which == 0 ? 0 : 32);
    WriteMenuText(mem, addr, which == 0 ? kLabels[row] : kValues[row], which == 0 ? 32 : 64);
    return addr;
  }

  // Opens whichever screen a pick asked for on an earlier frame.
  static void PushPendingDialog(PPCContext& ctx, uint8_t* base) {
    uint32_t dialog = 0;
    if (multiplayer_dialog_ && multiplayer_open_pending_.exchange(false)) {
      dialog = multiplayer_dialog_;
    } else if (browser_dialog_ && browser_open_pending_.exchange(false)) {
      dialog = browser_dialog_;
    }
    if (!dialog) return;
    const uint64_t r3 = ctx.r3.u64;
    const uint64_t r4 = ctx.r4.u64;
    const uint64_t r5 = ctx.r5.u64;
    ctx.r3.u64 = dialog;
    sub_821C2838(ctx, base);  // menuPushDialog
    ctx.r3.u64 = r3;
    ctx.r4.u64 = r4;
    ctx.r5.u64 = r5;
  }

  static void PdMultiplayerRowImpl(PPCContext& ctx, uint8_t* base, int row) {
    namespace netplay = rex::kernel::xam::netplay;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    if (!mem) {
      ctx.r3.u64 = 0;
      return;
    }
    if (op != 6) {
      PushPendingDialog(ctx, base);
      // Direct Connect: once the typed host has answered (or not), join it
      // exactly as picking it in the browser would.
      if (row == 0 && direct_join_pending_ && !netplay::BrowseSearching()) {
        direct_join_pending_ = false;
        if (!netplay::BrowseResults().empty()) {
          const uint64_t r3 = ctx.r3.u64;
          const uint64_t r4 = ctx.r4.u64;
          const uint64_t r5 = ctx.r5.u64;
          BrowserJoin(ctx, base, 0);
          ctx.r3.u64 = r3;
          ctx.r4.u64 = r4;
          ctx.r5.u64 = r5;
        } else {
          netplay::ShowNotice("No game answered at " + last_direct_address_ +
                              " - check the address, and that the host has UDP 21000, 21001 and 3076 open");
        }
      }
    }
    (void)data;
    if (op == 6) {
      if (row == 0) {
        netplay::SetOnlineMode(false);
        netplay::SetEnabled(true);
        netplay::BrowseRefresh();
        browser_open_pending_ = browser_dialog_ != 0;
      } else {
        RequestAddressEntry();
      }
    }
    ctx.r3.u64 = 0;
  }

  template <int N>
  static void PdMultiplayerRowLabel(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = MultiplayerString(N, 0);
  }
  template <int N>
  static void PdMultiplayerRowHandler(PPCContext& ctx, uint8_t* base) {
    PdMultiplayerRowImpl(ctx, base, N);
  }

  // ---- Online page (Help & Options > Settings > Online) --------------------
  // Player name, whether online play is on, and whether the online server can
  // be reached. Four spinner rows, built the same way as the achievements
  // list: our own strings in a guest heap block, label and handler thunks.
  //
  // Only the name needs typing, which no guest menu can do; that option hands
  // over to PdNameEntryDialog.
  // Internet play: the built-in online server (tools/relay/pd_relay.py).
  // Empty until one is deployed; a net_relay_server line in the toml or on the
  // command line wins.
  static constexpr const char* kOnlineServer = "";
  static constexpr uint32_t kOnlineTid = 0x8CB8;  // "Online", the row and title
  static constexpr int kOnlineRows = 4;
  static constexpr uint32_t kOnlineStride = 128;  // label 32, then two 48-byte values
  static inline uint32_t online_dialog_ = 0;
  static inline uint32_t match_type_scratch_ = 0;  // one guest word, see PdMatchTypeHandler
  static inline uint32_t online_strings_ = 0;
  static inline std::atomic<bool> name_entry_wanted_{false};
  static inline bool name_entry_open_ = false;
  static inline std::string name_entry_prev_mnk_;
  static inline std::atomic<bool> online_warmed_{false};

  // A name to start with, picked once per install. Without this the game would
  // fall back to the Windows account name, which is often someone's real name
  // and is shown to everyone in the lobby, on the leaderboards and online.
  // Every one of these fits the 15 character name column.
  static constexpr const char* kStarterNames[] = {
      "Agent", "Big Sim", "Little Sim", "Dim Sim", "Sim bad", "Agent Bob", "Agent Dave",
      "Agent Smith", "Big Boss", "Little Boss", "Big Man", "Little Man", "Some Guy", "The Dude",
      "The Lad", "Night Gardener", "Big Money", "Big Lad", "Old Mate", "Good Mate", "The Big L",
      "The Big D", "Link", "Big J", "Big Kev", "Big Al", "Tiny Tim", "Barry", "Gary", "Dave",
      "Clive", "Bruce", "Frank", "Egg Boy", "Bob", "Ninja", "Pirate", "Cowboy", "Wizard", "Dax",
      "Robot", "Alien", "Spy", "Betty", "Master Pain", "Sniper", "Camper", "The Bear", "Wombat",
      "Possum", "Meatball", "Blade", "Noodle", "Big Bean", "Kyle", "Jeremy", "Doug",
      "Square Nut", "Slappy Dave", "Chosen One", "Big Cheese", "Big Egg", "Captain Toast",
      "Fancy Pants", "Door Guy", "Donut", "Big Slapper", "Slap Man", "Not Boris", "Natalya",
      "Trevelyan", "Disco", "Bunker Boy", "Bottles", "Klungo", "Big Boo", "Neo", "Slippy",
      "Drumstick", "Steve E", "Dr Doak", "Secret Agent", "James Ponder", "Jo Mama", "Mr Dark",
      "Perfect Dave", "Perfect Bob", "Perfect Gary", "Cannon Fodder", "Wizpig", "LAN Man"};

  // Picks a name and keeps it. Runs once, and only when no name is set, so a
  // player who has chosen one (or typed one in Player Name) keeps it, and the
  // name stays the same from then on rather than changing every launch.
  static void TickStarterName() {
    static bool done = false;
    if (done) return;
    PerfectDarkApp* app = current_instance_;
    if (!app || app->config_path().empty()) return;  // too early to save yet
    done = true;
    if (!rex::cvar::GetFlagByName("net_player_name").empty()) return;
    std::mt19937 rng{std::random_device{}()};
    const size_t count = sizeof(kStarterNames) / sizeof(kStarterNames[0]);
    const char* name = kStarterNames[std::uniform_int_distribution<size_t>(0, count - 1)(rng)];
    rex::cvar::SetFlagByName("net_player_name", name);
    SavePcSettings();
    REXLOG_INFO("[online] no player name set; this install is \"{}\"", name);
  }

  // The name other players see: net_player_name, else the Windows profile
  // name, exactly as netplay decides it.
  static std::string OnlineName() {
    namespace netplay = rex::kernel::xam::netplay;
    std::string profile_name;
    auto* kernel_state = REX_KERNEL_STATE();
    if (kernel_state) {
      const auto& profile = kernel_state->user_profile();
      if (profile) profile_name = profile->name();
    }
    return netplay::ConfiguredPlayerName(profile_name);
  }

  static bool OnlinePlayOn() { return rex::cvar::GetFlagByName("net_private_match") == "true"; }

  // Registering with the online server waits for its answer, which would stall
  // the menu, so the page kicks it off once on a thread of its own and the row
  // says "Connected" as soon as it has.
  static void WarmUpOnlineServer() {
    if (online_warmed_.exchange(true)) return;
    std::thread([] { rex::kernel::xam::netplay::StartOnline(); }).detach();
  }

  // which: 0 label, 1 first option, 2 second option.
  static uint32_t OnlineString(int row, int which) {
    namespace netplay = rex::kernel::xam::netplay;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !online_strings_) return 0;
    static constexpr uint32_t kOffset[3] = {0, 32, 80};
    static constexpr size_t kCap[3] = {32, 48, 48};
    const uint32_t addr = online_strings_ + uint32_t(row) * kOnlineStride + kOffset[which];
    const netplay::OnlineStatus status = netplay::Status();
    std::string text;
    switch (row) {
      case 0:
        if (which == 0) text = "Player Name";
        if (which == 1) text = OnlineName();
        if (which == 2) text = "Change name...";
        break;
      case 1:
        if (which == 0) text = "Online Play";
        if (which == 1) text = "Off";
        if (which == 2) text = "On";
        break;
      case 2:
        if (which == 0) text = "Online Server";
        if (which == 1) {
          if (!status.enabled) {
            text = "Starts when you play online";
          } else if (!status.server_configured) {
            text = "None - your own network";
          } else if (status.connected) {
            text = "Connected";
          } else {
            WarmUpOnlineServer();
            text = "Connecting...";
          }
        }
        break;
      case 3:
        if (which == 0) text = "Your Address";
        if (which == 1) {
          text = status.address.empty() ? std::string("Found when you host") : status.address;
        }
        break;
      default:
        break;
    }
    WriteMenuText(mem, addr, text, kCap[which]);
    return addr;
  }

  static void PdOnlineRowImpl(PPCContext& ctx, int row) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    if (!mem) {
      ctx.r3.u64 = 0;
      return;
    }
    // Your Address: every shareable address, picked to copy (see above).
    if (row == 3 && op != 24 && AddressRowOp(mem, ctx, op, data)) {
      return;
    }
    // Name: the name itself, then "Change name...". Online Play: Off / On.
    // The server row is read-only, so it has one option, its value.
    const uint32_t count = (row == 0 || row == 1) ? 2 : 1;
    switch (op) {
      case 1:
        if (data) WriteGuestU32(mem, data, count);
        ctx.r3.u64 = 0;
        return;
      case 3: {
        const uint32_t index = data ? ReadGuestU32(mem, data) : 0;
        ctx.r3.u64 = OnlineString(row, index == 0 ? 1 : 2);
        return;
      }
      case 6: {  // an option was picked
        const uint32_t index = data ? ReadGuestU32(mem, data) : 0;
        if (row == 0 && index == 1) {
          RequestNameEntry();
        } else if (row == 1) {
          // Chosen deliberately, so this one is remembered: the game will be
          // online from the start next time (and offline from the start if it
          // is switched off).
          const bool on = index != 0;
          rex::kernel::xam::netplay::SetEnabled(on);
          SavePcSettings();
          REXLOG_INFO("[online] online play switched {}", on ? "on" : "off");
        }
        ctx.r3.u64 = 0;
        return;
      }
      case 7:  // the option the row shows when it is closed
        if (data) WriteGuestU32(mem, data, (row == 1 && OnlinePlayOn()) ? 1 : 0);
        ctx.r3.u64 = 0;
        return;
      default:
        ctx.r3.u64 = 0;
        return;
    }
  }

  template <int N>
  static void PdOnlineRowLabel(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = OnlineString(N, 0);
  }
  template <int N>
  static void PdOnlineRowHandler(PPCContext& ctx, uint8_t*) {
    PdOnlineRowImpl(ctx, N);
  }
  template <std::size_t... I>
  static void FillOnlineThunks(std::index_sequence<I...>, PPCFunc** labels, PPCFunc** handlers) {
    ((labels[I] = &PdOnlineRowLabel<int(I)>, handlers[I] = &PdOnlineRowHandler<int(I)>), ...);
  }

  static void PdMatchTypeHandler(PPCContext& ctx, uint8_t* base) {
    namespace netplay = rex::kernel::xam::netplay;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    // Join Match was picked on an earlier frame: open the Multiplayer screen
    // now that the dropdown list has closed.
    if (op != 6) {
      PushPendingDialog(ctx, base);
    }
    // The list reads Join Match, Host Match, Local Multiplayer - the reverse
    // of the game's own order (0 Local, 1 Host, 2 Join) - so option indexes
    // are mirrored on the way in (ops 3, 6) and out (op 7). Everything below
    // and the game's handler work with the game's own indexes.
    const bool mirrored = mem && data && (op == 3 || op == 6);
    const uint32_t shown = mirrored ? ReadGuestU32(mem, data) : 0;
    if (mirrored) WriteGuestU32(mem, data, 2 - std::min<uint32_t>(shown, 2));
    // The menu may keep using its option word after the call, so it gets its
    // own value back.
    auto restore = [&] {
      if (mirrored) WriteGuestU32(mem, data, shown);
    };
    if (mem && data && (op == 3 || op == 6)) {
      const uint32_t index = ReadGuestU32(mem, data);
      if (op == 3 && index == kMatchTypeHost && netplay::IsJoinedSession()) {
        ctx.r3.u64 = kStrJoinedMatch;
        restore();
        return;
      }
      if (op == 6 && (index == kMatchTypeHost || index == kMatchTypeJoin)) {
        // Nothing has touched the network so far: the game's sockets are on
        // 127.0.0.1 and Windows has had no reason to ask about the firewall.
        // Picking an online match is the moment the player asks for online
        // play, so it starts here - the sockets bind for real on their next
        // use (netplay::SetEnabled -> NotifyNetplayChanged). Not saved to the
        // config: a run that never comes here never goes online. The switch
        // in Settings > Online is the one that is remembered.
        if (index == kMatchTypeJoin) {
          // Join Match: the lobby stays as it is; the Multiplayer screen opens
          // (ONLINE / LAN / DIRECT CONNECT), and its choice starts the network.
          multiplayer_open_pending_ = multiplayer_dialog_ != 0;
          ctx.r3.u64 = 0;
          restore();
          return;
        }
        // Host Match: hosted on this PC's own networks (LAN, and Direct
        // Connect for anyone who can reach it).
        netplay::SetOnlineMode(false);
        if (!netplay::Enabled()) {
          netplay::SetEnabled(true);
          netplay::ShowNotice("Hosting - Windows may ask to allow network access");
        }
      }
    }
    sub_8227E9A0(ctx, base);
    restore();
    if (op == 7 && mem && data) {
      WriteGuestU32(mem, data, 2 - std::min<uint32_t>(ReadGuestU32(mem, data), 2));
    }
  }

  // Mouse Sensitivity is a slider (issue #20; it was a list of 0.5 / 1.0 /
  // 1.5 / 2.0 / 3.0): 0.10 to 3.00 in steps of 0.05, the value shown beside it.
  // The game's own slider item (type 0x08, as Audio's volume rows): op 9
  // asks for the position (written at data), op 6 sets it (read from data),
  // op 10 asks for the text shown with it (written into the buffer data + 4 points at).
  // mnk_sensitivity keeps any value typed into perfect_dark.toml; the slider
  // shows the nearest step.
  static constexpr float kSensMin = 0.10f, kSensStep = 0.01f;
  static constexpr uint32_t kSensSteps = 290;  // (3.00 - 0.10) / 0.01

  static float CurrentMouseSens() {
    const std::string s = rex::cvar::GetFlagByName("mnk_sensitivity");
    const float v = s.empty() ? 1.0f : float(atof(s.c_str()));
    return v > 0.0f ? v : 1.0f;
  }

  static void PdMouseSensHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 9:  // slider position
        if (mem && data) {
          const float steps = (CurrentMouseSens() - kSensMin) / kSensStep;
          WriteGuestU32(mem, data, uint32_t(std::clamp(std::lround(steps), 0L, long(kSensSteps))));
        }
        break;
      case 6: {  // moved
        if (!mem || !data) break;
        const uint32_t step = std::min(ReadGuestU32(mem, data), kSensSteps);
        char buf[32];
        snprintf(buf, sizeof(buf), "%.2f", kSensMin + float(step) * kSensStep);
        if (rex::cvar::GetFlagByName("mnk_sensitivity") != buf && rex::cvar::SetFlagByName("mnk_sensitivity", buf)) {
          SavePcSettings();
        }
        break;
      }
      case 10: {  // the text shown with the slider: written into the game's
                  // buffer (data + 4 points at it, 24 bytes on its stack), for
                  // the position at data (it follows the slider while held)
        const uint32_t buffer = mem && data ? ReadGuestU32(mem, data + 4) : 0;
        if (buffer >= 0x40000000) {
          const uint32_t step = std::min(ReadGuestU32(mem, data), kSensSteps);
          char buf[16];
          snprintf(buf, sizeof(buf), "%.2f", kSensMin + float(step) * kSensStep);
          WriteGuestBytes(mem, buffer, buf, strlen(buf) + 1);
        }
        break;
      }
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // ---- Stick dead zones (issue #23) ----------------------------------------
  // The game's own dead zone (sub_8225D9F8, HANDOVER 4bx) ignores each stick
  // axis up to 10000 of 32767 (30.5%) and scales the rest by 80/22767, so full
  // deflection is 80 N64 stick units. pd_deadzone_right / pd_deadzone_left
  // (percent, 0-30; 30 = the game's own, which leaves the stick as it is) make
  // it smaller for controllers: an axis past the chosen dead zone is moved past
  // the game's 10000, its travel spread over the rest, so the game's scaling
  // still goes from 0 to 80 and full deflection is unchanged. Per axis like the
  // game's (a round zone would let a small sideways wobble trip the game's
  // digital stick directions, which some control styles use as C-buttons).
  // Applied to each input driver's state before the SDK merges them (SDK
  // SetGamepadFilterCallback), so keyboard and mouse (the MnK driver: keyboard
  // movement, mouse on the CamSpy) keep the game's response; the test pipe's
  // pad is treated as a controller. Before the merge also means it happens
  // before a network match sends the pad on: other players' sticks are theirs.
  static constexpr int kDeadZoneOriginal = 30;
  static inline uint32_t deadzone_strings_ = 0;  // the stick labels (kStickStringsSize)
  static inline uint32_t stick_dialog_ = 0;      // Settings > Gamepad Controls > Stick Settings

  // `start`: the raw value where the game first responds. Past the game's
  // 10000 for most axes, but turning (the right stick's X) also ignores the
  // first 15 of its 80 units: measured with the test pipe in Defection
  // (2026-11-12, scen\dz-ladder*.txt), 15.1 units does not turn the view and
  // 16.2 does, while looking up and down moves from 2 units. So the right X
  // starts at 16 units (10000 + 16 * 22767 / 80 = 14554), or a small push
  // would still do nothing.
  static constexpr int16_t kStartGameZone = 10001;
  static constexpr int16_t kStartTurn = 14554;

  // Stick response (issue #26, pd_stick_response_right / _left, tenths of a
  // power, 10-20): the travel past the dead zone, t = 0..1, becomes t^p before
  // it is spread from `start` to full deflection, so a small push moves less
  // and full tilt is unchanged. The N64 squared the stick for turning
  // (bondmove), but this version turns linearly: measured in Defection
  // (scen\stick-turn.txt, stick_turn.py; HANDOVER 4cm) about 3 degrees a second
  // per stick unit past the turning zone, up to 165 at 70 of 80 units. So 2.0,
  // the top of the range, is the N64's own squared feel. At the game's own dead zone ("Original")
  // only the travel the game acts on is curved: everything up to `start` is
  // passed on as it was, so the game's digital stick directions (its +-10000
  // checks) and the turning zone are unchanged.
  static constexpr int kResponseOriginal = 10;
  static constexpr int kResponseMax = 20;

  static int16_t ReshapeAxis(int16_t v, int pct, int16_t start, int response) {
    constexpr float kMax = 32767.0f;
    const float a = std::fabs(float(v));
    float zone;
    if (pct >= kDeadZoneOriginal) {
      if (a <= float(start)) return v;
      zone = float(start);
    } else {
      zone = kMax * float(pct) / 100.0f;
      if (a <= zone) return 0;
    }
    float t = std::min(1.0f, (a - zone) / (kMax - zone));
    if (response != kResponseOriginal) t = std::pow(t, float(response) / 10.0f);
    const float out = std::min(kMax, float(start) + t * (kMax - float(start)));
    return int16_t(v < 0 ? -std::lround(out) : std::lround(out));
  }

  // ---- Advanced Control (Rare's 2010 title update, re-created; HANDOVER 4co) ----------
  // The update's Southpaw and Legacy layouts and Swap Triggers act on each controller's
  // state as it is read, before anything else sees it, and not while that controller's
  // player has a menu open (so menus keep the usual sticks). Southpaw swaps the two
  // sticks; Legacy swaps only their left/right axes (the left stick turns, the right
  // strafes); both together swap only the up/down axes - the update's own rules. Here the
  // choice is one for all controllers (PC settings), where the update kept it per player.
  static constexpr uint32_t kPlayerConfigs = 0x82641950;  // 4 x 216: +109 controller (s8)
  static constexpr uint32_t kPlayerConfigSize = 216;
  static constexpr uint32_t kMenusBase = 0x826384B0;      // 4 x 8636: +5784 open dialog
  static constexpr uint32_t kMenuSize = 8636;
  static constexpr uint32_t kMenuOpenDialog = 5784;

  // Whether the player using controller `user_index` has a menu open (player 1's, when
  // no player has that controller).
  static bool MenuOpenForController(uint32_t user_index) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem) return true;
    uint32_t player = 0;
    for (uint32_t p = 0; p < 4; ++p) {
      if (int8_t(ReadGuestU8(mem, kPlayerConfigs + p * kPlayerConfigSize + 109)) == int(user_index)) {
        player = p;
        break;
      }
    }
    if (ReadGuestU32(mem, kMenusBase + player * kMenuSize + kMenuOpenDialog) != 0) return true;
    // The Quick Menu (the weapon menu on LB / RB: the N64's active menu) reads the
    // controller slot's stick values itself, so with the sticks swapped it saw one
    // stick's X and the other's Y and only moved up and down (issue #30). It is open
    // while the player's activemenumode (player +0x258; the N64's +0x250) is set:
    // the sticks stay as they are then, as in menus.
    constexpr uint32_t kGVarsPlayers = 0x82648BF8 + 100, kActiveMenuMode = 0x258;
    const uint32_t pl = ReadGuestU32(mem, kGVarsPlayers + player * 4);
    return pl >= 0x40000000 && pl < 0xA0000000 && ReadGuestU8(mem, pl + kActiveMenuMode) != 0;
  }

  // The Advanced Control page (Settings > Gamepad Controls > Advanced Control), built
  // like Stick Settings: four checkboxes, labelled with the title update's own words
  // in the game's five languages (Windows-1252, as the game's text). Labels in
  // advanced_strings_, 48 bytes each: the row, the page title, then the options.
  static constexpr int kAdvancedLabels = 9;
  static constexpr uint32_t kAdvancedLabelSize = 48;
  static inline uint32_t advanced_strings_ = 0;
  static inline uint32_t advanced_dialog_ = 0;
  static const char* AdvancedLabel(int which) {
    // English, German, French, Spanish, Italian.
    static const char* const kText[kAdvancedLabels][5] = {
        {"Advanced Control\n", "Erweiterte Steuerung\n", "Commandes avanc\xE9" "es\n", "Controles avanzados\n",
         "Comandi avanzati\n"},
        {"Advanced Control Options\n", "Erweiterte Steuerungsoptionen\n", "Options de commandes avanc\xE9" "es\n",
         "Opciones de controles avanzados\n", "Opzioni comandi avanzati\n"},
        {"Southpaw\n", "Linksh\xE4" "nder\n", "Gaucher\n", "Zurdo\n", "Per mancini\n"},
        {"Legacy\n", "Legacy\n", "Classique\n", "Antiguo\n", "Originali\n"},
        {"Secondary Fire Reset\n", "Sekund\xE4" "res Feuern zur\xFC" "cksetzen\n",
         "R\xE9" "initialiser tir secondaire\n", "Restablecer disparo secundario\n", "Reimposta Fuoco secondario\n"},
        {"Swap Triggers\n", "Schalter vertauschen\n", "Inverser les g\xE2" "chettes\n", "Cambiar gatillos\n",
         "Inverti grilletti\n"},
        {"Aim Sensitivity\n", "Zielempfindlichkeit\n", "Sensibilit\xE9" " de la vis\xE9" "e\n",
         "Sensibilidad al apuntar\n", "Sensibilit\xE0" " mira\n"},
        {"Lock Sight\n", "Blick arretieren\n", "Verrouiller la vis\xE9" "e\n", "Fijar mirilla\n",
         "Aggancia bersaglio\n"},
        // (8: on Control Options itself, not this page.)
        {"Vibration\n", "Vibration\n", "Vibration\n", "Vibraci\xF3" "n\n", "Vibrazione\n"},
    };
    int lang = 0;
    switch (running_language_) {
      case 3: lang = 1; break;
      case 4: lang = 2; break;
      case 5: lang = 3; break;
      case 6: lang = 4; break;
      default: break;
    }
    return kText[which][lang];
  }
  template <int kWhich>
  static void PdLabelAdvanced(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = advanced_strings_ ? advanced_strings_ + uint32_t(kWhich) * kAdvancedLabelSize : 0;
  }
  // A checkbox (menu item type 0x09): op 8 asks for its state (returned in r3), op 6
  // sets it from the word at r5.
  static const char* AdvancedCvar(int which) {
    switch (which) {
      case 2: return "pd_southpaw";
      case 3: return "pd_legacy_controls";
      case 4: return "pd_secondary_fire_reset";
      case 7: return "pd_lock_sight";
      case 8: return "input_vibration";  // (the SDK's: every controller)
      default: return "pd_swap_triggers";
    }
  }

  // Aim Sensitivity (label 6): a slider of 17 steps. Step 0 is "Original" (1.3's fixed
  // aiming speed, pd_aim_sensitivity -1); steps 1-17 are the title update's 0-255 in
  // sixteenths (step 9 = 128, the update's default), shown as 0-100%.
  static constexpr uint32_t kAimSensSteps = 17;
  static uint32_t AimSensStep(int sens) {
    if (sens < 0) return 0;
    return 1 + uint32_t(std::lround(double(std::min(sens, 255)) * 16.0 / 255.0));
  }
  static void PdAimSensHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    switch (op) {
      case 9:  // slider position
        if (mem && data) WriteGuestU32(mem, data, AimSensStep(int(REXCVAR_GET(pd_aim_sensitivity))));
        break;
      case 6: {  // moved
        if (!mem || !data) break;
        const uint32_t step = std::min(ReadGuestU32(mem, data), kAimSensSteps);
        const int sens = step == 0 ? -1 : int(std::lround(double(step - 1) * 255.0 / 16.0));
        const std::string value = std::to_string(sens);
        if (rex::cvar::GetFlagByName("pd_aim_sensitivity") != value &&
            rex::cvar::SetFlagByName("pd_aim_sensitivity", value)) {
          SavePcSettings();
        }
        break;
      }
      case 10: {  // the text shown with the slider
        const uint32_t buffer = mem && data ? ReadGuestU32(mem, data + 4) : 0;
        if (buffer >= 0x40000000) {
          const uint32_t step = std::min(ReadGuestU32(mem, data), kAimSensSteps);
          char buf[16];
          if (step == 0) snprintf(buf, sizeof(buf), "Original");
          else snprintf(buf, sizeof(buf), "%u%%", unsigned(std::lround(double(step - 1) * 100.0 / 16.0)));
          WriteGuestBytes(mem, buffer, buf, strlen(buf) + 1);
        }
        break;
      }
      default:
        break;
    }
    ctx.r3.u64 = 0;
  }
  template <int kWhich>
  static void PdAdvancedCheckbox(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const char* name = AdvancedCvar(kWhich);
    const uint32_t op = ctx.r3.u32;
    if (op == 8) {
      ctx.r3.u64 = rex::cvar::GetFlagByName(name) == "true" ? 1 : 0;
      return;
    }
    if (op == 6 && mem && ctx.r5.u32) {
      const char* value = ReadGuestU32(mem, ctx.r5.u32) ? "true" : "false";
      if (rex::cvar::GetFlagByName(name) != value && rex::cvar::SetFlagByName(name, value)) {
        SavePcSettings();
        if (kWhich == 8) {
          REXLOG_INFO("[input] Vibration {}", value[0] == 't' ? "on" : "off");
          // Off: stop the motors now, not at the game's next request.
          auto* input = app && app->runtime()
                            ? dynamic_cast<rex::input::InputSystem*>(app->runtime()->input_system())
                            : nullptr;
          if (input && value[0] == 'f') {
            for (uint32_t u = 0; u < 4; ++u) {
              rex::input::X_INPUT_VIBRATION off{};
              input->SetState(u, &off);
            }
          }
        }
      }
    }
    ctx.r3.u64 = 0;
  }

  static void FilterGamepad(const rex::input::InputDriver& driver, uint32_t user_index,
                            rex::input::X_INPUT_GAMEPAD& pad) {
    if (dynamic_cast<const rex::input::mnk::MnkInputDriver*>(&driver)) {
      // The mouse on the CamSpy (StickLookActive): its height in kicks.
      if (camspy_mouse_height_) pad.thumb_ry = CamSpyHeight(pad.thumb_ry);
      // Crouch Keys Toggle / Hold: the Crouch key is not the left stick's click (CrouchKeysTick),
      // except where the keys work as One Key (network matches, a wheel binding).
      constexpr uint16_t kLeftThumb = 0x0040;  // XINPUT_GAMEPAD_LEFT_THUMB
      if (CrouchKeysMode() != kCrouchOneKey && !crouch_keys_off_.load())
        pad.buttons = uint16_t(uint16_t(pad.buttons) & ~kLeftThumb);
      return;
    }
    // D-pad Down in play: the graphics switch (pd_n64_textures_pad). The press
    // is hidden from the game while playing; in menus it passes through.
    {
      // The filter runs for every driver for the same player (SDL, the test
      // pipe's pad), so each driver keeps its own "was down": shared, a pad
      // that is down on one driver and up on another made every poll a press.
      constexpr uint16_t kDpadDown = 0x0002;  // XINPUT_GAMEPAD_DPAD_DOWN
      static std::mutex mutex;
      static std::map<std::pair<const void*, uint32_t>, bool> was_down;
      const bool down = (uint16_t(pad.buttons) & kDpadDown) != 0;
      bool pressed = false;
      {
        std::lock_guard<std::mutex> lock(mutex);
        bool& prev = was_down[{static_cast<const void*>(&driver), user_index}];
        pressed = down && !prev;
        prev = down;
      }
      if (pad_switch_in_play_.load() && REXCVAR_GET(pd_n64_textures_pad)) {
        if (pressed) pad_switch_requested_ = true;
        if (down) pad.buttons = uint16_t(uint16_t(pad.buttons) & ~kDpadDown);
      }
    }
    // Test: the test pipe's pad stands in for the mouse (test windows have none).
    if (REXCVAR_GET(pd_test_camspy_mouse)) {
      const char* target = StickLookTarget();
      if (target && std::string_view(target) == "the CamSpy") pad.thumb_ry = CamSpyHeight(pad.thumb_ry);
    }
    const int right = std::clamp(int(REXCVAR_GET(pd_deadzone_right)), 0, kDeadZoneOriginal);
    const int left = std::clamp(int(REXCVAR_GET(pd_deadzone_left)), 0, kDeadZoneOriginal);
    const int right_curve = std::clamp(int(REXCVAR_GET(pd_stick_response_right)), kResponseOriginal, kResponseMax);
    const int left_curve = std::clamp(int(REXCVAR_GET(pd_stick_response_left)), kResponseOriginal, kResponseMax);
    // Advanced Control: which axes trade places (none while a menu is open).
    const bool southpaw = REXCVAR_GET(pd_southpaw);
    const bool legacy = REXCVAR_GET(pd_legacy_controls);
    const bool swap_triggers = REXCVAR_GET(pd_swap_triggers);
    bool swap_x = false, swap_y = false;
    if ((southpaw || legacy || swap_triggers) && !MenuOpenForController(user_index)) {
      swap_x = southpaw != legacy;  // Southpaw alone or Legacy alone
      swap_y = southpaw;            // Southpaw, with or without Legacy
      if (swap_triggers) {
        const uint8_t lt = pad.left_trigger;
        pad.left_trigger = pad.right_trigger;
        pad.right_trigger = lt;
      }
    }
    // Both at the game's own: the pad is left exactly as the driver gave it. Each
    // physical stick keeps its own dead zone and response; an X axis that will turn
    // the view (the game's right X) starts where turning starts.
    if (right < kDeadZoneOriginal || right_curve != kResponseOriginal) {
      pad.thumb_rx = ReshapeAxis(pad.thumb_rx, right, swap_x ? kStartGameZone : kStartTurn, right_curve);
      pad.thumb_ry = ReshapeAxis(pad.thumb_ry, right, kStartGameZone, right_curve);
    }
    if (left < kDeadZoneOriginal || left_curve != kResponseOriginal) {
      pad.thumb_lx = ReshapeAxis(pad.thumb_lx, left, swap_x ? kStartTurn : kStartGameZone, left_curve);
      pad.thumb_ly = ReshapeAxis(pad.thumb_ly, left, kStartGameZone, left_curve);
    }
    if (swap_x) {
      const int16_t lx = pad.thumb_lx;
      pad.thumb_lx = pad.thumb_rx;
      pad.thumb_rx = lx;
    }
    if (swap_y) {
      const int16_t ly = pad.thumb_ly;
      pad.thumb_ly = pad.thumb_ry;
      pad.thumb_ry = ly;
    }
  }

  // Registered once the runtime's input system exists (TickInput, every frame).
  static void EnsureGamepadFilter() {
    static bool done = false;
    if (done) return;
    PerfectDarkApp* app = current_instance_;
    auto* input = app && app->runtime()
                      ? dynamic_cast<rex::input::InputSystem*>(app->runtime()->input_system())
                      : nullptr;
    if (!input) return;
    input->SetGamepadFilterCallback(&FilterGamepad);
    done = true;
    REXLOG_INFO("[input] controller dead zones: right {}%, left {}% ({} is the game's own); "
                "response: right {:.1f}, left {:.1f} (1.0 is the game's own)",
                int(REXCVAR_GET(pd_deadzone_right)), int(REXCVAR_GET(pd_deadzone_left)), kDeadZoneOriginal,
                REXCVAR_GET(pd_stick_response_right) / 10.0, REXCVAR_GET(pd_stick_response_left) / 10.0);
    if (deck_stick_default_) {
      REXLOG_INFO("[input] {}: the right stick's response defaults to 1.2 here", SteamDeckModel());
    }
  }

  // Labels, 32 bytes each in deadzone_strings_: the dead zones at +0 / +32, the
  // response rows at +64 / +96, the Stick Settings row and page title at +128.
  static constexpr uint32_t kStickStringsSize = 160;
  static void PdLabelDeadZoneRight(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = deadzone_strings_; }
  static void PdLabelDeadZoneLeft(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = deadzone_strings_ + 32; }
  static void PdLabelResponseRight(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = deadzone_strings_ + 64; }
  static void PdLabelResponseLeft(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = deadzone_strings_ + 96; }
  static void PdLabelStickSettings(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = deadzone_strings_ + 128; }

  // Right / Left Stick Response: a slider like the dead zones, 0-10 steps for
  // 1.0-2.0 ("Original" at 1.0, otherwise the power, "1.5").
  template <bool kRight>
  static void PdResponseHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const char* name = kRight ? "pd_stick_response_right" : "pd_stick_response_left";
    constexpr uint32_t kSteps = kResponseMax - kResponseOriginal;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    switch (op) {
      case 9:  // slider position
        if (mem && data) {
          const int v = kRight ? int(REXCVAR_GET(pd_stick_response_right)) : int(REXCVAR_GET(pd_stick_response_left));
          WriteGuestU32(mem, data, uint32_t(std::clamp(v, kResponseOriginal, kResponseMax) - kResponseOriginal));
        }
        break;
      case 6: {  // moved
        if (!mem || !data) break;
        const std::string value = std::to_string(kResponseOriginal + std::min(ReadGuestU32(mem, data), kSteps));
        if (rex::cvar::GetFlagByName(name) != value && rex::cvar::SetFlagByName(name, value)) {
          SavePcSettings();
        }
        break;
      }
      case 10: {  // the text shown with the slider (into the buffer data + 4 points at)
        const uint32_t buffer = mem && data ? ReadGuestU32(mem, data + 4) : 0;
        if (buffer >= 0x40000000) {
          const uint32_t step = std::min(ReadGuestU32(mem, data), kSteps);
          char buf[16];
          if (step == 0) snprintf(buf, sizeof(buf), "Original");
          else snprintf(buf, sizeof(buf), "%u.%u", (kResponseOriginal + step) / 10, (kResponseOriginal + step) % 10);
          WriteGuestBytes(mem, buffer, buf, strlen(buf) + 1);
        }
        break;
      }
      default:
        break;
    }
    ctx.r3.u64 = 0;
  }

  // A slider, as Mouse Sensitivity: 0 to 30 in steps of 1, the value shown
  // beside it ("Original" at 30). Ops as PdMouseSensHandler.
  template <bool kRight>
  static void PdDeadZoneHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const char* name = kRight ? "pd_deadzone_right" : "pd_deadzone_left";
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    switch (op) {
      case 9:  // slider position
        if (mem && data) {
          const int v = kRight ? int(REXCVAR_GET(pd_deadzone_right)) : int(REXCVAR_GET(pd_deadzone_left));
          WriteGuestU32(mem, data, uint32_t(std::clamp(v, 0, kDeadZoneOriginal)));
        }
        break;
      case 6: {  // moved
        if (!mem || !data) break;
        const std::string value = std::to_string(std::min<uint32_t>(ReadGuestU32(mem, data), kDeadZoneOriginal));
        if (rex::cvar::GetFlagByName(name) != value && rex::cvar::SetFlagByName(name, value)) {
          SavePcSettings();
        }
        break;
      }
      case 10: {  // the text shown with the slider (into the buffer data + 4 points at)
        const uint32_t buffer = mem && data ? ReadGuestU32(mem, data + 4) : 0;
        if (buffer >= 0x40000000) {
          const uint32_t step = std::min<uint32_t>(ReadGuestU32(mem, data), kDeadZoneOriginal);
          char buf[16];
          if (step == uint32_t(kDeadZoneOriginal)) snprintf(buf, sizeof(buf), "Original");
          else snprintf(buf, sizeof(buf), "%u%%", step);
          WriteGuestBytes(mem, buffer, buf, strlen(buf) + 1);
        }
        break;
      }
      default:
        break;
    }
    ctx.r3.u64 = 0;
  }

  static bool GetPcInvertLook() {
    std::string value = rex::cvar::GetFlagByName("mnk_invert_y");
    return value == "true" || value == "1";
  }

  static void SetPcInvertLook(bool enabled) {
    if (rex::cvar::SetFlagByName("mnk_invert_y", enabled ? "true" : "false")) {
      SavePcSettings();
    }
  }

  static void PdInvertLookMenuHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetPcInvertLook, &SetPcInvertLook);
  }

  // Scale with Zoom (issue #37): Keyboard & Mouse, under Invert Look.
  static bool GetZoomLookScale() { return CvarOn("pd_zoom_look_scale"); }
  static void SetZoomLookScale(bool on) { SetCvarOn("pd_zoom_look_scale", on, "Scale with Zoom"); }
  static void PdZoomLookScaleHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetZoomLookScale, &SetZoomLookScale);
  }

  static void PdGameDisplayMenuHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrWindowed, kStrFullscreen, &GetPcFullscreen, &SetPcFullscreen);
  }

  static void PdVsyncMenuHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetPcVsync, &SetPcVsync);
  }

  static void PdShowFpsMenuHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetPcShowFps, &SetPcShowFps);
  }

  // TEMP_MENU_SCAN: the keyboard bindings shown on the PC Controls page.
  // Perfect Dark's Classic scheme only exposes these controls, so this is the
  // complete set that can be bound - melee, grenades, night vision and weapon
  // select 1-4 are Quick Menu actions, not pad buttons, and cannot appear here.
  struct BindRow {
    const char* label;
    const char* cvar;
    const char* fallback;  // the shipped default, restored by "Reset to default"
  };
  static const BindRow* BindRows() {
    static const BindRow kRows[] = {
        {"Fire", "keybind_right_trigger", "LMB"},
        {"Aim", "keybind_left_trigger", "RMB"},
        {"Reload", "keybind_x", "R"},
        {"Use / Activate", "keybind_a", "E"},
        {"Next Weapon", "keybind_y", "WheelUp"},
        {"Previous Weapon", "keybind_b", "WheelDown"},
        // Crouch Keys (issue #44): with Hold or Toggle, Crouch is the half crouch and Full Crouch
        // the full one (CrouchKeysTick); with One Key, Crouch steps through both as on the 360.
        {"Crouch", "keybind_lstick_press", "Control"},
        {"Full Crouch", "pd_key_full_crouch", "Z"},
        {"Zoom", "keybind_rstick_press", "MMB"},
        {"Weapon Menu", "keybind_left_shoulder", "Q"},
        {"Secondary Fire", "keybind_right_shoulder", "F"},
        {"Objectives", "keybind_back", "Tab"},
        {"Pause", "keybind_start", "Escape"},
        {"Move Forward", "keybind_lstick_up", "W"},
        {"Move Back", "keybind_lstick_down", "S"},
        {"Strafe Left", "keybind_lstick_left", "A"},
        {"Strafe Right", "keybind_lstick_right", "D"},
        // Not a pad button: the Texture Pack 1 / 2 switch (Settings > Graphics > Texture Packs).
        {"Switch Graphics", "pd_n64_textures_key", "G"},
    };
    return kRows;
  }
  // The right-stick keys (Look Up/Down/Left/Right) are not listed: the mouse
  // does the looking, they ship unbound, and a row that always reads "-" only
  // makes the page longer. The binds themselves still exist for anyone who
  // wants them in perfect_dark.toml.
  static constexpr int kBindRowCount = 18;

  // Each binding row is a dropdown. Entry 0 is the current key - it is what the
  // row shows, because op 7 always reports it as selected - and the rest are
  // commands. Their text lives in scratch at kBindOptionStrings.
  static constexpr uint32_t kBindOptionStrings = 0x82675400;  // 3 x 32
  static constexpr int kBindOptionCount = 4;
  static constexpr const char* kBindOptionText[3] = {"Change key\n", "Add a second key\n",
                                                     "Reset to default\n"};

  static std::vector<std::string> SplitKeys(const std::string& value) {
    std::vector<std::string> keys;
    size_t start = 0;
    while (start <= value.size()) {
      const size_t comma = value.find(',', start);
      std::string key =
          value.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
      while (!key.empty() && key.front() == ' ') key.erase(0, 1);
      while (!key.empty() && key.back() == ' ') key.pop_back();
      if (!key.empty()) keys.push_back(key);
      if (comma == std::string::npos) break;
      start = comma + 1;
    }
    return keys;
  }

  static std::string JoinKeys(const std::vector<std::string>& keys) {
    std::string value;
    for (const auto& key : keys) {
      if (!value.empty()) value += ",";
      value += key;
    }
    return value;
  }

  // The config names ("LMB", "WheelUp", "Control") read poorly in a menu.
  static std::string KeyDisplayName(const std::string& key) {
    static const std::pair<const char*, const char*> kNames[] = {
        {"LMB", "Left Mouse"},   {"RMB", "Right Mouse"},  {"MMB", "Middle Mouse"},
        {"Mouse4", "Mouse 4"},   {"Mouse5", "Mouse 5"},
        {"WheelUp", "Wheel Up"}, {"WheelDown", "Wheel Down"}, {"Control", "Ctrl"},
        {"Escape", "Esc"},       {"Return", "Enter"},     {"PageUp", "Page Up"},
        {"PageDown", "Page Down"}, {"CapsLock", "Caps Lock"}, {"LBracket", "["},
        {"RBracket", "]"},       {"Semicolon", ";"},      {"Quote", "'"},
        {"Comma", ","},          {"Period", "."},         {"Slash", "/"},
        {"Backslash", "\\"},     {"Backtick", "`"},       {"Minus", "-"},
        {"Plus", "="},
    };
    for (const auto& [raw, nice] : kNames) {
      if (key == raw) return nice;
    }
    return key;
  }

  static std::string FormatBinding(const std::string& value) {
    const auto keys = SplitKeys(value);
    if (keys.empty()) return "-";
    std::string text;
    for (const auto& key : keys) {
      if (!text.empty()) text += " / ";
      text += KeyDisplayName(key);
    }
    return text;
  }

  // Shared body: publishes the current key for a row as its value text. The
  // value is read from the cvar every time the menu asks, so it always reflects
  // what is actually bound rather than a snapshot taken at install time.
  static void PdBindRowImpl(PPCContext& ctx, int row) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, kBindOptionCount);
        break;
      case 3: {
        const uint32_t index = mem ? ReadGuestU32(mem, data) : 0;
        if (index >= 1 && index < uint32_t(kBindOptionCount)) {
          ret = kBindOptionStrings + (index - 1) * kBindRowStride;
          break;
        }
        const uint32_t addr = BindValueStrings() + uint32_t(row) * kBindRowStride;
        if (mem) {
          std::string value;
          if (capture_row_.load() == row) {
            value = "Press a key...";
          } else if (notice_row_.load() == row && NowMs() < notice_until_ms_.load()) {
            value = std::string("Taken by ") + BindRows()[notice_other_.load()].label;
          } else {
            value = FormatBinding(rex::cvar::GetFlagByName(BindRows()[row].cvar));
          }
          if (value.size() > kBindRowStride - 3) value.resize(kBindRowStride - 3);
          value += "\n";
          WriteGuestBytes(mem, addr, value.c_str(), value.size() + 1);
        }
        ret = addr;
        break;
      }
      case 6: {
        const uint32_t index = mem ? ReadGuestU32(mem, data) : 0;
        if (index == 1 || index == 2) {
          BeginKeyCapture(row, index == 2);
        } else if (index == 3) {
          SetRowKeys(row, SplitKeys(BindRows()[row].fallback));
          SavePcSettings();
        }
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, 0);
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // --- key rebinding -------------------------------------------------------
  // "Change key" / "Add a second key" arm a capture from the guest thread. The
  // UI thread (TickKeyCapture, every frame) waits until every key is up - the key
  // that confirmed the dropdown is still down - then takes the next key, mouse
  // button or wheel notch and writes it. The game must not also treat that press
  // as menu input, so mnk_mode is switched off for the duration (the MnK driver
  // reads it on every poll) and restored once everything is released again.
  enum CapturePhase : int { kCaptureIdle = 0, kCaptureWaitRelease, kCaptureListen, kCaptureFinish };
  static inline std::atomic<int> capture_row_{-1};
  static inline std::atomic<int> capture_phase_{kCaptureIdle};
  static inline std::atomic<bool> capture_append_{false};
  static inline std::atomic<int> capture_wheel_{0};
  static inline std::atomic<int64_t> capture_deadline_ms_{0};
  static inline std::string capture_prev_mnk_;
  // A refused "Add a second key" shows "Taken by <action>" on the row briefly.
  static inline std::atomic<int> notice_row_{-1};
  static inline std::atomic<int> notice_other_{0};
  static inline std::atomic<int64_t> notice_until_ms_{0};

  static int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
  }

  static void BeginKeyCapture(int row, bool append) {
    if (capture_phase_.load() != kCaptureIdle) return;
    capture_prev_mnk_ = rex::cvar::GetFlagByName("mnk_mode");
    rex::cvar::SetFlagByName("mnk_mode", "false");
    capture_append_ = append;
    capture_wheel_ = 0;
    capture_deadline_ms_ = NowMs() + 10000;
    capture_row_ = row;
    capture_phase_ = kCaptureWaitRelease;  // published last: the UI thread keys off it
    REXLOG_INFO("[rebind] {}: waiting for a key ({})", BindRows()[row].label,
                append ? "add second" : "replace");
  }

  // Gives `row` exactly `keys` and takes each of them off every other action. An
  // action left with nothing receives this row's previous keys, so a clash is a
  // swap and no action ends up unbound.
  static void SetRowKeys(int row, std::vector<std::string> keys) {
    const BindRow* rows = BindRows();
    const auto previous = SplitKeys(rex::cvar::GetFlagByName(rows[row].cvar));
    std::vector<std::string> spare;
    for (const auto& key : previous) {
      if (std::find(keys.begin(), keys.end(), key) == keys.end()) spare.push_back(key);
    }
    for (int j = 0; j < kBindRowCount; ++j) {
      if (j == row) continue;
      auto others = SplitKeys(rex::cvar::GetFlagByName(rows[j].cvar));
      const size_t before = others.size();
      others.erase(std::remove_if(others.begin(), others.end(),
                                  [&](const std::string& key) {
                                    return std::find(keys.begin(), keys.end(), key) != keys.end();
                                  }),
                   others.end());
      if (others.size() == before) continue;
      if (others.empty()) {
        if (spare.empty()) continue;  // nothing to hand over: leave the key shared
        others = spare;
        spare.clear();
      }
      rex::cvar::SetFlagByName(rows[j].cvar, JoinKeys(others));
      REXLOG_INFO("[rebind] {} -> {}", rows[j].label, JoinKeys(others));
    }
    rex::cvar::SetFlagByName(rows[row].cvar, JoinKeys(keys));
    REXLOG_INFO("[rebind] {} -> {}", rows[row].label, JoinKeys(keys));
  }

  static bool AnyInputDown() {
    for (int vk = 1; vk < 255; ++vk) {
      if (GetAsyncKeyState(vk) & 0x8000) return true;
    }
    return false;
  }

  // Esc cancels, and F4 / F7 / F9 open runtime panels, so none of them can be
  // captured. The generic Shift/Ctrl/Alt codes are used rather than left/right.
  static bool IsCaptureExcluded(int vk) {
    switch (vk) {
      case VK_ESCAPE:
      case VK_F4:
      case VK_F7:
      case VK_F9:
      case VK_LWIN:
      case VK_RWIN:
      case VK_APPS:
        return true;
      default:
        return vk >= VK_LSHIFT && vk <= VK_RMENU;
    }
  }

  static std::string CaptureName(int vk) {
    if (vk == VK_RETURN) return "Return";  // also listed as NumpadEnter
    return rex::ui::VirtualKeyToString(static_cast<rex::ui::VirtualKey>(vk));
  }

  static void BeginCaptureFinish(const char* outcome) {
    const int row = capture_row_.load();
    if (row >= 0) REXLOG_INFO("[rebind] {}: {}", BindRows()[row].label, outcome);
    capture_deadline_ms_ = NowMs() + 3000;
    capture_phase_ = kCaptureFinish;
  }

  static void TickKeyCapture(bool focused) {
    const int phase = capture_phase_.load();
    if (phase == kCaptureIdle) return;
    const int row = capture_row_.load();
    const bool expired = NowMs() > capture_deadline_ms_.load();
    if (phase == kCaptureWaitRelease) {
      if (!AnyInputDown()) {
        capture_wheel_ = 0;
        capture_phase_ = kCaptureListen;
      } else if (expired) {
        BeginCaptureFinish("timed out");
      }
    } else if (phase == kCaptureListen) {
      if (expired) {
        BeginCaptureFinish("timed out, nothing changed");
        return;
      }
      if (!focused) return;
      if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
        BeginCaptureFinish("cancelled");
        return;
      }
      std::string key;
      const int wheel = capture_wheel_.exchange(0);
      // The crouch keys are read as keys (CrouchKeysTick), which a wheel notch is not.
      const std::string row_cvar = (row >= 0 && row < kBindRowCount) ? BindRows()[row].cvar : "";
      const bool crouch_row = row_cvar == "keybind_lstick_press" || row_cvar == "pd_key_full_crouch";
      if (!crouch_row && wheel > 0) key = "WheelUp";
      if (!crouch_row && wheel < 0) key = "WheelDown";
      for (int vk = 1; key.empty() && vk < 255; ++vk) {
        if (IsCaptureExcluded(vk) || !(GetAsyncKeyState(vk) & 0x8000)) continue;
        key = CaptureName(vk);
      }
      if (key.empty()) return;
      std::vector<std::string> keys;
      if (capture_append_) {
        // Adding a key that is another action's only key would leave that
        // action unbound (or, if kept, make one key do two things), so refuse
        // and say which action has it. "Change key" swaps instead.
        for (int j = 0; j < kBindRowCount; ++j) {
          if (j == row) continue;
          const auto others = SplitKeys(rex::cvar::GetFlagByName(BindRows()[j].cvar));
          if (others.size() == 1 && others[0] == key) {
            notice_other_ = j;
            notice_until_ms_ = NowMs() + 4000;
            notice_row_ = row;
            BeginCaptureFinish("refused, key is the only one on another action");
            return;
          }
        }
        keys = SplitKeys(rex::cvar::GetFlagByName(BindRows()[row].cvar));
        if (std::find(keys.begin(), keys.end(), key) == keys.end()) {
          if (keys.size() >= 2) keys.resize(1);
          keys.push_back(key);
        }
      } else {
        keys = {key};
      }
      SetRowKeys(row, keys);
      BeginCaptureFinish("bound");
    } else if (phase == kCaptureFinish) {
      // Hand input back only once the captured key is up again, so it cannot
      // also land on the menu.
      if (!AnyInputDown() || expired) {
        rex::cvar::SetFlagByName("mnk_mode", capture_prev_mnk_);
        SavePcSettings();
        capture_row_ = -1;
        capture_phase_ = kCaptureIdle;
      }
    }
  }

  // Wheel notches are not visible to GetAsyncKeyState, so they come in through
  // a window input listener. It never marks events handled.
  class RebindWheelListener : public rex::ui::WindowInputListener {
   public:
    void OnMouseWheel(rex::ui::MouseEvent& e) override {
      const int detents = e.scroll_y() / int(rex::ui::MouseEvent::kScrollPerDetent);
      // A menu that is one long list scrolls with the wheel, which suits it far
      // better than pushing the pointer at it (TickMenuMouse).
      if (detents != 0 && menu_mouse_active_) menu_wheel_ += detents;
      if (capture_phase_.load() != kCaptureListen) return;
      if (detents != 0) capture_wheel_ = detents > 0 ? 1 : -1;
    }
  };
  static inline RebindWheelListener rebind_wheel_listener_;

  // Distinct thunk per row so each menuitem gets its own guest address; the
  // template gives us one function instance per row without the boilerplate.
  template <int N>
  static void PdBindRowLabel(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = BindLabelStrings() + uint32_t(N) * kBindRowStride;
  }
  template <int N>
  static void PdBindRowHandler(PPCContext& ctx, uint8_t*) {
    PdBindRowImpl(ctx, N);
  }

  // TEMP_MENU_SCAN: native C++ implementation of a guest `menuitem` handler,
  // registered at a guest address via FunctionDispatcher::AllocateThunk so the
  // game's own menu code can call straight into it.
  //
  // Protocol reverse-engineered from sub_821AACC8 (the stock "2-Player Screen
  // Split" spinner handler), which dispatches on r3 with r5 pointing at a
  // scratch word:
  //   op 1 -> write the number of options into data[0] (NOT a return value)
  //   op 3 -> data[0] holds the option index; return a char* to its label in r3
  //   op 6 -> data[0] holds the newly chosen index; apply it
  //   op 7 -> write the currently selected index into data[0]
  // Everything else returns 0. The menu also sends ops 2/12/14/24/25/26 that
  // sub_821AACC8 ignores (its dispatch only covers r3 in 1..7), so we do too.
  //
  // Pressing A on the row opens the game's own dropdown list of the option
  // labels; picking one sends op 6.
  static void PdResolutionMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;

    switch (op) {
      case 1:
        // GET_OPTION_COUNT. sub_821AACC8 (the stock spinner handler) writes the
        // count to *r5 and returns 0 in r3 - it is NOT a return value. Getting
        // this wrong makes the menu read a count of 0 and swallow every press.
        if (mem) WriteGuestU32(mem, data, 4);
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 3) i = 0;
        ret = kResOptionStrings + i * 16;
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 3) i = 0;
        ApplyPcResolutionIndex(static_cast<int32_t>(i));
        break;
      }
      case 7:
        if (mem) {
          WriteGuestU32(mem, data, static_cast<uint32_t>(GetPcResolutionIndex()));
        }
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // Replace a phrase *inside* a string in the game's table, keeping whatever
  // follows it. ReplaceGuestString writes its NUL at the end of the
  // replacement, so it throws away the rest of the sentence: renaming
  // "Xbox LIVE Quick Match" also chopped the help line that mentions it in
  // passing. This one shuffles the tail down instead, so only the phrase
  // changes. As before the replacement must be no longer than the phrase.
  //
  // A phrase can also occur in data that is not text, so a match only counts
  // when it sits in a plausible string: no control codes other than newlines
  // and tabs, and a NUL within kMaxGuestString.
  //
  // With whole_string a phrase only counts when it is the entire string, for
  // words that also occur inside other entries ("Friends" is a leaderboard
  // filter and half of "Invite Friends").
  static constexpr size_t kMaxGuestString = 4096;

  // One phrase to swap, and how many copies were found.
  struct GuestSwap {
    const char* from;
    const char* to;
    bool whole_string = false;
    int copies = 0;
  };

  // Rewrite a phrase in place, shifting the tail of its string down. Returns
  // false when it is not a plausible string (no control codes other than
  // newlines and tabs, and a NUL within kMaxGuestString) - the same bytes can
  // occur in data that is not text. The help pages are Windows-1252, so bytes
  // above 0x7e count as text.
  static bool ApplyGuestSwap(uint8_t* host, size_t region_size, size_t off, const GuestSwap& swap,
                             size_t flen, size_t rlen) {
    if (swap.whole_string && (off == 0 || host[off - 1] != 0 || host[off + flen] != 0)) {
      return false;
    }
    size_t end = off + flen;
    const size_t limit = std::min<size_t>(region_size, off + kMaxGuestString);
    while (end < limit && host[end] != 0) {
      const uint8_t c = host[end];
      if (c < 0x20 && c != '\n' && c != '\t' && c != '\r') return false;
      ++end;
    }
    if (end >= limit || host[end] != 0) return false;
    const size_t tail = end - (off + flen);
    memcpy(host + off, swap.to, rlen);
    memmove(host + off + rlen, host + off + flen, tail);
    memset(host + off + rlen + tail, 0, flen - rlen + 1);
    return true;
  }

  // Apply every swap in one walk of guest memory. Walking it costs about half
  // a second, so doing that once per phrase is what it used to do - with two
  // dozen phrases that is ten seconds of a blocked UI thread, which ate the
  // intro. Candidates are bucketed by first byte, so most offsets cost one
  // lookup.
  //
  // At a given offset the swaps are tried in table order, which is what keeps
  // "Xbox LIVE Quick Match: Competitive..." ahead of "Xbox LIVE Quick Match":
  // a sentence that quotes a menu name starts at or before the name itself.
  //
  // It walks the image and the blocks that hold the game's text (see
  // ForEachCommittedRegion for why not all of memory).
  static void ReplaceGuestStrings(rex::memory::Memory* mem, GuestSwap* swaps, size_t count) {
    std::vector<uint8_t> buckets[256];
    std::vector<size_t> lengths(count);
    for (size_t i = 0; i < count; ++i) {
      lengths[i] = strlen(swaps[i].from);
      if (lengths[i] == 0 || strlen(swaps[i].to) > lengths[i]) continue;
      buckets[uint8_t(swaps[i].from[0])].push_back(uint8_t(i));
    }
    auto scan = [&](uint32_t region_addr, uint32_t region_size) {
      uint8_t* host = mem->TranslateVirtual<uint8_t*>(region_addr);
      if (!host || region_size < 2) return;
      for (size_t off = 0; off + 1 < region_size; ++off) {
        const std::vector<uint8_t>& candidates = buckets[host[off]];
        if (candidates.empty()) continue;
        for (const uint8_t index : candidates) {
          GuestSwap& swap = swaps[index];
          const size_t flen = lengths[index];
          if (off + flen + 1 > region_size) continue;
          if (memcmp(host + off, swap.from, flen) != 0) continue;
          const size_t rlen = strlen(swap.to);
          if (!ApplyGuestSwap(host, region_size, off, swap, flen, rlen)) continue;
          ++swap.copies;
          off += rlen;  // carry on after the replacement
          break;
        }
      }
    };
    ForEachImageRegion(mem, scan);
    for (const auto& [begin, end] : GuestTextBlocks(mem)) ForEachCommittedRegionIn(mem, begin, end, scan);
  }

  // The allocations that hold the game's text: the block behind every string
  // the text table points at (GuestTextSlot), skipping the image. The game
  // keeps them for the run - the table would dangle otherwise - so they are
  // safe to read while it runs. Our own OverrideText strings are among them
  // (system heap, never freed).
  static std::vector<std::pair<uint32_t, uint32_t>> GuestTextBlocks(rex::memory::Memory* mem) {
    std::vector<std::pair<uint32_t, uint32_t>> blocks;
    constexpr uint32_t kBankStarts = 0x825F76A8;
    constexpr uint32_t kTablePtr = 0x825F77D0;
    auto block_of = [&](uint32_t addr, std::pair<uint32_t, uint32_t>* out) {
      auto* heap = mem->LookupHeap(addr);
      rex::memory::HeapAllocationInfo info{};
      if (!heap || !heap->QueryRegionInfo(addr, &info) || !info.allocation_size) return false;
      if (!(info.state & rex::memory::kMemoryAllocationCommit)) return false;
      *out = {info.allocation_base, uint32_t(std::min<uint64_t>(uint64_t(info.allocation_base) +
                                                                  info.allocation_size, 0xC0000000u))};
      return true;
    };
    const uint32_t table = ReadGuestU32(mem, kTablePtr);
    std::pair<uint32_t, uint32_t> table_block;
    if (table < 0x40000000 || table >= 0xA0000000 || !block_of(table, &table_block)) return blocks;
    // Banks past 70 share bank 70's start + 512, so no slot is past this.
    const uint64_t last = uint64_t(table) + (uint64_t(ReadGuestU32(mem, kBankStarts + 69 * 4)) + 1024) * 4;
    const uint32_t end = uint32_t(std::min<uint64_t>(last, table_block.second));
    for (uint32_t slot = table; slot + 4 <= end; slot += 4) {
      const uint32_t ptr = ReadGuestU32(mem, slot);
      if (ptr < 0x30000000 || ptr >= 0xA0000000) continue;
      if (ptr >= kGuestImageStart && ptr < kGuestImageEnd) continue;
      bool known = false;
      for (const auto& b : blocks) known = known || (ptr >= b.first && ptr < b.second);
      std::pair<uint32_t, uint32_t> b;
      if (!known && block_of(ptr, &b)) blocks.push_back(b);
    }
    return blocks;
  }

  // A single phrase, for callers with only one.
  static int ReplaceGuestSubstring(rex::memory::Memory* mem, const char* find, const char* repl,
                                   bool whole_string = false) {
    GuestSwap swap{find, repl, whole_string, 0};
    ReplaceGuestStrings(mem, &swap, 1);
    return swap.copies;
  }

  // TEMP_LOOK_SCAN: read a big-endian guest float.
  static float ReadGuestF32(rex::memory::Memory* mem, uint32_t addr) {
    uint32_t bits = ReadGuestU32(mem, addr);
    float f;
    memcpy(&f, &bits, sizeof(f));
    return f;
  }

  // TEMP_LOOK_SCAN: locate Perfect Dark's player look angles.
  //
  // From the N64 decompilation (src/include/types.h) the player struct holds:
  //   +0x144 f32 vv_theta      horizontal look, degrees
  //   +0x14c f32 vv_costheta
  //   +0x150 f32 vv_sintheta
  //   +0x154 f32 vv_verta      vertical look, degrees
  // costheta/sintheta are cos/sin of theta, which is a self-verifying signature:
  // we can find the struct by searching for that invariant instead of trusting
  // the XBLA build to use the same offsets as the N64 one.
  static void DebugScanForLookAngles() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();

    int hits = 0;
    look_candidates_.clear();
    look_candidate_theta_.clear();
    ForEachCommittedRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      if (region_size < 0x20) return;
      for (uint32_t off = 0; off + 0x18 <= region_size; off += 4) {
        uint32_t a = region_addr + off;
        float theta = ReadGuestF32(mem, a);
        // Every test below is written as a POSITIVE condition: NaN compares
        // false against everything, so a "reject if out of range" test lets all
        // the garbage through - which is exactly what the first pass did.
        if (!(std::isfinite(theta) && theta >= -0.001f && theta <= 360.001f)) continue;
        float c = ReadGuestF32(mem, a + 8);
        float sn = ReadGuestF32(mem, a + 12);
        if (!(std::isfinite(c) && std::isfinite(sn))) continue;
        // A real cos/sin pair sits on the unit circle; this alone discards the
        // degenerate all-zero runs that fill most of memory.
        const double mag = double(c) * double(c) + double(sn) * double(sn);
        if (!(mag > 0.999 && mag < 1.001)) continue;
        const double rad = double(theta) * 3.14159265358979323846 / 180.0;
        const double dc = cos(rad) - double(c);
        const double ds = sin(rad) - double(sn);
        if (!(dc * dc + ds * ds < 1e-4)) continue;
        float verta = ReadGuestF32(mem, a + 0x10);
        float verta360 = ReadGuestF32(mem, a + 0x14);
        (void)verta;
        (void)verta360;
        look_candidates_.push_back(a);
        look_candidate_theta_.push_back(theta);
        ++hits;
      }
    });
    REXLOG_INFO("[look] captured {} candidate(s). Now TURN, then press F6 to filter.", hits);
  }

  // TEMP_LOOK_SCAN: keep only candidates whose theta actually moved since the
  // capture and that still satisfy the cos/sin invariant. Repeat after each
  // turn and the list collapses to the real player angle.
  static void DebugFilterLookAngles() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    if (look_candidates_.empty()) {
      REXLOG_INFO("[look] no candidates - press F8 first");
      return;
    }

    std::vector<uint32_t> keep;
    std::vector<float> keep_theta;
    for (size_t i = 0; i < look_candidates_.size(); ++i) {
      uint32_t a = look_candidates_[i];
      float theta = ReadGuestF32(mem, a);
      float c = ReadGuestF32(mem, a + 8);
      float sn = ReadGuestF32(mem, a + 12);
      if (!(std::isfinite(theta) && std::isfinite(c) && std::isfinite(sn))) continue;
      const double mag = double(c) * double(c) + double(sn) * double(sn);
      if (!(mag > 0.999 && mag < 1.001)) continue;
      const double rad = double(theta) * 3.14159265358979323846 / 180.0;
      const double dc = cos(rad) - double(c);
      const double ds = sin(rad) - double(sn);
      if (!(dc * dc + ds * ds < 1e-4)) continue;
      float moved = theta - look_candidate_theta_[i];
      if (moved < 0) moved = -moved;
      if (!(moved > 1.0f)) continue;
      keep.push_back(a);
      keep_theta.push_back(theta);
    }

    look_candidates_.swap(keep);
    look_candidate_theta_.swap(keep_theta);
    REXLOG_INFO("[look] {} candidate(s) survived the turn", look_candidates_.size());
    if (look_candidates_.size() == 1) {
      DebugFindLookPointer(look_candidates_[0]);
    }
    for (size_t i = 0; i < look_candidates_.size() && i < 12; ++i) {
      uint32_t a = look_candidates_[i];
      REXLOG_INFO("[look]   theta@0x{:08X} = {:.3f} deg  verta={:.3f}  (player base ~0x{:08X})", a,
                  ReadGuestF32(mem, a), ReadGuestF32(mem, a + 0x10), a - 0x144);
    }
  }

  static void WriteGuestF32(rex::memory::Memory* mem, uint32_t addr, float value) {
    uint32_t bits;
    memcpy(&bits, &value, sizeof(bits));
    WriteGuestU32(mem, addr, bits);
  }

  // TEMP_LOOK_SCAN: does writing the angle actually move the view, or does the
  // game recompute it from its own accumulator every frame? This is the test
  // that decides whether direct injection is viable at all.
  // TEMP_LOOK_SCAN: find every angle-like float near the player that currently
  // matches the view angle. Perfect Dark keeps more than one: the view angle we
  // drive, the character's body/turn angle, and interpolation copies used for
  // rendering. Turning only the view leaves the body pointing the old way, which
  // is felt as the character strafing while walking.
  static void DebugDumpNearbyAngles() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    uint32_t theta_addr = GetLivePlayerThetaAddr(mem);
    if (!theta_addr) {
      REXLOG_INFO("[angles] no live player");
      return;
    }
    const uint32_t base = theta_addr - kThetaOffset;
    const float theta = ReadGuestF32(mem, theta_addr);

    auto near_angle = [](float v, float target) {
      float d = v - target;
      while (d > 180.0f) d -= 360.0f;
      while (d < -180.0f) d += 360.0f;
      return d < 0 ? -d : d;
    };

    REXLOG_INFO("[angles] player base 0x{:08X}, vv_theta = {:.3f}", base, theta);
    int shown = 0;
    for (uint32_t off = 0; off < 0x2400 && shown < 40; off += 4) {
      uint32_t a = base + off;
      float v = ReadGuestF32(mem, a);
      if (!std::isfinite(v)) continue;
      if (v < -400.0f || v > 400.0f) continue;
      float d = near_angle(v, theta);
      if (d > 6.0f) continue;
      REXLOG_INFO("[angles]   +0x{:04X} = {:8.3f}  (delta {:.3f})", off, v, d);
      ++shown;
    }
    REXLOG_INFO("[angles] {} field(s) tracking the view angle", shown);
  }

  static void DebugNudgeLook() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    if (look_candidates_.size() != 1) {
      REXLOG_INFO("[look] need exactly one candidate (have {}) - run F8, turn, F6, turn, F6",
                  look_candidates_.size());
      return;
    }
    uint32_t a = look_candidates_[0];
    float theta = ReadGuestF32(mem, a);
    float verta = ReadGuestF32(mem, a + 0x10);


    float new_theta = theta + 45.0f;
    while (new_theta >= 360.0f) new_theta -= 360.0f;
    ApplyLookAngles(mem, a, new_theta, verta);

    REXLOG_INFO("[look] nudged theta {:.3f} -> {:.3f} (verta {:.3f}) at 0x{:08X}", theta, new_theta,
                verta, a);
  }

  // Writes theta plus the derived fields the game keeps alongside it.
  //
  // The angle does not live alone: Perfect Dark keeps an angular VELOCITY beside
  // it and integrates that every tick. Relative to vv_theta the layout is
  //   +0x00 vv_theta   +0x04 speedtheta
  //   +0x08 vv_costheta +0x0C vv_sintheta
  //   +0x10 vv_verta   +0x14 vv_verta360   +0x18 speedverta
  // Writing the angle while leaving the speeds running means the game keeps
  // turning under us between our writes, which is felt as jitter - worst while
  // turning, exactly as reported. Zero them so our value is the only input.
  static void ApplyLookAngles(rex::memory::Memory* mem, uint32_t theta_addr, float theta,
                              float verta) {
    const double rad = double(theta) * 3.14159265358979323846 / 180.0;
    WriteGuestF32(mem, theta_addr, theta);
    WriteGuestF32(mem, theta_addr + 8, float(cos(rad)));
    WriteGuestF32(mem, theta_addr + 12, float(sin(rad)));
    WriteGuestF32(mem, theta_addr + 0x10, verta);
    float verta360 = verta < 0.0f ? verta + 360.0f : verta;
    WriteGuestF32(mem, theta_addr + 0x14, verta360);

    WriteGuestF32(mem, theta_addr + 4, 0.0f);     // speedtheta
    WriteGuestF32(mem, theta_addr + 0x18, 0.0f);  // speedverta

    // The player also keeps a previous-frame copy of the view angle that the
    // renderer interpolates from (found by dumping every angle-like float near
    // the player that tracked vv_theta - only this one did). Leaving it behind
    // gives the interpolator a gap to smear across on every injection, felt as
    // judder while turning. Keep it in step so there is nothing to smear.
    WriteGuestF32(mem, kPrevThetaOffset - kThetaOffset + theta_addr, theta);
  }

  // TEMP_LOOK_SCAN: the player struct lives on the heap, so its address changes
  // per level. Find a STABLE pointer to it instead: scan for words holding an
  // address that lands inside the struct, and keep the ones that live in the
  // static image (0x82000000..0x826E0000) - those are globals the game itself
  // dereferences, so we can follow the same pointer every frame.
  static void DebugFindLookPointer(uint32_t theta_addr) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();

    const uint32_t lo = theta_addr > 0x800 ? theta_addr - 0x800 : 0;
    const uint32_t hi = theta_addr + 0x40;
    int shown = 0, total = 0;

    ForEachCommittedRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      // Only the static image holds pointers that survive a level change.
      if (region_addr < 0x82000000 || region_addr >= 0x826E0000) return;
      for (uint32_t off = 0; off + 4 <= region_size; off += 4) {
        uint32_t a = region_addr + off;
        uint32_t v = ReadGuestU32(mem, a);
        if (v < lo || v > hi) continue;
        ++total;
        if (shown < 20) {
          REXLOG_INFO("[look] ptr@0x{:08X} -> 0x{:08X}  (theta is +0x{:X} from it)", a, v,
                      theta_addr - v);
          ++shown;
        }
      }
    });
    REXLOG_INFO("[look] {} static pointer(s) into the player struct", total);
  }

  // ---------------------------------------------------------------------
  // Mouse look
  //
  // The stock MnK driver folds mouse motion into the right thumbstick, so it
  // inherits Perfect Dark's stick deadzone, acceleration curve and turn-rate
  // cap - no sensitivity setting makes that feel like a PC shooter. Instead we
  // take the raw deltas and drive the game's own aim angles.
  //
  // Located by scanning for the invariant cos(theta)/sin(theta) stored beside
  // the angle, then reverse-searching the static image for pointers into that
  // struct. Three globals point at the live player; the layout is:
  //     player_base + 0x14C  f32 vv_theta      horizontal, degrees
  //     player_base + 0x154  f32 vv_costheta
  //     player_base + 0x158  f32 vv_sintheta
  //     player_base + 0x15C  f32 vv_verta      vertical, degrees
  //     player_base + 0x160  f32 vv_verta360
  // Note this is NOT the N64 decomp's 0x144 - the XBLA build shifted it by 8,
  // which is why the offsets are derived by search rather than assumed.
  static constexpr uint32_t kPlayerPtrGlobal = 0x82648C5C;
  static constexpr uint32_t kThetaOffset = 0x14C;
  // Previous-frame copy of the view angle, used for render interpolation.
  static constexpr uint32_t kPrevThetaOffset = 0x1A24;

  // Degrees of rotation per mouse count at sensitivity 1.0.
  static constexpr float kMouseLookDegreesPerCount = 0.08f;
  static constexpr float kMaxPitchDegrees = 85.0f;

  // Scale with Zoom (issue #37, pd_zoom_look_scale): player + 0x1870 is zoominfovy, the zoom's
  // field of view (the N64 decomp's +0x1848; this part of the XBLA's player struct sits 0x28
  // further on): 60 unzoomed, 15 with the sniper rifle aimed at its first zoom (seen,
  // `scen\i37\find-fov.txt`), tweened in and out by player_update_zoom. The game turns a
  // controller's aim by the field of view over 60 (bondmove.c), so the mouse gets the same.
  static constexpr uint32_t kZoomFovOffset = 0x1870;
  static float ZoomLookScale(rex::memory::Memory* mem, uint32_t player) {
    const float fov = ReadGuestF32(mem, player + kZoomFovOffset);
    if (!std::isfinite(fov) || !(fov > 0.0f) || fov >= 60.0f) return 1.0f;
    return std::max(fov, 1.0f) / 60.0f;
  }

  // Returns the guest address of vv_theta for the live player, or 0 when there
  // is no plausible player right now (menus, loading, cutscenes).
  static uint32_t GetLivePlayerThetaAddr(rex::memory::Memory* mem) {
    uint32_t base = ReadGuestU32(mem, kPlayerPtrGlobal);
    if (base < 0x40000000 || base >= 0x50000000) return 0;
    uint32_t a = base + kThetaOffset;

    // Only write if it really looks like the angle triple - this is what stops
    // us corrupting memory when the pointer is stale between levels.
    float theta = ReadGuestF32(mem, a);
    float c = ReadGuestF32(mem, a + 8);
    float sn = ReadGuestF32(mem, a + 12);
    if (!(std::isfinite(theta) && std::isfinite(c) && std::isfinite(sn))) return 0;
    if (!(theta >= -0.5f && theta <= 360.5f)) return 0;
    const double mag = double(c) * double(c) + double(sn) * double(sn);
    if (!(mag > 0.99 && mag < 1.01)) return 0;
    return a;
  }

  // Invoked by the MnK driver from inside GetState, on the guest thread, once
  // per game frame.
  static void OnMouseLookDelta(int32_t dx, int32_t dy) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    if (dx == 0 && dy == 0) return;

    // While a menu is open the mouse moves the pointer over it, not the aim.
    // The motion is banked here and used by TickMenuMouse on the draw thread.
    if (menu_mouse_active_) {
      std::string sens_str = rex::cvar::GetFlagByName("mnk_sensitivity");
      float sens = sens_str.empty() ? 1.0f : float(atof(sens_str.c_str()));
      if (!(sens > 0.0f)) sens = 1.0f;
      // A pointer wants roughly a screen's width for a comfortable sweep,
      // whatever the aiming sensitivity is set to.
      const float step = 0.35f * sens;
      std::lock_guard<std::mutex> lock(net_look_mutex_);
      menu_cursor_dx_ += float(dx) * step;
      menu_cursor_dy_ += float(dy) * step * menu_dy_scale_.load();
      return;
    }

    auto* mem = app->runtime()->memory();
    // Nothing to aim before the game has shown its first menu. Everything up
    // to that point is front end - the title screen, the attract film, and the
    // Carrington Institute loading behind the main menu - and all of it is a
    // real stage with a real player standing in it, so the mouse used to turn
    // Joanna's head about on the way in. (The stage number cannot tell them
    // apart: the menus stand in the Institute, which is also somewhere you
    // play.) Once a menu has been up, the ordinary rules hold: a menu takes
    // the mouse as a pointer, and play takes it as aim.
    if (!menu_ever_open_) return;
    // The same each time the Carrington Institute loads - coming back from a
    // mission with Return to Main Menu plays its walk-in again before the menu
    // appears (user, 2026-10-27). Until a menu has opened there, no aim.
    // Choosing Carrington Institute to walk around opens the menu first.
    // (NoteGameStage tracks the loads, every game frame.)
    if (institute_menu_pending_) return;
    if (ReadGuestU32(mem, kStageNum) == kStageTitle) return;
    // The game also takes control away for its own menus, briefings and
    // cutscenes; there is nothing to aim then either.
    if (ReadGuestU8(mem, kPlayerHasControl) == 0) return;
    // Nor while the game steers the view itself with control still on (the
    // Duel's walk, issue #19): a pad's stick does nothing then either.
    if (!PlayerSteersView(mem)) return;
    uint32_t a = GetLivePlayerThetaAddr(mem);
    if (!a) return;

    std::string sens_str = rex::cvar::GetFlagByName("mnk_sensitivity");
    float sens = sens_str.empty() ? 1.0f : float(atof(sens_str.c_str()));
    if (!(sens > 0.0f)) sens = 1.0f;
    const float step = kMouseLookDegreesPerCount * sens;

    // In a networked match the turn is sent with this PC's input and applied
    // by every PC (NetLookSend). A direct write here would change only this
    // PC's game, so never do one while a session exists - also in the moments
    // around the match where the game is not exchanging input yet (that
    // movement is dropped, not saved up).
    {
      namespace netplay = rex::kernel::xam::netplay;
      const bool exchanging = NetInputActive(mem);
      if (exchanging || netplay::IsHostingSession() || netplay::IsJoinedSession()) {
        const float y_sign_net = GetPcInvertLook() ? 1.0f : -1.0f;
        // Scale with Zoom in lockstep co-op / counter-op: this PC's turn is scaled by its own
        // player's zoom before it is sent, so every PC applies the same codes (also PCs on
        // versions without this, which apply what they receive) and this PC's setting decides
        // only its own player's turn. The own player is the one NetLookApply saw on this PC's
        // controller slot (NetLocalInput); none known yet: unscaled, as before.
        float net_step = step;
        if (exchanging && REXCVAR_GET(pd_zoom_look_scale)) {
          const uint32_t own = net_own_player_.load(std::memory_order_relaxed);
          // Only a struct that is still one of this stage's players (not one left from the last stage).
          bool current = false;
          for (uint32_t i = 0; i < 4 && own >= 0x40000000 && own < 0x50000000; ++i) {
            if (ReadGuestU32(mem, kPlayerPtrGlobal + i * 4) == own) current = true;
          }
          if (current) net_step = step * ZoomLookScale(mem, own);
        }
        std::lock_guard<std::mutex> lock(net_look_mutex_);
        if (exchanging) {
          net_look_theta_ += float(dx) * net_step;
          net_look_verta_ += y_sign_net * float(dy) * net_step;
        } else {
          local_look_theta_ += float(dx) * step;
          local_look_verta_ += y_sign_net * float(dy) * step;
        }
        return;
      }
    }

    float theta = ReadGuestF32(mem, a);
    float verta = ReadGuestF32(mem, a + 0x10);
    // Slower while zoomed (network matches above: Combat Simulator scales in NetLookApply,
    // co-op / counter-op's lockstep turn before it is sent).
    const float look_step = REXCVAR_GET(pd_zoom_look_scale) ? step * ZoomLookScale(mem, a - kThetaOffset) : step;

    // TEMP_LOOK_SCAN: measure instead of guessing.
    //  - rate: how often we are actually invoked. Should track the frame rate;
    //    if it is erratic or a multiple/fraction of it, the cadence is wrong.
    //  - drift: whether the GAME changed the angle since our last write. If it
    //    does, something else is still driving aim and fighting us.
    {
      static uint64_t n = 0;
      static uint64_t drifted = 0;
      static double drift_sum = 0.0;
      static float last_written = 0.0f;
      static bool have_last = false;
      static auto window_start = std::chrono::steady_clock::now();

      if (have_last) {
        float d = theta - last_written;
        while (d > 180.0f) d -= 360.0f;
        while (d < -180.0f) d += 360.0f;
        if (d < 0) d = -d;
        if (d > 0.001f) {
          ++drifted;
          drift_sum += d;
        }
      }
      ++n;
      if ((n % 120) == 0) {
        auto now = std::chrono::steady_clock::now();
        double secs = std::chrono::duration<double>(now - window_start).count();
        window_start = now;
        if (REXCVAR_GET(pd_dev_hotkeys)) {
          REXLOG_INFO(
              "[looktime] {:.1f} injections/sec | game moved the angle on {}/120 of them, "
              "avg {:.4f} deg",
              secs > 0 ? 120.0 / secs : 0.0, drifted, drifted ? drift_sum / double(drifted) : 0.0);
        }
        drifted = 0;
        drift_sum = 0.0;
      }
      last_written = theta;
      have_last = true;
      look_last_written_theta_ = &last_written;
    }

    // Observed in game: increasing vv_theta turns RIGHT on screen, so mouse-right
    // (dx > 0) must add. The opposite guess made her look left when the mouse
    // went right.
    theta += float(dx) * look_step;
    while (theta < 0.0f) theta += 360.0f;
    while (theta >= 360.0f) theta -= 360.0f;

    // Observed in game: increasing vv_verta looks UP, and screen dy is positive
    // downward, so mouse-down must subtract to look down.
    const float y_sign = GetPcInvertLook() ? 1.0f : -1.0f;
    verta += y_sign * float(dy) * look_step;
    if (verta > kMaxPitchDegrees) verta = kMaxPitchDegrees;
    if (verta < -kMaxPitchDegrees) verta = -kMaxPitchDegrees;

    ApplyLookAngles(mem, a, theta, verta);
    if (look_last_written_theta_) *look_last_written_theta_ = theta;
  }

  static inline float* look_last_written_theta_ = nullptr;

  // ---- Mouse on the right stick for remote control (issue #19) ---------------
  // Direct look writes the player's view angles, but some things are steered
  // with the right stick instead of the view: the CamSpy (and DrugSpy /
  // BombSpy), the hoverbike and the Slayer's fly-by-wire rocket. The mouse
  // turned Joanna's head behind them and steered nothing. While one is in use
  // the MnK driver moves the right stick with the mouse instead (its non-direct
  // path), as a controller does. Fields (the N64 decomp's, +8 like vv_theta,
  // checked in the recompiled code): player +1160 eyespy*, eyespy +55 active;
  // player +440 bondmovemode (3 = MOVEMODE_BIKE); player +16 u16 visionmode
  // (2 = VISIONMODE_SLAYERROCKET).
  static constexpr uint32_t kPlayerEyespy = 1160;
  static constexpr uint32_t kEyespyActive = 55;
  static constexpr uint32_t kPlayerMoveMode = 440;
  static constexpr uint32_t kMoveModeBike = 3;
  static constexpr uint32_t kPlayerVisionMode = 16;
  static constexpr uint16_t kVisionSlayerRocket = 2;

  // What is being steered right now: nullptr for the view (direct look).
  static const char* StickLookTarget() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory() || menu_mouse_active_) return nullptr;
    auto* mem = app->runtime()->memory();
    if (ReadGuestU32(mem, kStageNum) == kStageTitle || ReadGuestU8(mem, kPlayerHasControl) == 0) return nullptr;
    if (!PlayerSteersView(mem)) return nullptr;
    if (!GetLivePlayerThetaAddr(mem)) return nullptr;  // no plausible player now
    const uint32_t player = ReadGuestU32(mem, kPlayerPtrGlobal);
    const uint32_t eyespy = ReadGuestU32(mem, player + kPlayerEyespy);
    if (eyespy >= 0x40000000 && eyespy < 0x50000000 && ReadGuestU8(mem, eyespy + kEyespyActive) != 0)
      return "the CamSpy";
    if (ReadGuestU32(mem, player + kPlayerMoveMode) == kMoveModeBike) return "the hoverbike";
    const auto* vision = mem->TranslateVirtual<const uint8_t*>(player + kPlayerVisionMode);
    if (vision && uint16_t(vision[0] << 8 | vision[1]) == kVisionSlayerRocket) return "the Slayer rocket";
    return nullptr;
  }

  // Where each target starts to respond, in raw stick units. sub_8225D9F8 gives
  // each axis a 10000 dead zone and scales the rest by 80/22767 (the constant
  // at 0x82014328 is 0.0035139), so one N64 stick unit is about 285. The CamSpy
  // then ignores 10 units sideways and 20 up and down (bondeyespy.c); the
  // hoverbike and the Slayer rocket have no zone of their own beyond the 10000.
  static constexpr int32_t kPadDeadZone = 10000;
  static constexpr float kRawPerStickUnit = 22767.0f / 80.0f;
  // The mouse on these turns 25% more than mnk_sensitivity alone (the user
  // found it a little slow).
  static constexpr float kStickLookGain = 1.25f;
  static void SetStickLookResponseFor(const char* target) {
    using rex::input::mnk::MnkInputDriver;
    const bool camspy = target && std::string_view(target) == "the CamSpy";
    camspy_mouse_height_ = camspy;
    if (camspy) {
      // Up and down: no lift (start 0); FilterGamepad turns the mouse's
      // vertical movement into height kicks (CamSpyHeight).
      MnkInputDriver::SetStickLookResponse(kPadDeadZone + int32_t(10 * kRawPerStickUnit), 0, kStickLookGain);
    } else {
      MnkInputDriver::SetStickLookResponse(kPadDeadZone + int32_t(kRawPerStickUnit),
                                           kPadDeadZone + int32_t(kRawPerStickUnit), kStickLookGain);
    }
  }

  // Test (pd_trace_stick_look), every drawn frame: the CamSpy's turn and height
  // (eyespy +0x1C theta, +0x60 height above the floor, 80 to 160) while it is
  // out, to measure how it answers the right stick (test windows have no
  // keyboard or mouse). Its +0x28 (the decomp's verta) never moved.
  static void TraceStickLook() {
    if (!REXCVAR_GET(pd_trace_stick_look)) return;
    const char* target = StickLookTarget();
    if (!target) return;
    auto* mem = current_instance_->runtime()->memory();
    const uint32_t eyespy = ReadGuestU32(mem, ReadGuestU32(mem, kPlayerPtrGlobal) + kPlayerEyespy);
    if (eyespy < 0x40000000 || eyespy >= 0x50000000) return;
    REXLOG_INFO("[stick-look] {} theta {:.4f} height {:.3f}", target, ReadGuestF32(mem, eyespy + 0x1C),
                ReadGuestF32(mem, eyespy + 0x60));
  }

  // The CamSpy's up and down is its height (eyespy +0x60, 80 to 160), not a
  // pitch: measured with the test pipe (scen\cs-resp2.txt), any right-stick Y
  // past the game's 10000 starts it climbing or sinking with momentum, at the
  // same rate from 10200 to 13500, and one frame at 16000 moves it ~5 of its 80.
  // 4bx's lift put every mouse count past that (it took the 20 units of
  // bondeyespy.c's pitch zone for this axis), so each count of vertical jitter
  // while turning kicked the CamSpy up or down: it bounced (user, 2026-11-13).
  // Now the mouse's vertical movement is summed and spent in kicks: one kick
  // (a frame just past the dead zone) per kCamSpyKickRaw of movement, jitter
  // cancels out, and leftovers are dropped after a quarter second of no
  // vertical movement. A big flick (a full stick or more in one poll, or the
  // right-stick keys) passes as it is.
  static constexpr int32_t kCamSpyKickRaw = 8000;  // ~21 counts at sensitivity 1.5
  static constexpr int16_t kCamSpyKickValue = int16_t(kPadDeadZone + 2 * kRawPerStickUnit);
  static inline std::atomic<bool> camspy_mouse_height_{false};
  static int16_t CamSpyHeight(int16_t v) {
    static int32_t sum = 0;
    static auto last_move = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    if (std::abs(int32_t(v)) >= 32000) {
      sum = 0;
      return v;
    }
    if (v != 0) {
      sum = std::clamp(sum + int32_t(v), -3 * kCamSpyKickRaw, 3 * kCamSpyKickRaw);
      last_move = now;
    } else if (now - last_move > std::chrono::milliseconds(250)) {
      sum = 0;
    }
    if (sum >= kCamSpyKickRaw) {
      sum -= kCamSpyKickRaw;
      return kCamSpyKickValue;
    }
    if (sum <= -kCamSpyKickRaw) {
      sum += kCamSpyKickRaw;
      return int16_t(-kCamSpyKickValue);
    }
    return 0;
  }

  // Guest thread, once per input poll (MnkInputDriver::SetStickLookQuery).
  static bool StickLookActive() {
    static const char* last = nullptr;
    const char* target = StickLookTarget();
    if (target != last) {
      SetStickLookResponseFor(target);
      REXLOG_INFO("[input] mouse {}", target ? std::string("steers ") + target + " (right stick)" : std::string("aims the view again"));
      last = target;
    }
    return target != nullptr;
  }

  // ---------------------------------------------------------------------------
  // Mouse look in networked matches (Co-Operative, Counter-Operative).
  //
  // Online co-op is lockstep: each PC sends its controller input for a frame,
  // both PCs feed every player's input into the simulation on the same frame,
  // and a divergence ends the match with "Synchronisation error detected".
  // Direct mouse look writes the view angle on the PC that moved the mouse
  // only, so it desynchronises immediately.
  //
  // Instead the angle change travels with the input the game already sends
  // (sub_82294F00 queues this PC's 12-byte XINPUT_GAMEPAD for a frame) and is
  // applied on every PC by the game's own per-player input step:
  //  - send:    buttons 0x0400 (unused by XInput and ignored by the game) marks
  //             a mouse frame; the high bytes of thumb_rx / thumb_ry carry
  //             the turn and pitch as a signed 8-bit code (only the stick high
  //             bytes cross the network - a 16-bit value arrived rounded, so
  //             the two PCs turned by different amounts). The code is
  //             companded (NetLookDegrees): fine steps for small movements,
  //             about 17 degrees for the largest, at about 30 input frames a
  //             second. Whatever one code cannot express carries over to the
  //             next frame, so no movement is lost.
  //  - receive: after sub_8225D9F8 turns a frame's input into a pad record,
  //             the code is kept per pad and the right stick is centred in
  //             the record (never in the input buffer, which the game may
  //             still send or compare).
  //  - apply:   sub_82187900 (right stick X) is read by the player input step
  //             (sub_820F2988) with the current player set; the kept steps are
  //             added to that player's view angles there, once.
  // Every PC runs the same code on the same data at the same point, so the
  // angles stay identical. Offline play keeps direct look as before.
  static constexpr uint32_t kNetInputActive = 0x826646D1;  // netgame +6241
  static constexpr uint32_t kPadRecords = 0x826540E8;      // 4 x 68 bytes
  static constexpr uint32_t kPadRecordSize = 68;
  // g_Vars (0x82648BF8): players[] at +100, currentplayer at +1188 (set by
  // setCurrentPlayerNum, sub_821F5400); +1192 is currentplayerstats.
  static constexpr uint32_t kCurrentPlayerPtr = 0x8264909C;
  static constexpr uint16_t kNetLookFlag = 0x0400;
  static constexpr float kNetLookUnit = 0.02f;
  static constexpr float kNetLookCurve = 0.0009f;

  // Degrees for a code in -127..127. The receiver uses this exact function.
  static float NetLookDegrees(int code) {
    const float m = float(code < 0 ? -code : code);
    const float deg = kNetLookUnit * m + kNetLookCurve * m * m;
    return code < 0 ? -deg : deg;
  }

  // Lockstep input is in use when the input poll (sub_8225E910) takes the
  // network path - its own test, a flag at [0x826646D4] + 1436 - and that path
  // is feeding received input (netgame +6241). The netgame byte alone stays
  // set in Combat Simulator, which polls the controllers locally.
  static bool NetInputActive(rex::memory::Memory* mem) {
    const auto* p = mem->TranslateVirtual<const uint8_t*>(kNetInputActive);
    if (!p || *p == 0) return false;
    const uint32_t mode = ReadGuestU32(mem, 0x826646D4);
    if (mode < 0x40000000 || mode >= 0xA0000000) return false;
    const auto* flag = mem->TranslateVirtual<const uint8_t*>(mode + 1436);
    return flag && *flag != 0;
  }

  // sin/cos computed the same way on every CPU (the C runtime picks different
  // code for different processors, and the angles must match bit for bit).
  static void NetLookSinCos(double deg, double* s, double* c) {
    constexpr double kPi = 3.14159265358979323846;
    double x = deg * kPi / 180.0;
    while (x > kPi) x -= 2.0 * kPi;
    while (x < -kPi) x += 2.0 * kPi;
    double term_s = x, term_c = 1.0, sum_s = x, sum_c = 1.0;
    const double x2 = x * x;
    for (int n = 1; n < 20; ++n) {
      term_s *= -x2 / double((2 * n) * (2 * n + 1));
      term_c *= -x2 / double((2 * n - 1) * (2 * n));
      sum_s += term_s;
      sum_c += term_c;
    }
    *s = sum_s;
    *c = sum_c;
  }

 public:
  // input: guest address of the 12-byte gamepad about to be queued for
  // `frame`. Guest thread.
  static void NetLookSend(uint32_t input, uint32_t frame) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    if (rex::cvar::GetFlagByName("mnk_direct_look") != "true" || rex::cvar::GetFlagByName("mnk_mode") != "true") return;
    auto* mem = app->runtime()->memory();
    auto* pad = mem->TranslateVirtual<uint8_t*>(input);
    if (!pad) return;
    std::lock_guard<std::mutex> lock(net_look_mutex_);
    if (!net_look_have_frame_ || frame != net_look_frame_) {
      // A new frame: take up to one frame's worth of the banked movement.
      auto take = [](float* banked) {
        int best = 0;
        float best_err = *banked < 0.0f ? -*banked : *banked;
        for (int q = -127; q <= 127; ++q) {
          float err = *banked - NetLookDegrees(q);
          if (err < 0.0f) err = -err;
          if (err < best_err) {
            best_err = err;
            best = q;
          }
        }
        *banked -= NetLookDegrees(best);
        return int8_t(best);
      };
      net_look_q_theta_ = take(&net_look_theta_);
      net_look_q_verta_ = take(&net_look_verta_);
      net_look_frame_ = frame;
      net_look_have_frame_ = true;
    }
    // The same frame queued again gets the same values, not new movement.
    // Without mouse movement the pad goes out untouched, so a gamepad's right
    // stick and the right-stick keys keep working.
    if (net_look_q_theta_ == 0 && net_look_q_verta_ == 0) return;
    uint16_t buttons = uint16_t(pad[0] << 8 | pad[1]);
    buttons |= kNetLookFlag;
    pad[0] = uint8_t(buttons >> 8);
    pad[1] = uint8_t(buttons);
    pad[8] = uint8_t(net_look_q_theta_);
    pad[9] = 0;
    pad[10] = uint8_t(net_look_q_verta_);
    pad[11] = 0;
  }

  // record: guest address of the pad record being filled; input: that frame's
  // 12-byte gamepad (identical on every PC).
  static void NetLookReceive(uint32_t record, uint32_t input) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    if (record < kPadRecords || record >= kPadRecords + 4 * kPadRecordSize) return;
    const uint32_t index = (record - kPadRecords) / kPadRecordSize;
    auto* mem = app->runtime()->memory();
    NetLookPending& pending = net_look_pending_[index];
    // While the game waits for the other PC it has no input buffer (0).
    if (input < 0x40000000) {
      pending.valid = false;
      return;
    }
    const auto* pad = mem->TranslateVirtual<const uint8_t*>(input);
    auto* rec = mem->TranslateVirtual<uint8_t*>(record);
    if (!pad || !rec) return;
    uint16_t buttons = uint16_t(pad[0] << 8 | pad[1]);
    if (!(buttons & kNetLookFlag)) {
      pending.valid = false;
      return;
    }
    // An input frame drives two game ticks, and this runs before each; the
    // turn belongs to the input frame, so it is applied once (NetLookApply).
    pending.frame = ReadGuestU32(mem, input + 12);
    pending.theta = int8_t(pad[8]);
    pending.verta = int8_t(pad[10]);
    pending.valid = pending.theta != 0 || pending.verta != 0;
    if (pending.valid) {
      static int logged = 0;
      if (logged < 40) {
        ++logged;
        REXLOG_INFO("[netlook] pad {} frame {} turn code {} pitch code {}", index, pending.frame,
                    pending.theta, pending.verta);
      }
    }
    // Centre the right stick in the record: held-direction bits (+8: X
    // 0x00100000 / 0x00200000, Y 0x4 / 0x8), scaled bytes (+24 X, +25 Y) and
    // the dead-zoned values (+28 X, +30 Y).
    uint32_t held = uint32_t(rec[8]) << 24 | uint32_t(rec[9]) << 16 | uint32_t(rec[10]) << 8 | rec[11];
    held &= ~uint32_t(0x00300000 | 0x0000000C);
    rec[8] = uint8_t(held >> 24);
    rec[9] = uint8_t(held >> 16);
    rec[10] = uint8_t(held >> 8);
    rec[11] = uint8_t(held);
    rec[24] = rec[25] = 0;
    rec[28] = rec[29] = rec[30] = rec[31] = 0;
  }

  // input: the local pad's 12-byte gamepad the game is about to send (pad
  // record + 44). The game sends the controller slot assigned to the local
  // player; when nothing is plugged into that slot, send the first connected
  // one instead, so keyboard and mouse (always slot 0) or a lone gamepad in
  // another slot drive the local player in every networked mode.
  static uint32_t NetLocalInput(uint32_t input) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return input;
    auto* mem = app->runtime()->memory();
    const uint32_t record = input - 44;
    if (record < kPadRecords || record >= kPadRecords + 4 * kPadRecordSize) return input;
    const uint32_t slot = (record - kPadRecords) / kPadRecordSize;
    // The local player's own slot: the game puts this PC's input, once exchanged, back into this
    // slot's record (sub_8225E600's first receive), so the player input step that reads this
    // slot is this PC's own player (NetLookApply; Scale with Zoom in co-op / counter-op).
    net_own_slot_.store(slot, std::memory_order_relaxed);
    auto connected = [&](uint32_t i) {
      const auto* p = mem->TranslateVirtual<const uint8_t*>(kPadRecords + i * kPadRecordSize + 1);
      return p && *p != 0;
    };
    uint32_t use = slot;
    if (!connected(slot)) {
      for (uint32_t i = 0; i < 4; ++i) {
        if (connected(i)) {
          use = i;
          break;
        }
      }
    }
    static uint32_t logged_slot = ~0u, logged_use = ~0u;
    if (slot != logged_slot || use != logged_use) {
      logged_slot = slot;
      logged_use = use;
      REXLOG_INFO("[netinput] local player's controller slot {} ({}), sending slot {}", slot,
                  connected(slot) ? "connected" : "empty", use);
    }
    return kPadRecords + use * kPadRecordSize + 44;
  }

  // pad: controller number whose right stick the player input step reads.
  static void NetLookApply(uint32_t pad_index) {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    if (pad_index >= 4) return;
    auto* mem = app->runtime()->memory();

    float turn = 0.0f, pitch = 0.0f;
    bool own_turn = false;  // this PC's own turn, applied to its own player only (Combat Simulator)
    if (NetInputActive(mem)) {
      // This PC's own player in lockstep: the one whose input step reads this PC's slot
      // (NetLocalInput). OnMouseLookDelta scales this PC's turn by its zoom before sending.
      if (pad_index == net_own_slot_.load(std::memory_order_relaxed)) {
        const uint32_t cur = ReadGuestU32(mem, kCurrentPlayerPtr);
        if (cur >= 0x40000000 && cur < 0x50000000 &&
            net_own_player_.exchange(cur, std::memory_order_relaxed) != cur) {
          int n = -1;
          for (int i = 0; i < 4; ++i) {
            if (ReadGuestU32(mem, kPlayerPtrGlobal + uint32_t(i) * 4) == cur) n = i;
          }
          REXLOG_INFO("[netlook] own player: slot {}, players[{}] {:08X}", pad_index, n, cur);
        }
      }
      // Lockstep: an input frame's turn is spread over the game ticks that use
      // it - half on the first, the rest on the next - so the view moves every
      // tick as in single player. Every PC does the same arithmetic in the
      // same ticks.
      NetLookPending& pending = net_look_pending_[pad_index];
      NetLookSpread& spread = net_look_spread_[pad_index];
      if (pending.valid && pending.frame != spread.frame) {
        spread.frame = pending.frame;
        spread.theta += NetLookDegrees(pending.theta);
        spread.verta += NetLookDegrees(pending.verta);
        spread.ticks = 0;
      }
      pending.valid = false;
      if (spread.theta == 0.0f && spread.verta == 0.0f) return;
      if (spread.ticks++ == 0) {
        turn = spread.theta * 0.5f;
        pitch = spread.verta * 0.5f;
      } else {
        turn = spread.theta;
        pitch = spread.verta;
      }
      spread.theta -= turn;
      spread.verta -= pitch;
    } else {
      // No lockstep match: forget the last one's own player (its struct goes with its stage).
      net_own_player_.store(0, std::memory_order_relaxed);
      // Not lockstep (Combat Simulator): each PC runs its own player, so this
      // PC's mouse turns the player whose input step reads the keyboard and
      // mouse controller slot.
      if (pad_index != uint32_t(atoi(rex::cvar::GetFlagByName("mnk_user_index").c_str()))) return;
      std::lock_guard<std::mutex> lock(net_look_mutex_);
      turn = local_look_theta_;
      pitch = local_look_verta_;
      local_look_theta_ = 0.0f;
      local_look_verta_ = 0.0f;
      if (turn == 0.0f && pitch == 0.0f) return;
      own_turn = true;
    }

    uint32_t player = ReadGuestU32(mem, kCurrentPlayerPtr);
    if (player < 0x40000000 || player >= 0x50000000) return;
    // Scale with Zoom (pd_zoom_look_scale) in a network Combat Simulator match: this PC turns only
    // its own player here, so its own setting and zoom apply, as offline (no other PC computes this
    // turn). The lockstep turn above (co-op / counter-op) is applied by every PC alike, as sent: its
    // sender scaled it already (OnMouseLookDelta).
    if (own_turn && REXCVAR_GET(pd_zoom_look_scale)) {
      const float k = ZoomLookScale(mem, player);
      turn *= k;
      pitch *= k;
    }
    const uint32_t a = player + kThetaOffset;
    float theta = ReadGuestF32(mem, a);
    float verta = ReadGuestF32(mem, a + 0x10);
    if (!(std::isfinite(theta) && std::isfinite(verta))) return;
    theta += turn;
    while (theta < 0.0f) theta += 360.0f;
    while (theta >= 360.0f) theta -= 360.0f;
    verta += pitch;
    if (verta > kMaxPitchDegrees) verta = kMaxPitchDegrees;
    if (verta < -kMaxPitchDegrees) verta = -kMaxPitchDegrees;
    double sn = 0.0, c = 1.0;
    NetLookSinCos(double(theta), &sn, &c);
    WriteGuestF32(mem, a, theta);
    WriteGuestF32(mem, a + 8, float(c));
    WriteGuestF32(mem, a + 12, float(sn));
    WriteGuestF32(mem, a + 0x10, verta);
    WriteGuestF32(mem, a + 0x14, verta < 0.0f ? verta + 360.0f : verta);
    WriteGuestF32(mem, a + 4, 0.0f);     // speedtheta
    WriteGuestF32(mem, a + 0x18, 0.0f);  // speedverta
    WriteGuestF32(mem, kPrevThetaOffset - kThetaOffset + a, theta);
  }

 private:
  struct NetLookPending {
    bool valid;
    int8_t theta;
    int8_t verta;
    uint32_t frame;
  };
  struct NetLookSpread {
    uint32_t frame;
    float theta;
    float verta;
    int ticks;
  };
  static inline NetLookSpread net_look_spread_[4] = {
      {~0u, 0.0f, 0.0f, 0}, {~0u, 0.0f, 0.0f, 0}, {~0u, 0.0f, 0.0f, 0}, {~0u, 0.0f, 0.0f, 0}};
  static inline float local_look_theta_ = 0.0f;
  static inline float local_look_verta_ = 0.0f;
  // Lockstep co-op / counter-op: this PC's controller slot (NetLocalInput) and its own player
  // struct (NetLookApply), for Scale with Zoom on the turn this PC sends.
  static inline std::atomic<uint32_t> net_own_slot_{~0u};
  static inline std::atomic<uint32_t> net_own_player_{0};
  static inline std::mutex net_look_mutex_;
  static inline float net_look_theta_ = 0.0f;
  static inline float net_look_verta_ = 0.0f;
  static inline int8_t net_look_q_theta_ = 0;
  static inline int8_t net_look_q_verta_ = 0;
  static inline uint32_t net_look_frame_ = 0;
  static inline bool net_look_have_frame_ = false;
  static inline NetLookPending net_look_pending_[4];
  // Mouse in menus: the pointer lives in the menu's own 640 x 240 space (MenuSpaceWidth across).
  static inline bool menu_mouse_active_ = false;
  static inline float menu_cursor_x_ = 0.0f;
  static inline float menu_cursor_y_ = 0.0f;
  static inline float menu_cursor_dx_ = 0.0f;
  static inline float menu_cursor_dy_ = 0.0f;
  static inline bool menu_lmb_was_down_ = false;
  static inline bool menu_rmb_was_down_ = false;
  static inline int menu_hover_row_ = -1;
  // A menu of the game's own has been on screen at least once since launch.
  static inline bool menu_ever_open_ = false;
 public:
  // Every game frame (PdNoteGameFrame): a load of the Carrington Institute
  // holds the aim until a menu opens there. A load is a new stage number, or
  // the level's frame counter (g_Vars+0x0C, which counts up every frame and
  // starts again at each load - found by sampling g_Vars over the title loop)
  // going back: Return to Main Menu from inside the Institute reloads stage 38
  // without the number changing (user, 2026-10-27).
  //
  // Not every load ends in a menu: aborting a Device Lab test (the CamSpy's)
  // puts Joanna back in the Institute to walk about, and the aim stayed held
  // with no menu coming to release it (user, 2026-11-13: "mouse locked"). The
  // walk-in before the main menu is a cutscene (tick mode 6) and the menu
  // opens on the frame play resumes (measured: 17 ms after tick mode 1), so
  // half a second of ordinary play with control and no menu means the player
  // is simply walking: the aim is let go then.
  static constexpr uint32_t kInstituteFreeAfterFrames = 30;
  static void NoteGameStage(uint32_t stage, uint32_t level_frames, uint8_t control, uint32_t tick_mode) {
    static uint32_t last_stage = 0;
    static uint32_t last_frames = 0;
    static uint8_t last_control = 0xFF;
    static uint32_t playing_frames = 0;
    // D-pad Down switches graphics only in ordinary play with control (not in
    // a menu, the pause menu, a cutscene or on the title).
    pad_switch_in_play_ = control != 0 && tick_mode == kTickModeNormal && stage != kStageTitle;
    const bool reloaded = stage != last_stage || level_frames < last_frames;
    last_stage = stage;
    last_frames = level_frames;
    if (reloaded && stage == kStageInstitute) {
      institute_menu_pending_ = true;
      playing_frames = 0;
      REXLOG_INFO("[input] Carrington Institute loaded: no mouse aim until a menu opens");
    }
    if (control != last_control) {
      REXLOG_INFO("[input] player control {} (stage {}, frame {})", control, stage, level_frames);
      last_control = control;
    }
    if (institute_menu_pending_) {
      playing_frames = control != 0 && tick_mode == kTickModeNormal && !menu_mouse_active_ ? playing_frames + 1 : 0;
      if (playing_frames >= kInstituteFreeAfterFrames && institute_menu_pending_.exchange(false))
        REXLOG_INFO("[input] walking in the Institute with no menu: mouse aim allowed again");
    }
  }
 private:
  // The Carrington Institute (the menus' stage) has loaded and no menu has
  // opened in it yet: its walk-in is playing (OnMouseLookDelta).
  static inline std::atomic<bool> institute_menu_pending_{false};
  static inline bool title_start_pressed_ = false;  // START given on the title or film
  static constexpr uint32_t kStageInstitute = 38;
  // The attract film is still showing (no menu has been opened since the title).
  static inline bool menu_attract_ = false;
  static inline std::chrono::steady_clock::time_point menu_open_at_ =
      std::chrono::steady_clock::now() - std::chrono::seconds(10);
  static inline std::atomic<int> menu_wheel_{0};
  // Steps waiting to be handed to a list (from the wheel).
  static inline int menu_list_steps_ = 0;
  // The left button is down on a slider that is open, so the mouse moves it,
  // and whether this drag has moved it at all.
  static inline bool menu_slider_drag_ = false;
  static inline bool menu_slider_moved_ = false;
  static inline bool menu_slider_was_open_ = false;
  // Movement the mouse has asked for that the slider has not made yet, and
  // the paying off of it once the button is let go.
  static inline float menu_slider_owed_ = 0.0f;
  static inline bool menu_slider_paying_ = false;
  static inline bool menu_slider_close_ = false;
  static inline std::chrono::steady_clock::time_point menu_slider_paid_at_ =
      std::chrono::steady_clock::now();
  static inline std::chrono::steady_clock::time_point menu_slider_paying_until_ =
      std::chrono::steady_clock::now();
  static inline std::chrono::steady_clock::time_point menu_list_step_at_ =
      std::chrono::steady_clock::now();
  // Menu units down per unit across, for an even pointer speed (DrawMenuCursor).
  static inline std::atomic<float> menu_dy_scale_{0.61f};
  static inline MenuLayout menu_layout_ = {0, 0.0f, 0.0f, 0.0f, 0.0f, false, false, {}};

 public:
  // TEMP_LIGHT_DIAG: dark-room / IR-scanner investigation.
  //
  // Hypothesis: when the game darkens a room (or the IR scanner reveals an
  // object) it rewrites data the GPU emulation has already uploaded, and some
  // of it is never re-uploaded - so those draws keep their old, lit look.
  // These keys force a refresh at two different layers. Whichever one makes
  // stuck-lit objects snap to the correct look names the stale layer.
  static rex::graphics::GraphicsSystem* ConcreteGraphics() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->graphics_system()) return nullptr;
    // Safe: rex::graphics::GraphicsSystem is the only IGraphicsSystem here.
    return static_cast<rex::graphics::GraphicsSystem*>(app->runtime()->graphics_system());
  }

  // F5: mark ALL guest memory as needing re-upload to the GPU. Fixes it if the
  // GPU's copy of guest RAM (vertex colours, textures) has gone stale.
  static void DebugInvalidateGpuMemory() {
    if (auto* g = ConcreteGraphics()) {
      g->InvalidateGpuMemory();
      REXLOG_INFO("[lightdiag] F5 InvalidateGpuMemory: all guest memory marked for re-upload");
    }
  }

  // F6: drop the texture cache and vertex-buffer residency. Fixes it if the
  // stale part is cached derived state rather than the raw memory copy.
  static void DebugClearGpuCaches() {
    if (auto* g = ConcreteGraphics()) {
      g->ClearCaches();
      REXLOG_INFO("[lightdiag] F6 ClearCaches: texture cache + vertex residency dropped");
    }
  }

  static inline std::vector<uint32_t> look_candidates_;
  static inline std::vector<float> look_candidate_theta_;

  static void WriteGuestBytes(rex::memory::Memory* mem, uint32_t addr, const char* s,
                              size_t len) {
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
    if (!p) return;
    memcpy(p, s, len);
  }

  static void WriteGuestU32(rex::memory::Memory* mem, uint32_t addr, uint32_t value) {
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
    if (!p) return;
    p[0] = uint8_t(value >> 24);
    p[1] = uint8_t(value >> 16);
    p[2] = uint8_t(value >> 8);
    p[3] = uint8_t(value);
  }

  // TEMP_MENU_SCAN: proof that the native menu is editable.
  //
  // The guest's menu system is the N64 one, compiled as static data in the
  // image (found by scanning for 20-byte records whose last field is a code
  // pointer, then cross-validating that a 24-byte `menudialogdef` points back
  // at the array start):
  //
  //   struct menuitem     { u8 type; u32 flags; u32 param2; u32 param3; ptr handler; }  // 20 bytes
  //   struct menudialogdef{ u8 type; u32 title_textid; menuitem* items; ... }           // 24 bytes
  //
  // Item types decoded empirically against what Display Options renders on
  // screen: 0x09 = checkbox/toggle, 0x0C = spinner (label + cycling value),
  // 0x1D = end-of-array terminator. param2 is the label's 16-bit text ID
  // (bank<<9 | index, exactly as N64 lang.c describes).
  //
  // There are three "Video Options" dialogdefs (title tid 0x56D6), one per
  // context. For each, this copies its item array into scratch, appends one
  // extra spinner item, terminates it, and repoints the dialogdef at the copy.
  // Nothing is overwritten in place - the originals are left intact.
  // TEMP_MENU_SCAN: probe what's actually writable before trying to patch.
  // The first attempt crashed with no log output, which points at the write
  // itself faulting - the menu arrays are plausibly in read-only .rodata.
  static void ProbeMenuMemory() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_probe] runtime/memory not ready");
      return;
    }
    auto* mem = app->runtime()->memory();
    const uint32_t kAddrs[] = {
        0x825DA188,  // dialogdef (Video Options #1)
        0x825DA1AC,  // dialogdef #2 items pointer field
        0x825DA160,  // item array
        0x825BF000,  // thunk-reserve scratch candidate
        0x82674607,  // large zero run in data
        0x8266AD08,  // another large zero run
    };
    for (uint32_t a : kAddrs) {
      auto* heap = mem->LookupHeap(a);
      if (!heap) {
        REXLOG_INFO("[menu_probe] 0x{:08X}: no heap", a);
        continue;
      }
      rex::memory::HeapAllocationInfo info{};
      bool ok = heap->QueryRegionInfo(a, &info);
      uint32_t before = ReadGuestU32(mem, a);
      bool wrote = false;
      if (ok) {
#if defined(_WIN32)
        __try {
          WriteGuestU32(mem, a, before);  // write back the same value
          wrote = (ReadGuestU32(mem, a) == before);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
          wrote = false;
        }
#endif
      }
      REXLOG_INFO(
          "[menu_probe] 0x{:08X}: query={} state=0x{:X} protect=0x{:X} value=0x{:08X} writable={}",
          a, ok, ok ? info.state : 0u, ok ? info.protect : 0u, before, wrote);
    }
  }

  // Installs the native menu rows (Video Options and PC Controls) without the
  // player pressing F11. Polled from the UI thread about once a second until the
  // text bank is loaded, then patched exactly once.
  static void TickAutoMenuPatch() {
    static int frames = 0;
    static int checks = 0;
    static bool done = false;
    if (done || ++frames % 60 != 0) return;
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    ++checks;
    if (!TextTableLoaded(app->runtime()->memory())) {
      if (checks >= 180) {
        REXLOG_INFO("[menu_patch] text bank never appeared; PC menu rows not installed");
        done = true;
        menu_patched_ = true;
      }
      return;
    }
    done = true;
    PatchPlayerSetupMenus();
    PatchGamerCardPrompt();
    menu_patched_ = true;
    REXLOG_INFO("[menu_patch] text bank found after {} check(s); installing PC menu rows",
                checks);
    PatchVideoOptionsMenu();
  }

  // Xbox LIVE wording in the XBLA text bank. No Xbox LIVE service is involved,
  // so Match Type's entries become Local Multiplayer / Host Online Match /
  // Find Online Match (the Quick Match slot is reused for the server browser -
  // see PdMatchTypeHandler), with the descriptions, the How To Play pages and
  // the leaderboard wording to match. The lobby's "Invite Friends" button
  // keeps its name: netplay::OnInviteFriends tells the player how friends
  // join. Every replacement is shorter than the original, so it is written in
  // place. Polled like TickAutoMenuPatch until the text bank is loaded.
  //
  // Order matters: a phrase is rewritten wherever it appears, so the long
  // sentences that quote a menu name come before the menu name itself.
  //
  // Not every phrase is in memory at once: the long How To Play pages only
  // appear once that screen has been opened. Phrases that are not found yet
  // are retried every five seconds until they are.
  static constexpr int kLabelRetryFrames = 300;
  static constexpr int kLabelRetries = 240;  // twenty minutes
  static void TickLobbyLabels() {
    static int frames = 0;
    static int checks = 0;
    static bool started = false;
    static bool done = false;
    if (done) return;
    ++frames;
    if (started ? (frames % kLabelRetryFrames != 0) : (frames % 60 != 0)) return;
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    if (!started) {
      if (!TextTableLoaded(mem)) {
        if (++checks >= 180) {
          REXLOG_INFO("[lobby] XBLA text bank never appeared; lobby labels left as they are");
          done = true;
        }
        return;
      }
      started = true;
      if (!GameTextIsEnglish()) {
        OverrideLobbyLabels(mem);
        done = true;
        return;
      }
    }
    static GuestSwap kLabels[] = {
        // How To Play. These quote the Match Type entries, so they have to be
        // rewritten before the entries themselves are renamed.
        {"Xbox LIVE Private Match: Social matches with friends over Xbox LIVE.",
         "Host Match: Host a match others can join over LAN or Direct Connect."},
        {"Xbox LIVE Quick Match: Competitive skill-based matchmaking over Xbox LIVE.",
         "Join Match: Join a game online, on your LAN, or by Direct Connect."},
        {"You can drop straight into an Xbox LIVE match by choosing Xbox LIVE Quick Match",
         "You can join a match someone else is hosting by choosing Join Match"},
        {"in Local Multiplayer and Xbox LIVE Private Matches by choosing",
         "in Local Multiplayer and online matches by choosing"},
        {"Perfect Dark supports up to 8 players over Xbox LIVE.",
         "Perfect Dark supports up to 8 players online."},
        {"Co-Op mode supports Local multiplayer via Split Screen as well as multiplayer over "
         "Xbox LIVE.",
         "Co-Op mode supports split-screen multiplayer as well as online play."},
        {"Counter-Operative mode supports Local multiplayer via Split Screen as well as "
         "multiplayer over Xbox LIVE.",
         "Counter-Operative mode supports split-screen multiplayer as well as online play."},
        // Combat Simulator's Player Setup: the page now holds every setting
        // that is drawn on screen, so it is named for that.
        {"Player Options", "HUD Options"},
        // Match Type and its descriptions.
        {"Xbox LIVE Private Match", "Host Match"},
        {"Xbox LIVE Quick Match", "Join Match"},
        {"Social matches with friends over Xbox LIVE", "Host a match others can join"},
        {"Competitive skill-based matchmaking over Xbox LIVE",
         "LAN or Direct Connect"},
        {"Split-screen with up to four players on one Xbox 360 console",
         "Split-screen with up to four players on one PC"},
        // Co-operative / Counter-operative use the same online play.
        {"Split-screen with up to two players on one Xbox 360 console",
         "Split-screen with up to two players on one PC"},
        {"Co-operate with another player over Xbox LIVE", "Co-operate with another player online"},
        {"Compete against another player over Xbox LIVE", "Compete against another player online"},
        {"Join an Xbox LIVE game", "Join an online game"},
        // Nobody can be signed out of a service the port does not use, but the
        // game still has these to hand.
        {"multiplayer games on Xbox LIVE.", "multiplayer games online."},
        {"%s is not signed in with an online gamer profile,", "%s has no online profile,"},
        // Leaderboards rank only the player on this PC, so the Xbox LIVE
        // column header and the friends wording mean nothing here.
        {"Gamertag", "Player"},
        {"Your Friends Are Not Yet Ranked On This Leaderboard", "No Scores On This Board Yet"},
        {"Your gamer profile is currently offline. To send your score to the online leaderboard, "
         "press the Xbox Guide button and connect to Xbox LIVE.",
         "Your scores are kept on this PC and are never sent anywhere."},
        {"Gamer profile offline", "Local leaderboards"},
        // The board's three filters all show the same local scores, so the
        // friends one is named for where they are kept instead. Whole-string:
        // "Friends" is also the end of the lobby's "Invite Friends" button.
        {"Friends", "This PC", true},
        // No Xbox LIVE party to invite; netplay::OnInviteFriends answers this
        // button too, with the same "here is how friends join" message.
        {"Invite Xbox LIVE Party", "Invite Friends"},
        // The gamer card is answered locally now (XamShowGamerCardUIForXUID),
        // so the button says what it actually shows.
        {"View Gamer Profile", "View Player Info"},
        {"View Gamer Card", "Player Info"},
    };
    constexpr size_t kLabelCount = sizeof(kLabels) / sizeof(kLabels[0]);
    static int retries = 0;
    const int64_t started_ms = NowMs();
    ReplaceGuestStrings(mem, kLabels, kLabelCount);
    int remaining = 0;
    for (size_t i = 0; i < kLabelCount; ++i) {
      if (kLabels[i].copies == 0) ++remaining;
    }
    REXLOG_INFO("[lobby] pass {}: {} of {} phrases rewritten in {} ms", retries + 1,
                int(kLabelCount) - remaining, int(kLabelCount), NowMs() - started_ms);
    if (remaining == 0) {
      done = true;
    } else if (++retries >= kLabelRetries) {
      done = true;
      for (size_t i = 0; i < kLabelCount; ++i) {
        if (kLabels[i].copies == 0) REXLOG_INFO("[lobby] never found: \"{}\"", kLabels[i].from);
      }
    }
  }

  // The same clean-up in French, German, Italian and Spanish, by text id: the
  // whole-string entries above get the port's English wording, since what
  // they name changed. The How To Play pages keep their translated text,
  // Xbox LIVE mentions and all - they are long and only quote these names.
  static void OverrideLobbyLabels(rex::memory::Memory* mem) {
    static const struct {
      uint32_t tid;
      const char* text;
    } kLabels[] = {
        {0x8CC1, "Host Match"},
        {0x8CC0, "Join Match"},
        {0x8CE4, "Host a match others can join"},
        {0x8CE3, "LAN or Direct Connect"},
        {0x8CE2, "Split-screen with up to four players on one PC"},
        {0x8CE5, "Split-screen with up to two players on one PC"},
        {0x8CE6, "Co-operate with another player online"},
        {0x8CE7, "Compete against another player online"},
        {0x8CBE, "Join an online game"},
        {0x8CD8, "%s is not allowed to play\nmultiplayer games online."},
        {0x8CD9, "%s has no online profile,\nso cannot play multiplayer games online."},
        {0x8C20, "Player"},  // "Gamertag"
        {0x8C3C, "Player"},
        {0x8C4C, "This PC"},  // "Friends"
        {0x8C50, "No Scores On This Board Yet"},
        {0x8C7C, "Local leaderboards"},
        {0x8C7D, "Your scores are kept on this PC and are never sent anywhere."},
        {0x8C64, "Invite Friends"},  // "Invite Xbox LIVE Party"
        {0x8C65, "Player Info"},
        {0x8C66, "View Player Info"},
        {kSetupHudRowTid, "HUD Options\n"},
    };
    int done = 0;
    for (const auto& l : kLabels) done += OverrideText(mem, l.tid, l.text) ? 1 : 0;
    REXLOG_INFO("[lobby] {} of {} labels set by text id", done,
                int(sizeof(kLabels) / sizeof(kLabels[0])));
  }

  // Setup extra "100% story completion" (pd_story_complete): every solo
  // mission counts as completed on every difficulty. The game file keeps best
  // times as u16 seconds, 0 meaning not completed, in besttimes[21 stages][3
  // difficulties] at 0x826420C0 (g_GameFile 0x826420A0 + 0x20, as read by
  // cheatIsUnlocked, sub_8219D1E0). A mission with no time gets 59:59; real
  // times are left alone. Re-applied every two seconds because loading a save
  // replaces the game file; the game's own saves then keep it.
  static constexpr uint32_t kBestTimes = 0x826420C0;
  static constexpr int kSoloStages = 21;
  static constexpr uint16_t kUntimedBest = 59 * 60 + 59;
  static void TickStoryComplete() {
    static int frames = 0;
    if (!REXCVAR_GET(pd_story_complete) || ++frames % 120 != 0) return;
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    uint8_t* times = app->runtime()->memory()->TranslateVirtual<uint8_t*>(kBestTimes);
    if (!times) return;
    int filled = 0;
    for (int i = 0; i < kSoloStages * 3; ++i) {
      uint8_t* t = times + i * 2;
      if (t[0] == 0 && t[1] == 0) {
        t[0] = uint8_t(kUntimedBest >> 8);
        t[1] = uint8_t(kUntimedBest & 0xFF);
        ++filled;
      }
    }
    if (filled) {
      REXLOG_INFO("[extras] story completion: filled {} mission best time(s)", filled);
    }
  }

  // Host side of the server browser: the mode and arena this PC's match shows
  // in other players' lists, read once a second from the game's multiplayer
  // setup (g_MpSetup at 0x82641898 in the N64 layout: scenario at +16,
  // stagenum at +17 - the arena option code writes +17) and named through
  // the arena table (0x825DD560, 17 x 6 bytes: stage, feature, pad, name tid)
  // and the scenario names (tids 0x50F6.., Combat to Capture the Case).
  static constexpr uint32_t kMpSetup = 0x82641898;
  static constexpr uint32_t kArenaTable = 0x825DD560;
  static constexpr int kArenaCount = 17;
  static constexpr uint32_t kScenarioTid = 0x50F6;

  // A string from the game's text table (sub_821886E8's lookup): bank
  // id >> 9, index id & 0x1FF, slot = bank start (u32s at 0x825F76A8) +
  // index; banks past 70 share bank 70's start + 512. 0 if not loaded.
  // The guest address of the table entry for a text id, 0 if not loaded.
  static uint32_t GuestTextSlot(rex::memory::Memory* mem, uint32_t tid) {
    constexpr uint32_t kBankStarts = 0x825F76A8;
    constexpr uint32_t kTablePtr = 0x825F77D0;
    const uint32_t bank = tid >> 9;
    const uint32_t index = tid & 0x1FF;
    if (bank == 0) return 0;
    const uint32_t slot = bank <= 70 ? ReadGuestU32(mem, kBankStarts + (bank - 1) * 4) + index
                                     : ReadGuestU32(mem, kBankStarts + 69 * 4) + 512 + index;
    const uint32_t table = ReadGuestU32(mem, kTablePtr);
    if (table < 0x40000000 || table >= 0xA0000000) return 0;
    return table + slot * 4;
  }

  // The string for a text id, 0 if not loaded. The game's strings are at
  // 0x40000000 and up; OverrideText's are in the system heap (0x30000000 up).
  static uint32_t GuestTextAddress(rex::memory::Memory* mem, uint32_t tid) {
    const uint32_t slot = GuestTextSlot(mem, tid);
    const uint32_t ptr = slot ? ReadGuestU32(mem, slot) : 0;
    return (ptr < 0x30000000 || ptr >= 0xA0000000) ? 0 : ptr;
  }

  // True once the game's text is loaded: an N64-era menu string (0x56B8,
  // "Display") and an XBLA one (0x8D47, "Show Crouch") both resolve. By text
  // id, so it holds in every language (HANDOVER 4bb); neither id is one the
  // port overrides.
  static bool TextTableLoaded(rex::memory::Memory* mem) {
    for (uint32_t tid : {0x56B8u, 0x8D47u}) {
      const uint32_t ptr = GuestTextAddress(mem, tid);
      if (!ptr || ReadGuestU8(mem, ptr) == 0) return false;
    }
    return true;
  }

  // Text the port puts in place of the game's, by text id: the table entry is
  // pointed at a string of our own in a guest heap block, so the new text can
  // be any length and works whatever language the game loaded. The entries
  // are checked again once a second (TickTextOverrides) in case the game ever
  // refills the table.
  struct TextOverride {
    uint32_t tid;
    uint32_t text;  // guest address of our string
  };
  static inline std::vector<TextOverride> text_overrides_;
  static constexpr uint32_t kTextBlockSize = 4096;
  static inline uint32_t text_block_ = 0;
  static inline uint32_t text_block_used_ = 0;

  static bool OverrideText(rex::memory::Memory* mem, uint32_t tid, const char* text) {
    const uint32_t slot = GuestTextSlot(mem, tid);
    if (!slot) return false;
    const uint32_t size = uint32_t(std::strlen(text)) + 1;
    if (!text_block_ || text_block_used_ + size > kTextBlockSize) {
      text_block_ = mem->SystemHeapAlloc(kTextBlockSize);
      text_block_used_ = 0;
      if (!text_block_) return false;
    }
    const uint32_t at = text_block_ + text_block_used_;
    text_block_used_ += (size + 3) & ~3u;
    WriteGuestBytes(mem, at, text, size);  // with its NUL
    WriteGuestU32(mem, slot, at);
    text_overrides_.push_back({tid, at});
    return true;
  }

  static void TickTextOverrides() {
    static int frames = 0;
    if (text_overrides_.empty() || ++frames % 60 != 0) return;
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    for (const TextOverride& o : text_overrides_) {
      const uint32_t slot = GuestTextSlot(mem, o.tid);
      if (slot && ReadGuestU32(mem, slot) != o.text) WriteGuestU32(mem, slot, o.text);
    }
  }

  static std::string GuestText(rex::memory::Memory* mem, uint32_t tid) {
    const uint32_t ptr = GuestTextAddress(mem, tid);
    if (!ptr) return {};
    const auto* p = mem->TranslateVirtual<const uint8_t*>(ptr);
    std::string text;
    for (int i = 0; p && i < 40 && p[i] && p[i] != '\n'; ++i) text += char(p[i]);
    return text;
  }

  static void TickMatchDetails() {
    namespace netplay = rex::kernel::xam::netplay;
    static int frames = 0;
    if (++frames % 60 != 0 || !netplay::Enabled()) return;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint8_t* setup = mem ? mem->TranslateVirtual<const uint8_t*>(kMpSetup) : nullptr;
    if (!setup) return;
    const int scenario = setup[16];
    const int stage = setup[17];
    const std::string mode = scenario < 6 ? GuestText(mem, kScenarioTid + uint32_t(scenario)) : "";
    std::string arena;
    for (int i = 0; i < kArenaCount; ++i) {
      const uint32_t record = kArenaTable + uint32_t(i) * 6;
      if (int(ReadGuestU32(mem, record) >> 16) == stage) {
        arena = GuestText(mem, ReadGuestU32(mem, record + 4) >> 16);
        break;
      }
    }
    // While the game reloads its setup (menus, loading) both read back empty;
    // keep showing the last good details rather than a blank match.
    if (mode.empty() && arena.empty()) return;
    static std::string last;
    if (mode + "|" + arena != last) {
      last = mode + "|" + arena;
      REXLOG_INFO("[browser] this PC's match shows as \"{}\" on \"{}\" (scenario {}, stage {:02X})",
                  mode, arena, scenario, stage);
    }
    netplay::SetMatchDetails(arena, mode);
  }

  // For reports of a picture of the wrong size or place (issue #18): the
  // window's DPI scale, its client size in pixels and fullscreen or not, at
  // start and whenever one changes (checked twice a second). The SDK presenter
  // logs where it draws the picture ("[display] picture ...").
  static void TickDisplayInfo() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->window()) return;
    static auto next = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    if (now < next) return;
    next = now + std::chrono::milliseconds(500);
#if defined(_WIN32)
    HWND hwnd = static_cast<HWND>(app->window()->GetNativeWindowHandle());
    if (!hwnd) return;
    RECT client{};
    GetClientRect(hwnd, &client);
    const UINT dpi = GetDpiForWindow(hwnd);
#else
    struct {
      long left, top, right, bottom;
    } client{0, 0, long(app->window()->GetActualPhysicalWidth()), long(app->window()->GetActualPhysicalHeight())};
    const UINT dpi = app->window()->GetDpi();
#endif
    const bool full = app->window()->IsFullscreen();
    static std::string logged;
    const std::string line = fmt::format("window {}x{} pixels, DPI {} ({}% scaling), {}", client.right - client.left,
                                         client.bottom - client.top, dpi, dpi ? dpi * 100 / 96 : 0,
                                         full ? "fullscreen" : "windowed");
    if (line == logged) return;
    logged = line;
    REXLOG_INFO("[display] {}", line);
  }

  // Ultrawide (pd::uw): the window opens at the Resolution row's 16:9 size; once
  // it is up, an ultrawide run widens it to the picture's shape at that height
  // (WindowWidthFor), once. The SDK fits it to the desktop as for any size; in
  // fullscreen it is the size the window returns to on leaving fullscreen. Only
  // once Plume has shown a frame: if it cannot start, the run is 16:9.
  static void TickWindowShape() {
    static bool done = false;
    if (done || !pd::uw::Active() || pd::NativeFramesShown() == 0) return;
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->window()) return;
    done = true;
    const int32_t height = int32_t(app->window()->GetDesiredLogicalHeight());
    const int32_t width = int32_t(app->window()->GetDesiredLogicalWidth());
    const int32_t wide = WindowWidthFor(width, height);
    if (height <= 0 || wide == width) return;
    REXLOG_INFO("[aspect] window {}x{} -> {}x{}, the picture's shape", width, height, wide, height);
    app->app_context().CallInUIThreadDeferred([app, wide, height]() {
      if (app->window()) static_cast<rex::ui::WindowSDL*>(app->window())->SetLogicalSize(wide, height);
    });
  }

  // Developer aid (pd_frame_stats, or the bug-report switch diagnostics): every five seconds, logs how many frames
  // the window presented, the average rate, the slowest frame and how many
  // took longer than 20 ms (a missed 60 Hz frame). Measured between calls of
  // the UI draw hook, which runs once per presented frame.
  static void TickFrameStats() {
    if (!REXCVAR_GET(pd_frame_stats) && !rex::diag::TimingLogOn()) return;
    using clock = std::chrono::steady_clock;
    static clock::time_point window_start = clock::now();
    static clock::time_point last = window_start;
    static int frames = 0;
    static int slow = 0;
    static double worst_ms = 0.0;
    const clock::time_point now = clock::now();
    const double ms = std::chrono::duration<double, std::milli>(now - last).count();
    last = now;
    ++frames;
    if (ms > 20.0) ++slow;
    if (ms > worst_ms) worst_ms = ms;
    const double window = std::chrono::duration<double>(now - window_start).count();
    if (window >= 5.0) {
      // The game's own frames (its speed follows these) next to the frames
      // the window presented (the monitor's rate with vsync).
      static uint64_t guest_start = 0;
      const uint64_t guest_now = GameFramesShown();
      const double guest_fps = guest_start ? double(guest_now - guest_start) / window : 0.0;
      guest_start = guest_now;
      REXLOG_INFO("[frame_stats] game {:.1f} fps; window {} frames in {:.1f} s: {:.1f} fps, "
                  "slowest {:.1f} ms, {} over 20 ms",
                  guest_fps, frames, window, frames / window, worst_ms, slow);
      window_start = now;
      frames = 0;
      slow = 0;
      worst_ms = 0.0;
    }
  }

  // Opens the match list once a Join search has heard several hosts.
  void TickMatchPicker() {
    if (!imgui_drawer_ || match_picker_open_ ||
        !rex::kernel::xam::netplay::PendingMatchChoice(nullptr)) {
      return;
    }
    match_picker_open_ = true;
    imgui_drawer_->AddDialog(new PerfectDarkMatchPicker(imgui_drawer_, this));
  }
  void OnMatchPickerClosed() { match_picker_open_ = false; }

  // ---- Check for Updates (Settings, last row; HANDOVER 4bs) ------------------
  // Only when the player asks: the row opens PerfectDarkUpdateDialog, which
  // asks GitHub for the latest release (src/pd_update.h) on a worker thread.
  // "Update now" starts the launcher with --update and ends the game, from the
  // front end only (RestartIsSafe); the launcher downloads, verifies and
  // installs the release and offers Play.
  using UpdateState = PdUpdateState;
  using UpdateStatus = PdUpdateStatus;
  static inline std::mutex update_mutex_;
  static inline UpdateStatus update_status_;
  static inline std::atomic<bool> update_requested_{false};
  static inline bool update_dialog_open_ = false;
  // Test pipe (pd_test_pipe): dlgdown / dlgpress move and press in the box.
  static inline std::atomic<bool> test_dialog_down_{false}, test_dialog_press_{false};

  static bool StartedByRecompLauncher() {
#if defined(_WIN32)
    wchar_t value[8] = {};
    const DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER", value, 8);
    return n > 0 && n < 8 && value[0] != L'\0' && wcscmp(value, L"0") != 0;
#else
    const char* value = std::getenv("RECOMPLAUNCHER");
    return value && *value && std::string_view(value) != "0" && std::strlen(value) < 8;
#endif
  }

  static UpdateStatus CurrentUpdateStatus() {
    std::lock_guard<std::mutex> lock(update_mutex_);
    return update_status_;
  }

  // The release folder's launcher (root\Perfect Dark.exe, two folders above
  // resources\runtime\Perfect Dark.exe); empty outside the release layout.
  static std::filesystem::path LauncherPath() {
#if defined(_WIN32)
    wchar_t exe[32768] = {};
    GetModuleFileNameW(nullptr, exe, 32768);
    const std::filesystem::path runtime = std::filesystem::path(exe).parent_path();
    if (_wcsicmp(runtime.filename().c_str(), L"runtime") != 0) return {};
    const std::filesystem::path launcher = runtime.parent_path().parent_path() / L"Perfect Dark.exe";
#else
    // (Linux: the release's launcher script, whose --update installs a release with
    // resources/runtime/pd_update.py.)
    const std::filesystem::path runtime = pd_paths::ExeFolder();
    if (runtime.filename() != "runtime") return {};
    const std::filesystem::path launcher = runtime.parent_path().parent_path() / "Perfect Dark.sh";
#endif
    std::error_code ec;
    return std::filesystem::exists(launcher, ec) ? launcher : std::filesystem::path();
  }

  static void StartUpdateCheck() {
    {
      std::lock_guard<std::mutex> lock(update_mutex_);
      update_status_ = UpdateStatus{};
      // Started by RecompLauncher (RECOMPLAUNCHER=1): it installs every release
      // itself, so this copy never updates itself (two updaters on one folder
      // fight). HANDOVER 4dy.
      update_status_.state = StartedByRecompLauncher() ? UpdateState::kRecompLauncher
                             : LauncherPath().empty()  ? UpdateState::kNoLauncher
                                                       : UpdateState::kChecking;
      if (update_status_.state == UpdateState::kRecompLauncher)
        REXLOG_INFO("[update] started by RecompLauncher: no update check (it installs new releases itself)");
      if (update_status_.state != UpdateState::kChecking) return;
    }
    std::thread([] {
      pd::update::Release release;
      std::string error;
      const std::wstring agent = L"PerfectDark-XBLA-PC-Recomp/" + pd::update::Widen(PD_VERSION);
      const bool ok = pd::update::LatestRelease(release, agent, error);
      std::lock_guard<std::mutex> lock(update_mutex_);
      if (update_status_.state != UpdateState::kChecking) return;  // closed meanwhile
      update_status_.latest = release.version;
      update_status_.size = release.zip_size;
      update_status_.error = error;
      update_status_.state = !ok ? UpdateState::kFailed
                             : pd::update::CompareVersions(release.version, PD_VERSION) > 0 ? UpdateState::kAvailable
                                                                                             : UpdateState::kUpToDate;
      REXLOG_INFO("[update] latest release {} (this copy {}): {}", ok ? release.version : "?", PD_VERSION,
                  ok ? (update_status_.state == UpdateState::kAvailable ? "newer" : "not newer") : error);
    }).detach();
  }

#if !defined(_WIN32)
  // Linux: the release's page in the browser (the player downloads the Linux release there and
  // extracts it over this folder; the game keeps running). Only where the release cannot update
  // itself (no python3, or a folder without pd_update.py).
  static void OpenReleasePage() {
    const char* const kPage = "https://github.com/CaiusCodes/Perfect-Dark-XBLA-PC-Recomp/releases/latest";
    REXLOG_INFO("[update] opening the release page: {}", pd_linux::Open(kPage) ? "done" : "xdg-open is missing");
  }

  // Whether Update now can install here: the release's installer beside the game and Python 3
  // to run it (the release already needs Python 3 to import the package).
  static bool CanSelfUpdate() {
    std::error_code ec;
    return !LauncherPath().empty() && std::filesystem::is_regular_file(pd_paths::ExeFolder() / "pd_update.py", ec) &&
           pd_linux::HaveProgram("python3");
  }

  // The game becomes "Perfect Dark.sh --update" (the same process: pd_linux::ReplaceProcess), which
  // shows the download's progress, installs the release (tools/pd_update.py: only the program
  // files, never assets or userdata) and becomes the game again. Whatever started the game sees no
  // exit, so it can't end the install half-way (a systemd unit killed a separately started updater
  // when the game exited; HANDOVER 4ef) and Steam counts the game as running throughout. This
  // run's own options (Steam's launch options) go along. Returns only if the switch failed.
  static void StartUpdater() {
    const std::filesystem::path script = LauncherPath();
    if (script.empty()) return;
    std::vector<std::string> args = {script.string(), "--update"};
    const std::vector<std::string> own = pd_linux::CommandLine();
    for (size_t i = 1; i < own.size(); ++i) args.push_back(own[i]);
    REXLOG_INFO("[update] the game becomes Perfect Dark.sh --update");
    rex::FlushLogging();
    pd_linux::ReplaceProcess(args);
    REXLOG_ERROR("[update] could not start {} --update (errno {})", script.string(), errno);
    OpenReleasePage();
  }
#else
  // Opens the launcher's update window and ends the game (as RestartGame does).
  [[noreturn]] static void StartUpdater() {
    const std::filesystem::path launcher = LauncherPath();
    std::wstring command = L"\"" + launcher.wstring() + L"\" --update";
    STARTUPINFOW startup = {sizeof(startup)};
    PROCESS_INFORMATION process = {};
    if (CreateProcessW(launcher.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                       launcher.parent_path().c_str(), &startup, &process)) {
      AllowSetForegroundWindow(process.dwProcessId);
      CloseHandle(process.hThread);
      CloseHandle(process.hProcess);
      REXLOG_INFO("[update] closing the game for the launcher's update");
    } else {
      REXLOG_ERROR("[update] could not start the launcher (error {})", GetLastError());
    }
    rex::FlushLogging();
    TerminateProcess(GetCurrentProcess(), 0);
    for (;;) {
    }
  }
#endif

  static void PdCheckUpdatesHandler(PPCContext& ctx, uint8_t*) {
    if (ctx.r3.u32 == 6) update_requested_ = true;  // op 6: pressed
    ctx.r3.u64 = 0;
  }

  void TickUpdateDialog() {
    if (!update_requested_.exchange(false) || !imgui_drawer_ || update_dialog_open_) return;
    update_dialog_open_ = true;
    StartUpdateCheck();
    imgui_drawer_->AddDialog(new PerfectDarkUpdateDialog(imgui_drawer_, this));
  }
  void OnUpdateDialogClosed() {
    update_dialog_open_ = false;
    std::lock_guard<std::mutex> lock(update_mutex_);
    update_status_.state = UpdateState::kIdle;
  }

  // Shows the latest Private Match search message ("Looking for a Private
  // Match...", "No Private Match found...") at the top of the game window for
  // a few seconds, in the menus' navy and cyan.
  // ---- "Press ANY KEY To Play" ---------------------------------------------
  // On the title and its attract film, any key is START (as a left click
  // already was), and without a controller the prompt says so (user,
  // 2026-10-25). Keys bound to START or A are left out - they reach the game as
  // those buttons already - and so are Alt, Shift, Ctrl, the Windows and menu
  // keys, Print Screen and the reserved F4/F7/F9, so switching windows or
  // taking a screenshot does not start the game. A key already held when the
  // title appears (Esc backing out to it) does not count until it is let go.
  static bool TitleAnyKeyPressed(bool active) {
    static bool was_down[256] = {};
    static std::chrono::steady_clock::time_point last_call{};
    const auto now = std::chrono::steady_clock::now();
    const bool fresh = now - last_call > std::chrono::milliseconds(250);
    last_call = now;
    if (!active) return false;
    bool skip[256] = {};
    for (const char* bind : {"keybind_start", "keybind_a"}) {
      for (const std::string& key : SplitKeys(rex::cvar::GetFlagByName(bind))) {
        const uint32_t vk = uint32_t(rex::ui::ParseVirtualKey(key));
        if (vk > 0 && vk < 256) skip[vk] = true;
      }
    }
    for (int vk : {VK_SHIFT, VK_LSHIFT, VK_RSHIFT, VK_CONTROL, VK_LCONTROL, VK_RCONTROL, VK_MENU,
                   VK_LMENU, VK_RMENU, VK_LWIN, VK_RWIN, VK_APPS, VK_SNAPSHOT, VK_F4, VK_F7,
                   VK_F9, VK_F12}) {
      skip[vk] = true;
    }
    // The Switch Graphics key switches graphics, it doesn't start the game.
    for (const int n64_vk : N64TexturesKeys()) skip[n64_vk] = true;
    bool pressed = false;
    for (int vk = 0x08; vk < 0xFF; ++vk) {  // keyboard keys; mouse buttons are below 0x08
      const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
      if (down && !was_down[vk] && !skip[vk] && !fresh) pressed = true;
      was_down[vk] = down;
    }
    return pressed;
  }

  // The prompt itself comes from the game's text table (see GuestText): the
  // table entry for "Press START To Play" is pointed at our own string while no
  // gamepad is connected, and back at the game's when one is. The new text is
  // longer, so it cannot be written over the old one in place.
  static constexpr uint32_t kStrPressAnyKey = 0x826752D0;  // 32 bytes, scratch strings
  static inline uint32_t title_prompt_entry_ = 0;     // guest address of the table entry
  static inline uint32_t title_prompt_original_ = 0;  // the game's pointer
  static inline int title_prompt_shown_ = -1;         // -1 unknown, 0 START, 1 ANY KEY

  // The table entry whose text is exactly `text` (ending in NUL or a newline;
  // the XBLA strings, this one among them, have no newline), or 0.
  static uint32_t FindTextTableEntry(rex::memory::Memory* mem, const char* text) {
    constexpr uint32_t kBankStarts = 0x825F76A8;
    constexpr uint32_t kTablePtr = 0x825F77D0;
    const uint32_t table = ReadGuestU32(mem, kTablePtr);
    if (table < 0x40000000 || table >= 0xA0000000) return 0;
    uint32_t slots = 0;
    for (uint32_t bank = 0; bank < 70; ++bank) {
      slots = std::max(slots, ReadGuestU32(mem, kBankStarts + bank * 4) + 1024);
    }
    slots = std::min<uint32_t>(slots, 0x20000);
    const size_t length = std::strlen(text);
    for (uint32_t slot = 0; slot < slots; ++slot) {
      const uint32_t ptr = ReadGuestU32(mem, table + slot * 4);
      if (ptr < 0x40000000 || ptr >= 0xA0000000) continue;
      const auto* p = mem->TranslateVirtual<const char*>(ptr);
      if (p && std::memcmp(p, text, length) == 0 && (p[length] == 0 || p[length] == '\n')) {
        return table + slot * 4;
      }
    }
    return 0;
  }

  // English only: the other languages keep the game's own prompt (any key
  // still starts the game).
  static void TickTitlePrompt() {
    if (!menu_patched_ || !GameTextIsEnglish()) return;
    static std::chrono::steady_clock::time_point next{};
    const auto now = std::chrono::steady_clock::now();
    if (now < next) return;
    next = now + std::chrono::seconds(1);
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    // The table is refilled when the game loads its text again, so check the
    // entry still holds one of the two pointers, and look it up again if not.
    if (title_prompt_entry_) {
      const uint32_t now_ptr = ReadGuestU32(mem, title_prompt_entry_);
      if (now_ptr != title_prompt_original_ && now_ptr != kStrPressAnyKey) {
        title_prompt_entry_ = 0;
        title_prompt_shown_ = -1;
      }
    }
    if (!title_prompt_entry_) {
      title_prompt_entry_ = FindTextTableEntry(mem, "Press START To Play");
      if (!title_prompt_entry_) return;  // the title's text is not loaded yet
      title_prompt_original_ = ReadGuestU32(mem, title_prompt_entry_);
      static const char kText[] = "Press ANY KEY To Play";
      WriteGuestBytes(mem, kStrPressAnyKey, kText, sizeof(kText));  // with its NUL
      title_prompt_shown_ = -1;
    }
    const int want = GamepadConnected() ? 0 : 1;
    if (want == title_prompt_shown_) return;
    WriteGuestU32(mem, title_prompt_entry_, want ? kStrPressAnyKey : title_prompt_original_);
    title_prompt_shown_ = want;
    REXLOG_INFO("[menu_patch] title prompt: Press {} To Play", want ? "ANY KEY" : "START");
  }

  // ---- Button prompts without a controller --------------------------------
  // The footer prompts - "(A) Select", "(B) Cancel" and the rest - only mean
  // something with a controller in hand. They come from one table in the
  // game's data, 28 five-word entries whose last two words are the button
  // icon and the text id (see PatchGamerCardPrompt). While no gamepad is
  // connected, every entry with a button icon is blanked and the footer draws
  // nothing; plugging one in puts the game's own values back. Entries without
  // an icon (plain text) are left alone, and the two player-info prompts,
  // already taken off at start-up, stay off.
  static constexpr uint32_t kPromptIcons = 0x82603AEC;  // icon word, first entry
  static constexpr int kPromptCount = 28;
  static inline uint32_t prompt_icon_[kPromptCount] = {};
  static inline uint32_t prompt_text_[kPromptCount] = {};
  static inline int prompt_state_ = -1;  // -1 unread, 0 shown, 1 hidden, 2 not recognised
  static inline bool menu_patched_ = false;

  // Any real gamepad: SDL sees every kind; XInput is asked as well in case
  // SDL's gamepad support did not start.
  static bool GamepadConnected() {
    if (rex::input::sdl::ConnectedGamepadCount() > 0) return true;
    for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
      XINPUT_STATE state{};
      if (XInputGetState(i, &state) == ERROR_SUCCESS) return true;
    }
    return false;
  }

  // ---- Keys in place of button icons in the game's text ---------------------
  // Tips and instructions name buttons with tokens the text renderer draws as
  // icons ("Press #A# next to door to call elevator."; the parser is
  // sub_82234C58). Without a gamepad an A button means nothing, so while none is
  // connected each token is written as the key bound to that button: "[E]".
  // Done where the game looks a string up (sub_8226C9F0, both returns): the
  // string it found is swapped for a copy with the tokens replaced, so it works
  // in every language and nothing matches English text. The copies live in the
  // system heap, one per game string (kept for as long as that string is the
  // same; a new stage can put different text at the same address). With a pad
  // connected the game's own strings, and its icons, are back at once.
  // Tokens (all those in the game's text, `texttokens` in the test pipe) and the
  // button each one draws (checked on screen, scen\glyphs.txt): #Q# draws LB and
  // #SFR# draws RB; #BK# (Back) is in one string; #LS# / #RS# in none.
  struct KeyToken {
    const char* token;
    const char* bind;
  };
  static constexpr KeyToken kKeyTokens[] = {
      {"#A#", "keybind_a"},
      {"#B#", "keybind_b"},
      {"#X#", "keybind_x"},
      {"#Y#", "keybind_y"},
      {"#LB#", "keybind_left_shoulder"},
      {"#Q#", "keybind_left_shoulder"},
      {"#RB#", "keybind_right_shoulder"},
      {"#SFR#", "keybind_right_shoulder"},
      {"#LT#", "keybind_left_trigger"},
      {"#RT#", "keybind_right_trigger"},
      {"#LS#", "keybind_lstick_press"},
      {"#RS#", "keybind_rstick_press"},
      {"#BK#", "keybind_back"},
  };
  // -1 not checked yet (the game's text as it is), 0 no gamepad, 1 a gamepad.
  static inline std::atomic<int> pad_present_{-1};
  struct KeyText {
    std::string original;  // the game's string when the copy was made
    std::string binds;     // the binds it was made with
    uint32_t copy = 0;     // guest address of the copy, 0 = nothing to replace
  };
  static inline std::mutex key_text_mutex_;
  static inline std::unordered_map<uint32_t, KeyText> key_texts_;

  // Guest thread, every text lookup (PdTextForDisplay): the string to show.
  static uint32_t KeyboardTextFor(uint32_t ptr) {
    if (pad_present_.load(std::memory_order_relaxed) != 0 || !REXCVAR_GET(pd_keyboard_prompts)) return ptr;
    if (ptr < 0x30000000 || ptr >= 0xA0000000) return ptr;  // not a string (the game's, or OverrideText's)
    PerfectDarkApp* app = current_instance_;
    auto* mem = app && app->runtime() ? app->runtime()->memory() : nullptr;
    const char* p = mem ? mem->TranslateVirtual<const char*>(ptr) : nullptr;
    if (!p) return ptr;
    const size_t n = strnlen(p, 4096);
    if (!std::memchr(p, '#', n)) return ptr;
    std::string binds;
    for (const KeyToken& t : kKeyTokens) binds += rex::cvar::GetFlagByName(t.bind) + "|";
    std::lock_guard<std::mutex> lock(key_text_mutex_);
    KeyText& e = key_texts_[ptr];
    if (e.binds == binds && e.original.size() == n && std::memcmp(e.original.data(), p, n) == 0)
      return e.copy ? e.copy : ptr;
    e.original.assign(p, n);
    e.binds = binds;
    e.copy = 0;
    std::string text = e.original;
    bool changed = false;
    for (const KeyToken& t : kKeyTokens) {
      const std::string keys = FormatBinding(rex::cvar::GetFlagByName(t.bind));
      if (keys == "-") continue;  // nothing bound: the icon stays
      const std::string shown = "[" + keys + "]";
      for (size_t at = text.find(t.token); at != std::string::npos; at = text.find(t.token, at + shown.size())) {
        text.replace(at, std::strlen(t.token), shown);
        changed = true;
      }
    }
    if (!changed || key_texts_.size() > 4096) return ptr;
    const uint32_t copy = mem->SystemHeapAlloc(uint32_t(text.size() + 1));
    if (!copy) return ptr;
    WriteGuestBytes(mem, copy, text.c_str(), text.size() + 1);  // with its NUL
    e.copy = copy;
    return copy;
  }

  static void TickControllerPrompts() {
    {  // whether a gamepad is connected, for KeyboardTextFor (once a second)
      static std::chrono::steady_clock::time_point next_check{};
      const auto now = std::chrono::steady_clock::now();
      if (now >= next_check) {
        next_check = now + std::chrono::seconds(1);
        const int present = GamepadConnected() ? 1 : 0;
        if (pad_present_.exchange(present) != present)
          REXLOG_INFO("[input] {}", present ? "gamepad connected: button icons in the game's text"
                                            : "no gamepad: keys in place of button icons in the game's text");
      }
    }
    // After the start-up patches, so the snapshot has the player-info
    // prompts already gone and putting the table back cannot return them.
    if (!menu_patched_ || prompt_state_ == 2) return;
    static std::chrono::steady_clock::time_point next{};
    const auto now = std::chrono::steady_clock::now();
    if (now < next) return;
    next = now + std::chrono::seconds(1);
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    if (prompt_state_ == -1) {
      for (int i = 0; i < kPromptCount; ++i) {
        const uint32_t at = kPromptIcons + uint32_t(i) * 20;
        const uint32_t icon = ReadGuestU32(mem, at);
        const uint32_t text = ReadGuestU32(mem, at + 4);
        if (!(icon == 0 || (icon >= 0x0DB0 && icon <= 0x0DD0)) ||
            !(text == 0 || (text >= 0x5000 && text < 0x9000))) {
          REXLOG_WARN("[menu_patch] button prompt table not recognised (entry {}: "
                      "{:08X} {:08X}); prompts left as they are",
                      i, icon, text);
          prompt_state_ = 2;
          return;
        }
        prompt_icon_[i] = icon;
        prompt_text_[i] = text;
      }
      prompt_state_ = 0;  // as the game has them
    }
    const int want = GamepadConnected() ? 0 : 1;
    if (want == prompt_state_) return;
    int changed = 0;
    for (int i = 0; i < kPromptCount; ++i) {
      if (!prompt_icon_[i]) continue;  // plain text, or already taken off
      const uint32_t at = kPromptIcons + uint32_t(i) * 20;
      WriteGuestU32(mem, at, want ? 0 : prompt_icon_[i]);
      WriteGuestU32(mem, at + 4, want ? 0 : prompt_text_[i]);
      ++changed;
    }
    prompt_state_ = want;
    REXLOG_INFO("[menu_patch] {}: {} button prompts {}",
                want ? "no controller" : "controller connected", changed,
                want ? "hidden" : "shown");
  }

  // The version, small and faint in the bottom-left corner while the intro
  // film plays: the city and the ship with "Press START To Play". The title
  // sequence is two stages that take turns - stage 90 holds the boot notices,
  // the studio logos and the Perfect Dark logo, then the film runs as a real
  // stage (48) until the player presses START, and after a minute it goes back
  // round through the logos. So the label shows on the film only: the front
  // end as TickMenuMouse tracks it (menu_attract_), on any stage but the title
  // stage, with no menu open. The film fades in from black over about four
  // seconds, so the label waits a second and then fades in with it rather than
  // sitting over a black screen.
  // Pressing START on the film loads the Carrington Institute (its opening
  // scene, then the menus), and the front end counts as the film until a menu
  // opens - so the label stayed up over the Institute (user, 2026-10-27). The
  // film is therefore the stage entered straight from the title stage, and
  // only that stage shows the label.
  // Native renderer research only (branch native-renderer, never shipped): a
  // test pipe. With pd_test_pipe = true, commands are read from test_cmd.txt
  // beside the exe (one per line, the file is deleted once read) and run in
  // order inside the game: buttons and sticks go through the input driver's own
  // injection (pd_test_input.h: a driver of its own, which works without
  // window focus), so nothing is sent to the desktop.
  //   btn <a|b|x|y|start|back|up|down|left|right|lb|rb> [ms]
  //   pbtn <pad 1-3> <button> [ms]  another pad's button (that pad reports connected from then)
  //   stick <lx> <ly> <ms>      left stick, raw 16-bit values
  //   wait <ms>
  //   log <text>                a [test] line in the log (with the stage)
  //   cvar <name> <value>
  //   waitstage <n>             hold the queue until the stage number is n
  //   shot <name>               the game's frame (as F12) to screenshots\<name>.png
  //   wshot <name>              the window as painted (upscaling, aspect bars) to screenshots\w-<name>.png
  //   poke <addr> <value>       write a guest u32 (hex)
  //   peek <addr> <bytes> <tag> log guest memory as hex words (a test of what changes when)
  //   watch <start> <end>       log writes to a guest range and the functions making them; unwatch stops
  //   paint                     the presenter rereads present_effect and the like
  //   res <w> <h>               resize the window; winmin / winrestore (never activates it)
  //   full <on|off>             fullscreen, as Alt+Enter does it (not saved)
  //   texpack <name|->          a texture pack into Texture Pack 1, shown (- = Remastered)
  //   texslot <1|2> <value>     Texture Pack 1 / 2 = Remastered, N64, None (2 only) or a pack's name
  //   slotlist                  log both rows' choices
  //   slotpair                  Texture Pack 2 None -> the other base look (old scenarios' G)
  //   n64key                    as the Switch Graphics key (G): the other Texture Pack slot
  //   importpack <folder|.zip>  import a texture pack folder or .zip directly: installed only
  //   import <path>[|<path>...] Import Texture Pack... with these picked (as the picker returns them:
  //                             files, or one folder): identified by content and imported (HANDOVER 4du)
  //   dumpall                   the remastered and (with a ROM) N64 dumps, as Dump All Textures did
  //   packlist / packrows       Download Texture Packs: list the approved packs / log the rows' text
  //   packpress <row>           press a pack's row (download it, or cancel its download)
  //   packcancel / packdrop     cancel the download / drop its connection (it should carry on)
  //   packpin <repo> <tag> <file> <size> <sha256>   an approved pack for this run only (HANDOVER 4ec)
  //   dumpsource <source>       Dump Game Textures...: Remastered, N64 or an installed pack's name
  //   dumpsources               log the Dump Game Textures list
  //   n64aligntest              the Japanese ROM's id matching tried on the loaded ROM with 8 made-up
  //                             textures put in (pd_n64_textures.cpp AlignToXbla)
  struct TestCmd {
    std::string verb;
    std::vector<std::string> args;
  };
  inline static std::deque<TestCmd> test_queue_;
  inline static std::chrono::steady_clock::time_point test_next_{};
  inline static std::chrono::steady_clock::time_point test_checked_{};

  // fpslog <tag> (pd-fps-wt FPS-NOTES.md): the frame clock (g_Vars 0x82648BF8, laid out
  // as the N64's) and player 1's place and view, one line, with the wall clock.
  static void LogFpsProbe(rex::memory::Memory* mem, const std::string& tag) {
    constexpr uint32_t kG = 0x82648BF8;
    static const auto t0 = std::chrono::steady_clock::now();
    auto u = [&](uint32_t a) { return ReadGuestU32(mem, a); };
    auto f = [&](uint32_t a) {
      const uint32_t v = ReadGuestU32(mem, a);
      float x;
      std::memcpy(&x, &v, 4);
      return x;
    };
    auto ok = [](uint32_t p) { return p >= 0x40000000 && p < 0xA0000000; };
    const uint32_t player = u(kG + 0x64);
    float px = 0, py = 0, pz = 0, theta = 0, verta = 0;
    if (ok(player)) {
      const uint32_t prop = u(player + 0xBC);
      if (ok(prop)) {
        px = f(prop + 8);
        py = f(prop + 12);
        pz = f(prop + 16);
      }
      // The XBLA's player struct runs 8 bytes past the N64's here (issue #26's scenario
      // read vv_theta at +0x14C).
      theta = f(player + 0x14C);
      verta = f(player + 0x15C);
    }
    // Player 2's place too (a network match: each PC's view of the other player).
    std::string p2;
    if (const uint32_t player2 = u(kG + 0x68); ok(player2))
      if (const uint32_t prop2 = u(player2 + 0xBC); ok(prop2))
        p2 = fmt::format(" p2 {:.3f} {:.3f} {:.3f}", f(prop2 + 8), f(prop2 + 12), f(prop2 + 16));
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    if (!p2.empty()) REXLOG_INFO("[test] fpslog {} players: p1 {:.3f} {:.3f} {:.3f}{}", tag, px, py, pz, p2);
    REXLOG_INFO("[test] fpslog {} t {:.3f} rate {} lvframe60 {} lvframenum {} lvframe240 {} lvupdate240 {} "
                "lvupdate60 {} lvupdate60f {:.3f} diffframe60 {} diffframe240 {} pos {:.3f} {:.3f} {:.3f} "
                "theta {:.3f} verta {:.3f}",
                tag, t, PdHighFpsRate(), int32_t(u(kG + 0x08)), u(kG + 0x0C), int32_t(u(kG + 0x30)),
                int32_t(u(kG + 0x34)), int32_t(u(kG + 0x38)), f(kG + 0x44), int32_t(u(kG + 0x00)),
                int32_t(u(kG + 0x40)), px, py, pz, theta, verta);
  }

  static void TickTestPipe() {
    static const bool on = rex::cvar::GetFlagByName("pd_test_pipe") == "true";
    if (!on) return;
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    pd::TestInputDriver::Install(app->runtime()->input_system());
    const auto now = std::chrono::steady_clock::now();
    if (now - test_checked_ > std::chrono::milliseconds(200)) {
      test_checked_ = now;
#if defined(_WIN32)
      wchar_t exe[32768] = {};
      GetModuleFileNameW(nullptr, exe, 32768);
      const std::filesystem::path path = std::filesystem::path(exe).parent_path() / "test_cmd.txt";
#else
      const std::filesystem::path path = pd_paths::ExeFolder() / "test_cmd.txt";
#endif
      std::error_code ec;
      if (std::filesystem::exists(path, ec)) {
        std::ifstream in(path);
        std::string line;
        while (std::getline(in, line)) {
          std::istringstream words(line);
          TestCmd cmd;
          if (!(words >> cmd.verb)) continue;
          std::string w;
          while (words >> w) cmd.args.push_back(w);
          test_queue_.push_back(std::move(cmd));
        }
        in.close();
        std::filesystem::remove(path, ec);
      }
    }
    while (!test_queue_.empty() && now >= test_next_) {
      if (test_queue_.front().verb == "waitstage" && !test_queue_.front().args.empty() &&
          ReadGuestU32(mem, kStageNum) != uint32_t(atoi(test_queue_.front().args[0].c_str())))
        break;
      // waitlook: until no pack is being applied (4do; then "[test] waitlook" in the log).
      if (test_queue_.front().verb == "waitlook" && !ApplyingPack().empty()) break;
      const TestCmd c = std::move(test_queue_.front());
      test_queue_.pop_front();
      auto arg = [&](size_t i) { return i < c.args.size() ? c.args[i] : std::string(); };
      auto num = [&](size_t i, int dflt) { return i < c.args.size() ? atoi(c.args[i].c_str()) : dflt; };
      if (c.verb == "pbtn") {  // pbtn <pad 0-3> <button> [ms]: another pad (it connects then)
        static const std::map<std::string, std::pair<uint16_t, uint16_t>> kPadButtons = {
            {"a", {0x1000, 0x5800}},     {"b", {0x2000, 0x5801}},    {"x", {0x4000, 0x5802}},
            {"y", {0x8000, 0x5803}},     {"start", {0x0010, 0x5814}}, {"back", {0x0020, 0x5815}},
            {"up", {0x0001, 0x5810}},    {"down", {0x0002, 0x5811}}, {"left", {0x0004, 0x5812}},
            {"right", {0x0008, 0x5813}}, {"lb", {0x0100, 0x5805}},   {"rb", {0x0200, 0x5804}}};
        const uint32_t pad = uint32_t(num(0, 1)) & 3;
        const auto it = kPadButtons.find(arg(1));
        const int ms = num(2, 120);
        pd::TestInputDriver::Connect(pad);
        if (it != kPadButtons.end()) {
          pd::TestInputDriver::Buttons(it->second.first, ms, pad);
          pd::TestInputDriver::Keystroke(it->second.second, pad);
        }
        test_next_ = now + std::chrono::milliseconds(ms + 350);
      } else if (c.verb == "btn") {
        static const std::map<std::string, std::pair<uint16_t, uint16_t>> kButtons = {
            {"a", {0x1000, 0x5800}},     {"b", {0x2000, 0x5801}},    {"x", {0x4000, 0x5802}},
            {"y", {0x8000, 0x5803}},     {"start", {0x0010, 0x5814}}, {"back", {0x0020, 0x5815}},
            {"up", {0x0001, 0x5810}},    {"down", {0x0002, 0x5811}}, {"left", {0x0004, 0x5812}},
            {"right", {0x0008, 0x5813}}, {"lb", {0x0100, 0x5805}},   {"rb", {0x0200, 0x5804}}};
        const auto it = kButtons.find(arg(0));
        const int ms = num(1, 120);
        if (it != kButtons.end()) {
          pd::TestInputDriver::Buttons(it->second.first, ms);
          pd::TestInputDriver::Keystroke(it->second.second);
        }
        test_next_ = now + std::chrono::milliseconds(ms + 350);
      } else if (c.verb == "ckeys") {  // ckeys <mask>: Crouch (1) / Full Crouch (2) held; -1 = the keyboard
        test_crouch_keys_ = num(0, -1);
      } else if (c.verb == "stick") {
        const int ms = num(2, 100);
        pd::TestInputDriver::Stick(int16_t(num(0, 0)), int16_t(num(1, 0)), ms);
        test_next_ = now + std::chrono::milliseconds(ms);
      } else if (c.verb == "rstick") {  // rstick <x> <y> <ms>: the right stick
        const int ms = num(2, 100);
        pd::TestInputDriver::RightStick(int16_t(num(0, 0)), int16_t(num(1, 0)), ms);
        test_next_ = now + std::chrono::milliseconds(ms);
      } else if (c.verb == "rstickhold") {  // rstickhold <x> <y> <ms>: the right stick held, no wait
        pd::TestInputDriver::RightStick(int16_t(num(0, 0)), int16_t(num(1, 0)), num(2, 100));
      } else if (c.verb == "stickhold") {  // stickhold <x> <y> <ms>: the left stick held, no wait
        pd::TestInputDriver::Stick(int16_t(num(0, 0)), int16_t(num(1, 0)), num(2, 100));
      } else if (c.verb == "btnhold") {  // btnhold <0xmask> <ms>: pad buttons held (XINPUT bits), no wait
        pd::TestInputDriver::Buttons(uint16_t(std::strtoul(arg(0).c_str(), nullptr, 0)), num(1, 100));
      } else if (c.verb == "trig") {  // trig <left 0-255> <right 0-255> <ms>: held, no wait
        pd::TestInputDriver::Triggers(uint8_t(num(0, 0)), uint8_t(num(1, 0)), num(2, 100));
      } else if (c.verb == "wait") {
        test_next_ = now + std::chrono::milliseconds(num(0, 100));
      } else if (c.verb == "cvar") {  // cvar <name> <value...> (the rest of the line: a path may have spaces)
        std::string value = arg(1);
        for (size_t i = 2; i < c.args.size(); ++i) value += " " + c.args[i];
        rex::cvar::SetFlagByName(arg(0), value);
        REXLOG_INFO("[test] cvar {} = {}", arg(0), rex::cvar::GetFlagByName(arg(0)));
      } else if (c.verb == "shot") {
        auto* graphics = ConcreteGraphics();
        rex::ui::RawImage image;
        const auto t0 = std::chrono::steady_clock::now();
        if (graphics && graphics->presenter() && graphics->presenter()->CaptureGuestOutput(image) && image.width) {
          const double capture_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
          const std::filesystem::path folder =
              std::filesystem::path(app->config_path()).parent_path() / "screenshots";
          std::error_code ec;
          std::filesystem::create_directories(folder, ec);
          const std::filesystem::path path = folder / (arg(0) + ".png");
          std::thread([image = std::move(image), path]() {
            const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
            WritePng(path, image);
            if (com) CoUninitialize();
          }).detach();
          REXLOG_INFO("[test] shot {} (stage {}), capture {:.1f} ms", arg(0), ReadGuestU32(mem, kStageNum), capture_ms);
        } else {
          REXLOG_INFO("[test] shot {}: no frame", arg(0));
        }
      } else if (c.verb == "orword") {  // orword <addr> <mask>: a guest u32 |= mask, both hex (stage flags)
        const uint32_t addr = uint32_t(std::strtoul(arg(0).c_str(), nullptr, 16));
        const uint32_t mask = uint32_t(std::strtoul(arg(1).c_str(), nullptr, 16));
        WriteGuestU32(mem, addr, ReadGuestU32(mem, addr) | mask);
        REXLOG_INFO("[test] orword {:08X} |= {:08X} -> {:08X}", addr, mask, ReadGuestU32(mem, addr));
      } else if (c.verb == "poke") {  // poke <addr> <value>: a guest u32, both hex (cheat masks)
        const uint32_t addr = uint32_t(std::strtoul(arg(0).c_str(), nullptr, 16));
        const uint32_t value = uint32_t(std::strtoul(arg(1).c_str(), nullptr, 16));
        WriteGuestU32(mem, addr, value);
        REXLOG_INFO("[test] poke {:08X} = {:08X}", addr, value);
      } else if (c.verb == "n64nodes") {  // n64nodes on|off|count: EXPERIMENT, model DL/GUNDL nodes' companion link
        // A model node: u16 type, u16 link (XBLA: (batch << 12) | (companion entry + 1), 0xFFFF none),
        // then rodata, parent, next, prev, child pointers. "on" sets the link to 0xFFFF in every
        // loaded node and remembers the old value; "off" puts them back.
        static std::map<uint32_t, uint16_t> saved;
        const std::string mode = arg(0);
        if (mode == "off") {
          for (const auto& [addr, link] : saved) WriteGuestS16(mem, addr + 2, int16_t(link));
          REXLOG_INFO("[test] n64nodes off: {} restored", saved.size());
          saved.clear();
        } else {
          std::vector<std::pair<uint32_t, uint32_t>> regions;
          ForEachCommittedRegion(mem, [&](uint32_t start, uint32_t size) {
            // The game's heaps only (not the low reserved range, not the physical mirrors).
            if (start >= 0x40000000u && start < 0xA0000000u && size < 0x20000000u) regions.emplace_back(start, size);
          });
          auto ptr_ok = [&](uint32_t q) {
            for (const auto& [s, n] : regions)
              if (q >= s && uint64_t(q) + 0x18 <= uint64_t(s) + n) return true;
            return false;
          };
          std::map<uint32_t, int> by_entry;
          int nodes = 0;
          for (const auto& [start, size] : regions) {
            const uint8_t* p = mem->TranslateVirtual<const uint8_t*>(start);
            if (!p) continue;
            for (uint32_t o = 0; o + 0x18 <= size; o += 4) {
              const uint16_t type = uint16_t(p[o] << 8 | p[o + 1]);
              if ((type & 0xFF) != 0x18 && (type & 0xFF) != 0x04) continue;
              const uint16_t link = uint16_t(p[o + 2] << 8 | p[o + 3]);
              if (link == 0xFFFF || link == 0) continue;
              const uint32_t entry = (link & 0xFFF);
              if (entry < 2022 || entry > 2616) continue;
              auto rd = [&](uint32_t k) { return uint32_t(p[o + k] << 24 | p[o + k + 1] << 16 | p[o + k + 2] << 8 | p[o + k + 3]); };
              const uint32_t rodata = rd(4), parent = rd(8);
              if (!ptr_ok(rodata) || (parent && !ptr_ok(parent))) continue;
              if (parent) {
                const uint8_t ptype = ReadGuestU8(mem, parent + 1);
                if (ptype == 0 || ptype > 0x18) continue;
              }
              const uint32_t addr = start + o;
              ++nodes;
              ++by_entry[entry - 1];
              if (mode == "on") {
                if (!saved.count(addr)) saved[addr] = link;
                WriteGuestS16(mem, addr + 2, int16_t(-1));
              }
            }
          }
          std::string list;
          int shown = 0;
          for (const auto& [entry, count] : by_entry) {
            if (shown++ < 40) list += fmt::format(" {}x{}", entry, count);
          }
          REXLOG_INFO("[test] n64nodes {}: {} nodes, {} companion meshes:{}", mode, nodes, by_entry.size(), list);
        }
      } else if (c.verb == "watch") {  // watch <start> <end>: log guest writes there (hex), and who made them
        pd_watch::ArmMemoryWriteWatchRange(mem, uint32_t(std::strtoul(arg(0).c_str(), nullptr, 16)),
                                           uint32_t(std::strtoul(arg(1).c_str(), nullptr, 16)));
      } else if (c.verb == "watchfind") {  // watchfind <hex bytes> <span>: watch [match, match+span) for up to 4 matches
        WatchPattern(arg(0), uint32_t(std::strtoul(arg(1).c_str(), nullptr, 0)));
      } else if (c.verb == "unwatch") {  // stop, and list the writers
        pd_watch::DisarmMemoryWriteWatch();
      } else if (c.verb == "memdump") {  // memdump <n>: the lighting capture's memory snapshot, mem-<n>.bin
        const auto t0 = std::chrono::steady_clock::now();
        DumpGuestMemory(std::atoi(arg(0).c_str()));
        REXLOG_INFO("[test] memdump took {:.0f} ms",
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
      } else if (c.verb == "fpslog") {  // fpslog <tag>: frame rate state and the player's place (FPS-NOTES)
        LogFpsProbe(mem, arg(0));
      } else if (c.verb == "farm") {  // farm [next]: a frame script from the next frame the player has control (or the next stage's first frame)
        PdFrameScriptArm(arg(0) == "next", ReadGuestU32(mem, kStageNum));
        REXLOG_INFO("[test] farm");
      } else if (c.verb == "fin") {  // fin <frame> <frames> <lx> <ly> <rx> <ry> [buttons hex]: held on those frames
        PdFrameScriptInput(num(0, 0), num(1, 1), int16_t(num(2, 0)), int16_t(num(3, 0)), int16_t(num(4, 0)),
                           int16_t(num(5, 0)), uint16_t(std::strtoul(arg(6).c_str(), nullptr, 16)));
      } else if (c.verb == "fpeek") {  // fpeek <frame> <tag>: a [fstate] snapshot at that frame of the script
        PdFrameScriptPeek(num(0, 0), arg(1));
      } else if (c.verb == "fend") {  // fend: the frame script's input stops
        PdFrameScriptEnd();
      } else if (c.verb == "peek" || c.verb == "peekp") {  // peek <addr> <bytes> <tag>: guest words
        // to the log, hex; peekp <pointer> <bytes> <tag> starts where the pointer points
        uint32_t addr = uint32_t(std::strtoul(arg(0).c_str(), nullptr, 16));
        if (c.verb == "peekp") addr = ReadGuestU32(mem, addr);
        const uint32_t bytes = std::min<uint32_t>(uint32_t(std::strtoul(arg(1).c_str(), nullptr, 0)), 0x4000);
        for (uint32_t off = 0; off < bytes; off += 32) {
          std::string line;
          for (uint32_t w = 0; w < 32 && off + w < bytes; w += 4) line += fmt::format(" {:08X}", ReadGuestU32(mem, addr + off + w));
          REXLOG_INFO("[test] peek {} {:08X}:{}", arg(2), addr + off, line);
        }
      } else if (c.verb == "mlook") {  // mlook <dx> <dy>: mouse look counts, as the MnK driver passes them
        OnMouseLookDelta(num(0, 0), num(1, 0));
        REXLOG_INFO("[test] mlook {} {}", num(0, 0), num(1, 0));
      } else if (c.verb == "updcheck") {  // what Check for Updates would do now (HANDOVER 4dy), logged
        StartUpdateCheck();
        REXLOG_INFO("[test] updcheck: state {}", static_cast<int>(CurrentUpdateStatus().state));
      } else if (c.verb == "dlgdown" || c.verb == "dlgpress") {  // the Check for Updates box (its keys are real input)
        (c.verb == "dlgdown" ? test_dialog_down_ : test_dialog_press_) = true;
        REXLOG_INFO("[test] {}", c.verb);
      } else if (c.verb == "paint") {  // after "cvar present_effect ...": the presenter rereads it
        app->app_context().CallInUIThreadDeferred([]() {
          auto* graphics = ConcreteGraphics();
          if (graphics && graphics->presenter()) graphics->presenter()->ReloadGuestOutputPaintConfigFromCVarsFromUIThread();
        });
        REXLOG_INFO("[test] paint config reloaded");
      } else if (c.verb == "res") {  // res <w> <h>: the window's size, as the Resolution row sets it
        const int w = num(0, 1280), h = num(1, 720);
        app->app_context().CallInUIThreadDeferred([app, w, h]() {
          if (app->window()) static_cast<rex::ui::WindowSDL*>(app->window())->SetLogicalSize(w, h);
        });
        REXLOG_INFO("[test] window {}x{}", w, h);
      } else if (c.verb == "texpack") {  // texpack <name> | texpack -: into Texture Pack 1 (- = Remastered), shown
        std::string name;  // (the whole rest of the line: names have spaces)
        for (const std::string& a : c.args) name += (name.empty() ? "" : " ") + a;
        PutPackInSlot1(name == "-" ? std::string() : name);
        REXLOG_INFO("[test] texpack: \"{}\"", pd::texpack::ChosenPack());
      } else if (c.verb == "texslot") {  // texslot <1|2> <Remastered|N64|None|pack name>: as the Texture Pack 1/2 rows
        const int slot = num(0, 1) == 2 ? 2 : 1;
        std::string value;
        for (size_t k = 1; k < c.args.size(); ++k) value += (value.empty() ? "" : " ") + c.args[k];
        const bool ok = SetTextureSlot(slot, value);
        REXLOG_INFO("[test] texslot {} \"{}\": {}; slots \"{}\" / \"{}\", {} shown, pack \"{}\", {} look", slot, value,
                    ok ? "set" : "refused", SlotValue(1), SlotValue(2), pd::texpack::ActiveSlot(),
                    pd::texpack::ChosenPack(), pd::n64tex::Enabled() ? "N64" : "remastered");
      } else if (c.verb == "slotpair") {
        // For scenarios from before the slots (Native-Scenario.ps1 adds it to one that presses
        // n64key and sets no slot): Texture Pack 2 None becomes the other base look, so G
        // switches Remastered <-> N64 as it did; nothing shown changes.
        EnsureTextureSlots();
        if (SlotValue(2) == pd::texpack::kSlotNone) {
          pd::texpack::SetSlot(2, pd::n64tex::Enabled() ? pd::texpack::kSlotRemastered : pd::texpack::kSlotN64);
          if (pd::texpack::ActiveSlot() != 1) pd::texpack::SetActiveSlot(1);
        }
        REXLOG_INFO("[test] slotpair: slots \"{}\" / \"{}\", {} shown", SlotValue(1), SlotValue(2),
                    pd::texpack::ActiveSlot());
      } else if (c.verb == "slotlist") {  // the Texture Pack 1 / 2 rows' choices, as the menu lists them
        for (int slot = 1; slot <= 2; ++slot) {
          std::string all;
          for (const std::string& v : SlotChoices(slot)) all += (all.empty() ? "" : " | ") + v;
          REXLOG_INFO("[test] slotlist {}: {}", slot, all);
        }
      } else if (c.verb == "importpack") {  // importpack <folder or .zip>: the Import Texture Pack row's import
        std::string src;
        for (const std::string& a : c.args) src += (src.empty() ? "" : " ") + a;
        std::string name, message;
        int pictures = 0;
        const bool ok = pd::assets::ImportTexturePack(std::filesystem::path(pd::update::Widen(src)),
                                                      pd::texpack::PacksFolder(), &name, &pictures, &message);
        REXLOG_INFO("[test] importpack: {}", message);
        if (ok) PackInstalledNow(name);
      } else if (c.verb == "packlist" || c.verb == "packrows") {
        pd::packdl::List();
        std::string all;
        for (int row = 0; row < kPackRows; ++row)
          if (const std::string t = PacksRowText(row); !t.empty()) all += (all.empty() ? "" : " | ") + t;
        REXLOG_INFO("[test] {}: {}", c.verb, all);
      } else if (c.verb == "packpress") {
        PacksPress(num(0, 0));
        REXLOG_INFO("[test] packpress {}: {}", arg(0), PacksRowText(num(0, 0)));
      } else if (c.verb == "packcancel" || c.verb == "packdrop") {
        if (c.verb == "packcancel") pd::packdl::Cancel();
        else pd::packdl::DropConnectionForTest();
        REXLOG_INFO("[test] {}", c.verb);
      } else if (c.verb == "packpin") {
        std::string why;
        const bool ok = pd::packdl::AddPinForTest(arg(0), arg(1), arg(2), std::strtoull(arg(3).c_str(), nullptr, 10),
                                                  arg(4), &why);
        REXLOG_INFO("[test] packpin {}: {}", arg(2), ok ? "added" : "refused (" + why + ")");
      } else if (c.verb == "import") {  // import <path>[|<path>...]: as picked in Import Texture Pack...
        std::string all;
        for (const std::string& a : c.args) all += (all.empty() ? "" : " ") + a;
        std::vector<std::filesystem::path> picked;
        for (size_t start = 0; start <= all.size();) {
          const size_t bar = all.find('|', start);
          const std::string one = all.substr(start, bar == std::string::npos ? std::string::npos : bar - start);
          if (!one.empty()) picked.push_back(std::filesystem::path(pd::update::Widen(one)));
          if (bar == std::string::npos) break;
          start = bar + 1;
        }
        RunImport(picked, true);
      } else if (c.verb == "dumpsource" || c.verb == "dumpsources") {
        if (c.verb == "dumpsources") {
          std::string all;
          for (const std::string& v : DumpSources()) all += (all.empty() ? "" : " | ") + v;
          REXLOG_INFO("[test] dumpsources: {}", all);
        } else {
          std::string source;
          for (const std::string& a : c.args) source += (source.empty() ? "" : " ") + a;
          StartDumpSource(source, true);
        }
      } else if (c.verb == "n64aligntest") {
        REXLOG_INFO("[test] n64aligntest: {}", pd::n64tex::AlignSelfTest());
      } else if (c.verb == "detailbake") {  // detailbake <id> <pack name...>: the remastered look's picture
        // for texture <id> with its N64 detail texture drawn in, as screenshots\detail-<id>.png
        // (and the pack's picture alone as detail-<id>-plain.png), right way up (HANDOVER 4ds)
        const int id = num(0, -1);
        std::string name;
        for (size_t k = 1; k < c.args.size(); ++k) name += (name.empty() ? "" : " ") + c.args[k];
        if (name == "N64") {  // the N64 look's picture as pd_native_gpu.cpp classic_bake_detail makes it
          const pd::texpack::DetailLayer* d = pd::texpack::DetailLayerFor(id);
          const pd::n64dec::Image* im = pd::n64tex::Get(id);
          const pd::n64dec::Image* det = d ? pd::n64tex::Get(d->detail) : nullptr;
          if (!im || !det) {
            REXLOG_INFO("[test] detailbake {} N64: no ({}{})", id, d ? "" : "no detail layer ", im ? "" : "no N64 picture");
          } else {
            const uint8_t* lut = pd::n64tex::ColourLut(nullptr);
            std::vector<uint8_t> rgba = im->rgba, drgba = det->rgba;
            for (auto* v : {&rgba, &drgba})
              for (size_t i = 0; i + 3 < v->size(); i += 4)
                for (int k = 0; k < 3; ++k) (*v)[i + k] = lut[(*v)[i + k]];
            uint32_t w = im->w, h = im->h;
            const std::filesystem::path folder = std::filesystem::path(app->config_path()).parent_path() / "screenshots";
            std::error_code ec;
            std::filesystem::create_directories(folder, ec);
            pd::texpack::WritePng(folder / fmt::format("detail-n64-{}-plain.png", id), rgba.data(), w, h);
            pd::texpack::BakeDetail(rgba, w, h, drgba, det->w, det->h, *d);
            pd::texpack::WritePng(folder / fmt::format("detail-n64-{}.png", id), rgba.data(), w, h);
            REXLOG_INFO("[test] detailbake {} N64: {}x{} -> {}x{} with {} ({}x{})", id, im->w, im->h, w, h, d->detail,
                        det->w, det->h);
          }
        } else {
        const auto index = pd::texpack::IndexFor(name);
        const pd::texpack::DetailLayer* d = pd::texpack::DetailLayerFor(id);
        const std::filesystem::path* base = index ? index->Picture(0, id) : nullptr;
        const std::filesystem::path* det = index && d ? index->Picture(0, d->detail) : nullptr;
        std::vector<uint8_t> rgba, drgba;
        uint32_t w = 0, h = 0, dw = 0, dh = 0;
        std::string error;
        if (!base || !det || !pd::texpack::LoadPicture(*base, rgba, w, h, &error) ||
            !pd::texpack::LoadPicture(*det, drgba, dw, dh, &error)) {
          REXLOG_INFO("[test] detailbake {} \"{}\": no ({}{}{})", id, name, d ? "" : "no detail layer ",
                      base ? "" : "no picture ", error);
        } else {
          const std::filesystem::path folder = std::filesystem::path(app->config_path()).parent_path() / "screenshots";
          std::error_code ec;
          std::filesystem::create_directories(folder, ec);
          pd::texpack::WritePng(folder / fmt::format("detail-{}-plain.png", id), rgba.data(), w, h);
          pd::texpack::BakeDetail(rgba, w, h, drgba, dw, dh, *d);
          pd::texpack::WritePng(folder / fmt::format("detail-{}.png", id), rgba.data(), w, h);
          REXLOG_INFO("[test] detailbake {} \"{}\": {}x{} with {} ({}x{})", id, name, w, h, d->detail, dw, dh);
        }
        }
      } else if (c.verb == "dumpall") {  // as the Dump All Textures row
        const bool started = pd::texdump::StartDumpAll(
            [](const std::string& text) { REXLOG_INFO("[test] dumpall: {}", text); });
        if (!started) REXLOG_INFO("[test] dumpall: already running");
      } else if (c.verb == "waitlook") {
        REXLOG_INFO("[test] waitlook: Texture Pack {} shown, pack \"{}\", {} look", pd::texpack::ActiveSlot(),
                    pd::texpack::ChosenPack(), pd::n64tex::Enabled() ? "N64" : "remastered");
      } else if (c.verb == "n64key") {  // as pressing the Switch Graphics key (G)
        ToggleTextureSlot();
        REXLOG_INFO("[test] n64key: Texture Pack {} shown, pack \"{}\", N64 textures {} ({})",
                    pd::texpack::ActiveSlot(), pd::texpack::ChosenPack(), pd::n64tex::Enabled() ? "on" : "off",
                    pd::n64tex::StatusDetail());
      } else if (c.verb == "winmin" || c.verb == "winrestore") {  // never activates the window
#if defined(_WIN32)
        HWND hwnd = app->window() ? static_cast<HWND>(app->window()->GetNativeWindowHandle()) : nullptr;
        if (hwnd) ShowWindowAsync(hwnd, c.verb == "winmin" ? SW_SHOWMINNOACTIVE : SW_SHOWNOACTIVATE);
        REXLOG_INFO("[test] {} (window {} the foreground)", c.verb,
                    hwnd && GetForegroundWindow() == hwnd ? "is" : "is not");
#else
        REXLOG_INFO("[test] {}: Windows only", c.verb);
#endif
      } else if (c.verb == "full") {  // full <on|off>: the window's own toggle, the cvar left alone
        const bool full = arg(0) != "off";
        app->app_context().CallInUIThreadDeferred([app, full]() {
          if (!app->window()) return;
          app->window()->SetFullscreen(full);
#if defined(_WIN32)
          RECT r{};
          GetClientRect(static_cast<HWND>(app->window()->GetNativeWindowHandle()), &r);
          REXLOG_INFO("[test] fullscreen {}: client {}x{}", full ? "on" : "off", r.right, r.bottom);
#else
          REXLOG_INFO("[test] fullscreen {}: client {}x{}", full ? "on" : "off",
                      app->window()->GetActualPhysicalWidth(), app->window()->GetActualPhysicalHeight());
#endif
        });
#if !defined(_WIN32)
      } else if (c.verb == "wshot") {  // Linux: the game's output (no window capture), as w-<name>.png
        auto* graphics = ConcreteGraphics();
        rex::ui::RawImage image;
        if (graphics && graphics->presenter() && graphics->presenter()->CaptureGuestOutput(image) && image.width) {
          const std::filesystem::path folder = std::filesystem::path(app->config_path()).parent_path() / "screenshots";
          std::error_code ec;
          std::filesystem::create_directories(folder, ec);
          const std::string name = arg(0);
          const uint32_t w = image.width, h = image.height;
          std::thread([image = std::move(image), path = folder / ("w-" + name + ".png")]() { WritePng(path, image); })
              .detach();
          REXLOG_INFO("[test] wshot {} {}x{}", name, w, h);
        } else {
          REXLOG_WARN("[test] wshot {}: no frame", arg(0));
        }
#else
      } else if (c.verb == "wshot") {  // wshot <name>: the window as painted (upscaling, bars)
        HWND hwnd = app->window() ? static_cast<HWND>(app->window()->GetNativeWindowHandle()) : nullptr;
        const std::filesystem::path folder = std::filesystem::path(app->config_path()).parent_path() / "screenshots";
        const std::string name = arg(0);
        std::thread([hwnd, folder, name]() {
          RECT rc{};
          if (!hwnd || !GetClientRect(hwnd, &rc) || rc.right <= 0 || rc.bottom <= 0) {
            REXLOG_WARN("[test] wshot {}: no window", name);
            return;
          }
          const int w = rc.right, h = rc.bottom;
          HDC screen = GetDC(nullptr);
          HDC dc = CreateCompatibleDC(screen);
          HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
          HGDIOBJ old = SelectObject(dc, bmp);
          constexpr UINT kClientOnly = 0x1, kRenderFullContent = 0x2;  // PW_*: flip-model swap chains too
          const bool printed = PrintWindow(hwnd, dc, kClientOnly | kRenderFullContent);
          SelectObject(dc, old);
          rex::ui::RawImage image;
          image.width = uint32_t(w);
          image.height = uint32_t(h);
          image.stride = size_t(w) * 4;
          image.data.resize(image.stride * size_t(h));
          BITMAPINFO bi{};
          bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
          bi.bmiHeader.biWidth = w;
          bi.bmiHeader.biHeight = -h;
          bi.bmiHeader.biPlanes = 1;
          bi.bmiHeader.biBitCount = 32;
          bi.bmiHeader.biCompression = BI_RGB;
          const bool got = printed && GetDIBits(dc, bmp, 0, UINT(h), image.data.data(), &bi, DIB_RGB_COLORS) == h;
          DeleteObject(bmp);
          DeleteDC(dc);
          ReleaseDC(nullptr, screen);
          if (!got) {
            REXLOG_WARN("[test] wshot {}: PrintWindow failed", name);
            return;
          }
          for (size_t i = 0; i < image.data.size(); i += 4) std::swap(image.data[i], image.data[i + 2]);  // BGRX -> RGBX
          std::error_code ec;
          std::filesystem::create_directories(folder, ec);
          const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
          WritePng(folder / ("w-" + name + ".png"), image);
          if (com) CoUninitialize();
          REXLOG_INFO("[test] wshot {} {}x{}", name, w, h);
        }).detach();
#endif
      } else if (c.verb == "findtext") {  // findtext <word>: every loaded text id whose string has it, bytes escaped
        const std::string word = arg(0);
        int found = 0;
        for (uint32_t tid = 0x200; tid < 0xA000 && found < 40; ++tid) {
          const uint32_t ptr = GuestTextAddress(mem, tid);
          const auto* p = ptr ? mem->TranslateVirtual<const uint8_t*>(ptr) : nullptr;
          if (!p) continue;
          std::string raw;
          for (int i = 0; i < 400 && p[i]; ++i) raw += char(p[i]);
          if (word.empty() || raw.find(word) == std::string::npos) continue;
          std::string shown;
          for (unsigned char ch : raw)
            shown += ch >= 0x20 && ch < 0x7F ? std::string(1, char(ch)) : fmt::format("\\x{:02X}", ch);
          REXLOG_INFO("[test] text {:04X} at {:08X}: {}", tid, ptr, shown);
          ++found;
        }
        REXLOG_INFO("[test] findtext {}: {} found", word, found);
      } else if (c.verb == "findslot") {  // findslot <word>: text table slots whose string has it ('_' for spaces), ids or not
        // 4J's strings (the title prompt among them) sit in table slots no text id reaches.
        std::string word = arg(0);
        for (char& ch : word) if (ch == '_') ch = ' ';
        constexpr uint32_t kBankStarts = 0x825F76A8, kTablePtr = 0x825F77D0;
        const uint32_t table = ReadGuestU32(mem, kTablePtr);
        uint32_t slots = 0;
        for (uint32_t bank = 0; bank < 70; ++bank) slots = std::max(slots, ReadGuestU32(mem, kBankStarts + bank * 4) + 1024);
        slots = std::min<uint32_t>(slots, 0x20000);
        int found = 0;
        for (uint32_t slot = 0; table >= 0x40000000 && table < 0xA0000000 && slot < slots && found < 20; ++slot) {
          const uint32_t ptr = ReadGuestU32(mem, table + slot * 4);
          if (ptr < 0x30000000 || ptr >= 0xA0000000) continue;
          const auto* p = mem->TranslateVirtual<const char*>(ptr);
          std::string s;
          for (int i = 0; p && i < 120 && p[i]; ++i) s += p[i] >= 0x20 && p[i] < 0x7F ? p[i] : '.';
          if (s.find(word) == std::string::npos) continue;
          REXLOG_INFO("[test] slot {} (0x{:X}, offset 0x{:X}) at {:08X}: {}", slot, slot, slot * 4, ptr, s);
          ++found;
        }
        REXLOG_INFO("[test] findslot {}: table {:08X}, {} slots, {} found; bank 70 starts at slot {}", word, table, slots,
                    found, ReadGuestU32(mem, kBankStarts + 69 * 4));
      } else if (c.verb == "retext") {  // retext <string> <text...>: loaded strings that are exactly <string> ('_' for spaces) show <text>
        std::string text, want = arg(0);
        for (size_t i = 1; i < c.args.size(); ++i) text += (i > 1 ? " " : "") + c.args[i];
        for (char& ch : want) if (ch == '_') ch = ' ';
        for (char& ch : text) if (ch == '_') ch = ' ';
        for (uint32_t tid = 0x200; tid < 0xA000; ++tid) {
          const uint32_t ptr = GuestTextAddress(mem, tid);
          const auto* p = ptr ? mem->TranslateVirtual<const char*>(ptr) : nullptr;
          if (!p || (want != p && want + "\n" != p)) continue;
          REXLOG_INFO("[test] retext {:04X}: {}", tid, OverrideText(mem, tid, (text + "\n").c_str()) ? "done" : "failed");
        }
      } else if (c.verb == "killchrs") {  // killchrs <n> [bots|player]: the n nearest living guards (or simulants,
        // or this player) die from an explosion's damage, on the game thread (Bodies Stay / Start Armed tests)
        static uint32_t scratch = 0;
        if (!scratch) {
          scratch = mem->SystemHeapAlloc(32);
          PdDabsTestScratch(scratch);
        }
        const int mode = arg(1) == "bots"      ? 1
                         : arg(1) == "player"  ? 2
                         : arg(1) == "visible" ? 3
                         : arg(1) == "seen"    ? 4
                         : arg(1) == "spawned" ? 5
                                               : 0;
        PdDabsRequestKills(num(0, 1), mode);
        REXLOG_INFO("[test] killchrs {} {}", num(0, 1), arg(1));
      } else if (c.verb == "chrs") {  // chrs <tag>: how many chrs are alive, dead, fading (Bodies Stay tests)
        PdDabsLogChrs(arg(0).c_str());
      } else if (c.verb == "lookat") {  // lookat <chrnum|near|last> [deg]: face a chr (+deg more) (Bodies Stay shots)
        PdDabsLookAt(arg(0), c.args.size() > 1 ? float(std::atof(arg(1).c_str())) : 0.0f, arg(2) == "mirror");
      } else if (c.verb == "text") {  // text <hex tid> ...: each id's loaded string, bytes escaped
        for (const auto& a : c.args) {
          const uint32_t tid = uint32_t(std::strtoul(a.c_str(), nullptr, 16));
          const uint32_t ptr = GuestTextAddress(mem, tid);
          const auto* p = ptr ? mem->TranslateVirtual<const uint8_t*>(ptr) : nullptr;
          std::string s;
          for (int k = 0; p && k < 80 && p[k]; ++k) {
            s += p[k] >= 0x20 && p[k] < 0x7F ? std::string(1, char(p[k])) : fmt::format("\\x{:02X}", p[k]);
          }
          REXLOG_INFO("[test] text {:04X}: {}", tid, s);
        }
      } else if (c.verb == "findword") {  // findword <hex u32>: where the word is in the game image, with 6 words around
        const uint32_t want = uint32_t(std::strtoul(arg(0).c_str(), nullptr, 16));
        int found = 0;
        for (uint32_t a = 0x82000000; a < 0x826E0000 && found < 64; a += 4) {
          if (ReadGuestU32(mem, a) != want) continue;
          std::string around;
          for (int k = -4; k < 2; ++k) around += fmt::format(" {:08X}", ReadGuestU32(mem, a + uint32_t(k * 4)));
          REXLOG_INFO("[test] word {:08X}:{}", a, around);
          ++found;
        }
        REXLOG_INFO("[test] findword {}: {} found", arg(0), found);
      } else if (c.verb == "findmem") {  // findmem <ascii>: where the bytes are in the game image (0x82000000-0x82660000)
        const std::string word = arg(0);
        const auto* img = mem->TranslateVirtual<const uint8_t*>(0x82000000);
        int found = 0;
        for (uint32_t o = 0; img && !word.empty() && o + word.size() < 0x660000 && found < 20; ++o) {
          if (std::memcmp(img + o, word.data(), word.size()) != 0) continue;
          std::string around;
          for (int k = -16; k < 32; ++k) {
            const uint8_t ch = img[o + k];
            around += ch >= 0x20 && ch < 0x7F ? std::string(1, char(ch)) : std::string(".");
          }
          REXLOG_INFO("[test] mem {:08X}: {}", 0x82000000 + o, around);
          ++found;
        }
        REXLOG_INFO("[test] findmem {}: {} found", word, found);
      } else if (c.verb == "texttokens") {  // texttokens: the #...# button tokens in all loaded text, with counts
        std::map<std::string, int> tokens;
        std::map<std::string, uint32_t> example;
        for (uint32_t tid = 0x200; tid < 0xA000; ++tid) {
          const uint32_t ptr = GuestTextAddress(mem, tid);
          const auto* p = ptr ? mem->TranslateVirtual<const uint8_t*>(ptr) : nullptr;
          if (!p) continue;
          for (int i = 0; i < 1000 && p[i]; ++i) {
            if (p[i] != '#') continue;
            int j = i + 1;
            while (j < i + 12 && p[j] && p[j] != '#' && p[j] != '\n' && p[j] != ' ') ++j;
            if (p[j] == '#' && j > i + 1) {
              const std::string t(reinterpret_cast<const char*>(p + i), j - i + 1);
              if (!tokens[t]++) example[t] = tid;
              i = j;
            }
          }
        }
        for (const auto& [t, n] : tokens) REXLOG_INFO("[test] token {} x{} (e.g. text {:04X})", t, n, example[t]);
        REXLOG_INFO("[test] texttokens: {} kinds", tokens.size());
      } else if (c.verb == "log") {
        std::string text;
        for (const auto& a : c.args) text += a + " ";
#if defined(_WIN32)
        HWND hwnd = app->window() ? static_cast<HWND>(app->window()->GetNativeWindowHandle()) : nullptr;
        REXLOG_INFO("[test] {}(stage {}{})", text, ReadGuestU32(mem, kStageNum),
                    hwnd && GetForegroundWindow() == hwnd ? ", window in the foreground" : "");
#else
        REXLOG_INFO("[test] {}(stage {}{})", text, ReadGuestU32(mem, kStageNum),
                    app->HasWindowFocus() ? ", window in the foreground" : "");
#endif
      }
      if (test_next_ > now) break;
    }
  }

  static void DrawTitleVersion() {
    static bool in_film = false;
    static std::chrono::steady_clock::time_point film_start;
    static uint32_t last_stage = 0;
    static uint32_t film_stage = 0;
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    const uint32_t stage = ReadGuestU32(app->runtime()->memory(), kStageNum);
    if (stage != last_stage) {
      film_stage = last_stage == kStageTitle && menu_attract_ ? stage : 0;
      last_stage = stage;
      if (stage == kStageTitle) title_start_pressed_ = false;
    }
    // A key pressed during the logos (the title stage) skips the film and loads
    // the Institute straight from the title stage, which then looked like the
    // film (user, 2026-10-27): once START has been given, no label until the
    // title sequence comes round again, and never over the Institute.
    const bool film = REXCVAR_GET(pd_show_version) && menu_attract_ && !menu_mouse_active_ && stage != 0 &&
                      stage != kStageTitle && stage != kStageInstitute &&
                      stage == film_stage && !title_start_pressed_;
    if (!film) {
      in_film = false;
      return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (!in_film) {
      in_film = true;
      film_start = now;
    }
    const float seconds = std::chrono::duration<float>(now - film_start).count();
    const float fade = std::clamp((seconds - 1.0f) / 2.0f, 0.0f, 1.0f);
    if (fade <= 0.0f) return;
    ImGuiIO& io = ImGui::GetIO();
    const PictureRect pic = PicturePixels(io);  // inside the picture, not on a bar
    const float scale = pic.h / 720.0f;
    const float size = 15.0f * scale;
    const ImVec2 pos(pic.x + 16.0f * scale, pic.y + pic.h - size - 14.0f * scale);
    ImGui::GetForegroundDrawList()->AddText(ImGui::GetFont(), size, pos,
                                            IM_COL32(255, 255, 255, static_cast<int>(90.0f * fade)),
                                            "v" PD_VERSION);
  }

  // Players change their settings in the game's own menus, and no F-key
  // opens anything for them. enable_rexglue_menus (SDK, off by default)
  // turns the developer overlays back on, the F9 panel with them.
  static bool DeveloperMenusEnabled() {
    return rex::cvar::GetFlagByName("enable_rexglue_menus") == "true";
  }

  static void DrawPrivateMatchNotice() {
    static std::string text;
    static std::chrono::steady_clock::time_point shown_at;
    std::string fresh;
    if (rex::kernel::xam::netplay::TakeNotice(&fresh)) {
      text = fresh;
      shown_at = std::chrono::steady_clock::now();
    }
    if (text.empty()) return;
    // Long notices (a texture pack's description) stay longer: about 25 characters a second.
    const float kShowSeconds = std::max(4.0f, float(text.size()) / 25.0f);
    constexpr float kFadeSeconds = 0.6f;
    const float age =
        std::chrono::duration<float>(std::chrono::steady_clock::now() - shown_at).count();
    if (age > kShowSeconds + kFadeSeconds) {
      text.clear();
      return;
    }
    const float alpha = age <= kShowSeconds ? 1.0f : 1.0f - (age - kShowSeconds) / kFadeSeconds;
    ImGuiIO& io = ImGui::GetIO();
    const float scale = io.DisplaySize.y / 720.0f;
    ImFont* font = ImGui::GetFont();
    const float size = 22.0f * scale;
    // Wrapped to the screen (a long notice used to run off both sides).
    const float wrap = std::max(200.0f, io.DisplaySize.x - 160.0f * scale);
    const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, wrap, text.c_str());
    const ImVec2 pad(18.0f * scale, 10.0f * scale);
    const ImVec2 min((io.DisplaySize.x - extent.x) * 0.5f - pad.x, 40.0f * scale);
    const ImVec2 max(min.x + extent.x + pad.x * 2.0f, min.y + extent.y + pad.y * 2.0f);
    ImDrawList* draw = ImGui::GetForegroundDrawList();
    draw->AddRectFilled(min, max, IM_COL32(8, 16, 48, int(225 * alpha)), 6.0f * scale);
    draw->AddRect(min, max, IM_COL32(63, 208, 232, int(255 * alpha)), 6.0f * scale, 0,
                  1.5f * scale);
    draw->AddText(font, size, ImVec2(min.x + pad.x, min.y + pad.y),
                  IM_COL32(230, 245, 255, int(255 * alpha)), text.c_str(), nullptr, wrap);
  }

  // ---- Combat Simulator player pages --------------------------------------
  // Player Setup's three pages were split by where the game put them rather
  // than by what they do: Control carried the aiming settings *and* seven
  // things that are only drawn on the screen, while Player Options held four
  // more of the same kind. So the drawn ones all move to Player Options,
  // renamed HUD Options, and Control keeps the controls. The rows themselves
  // are the game's own - each one is copied whole, so it keeps its handler,
  // its setting bit and its text - only the lists they sit in are rebuilt.
  //
  // A Player Name row is added at the top of Player Setup, because that is
  // where someone looks to change who they are, and the Combat Simulator's
  // player list right beside it shows that name. It is the same row as
  // Settings > Online's, so there is one name everywhere.
  static constexpr uint32_t kSetupDef = 0x825DEAA4;      // Player Setup
  static constexpr uint32_t kSetupItems = 0x825DEA08;    // Character, Control, ...
  static constexpr int kSetupRowCount = 4;
  static constexpr uint32_t kControlDef = 0x825DDAD0;    // Control
  static constexpr uint32_t kControlItems = 0x825DD968;
  static constexpr uint32_t kHudDef = 0x825DD94C;        // Player Options -> HUD Options
  static constexpr uint32_t kHudItems = 0x825DD8E8;
  static constexpr int kHudOldRowCount = 4;              // radar and the highlights
  static constexpr uint32_t kSetupHudRowTid = 0x5022;    // "Player Options" -> "HUD Options"
  // Control's rows, in the order the game lists them.
  static constexpr int kCtrlKeep = 8;    // Control Style .. Y axis sensitivity
  static constexpr int kCtrlSeparator = 8;
  static constexpr int kCtrlHudFirst = 9;   // Sight on Screen
  static constexpr int kCtrlHudCount = 7;   // .. Show Crouch
  static constexpr int kCtrlBack = 16;

  static void CopyMenuItem(rex::memory::Memory* mem, uint32_t from, uint32_t to) {
    for (int w = 0; w < 5; ++w) WriteGuestU32(mem, to + uint32_t(w) * 4,
                                              ReadGuestU32(mem, from + uint32_t(w) * 4));
  }
  static void WriteMenuEnd(rex::memory::Memory* mem, uint32_t at) {
    WriteGuestU32(mem, at, 0x1D000000);
    for (int w = 1; w < 5; ++w) WriteGuestU32(mem, at + uint32_t(w) * 4, 0);
  }

  // ---- the Xbox "gamer card" prompt ----------------------------------------
  // Pages that list players - the Combat Simulator's Player Ranking tab and
  // the leaderboards - offered a Y button, "View Gamer Profile" on the console
  // and relabelled "View Player Info" here. There is no gamer card to open on
  // a PC, so the prompt is taken off the screen.
  //
  // The prompts come from a table of five word entries in the game's own data,
  // the last two words being the button's icon and its text; entries with no
  // icon already exist (icon 0), so clearing both words leaves the footer with
  // nothing to draw. Only the prompt goes: pressing Y still runs whatever the
  // game ran before.
  static constexpr uint32_t kGamerCardTid = 0x8C66;        // "View Gamer Profile"
  static constexpr uint32_t kPromptEntries[2] = {0x82603C04, 0x82603CCC};  // icon word
  static void PatchGamerCardPrompt() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    int cleared = 0;
    for (uint32_t icon_at : kPromptEntries) {
      if (ReadGuestU32(mem, icon_at + 4) != kGamerCardTid) continue;  // not that prompt
      WriteGuestU32(mem, icon_at, 0);      // no icon
      WriteGuestU32(mem, icon_at + 4, 0);  // no text
      ++cleared;
    }
    // The lobby's X prompt, "Invite Friends": the Invite Friends window still opens
    // on X (pad) or R (keyboard), only the footer no longer advertises it. Its text
    // ids are 0x8C55 and 0x8C65 (two strings, three entries in the table).
    int invites = 0;
    for (int i = 0; i < kPromptCount; ++i) {
      const uint32_t at = kPromptIcons + uint32_t(i) * 20;
      const uint32_t text = ReadGuestU32(mem, at + 4);
      if (text != 0x8C55 && text != 0x8C65) continue;
      WriteGuestU32(mem, at, 0);
      WriteGuestU32(mem, at + 4, 0);
      ++invites;
    }
    REXLOG_INFO("[menu_patch] invite friends prompt: {} entries cleared", invites);
    REXLOG_INFO("[menu_patch] player info prompt: {} of {} entries cleared", cleared,
                sizeof(kPromptEntries) / sizeof(kPromptEntries[0]));
  }

  static void PatchPlayerSetupMenus() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    if (setup_items_) return;
    auto* mem = app->runtime()->memory();
    auto* fd = app->runtime()->function_dispatcher();
    if (!fd) return;

    // Only rebuild pages that still look like the ones this was written for.
    const uint32_t ctrl_first = ReadGuestU32(mem, kControlItems) >> 24;
    const uint32_t hud_first = ReadGuestU32(mem, kHudItems) >> 24;
    const uint32_t setup_first = ReadGuestU32(mem, kSetupItems) >> 24;
    if (ctrl_first != 0x0C || hud_first != 0x09 || setup_first != 0x04 ||
        ReadGuestU32(mem, kControlItems + uint32_t(kCtrlBack) * 20 + 8) != 0x8C3F) {
      REXLOG_INFO("[menu_patch] player setup pages are not as expected; left alone");
      return;
    }

    const uint32_t heap = mem->SystemHeapAlloc(1024);
    if (!heap) return;
    const uint32_t control_items = heap;                 // 10 rows + end
    const uint32_t hud_items = control_items + 11 * 20;  // 12 rows + end
    const uint32_t setup_items = hud_items + 13 * 20;    // 5 rows + end

    // Control: the controls, then Back.
    uint32_t out = control_items;
    for (int i = 0; i < kCtrlKeep; ++i, out += 20) {
      CopyMenuItem(mem, kControlItems + uint32_t(i) * 20, out);
    }
    CopyMenuItem(mem, kControlItems + uint32_t(kCtrlSeparator) * 20, out);
    out += 20;
    CopyMenuItem(mem, kControlItems + uint32_t(kCtrlBack) * 20, out);
    WriteMenuEnd(mem, out + 20);

    // HUD Options: what is drawn around your gun, then what is drawn about
    // everything else (radar and the highlights, which were here already).
    out = hud_items;
    for (int i = 0; i < kCtrlHudCount; ++i, out += 20) {
      CopyMenuItem(mem, kControlItems + uint32_t(kCtrlHudFirst + i) * 20, out);
    }
    CopyMenuItem(mem, kControlItems + uint32_t(kCtrlSeparator) * 20, out);
    out += 20;
    for (int i = 0; i < kHudOldRowCount; ++i, out += 20) {
      CopyMenuItem(mem, kHudItems + uint32_t(i) * 20, out);
    }
    WriteMenuEnd(mem, out);

    // Player Setup: Player Name, then the pages as they were.
    const uint32_t name_label = fd->AllocateThunk(&PdOnlineRowLabel<0>, 0);
    const uint32_t name_handler = fd->AllocateThunk(&PdOnlineRowHandler<0>, 0);
    out = setup_items;
    if (name_label && name_handler) {
      WriteGuestU32(mem, out + 0, 0x0C000000);  // dropdown: the name, "Change name..."
      WriteGuestU32(mem, out + 4, 0);
      WriteGuestU32(mem, out + 8, name_label);
      WriteGuestU32(mem, out + 12, 0);
      WriteGuestU32(mem, out + 16, name_handler);
      out += 20;
    }
    for (int i = 0; i < kSetupRowCount; ++i, out += 20) {
      CopyMenuItem(mem, kSetupItems + uint32_t(i) * 20, out);
    }
    WriteMenuEnd(mem, out);

    // The page keeps its own name: the title now uses the same text as the row
    // that opens it, which TickLobbyLabels renames to "HUD Options".
    WriteGuestU32(mem, kHudDef + 4, kSetupHudRowTid);
    WriteGuestU32(mem, kControlDef + 8, control_items);
    WriteGuestU32(mem, kHudDef + 8, hud_items);
    WriteGuestU32(mem, kSetupDef + 8, setup_items);
    setup_items_ = setup_items;
    REXLOG_INFO("[menu_patch] player setup rebuilt: control 0x{:08X}, HUD 0x{:08X}, "
                "setup 0x{:08X}{}",
                control_items, hud_items, setup_items,
                (name_label && name_handler) ? "" : " - no Player Name row (thunks failed)");
  }

  static void PatchVideoOptionsMenu() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[menu_patch] runtime/memory not ready");
      return;
    }
    REXLOG_INFO("[menu_patch] starting");
    if (REXCVAR_GET(pd_dev_hotkeys)) ProbeMenuMemory();
    auto* mem = app->runtime()->memory();

    static bool already_installed = false;
    if (already_installed) {
      REXLOG_INFO("[menu_patch] already installed, ignoring");
      return;
    }

    // --- 1. all strings, written into writable scratch ---------------------
    // The handlers hand these back as char* for op 3, and the label thunks
    // return the label ones, so no string-table surgery is needed at all.
    // Game strings are "text\n\0", so match that exactly.
    {
      struct StrDef { uint32_t addr; const char* text; };
      const StrDef kStrings[] = {
          {kResOptionStrings + 0 * 16, "1280 x 720\n"},
          {kResOptionStrings + 1 * 16, "1920 x 1080\n"},
          {kResOptionStrings + 2 * 16, "2560 x 1440\n"},
          {kResOptionStrings + 3 * 16, "3840 x 2160\n"},
          {kStrWindowed, "Windowed\n"},
          {kStrFullscreen, "Fullscreen\n"},
          {kStrOff, "Off\n"},
          {kStrOn, "On\n"},
          {kLblResolution, "Resolution\n"},
          {kLblGameDisplay, "Game Display\n"},
          {kLblVsync, "Vsync\n"},
          {kLblShowFps, "Show FPS\n"},
          {kLblRenderScale, "Render Scale\n"},
          {kRenderScaleStrings + 0 * 16, "1x\n"},
          {kRenderScaleStrings + 1 * 16, "2x\n"},
          {kRenderScaleStrings + 2 * 16, "3x\n"},
          {kRenderScaleRestartStrings + 0 * 32, "1x (requires restart)\n"},
          {kRenderScaleRestartStrings + 1 * 32, "2x (requires restart)\n"},
          {kRenderScaleRestartStrings + 2 * 32, "3x (requires restart)\n"},
          {kLblUpscaling, "Upscaling\n"},
          {kUpscalingStrings + 0 * 16, "Off\n"},
          {kUpscalingStrings + 1 * 16, "FSR\n"},
          {kLblAspectRatio, "Aspect Ratio\n"},
          {kAspectStrings + 0 * 16, "16:9\n"},
          {kAspectStrings + 1 * 16, "4:3\n"},
          {kLblGamepadControls, "Gamepad\n"},  // box is fixed-width; longer clips
          {kLblPcControls, "PC Controls\n"},
          {kLblMouseSens, "Mouse Sensitivity\n"},
          {kLblInvertLook, "Invert Look\n"},
      };
      for (const StrDef& d : kStrings) {
        WriteGuestBytes(mem, d.addr, d.text, strlen(d.text) + 1);
      }
      // An ultrawide run's Resolution entries name the window it opens: the picture's
      // own shape at the entry's height (WindowWidthFor; the shape is fixed for the run).
      if (pd::uw::Active()) {
        for (int i = 0; i < kResCount; ++i) {
          const std::string s = fmt::format("{} x {}\n", WindowWidthFor(kResWidths[i], kResHeights[i]), kResHeights[i]);
          if (s.size() < 16) WriteGuestBytes(mem, kResOptionStrings + uint32_t(i) * 16, s.c_str(), s.size() + 1);
        }
      }
      if (!aspect_strings_) aspect_strings_ = mem->SystemHeapAlloc(kAspectStringsSize);
      if (aspect_strings_) {
        for (int i = 0; i < kAspectCount; ++i) {
          const std::string plain = std::string(kAspectNames[i]) + "\n";
          const std::string restart = std::string(kAspectNames[i]) + " (requires restart)\n";
          WriteGuestBytes(mem, aspect_strings_ + uint32_t(i) * 16, plain.c_str(), plain.size() + 1);
          WriteGuestBytes(mem, aspect_strings_ + kAspectCount * 16 + uint32_t(i) * 32, restart.c_str(),
                          restart.size() + 1);
          if (i >= 2) {
            const std::string plume = std::string(kAspectNames[i]) + " (needs Plume)\n";
            WriteGuestBytes(mem, aspect_strings_ + kAspectCount * 48 + uint32_t(i - 2) * 32, plume.c_str(),
                            plume.size() + 1);
          }
        }
      }
      if (!color_strings_) color_strings_ = mem->SystemHeapAlloc(64 + kColorLevels * 16);
      if (color_strings_) {
        WriteGuestBytes(mem, color_strings_, "Vivid Colours\n", 15);
        WriteGuestBytes(mem, color_strings_ + 32, "Black Level\n", 13);
        for (int i = 0; i < kColorLevels; ++i) {
          WriteGuestBytes(mem, color_strings_ + 64 + uint32_t(i) * 16, kColorLevelNames[i],
                          strlen(kColorLevelNames[i]) + 1);
        }
      }
      if (!gamma_strings_) gamma_strings_ = mem->SystemHeapAlloc(32 + kGammaLevels * 16);
      if (gamma_strings_) {
        WriteGuestBytes(mem, gamma_strings_, "Gamma\n", 7);
        for (int i = 0; i < kGammaLevels; ++i) {
          WriteGuestBytes(mem, gamma_strings_ + 32 + uint32_t(i) * 16, kGammaNames[i],
                          strlen(kGammaNames[i]) + 1);
        }
      }
      if (!bloom_label_) bloom_label_ = mem->SystemHeapAlloc(16);
      if (bloom_label_) WriteGuestBytes(mem, bloom_label_, "Bloom\n", 7);
      if (!sharp_strings_) sharp_strings_ = mem->SystemHeapAlloc(32 + kSharpLevels * 16);
      if (sharp_strings_) {
        WriteGuestBytes(mem, sharp_strings_, "Sharpness\n", 11);
        for (int i = 0; i < kSharpLevels; ++i) {
          WriteGuestBytes(mem, sharp_strings_ + 32 + uint32_t(i) * 16, kSharpLevelNames[i],
                          strlen(kSharpLevelNames[i]) + 1);
        }
      }
      if (!smooth_strings_) smooth_strings_ = mem->SystemHeapAlloc(32 + kSmoothLevels * 16);
      if (smooth_strings_) {
        WriteGuestBytes(mem, smooth_strings_, "Frame Rate (Experimental)\n", 27);
        for (int i = 0; i < kSmoothLevels; ++i)
          WriteGuestBytes(mem, smooth_strings_ + 32 + uint32_t(i) * 16, kSmoothNames[i], strlen(kSmoothNames[i]) + 1);
      }
      if (!deadzone_strings_) deadzone_strings_ = mem->SystemHeapAlloc(kStickStringsSize);
      if (deadzone_strings_) {
        WriteGuestBytes(mem, deadzone_strings_, "Right Stick Dead Zone\n", 23);
        WriteGuestBytes(mem, deadzone_strings_ + 32, "Left Stick Dead Zone\n", 22);
        WriteGuestBytes(mem, deadzone_strings_ + 64, "Right Stick Response\n", 22);
        WriteGuestBytes(mem, deadzone_strings_ + 96, "Left Stick Response\n", 21);
        WriteGuestBytes(mem, deadzone_strings_ + 128, "Stick Settings\n", 16);
      }
      if (!advanced_strings_) advanced_strings_ = mem->SystemHeapAlloc(kAdvancedLabels * kAdvancedLabelSize);
      if (advanced_strings_) {
        for (int i = 0; i < kAdvancedLabels; ++i) {
          const char* text = AdvancedLabel(i);
          WriteGuestBytes(mem, advanced_strings_ + uint32_t(i) * kAdvancedLabelSize, text, strlen(text) + 1);
        }
      }
      if (!api_strings_) api_strings_ = mem->SystemHeapAlloc(64 + 2 * 32);
      if (api_strings_) {
        WriteGuestBytes(mem, api_strings_, "Graphics API\n", 14);
        for (uint32_t i = 0; i < 2; ++i) {
          WriteGuestBytes(mem, api_strings_ + 32 + i * 16, kApiNames[i], strlen(kApiNames[i]) + 1);
          WriteGuestBytes(mem, api_strings_ + 64 + i * 32, kApiRestartNames[i], strlen(kApiRestartNames[i]) + 1);
        }
      }
      if (!bind_label_strings_.load()) {
        bind_label_strings_ = mem->SystemHeapAlloc(kBindRowSlots * kBindRowStride);
        bind_value_strings_ = mem->SystemHeapAlloc(kBindRowSlots * kBindRowStride);
      }
      for (int i = 0; i < kBindRowCount; ++i) {
        std::string label = BindRows()[i].label;
        label += "\n";
        WriteGuestBytes(mem, BindLabelStrings() + uint32_t(i) * kBindRowStride, label.c_str(),
                        label.size() + 1);
      }
      for (int i = 0; i < kBindOptionCount - 1; ++i) {
        WriteGuestBytes(mem, kBindOptionStrings + uint32_t(i) * kBindRowStride,
                        kBindOptionText[i], strlen(kBindOptionText[i]) + 1);
      }
    }

    // --- 2. register the native label + value handlers at guest addresses ---
    auto* fd = app->runtime()->function_dispatcher();
    if (!fd) {
      REXLOG_INFO("[menu_patch] no function dispatcher");
      return;
    }

    // Your Address in the lobby (see "Your Address" above).
    if (!address_strings_) {
      address_strings_ = mem->SystemHeapAlloc(32 + kAddressSlots * kAddressStride);
    }
    if (address_strings_ && ReadGuestU32(mem, kHostAddressItem) == kHostAddressItemWord) {
      const uint32_t label = fd->AllocateThunk(&PdHostAddressLabel, 0);
      const uint32_t handler = fd->AllocateThunk(&PdHostAddressHandler, 0);
      if (label && handler) {
        WriteGuestU32(mem, kHostAddressItem + 8, label);
        WriteGuestU32(mem, kHostAddressItem + 16, handler);
        REXLOG_INFO("[menu_patch] lobby: Your Address row installed at 0x{:08X}", kHostAddressItem);
      }
    } else {
      REXLOG_INFO("[menu_patch] lobby row 0x{:08X} is not the expected Quick Match row; "
                  "Your Address left out", kHostAddressItem);
    }

    // Match Type: Local / Host / Join (see PdMatchTypeHandler).
    if (ReadGuestU32(mem, kMatchTypeItem + 16) == kMatchTypeHandler &&
        (ReadGuestU32(mem, kMatchTypeItem + 8) & 0xFFFF) == kMatchTypeLabelTid) {
      const uint32_t match_type = fd->AllocateThunk(&PdMatchTypeHandler, 0);
      if (match_type) {
        static const char kJoined[] = "Joined Match";
        WriteGuestBytes(mem, kStrJoinedMatch, kJoined, sizeof(kJoined));
        WriteGuestU32(mem, kMatchTypeItem + 16, match_type);
        REXLOG_INFO("[menu_patch] Match Type: Host / Join Online Match (handler 0x{:08X})",
                    match_type);
      }
    } else {
      REXLOG_INFO("[menu_patch] Match Type row not found at 0x{:08X}; Quick Match left in",
                  kMatchTypeItem);
    }

    // Online page (see "Online page" above): four rows in a guest heap block.
    // The Settings lists get a row pointing at it further down.
    if (!online_dialog_) {
      const uint32_t heap = mem->SystemHeapAlloc(2048);
      if (heap) {
        online_strings_ = heap;
        const uint32_t items = heap + uint32_t(kOnlineRows) * kOnlineStride;
        match_type_scratch_ = heap + 2048 - 8;
        const uint32_t dlg = items + uint32_t(kOnlineRows + 1) * 20;
        PPCFunc* labels[kOnlineRows] = {};
        PPCFunc* handlers[kOnlineRows] = {};
        FillOnlineThunks(std::make_index_sequence<kOnlineRows>{}, labels, handlers);
        // Online Server (row 2) is not shown: there is no server yet, so it
        // only ever said "None - your own network". Its code stays for when
        // one is deployed; rows keep their numbers, so nothing else changes.
        static constexpr int kShownRows[] = {0, 1, 3};
        constexpr int kShown = int(sizeof(kShownRows) / sizeof(kShownRows[0]));
        bool ok = true;
        for (int i = 0; i < kShown && ok; ++i) {
          const int row = kShownRows[i];
          const uint32_t lbl = fd->AllocateThunk(labels[row], 0);
          const uint32_t hnd = fd->AllocateThunk(handlers[row], 0);
          ok = lbl && hnd;
          const uint32_t ia = items + uint32_t(i) * 20;
          WriteGuestU32(mem, ia + 0, 0x0C000000);
          WriteGuestU32(mem, ia + 4, 0);
          WriteGuestU32(mem, ia + 8, lbl);
          WriteGuestU32(mem, ia + 12, 0);
          WriteGuestU32(mem, ia + 16, hnd);
        }
        const uint32_t term = items + uint32_t(kShown) * 20;
        WriteGuestU32(mem, term + 0, 0x1D000000);
        for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
        WriteGuestU32(mem, dlg + 0, 0x01000000);
        WriteGuestU32(mem, dlg + 4, kOnlineTid);
        WriteGuestU32(mem, dlg + 8, items);
        for (int w = 3; w < 6; ++w) WriteGuestU32(mem, dlg + w * 4, 0);
        online_dialog_ = ok ? dlg : 0;
        REXLOG_INFO("[menu_patch] online dialog at 0x{:08X}{}", dlg,
                    ok ? "" : " - FAILED to allocate its thunks");
      }
    }

    // Multiplayer screen (see "Multiplayer" above): three rows in a guest heap
    // block. Match Type's Join Match opens it.
    if (!multiplayer_dialog_) {
      const uint32_t heap = mem->SystemHeapAlloc(1024);
      if (heap) {
        multiplayer_strings_ = heap;
        const uint32_t items = heap + uint32_t(kMultiplayerRows) * kMultiplayerStride;
        const uint32_t dlg = items + uint32_t(kMultiplayerRows + 1) * 20;
        PPCFunc* const labels[kMultiplayerRows] = {
            &PdMultiplayerRowLabel<0>, &PdMultiplayerRowLabel<1>};
        PPCFunc* const handlers[kMultiplayerRows] = {
            &PdMultiplayerRowHandler<0>, &PdMultiplayerRowHandler<1>};
        bool ok = true;
        for (int i = 0; i < kMultiplayerRows && ok; ++i) {
          const uint32_t lbl = fd->AllocateThunk(labels[i], 0);
          const uint32_t hnd = fd->AllocateThunk(handlers[i], 0);
          ok = lbl && hnd;
          const uint32_t ia = items + uint32_t(i) * 20;
          WriteGuestU32(mem, ia + 0, 0x04000000);  // selectable
          WriteGuestU32(mem, ia + 4, 0);
          WriteGuestU32(mem, ia + 8, lbl);
          WriteGuestU32(mem, ia + 12, 0);
          WriteGuestU32(mem, ia + 16, hnd);
        }
        const uint32_t term = items + uint32_t(kMultiplayerRows) * 20;
        WriteGuestU32(mem, term + 0, 0x1D000000);
        for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
        WriteGuestU32(mem, dlg + 0, 0x01000000);
        WriteGuestU32(mem, dlg + 4, 0x8CD1);  // "Multiplayer"
        WriteGuestU32(mem, dlg + 8, items);
        for (int w = 3; w < 6; ++w) WriteGuestU32(mem, dlg + w * 4, 0);
        multiplayer_dialog_ = ok ? dlg : 0;
        REXLOG_INFO("[menu_patch] multiplayer dialog at 0x{:08X}{}", dlg,
                    ok ? "" : " - FAILED to allocate its thunks");
      }
    }

    // Achievements list (see "Achievements list" above): one row per
    // achievement in a guest heap block, then the menu items that used to
    // call the Xbox dashboard are pointed at it.
    if (!achievements_dialog_) {
      const uint32_t heap = mem->SystemHeapAlloc(8192);
      if (heap) {
        achievements_strings_ = heap;
        const uint32_t items = heap + uint32_t(kAchievementRows) * kAchievementStride;
        const uint32_t dlg = items + uint32_t(kAchievementRows + 1) * 20;
        PPCFunc* labels[kAchievementRows] = {};
        PPCFunc* handlers[kAchievementRows] = {};
        FillAchievementThunks(std::make_index_sequence<kAchievementRows>{}, labels, handlers);
        bool ok = true;
        for (int i = 0; i < kAchievementRows && ok; ++i) {
          const uint32_t lbl = fd->AllocateThunk(labels[i], 0);
          const uint32_t hnd = fd->AllocateThunk(handlers[i], 0);
          ok = lbl && hnd;
          const uint32_t ia = items + uint32_t(i) * 20;
          WriteGuestU32(mem, ia + 0, 0x0C000000);
          WriteGuestU32(mem, ia + 4, 0);
          WriteGuestU32(mem, ia + 8, lbl);
          WriteGuestU32(mem, ia + 12, 0);
          WriteGuestU32(mem, ia + 16, hnd);
        }
        const uint32_t term = items + uint32_t(kAchievementRows) * 20;
        WriteGuestU32(mem, term + 0, 0x1D000000);
        for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
        WriteGuestU32(mem, dlg + 0, 0x01000000);
        WriteGuestU32(mem, dlg + 4, 0x8C15);  // "Achievements"
        WriteGuestU32(mem, dlg + 8, items);
        for (int w = 3; w < 6; ++w) WriteGuestU32(mem, dlg + w * 4, 0);
        achievements_dialog_ = ok ? dlg : 0;
        REXLOG_INFO("[menu_patch] achievements dialog at 0x{:08X} ({} achievements){}", dlg,
                    AchievementList().size(), ok ? "" : " - FAILED to allocate its thunks");
      }
      if (achievements_dialog_) {
        // The main menu's Achievements row (tid 0x8C15) and the Leaderboards
        // screen's own entry (0x8CDF) are selectable rows whose handler calls
        // XamShowAchievementsUI; give them the opens-a-dialog flag and our
        // dialog instead.
        constexpr uint32_t kSelectable = 0x04;
        int patched = 0;
        ForEachImageRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
          for (uint32_t a = region_addr; a + 20 <= region_addr + region_size; a += 4) {
            const uint32_t tid = ReadGuestU32(mem, a + 8);
            if (tid != 0x8C15 && tid != 0x8CDF) continue;
            if ((ReadGuestU32(mem, a) >> 24) != kSelectable) continue;
            const uint32_t flags = ReadGuestU32(mem, a + 4);
            const uint32_t handler = ReadGuestU32(mem, a + 16);
            if ((flags & 0xFF000000) || handler < 0x82000000 || handler >= 0x826E0000) continue;
            WriteGuestU32(mem, a + 4, flags | 0x4);  // opens a dialog
            WriteGuestU32(mem, a + 16, achievements_dialog_);
            REXLOG_INFO("[menu_patch]   Achievements item 0x{:08X} (tid {:04X}) -> the list "
                        "(was 0x{:08X}, flags {:08X})",
                        a, tid, handler, flags);
            ++patched;
          }
        });
        REXLOG_INFO("[menu_patch] Achievements: {} menu item(s) repointed", patched);
      }
    }

    // Server browser dialog (see "Server browser" above): 8 match rows, a
    // Refresh row, a terminator and the dialogdef, in a guest heap block.
    if (!browser_dialog_) {
      const uint32_t heap = mem->SystemHeapAlloc(4096);
      if (heap) {
        browser_strings_ = heap;                  // 9 rows x 160 bytes
        browser_word_ = heap + 1536;
        const uint32_t items = heap + 1600;       // 10 items x 20 bytes
        const uint32_t dlg = heap + 1824;         // 24 bytes
        PPCFunc* const labels[kBrowserRows + 1] = {
            &PdBrowserRowLabel<0>, &PdBrowserRowLabel<1>, &PdBrowserRowLabel<2>,
            &PdBrowserRowLabel<3>, &PdBrowserRowLabel<4>, &PdBrowserRowLabel<5>,
            &PdBrowserRowLabel<6>, &PdBrowserRowLabel<7>, &PdBrowserRowLabel<8>,
        };
        PPCFunc* const handlers[kBrowserRows + 1] = {
            &PdBrowserRowHandler<0>, &PdBrowserRowHandler<1>, &PdBrowserRowHandler<2>,
            &PdBrowserRowHandler<3>, &PdBrowserRowHandler<4>, &PdBrowserRowHandler<5>,
            &PdBrowserRowHandler<6>, &PdBrowserRowHandler<7>, &PdBrowserRowHandler<8>,
        };
        bool ok = true;
        for (int i = 0; i <= kBrowserRows && ok; ++i) {
          const uint32_t lbl = fd->AllocateThunk(labels[i], 0);
          const uint32_t hnd = fd->AllocateThunk(handlers[i], 0);
          ok = lbl && hnd;
          const uint32_t ia = items + uint32_t(i) * 20;
          WriteGuestU32(mem, ia + 0, 0x04000000);  // selectable: one press
          WriteGuestU32(mem, ia + 4, 0);
          WriteGuestU32(mem, ia + 8, lbl);
          WriteGuestU32(mem, ia + 12, 0);
          WriteGuestU32(mem, ia + 16, hnd);
        }
        const uint32_t term = items + uint32_t(kBrowserRows + 1) * 20;
        WriteGuestU32(mem, term + 0, 0x1D000000);
        for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
        WriteGuestU32(mem, dlg + 0, 0x01000000);
        WriteGuestU32(mem, dlg + 4, 0x8CC0);  // "Find Online Match" (renamed Quick Match)
        WriteGuestU32(mem, dlg + 8, items);
        for (int w = 3; w < 6; ++w) WriteGuestU32(mem, dlg + w * 4, 0);
        if (ok) browser_dialog_ = dlg;
        REXLOG_INFO("[menu_patch] server browser dialog at 0x{:08X}{}", dlg,
                    ok ? "" : " - FAILED to allocate its thunks");
      }
    }

    BuildExperimentalPage(mem, fd);
    BuildOtherPage(mem, fd);
    struct RowDef {
      const char* name;
      PPCFunc* label_fn;
      PPCFunc* handler_fn;
      uint32_t label_addr;   // filled in below
      uint32_t handler_addr;
    };
    // Settings > Graphics, top to bottom (menu clean-up, HANDOVER 4er): the screen (window
    // mode first, as resolution depends on it), its pace (Vsync, Frame Rate, which turns Vsync
    // off above the screen's rate, and Show FPS to see it), the picture's sharpness in the
    // order it is made (render, scale up, sharpen), the API; then two pages: Colour & Effects
    // (Vivid Colours, Black Level, Gamma, Bloom, Shield Shimmer; BuildOtherPage) and Texture
    // Packs. The game's own split-screen row moves to Display Interface as Screen Split.
    RowDef rows[] = {
        {"Game Display", &PdLabelGameDisplay, &PdGameDisplayMenuHandler, 0, 0},
        {"Resolution", &PdLabelResolution, &PdResolutionMenuHandler, 0, 0},
        {"Aspect Ratio", &PdLabelAspectRatio, &PdAspectRatioMenuHandler, 0, 0},
        {"Vsync", &PdLabelVsync, &PdVsyncMenuHandler, 0, 0},
        {"Frame Rate (Experimental)", &PdLabelFrameSmoothing, &PdFrameSmoothingMenuHandler, 0, 0},
        {"Show FPS", &PdLabelShowFps, &PdShowFpsMenuHandler, 0, 0},
        {"Render Scale", &PdLabelRenderScale, &PdRenderScaleMenuHandler, 0, 0},
        {"Upscaling", &PdLabelUpscaling, &PdUpscalingMenuHandler, 0, 0},
        {"Sharpness", &PdLabelSharpness, &PdSharpnessMenuHandler, 0, 0},
        {"Graphics API", &PdLabelApi, &PdApiMenuHandler, 0, 0},
    };
    for (RowDef& r : rows) {
      r.label_addr = fd->AllocateThunk(r.label_fn, 0);
      r.handler_addr = fd->AllocateThunk(r.handler_fn, 0);
      if (!r.label_addr || !r.handler_addr) {
        REXLOG_INFO("[menu_patch] FAILED to allocate thunks for \"{}\"", r.name);
        return;
      }
      REXLOG_INFO("[menu_patch] row \"{}\": label 0x{:08X} handler 0x{:08X}", r.name,
                  r.label_addr, r.handler_addr);
    }

    // The three Video Options dialogdefs (items pointer lives at +8).
    const uint32_t kDialogs[] = {0x825DA188, 0x825DA1A4, 0x825DA1FC};
    const uint32_t kTypeSpinner = 0x0C;
    const uint32_t kTypeEnd = 0x1D;
    already_installed = true;

    // Scratch: a large zero-filled run in the data section. NOT the
    // thunk-reserve region at 0x825BB934 - ProbeMenuMemory showed that maps
    // read-only (protect=0x1) and writing there faults, which is what killed
    // the first attempt. This region probes writable (protect=0x3).
    static uint32_t scratch = 0x82674620;

    for (uint32_t dlg : kDialogs) {
      uint32_t items = ReadGuestU32(mem, dlg + 8);
      if (items < 0x82000000 || items >= 0x826E0000) {
        REXLOG_INFO("[menu_patch] dlg 0x{:08X}: items ptr 0x{:08X} out of range, skipping", dlg,
                    items);
        continue;
      }

      // Count real items (stop at terminator).
      int count = 0;
      while (count < 32) {
        uint32_t type = ReadGuestU32(mem, items + count * 20) >> 24;
        if (type == kTypeEnd || type == 0) break;
        ++count;
      }

      // Our rows first, then the game's own, in their own order.
      uint32_t dest = scratch;
      int added = 0;
      for (const RowDef& r : rows) {
        uint32_t ni = dest + added * 20;
        WriteGuestU32(mem, ni + 0, kTypeSpinner << 24);
        WriteGuestU32(mem, ni + 4, 0);
        WriteGuestU32(mem, ni + 8, r.label_addr);
        WriteGuestU32(mem, ni + 12, 0);
        WriteGuestU32(mem, ni + 16, r.handler_addr);
        ++added;
      }
      // Colour & Effects (a page of its own; BuildOtherPage), then Texture Packs (BuildExperimentalPage;
      // "Experimental" until 4du), last of ours: rows that open pages go last, as on Gamepad Controls.
      static uint32_t colour_label = 0;
      if (colour_dialog_ && !colour_label) colour_label = fd->AllocateThunk(&PdOtherLabel<kOtherColourTitle>, 0);
      if (!colour_dialog_ || !colour_label) {
        // Vivid Colours, Black Level, Gamma, Bloom and Shield Shimmer live only on that page now.
        REXLOG_WARN("[menu_patch] Graphics: no Colour & Effects page (page {:08X}, label {:08X})",
                    colour_dialog_, colour_label);
      } else {
        const uint32_t ni = dest + added * 20;
        const uint32_t words[5] = {0x04000000, 0x00000004, colour_label, 0, colour_dialog_};
        for (int w = 0; w < 5; ++w) WriteGuestU32(mem, ni + uint32_t(w) * 4, words[w]);
        ++added;
      }
      if (exp_dialog_) {
        static uint32_t exp_label = 0;
        if (!exp_label) exp_label = fd->AllocateThunk(&PdExpLabel<kExpTitle>, 0);
        const uint32_t ni = dest + added * 20;
        const uint32_t words[5] = {0x04000000, 0x00000004, exp_label, 0, exp_dialog_};
        for (int w = 0; w < 5; ++w) WriteGuestU32(mem, ni + uint32_t(w) * 4, words[w]);
        ++added;
      }
      // The game's "2-Player Screen Split" row moves to Display Options as
      // "Screen Split" (BuildDisplayPages; user's request 2026-11-06): kept aside
      // here, not copied. Found by its handler: two of the three pages label it
      // with a text id (0x549B), not the label function (until 4er that copy
      // stayed, a second split row below Texture Packs in those lists' Graphics).
      int kept = 0;
      for (int i = 0; i < count; ++i) {
        const uint32_t label = ReadGuestU32(mem, items + i * 20 + 8);
        REXLOG_INFO("[menu_patch] dlg 0x{:08X}: game row {} label 0x{:08X}", dlg, i, label);
        if (label == kScreenSplitLabelFn || ((ReadGuestU32(mem, items + i * 20) >> 24) == kTypeSpinner &&
                                             ReadGuestU32(mem, items + i * 20 + 16) == kScreenSplitHandler)) {
          if (!screen_split_found_) {
            for (int w = 0; w < 5; ++w) screen_split_item_[w] = ReadGuestU32(mem, items + i * 20 + w * 4);
            screen_split_found_ = true;
          }
          continue;
        }
        for (int w = 0; w < 5; ++w) {
          WriteGuestU32(mem, dest + (added + kept) * 20 + w * 4,
                        ReadGuestU32(mem, items + i * 20 + w * 4));
        }
        ++kept;
      }
      count = kept;

      // Terminator.
      uint32_t te = dest + (count + added) * 20;
      WriteGuestU32(mem, te + 0, kTypeEnd << 24);
      for (int w = 1; w < 5; ++w) WriteGuestU32(mem, te + w * 4, 0);

      WriteGuestU32(mem, dlg + 8, dest);
      WriteGuestU32(mem, dlg + 4, kGraphicsTitleTid);  // the title as the row: "Graphics", not "Video Options"
      REXLOG_INFO("[menu_patch] dlg 0x{:08X}: {} item(s) at 0x{:08X} -> {} item(s) at 0x{:08X}",
                  dlg, count, items, count + added, dest);
      scratch = te + 20 + 16;  // bump, with padding
    }

    // --- 4. Settings menu: relabel "Control" and add a "PC Controls" page ----
    // Settings items are type 0x04 (submenu):
    //   type | flags | param2 = label | param3 = index | target dialogdef
    // A dialogdef is 6 words:
    //   type(0x01) | title | items | handler | flags | nextsibling
    // Several Settings dialogdefs share one item array, so relocate each unique
    // array once and repoint every dialogdef that referenced it.
    {
      const uint32_t kControlTid = 0x56B7;
      // A type-0x04 (submenu) item resolves param2 as a TEXT ID - unlike the
      // type-0x0C spinners, it will not call a function pointer. Feeding it a
      // thunk address makes the game resolve some unrelated string ("Game ...")
      // and drop rows whose lookup fails, which is why the label thunks did not
      // work here. So repurpose N64-era text ids that the XBLA build never
      // shows, pointing their table entries at our own labels (OverrideText).
      const uint32_t kGamepadTid = 0x566B;   // was "Controller Pak Menu"
      const uint32_t kPcCtrlTid = 0x5670;    // was "Controller Pak 1"
      const uint32_t kGraphicsTid = 0x5671;  // was "Controller Pak 2"
      const uint32_t kLayoutTid = 0x5672;    // was "Controller Pak 3"
      const uint32_t kInterfaceTid = 0x566D;  // was "Choose Controller Pak to Edit:"
      const uint32_t kUpdatesTid = 0x5673;    // was "Controller Pak 4"
      const uint32_t kOtherTid = 0x566C;      // was "Use this menu to delete game notes..."; Start-Up
      REXLOG_INFO("[menu_patch] label strings replaced: {} {} {} {} {} {} {}",
                  OverrideText(mem, kGamepadTid, "Gamepad Controls\n"),
                  OverrideText(mem, kPcCtrlTid, "Keyboard & Mouse\n"),
                  OverrideText(mem, kGraphicsTid, "Graphics\n"),
                  OverrideText(mem, kLayoutTid, "Button Layout\n"),
                  OverrideText(mem, kInterfaceTid, "Display Interface\n"),
                  OverrideText(mem, kUpdatesTid, "Check for Updates\n"),
                  OverrideText(mem, kOtherTid, kOtherLabels[kOtherTitle]));
      // Check for Updates: the last Settings row, a press row (no dialog flag)
      // whose handler opens the update box (HANDOVER 4bs).
      const uint32_t update_handler = fd->AllocateThunk(&PdCheckUpdatesHandler, 0);
      const uint32_t kTypeSubmenu = 0x04;

      uint32_t lbl_gamepad = fd->AllocateThunk(&PdLabelGamepadControls, 0);
      uint32_t lbl_pc = fd->AllocateThunk(&PdLabelPcControls, 0);
      uint32_t lbl_sens = fd->AllocateThunk(&PdLabelMouseSens, 0);
      uint32_t lbl_invert = fd->AllocateThunk(&PdLabelInvertLook, 0);
      uint32_t h_sens = fd->AllocateThunk(&PdMouseSensHandler, 0);
      uint32_t h_invert = fd->AllocateThunk(&PdInvertLookMenuHandler, 0);
      (void)lbl_gamepad;
      (void)lbl_pc;
      if (!lbl_sens || !lbl_invert || !h_sens || !h_invert) {
        REXLOG_INFO("[menu_patch] FAILED to allocate PC Controls thunks");
        return;
      }

      // Build the PC Controls item array: two spinner rows + terminator.
      uint32_t pc_items = scratch;
      struct SpinRow { uint32_t label; uint32_t handler; };
      std::vector<SpinRow> pc_rows = {{lbl_sens, h_sens}, {lbl_invert, h_invert}};
      // Scale with Zoom (issue #37): with the other mouse look rows.
      {
        const uint32_t lbl_zoom = fd->AllocateThunk(&PdOtherLabel<kOtherZoomScale>, 0);
        const uint32_t h_zoom = fd->AllocateThunk(&PdZoomLookScaleHandler, 0);
        if (lbl_zoom && h_zoom) {
          pc_rows.push_back({lbl_zoom, h_zoom});
        } else {
          REXLOG_WARN("[menu_patch] Keyboard & Mouse: no Scale with Zoom row");
        }
      }
      // Crouch Keys (issue #44): Hold / Toggle / One Key, under the Crouch and Full Crouch keys it
      // sets the behaviour of (the user, 2026-12-20; it was above the bindings).
      SpinRow crouch_row{};
      {
        const uint32_t lbl_crouch = fd->AllocateThunk(&PdOtherLabel<kOtherCrouchKeys>, 0);
        const uint32_t h_crouch = fd->AllocateThunk(&PdCrouchKeysHandler, 0);
        if (lbl_crouch && h_crouch) {
          crouch_row = {lbl_crouch, h_crouch};
        } else {
          REXLOG_WARN("[menu_patch] Keyboard & Mouse: no Crouch Keys row");
        }
      }

      // One row per binding, so the keyboard layout is visible in the game's own
      // menu rather than only in the config file.
      PPCFunc* const kBindLabelFns[kBindRowCount] = {
          &PdBindRowLabel<0>,  &PdBindRowLabel<1>, &PdBindRowLabel<2>,  &PdBindRowLabel<3>,
          &PdBindRowLabel<4>,  &PdBindRowLabel<5>, &PdBindRowLabel<6>,  &PdBindRowLabel<7>,
          &PdBindRowLabel<8>,  &PdBindRowLabel<9>, &PdBindRowLabel<10>, &PdBindRowLabel<11>,
          &PdBindRowLabel<12>, &PdBindRowLabel<13>, &PdBindRowLabel<14>, &PdBindRowLabel<15>,
          &PdBindRowLabel<16>, &PdBindRowLabel<17>,
      };
      PPCFunc* const kBindHandlerFns[kBindRowCount] = {
          &PdBindRowHandler<0>,  &PdBindRowHandler<1>,  &PdBindRowHandler<2>,
          &PdBindRowHandler<3>,  &PdBindRowHandler<4>,  &PdBindRowHandler<5>,
          &PdBindRowHandler<6>,  &PdBindRowHandler<7>,  &PdBindRowHandler<8>,
          &PdBindRowHandler<9>,  &PdBindRowHandler<10>, &PdBindRowHandler<11>,
          &PdBindRowHandler<12>, &PdBindRowHandler<13>, &PdBindRowHandler<14>,
          &PdBindRowHandler<15>, &PdBindRowHandler<16>, &PdBindRowHandler<17>,
      };
      for (int i = 0; i < kBindRowCount; ++i) {
        uint32_t lbl = fd->AllocateThunk(kBindLabelFns[i], 0);
        uint32_t hnd = fd->AllocateThunk(kBindHandlerFns[i], 0);
        if (!lbl || !hnd) {
          REXLOG_INFO("[menu_patch] FAILED to allocate thunks for binding row {}", i);
          return;
        }
        pc_rows.push_back({lbl, hnd});
        if (crouch_row.label && std::strcmp(BindRows()[i].cvar, "pd_key_full_crouch") == 0) {
          pc_rows.push_back(crouch_row);
          crouch_row = {};
        }
      }
      if (crouch_row.label) pc_rows.push_back(crouch_row);  // (no Full Crouch row: at the end)
      REXLOG_INFO("[menu_patch] PC Controls: {} row(s)", (int)pc_rows.size());

      int n = 0;
      for (const SpinRow& r : pc_rows) {
        uint32_t ia = pc_items + n * 20;
        WriteGuestU32(mem, ia + 0, kTypeSpinner << 24);
        WriteGuestU32(mem, ia + 4, 0);
        WriteGuestU32(mem, ia + 8, r.label);
        WriteGuestU32(mem, ia + 12, 0);
        WriteGuestU32(mem, ia + 16, r.handler);
        ++n;
      }
      // Mouse Sensitivity (row 0) is a slider, like Audio's volume rows
      // (PdMouseSensHandler).
      WriteGuestU32(mem, pc_items + 0, 0x08000000);
      WriteGuestU32(mem, pc_items + 4, 0x00100000);  // MENUITEMFLAG_SLIDER_ALTSIZE (value shown)
      WriteGuestU32(mem, pc_items + 12, kSensSteps);
      uint32_t pc_term = pc_items + n * 20;
      WriteGuestU32(mem, pc_term + 0, kTypeEnd << 24);
      for (int w = 1; w < 5; ++w) WriteGuestU32(mem, pc_term + w * 4, 0);
      scratch = pc_term + 20 + 16;

      // Build the PC Controls dialogdef.
      uint32_t pc_dlg = scratch;
      WriteGuestU32(mem, pc_dlg + 0, 0x01000000);
      WriteGuestU32(mem, pc_dlg + 4, 0x5670);  // title: the repurposed tid
      WriteGuestU32(mem, pc_dlg + 8, pc_items);
      WriteGuestU32(mem, pc_dlg + 12, 0);
      WriteGuestU32(mem, pc_dlg + 16, 0);
      WriteGuestU32(mem, pc_dlg + 20, 0);
      pc_controls_dialog_ = pc_dlg;
      scratch = pc_dlg + 24 + 16;
      REXLOG_INFO("[menu_patch] PC Controls dialog at 0x{:08X} (items 0x{:08X})", pc_dlg,
                  pc_items);

      // Find every Settings dialogdef: one whose item array holds a type-0x04
      // item labelled with the Control tid.
      std::map<uint32_t, uint32_t> relocated;  // old items -> new items
      int dialogs_patched = 0;
      ForEachImageRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
        for (uint32_t a = region_addr; a + 24 <= region_addr + region_size; a += 4) {
          if (ReadGuestU32(mem, a) != 0x01000000) continue;
          uint32_t items = ReadGuestU32(mem, a + 8);
          if (items < 0x82000000 || items >= 0x826E0000 - 20) continue;

          int count = 0;
          bool has_control = false;
          while (count < 24) {
            uint32_t w0 = ReadGuestU32(mem, items + count * 20);
            uint32_t type = w0 >> 24;
            if (type == kTypeEnd) break;
            if (type == 0) { count = -1; break; }
            if (type == kTypeSubmenu &&
                ReadGuestU32(mem, items + count * 20 + 8) == kControlTid) {
              has_control = true;
            }
            ++count;
          }
          if (count <= 0 || !has_control) continue;

          auto it = relocated.find(items);
          if (it == relocated.end()) {
            // Locate the Control row so PC Controls can go directly beneath it.
            // Appending at the end does not work: these arrays carry trailing
            // entries (a type-0x0B and a function-pointer type-0x04) after the
            // visible rows, and anything past them never renders.
            int ctrl_idx = -1;
            for (int i = 0; i < count; ++i) {
              uint32_t w0 = ReadGuestU32(mem, items + i * 20);
              if ((w0 >> 24) == kTypeSubmenu &&
                  ReadGuestU32(mem, items + i * 20 + 8) == kControlTid) {
                ctrl_idx = i;
                break;
              }
            }
            if (ctrl_idx < 0) continue;

            const uint32_t ctrl_flags = ReadGuestU32(mem, items + ctrl_idx * 20 + 4);
            const uint32_t ctrl_param3 = ReadGuestU32(mem, items + ctrl_idx * 20 + 12);

            // Does this array number its rows sequentially? If so the inserted
            // row has to be numbered too, and everything after it shifted.
            bool sequential = true;
            uint32_t base = ReadGuestU32(mem, items + 12);
            for (int i = 0; i < count; ++i) {
              if (ReadGuestU32(mem, items + i * 20 + 12) != base + uint32_t(i)) {
                sequential = false;
                break;
              }
            }

            // Only one Settings list (0x825DABB0) carries Cheats; the ones the
            // main menu and pause menu open leave it out, so the Cheats menu
            // could not be reached. Lists without it get a Cheats row beneath
            // Display, opening the game's own Cheats dialog.
            constexpr uint32_t kDisplayTid = 0x56B8;
            constexpr uint32_t kCheatsTid = 0x56B9;
            constexpr uint32_t kCheatsDialog = 0x825D69B4;
            // ... and an Online row under it, for the player name and whether
            // online play is on (see "Online page").
            const bool add_online = online_dialog_ != 0;

            // Settings reads: Audio, Graphics, Display Interface, Keyboard &
            // Mouse, Gamepad Controls, Online, Cheats (then Start-Up and Check for
            // Updates). Every list has them all: one (0x825DA9E8) had no Video row,
            // so it gets Graphics, the page the others open. Rows are recognised by
            // the screen they open (some lists label them through functions,
            // not text ids). Anything else keeps its place after them, and a
            // list's trailing entries (a type-0x0B and a function row, which
            // must stay last) are copied behind everything.
            constexpr uint32_t kAudioDialogs[2] = {0x825DA09C, 0x825DA11C};
            constexpr uint32_t kVideoDialogs[2] = {0x825DA188, 0x825DA1A4};
            std::vector<std::array<uint32_t, 5>> rows(count);
            for (int i = 0; i < count; ++i) {
              for (int w = 0; w < 5; ++w) rows[i][w] = ReadGuestU32(mem, items + i * 20 + w * 4);
            }
            int visible = 0;
            while (visible < count && (rows[visible][0] >> 24) == kTypeSubmenu) ++visible;
            enum { kAudio, kVideo, kDisplay, kPc, kControl, kOnline, kCheats, kSlots };
            std::array<int, kSlots> slot;
            slot.fill(-1);
            std::vector<int> others;
            for (int i = 0; i < visible; ++i) {
              const uint32_t label = rows[i][2];
              const uint32_t target = rows[i][4];
              if (target == kAudioDialogs[0] || target == kAudioDialogs[1]) {
                slot[kAudio] = i;
              } else if (target == kVideoDialogs[0] || target == kVideoDialogs[1]) {
                slot[kVideo] = i;
              } else if (label == kDisplayTid) {
                slot[kDisplay] = i;
              } else if (i == ctrl_idx) {
                slot[kControl] = i;
              } else if (target == kCheatsDialog) {
                slot[kCheats] = i;
              } else {
                others.push_back(i);
              }
            }
            std::vector<std::array<uint32_t, 5>> built;
            const uint32_t ref_flags = rows[ctrl_idx][1];
            for (int k = 0; k < kSlots; ++k) {
              if (k == kPc) {
                built.push_back({kTypeSubmenu << 24, ctrl_flags, kPcCtrlTid, ctrl_param3, pc_dlg});
                continue;
              }
              if (k == kOnline) {
                if (add_online) {
                  built.push_back({kTypeSubmenu << 24, ref_flags, kOnlineTid, ctrl_param3,
                                   online_dialog_});
                }
                continue;
              }
              if (k == kCheats && slot[kCheats] < 0) {
                built.push_back({kTypeSubmenu << 24, ref_flags, kCheatsTid, ctrl_param3, kCheatsDialog});
                continue;
              }
              if (k == kVideo && slot[kVideo] < 0) {
                built.push_back({kTypeSubmenu << 24, ref_flags, kGraphicsTid, ctrl_param3, kVideoDialogs[0]});
                continue;
              }
              if (slot[k] < 0) continue;
              auto row = rows[slot[k]];
              if (k == kVideo) row[2] = kGraphicsTid;
              if (k == kDisplay) row[2] = kInterfaceTid;
              if (k == kControl) row[2] = kGamepadTid;
              // Some lists name Cheats through a function that returns nothing
              // until a save has unlocked a cheat, hiding the row; the text id
              // always shows it.
              if (k == kCheats) row[2] = kCheatsTid;
              built.push_back(row);
            }
            for (int i : others) built.push_back(rows[i]);
            // Start-Up (BuildOtherPage), above Check for Updates.
            if (other_dialog_) built.push_back({kTypeSubmenu << 24, ref_flags, kOtherTid, ctrl_param3, other_dialog_});
            if (update_handler) built.push_back({kTypeSubmenu << 24, 0, kUpdatesTid, ctrl_param3, update_handler});
            for (int i = visible; i < count; ++i) built.push_back(rows[i]);

            const int out = int(built.size());
            uint32_t dest = mem->SystemHeapAlloc(uint32_t(out + 1) * 20);
            if (!dest) continue;
            for (int i = 0; i < out; ++i) {
              for (int w = 0; w < 5; ++w) WriteGuestU32(mem, dest + i * 20 + w * 4, built[i][w]);
            }
            if (sequential) {
              for (int i = 0; i < out; ++i) {
                WriteGuestU32(mem, dest + i * 20 + 12, base + uint32_t(i));
              }
            }
            uint32_t te2 = dest + out * 20;
            WriteGuestU32(mem, te2 + 0, kTypeEnd << 24);
            for (int w = 1; w < 5; ++w) WriteGuestU32(mem, te2 + w * 4, 0);
            relocated[items] = dest;
            it = relocated.find(items);

            REXLOG_INFO("[menu_patch]   array 0x{:08X} -> 0x{:08X} ({} -> {} rows, ctrl@{}, seq={})",
                        items, dest, count, out, ctrl_idx, sequential);
            for (int i = 0; i <= out; ++i) {
              REXLOG_INFO("[menu_patch]     [{}] {:08X} {:08X} {:08X} {:08X} {:08X}", i,
                          ReadGuestU32(mem, dest + i * 20 + 0),
                          ReadGuestU32(mem, dest + i * 20 + 4),
                          ReadGuestU32(mem, dest + i * 20 + 8),
                          ReadGuestU32(mem, dest + i * 20 + 12),
                          ReadGuestU32(mem, dest + i * 20 + 16));
            }
          }
          WriteGuestU32(mem, a + 8, it->second);

          ++dialogs_patched;
        }
      });
      if (scratch >= kResOptionStrings) {
        REXLOG_INFO("[menu_patch] WARNING scratch 0x{:08X} has reached the string block "
                    "at 0x{:08X} - labels will be corrupted", scratch, kResOptionStrings);
      }
      REXLOG_INFO("[menu_patch] Settings: {} dialog(s) repointed, {} unique item array(s)",
                  dialogs_patched, (int)relocated.size());
    }
    RemoveDeadConsoleRows();
    ArrangeControlsMenus();
    BuildDisplayPages();
    AddStartArmedRows();
    REXLOG_INFO("[menu_patch] done - now open Settings > Video");
  }

  // Help & Options drops Controls (the button layout picture) and reads How
  // To Play, Settings, Awards, Credits. The picture moves to Settings >
  // Gamepad Controls: its main-menu version already opens it from Control
  // Style, and every other version gets a Button Layout row above its last
  // row.
  static constexpr uint32_t kButtonLayoutDialog = 0x825D9FC4;
  static constexpr uint32_t kAwardsDialog = 0x825F91E0;
  static constexpr uint32_t kCreditsHandler = 0x82275C70;
  static constexpr uint32_t kGamepadOptionsTitle = 0x56C0;
  // Page titles as the Settings rows that open them (menu clean-up, HANDOVER 4er): the
  // repurposed text ids the Settings patch points at "Graphics", "Display Interface" and
  // "Gamepad Controls" (OverrideText), in place of the game's "Video Options", "Display
  // Options" and "Control Options". Written after the pages are found by their old titles.
  static constexpr uint32_t kGraphicsTitleTid = 0x5671;
  static constexpr uint32_t kInterfaceTitleTid = 0x566D;
  static constexpr uint32_t kGamepadTitleTid = 0x566B;

  static void ArrangeControlsMenus() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    constexpr uint32_t kTypeEnd = 0x1D;
    constexpr uint32_t kLayoutTid = 0x5672;  // "Button Layout" (see the Settings patch)
    // The dead zone sliders' label and handler thunks.
    auto* fd = app->runtime()->function_dispatcher();
    const uint32_t dz_right_label = fd ? fd->AllocateThunk(&PdLabelDeadZoneRight, 0) : 0;
    const uint32_t dz_left_label = fd ? fd->AllocateThunk(&PdLabelDeadZoneLeft, 0) : 0;
    const uint32_t dz_right = fd && dz_right_label ? fd->AllocateThunk(&PdDeadZoneHandler<true>, 0) : 0;
    const uint32_t dz_left = fd && dz_left_label ? fd->AllocateThunk(&PdDeadZoneHandler<false>, 0) : 0;
    const uint32_t rs_right_label = fd ? fd->AllocateThunk(&PdLabelResponseRight, 0) : 0;
    const uint32_t rs_left_label = fd ? fd->AllocateThunk(&PdLabelResponseLeft, 0) : 0;
    const uint32_t rs_right = fd ? fd->AllocateThunk(&PdResponseHandler<true>, 0) : 0;
    const uint32_t rs_left = fd ? fd->AllocateThunk(&PdResponseHandler<false>, 0) : 0;
    const uint32_t stick_label = fd ? fd->AllocateThunk(&PdLabelStickSettings, 0) : 0;
    // Stick Settings (issues #23, #26): the controller stick sliders on a page
    // of their own, opened from every Control Options screen, which had no room
    // for four two-line sliders. Like Keyboard & Mouse: the rows, then the
    // dialogdef {0x01000000, title, items, 0, 0, 0}; the title is the label thunk.
    // Slider rows as Mouse Sensitivity's: type 0x08, value shown (0x00100000),
    // the number of steps at +12.
    uint32_t stick_dialog = 0;
    if (deadzone_strings_ && dz_right && dz_left && rs_right_label && rs_left_label && rs_right && rs_left &&
        stick_label) {
      const std::array<std::array<uint32_t, 5>, 4> rows = {{
          {0x08000000, 0x00100000, dz_right_label, uint32_t(kDeadZoneOriginal), dz_right},
          {0x08000000, 0x00100000, dz_left_label, uint32_t(kDeadZoneOriginal), dz_left},
          {0x08000000, 0x00100000, rs_right_label, uint32_t(kResponseMax - kResponseOriginal), rs_right},
          {0x08000000, 0x00100000, rs_left_label, uint32_t(kResponseMax - kResponseOriginal), rs_left},
      }};
      const uint32_t items = mem->SystemHeapAlloc(uint32_t(rows.size() + 1) * 20 + 24);
      if (items) {
        for (size_t i = 0; i < rows.size(); ++i)
          for (int w = 0; w < 5; ++w) WriteGuestU32(mem, items + uint32_t(i) * 20 + w * 4, rows[i][w]);
        const uint32_t term = items + uint32_t(rows.size()) * 20;
        WriteGuestU32(mem, term, kTypeEnd << 24);
        for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
        stick_dialog = term + 20;
        const uint32_t dialog_words[6] = {0x01000000, stick_label, items, 0, 0, 0};
        for (int w = 0; w < 6; ++w) WriteGuestU32(mem, stick_dialog + w * 4, dialog_words[w]);
        stick_dialog_ = stick_dialog;
        REXLOG_INFO("[menu_patch] Stick Settings dialog at 0x{:08X} (items 0x{:08X})", stick_dialog, items);
      }
    }
    // Advanced Control (the title update's Advanced Control Options, re-created):
    // five checkboxes (type 0x09) in the update's order - Southpaw, Legacy, Secondary
    // Fire Reset, Swap Triggers, Lock Sight (HANDOVER 4df) - and the Aim Sensitivity
    // slider (type 0x08, value shown, kAimSensSteps steps), built the same way.
    uint32_t advanced_dialog = 0;
    const uint32_t adv_row_label = fd ? fd->AllocateThunk(&PdLabelAdvanced<0>, 0) : 0;
    if (advanced_strings_ && fd && adv_row_label) {
      constexpr int kRows = 6;
      PPCFunc* const kLabels[kRows] = {&PdLabelAdvanced<2>, &PdLabelAdvanced<3>, &PdLabelAdvanced<4>,
                                       &PdLabelAdvanced<5>, &PdLabelAdvanced<7>, &PdLabelAdvanced<6>};
      PPCFunc* const kHandlers[kRows] = {&PdAdvancedCheckbox<2>, &PdAdvancedCheckbox<3>, &PdAdvancedCheckbox<4>,
                                         &PdAdvancedCheckbox<5>, &PdAdvancedCheckbox<7>, &PdAimSensHandler};
      const uint32_t title = fd->AllocateThunk(&PdLabelAdvanced<1>, 0);
      const uint32_t items = mem->SystemHeapAlloc((kRows + 1) * 20 + 24);
      bool ok = title && items;
      for (int i = 0; ok && i < kRows; ++i) {
        const uint32_t label = fd->AllocateThunk(kLabels[i], 0);
        const uint32_t handler = fd->AllocateThunk(kHandlers[i], 0);
        ok = label && handler;
        const bool slider = i == kRows - 1;
        const uint32_t row[5] = {slider ? 0x08000000u : 0x09000000u, slider ? 0x00100000u : 0u, label,
                                 slider ? kAimSensSteps : 0u, handler};
        for (int w = 0; ok && w < 5; ++w) WriteGuestU32(mem, items + uint32_t(i) * 20 + w * 4, row[w]);
      }
      if (ok) {
        const uint32_t term = items + uint32_t(kRows) * 20;
        WriteGuestU32(mem, term, kTypeEnd << 24);
        for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
        advanced_dialog = term + 20;
        const uint32_t dialog_words[6] = {0x01000000, title, items, 0, 0, 0};
        for (int w = 0; w < 6; ++w) WriteGuestU32(mem, advanced_dialog + w * 4, dialog_words[w]);
        advanced_dialog_ = advanced_dialog;
        REXLOG_INFO("[menu_patch] Advanced Control dialog at 0x{:08X} (items 0x{:08X})", advanced_dialog, items);
      }
    }
    const uint32_t vib_label = advanced_strings_ && fd ? fd->AllocateThunk(&PdLabelAdvanced<8>, 0) : 0;
    const uint32_t vib_handler = fd ? fd->AllocateThunk(&PdAdvancedCheckbox<8>, 0) : 0;
    int help = 0, layout = 0;
    std::map<uint32_t, uint32_t> relocated;
    ForEachImageRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      for (uint32_t a = region_addr; a + 24 <= region_addr + region_size; a += 4) {
        if (ReadGuestU32(mem, a) != 0x01000000) continue;
        const uint32_t items = ReadGuestU32(mem, a + 8);
        if (items < 0x82000000 || items >= 0x826E0000 - 20) continue;
        std::vector<std::array<uint32_t, 5>> rows;
        bool bad = false;
        while (rows.size() < 24) {
          std::array<uint32_t, 5> r;
          for (int w = 0; w < 5; ++w) r[w] = ReadGuestU32(mem, items + uint32_t(rows.size()) * 20 + w * 4);
          if ((r[0] >> 24) == kTypeEnd) break;
          if ((r[0] >> 24) == 0) { bad = true; break; }
          rows.push_back(r);
        }
        if (bad || rows.empty()) continue;
        auto find = [&](auto pred) {
          for (size_t i = 0; i < rows.size(); ++i) if (pred(rows[i])) return int(i);
          return -1;
        };
        const int controls = find([](auto& r) { return r[4] == kButtonLayoutDialog; });
        const int awards = find([](auto& r) { return r[4] == kAwardsDialog; });
        const int credits = find([](auto& r) { return r[4] == kCreditsHandler; });

        // Help & Options (in place: it only shrinks).
        if (controls >= 0 && awards >= 0 && !relocated.count(items)) {
          relocated[items] = items;
          std::vector<std::array<uint32_t, 5>> built;
          for (size_t i = 0; i < rows.size(); ++i) {
            if (int(i) == controls || int(i) == awards) continue;
            if (int(i) == credits) built.push_back(rows[awards]);
            built.push_back(rows[i]);
          }
          if (credits < 0) built.push_back(rows[awards]);
          for (size_t i = 0; i < built.size(); ++i)
            for (int w = 0; w < 5; ++w) WriteGuestU32(mem, items + uint32_t(i) * 20 + w * 4, built[i][w]);
          const uint32_t term = items + uint32_t(built.size()) * 20;
          WriteGuestU32(mem, term, kTypeEnd << 24);
          for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
          ++help;
          REXLOG_INFO("[menu_patch] Help & Options array 0x{:08X}: Controls removed, Awards "
                      "before Credits ({} rows)", items, built.size());
          continue;
        }

        // Gamepad option screens: a Button Layout row where there is no way to
        // the picture yet, and the Stick Settings row (issues #23, #26), above
        // the last row.
        if (ReadGuestU32(mem, a + 4) != kGamepadOptionsTitle) continue;
        auto it = relocated.find(items);
        if (it == relocated.end()) {
          std::vector<std::array<uint32_t, 5>> built(rows.begin(), rows.end() - 1);
          // Vibration (a checkbox, type 0x09), after the game's own options.
          if (vib_label && vib_handler) built.push_back({0x09000000, 0, vib_label, 0, vib_handler});
          if (controls < 0) built.push_back({0x04000000, 0x00000004, kLayoutTid, 0, kButtonLayoutDialog});
          // A row that opens a page, as Button Layout's.
          if (stick_dialog) built.push_back({0x04000000, 0x00000004, stick_label, 0, stick_dialog});
          if (advanced_dialog) built.push_back({0x04000000, 0x00000004, adv_row_label, 0, advanced_dialog});
          built.push_back(rows.back());
          const uint32_t dest = mem->SystemHeapAlloc(uint32_t(built.size() + 1) * 20);
          if (!dest) continue;
          for (size_t i = 0; i < built.size(); ++i)
            for (int w = 0; w < 5; ++w) WriteGuestU32(mem, dest + uint32_t(i) * 20 + w * 4, built[i][w]);
          const uint32_t term = dest + uint32_t(built.size()) * 20;
          WriteGuestU32(mem, term, kTypeEnd << 24);
          for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
          it = relocated.emplace(items, dest).first;
          REXLOG_INFO("[menu_patch] Gamepad options array 0x{:08X} -> 0x{:08X}: {}{}Stick Settings row added",
                      items, dest, vib_label && vib_handler ? "Vibration, " : "",
                      controls < 0 ? "Button Layout and " : "");
        }
        WriteGuestU32(mem, a + 8, it->second);
        WriteGuestU32(mem, a + 4, kGamepadTitleTid);  // "Gamepad Controls", as its Settings row
        ++layout;
      }
    });
    REXLOG_INFO("[menu_patch] Help & Options: {} list(s) arranged; Button Layout in {} gamepad "
                "screen(s)", help, layout);
  }

  // Help & Options > Reinstall Extras reinstalls the Xbox 360 dashboard theme,
  // gamer pictures and avatar awards. None of that exists here: the page holds
  // one row ("Reinstall Avatar Award 1") that does nothing and drops straight
  // back. The row is taken out of every menu that carries it.
  //
  // The row is found by the dialog it opens (+16), not by its label: unlike
  // the Settings rows, these carry a label *thunk* at +8 (0x82276920), so
  // there is no text id to match. The dialog is located by its title tid.
  //
  // Removing shrinks the array, so unlike the Settings patch this rewrites in
  // place: the rows after it move up and a new terminator goes at the end.
  // Rows whose param (+12) numbers them sequentially are renumbered.
  static void RemoveDeadConsoleRows() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    constexpr uint32_t kReinstallTid = 0x8CA8;
    constexpr uint32_t kTypeEnd = 0x1D;

    // The Reinstall Extras dialogdef: {0x01000000, title tid, items, 0, 0, 0}.
    uint32_t reinstall_dialog = 0;
    ForEachImageRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      for (uint32_t a = region_addr; a + 24 <= region_addr + region_size; a += 4) {
        if (ReadGuestU32(mem, a) == 0x01000000 && ReadGuestU32(mem, a + 4) == kReinstallTid) {
          reinstall_dialog = a;
        }
      }
    });
    if (!reinstall_dialog) {
      REXLOG_INFO("[menu_patch] Reinstall Extras dialog not found; menus left as they are");
      return;
    }
    REXLOG_INFO("[menu_patch] Reinstall Extras dialog at 0x{:08X}", reinstall_dialog);
    int removed = 0;
    std::map<uint32_t, bool> seen;  // one pass per item array, however many dialogs share it
    ForEachImageRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      for (uint32_t a = region_addr; a + 24 <= region_addr + region_size; a += 4) {
        if (ReadGuestU32(mem, a) != 0x01000000) continue;
        const uint32_t items = ReadGuestU32(mem, a + 8);
        if (items < 0x82000000 || items >= 0x826E0000 - 20) continue;
        if (seen.count(items)) continue;

        int count = 0, row = -1;
        while (count < 24) {
          const uint32_t type = ReadGuestU32(mem, items + count * 20) >> 24;
          if (type == kTypeEnd) break;
          if (type == 0) { count = -1; break; }
          if (ReadGuestU32(mem, items + count * 20 + 16) == reinstall_dialog) row = count;
          ++count;
        }
        if (count <= 0 || row < 0) continue;
        seen[items] = true;

        bool sequential = true;
        const uint32_t base = ReadGuestU32(mem, items + 12);
        for (int i = 0; i < count; ++i) {
          if (ReadGuestU32(mem, items + i * 20 + 12) != base + uint32_t(i)) {
            sequential = false;
            break;
          }
        }
        for (int i = row; i + 1 < count; ++i) {
          for (int w = 0; w < 5; ++w) {
            WriteGuestU32(mem, items + i * 20 + w * 4,
                          ReadGuestU32(mem, items + (i + 1) * 20 + w * 4));
          }
        }
        const int out = count - 1;
        if (sequential) {
          for (int i = 0; i < out; ++i) WriteGuestU32(mem, items + i * 20 + 12, base + uint32_t(i));
        }
        const uint32_t term = items + out * 20;
        WriteGuestU32(mem, term + 0, kTypeEnd << 24);
        for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + w * 4, 0);
        ++removed;
        REXLOG_INFO("[menu_patch] Reinstall Extras removed from array 0x{:08X} (row {} of {})",
                    items, row, count);
      }
    });
    REXLOG_INFO("[menu_patch] Reinstall Extras: {} menu(s) cleaned", removed);
  }

  // TEMP_MENU_SCAN: dump the whole guest static image (code+rodata+data+bss)
  // to a file so it can be analysed offline in Python without a rebuild cycle
  // per hypothesis. The thing we're hunting - a static array of N64-style
  // `struct menuitem` (whose last field is a handler function pointer) -
  // should show up as a run of valid code pointers at a constant stride.
  static void DebugDumpStaticImage() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[image_dump] runtime/memory not ready");
      return;
    }
    auto* mem = app->runtime()->memory();
    const uint32_t kImageStart = 0x82000000;
    const uint32_t kImageEnd = 0x826E0000;
    uint8_t* p = mem->TranslateVirtual<uint8_t*>(kImageStart);
    if (!p) {
      REXLOG_INFO("[image_dump] could not translate image base");
      return;
    }
    FILE* f = fopen("guest_image.bin", "wb");
    if (!f) {
      REXLOG_INFO("[image_dump] could not open guest_image.bin");
      return;
    }
    size_t len = kImageEnd - kImageStart;
    fwrite(p, 1, len, f);
    fclose(f);
    REXLOG_INFO("[image_dump] wrote guest_image.bin ({} bytes, base 0x{:08X})", len, kImageStart);
  }

  static void DebugScanForFilenameStrings() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) {
      REXLOG_INFO("[filename_scan] runtime/memory not ready");
      return;
    }
    auto* mem = app->runtime()->memory();

    static const char* kNeedles[] = {
        "XStr_Original.cmp", "XStr_Original", "XStr", ".cmp", "Original.cmp",
    };

    int hits = 0;
    ForEachCommittedRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      uint8_t* host = mem->TranslateVirtual<uint8_t*>(region_addr);
      if (!host) return;
      for (const char* needle : kNeedles) {
        size_t needle_len = strlen(needle);
        if (needle_len > region_size) continue;
        size_t limit = region_size - needle_len;
        for (size_t off = 0; off <= limit; ++off) {
          if (memcmp(host + off, needle, needle_len) == 0) {
            uint32_t hit_addr = region_addr + static_cast<uint32_t>(off);
            REXLOG_INFO("[filename_scan] HIT \"{}\" at 0x{:08X}", needle, hit_addr);
            uint32_t dump_start = hit_addr >= 32 ? hit_addr - 32 : 0;
            for (uint32_t a = dump_start; a < hit_addr + 32; a += 16) {
              uint8_t* row = mem->TranslateVirtual<uint8_t*>(a);
              std::string words, ascii;
              for (int k = 0; k < 16; k += 4) {
                uint32_t w = (uint32_t(row[k]) << 24) | (uint32_t(row[k + 1]) << 16) |
                             (uint32_t(row[k + 2]) << 8) | uint32_t(row[k + 3]);
                words += fmt::format("{:08X} ", w);
              }
              for (int k = 0; k < 16; ++k) {
                ascii += (row[k] >= 0x20 && row[k] < 0x7f) ? static_cast<char>(row[k]) : '.';
              }
              REXLOG_INFO("[filename_scan]   0x{:08X}: {} | {}", a, words, ascii);
            }
            hits++;
          }
        }
      }
    });
    REXLOG_INFO("[filename_scan] Done. {} hits.", hits);

    // TEMP_MENU_SCAN: the actual load call site found via static analysis
    // (perfect_dark_recomp.13.cpp:63030-63067, inside the function containing
    // loc_8226C704) passes r3=0x82652968 to sub_82254838 right alongside
    // r4=0x8201955C ("XStr_Original.cmp"). Dump it directly to see what kind
    // of string/value it is - likely a resource-category name paired with
    // the filename.
    for (uint32_t addr : {0x82652968u}) {
      uint8_t* p = mem->TranslateVirtual<uint8_t*>(addr);
      if (!p) {
        REXLOG_INFO("[filename_scan] 0x{:08X}: unreadable", addr);
        continue;
      }
      std::string ascii;
      for (int k = 0; k < 64; ++k) {
        ascii += (p[k] >= 0x20 && p[k] < 0x7f) ? static_cast<char>(p[k]) : '.';
      }
      REXLOG_INFO("[filename_scan] 0x{:08X} (64 bytes): {}", addr, ascii);
    }
  }

  static void SavePcSettings() {
    PerfectDarkApp* app = current_instance_;
    if (!app || app->config_path().empty()) {
      return;
    }
    // SaveConfig writes every cvar that differs from its default, which would
    // include the built-in online server address applied at startup. That is
    // this build's address, not a choice the player made: writing it into
    // perfect_dark.toml would freeze it there and a later build's server would
    // never be used. It is taken back out for the duration of the save.
    const std::string relay = rex::cvar::GetFlagByName("net_relay_server");
    const bool built_in = !relay.empty() && relay == kOnlineServer;
    if (built_in) rex::cvar::SetFlagByName("net_relay_server", "");
    // The same for resolution_scale: this run set it from Render Scale, and
    // only what the file itself held (a hand-edited value, or nothing) goes back.
    const std::string running_scale = std::to_string(running_render_scale_);
    if (render_scale_set_) {
      for (int i = 0; i < 3; ++i) {
        rex::cvar::SetFlagByName(kSdkScaleKeys[i], config_scale_values_[i].empty() ? std::string("1")
                                                                                   : config_scale_values_[i]);
      }
    }
    // A Language chosen during a mission is written for the next start but not
    // set under the running game (see "Language").
    if (pending_language_) {
      rex::cvar::SetFlagByName("user_language", std::to_string(pending_language_));
    }
    // Plume's gpu = d3d12 / vulkan is this run's, not the player's: the file keeps theirs.
    if (gpu_forced_) rex::cvar::SetFlagByName("gpu", config_gpu_);
    rex::cvar::SaveConfig(app->config_path());
    if (gpu_forced_) rex::cvar::SetFlagByName("gpu", forced_gpu_);
    if (pending_language_) {
      rex::cvar::SetFlagByName("user_language", std::to_string(running_language_));
    }
    if (render_scale_set_) {
      for (const char* key : kSdkScaleKeys) rex::cvar::SetFlagByName(key, running_scale);
    }
    if (built_in) rex::cvar::SetFlagByName("net_relay_server", relay);
  }

  // ---- Render Scale (Settings > Video; HANDOVER 4ai) ------------------------
  // The internal rendering sharpness, as a multiple of the Xbox's 1280 x 720:
  // 1x, 2x or 3x (pd_render_scale, default 1x). It sizes the emulated GPU's
  // memory when the GPU starts, so it is applied in OnPreSetup and a change
  // needs a restart: from the front end the game restarts itself at once;
  // during a mission or a networked match it waits for the next start. The
  // scales other than the one running read "(requires restart)".
  //
  // There was an Auto choice (by display height and GPU, 4ai); a tester found
  // it confusing next to Resolution, so the user had it removed (2026-10-25,
  // HANDOVER 4aq). An old "auto" in perfect_dark.toml now means 1x.
  // The SDK's own scale settings. Render Scale (pd_render_scale) alone sets the
  // scale: all three follow it every run (issue #18: Plume reads only
  // resolution_scale, Classic the per-axis ones whenever resolution_scale is 1,
  // so a stray line in the file could make the two disagree). The file keeps
  // whatever lines it had (SavePcSettings).
  static constexpr const char* kSdkScaleKeys[3] = {"resolution_scale", "draw_resolution_scale_x",
                                                   "draw_resolution_scale_y"};
  static inline std::string config_scale_values_[3];  // each key's line in the file, if any
  static inline bool render_scale_set_ = false;        // this run chose resolution_scale
  static inline int running_render_scale_ = 0;         // what this run renders at
  static inline int pending_render_scale_index_ = -1;  // chosen, applies next start
  static inline int running_renderer_ = 0;             // 0 Plume, 1 Classic, this run
  static inline std::string config_gpu_;               // the player's gpu setting
  static inline bool gpu_forced_ = false;              // this run set gpu for Plume ...
  static inline std::string forced_gpu_;               // ... to this (d3d12 or vulkan)

  struct GpuForScale {
    bool known = false;
    bool integrated = false;
    uint64_t video_memory_mb = 0;
    std::string name;
    std::string driver;  // as the vendor writes it (NVIDIA: 566.36), or empty
  };

  // The first hardware adapter (the one the renderer uses), read without
  // running anything on the GPU; DXGI and D3D12 are loaded at run time and
  // any failure reports "unknown" (treated as a dedicated GPU with memory).
  static const GpuForScale& DetectGpuForScale() {
    static const GpuForScale gpu = ReadPrimaryGpu();
    return gpu;
  }

#if !defined(_WIN32)
  // Linux: not read here (the SDK's Vulkan device logs the GPU and its driver).
  static GpuForScale ReadPrimaryGpu() { return GpuForScale{}; }
#else
  static GpuForScale ReadPrimaryGpu() {
    GpuForScale out;
    HMODULE dxgi = ::LoadLibraryW(L"dxgi.dll");
    HMODULE d3d12 = ::LoadLibraryW(L"d3d12.dll");
    if (dxgi && d3d12) {
      using CreateFactory1Fn = HRESULT(WINAPI*)(REFIID, void**);
      auto create_factory1 =
          reinterpret_cast<CreateFactory1Fn>(::GetProcAddress(dxgi, "CreateDXGIFactory1"));
      auto create_device =
          reinterpret_cast<PFN_D3D12_CREATE_DEVICE>(::GetProcAddress(d3d12, "D3D12CreateDevice"));
      IDXGIFactory1* factory = nullptr;
      if (create_factory1 && create_device &&
          SUCCEEDED(create_factory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory)))) {
        IDXGIAdapter1* adapter = nullptr;
        for (UINT i = 0; factory->EnumAdapters1(i, &adapter) == S_OK; ++i) {
          DXGI_ADAPTER_DESC1 desc;
          const bool hardware =
              SUCCEEDED(adapter->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE);
          if (hardware) {
            out.known = true;
            out.video_memory_mb = uint64_t(desc.DedicatedVideoMemory) / (1024 * 1024);
            char name[128] = {};
            WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name) - 1, nullptr,
                                nullptr);
            out.name = name;
            // The user-mode driver version, a.b.c.d. NVIDIA's own number is the
            // last five digits of c and d together: 32.0.15.6636 is 566.36.
            LARGE_INTEGER umd{};
            if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd))) {
              const unsigned a = HIWORD(umd.HighPart), b = LOWORD(umd.HighPart);
              const unsigned c = HIWORD(umd.LowPart), d = LOWORD(umd.LowPart);
              out.driver = fmt::format("{}.{}.{}.{}", a, b, c, d);
              if (desc.VendorId == 0x10DE) {
                const unsigned nv = (c % 10) * 10000 + d;
                out.driver += fmt::format(" ({}.{:02})", nv / 100, nv % 100);
              }
            }
            ID3D12Device* device = nullptr;
            if (SUCCEEDED(create_device(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device),
                                        reinterpret_cast<void**>(&device)))) {
              D3D12_FEATURE_DATA_ARCHITECTURE arch = {};
              if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE, &arch,
                                                        sizeof(arch)))) {
                out.integrated = arch.UMA != FALSE;
              }
              device->Release();
            }
            adapter->Release();
            break;
          }
          adapter->Release();
        }
        factory->Release();
      }
    }
    if (d3d12) ::FreeLibrary(d3d12);
    if (dxgi) ::FreeLibrary(dxgi);
    return out;
  }
#endif

#if defined(_WIN32)
  // The display the game opens on: the SDK's monitor setting (0 default,
  // 1 primary, 2.. by enumeration order) or the primary.
  static HMONITOR GameMonitor() {
    HMONITOR monitor = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    const int option = std::atoi(rex::cvar::GetFlagByName("monitor").c_str());
    if (option > 1) {
      std::vector<HMONITOR> all;
      EnumDisplayMonitors(
          nullptr, nullptr,
          [](HMONITOR m, HDC, LPRECT, LPARAM p) -> BOOL {
            reinterpret_cast<std::vector<HMONITOR>*>(p)->push_back(m);
            return TRUE;
          },
          reinterpret_cast<LPARAM>(&all));
      if (option <= int(all.size())) monitor = all[size_t(option - 1)];
    }
    return monitor;
  }
#endif

  // The chosen scale, 1 to 3 (an old "auto" is 1).
  static int RenderScaleChoice() {
    const std::string choice = rex::cvar::GetFlagByName("pd_render_scale");
    if (choice == "2") return 2;
    if (choice == "3") return 3;
    return 1;
  }

  // A number setting's line as written in perfect_dark.toml, if there is one
  // (the cvar itself cannot tell a written value from its default).
  static std::string ReadConfigNumber(const std::filesystem::path& config, const std::string& key) {
    std::FILE* f = nullptr;
#if defined(_WIN32)
    if (_wfopen_s(&f, config.wstring().c_str(), L"rb") != 0 || !f) return {};
#else
    f = std::fopen(config.c_str(), "rb");
    if (!f) return {};
#endif
    std::string text;
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) text.append(buf, n);
    std::fclose(f);
    size_t pos = 0;
    while ((pos = text.find(key, pos)) != std::string::npos) {
      const bool line_start = pos == 0 || text[pos - 1] == '\n';
      size_t i = pos + key.size();
      pos = i;
      if (!line_start) continue;
      while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
      if (i >= text.size() || text[i] != '=') continue;
      ++i;
      while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
      std::string value;
      while (i < text.size() && text[i] >= '0' && text[i] <= '9') value += text[i++];
      return value;
    }
    return {};
  }

  // ---- Log header (HANDOVER 4ak) --------------------------------------------
  // What a problem report needs to know about the PC, written once at start:
  // Windows, CPU, memory, GPU and driver, every active display's mode with its
  // exact refresh rate (a "60 Hz" screen is often 59.94 or 60.1), and the
  // settings that change timing.
#if !defined(_WIN32)
  static std::string Utf8(const wchar_t* text) { return pd_posix::Utf8(text ? std::wstring(text) : std::wstring()); }

  static std::string ReadSmallFile(const char* path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  }
  // The value of `key` in "key: value" (/proc/cpuinfo) or "key=value" (/etc/os-release) text.
  static std::string FieldOf(const std::string& text, const std::string& key, char sep) {
    size_t pos = 0;
    while ((pos = text.find(key, pos)) != std::string::npos) {
      const bool line_start = pos == 0 || text[pos - 1] == '\n';
      size_t i = pos + key.size();
      pos = i;
      if (!line_start) continue;
      while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
      if (i >= text.size() || text[i] != sep) continue;
      ++i;
      while (i < text.size() && text[i] == ' ') ++i;
      std::string value = text.substr(i, text.find('\n', i) - i);
      if (value.size() >= 2 && value.front() == '"' && value.back() == '"') value = value.substr(1, value.size() - 2);
      return value;
    }
    return {};
  }

  // (The name is Windows': the line says which Linux.)
  static std::string WindowsText() {
    std::string name = FieldOf(ReadSmallFile("/etc/os-release"), "PRETTY_NAME", '=');
    std::string kernel = ReadSmallFile("/proc/sys/kernel/osrelease");
    while (!kernel.empty() && (kernel.back() == '\n' || kernel.back() == ' ')) kernel.pop_back();
    return fmt::format("Linux: {}, kernel {}", name.empty() ? "unknown" : name, kernel.empty() ? "?" : kernel);
  }

  // What changes pacing on Linux: the session (Wayland, X11, gamescope = Steam's Game Mode) and
  // the Steam Deck.
  static std::string WindowsPacingText() {
    const auto env = [](const char* name) {
      const char* v = std::getenv(name);
      return std::string(v && *v ? v : "-");
    };
    std::string board = ReadSmallFile("/sys/class/dmi/id/board_name");
    while (!board.empty() && (board.back() == '\n' || board.back() == ' ')) board.pop_back();
    const std::string deck = board == "Jupiter" ? "Steam Deck LCD" : board == "Galileo" ? "Steam Deck OLED" : "no";
    // gamescope: its own Wayland socket, or the desktop name Game Mode sets (a game started outside
    // Steam's launch, e.g. from a user unit, has only the latter).
    const bool gamescope = std::getenv("GAMESCOPE_WAYLAND_DISPLAY") || env("XDG_CURRENT_DESKTOP") == "gamescope";
    // The driver SDL is using (x11 / wayland), and what SDL_VIDEO_DRIVER asked for.
    const char* driver = SDL_GetCurrentVideoDriver();
    return fmt::format("session {}, desktop {}, gamescope {}, SDL video driver {} (SDL_VIDEO_DRIVER {}), "
                       "Steam Deck {}",
                       env("XDG_SESSION_TYPE"), env("XDG_CURRENT_DESKTOP"), gamescope ? "yes" : "no",
                       driver ? driver : "-", env("SDL_VIDEO_DRIVER"), deck);
  }

  static std::string CommandLineArgsText() {
    const std::vector<std::string> args = pd_linux::CommandLine();
    std::string out;
    for (size_t i = 1; i < args.size(); ++i) out += (i > 1 ? " " : "") + args[i];
    return out;
  }

  static std::string CpuText() {
    const std::string cpuinfo = ReadSmallFile("/proc/cpuinfo");
    std::string name = FieldOf(cpuinfo, "model name", ':');
    const std::string meminfo = ReadSmallFile("/proc/meminfo");
    const double kb = std::atof(FieldOf(meminfo, "MemTotal", ':').c_str());
    return fmt::format("{}, {} threads, {:.1f} GB memory", name.empty() ? "unknown" : name,
                       std::thread::hardware_concurrency(), kb / (1024.0 * 1024));
  }

  // One line per display SDL sees: its name, mode and refresh rate.
  static std::vector<std::string> DisplayLines() {
    std::vector<std::string> out;
    int count = 0;
    SDL_DisplayID* displays = SDL_GetDisplays(&count);
    for (int i = 0; displays && i < count; ++i) {
      const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(displays[i]);
      const char* name = SDL_GetDisplayName(displays[i]);
      const double hz = mode && mode->refresh_rate_denominator
                            ? double(mode->refresh_rate_numerator) / double(mode->refresh_rate_denominator)
                            : mode ? double(mode->refresh_rate) : 0.0;
      out.push_back(fmt::format("display {}: {} x {} at {:.3f} Hz (scale {:.2f})", name ? name : "?",
                                mode ? mode->w : 0, mode ? mode->h : 0, hz,
                                mode ? double(mode->pixel_density) : 1.0));
    }
    SDL_free(displays);
    return out;
  }
#else
  static std::string Utf8(const wchar_t* text) {
    char out[256] = {};
    WideCharToMultiByte(CP_UTF8, 0, text, -1, out, sizeof(out) - 1, nullptr, nullptr);
    return out;
  }

  static std::string WindowsText() {
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll");
    auto get_version =
        ntdll ? reinterpret_cast<RtlGetVersionFn>(::GetProcAddress(ntdll, "RtlGetVersion"))
              : nullptr;
    OSVERSIONINFOW v{};
    v.dwOSVersionInfoSize = sizeof(v);
    if (!get_version || get_version(&v) != 0) return "unknown";
    DWORD ubr = 0, size = sizeof(ubr);
    RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"UBR",
                 RRF_RT_REG_DWORD, nullptr, &ubr, &size);
    // Windows 11 still reports itself as 10.0; its builds start at 22000.
    const bool eleven = v.dwMajorVersion == 10 && v.dwBuildNumber >= 22000;
    return fmt::format("{} {}.{}.{}.{}", eleven ? "Windows 11" : "Windows", v.dwMajorVersion,
                       v.dwMinorVersion, v.dwBuildNumber, ubr);
  }

  // Windows settings that change frame pacing (issue #1), from the registry:
  // hardware-accelerated GPU scheduling, the power plan and Game Mode.
  static std::string WindowsPacingText() {
    auto dword = [](HKEY root, const wchar_t* key, const wchar_t* name, DWORD* out) {
      DWORD size = sizeof(*out);
      return RegGetValueW(root, key, name, RRF_RT_REG_DWORD, nullptr, out, &size) == ERROR_SUCCESS;
    };
    DWORD value = 0;
    std::string hags = "not set";
    if (dword(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\GraphicsDrivers",
              L"HwSchMode", &value)) {
      hags = value == 2 ? "on" : value == 1 ? "off" : fmt::format("{}", value);
    }
    std::string plan = "unknown";
    wchar_t guid[64] = {};
    DWORD size = sizeof(guid);
    if (RegGetValueW(HKEY_LOCAL_MACHINE,
                     L"SYSTEM\\CurrentControlSet\\Control\\Power\\User\\PowerSchemes",
                     L"ActivePowerScheme", RRF_RT_REG_SZ, nullptr, guid, &size) == ERROR_SUCCESS) {
      std::string id = Utf8(guid);
      for (auto& c : id) c = char(std::tolower(static_cast<unsigned char>(c)));
      plan = id == "381b4222-f694-41f0-9685-ff5bb260df2e"   ? "Balanced"
             : id == "8c5e7fda-e8bf-4a96-9a85-a6e23a8c635c" ? "High performance"
             : id == "e9a42b02-d5df-448d-aa00-03f14749eb61" ? "Ultimate Performance"
             : id == "a1841308-3541-4fab-bc81-f71556f20b4a" ? "Power saver"
                                                            : "custom " + id;
    }
    std::string game_mode = "default (on)";
    if (dword(HKEY_CURRENT_USER, L"Software\\Microsoft\\GameBar", L"AutoGameModeEnabled", &value)) {
      game_mode = value ? "on" : "off";
    }
    // The system timer now (100 ns units): plain Sleep(1) lasts this long or more.
    std::string timer = "unknown";
    using NtQueryTimerResolutionFn = LONG(NTAPI*)(PULONG, PULONG, PULONG);
    if (HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll")) {
      if (auto query = reinterpret_cast<NtQueryTimerResolutionFn>(
              ::GetProcAddress(ntdll, "NtQueryTimerResolution"))) {
        ULONG coarsest = 0, finest = 0, current = 0;
        if (query(&coarsest, &finest, &current) == 0) {
          timer = fmt::format("{:.3f} ms (finest {:.3f})", current / 10000.0, finest / 10000.0);
        }
      }
    }
    return fmt::format("hardware GPU scheduling {}, power plan {}, Game Mode {}, timer {}", hags,
                       plan, game_mode, timer);
  }

  // What this run was started with after the exe (a tester .bat's settings).
  static std::string CommandLineArgsText() {
    const wchar_t* p = GetCommandLineW();
    if (*p == L'"') {
      ++p;
      while (*p && *p != L'"') ++p;
      if (*p) ++p;
    } else {
      while (*p && *p != L' ' && *p != L'\t') ++p;
    }
    while (*p == L' ' || *p == L'\t') ++p;
    return Utf8(p);
  }

  static std::string CpuText() {
    int regs[4] = {};
    char brand[49] = {};
    __cpuid(regs, int(0x80000000));
    if (unsigned(regs[0]) >= 0x80000004u) {
      for (int i = 0; i < 3; ++i) {
        __cpuid(regs, int(0x80000002 + i));
        std::memcpy(brand + i * 16, regs, 16);
      }
    }
    std::string name = brand;
    name.erase(0, name.find_first_not_of(' '));
    while (!name.empty() && name.back() == ' ') name.pop_back();
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    // Installed memory (64 GB), not what Windows has left after reserving some (63).
    ULONGLONG installed_kb = 0;
    if (!GetPhysicallyInstalledSystemMemory(&installed_kb)) {
      MEMORYSTATUSEX mem{};
      mem.dwLength = sizeof(mem);
      GlobalMemoryStatusEx(&mem);
      installed_kb = mem.ullTotalPhys / 1024;
    }
    return fmt::format("{}, {} threads, {:.0f} GB memory", name.empty() ? "unknown" : name,
                       si.dwNumberOfProcessors, double(installed_kb) / (1024.0 * 1024));
  }

  // One line per active display: its name, the monitor's own name, the
  // desktop mode and the exact refresh rate (QueryDisplayConfig's fraction).
  static std::vector<std::string> DisplayLines() {
    std::vector<std::string> out;
    UINT32 path_count = 0, mode_count = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &path_count, &mode_count) !=
        ERROR_SUCCESS) {
      return out;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(path_count);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(mode_count);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &path_count, paths.data(), &mode_count,
                           modes.data(), nullptr) != ERROR_SUCCESS) {
      return out;
    }
    paths.resize(path_count);
    MONITORINFOEXW game{};
    game.cbSize = sizeof(game);
    if (!GetMonitorInfoW(GameMonitor(), &game)) game.szDevice[0] = 0;
    for (const auto& path : paths) {
      DISPLAYCONFIG_SOURCE_DEVICE_NAME source{};
      source.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
      source.header.size = sizeof(source);
      source.header.adapterId = path.sourceInfo.adapterId;
      source.header.id = path.sourceInfo.id;
      if (DisplayConfigGetDeviceInfo(&source.header) != ERROR_SUCCESS) source.viewGdiDeviceName[0] = 0;
      DISPLAYCONFIG_TARGET_DEVICE_NAME target{};
      target.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
      target.header.size = sizeof(target);
      target.header.adapterId = path.targetInfo.adapterId;
      target.header.id = path.targetInfo.id;
      if (DisplayConfigGetDeviceInfo(&target.header) != ERROR_SUCCESS) {
        target.monitorFriendlyDeviceName[0] = 0;
      }
      uint32_t width = 0, height = 0;
      const UINT32 index = path.sourceInfo.modeInfoIdx;
      if (index < modes.size() && modes[index].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE) {
        width = modes[index].sourceMode.width;
        height = modes[index].sourceMode.height;
      }
      const auto& rate = path.targetInfo.refreshRate;
      const double hz = rate.Denominator ? double(rate.Numerator) / double(rate.Denominator) : 0.0;
      const bool is_game = game.szDevice[0] && wcscmp(game.szDevice, source.viewGdiDeviceName) == 0;
      const std::string monitor = Utf8(target.monitorFriendlyDeviceName);
      out.push_back(fmt::format("display {}{}: {} x {} at {:.3f} Hz{}",
                                Utf8(source.viewGdiDeviceName),
                                monitor.empty() ? std::string() : " (" + monitor + ")", width,
                                height, hz, is_game ? ", the game's display" : ""));
    }
    return out;
  }
#endif

  static void LogSystemInfo() {
    REXLOG_INFO("[system] {}", WindowsText());
    REXLOG_INFO("[system] CPU: {}", CpuText());
    const GpuForScale& gpu = DetectGpuForScale();
    if (gpu.known) {
      REXLOG_INFO("[system] GPU: {} ({}, {} MB), driver {}", gpu.name,
                  gpu.integrated ? "integrated" : "dedicated", gpu.video_memory_mb,
                  gpu.driver.empty() ? "unknown" : gpu.driver);
    }
    for (const auto& line : DisplayLines()) REXLOG_INFO("[system] {}", line);
    REXLOG_INFO("[system] {}", WindowsPacingText());
    if (const std::string args = CommandLineArgsText(); !args.empty()) {
      REXLOG_INFO("[system] started with: {}", args);
    }
    auto flag = [](const char* name) { return rex::cvar::GetFlagByName(name); };
    REXLOG_INFO("[system] settings: gpu {}, fullscreen {}, vsync {}, render scale {}x, "
                "upscaling {}, smooth game clock {}",
                flag("gpu"), flag("fullscreen"), flag("vsync"), running_render_scale_,
                flag("present_effect"), flag("pd_smooth_game_clock"));
    const std::filesystem::path custom = pd_paths::CustomUserDataRoot();
    if (!custom.empty()) {
      REXLOG_INFO("[system] saves and settings: {} (chosen in setup)", Utf8(custom.wstring().c_str()));
    }
#if defined(_WIN32)
    const std::string sep = "\\";
#else
    const std::string sep = "/";
#endif
    REXLOG_INFO("[system] diagnostics: {}", flag("diagnostics") == "true"
                                                ? std::string("on (detailed log)")
                                                : "off (set diagnostics = true in " +
                                                      (custom.empty() ? "resources" + sep + "userdata"
                                                                      : std::string("the saves folder")) +
                                                      sep + "perfect_dark.toml for a detailed log)");
  }

  // ---- Settings from older releases (HANDOVER 4ak) ---------------------------
  // Setup writes perfect_dark.toml only when there is none, so after an update a
  // player's file still holds what the older release shipped, even where the new
  // one ships something else. Each step here runs once (pd_settings_revision)
  // and changes a value only if it is still exactly the old shipped one, so a
  // value the player chose is left alone. A fresh file says it is current.
  static void MigrateSettings() {
    constexpr int kRevision = 1;
    const int had = std::atoi(rex::cvar::GetFlagByName("pd_settings_revision").c_str());
    if (had >= kRevision) {
      // A file with a setting written twice was read with the last value
      // winning (ReportSettingsFile): save it once so the file says so too.
      if (rex::cvar::GetConfigLoadReport().kind == rex::cvar::ConfigLoadReport::Kind::kDuplicates) {
        SavePcSettings();
        REXLOG_INFO("[settings] perfect_dark.toml saved with each setting once");
      }
      return;
    }
    std::string changed;
    if (had < 1) {
      // v0.9.9.2 shipped 0.34; 0.37 since 2026-10-25 (the user found dark
      // rooms very slightly too dark).
      const double v = std::atof(rex::cvar::GetFlagByName("pd_dark_room_visibility").c_str());
      if (std::fabs(v - 0.34) < 1e-6) {
        rex::cvar::SetFlagByName("pd_dark_room_visibility", "0.37");
        changed += " pd_dark_room_visibility 0.34 -> 0.37";
      }
    }
    rex::cvar::SetFlagByName("pd_settings_revision", std::to_string(kRevision));
    SavePcSettings();
    REXLOG_INFO("[settings] perfect_dark.toml updated from revision {} to {}:{}", had, kRevision,
                changed.empty() ? " nothing to change" : changed);
  }

  // Settings the port needs whatever perfect_dark.toml says, which no player
  // chooses: the shipped file sets them, but a file without those lines (one
  // written by hand, or by an older tool) used to start with no GPU plugin, so
  // neither renderer could show anything (a black window, issue #21). Set only
  // where the file left the SDK's default.
  static void EnsurePortSettings(rex::RuntimeConfig& config) {
    std::string filled;
    if (config.gpu_plugin.empty()) {
      config.gpu_plugin = "xenos";
      rex::cvar::SetFlagByName("gpu_plugin", "xenos");
      filled += " gpu_plugin";
    }
    if (rex::cvar::GetFlagByName("license_mask") == "0") {  // 0 = the trial game
      rex::cvar::SetFlagByName("license_mask", "1");
      filled += " license_mask";
    }
    if (!filled.empty()) {
      REXLOG_WARN("[settings] perfect_dark.toml was missing settings the game needs; using the shipped values for:{}",
                  filled);
    }
  }

  void OnPreSetup(rex::RuntimeConfig& config) override {
    PdInstallCrashReport();
    LogRestartWait();
    ReportSettingsFile();
    EnsurePortSettings(config);
    MigrateFrameSmoothing();
    // A test build (its version contains "test") is for one bug report: the
    // detailed log is always on and the pacing experiment always off, whatever
    // perfect_dark.toml says, so the player only has to play and send the log.
    if (std::string_view(PD_VERSION).find("test") != std::string_view::npos) {
      rex::cvar::SetFlagByName("diagnostics", "true");
      rex::cvar::SetFlagByName("present_pace_to_guest_vblank", "false");
      REXLOG_INFO("[system] test build: diagnostics on, paced presentation off");
    }
    PdPreferPerformanceCores();
    // Plume (pd_native_gpu.cpp) shares its frames with the SDK presenter's
    // device, so the Xenos plugin starts on Plume's API: Direct3D 12, or
    // Vulkan with gpu_native_api = vulkan. The player's own gpu setting is kept
    // for the file (SavePcSettings) and for Classic.
    running_renderer_ = RendererChoice();
    config_gpu_ = rex::cvar::GetFlagByName("gpu");
    if (running_renderer_ == 0) {
      forced_gpu_ = ApiChoice() == 1 ? "vulkan" : "d3d12";
      if (RunningUnderWine())
        REXLOG_INFO("[native] running under Wine / Proton: Graphics API {} (gpu_native_api = {}; auto is Vulkan here)",
                    forced_gpu_ == "vulkan" ? "Vulkan" : "Direct3D 12", rex::cvar::GetFlagByName("gpu_native_api"));
      std::string why;
#if !defined(_WIN32)
      if (!pd::native_vk::VulkanUsable(why))
        REXLOG_ERROR("[native] Vulkan cannot run here ({}): the game needs a Vulkan driver", why);
#else
      if (forced_gpu_ == "vulkan" && !pd::native_vk::VulkanUsable(why)) {
        // (The setting stays Vulkan: Settings > Graphics shows it as waiting.)
        REXLOG_WARN("[native] Graphics API Vulkan cannot run here ({}): using DirectX 12", why);
        vulkan_fallback_reason_ = why;
        forced_gpu_ = "d3d12";
      }
#endif
      running_api_index_ = forced_gpu_ == "vulkan" ? 1 : 0;
      rex::cvar::SetFlagByName("gpu", forced_gpu_);
      gpu_forced_ = true;
      REXLOG_INFO("[native] renderer Plume: gpu = {} (setting {})", forced_gpu_, config_gpu_);
    } else {
      REXLOG_INFO("[native] renderer Classic: gpu = {}", config_gpu_);
    }
    pd::uw::InitAtStart();  // ultrawide 21:9 / 32:9: fixed for the run, before Plume starts
    SyncPresentAspect();
    for (int i = 0; i < 3; ++i) config_scale_values_[i] = ReadConfigNumber(config_path(), kSdkScaleKeys[i]);
    running_language_ = ConfiguredLanguage();
    REXLOG_INFO("[system] game text language {}{}", running_language_,
                GameTextIsEnglish() ? " (English)" : "");
    running_render_scale_ = RenderScaleChoice();
    // The per-axis two are registered later by the GPU plugin; a value set now
    // wins over the file's when they register (cvar.cpp, late registration).
    for (int i = 0; i < 3; ++i) {
      rex::cvar::SetFlagByName(kSdkScaleKeys[i], std::to_string(running_render_scale_));
      if (!config_scale_values_[i].empty() && config_scale_values_[i] != std::to_string(running_render_scale_)) {
        REXLOG_WARN("[render_scale] {} = {} in perfect_dark.toml is ignored: Render Scale "
                    "(pd_render_scale) sets the scale, {}x",
                    kSdkScaleKeys[i], config_scale_values_[i], running_render_scale_);
      }
    }
    render_scale_set_ = true;
    REXLOG_INFO("[render_scale] {}x", running_render_scale_);
  }

  // Front end (title, attract film, the Institute's menus) with no networked
  // match: restarting loses nothing there.
  static bool RestartIsSafe() {
    namespace netplay = rex::kernel::xam::netplay;
    if (netplay::IsHostingSession() || netplay::IsJoinedSession()) return false;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem) return false;
    const uint32_t stage = ReadGuestU32(mem, kStageNum);
    return stage == kStageTitle || stage == 38 || menu_attract_;
  }

  // Starts a fresh copy of the game with the same command line and ends this
  // one at once (a normal shutdown can stall and leave the old window up).
#if !defined(_WIN32)
  // Linux: the same, with posix_spawn (holding none of this run's files) and _exit.
  [[noreturn]] static void RestartGame(const char* setting) {
    std::vector<std::string> args = pd_linux::CommandLine();
    const std::filesystem::path exe = pd_posix::ExePath();
    if (args.empty()) args.push_back(exe.string());
    args[0] = exe.string();
    if (pd_linux::StartDetached(args, exe.parent_path())) {
      REXLOG_INFO("[system] restarting to apply the new {}", setting);
    } else {
      REXLOG_ERROR("[system] could not restart; {} applies next start", setting);
    }
    rex::FlushLogging();
    _exit(0);
  }
#else
  [[noreturn]] static void RestartGame(const char* setting) {
    wchar_t exe[32768] = {};
    GetModuleFileNameW(nullptr, exe, 32768);
    std::wstring command = GetCommandLineW();
    const std::filesystem::path folder = std::filesystem::path(exe).parent_path();
    STARTUPINFOW startup = {sizeof(startup)};
    PROCESS_INFORMATION process = {};
    // The new game waits for this one to have closed before it opens its files (WaitForRestartingGame).
    SetEnvironmentVariableW(L"PD_RESTART_FROM", std::to_wstring(GetCurrentProcessId()).c_str());
    if (CreateProcessW(exe, command.data(), nullptr, nullptr, FALSE, 0, nullptr,
                       folder.c_str(), &startup, &process)) {
      AllowSetForegroundWindow(process.dwProcessId);
      CloseHandle(process.hThread);
      CloseHandle(process.hProcess);
      REXLOG_INFO("[system] restarting to apply the new {}", setting);
    } else {
      REXLOG_ERROR("[system] could not restart (error {}); {} applies next start",
                   GetLastError(), setting);
    }
    TerminateProcess(GetCurrentProcess(), 0);
    for (;;) {
    }
  }
#endif

  // index 0-2 = 1x-3x.
  static void ApplyRenderScaleIndex(int index) {
    if (index < 0 || index > 2) return;
    static const char* kChoice[] = {"1", "2", "3"};
    rex::cvar::SetFlagByName("pd_render_scale", kChoice[index]);
    SavePcSettings();
    const int wanted = index + 1;
    if (wanted == running_render_scale_) {
      pending_render_scale_index_ = -1;
      return;
    }
    if (RestartIsSafe()) {
      RestartGame("Render Scale");
    }
    pending_render_scale_index_ = index;
    rex::kernel::xam::netplay::ShowNotice(
        "Render Scale changes the next time the game starts.");
  }

  // ---- Renderer (HANDOVER 4bk, 4bq) -------------------------------------------
  // Plume (the native Direct3D 12 renderer, gpu_native, the default since
  // 0.9.0a) or Classic (the emulated Xbox 360 GPU, on gpu = auto/d3d12/vulkan),
  // read once at start. There is no menu row for it: Classic stays a
  // perfect_dark.toml fallback (gpu_native = false), as in the GoldenEye port.
  static int RendererChoice() { return rex::cvar::GetFlagByName("gpu_native") == "true" ? 0 : 1; }

  // ---- Graphics API (Settings > Graphics; HANDOVER 4br) ----------------------
  // Plume draws with DirectX 12 (gpu_native_api = auto, the default) or Vulkan
  // (vulkan), read once at start (OnPreSetup also starts the presenter on it).
  // Like Render Scale, a change restarts the game from the front end, or waits
  // for the next start during a mission; the other choice reads "(requires
  // restart)". A Vulkan choice that cannot run on this PC (VulkanUsable) runs
  // DirectX 12 and keeps showing Vulkan as waiting. Classic (gpu_native =
  // false) ignores it.
  static inline uint32_t api_strings_ = 0;  // guest: label (32), 2 values (16 each), 2 restart values (32 each)
  static inline int running_api_index_ = 0;  // 0 DirectX 12, 1 Vulkan, this run
  static inline int pending_api_index_ = -1;
  static constexpr const char* kApiNames[2] = {"DirectX 12\n", "Vulkan\n"};
  static constexpr const char* kApiRestartNames[2] = {"DirectX 12 (requires restart)\n", "Vulkan (requires restart)\n"};
  // gpu_native_api = vulkan or d3d12 is the menu's choice. Left at auto, the
  // file's gpu line decides: the README of 0.9.0 to 0.9.1a told players to set
  // gpu = "vulkan" there, which Plume used to ignore (issue #21's follow-up:
  // "set it in config or ingame, and after reboot, still dx12"). The player's
  // own gpu value is config_gpu_ (the cvar holds this run's forced one).
  //
  // Under Wine / Proton (ntdll exports wine_get_version) auto is Vulkan: Direct3D 12 there is
  // vkd3d-proton, which drew blocky stale tiles on AMD RDNA 4 in GoldenEye's port (its issue #25).
  // On Linux it is always Vulkan (no Direct3D 12).
  static bool RunningUnderWine() {
#if defined(_WIN32)
    static const bool wine = [] {
      HMODULE ntdll = ::GetModuleHandleW(L"ntdll.dll");
      return ntdll && ::GetProcAddress(ntdll, "wine_get_version") != nullptr;
    }();
    return wine;
#else
    return false;
#endif
  }
  static int ApiChoice() {
#if !defined(_WIN32)
    return 1;
#else
    const std::string api = rex::cvar::GetFlagByName("gpu_native_api");
    if (api == "vulkan") return 1;
    if (api == "d3d12") return 0;
    const std::string gpu = config_gpu_.empty() ? rex::cvar::GetFlagByName("gpu") : config_gpu_;
    if (gpu == "vulkan") return 1;
    if (gpu == "d3d12") return 0;
    return RunningUnderWine() ? 1 : 0;
#endif
  }

  // Why Vulkan was chosen but DirectX 12 runs (empty when it doesn't), shown
  // once in the game (TickVulkanNotice) as well as logged.
  static inline std::string vulkan_fallback_reason_;

  // ---- Explosion durations (Rare's 2010 title update, re-created; HANDOVER 4cp) -------
  // The explosion types (26 entries of 44 bytes at 0x825CBC70, duration an s16 at
  // +0x1C, in frames) carry about a quarter of the N64's durations in this version, so
  // blasts vanish early; the title update put the N64 ones back and changed nothing
  // else in the table. pd_n64_explosions (default on) does the same, live: each entry
  // is written only while it still holds one of the two known values.
  static constexpr uint32_t kExplosionTypes = 0x825CBC70;
  static constexpr int kExplosionTypeCount = 26;
  static void TickExplosionDurations() {
    static int applied = -1;  // -1 unknown, 0 this version's, 1 the N64's
    const int want = REXCVAR_GET(pd_n64_explosions) ? 1 : 0;
    if (want == applied) return;
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem) return;
    static constexpr int16_t kOriginal[kExplosionTypeCount] = {1,  7,  10, 11, 15, 15, 15, 15, 15, 15, 20, 22, 22,
                                                               22, 37, 1,  1,  125, 15, 45, 15, 11, 10, 22, 22, 45};
    static constexpr int16_t kN64[kExplosionTypeCount] = {1,  30, 40, 45, 60, 60, 60, 60, 60,  60, 80, 90, 90,
                                                          90, 150, 1, 1,  500, 60, 180, 60, 45, 40, 90, 90, 180};
    // Not until the game image is in place: entry 17 (the biggest blast) is 125 or 500.
    {
      auto* p17 = mem->TranslateVirtual<uint8_t*>(kExplosionTypes + 17 * 44 + 0x1C);
      const int16_t d17 = p17 ? int16_t((p17[0] << 8) | p17[1]) : 0;
      if (d17 != kOriginal[17] && d17 != kN64[17]) return;
    }
    int written = 0, unknown = 0;
    for (int i = 0; i < kExplosionTypeCount; ++i) {
      const uint32_t at = kExplosionTypes + uint32_t(i) * 44 + 0x1C;
      auto* p = mem->TranslateVirtual<uint8_t*>(at);
      const int16_t now = int16_t((p[0] << 8) | p[1]);
      const int16_t to = want ? kN64[i] : kOriginal[i];
      if (now == to) continue;
      if (now != kOriginal[i] && now != kN64[i]) {
        ++unknown;
        continue;
      }
      p[0] = uint8_t(uint16_t(to) >> 8);
      p[1] = uint8_t(to);
      ++written;
    }
    applied = want;
    REXLOG_INFO("[tu] explosion durations: {} ({} entries written{})", want ? "N64" : "this version's", written,
                unknown ? fmt::format(", {} unknown left alone", unknown) : std::string());
  }

  // Settings file problems (issue #21): the SDK reads perfect_dark.toml before
  // the log opens, and an unreadable file used to be ignored silently and then
  // overwritten with defaults by the next save (a second gpu line deleted the
  // player's choice). The SDK now reads a setting written twice with the last
  // value winning and keeps an unreadable file as perfect_dark.toml.bad
  // (rex::cvar::GetConfigLoadReport); this logs it and shows it once.
  static inline std::string settings_notice_;

  static void ReportSettingsFile() {
    using Kind = rex::cvar::ConfigLoadReport::Kind;
    const rex::cvar::ConfigLoadReport report = rex::cvar::GetConfigLoadReport();
    if (report.kind == Kind::kDuplicates) {
      std::string keys;
      for (const std::string& key : report.duplicate_keys) keys += (keys.empty() ? "" : ", ") + key;
      REXLOG_WARN("[settings] perfect_dark.toml sets {} more than once; the last value is used", keys);
      settings_notice_ = "perfect_dark.toml sets " + keys + " more than once:\nthe last value is used.";
    } else if (report.kind == Kind::kUnreadable) {
      const std::string bad = report.bad_copy.empty() ? std::string() : report.bad_copy.filename().string();
      REXLOG_ERROR("[settings] perfect_dark.toml could not be read (line {}: {}); default settings are in use{}",
                   report.line, report.error, bad.empty() ? std::string() : "; the file was kept as " + bad);
      settings_notice_ = "perfect_dark.toml has an error on line " + std::to_string(report.line) +
                         ", so default settings are in use." +
                         (bad.empty() ? std::string() : "\nYour file was kept as " + bad + ".");
    }
  }

  static void TickVulkanNotice() {
    // The settings notice first (8 s, once the window is up), then the Vulkan one.
    static bool settings_shown = false;
    static bool shown = false;
    static auto first = std::chrono::steady_clock::now();
    const auto age = std::chrono::steady_clock::now() - first;
    if (!settings_shown && !settings_notice_.empty() && age >= std::chrono::seconds(8)) {
      settings_shown = true;
      rex::kernel::xam::netplay::ShowNotice(settings_notice_);
      return;
    }
    if (shown || vulkan_fallback_reason_.empty()) return;
    const auto wait = settings_notice_.empty() ? std::chrono::seconds(8) : std::chrono::seconds(14);
    if (age < wait) return;  // once the window is up (and after the settings notice)
    shown = true;
    rex::kernel::xam::netplay::ShowNotice("Vulkan cannot run on this PC (" + vulkan_fallback_reason_ +
                                          "), so the game uses DirectX 12.");
  }

  // N64 textures (pd_n64_textures.h): the player's own N64 ROM in
  // resources\n64, switched live by a key (pd_n64_textures_key, G; D-pad Down on a pad) or by
  // Settings > Graphics > Texture Packs > Texture Pack 1 / 2, Plume only. The choice is
  // saved; the ROM loads at start when it is on, or at the first switch. A
  // problem with the ROM switches it back off with a notice.
  static bool PlumeRunning() { return rex::cvar::GetFlagByName("gpu_native") == "true"; }

  static void ShowN64Problem(pd::n64tex::Status s) {
    using pd::n64tex::Status;
    std::string text;
    switch (s) {
      case Status::kNoRom:
        text = "For N64 textures, import your N64 Perfect Dark ROM: Settings > Graphics > Texture Packs > Import Texture Pack...";
        break;
      case Status::kBadRom:
        text = "The N64 ROM isn't a Perfect Dark ROM this game knows (NTSC or PAL): import yours again.";
        break;
      case Status::kUnsupported:
        text = "N64 textures from the Japanese N64 ROM aren't supported yet.";
        break;
      default:
        text = "The N64 ROM's textures could not be read (the log says why).";
        break;
    }
    rex::kernel::xam::netplay::ShowNotice(text);
  }

  // The Switch Graphics key(s) (pd_n64_textures_key, default G; a row on
  // Settings > Keyboard & Mouse, so rebinding it swaps with a game action as
  // any row does). None while a key is being captured for a binding, and a key
  // that is also one of the game's own binds (the hidden look / D-pad / guide
  // binds, or a hand-edited file) is left to the game.
  static std::vector<int> N64TexturesKeys() {
    static std::string name;
    static std::vector<int> parsed;
    const std::string now = rex::cvar::GetFlagByName("pd_n64_textures_key");
    if (now != name) {
      name = now;
      parsed.clear();
      for (const std::string& key : SplitKeys(name)) {
        const int vk = int(rex::ui::ParseVirtualKey(key));
        if (vk > 0 && vk < 256) parsed.push_back(vk);
      }
    }
    if (parsed.empty() || capture_row_.load() >= 0) return {};
    static const char* const kExtraBinds[] = {"keybind_rstick_up", "keybind_rstick_down", "keybind_rstick_left",
                                              "keybind_rstick_right", "keybind_dpad_up", "keybind_dpad_down",
                                              "keybind_dpad_left", "keybind_dpad_right", "keybind_guide"};
    const auto bound = [](const char* cvar, int vk) {
      for (const std::string& key : SplitKeys(rex::cvar::GetFlagByName(cvar)))
        if (int(rex::ui::ParseVirtualKey(key)) == vk) return true;
      return false;
    };
    std::vector<int> keys;
    for (const int vk : parsed) {
      bool taken = false;
      for (int row = 0; row < kBindRowCount && !taken; ++row)
        if (std::string_view(BindRows()[row].cvar) != "pd_n64_textures_key") taken = bound(BindRows()[row].cvar, vk);
      for (const char* cvar : kExtraBinds)
        if (!taken) taken = bound(cvar, vk);
      if (!taken) keys.push_back(vk);
    }
    return keys;
  }

  // D-pad Down on a controller during play (pd_n64_textures_pad): no control
  // style uses the D-pad (Button Layout, all three styles), and in menus it
  // still moves the highlight. FilterGamepad sees the press (any controller
  // driver), hides it from the game while playing and asks the UI thread to
  // switch, as the key does.
  static inline std::atomic<bool> pad_switch_in_play_{false};
  static inline std::atomic<bool> pad_switch_requested_{false};

  // Whether the N64 look can be drawn now: Plume, and a usable ROM (loading starts
  // here). `notice`: says why not (the Classic renderer, no ROM, an unusable ROM).
  static bool N64Usable(bool notice) {
    using pd::n64tex::Status;
    if (!PlumeRunning()) {
      if (notice) rex::kernel::xam::netplay::ShowNotice("N64 textures need the Plume renderer.");
      return false;
    }
    Status s = pd::n64tex::GetStatus();
    if (s == Status::kReady || s == Status::kLoading) return true;
    if ((s == Status::kIdle || s == Status::kNoRom) && !pd::n64tex::RomPresent()) {
      if (notice) ShowN64Problem(Status::kNoRom);
      return false;
    }
    pd::n64tex::BeginLoad();  // (once; retried while there was no ROM)
    s = pd::n64tex::GetStatus();
    if (s != Status::kLoading && s != Status::kReady) {
      if (notice) ShowN64Problem(s);
      return false;
    }
    return true;
  }

  // ---- Texture slots (pd_texture_packs.h; HANDOVER 4dn) ----------------------
  // Texture Pack 1 and 2 on the Texture Packs page, each Remastered, N64 or an
  // installed pack (drawn over the look it was made for); 2 may be None. The Switch
  // Graphics key (G, D-pad Down) shows the other one. Choosing a slot's value shows
  // that slot at once. Defaults: 1 Remastered, 2 None (most players have no N64 ROM;
  // the user, 4dn). No notice when the look changes: the picture shows it (the user,
  // 2026-11-17); only problems are announced.
  // (The folder itself: the lists stop at kMaxListed packs.)
  static bool PackInstalled(const std::string& name) {
    if (name.empty() || pd::assets::SafePackName(name) != name) return false;
    std::error_code ec;
    return std::filesystem::is_directory(pd::texpack::PacksFolder() / pd::update::Widen(name), ec);
  }

  static bool IsPackValue(const std::string& v) {
    return v != pd::texpack::kSlotRemastered && v != pd::texpack::kSlotN64 && v != pd::texpack::kSlotNone;
  }

  // ---- Applying a pack (HANDOVER 4do) ----------------------------------------
  // A pack is never drawn over one look and then switched to the other, and doesn't come
  // in picture by picture: showing it is (1) its look measured if it isn't known yet
  // (pd_texture_packs.h StartMeasure: a few seconds the first time; with a ROM there,
  // once it is loaded), then (2) Plume decodes and uploads its pictures for what is on
  // screen while the old look stays (RequestPrepare), then (3) the look is set and Plume
  // switches in one frame. Meanwhile the slot's row on Texture Packs says "(applying)", and at start (a pack chosen whose
  // look isn't known) a notice if it is still applying once the window is up. Choosing
  // another look (G, a row) meanwhile replaces it. Any thread (the menus' handlers run on
  // the game's); TickApply moves it on each frame.
  struct ApplyJob {
    int slot = 0;  // 0: nothing being applied
    std::string pack;
    uint32_t serial = 0;  // the prepare request; 0: not asked yet (the look being measured)
    bool n64 = false;
    std::shared_ptr<const pd::texpack::Index> index;
    std::chrono::steady_clock::time_point started{}, last_try{};
    bool at_start = false;
  };
  static inline std::recursive_mutex apply_mutex_;
  static ApplyJob& Applying() {  // (a function: the struct's member initializers)
    static ApplyJob job;
    return job;
  }

  // The pack being applied ("" if none) and its slot.
  static std::string ApplyingPack(int* slot = nullptr) {
    std::lock_guard<std::recursive_mutex> lock(apply_mutex_);
    if (slot) *slot = Applying().slot;
    return Applying().slot ? Applying().pack : std::string();
  }

  static void CancelApply() {
    std::lock_guard<std::recursive_mutex> lock(apply_mutex_);
    if (!Applying().slot) return;
    if (Applying().serial) pd::texpack::CancelPrepare();
    REXLOG_INFO("[texslot] applying \"{}\" stopped (another look chosen)", Applying().pack);
    Applying() = {};
  }

  static void AdvanceApply() {
    using pd::n64tex::Status;
    std::lock_guard<std::recursive_mutex> lock(apply_mutex_);
    if (!Applying().slot) return;
    const std::string v = Applying().pack;
    const auto now = std::chrono::steady_clock::now();
    const auto ms = [&]() { return std::chrono::duration_cast<std::chrono::milliseconds>(now - Applying().started).count(); };
    if (!Applying().serial) {
      // (1) Its look known.
      const pd::texpack::LookState st = pd::texpack::GetLookState(v);
      if (st == pd::texpack::LookState::kMeasuring) return;
      if (st == pd::texpack::LookState::kUnknown) {
        if (now - Applying().last_try < std::chrono::milliseconds(250)) return;
        Applying().last_try = now;
        // (a ROM there: loaded first, so its side is counted)
        if (!pd::texpack::StartMeasure(v) && pd::n64tex::GetStatus() == Status::kIdle && pd::n64tex::RomPresent())
          pd::n64tex::BeginLoad();
        return;
      }
      // (2) The ROM loaded if the look needs it (or it is loading anyway: the pack's
      // per-model pictures are matched through it), then its pictures prepared.
      const bool wants_n64 = pd::texpack::PackPrefersN64(v);
      if (pd::n64tex::GetStatus() == Status::kLoading) return;
      const bool n64 = wants_n64 && N64Usable(false);
      if (n64 && pd::n64tex::GetStatus() != Status::kReady) return;  // (N64Usable started loading it)
      if (wants_n64 && !n64)
        REXLOG_INFO("[texslot] \"{}\" is made for the N64 look; no usable N64 ROM, so over the remastered", v);
      std::shared_ptr<const pd::texpack::Index> index = pd::texpack::IndexFor(v);
      const pd::texpack::Look cur = pd::texpack::CurrentLook();
      if (cur.index && cur.index->name == v && cur.index->version == index->version && cur.n64 == n64) {
        REXLOG_INFO("[texslot] \"{}\" shown already ({} look)", v, n64 ? "N64" : "remastered");
        Applying() = {};
        return;
      }
      Applying().index = std::move(index);
      Applying().n64 = n64;
      Applying().serial = pd::texpack::RequestPrepare(Applying().index, n64);
      REXLOG_INFO("[texslot] \"{}\": look known after {} ms ({}); preparing its pictures", v, ms(),
                  n64 ? "N64" : "remastered");
      return;
    }
    // (3) Prepared: shown in one go (the other slot, the look shown until now, is the
    // standby already: UpdateStandby, so Plume keeps its pictures).
    if (pd::texpack::PreparedSerial() != Applying().serial) return;
    pd::texpack::SetLook(Applying().index, Applying().n64);
    REXLOG_INFO("[texslot] Texture Pack {} shown: {} ({} look), {} ms after it was chosen", Applying().slot, v,
                Applying().n64 ? "N64" : "remastered", ms());
    Applying() = {};
    SavePcSettings();
  }

  static void StartApply(int slot, const std::string& pack, bool at_start = false) {
    std::lock_guard<std::recursive_mutex> lock(apply_mutex_);
    if (Applying().slot == slot && Applying().pack == pack) return;  // (being applied)
    if (Applying().serial) pd::texpack::CancelPrepare();
    Applying() = {};
    Applying().slot = slot;
    Applying().pack = pack;
    Applying().started = std::chrono::steady_clock::now();
    Applying().at_start = at_start;
    REXLOG_INFO("[texslot] applying \"{}\" (Texture Pack {})", pack, slot);
    AdvanceApply();
  }

  // Each frame (UI thread): moves the pack being applied on; at start, a notice if it is
  // still applying once the window is up (8 s).
  static void TickApply() {
    AdvanceApply();
    UpdateStandby();
    static const auto first = std::chrono::steady_clock::now();
    static bool noticed = false;
    if (noticed || std::chrono::steady_clock::now() - first < std::chrono::seconds(8)) return;
    std::lock_guard<std::recursive_mutex> lock(apply_mutex_);
    if (Applying().slot && Applying().at_start) {
      noticed = true;
      rex::kernel::xam::netplay::ShowNotice("Applying textures...");
    } else if (!Applying().slot) {
      noticed = true;  // (nothing at start: no notice later)
    }
  }

  // Every 2 s: a slot's pack whose look isn't known is measured in the background (so
  // choosing it later, G included, doesn't wait for that).
  static void TickPackLooks() {
    static auto last = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    if (now - last < std::chrono::seconds(2) || !PlumeRunning()) return;
    last = now;
    const std::string applying = ApplyingPack();
    for (int slot = 1; slot <= 2; ++slot) {
      const std::string v = SlotValue(slot);
      if (IsPackValue(v) && v != applying && pd::texpack::GetLookState(v) == pd::texpack::LookState::kUnknown)
        pd::texpack::StartMeasure(v);
    }
  }

  // A slot's value as used: an empty or missing one is slot 1's Remastered, slot 2's None.
  static std::string SlotValue(int slot) {
    const std::string v = pd::texpack::Slot(slot);
    const char* fallback = slot == 1 ? pd::texpack::kSlotRemastered : pd::texpack::kSlotNone;
    if (v.empty()) return fallback;
    if (v == pd::texpack::kSlotRemastered || v == pd::texpack::kSlotN64) return v;
    if (v == pd::texpack::kSlotNone) return slot == 1 ? pd::texpack::kSlotRemastered : v;
    return PackInstalled(v) ? v : fallback;
  }

  // Draws `pack` ("" none) over the base look `n64` now, the two set together. (A pack
  // whose look is known and that needs no preparing: at start; Remastered and N64.)
  static void DrawLook(const std::string& pack, bool n64) {
    const bool was_n64 = pd::n64tex::Enabled();
    pd::texpack::SetLook(pd::texpack::IndexFor(pack), n64);
    if (n64 != was_n64) REXLOG_INFO("[n64] textures switched to {}", n64 ? "N64" : "remastered");
  }

  // ---- The other slot kept ready (HANDOVER 4dp) -------------------------------
  // The look Texture Pack `slot` draws, if it can be drawn now without measuring or loading
  // anything: a pack whose look is known (over the N64 look once the ROM is loaded), N64 with
  // the ROM loaded, Remastered. False for None, a pack not measured yet, the ROM loading.
  static bool SlotLookNow(int slot, std::shared_ptr<const pd::texpack::Index>* index, bool* n64) {
    using pd::n64tex::Status;
    const std::string v = SlotValue(slot);
    if (v == pd::texpack::kSlotNone || !PlumeRunning()) return false;
    const Status rs = pd::n64tex::GetStatus();
    const bool rom_ready = rs == Status::kReady;
    const bool rom_coming = rs == Status::kLoading || (rs == Status::kIdle && pd::n64tex::RomPresent());
    if (v == pd::texpack::kSlotRemastered || v == pd::texpack::kSlotN64) {
      if (v == pd::texpack::kSlotN64 && !rom_ready) return false;
      *index = pd::texpack::IndexFor("");
      *n64 = v == pd::texpack::kSlotN64;
      return true;
    }
    if (pd::texpack::GetLookState(v) != pd::texpack::LookState::kKnown) return false;
    const bool wants_n64 = pd::texpack::PackPrefersN64(v);
    if (wants_n64 && !rom_ready && rom_coming) return false;
    *index = pd::texpack::IndexFor(v);
    *n64 = wants_n64 && rom_ready;
    return true;
  }

  // Each frame: the slot not shown is the standby (pd_texture_packs.h), which Plume keeps
  // ready so G shows it in the next frame. None: nothing kept (no memory for it). A slot
  // wanting the N64 look starts the ROM's load if it is there and not loaded.
  static void UpdateStandby() {
    // (every 100 ms: a slot's value is checked against the packs folder)
    static auto last = std::chrono::steady_clock::time_point{};
    const auto now = std::chrono::steady_clock::now();
    if (now - last < std::chrono::milliseconds(100)) return;
    last = now;
    const int other = pd::texpack::ActiveSlot() == 1 ? 2 : 1;
    std::shared_ptr<const pd::texpack::Index> index;
    bool n64 = false;
    const bool ok = SlotLookNow(other, &index, &n64);
    if (!ok && PlumeRunning()) {
      const std::string v = SlotValue(other);
      const bool wants_n64 = v == pd::texpack::kSlotN64 ||
                             (IsPackValue(v) && pd::texpack::GetLookState(v) == pd::texpack::LookState::kKnown &&
                              pd::texpack::PackPrefersN64(v));
      if (wants_n64 && pd::n64tex::GetStatus() == pd::n64tex::Status::kIdle && pd::n64tex::RomPresent())
        pd::n64tex::BeginLoad();
    }
    pd::texpack::SetStandby(std::move(index), n64, ok);
  }

  // Shows slot `slot`: false (nothing changed) when it is None or can't be drawn
  // (N64 without a usable ROM or Plume; a pack without Plume), with a notice if asked.
  // Kept ready (the standby, above): shown in the next frame, and the look shown until
  // then becomes the standby. Otherwise Remastered and N64 are shown at once; a pack is
  // applied (above), the look shown until then staying.
  static bool ApplyTextureSlot(int slot, bool notice) {
    const std::string v = SlotValue(slot);
    if (v == pd::texpack::kSlotNone) return false;
    {
      std::shared_ptr<const pd::texpack::Index> index;
      bool n64 = false;
      if (SlotLookNow(slot, &index, &n64) && pd::texpack::SwapToStandby(index, n64)) {
        CancelApply();
        pd::texpack::SetActiveSlot(slot);
        SavePcSettings();
        REXLOG_INFO("[texslot] Texture Pack {} shown at once (kept ready): {} ({} look)", slot, v,
                    n64 ? "N64" : "remastered");
        return true;
      }
    }
    if (v == pd::texpack::kSlotRemastered) {
      CancelApply();
      DrawLook("", false);
    } else if (v == pd::texpack::kSlotN64) {
      if (!N64Usable(notice)) return false;
      CancelApply();
      DrawLook("", true);
    } else {
      if (!PlumeRunning()) {
        if (notice) rex::kernel::xam::netplay::ShowNotice("Texture packs need the Plume renderer.");
        return false;
      }
      StartApply(slot, v);
    }
    pd::texpack::SetActiveSlot(slot);
    SavePcSettings();
    REXLOG_INFO("[texslot] Texture Pack {} chosen: {}{}", slot, v,
                IsPackValue(v) ? std::string() : fmt::format(" ({} look)", pd::n64tex::Enabled() ? "N64" : "remastered"));
    return true;
  }

  // The Switch Graphics key / D-pad Down: the other slot, unless it is None.
  static void ToggleTextureSlot() {
    const int other = pd::texpack::ActiveSlot() == 1 ? 2 : 1;
    if (SlotValue(other) == pd::texpack::kSlotNone) {
      REXLOG_INFO("[texslot] switch: Texture Pack {} is None, nothing to switch to", other);
      return;
    }
    ApplyTextureSlot(other, true);
  }

  // A slot's new value (the Texture Packs rows, the test pipe): refused (with a notice)
  // if it can't be drawn; otherwise saved and shown at once, or for slot 2's None,
  // slot 1 shown if 2 was.
  static bool SetTextureSlot(int slot, const std::string& value) {
    const std::string before = pd::texpack::Slot(slot);
    pd::texpack::SetSlot(slot, value);
    if (value == pd::texpack::kSlotNone) {
      if (pd::texpack::ActiveSlot() == slot) ApplyTextureSlot(1, true);
      SavePcSettings();
      REXLOG_INFO("[texslot] Texture Pack {} = None", slot);
      return true;
    }
    if (!ApplyTextureSlot(slot, true)) {
      pd::texpack::SetSlot(slot, before);
      return false;
    }
    return true;
  }

  // The test pipe's texpack: Texture Pack 1, shown.
  static bool PutPackInSlot1(const std::string& name) {
    return SetTextureSlot(1, name.empty() ? std::string(pd::texpack::kSlotRemastered) : name);
  }

  // A pack just imported or downloaded: installed only (the user, 4dr). It is in both
  // Texture Pack rows' lists from now, and nothing switches on by itself: the player
  // chooses it in Texture Pack 1 or 2. Its look is measured now, in the background, so
  // choosing it later is quick.
  // A pack installed again over itself is indexed and measured again; if the slot shown
  // holds it, it is applied again (the other slot's standby follows by itself).
  static inline std::vector<std::string> packs_to_measure_;
  static void PackInstalledNow(const std::string& name) {
    pd::texpack::ListPacks(true);
    pd::texpack::ForgetLook(name);
    if (!PlumeRunning()) return;
    const int shown = pd::texpack::ActiveSlot();
    if (pd::texpack::Slot(shown) == name) ApplyTextureSlot(shown, false);
    else if (!pd::texpack::StartMeasure(name) &&
             std::find(packs_to_measure_.begin(), packs_to_measure_.end(), name) == packs_to_measure_.end())
      packs_to_measure_.push_back(name);  // (the bank not loaded yet: tried again each frame)
    REXLOG_INFO("[texslot] \"{}\" installed: in both Texture Pack lists, not switched on", name);
  }
  static void TickPacksToMeasure() {
    for (size_t i = 0; i < packs_to_measure_.size();) {
      if (pd::texpack::GetLookState(packs_to_measure_[i]) != pd::texpack::LookState::kUnknown ||
          pd::texpack::StartMeasure(packs_to_measure_[i]))
        packs_to_measure_.erase(packs_to_measure_.begin() + std::ptrdiff_t(i));
      else
        ++i;
    }
  }

  // Once, at start (before the N64 ROM's load is started): fills empty slots from a
  // settings file from before them (the look and pack in use become Texture Pack 1;
  // Texture Pack 2 None), then draws the shown slot. Problems are left to
  // TickN64Textures as before (its notice once the window is up).
  static void EnsureTextureSlots() {
    static bool done = false;
    if (done) return;
    done = true;
    const bool n64_before = pd::n64tex::Enabled();
    const std::string pack_before = pd::texpack::ChosenPack();
    bool changed = false;
    if (pd::texpack::Slot(1).empty()) {
      changed = true;
      const std::string pack = pd::texpack::ChosenPack();
      const std::string value = !pack.empty() && PackInstalled(pack) ? pack
                                : pd::n64tex::Enabled()               ? pd::texpack::kSlotN64
                                                                      : pd::texpack::kSlotRemastered;
      pd::texpack::SetSlot(1, value);
      REXLOG_INFO("[texslot] Texture Pack 1 set from the settings before slots: {}", value);
    }
    if (pd::texpack::Slot(2).empty()) {
      pd::texpack::SetSlot(2, pd::texpack::kSlotNone);
      changed = true;
    }
    // The game always starts on Texture Pack 1 (the user, 4dv): G's choice lasts a session.
    const int slot = 1;
    changed = changed || slot != pd::texpack::ActiveSlot();
    const std::string v = SlotValue(slot);
    bool apply = false;
    if (v == pd::texpack::kSlotRemastered) {
      DrawLook("", false);
    } else if (v == pd::texpack::kSlotN64) {
      DrawLook("", true);
    } else if (pd::texpack::GetLookState(v) == pd::texpack::LookState::kKnown) {
      // Its look known (pd-look.txt): drawn from the first frame (nothing on screen yet to
      // prepare; over the N64 look, Plume holds the pack back until the ROM is loaded).
      DrawLook(v, pd::texpack::PackPrefersN64(v) && pd::n64tex::RomPresent());
    } else {
      // Not known yet (copied in by hand, or measured before the ROM was imported): the
      // remastered look without it until it is measured and prepared (TickApply).
      DrawLook("", false);
      apply = PlumeRunning();
    }
    pd::texpack::SetActiveSlot(slot);
    if (changed || n64_before != pd::n64tex::Enabled() || pack_before != pd::texpack::ChosenPack()) SavePcSettings();
    REXLOG_INFO("[texslot] at start: Texture Pack 1 = {}, Texture Pack 2 = {}; {} shown ({}{} look)", SlotValue(1),
                SlotValue(2), slot, apply ? "being applied; meanwhile the " : "",
                pd::n64tex::Enabled() ? "N64" : "remastered");
    if (apply) StartApply(slot, v, true);
  }

  // ---- Settings > Graphics > Texture Packs -----------------------------------
  // A page of its own (built like Stick Settings; "Experimental" until 4du): the two looks G
  // switches between (Texture Pack 1 / 2), Import Texture Pack... (the one way in for an N64
  // ROM, a texture pack's folder or .zip, and loose pictures named by texture number), and
  // Texture Tools, a page of its own: the packs folder, the dump folder, and Dump Game
  // Textures... (a list of the texture sources: Remastered, N64 with a ROM, each installed
  // pack). HANDOVER 4cn, 4dm, 4du. The first GitHub downloader (Get Texture Packs, 4dl-4dt) and
  // the Import N64 ROM row went in 4du; Download Texture Packs... (pinned packs only, 4ec) came
  // back after Import Texture Pack....
  //
  // exp_strings_ (guest): labels 0-8 (kExpTitle..kExpDump, 32 bytes each), the values from
  // +384 (Remastered, N64, Off, On, None, 16 each), the listed packs' names from +512 (48 each).
  enum : int {
    kExpTitle, kExpSlot1, kExpSlot2, kExpImport, kExpDownload, kExpTools, kExpOpenFolder, kExpOpenDump, kExpDump,
    kExpLabelCount
  };
  static_assert(kExpLabelCount * 32 <= 384, "Texture Packs labels overlap the values");
  static constexpr uint32_t kExpValues = 384, kExpPackNames = 512, kExpNameSize = 48;
  static constexpr uint32_t kExpStringsSize = kExpPackNames + uint32_t(pd::texpack::kMaxListed) * kExpNameSize;
  static inline uint32_t exp_strings_ = 0;
  static inline uint32_t exp_dialog_ = 0;
  static uint32_t ExpValue(int i) { return exp_strings_ + kExpValues + uint32_t(i) * 16; }  // 0 Remastered .. 4 None

  template <int N>
  static void PdExpLabel(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = exp_strings_ + uint32_t(N) * 32; }

  // Texture Pack 1 / 2's label: "(applying)" after it while its pack is being applied (4do).
  template <int Slot>
  static void PdExpSlotLabel(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t addr = exp_strings_ + uint32_t(Slot == 2 ? kExpSlot2 : kExpSlot1) * 32;
    int slot = 0;
    const bool applying = !ApplyingPack(&slot).empty() && slot == Slot;
    const std::string text = std::string("Texture Pack ") + char('0' + Slot) + (applying ? " (applying)" : "") + "\n";
    if (mem && exp_strings_) WriteGuestBytes(mem, addr, text.c_str(), text.size() + 1);
    ctx.r3.u64 = addr;
  }

  static void WriteExpStrings(rex::memory::Memory* mem) {
    if (!exp_strings_) exp_strings_ = mem->SystemHeapAlloc(kExpStringsSize);
    if (!exp_strings_) return;
    // (our own rows: the same English text in every language, like the game's other PC rows)
    static const char* const kLabels[] = {"Texture Packs\n",          "Texture Pack 1\n",
                                          "Texture Pack 2\n",         "Import Texture Pack...\n",
                                          "Download Texture Packs...\n",
                                          "Texture Tools\n",          "Open Texture Packs Folder\n",
                                          "Open Texture Dump Folder\n", "Dump Game Textures...\n"};
    static_assert(std::size(kLabels) == kExpLabelCount);
    for (int i = 0; i < kExpLabelCount; ++i)
      WriteGuestBytes(mem, exp_strings_ + uint32_t(i) * 32, kLabels[i], strlen(kLabels[i]) + 1);
    static const char* const kValues[] = {"Remastered", "N64", "Off", "On", "None"};
    for (int i = 0; i < 5; ++i) WriteGuestBytes(mem, ExpValue(i), kValues[i], strlen(kValues[i]) + 1);
  }

  // A list row's value text (the dropdowns: Texture Pack 1 / 2, Dump Game Textures...):
  // Remastered / N64 / None from the fixed values, an installed pack by name from its buffer
  // (one per place in the pack list, as every list shows the packs alike).
  static uint32_t ExpChoiceText(rex::memory::Memory* mem, const std::string& v) {
    if (v == pd::texpack::kSlotNone) return ExpValue(4);
    if (v == pd::texpack::kSlotRemastered) return ExpValue(0);
    if (v == pd::texpack::kSlotN64) return ExpValue(1);
    const std::vector<std::string> packs = pd::texpack::ListPacks();
    const auto it = std::find(packs.begin(), packs.end(), v);
    if (it == packs.end() || !mem) return ExpValue(0);
    const uint32_t k = uint32_t(it - packs.begin());
    const std::string shown = v.substr(0, kExpNameSize - 1);
    const uint32_t addr = exp_strings_ + kExpPackNames + k * kExpNameSize;
    WriteGuestBytes(mem, addr, shown.c_str(), shown.size() + 1);
    return addr;
  }

  // Texture Pack 1 / 2 (same op protocol as PdResolutionMenuHandler): slot 1 lists
  // Remastered, N64, then each installed pack by name; slot 2 None first. The list is
  // read again each time (a pack just imported is in both at once).
  static std::vector<std::string> SlotChoices(int slot) {
    std::vector<std::string> v;
    if (slot == 2) v.push_back(pd::texpack::kSlotNone);
    v.push_back(pd::texpack::kSlotRemastered);
    v.push_back(pd::texpack::kSlotN64);
    for (const std::string& p : pd::texpack::ListPacks()) v.push_back(p);
    return v;
  }

  template <int Slot>
  static void PdExpSlotHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32, data = ctx.r5.u32;
    uint32_t ret = 0;
    const std::vector<std::string> choices = SlotChoices(Slot);
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(choices.size()));
        break;
      case 3: {
        const uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        ret = i < choices.size() ? ExpChoiceText(mem, choices[i]) : ExpValue(Slot == 2 ? 4 : 0);
        break;
      }
      case 6: {
        const uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i < choices.size() && choices[i] != SlotValue(Slot)) SetTextureSlot(Slot, choices[i]);
        break;
      }
      case 7: {
        const std::string now = SlotValue(Slot);
        uint32_t i = 0;
        for (size_t k = 0; k < choices.size(); ++k)
          if (choices[k] == now) i = uint32_t(k);
        if (mem) WriteGuestU32(mem, data, i);
        break;
      }
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // ---- Settings > Graphics > Texture Packs > Download Texture Packs... ------------------
  // A page of its own (pd_pack_download.h): one press row per approved pack, the packs built
  // into this game version (pinned: repository, release tag, file, size, SHA-256; HANDOVER
  // 4ec). Opening it lists them (no network); pressing one checks its release with GitHub
  // (immutable, the same file, size and checksum), downloads it, checks it against the pinned
  // SHA-256 and installs it (then it is in both Texture Pack rows; nothing switches on by
  // itself, 4dr). Its state after its name, live: the size, "Checking release...",
  // "Downloading 45%", "Checking...", "Installing...", "Preparing...", "Installed",
  // "Texture Pack 1" / "2" / "1 and 2", "In use", "Update" (an older version is installed), or
  // why it failed. Press again during a download: cancel. With no approved packs row 0 says so.
  // Unused rows answer op 24 (hidden). No notices while the page is open (the rows say it all,
  // 4dm); a download carries on when the page is closed, and one notice says when it is done.
  // The first, unpinned downloader of this page (4dl-4dt) was removed in 4du.
  static constexpr int kPackRows = 8;             // rows (packs, or row 0 alone: none approved)
  static constexpr uint32_t kPackStride = 112;    // one row's text
  static inline uint32_t packs_strings_ = 0;      // title (32), then rows 0..kPackRows-1
  static inline uint32_t packs_dialog_ = 0;
  static inline bool packs_page_open_ = false;
  // A failed download's row text (asset file -> text) until the pack is pressed again; and a
  // short-lived note on a row ("one at a time").
  static inline std::mutex pack_notes_mutex_;
  static inline std::map<std::string, std::string> pack_row_failed_;
  static inline std::string pack_row_note_file_, pack_row_note_;
  static inline std::chrono::steady_clock::time_point pack_row_note_until_{};

  static std::string PackMegaBytes(uint64_t bytes) {
    if (bytes >= (1000ull << 20)) {
      char text[32];
      std::snprintf(text, sizeof(text), "%.1f GB", double(bytes) / double(1ull << 30));
      return text;
    }
    return std::to_string((bytes + (1u << 19)) >> 20) + " MB";
  }

  // A pack row's state (what follows its name).
  static std::string PackRowState(const pd::packdl::Status& st, size_t i) {
    using pd::packdl::State;
    const pd::packdl::Asset& a = st.assets[i];
    if (st.current == int(i)) {
      switch (st.state) {
        case State::kChecking:
          return "Checking release...";
        case State::kDownloading: {
          const uint64_t total = st.total ? st.total : a.size;
          const int pct = total ? int(st.done * 100 / total) : 0;
          return "Downloading " + std::to_string(std::min(pct, 99)) + "%";
        }
        case State::kVerifying:
          return "Checking...";
        case State::kImporting:
          return "Installing...";
        default:
          break;
      }
    }
    {
      std::lock_guard<std::mutex> lock(pack_notes_mutex_);
      if (pack_row_note_file_ == a.file && std::chrono::steady_clock::now() < pack_row_note_until_)
        return pack_row_note_;
      if (const auto it = pack_row_failed_.find(a.file); it != pack_row_failed_.end()) return it->second;
    }
    // Being applied (its look measured, its pictures prepared): until it is shown (4do).
    if (const std::string applying = ApplyingPack(); !applying.empty() && applying == a.name)
      return "Applying textures...";
    const std::string chosen = pd::texpack::ChosenPack();
    if (!chosen.empty() && chosen == a.name) return "In use";
    bool older = false;
    for (const std::string& p : pd::texpack::ListPacks()) {
      if (p != a.name) {
        if (pd::packdl::BaseName(p) == a.base) older = true;
        continue;
      }
      // Installed (4dr): its look measured just after the install ("Preparing..."), then
      // which Texture Pack row holds it, if one does.
      if (pd::texpack::GetLookState(p) == pd::texpack::LookState::kMeasuring) return "Preparing...";
      const bool in1 = pd::texpack::Slot(1) == p, in2 = pd::texpack::Slot(2) == p;
      if (in1 && in2) return "Texture Pack 1 and 2";
      if (in1 || in2) return in1 ? "Texture Pack 1" : "Texture Pack 2";
      return "Installed";
    }
    return older ? "Update  " + PackMegaBytes(a.size) : PackMegaBytes(a.size);
  }

  // Row `row`'s text: the pack in that place, or (none approved) row 0 saying so.
  static std::string PacksRowText(int row) {
    const pd::packdl::Status st = pd::packdl::Get();
    if (st.assets.empty()) return row == 0 ? std::string("No texture packs to download in this version") : std::string();
    const size_t i = size_t(row);
    if (i >= st.assets.size()) return std::string();
    return st.assets[i].shown + "   " + PackRowState(st, i);
  }

  template <int N>
  static void PdPacksRowLabel(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !packs_strings_) {
      ctx.r3.u64 = 0;
      return;
    }
    const uint32_t addr = packs_strings_ + 32 + uint32_t(N) * kPackStride;
    WriteMenuText(mem, addr, PacksRowText(N), kPackStride);
    ctx.r3.u64 = addr;
  }
  static void PdPacksTitle(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = packs_strings_; }

  // A short-lived text in a pack's row (3 s).
  static void NoteOnPackRow(const std::string& file, const std::string& text) {
    std::lock_guard<std::mutex> lock(pack_notes_mutex_);
    pack_row_note_file_ = file;
    pack_row_note_ = text;
    pack_row_note_until_ = std::chrono::steady_clock::now() + std::chrono::seconds(3);
  }

  // A press on row `row` of the page (also the test pipe's packpress).
  static void PacksPress(int row) {
    const pd::packdl::Status st = pd::packdl::Get();
    const size_t i = size_t(row);
    if (i >= st.assets.size()) return;
    const pd::packdl::Asset& a = st.assets[i];
    {
      std::lock_guard<std::mutex> lock(pack_notes_mutex_);
      pack_row_failed_.erase(a.file);
    }
    if (pd::packdl::Busy()) {
      if (st.current == int(i)) pd::packdl::Cancel();
      else NoteOnPackRow(a.file, "Wait - one download at a time");
      return;
    }
    // An installed pack: chosen in the Texture Pack rows, not here (4dr).
    const std::vector<std::string> installed = pd::texpack::ListPacks(true);
    if (std::find(installed.begin(), installed.end(), a.name) != installed.end()) {
      NoteOnPackRow(a.file, PlumeRunning() ? "Choose it in Texture Pack 1 or 2" : "Needs the Plume renderer");
      return;
    }
    if (!PlumeRunning()) {
      NoteOnPackRow(a.file, "Needs the Plume renderer");
      return;
    }
    pd::packdl::StartDownload(int(i));
  }

  template <int N>
  static void PdPacksRowHandler(PPCContext& ctx, uint8_t*) {
    const uint32_t op = ctx.r3.u32;
    ctx.r3.u64 = 0;
    if (op == 6) {
      PacksPress(N);
    } else if (op == 24 && N > 0) {  // hidden: rows past the last pack (all but row 0 with none)
      const pd::packdl::Status st = pd::packdl::Get();
      ctx.r3.u64 = size_t(N) < st.assets.size() ? 0 : 1;
    }
  }

  template <std::size_t... I>
  static void FillPacksThunks(std::index_sequence<I...>, PPCFunc** labels, PPCFunc** handlers) {
    ((labels[I] = &PdPacksRowLabel<int(I)>, handlers[I] = &PdPacksRowHandler<int(I)>), ...);
  }

  // Builds the page (once, before the Texture Packs page that opens it).
  static void BuildPacksPage(rex::memory::Memory* mem, rex::runtime::FunctionDispatcher* fd) {
    if (packs_dialog_ || !fd) return;
    constexpr uint32_t kRows = kPackRows;
    if (!packs_strings_) packs_strings_ = mem->SystemHeapAlloc(32 + kRows * kPackStride);
    if (!packs_strings_) return;
    WriteGuestBytes(mem, packs_strings_, "Download Texture Packs\n", 24);
    PPCFunc* labels[kRows];
    PPCFunc* handlers[kRows];
    FillPacksThunks(std::make_index_sequence<kRows>{}, labels, handlers);
    const uint32_t title = fd->AllocateThunk(&PdPacksTitle, 0);
    const uint32_t items = mem->SystemHeapAlloc((kRows + 1) * 20 + 24);
    if (!title || !items) return;
    for (uint32_t i = 0; i < kRows; ++i) {
      const uint32_t label = fd->AllocateThunk(labels[i], 0), handler = fd->AllocateThunk(handlers[i], 0);
      if (!label || !handler) return;
      const uint32_t words[5] = {0x04000000, 0, label, 0, handler};
      for (int w = 0; w < 5; ++w) WriteGuestU32(mem, items + i * 20 + uint32_t(w) * 4, words[w]);
    }
    const uint32_t term = items + kRows * 20;
    WriteGuestU32(mem, term, 0x1D000000);
    for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + uint32_t(w) * 4, 0);
    const uint32_t dialog = term + 20;
    const uint32_t dialog_words[6] = {0x01000000, title, items, 0, 0, 0};
    for (int w = 0; w < 6; ++w) WriteGuestU32(mem, dialog + uint32_t(w) * 4, dialog_words[w]);
    packs_dialog_ = dialog;
    REXLOG_INFO("[menu_patch] Download Texture Packs dialog at 0x{:08X} (items 0x{:08X})", dialog, items);
  }

  // Each frame: the page opening (the list) and finished work. While the page is open its
  // rows say everything; a download that ends while it is closed gets one notice.
  static void TickPackDownload() {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    bool on_page = false;
    if (mem && packs_dialog_) {
      const uint32_t dlg = ReadGuestU32(mem, kMenuCurDialog);
      on_page = dlg >= 0x40000000 && dlg < 0xA0000000 && ReadGuestU32(mem, dlg) == packs_dialog_;
    }
    if (on_page && !packs_page_open_) {
      pd::packdl::List();
      REXLOG_INFO("[packdl] Download Texture Packs opened: {} approved pack(s)", pd::packdl::Get().assets.size());
    }
    packs_page_open_ = on_page;
    const pd::packdl::Status st = pd::packdl::Get();
    for (const pd::packdl::Result& r : pd::packdl::TakeResults()) {
      std::string shown;
      for (const pd::packdl::Asset& a : st.assets)
        if (a.file == r.file) shown = a.shown;
      if (shown.empty()) shown = r.pack;
      if (r.ok && !r.pack.empty()) {
        PackInstalledNow(r.pack);  // installed only: chosen in the Texture Pack rows (4dr)
        if (!on_page)
          rex::kernel::xam::netplay::ShowNotice("Texture pack downloaded: " + shown +
                                                (PlumeRunning() ? ". Choose it in Texture Pack 1 or 2."
                                                                : ". Texture packs need the Plume renderer."));
      } else if (!r.ok && !r.file.empty()) {
        if (!r.row.empty()) {
          std::lock_guard<std::mutex> lock(pack_notes_mutex_);
          pack_row_failed_[r.file] = r.row;
        }
        if (!on_page) rex::kernel::xam::netplay::ShowNotice(r.message);
      }
    }
  }

  // ---- Import Texture Pack... -------------------------------------------------
  // One Windows file picker (owned by the game window, so it stays in front of it, fullscreen
  // included; on a thread of its own) for files: an N64 ROM, a texture pack's .zip, or
  // pictures named by texture number (several at once). Its "Import a folder instead..."
  // button closes it and opens the folder picker, for a pack's folder. What was picked is
  // identified by its content (pd_assets_import.h Identify), not its extension, and imported
  // on that thread (RunImport); the results are applied on the UI thread
  // (TickExperimental). pd_test_pick: a path (several separated by '|') used instead of the
  // picker. HANDOVER 4du.
  struct PickResult {
    bool ok, rom;
    std::string message, name;
    bool info = false;  // "Installing ..." while it works (HANDOVER 4dv): shown, nothing else
  };
  // Shows `text` at once from the import's thread (the next UI tick).
  static void ImportProgress(std::string text) {
    std::lock_guard<std::mutex> lock(pick_mutex_);
    pick_results_.push_back(PickResult{false, false, std::move(text), {}, true});
  }
  static inline std::atomic<bool> picker_busy_{false};
  static inline std::mutex pick_mutex_;
  static inline std::vector<PickResult> pick_results_;

#if !defined(_WIN32)
  // Linux: the desktop's own file picker (kdialog on SteamOS's KDE, else zenity; on the picker's
  // thread). Cancelling it offers a pack's folder instead: Windows has a button for that in the
  // picker itself.
  static std::vector<std::filesystem::path> PickForImport(HWND) {
    bool available = false;
    std::vector<std::filesystem::path> out = pd_linux::PickFiles(
        "Import: an N64 ROM, a texture pack's .zip, or pictures named by texture number",
        "*.zip *.png *.jpg *.jpeg *.z64 *.n64 *.v64", false, &available);
    if (!available) {
      ImportProgress("No file picker found (kdialog or zenity). Put texture packs into the texture packs folder "
                     "(Texture Tools > Open Texture Packs Folder) instead.");
      return out;
    }
    if (out.empty() &&
        pd_linux::Ask("Perfect Dark", "Import a texture pack's folder instead?", "Choose a Folder...", "Cancel"))
      out = pd_linux::PickFiles("Import a texture pack's folder", "", true, nullptr);
    return out;
  }
#else
  // The picker's "Import a folder instead..." button: closes the file picker and asks for the
  // folder picker next.
  class PickEvents final : public IFileDialogEvents, public IFileDialogControlEvents {
   public:
    bool folder_wanted = false;
    IFACEMETHODIMP QueryInterface(REFIID riid, void** out) override {
      if (riid == __uuidof(IUnknown) || riid == __uuidof(IFileDialogEvents)) {
        *out = static_cast<IFileDialogEvents*>(this);
      } else if (riid == __uuidof(IFileDialogControlEvents)) {
        *out = static_cast<IFileDialogControlEvents*>(this);
      } else {
        *out = nullptr;
        return E_NOINTERFACE;
      }
      AddRef();
      return S_OK;
    }
    IFACEMETHODIMP_(ULONG) AddRef() override { return ULONG(++refs_); }
    IFACEMETHODIMP_(ULONG) Release() override { return ULONG(--refs_); }  // (on the stack)
    IFACEMETHODIMP OnFileOk(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnFolderChanging(IFileDialog*, IShellItem*) override { return S_OK; }
    IFACEMETHODIMP OnFolderChange(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnSelectionChange(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnShareViolation(IFileDialog*, IShellItem*, FDE_SHAREVIOLATION_RESPONSE*) override { return S_OK; }
    IFACEMETHODIMP OnTypeChange(IFileDialog*) override { return S_OK; }
    IFACEMETHODIMP OnOverwrite(IFileDialog*, IShellItem*, FDE_OVERWRITE_RESPONSE*) override { return S_OK; }
    IFACEMETHODIMP OnItemSelected(IFileDialogCustomize*, DWORD, DWORD) override { return S_OK; }
    IFACEMETHODIMP OnButtonClicked(IFileDialogCustomize* customize, DWORD id) override {
      if (id != kFolderButton) return S_OK;
      folder_wanted = true;
      IFileDialog* dialog = nullptr;
      if (SUCCEEDED(customize->QueryInterface(IID_PPV_ARGS(&dialog)))) {
        dialog->Close(HRESULT_FROM_WIN32(ERROR_CANCELLED));
        dialog->Release();
      }
      return S_OK;
    }
    IFACEMETHODIMP OnCheckButtonToggled(IFileDialogCustomize*, DWORD, BOOL) override { return S_OK; }
    IFACEMETHODIMP OnControlActivating(IFileDialogCustomize*, DWORD) override { return S_OK; }
    static constexpr DWORD kFolderButton = 1;

   private:
    long refs_ = 1;
  };

  static std::vector<std::filesystem::path> PickForImport(HWND owner) {
    std::vector<std::filesystem::path> out;
    const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    auto paths_of = [&out](IShellItemArray* items) {
      DWORD n = 0;
      if (!items || FAILED(items->GetCount(&n))) return;
      for (DWORD i = 0; i < n; ++i) {
        IShellItem* item = nullptr;
        if (FAILED(items->GetItemAt(i, &item))) continue;
        PWSTR path = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
          out.emplace_back(path);
          CoTaskMemFree(path);
        }
        item->Release();
      }
    };
    PickEvents events;
    IFileOpenDialog* dialog = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
      DWORD options = 0;
      dialog->GetOptions(&options);
      dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST | FOS_ALLOWMULTISELECT);
      const COMDLG_FILTERSPEC types[] = {
          {L"Texture packs, pictures and N64 ROMs (*.zip, *.png, *.jpg, *.z64, *.n64, *.v64)",
           L"*.zip;*.png;*.jpg;*.jpeg;*.z64;*.n64;*.v64"},
          {L"All files", L"*.*"}};
      dialog->SetFileTypes(2, types);
      dialog->SetTitle(L"Import: an N64 ROM, a texture pack's .zip, or pictures named by texture number");
      dialog->SetOkButtonLabel(L"Import");
      IFileDialogCustomize* customize = nullptr;
      if (SUCCEEDED(dialog->QueryInterface(IID_PPV_ARGS(&customize)))) {
        customize->AddPushButton(PickEvents::kFolderButton, L"Import a folder instead...");
        customize->Release();
      }
      DWORD cookie = 0;
      const bool advised = SUCCEEDED(dialog->Advise(&events, &cookie));
      if (SUCCEEDED(dialog->Show(owner))) {
        IShellItemArray* items = nullptr;
        if (SUCCEEDED(dialog->GetResults(&items))) {
          paths_of(items);
          items->Release();
        }
      }
      if (advised) dialog->Unadvise(cookie);
      dialog->Release();
    }
    if (events.folder_wanted && out.empty()) {
      IFileOpenDialog* folders = nullptr;
      if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&folders)))) {
        DWORD options = 0;
        folders->GetOptions(&options);
        folders->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_PICKFOLDERS);
        folders->SetTitle(L"Import a texture pack's folder");
        folders->SetOkButtonLabel(L"Import");
        if (SUCCEEDED(folders->Show(owner))) {
          IShellItemArray* items = nullptr;
          if (SUCCEEDED(folders->GetResults(&items))) {
            paths_of(items);
            items->Release();
          }
        }
        folders->Release();
      }
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return out;
  }
#endif

  // Imports what was picked: each folder or .zip as a texture pack, each N64 ROM as the ROM,
  // and the pictures together as one new pack; anything else is named and refused. On the
  // picker's thread (or the test pipe's); the results go to TickExperimental.
  static void RunImport(const std::vector<std::filesystem::path>& picked, bool test) {
    std::vector<PickResult> results;
    std::vector<std::filesystem::path> pictures;
    for (const std::filesystem::path& src : picked) {
      std::string detail;
      const pd::assets::InputKind kind = pd::assets::Identify(src, &detail);
      REXLOG_INFO("[import] {}: {}", pd::update::Narrow(src.wstring()),
                  kind == pd::assets::InputKind::kFolder  ? "a folder"
                  : kind == pd::assets::InputKind::kZip   ? "a .zip"
                  : kind == pd::assets::InputKind::kRom   ? "an N64 ROM"
                  : kind == pd::assets::InputKind::kPicture ? "a picture"
                                                            : "not usable");
      PickResult r{false, false, {}, {}};
      switch (kind) {
        case pd::assets::InputKind::kFolder:
        case pd::assets::InputKind::kZip: {
          int count = 0;
          ImportProgress("Installing texture pack \"" +
                         pd::assets::ReadablePackName(pd::update::Narrow(
                             (kind == pd::assets::InputKind::kZip ? src.stem() : src.filename()).wstring())) +
                         "\"...");
          r.ok = pd::assets::ImportTexturePack(src, pd::texpack::PacksFolder(), &r.name, &count, &r.message);
          break;
        }
        case pd::assets::InputKind::kRom:
          r.rom = true;
          ImportProgress("Reading the N64 ROM " + pd::update::Narrow(src.filename().wstring()) + "...");
          r.ok = pd::assets::ImportN64Rom(src, pd::n64tex::RomFolder(), &r.name, &r.message);
          break;
        case pd::assets::InputKind::kPicture:
          pictures.push_back(src);
          continue;
        default:
          r.message = "Not imported: " + pd::update::Narrow(src.filename().wstring()) + " - " + detail + ".";
          break;
      }
      results.push_back(std::move(r));
    }
    if (!pictures.empty()) {
      PickResult r{false, false, {}, {}};
      int count = 0;
      ImportProgress("Adding " + std::to_string(pictures.size()) +
                     (pictures.size() == 1 ? " picture" : " pictures") + " as a texture pack...");
      r.ok = pd::assets::ImportPictures(pictures, pd::texpack::PacksFolder(), &r.name, &count, &r.message);
      results.push_back(std::move(r));
    }
    for (const PickResult& r : results) REXLOG_INFO("[import] {}{}", test ? "(test) " : "", r.message);
    std::lock_guard<std::mutex> lock(pick_mutex_);
    for (PickResult& r : results) pick_results_.push_back(std::move(r));
  }

  static void StartImport() {
    PerfectDarkApp* app = current_instance_;
    if (!app || picker_busy_.exchange(true)) return;
    HWND owner = app->window() ? static_cast<HWND>(app->window()->GetNativeWindowHandle()) : nullptr;
    const std::string test_pick = rex::cvar::GetFlagByName("pd_test_pick");
    std::thread([owner, test_pick]() {
      std::vector<std::filesystem::path> picked;
      if (test_pick.empty()) {
        picked = PickForImport(owner);
      } else {
        for (size_t start = 0; start <= test_pick.size();) {
          const size_t bar = test_pick.find('|', start);
          const std::string one = test_pick.substr(start, bar == std::string::npos ? std::string::npos : bar - start);
          if (!one.empty()) picked.push_back(std::filesystem::path(std::u8string(one.begin(), one.end())));
          if (bar == std::string::npos) break;
          start = bar + 1;
        }
      }
      if (!picked.empty()) RunImport(picked, false);
      picker_busy_ = false;
    }).detach();
  }

  static void PdExpImportHandler(PPCContext& ctx, uint8_t*) {
    if (ctx.r3.u32 == 6) StartImport();
    ctx.r3.u64 = 0;
  }

  // ---- Texture Tools ------------------------------------------------------------
  static void PdExpOpenFolderHandler(PPCContext& ctx, uint8_t*) {
    if (ctx.r3.u32 == 6) {
      const std::filesystem::path folder = pd::texpack::PacksFolder();
      std::error_code ec;
      std::filesystem::create_directories(folder, ec);
#if defined(_WIN32)
      ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
      pd_linux::Open(folder.string());
#endif
    }
    ctx.r3.u64 = 0;
  }
  static void PdExpOpenDumpHandler(PPCContext& ctx, uint8_t*) {
    if (ctx.r3.u32 == 6) {
      const std::filesystem::path folder = pd::texpack::DumpFolder();
      std::error_code ec;
      std::filesystem::create_directories(folder, ec);
#if defined(_WIN32)
      ShellExecuteW(nullptr, L"open", folder.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
      pd_linux::Open(folder.string());
#endif
    }
    ctx.r3.u64 = 0;
  }

  // Dump Game Textures...: a list (a dropdown, as the Texture Pack rows') of the texture
  // sources - Remastered first, N64 when a ROM is imported, then every installed pack by
  // name - read again each time it opens; choosing one dumps it in the background, into a
  // folder of its own under resources\userdata\texture-dump (pd_texture_dump.h StartDump),
  // with a notice when it starts and one when it is done or failed. The row shows the source
  // dumped last. The as-drawn dump (only what a scene draws) stays as the cvar pd_texture_dump.
  static inline std::string dump_shown_ = pd::texpack::kSlotRemastered;
  static std::vector<std::string> DumpSources() {
    std::vector<std::string> v{pd::texpack::kSlotRemastered};
    if (pd::n64tex::RomPresent()) v.push_back(pd::texpack::kSlotN64);
    for (const std::string& p : pd::texpack::ListPacks()) v.push_back(p);
    return v;
  }
  static void StartDumpSource(const std::string& source, bool test) {
    auto notice = [test](const std::string& text) {
      if (test) REXLOG_INFO("[test] dump: {}", text);
      rex::kernel::xam::netplay::ShowNotice(text);
    };
    const std::vector<std::string> sources = DumpSources();
    if (std::find(sources.begin(), sources.end(), source) == sources.end()) {
      notice("Dump Game Textures: \"" + source + "\" isn't a texture source here.");
      return;
    }
    dump_shown_ = source;
    if (!pd::texdump::StartDump(source, notice)) notice("A texture dump is already running.");
  }
  static void PdExpDumpHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32, data = ctx.r5.u32;
    uint32_t ret = 0;
    const std::vector<std::string> sources = DumpSources();
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(sources.size()));
        break;
      case 3: {
        const uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        ret = i < sources.size() ? ExpChoiceText(mem, sources[i]) : ExpValue(0);
        break;
      }
      case 6: {
        const uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        // (op 6 comes when a choice is confirmed with A, not while moving through the list:
        // checked with the test pipe, HANDOVER 4du)
        if (i < sources.size()) StartDumpSource(sources[i], false);
        break;
      }
      case 7: {
        uint32_t i = 0;
        for (size_t k = 0; k < sources.size(); ++k)
          if (sources[k] == dump_shown_) i = uint32_t(k);
        if (mem) WriteGuestU32(mem, data, i);
        break;
      }
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // A page of press / spinner rows (the game's dialog layout: 20-byte items ending in
  // 0x1D, then the 24-byte dialog). Spinner rows (0x0C) as Settings > Graphics' own;
  // press rows (0x04, no dialog flag) as Check for Updates; a row that opens a page
  // (flag 0x04, the dialog in place of the handler) as Texture Packs itself is opened.
  // Returns the dialog (0 if it couldn't be made).
  struct ExpRow {
    uint32_t type, flags;
    PPCFunc* label;
    PPCFunc* handler;     // or null with `opens`
    uint32_t opens = 0;   // the dialog this row opens
  };
  static uint32_t BuildRowsPage(rex::memory::Memory* mem, rex::runtime::FunctionDispatcher* fd, PPCFunc* title_fn,
                                const ExpRow* rows, uint32_t count, const char* what) {
    const uint32_t title = fd->AllocateThunk(title_fn, 0);
    const uint32_t items = mem->SystemHeapAlloc((count + 1) * 20 + 24);
    if (!title || !items) return 0;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t label = fd->AllocateThunk(rows[i].label, 0);
      const uint32_t handler = rows[i].handler ? fd->AllocateThunk(rows[i].handler, 0) : rows[i].opens;
      if (!label || !handler) return 0;
      const uint32_t words[5] = {rows[i].type, rows[i].flags, label, 0, handler};
      for (int w = 0; w < 5; ++w) WriteGuestU32(mem, items + i * 20 + uint32_t(w) * 4, words[w]);
    }
    const uint32_t term = items + count * 20;
    WriteGuestU32(mem, term, 0x1D000000);
    for (int w = 1; w < 5; ++w) WriteGuestU32(mem, term + uint32_t(w) * 4, 0);
    const uint32_t dialog = term + 20;
    const uint32_t dialog_words[6] = {0x01000000, title, items, 0, 0, 0};
    for (int w = 0; w < 6; ++w) WriteGuestU32(mem, dialog + uint32_t(w) * 4, dialog_words[w]);
    REXLOG_INFO("[menu_patch] {} dialog at 0x{:08X} (items 0x{:08X})", what, dialog, items);
    return dialog;
  }

  // Builds the page (once; PatchVideoOptionsMenu, before its rows), in the order the user
  // asked for (4du; Download Texture Packs... added in 4ec): Texture Pack 1, Texture Pack 2,
  // Import Texture Pack..., Download Texture Packs..., Texture Tools;
  // Texture Tools: Open Texture Packs Folder, Open Texture Dump Folder, Dump Game Textures....
  static void BuildExperimentalPage(rex::memory::Memory* mem, rex::runtime::FunctionDispatcher* fd) {
    if (exp_dialog_ || !fd) return;
    WriteExpStrings(mem);
    if (!exp_strings_) return;
    BuildPacksPage(mem, fd);
    if (!packs_dialog_) return;
    const ExpRow tools[] = {
        {0x04000000, 0, &PdExpLabel<kExpOpenFolder>, &PdExpOpenFolderHandler},
        {0x04000000, 0, &PdExpLabel<kExpOpenDump>, &PdExpOpenDumpHandler},
        {0x0C000000, 0, &PdExpLabel<kExpDump>, &PdExpDumpHandler},
    };
    const uint32_t tools_dialog =
        BuildRowsPage(mem, fd, &PdExpLabel<kExpTools>, tools, uint32_t(std::size(tools)), "Texture Tools");
    if (!tools_dialog) return;
    const ExpRow rows[] = {
        {0x0C000000, 0, &PdExpSlotLabel<1>, &PdExpSlotHandler<1>},
        {0x0C000000, 0, &PdExpSlotLabel<2>, &PdExpSlotHandler<2>},
        {0x04000000, 0, &PdExpLabel<kExpImport>, &PdExpImportHandler},
        {0x04000000, 0x00000004, &PdExpLabel<kExpDownload>, nullptr, packs_dialog_},
        {0x04000000, 0x00000004, &PdExpLabel<kExpTools>, nullptr, tools_dialog},
    };
    exp_dialog_ = BuildRowsPage(mem, fd, &PdExpLabel<kExpTitle>, rows, uint32_t(std::size(rows)), "Texture Packs");
  }

  // ---- Settings > Start-Up, and the optional rows on other pages (2026-12-15; HANDOVER 4eq, 4er) ----
  // Optional changes players asked for (issues #38 to #43), each off by default so the game
  // looks as it shipped. They began on one page, "Other"; since the menu clean-up (4er) each
  // sits with its kind, and the page holds the start-up rows only, as "Start-Up" (the names
  // in the code still say Other). Start-Up (BuildRowsPage, the Settings row above Check for
  // Updates): Title Prompt (Original / Bottom Bar / Off: the title film's "Press START To Play"
  // as shipped, in grey in the lower black bar, or left out; pd_title_prompt and its hooks,
  // main.cpp; #40, Off asked by the user 2026-12-20), Show
  // Version (the version number in the film's corner, pd_show_version; #40), the start-up
  // screens, each On / Off (pd_show_game_info ... pd_show_intro_film and their hooks, main.cpp;
  // #38), After Intro Film (Loop / Main Menu: the logos and the film again, as shipped, or the
  // main menu when the film ends with no button pressed; pd_intro_to_menu, main.cpp; #46). Display Interface > Subtitles (BuildDisplayPages): Cutscene Position (Original /
  // Bottom Bar: cut-scene subtitles centred in the lower black bar, pd_subtitle_bar) and
  // Cutscene Colours (Original / Matched: the blue and the yellow at the grey's brightness,
  // pd_subtitle_colours; both main.cpp, #39). Display Interface: Crosshair (Original / Square:
  // the small cross's horizontal arms as long, as far out and as thick in pixels as its
  // vertical ones, pd_square_crosshair, main.cpp; #43). Graphics > Colour & Effects (with Vivid
  // Colours, Black Level, Gamma and Bloom): Shield Shimmer (On / Off: Off leaves out the
  // shield's periodic boxes over shielded characters, bullet hits still show,
  // pd_shield_shimmer, main.cpp; #41).
  enum OtherLabel {
    kOtherTitle,  // "Start-Up": the page's title (its Settings row is the text id kOtherTid)
    kOtherTitlePrompt,
    kOtherShowVersion,
    kOtherGameInfo,
    kOtherRareLogo,
    kOtherMgsLogo,
    kOtherFourJLogo,
    kOtherPdLogo,
    kOtherIntroFilm,
    kOtherSubtitles,
    kOtherSubtitleColours,
    kOtherCrosshair,
    kOtherShieldShimmer,
    kOtherColourTitle,     // "Colour & Effects": the Graphics row and its page's title
    kOtherSubtitlesTitle,  // "Subtitles": the Display Interface row and its pages' title
    kOtherCrouchKeys,      // "Crouch Keys": Keyboard & Mouse (issue #44)
    kOtherAfterIntro,      // "After Intro Film": Start-Up (issue #46)
    kOtherZoomScale,       // "Scale with Zoom": Keyboard & Mouse (issue #37)
    kOtherLabelCount
  };
  enum OtherValue {
    kOtherValOriginal,
    kOtherValBottomBar,
    kOtherValMatched,
    kOtherValSquare,
    kOtherValHold,  // Crouch Keys, in CrouchKeysMode order
    kOtherValToggle,
    kOtherValOneKey,
    kOtherValLoop,  // After Intro Film
    kOtherValMainMenu,
    kOtherValueCount
  };
  static inline uint32_t other_strings_ = 0;  // guest: labels, then values, 32 bytes each
  static inline uint32_t other_dialog_ = 0;   // Settings > Start-Up
  static inline uint32_t colour_dialog_ = 0;  // Settings > Graphics > Colour & Effects
  template <int N>
  static void PdOtherLabel(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = other_strings_ + uint32_t(N) * 32; }
  static uint32_t OtherValue(int v) { return other_strings_ + uint32_t(kOtherLabelCount + v) * 32; }

  static bool CvarOn(const char* name) {
    const std::string value = rex::cvar::GetFlagByName(name);
    return value == "true" || value == "1";
  }
  static void SetCvarOn(const char* name, bool on, const char* what) {
    if (rex::cvar::SetFlagByName(name, on ? "true" : "false")) {
      SavePcSettings();
      REXLOG_INFO("[settings] {} {}", what, on ? "on" : "off");
    }
  }
  // Title Prompt: Original / Bottom Bar / Off (pd_title_prompt: original, bottom_bar, off).
  static constexpr const char* kTitlePromptNames[3] = {"original", "bottom_bar", "off"};
  static uint32_t TitlePromptIndex() {
    const std::string value = rex::cvar::GetFlagByName("pd_title_prompt");
    for (uint32_t i = 0; i < 3; ++i)
      if (value == kTitlePromptNames[i]) return i;
    return 0;
  }
  static void PdTitlePromptHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, 3u);
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= 3) i = 0;
        ret = i == 2 ? kStrOff : OtherValue(i == 1 ? kOtherValBottomBar : kOtherValOriginal);
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= 3) i = 0;
        if (rex::cvar::SetFlagByName("pd_title_prompt", kTitlePromptNames[i])) {
          SavePcSettings();
          REXLOG_INFO("[settings] Title Prompt {}", kTitlePromptNames[i]);
        }
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, TitlePromptIndex());
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }
  static bool GetSubtitleBar() { return CvarOn("pd_subtitle_bar"); }
  static void SetSubtitleBar(bool on) { SetCvarOn("pd_subtitle_bar", on, "Subtitles Bottom Bar"); }
  static void PdSubtitlesHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, OtherValue(kOtherValOriginal), OtherValue(kOtherValBottomBar), &GetSubtitleBar,
                      &SetSubtitleBar);
  }
  static bool GetSubtitleColours() { return CvarOn("pd_subtitle_colours"); }
  static void SetSubtitleColours(bool on) { SetCvarOn("pd_subtitle_colours", on, "Subtitle Colours Matched"); }
  static void PdSubtitleColoursHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, OtherValue(kOtherValOriginal), OtherValue(kOtherValMatched), &GetSubtitleColours,
                      &SetSubtitleColours);
  }
  static bool GetIntroToMenu() { return CvarOn("pd_intro_to_menu"); }
  static void SetIntroToMenu(bool on) { SetCvarOn("pd_intro_to_menu", on, "After Intro Film Main Menu"); }
  static void PdAfterIntroHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, OtherValue(kOtherValLoop), OtherValue(kOtherValMainMenu), &GetIntroToMenu,
                      &SetIntroToMenu);
  }
  static bool GetSquareCrosshair() { return CvarOn("pd_square_crosshair"); }
  static void SetSquareCrosshair(bool on) { SetCvarOn("pd_square_crosshair", on, "Crosshair Square"); }
  static void PdCrosshairHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, OtherValue(kOtherValOriginal), OtherValue(kOtherValSquare), &GetSquareCrosshair,
                      &SetSquareCrosshair);
  }
  // Crouch Keys (issue #44; HANDOVER 4es), keyboard only. Perfect Dark has three crouch
  // positions (player +172: 2 standing, 1 half crouch, 0 full crouch; N64 crouchpos). On the 360
  // one button steps down through them, from full crouch back to standing (the left stick's
  // click: sub_821044B8 calls sub_821021D0, the N64's bwalk_adjust_crouch_pos, which wraps past
  // full crouch to standing and then sets player +7320 to 30, the HUD crouch icon's timer;
  // +7312, cleared at standing and full crouch, would make the next step go up and is never set).
  // The keyboard's Crouch key is that click, so it worked the same way. Now:
  //  - Hold (the default since 2026-12-20, the user's choice): crouched while the key is held,
  //    standing when let go.
  //  - Toggle: Crouch toggles the half crouch, Full Crouch (pd_key_full_crouch, Z) the full one;
  //    the other key goes from one to the other.
  //  - One Key: Crouch steps as before (the click); Full Crouch still toggles the full crouch.
  // With Toggle or Hold the keyboard's click is taken out (FilterGamepad, the MnK driver only),
  // so a controller's click still steps. CrouchKeysTick runs in the walking code just before the
  // game reads the click (hook 0x8210471C), for the player on controller 0 (the keyboard's).
  // (The list's order, the default first; the setting is stored by name.)
  enum CrouchKeys { kCrouchHold, kCrouchToggle, kCrouchOneKey, kCrouchKeysCount };
  static constexpr const char* kCrouchKeysNames[kCrouchKeysCount] = {"hold", "toggle", "one_key"};
  // The setting, read by CrouchKeysTick every frame in play, so FilterGamepad (the input
  // thread) needs no setting lookup of its own.
  static inline std::atomic<int> crouch_keys_mode_{-1};  // -1: not read yet
  static int ReadCrouchKeysMode() {
    const std::string value = rex::cvar::GetFlagByName("pd_crouch_keys");
    for (int i = 0; i < kCrouchKeysCount; ++i)
      if (value == kCrouchKeysNames[i]) return i;
    return kCrouchHold;
  }
  static int CrouchKeysMode() {
    int mode = crouch_keys_mode_.load();
    if (mode < 0) crouch_keys_mode_ = mode = ReadCrouchKeysMode();
    return mode;
  }
  static void PdCrouchKeysHandler(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(kCrouchKeysCount));
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kCrouchKeysCount)) i = 0;
        ret = OtherValue(kOtherValHold + int(i));
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kCrouchKeysCount)) i = 0;
        crouch_keys_mode_ = int(i);
        if (rex::cvar::SetFlagByName("pd_crouch_keys", kCrouchKeysNames[i])) {
          SavePcSettings();
          REXLOG_INFO("[settings] Crouch Keys {}", kCrouchKeysNames[i]);
        }
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, uint32_t(CrouchKeysMode()));
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }
  // The keys of one binding setting (names as in the file, comma-separated).
  static std::vector<int> BoundKeys(const char* cvar, std::string* cache_name, std::vector<int>* cache) {
    const std::string now = rex::cvar::GetFlagByName(cvar);
    if (now != *cache_name) {
      *cache_name = now;
      cache->clear();
      for (const std::string& key : SplitKeys(now)) {
        const int vk = int(rex::ui::ParseVirtualKey(key));
        if (vk > 0 && vk < 256) cache->push_back(vk);
      }
    }
    return *cache;
  }
  // Test pipe (`ckeys <mask>`): bit 0 Crouch held, bit 1 Full Crouch held; -1 = the keyboard.
  static inline std::atomic<int> test_crouch_keys_{-1};
  // True while the keys work as One Key whatever the setting (CrouchKeysTick): FilterGamepad
  // then leaves the keyboard's stick click to the game.
  static inline std::atomic<bool> crouch_keys_off_{false};
  // TypingText() for the game thread: ImGui's state may only be read on the UI thread, which
  // copies it here every frame (PerfectDarkInputTracker::OnDraw).
  static inline std::atomic<bool> typing_text_{false};
  static void NoteTypingText() { typing_text_ = TypingText(); }
  static void CrouchKeysTick(uint8_t* base) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    if (!mem || !base) return;
    static bool crouch_was = false, full_was = false;
    // Ctrl stays the game's own crouch click (One Key, as in 0.9.3):
    // - in a network match. Every PC runs each player from the exchanged input (lockstep
    //   Co-op / Counter-Op) or the host's state, so a direct write here would change only this
    //   PC's game (as mouse look: NetLookSend). Crouch Keys is for solo and split-screen play;
    // - when Crouch is bound to a wheel notch, which is not a key GetAsyncKeyState can read.
    namespace netplay = rex::kernel::xam::netplay;
    const bool net = NetInputActive(mem) || netplay::IsHostingSession() || netplay::IsJoinedSession();
    const bool wheel = rex::cvar::GetFlagByName("keybind_lstick_press").find("Wheel") != std::string::npos;
    const bool off = net || wheel;
    if (crouch_keys_off_.exchange(off) != off)
      REXLOG_INFO("[crouch] Crouch Keys {}", !off ? "as set" : net ? "as One Key: network match"
                                                                    : "as One Key: Crouch is on the mouse wheel");
    if (off) {
      crouch_was = full_was = false;
      return;
    }
    constexpr uint32_t kGVars = 0x82648BF8, kCurrentPlayer = 1188, kPlayers = 100;
    constexpr uint32_t kCrouchPos = 172, kCrouchUp = 7312, kStoodTimer = 7320;
    const uint32_t player = ReadGuestU32(mem, kGVars + kCurrentPlayer);
    int slot = -1;
    for (int p = 0; p < 4 && slot < 0; ++p)
      if (ReadGuestU32(mem, kGVars + kPlayers + uint32_t(p) * 4) == player) slot = p;
    if (slot < 0 || player < 0x40000000 || player >= 0xA0000000) return;
    // The keyboard's player: the one on the keyboard's controller number (mnk_user_index, 0).
    const int mnk_user = std::clamp(atoi(rex::cvar::GetFlagByName("mnk_user_index").c_str()), 0, 3);
    if (int8_t(ReadGuestU8(mem, kPlayerConfigs + uint32_t(slot) * kPlayerConfigSize + 109)) != mnk_user) return;
    const int mode = ReadCrouchKeysMode();
    crouch_keys_mode_ = mode;
    // A menu or the Quick Menu has the keys. Presses and let-gos wait until it closes, so a key
    // let go of meanwhile (Hold) still stands the player up.
    if (MenuOpenForController(uint32_t(mnk_user))) return;

    bool crouch = false, full = false;
    const int test = test_crouch_keys_.load();
    if (test >= 0) {
      crouch = (test & 1) != 0;
      full = (test & 2) != 0;
    } else if (app->HasWindowFocus() && !typing_text_.load() && capture_row_.load() < 0 &&
               !(app->imgui_drawer_ && app->imgui_drawer_->HasOpenModalPopup())) {
      // (A modal popup holds the game's input too: the SDK's input-active callback.)
      static std::string crouch_name, full_name;
      static std::vector<int> crouch_vks, full_vks;
      for (const int vk : BoundKeys("keybind_lstick_press", &crouch_name, &crouch_vks))
        if (GetAsyncKeyState(vk) & 0x8000) crouch = true;
      for (const int vk : BoundKeys("pd_key_full_crouch", &full_name, &full_vks))
        if (GetAsyncKeyState(vk) & 0x8000) full = true;
    }
    const bool crouch_pressed = crouch && !crouch_was, full_pressed = full && !full_was;
    const bool crouch_let_go = !crouch && crouch_was, full_let_go = !full && full_was;
    crouch_was = crouch;
    full_was = full;

    const int32_t pos = int32_t(ReadGuestU32(mem, player + kCrouchPos));
    int32_t target = pos;
    if (mode == kCrouchHold) {
      if (full_pressed) target = 0;
      else if (crouch_pressed && !full) target = 1;
      if (full_let_go) target = crouch ? 1 : 2;
      else if (crouch_let_go && !full) target = 2;
    } else {
      if (full_pressed) target = (pos == 0) ? 2 : 0;
      else if (crouch_pressed && mode == kCrouchToggle) target = (pos == 1) ? 2 : 1;
    }
    if (target == pos || target < 0 || target > 2) return;
    WriteGuestU32(mem, player + kCrouchPos, uint32_t(target));
    if (target != 1) WriteGuestBytes(mem, player + kCrouchUp, "\0\0", 2);  // as sub_821021D0
    if (pos == 0 && target == 2) WriteGuestU32(mem, player + kStoodTimer, 30);  // as its wrap
    if (rex::cvar::GetFlagByName("diagnostics") == "true")
      REXLOG_INFO("[crouch] keys ({}): {} -> {}", kCrouchKeysNames[mode], pos, target);
  }

  // The On / Off rows, by label: the setting each one switches.
  struct OtherSwitch {
    int label;
    const char* cvar;
  };
  static constexpr OtherSwitch kOtherSwitches[] = {
      {kOtherShowVersion, "pd_show_version"}, {kOtherGameInfo, "pd_show_game_info"},
      {kOtherRareLogo, "pd_show_rare_logo"},  {kOtherMgsLogo, "pd_show_mgs_logo"},
      {kOtherFourJLogo, "pd_show_4j_logo"},   {kOtherPdLogo, "pd_show_pd_logo"},
      {kOtherIntroFilm, "pd_show_intro_film"}, {kOtherShieldShimmer, "pd_shield_shimmer"},
  };
  // (our own rows: the same English text in every language, like the game's other PC rows)
  static constexpr const char* kOtherLabels[kOtherLabelCount] = {
      "Start-Up\n",          "Title Prompt\n",      "Show Version\n",
      "Game Info Screen\n",  "Rare Logo\n",         "Microsoft Logo\n",
      "4J Studios Logo\n",   "Perfect Dark Logo\n", "Intro Film\n",
      "Cutscene Position\n", "Cutscene Colours\n",  "Crosshair\n",
      "Shield Shimmer\n",    "Colour & Effects\n",  "Subtitles\n",
      "Crouch Keys\n",       "After Intro Film\n",  "Scale with Zoom\n"};
  template <int N>
  static bool GetOtherSwitch() { return CvarOn(kOtherSwitches[N].cvar); }
  template <int N>
  static void SetOtherSwitch(bool on) {
    std::string what = kOtherLabels[kOtherSwitches[N].label];
    if (!what.empty() && what.back() == '\n') what.pop_back();
    SetCvarOn(kOtherSwitches[N].cvar, on, what.c_str());
  }
  template <int N>
  static void PdOtherSwitchHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetOtherSwitch<N>, &SetOtherSwitch<N>);
  }

  // Builds Start-Up and Colour & Effects (once; PatchVideoOptionsMenu, before Graphics' rows
  // and the Settings lists are patched).
  static void BuildOtherPage(rex::memory::Memory* mem, rex::runtime::FunctionDispatcher* fd) {
    if (other_dialog_ || !fd) return;
    if (!other_strings_) other_strings_ = mem->SystemHeapAlloc(uint32_t(kOtherLabelCount + kOtherValueCount) * 32);
    if (!other_strings_) return;
    for (int i = 0; i < kOtherLabelCount; ++i)
      WriteGuestBytes(mem, other_strings_ + uint32_t(i) * 32, kOtherLabels[i], strlen(kOtherLabels[i]) + 1);
    static const char* const kValues[] = {"Original", "Bottom Bar", "Matched", "Square",   "Hold",
                                          "Toggle",   "One Key",    "Loop",    "Main Menu"};
    static_assert(std::size(kValues) == kOtherValueCount);
    for (int i = 0; i < kOtherValueCount; ++i) WriteGuestBytes(mem, OtherValue(i), kValues[i], strlen(kValues[i]) + 1);
    const ExpRow rows[] = {
        {0x0C000000, 0, &PdOtherLabel<kOtherTitlePrompt>, &PdTitlePromptHandler},
        {0x0C000000, 0, &PdOtherLabel<kOtherShowVersion>, &PdOtherSwitchHandler<0>},
        {0x0C000000, 0, &PdOtherLabel<kOtherGameInfo>, &PdOtherSwitchHandler<1>},
        {0x0C000000, 0, &PdOtherLabel<kOtherRareLogo>, &PdOtherSwitchHandler<2>},
        {0x0C000000, 0, &PdOtherLabel<kOtherMgsLogo>, &PdOtherSwitchHandler<3>},
        {0x0C000000, 0, &PdOtherLabel<kOtherFourJLogo>, &PdOtherSwitchHandler<4>},
        {0x0C000000, 0, &PdOtherLabel<kOtherPdLogo>, &PdOtherSwitchHandler<5>},
        {0x0C000000, 0, &PdOtherLabel<kOtherIntroFilm>, &PdOtherSwitchHandler<6>},
        {0x0C000000, 0, &PdOtherLabel<kOtherAfterIntro>, &PdAfterIntroHandler},
    };
    other_dialog_ = BuildRowsPage(mem, fd, &PdOtherLabel<kOtherTitle>, rows, uint32_t(std::size(rows)), "Start-Up");
    // Graphics > Colour & Effects: how the picture looks, after the rows that set its size and
    // speed. Their labels' strings are written before this (PatchVideoOptionsMenu step 1).
    const ExpRow colour[] = {
        {0x0C000000, 0, &PdColorLabel<0>, &PdColorMenuHandler<0>},
        {0x0C000000, 0, &PdColorLabel<1>, &PdColorMenuHandler<1>},
        {0x0C000000, 0, &PdGammaLabel, &PdGammaMenuHandler},
        {0x0C000000, 0, &PdLabelBloom, &PdBloomMenuHandler},
        {0x0C000000, 0, &PdOtherLabel<kOtherShieldShimmer>, &PdOtherSwitchHandler<7>},
    };
    colour_dialog_ =
        BuildRowsPage(mem, fd, &PdOtherLabel<kOtherColourTitle>, colour, uint32_t(std::size(colour)), "Colour & Effects");
  }

  // Each frame (UI thread): applies finished imports.
  static void TickExperimental() {
    EnsureTextureSlots();
    TickPackDownload();
    TickApply();
    TickPackLooks();
    TickPacksToMeasure();
    // An N64 emulator pack waits for the ROM's texture checksums, a PC-port pack's
    // per-model pictures for its file names: matched once loaded. The per-model
    // pictures also replace the remaster's copies of those textures, so the ROM is
    // loaded for them with the remastered look too (nothing else changes: N64
    // drawing needs pd_n64_textures as well).
    if (const auto index = pd::texpack::CurrentIndex();
        index && index->waiting_for_rom && index->model_files > 0 && PlumeRunning() &&
        pd::n64tex::GetStatus() == pd::n64tex::Status::kIdle) {
      static auto last_look = std::chrono::steady_clock::time_point{};
      const auto now = std::chrono::steady_clock::now();
      if (now - last_look > std::chrono::seconds(5)) {  // (RomPresent lists a folder)
        last_look = now;
        if (pd::n64tex::RomPresent()) pd::n64tex::BeginLoad();
      }
    }
    pd::texpack::RebuildIfWaiting();
    std::vector<PickResult> results;
    {
      std::lock_guard<std::mutex> lock(pick_mutex_);
      results.swap(pick_results_);
    }
    for (const PickResult& r : results) {
      std::string text = r.message;
      if (r.info) {
        REXLOG_INFO("[import] notice: {}", text);
        rex::kernel::xam::netplay::ShowNotice(text);
        continue;
      }
      if (r.ok && r.rom && pd::n64tex::GetStatus() == pd::n64tex::Status::kReady &&
          pd::n64tex::StatusDetail() != r.name) {
        // Another version than the one loaded: the renderer keeps drawing from the loaded ROM
        // (its pictures, rooms and models), so the new one is used from the next start (4dv).
        text += " Restart the game to use it (the " + pd::n64tex::StatusDetail() + " ROM stays in use until then).";
      } else if (r.ok && r.rom) {
        // The slots stay as they are (the user, 4dn): a slot that wants the N64 look
        // (N64, or a pack made for it drawn over the remastered meanwhile) gets it now. A
        // pack shown is applied again: its look measured without a ROM is measured again
        // with it (nothing changes if it is still the remastered).
        pd::n64tex::Reload();
        const int shown = pd::texpack::ActiveSlot();
        const auto wants_n64 = [](const std::string& v) {
          return v == pd::texpack::kSlotN64 || (IsPackValue(v) && pd::texpack::PackPrefersN64(v));
        };
        if (PlumeRunning() && ((SlotValue(shown) == pd::texpack::kSlotN64 && !pd::n64tex::Enabled()) ||
                               IsPackValue(SlotValue(shown))))
          ApplyTextureSlot(shown, true);
        if (!wants_n64(SlotValue(1)) && !wants_n64(SlotValue(2)))
          text += " Choose N64 in Texture Pack 1 or 2 to see it.";
      } else if (r.ok) {
        PackInstalledNow(r.name);  // installed only: chosen in the Texture Pack rows (4dr)
        if (PlumeRunning()) {
          text += " Choose it in Texture Pack 1 or 2.";
        } else {
          text += " Texture packs need the Plume renderer.";
        }
      }
      REXLOG_INFO("[import] notice: {}", text);
      rex::kernel::xam::netplay::ShowNotice(text);
    }
  }

  // Each frame: starts loading at start when the saved choice is on, and turns
  // it off (for this run) with a notice if the ROM turns out unusable.
  static void TickN64Textures() {
    using pd::n64tex::Status;
    static auto first = std::chrono::steady_clock::now();
    static Status last = Status::kIdle;
    EnsureTextureSlots();  // (first: it sets pd_n64_textures from the slot shown)
    // D-pad Down in play (FilterGamepad, on the input thread) switches here.
    if (pad_switch_requested_.exchange(false)) ToggleTextureSlot();
    // Switched on (saved, or set by the test pipe) and nothing loaded yet.
    if (pd::n64tex::GetStatus() == Status::kIdle && pd::n64tex::Enabled() && PlumeRunning()) pd::n64tex::BeginLoad();
    const Status s = pd::n64tex::GetStatus();
    if (s == last) return;
    // Notices only once the window is up (8 s, as the Vulkan one).
    if (std::chrono::steady_clock::now() - first < std::chrono::seconds(8)) return;
    last = s;
    if (!pd::n64tex::Enabled()) return;
    if (s != Status::kReady && s != Status::kLoading && s != Status::kIdle) {
      pd::n64tex::SetEnabled(false);  // saved off: no notice at every start
      SavePcSettings();
      REXLOG_INFO("[n64] textures switched back to remastered: the ROM can't be used");
      ShowN64Problem(s);
    }
  }

  static void ApplyApiIndex(int index) {
    if (index < 0 || index > 1) return;
#if !defined(_WIN32)
    if (index != 1) return;  // (Linux: Vulkan only; the row stays on it)
#endif
    // Explicit either way, so an old gpu = "vulkan" line can't override DirectX 12.
    rex::cvar::SetFlagByName("gpu_native_api", index ? "vulkan" : "d3d12");
    SavePcSettings();
    if (index == running_api_index_ || running_renderer_ != 0) {
      pending_api_index_ = -1;
      return;
    }
    if (RestartIsSafe()) {
      RestartGame("Graphics API");
    }
    pending_api_index_ = index;
    rex::kernel::xam::netplay::ShowNotice("Graphics API changes the next time the game starts.");
  }

  static void PdLabelApi(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = api_strings_; }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdApiMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, 2);
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 1) i = 0;
        ret = int(i) == running_api_index_ || running_renderer_ != 0 ? api_strings_ + 32 + i * 16
                                                                     : api_strings_ + 64 + i * 32;
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 1) i = 0;
        ApplyApiIndex(int(i));
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, uint32_t(pending_api_index_ >= 0 ? pending_api_index_ : ApiChoice()));
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // ---- Language (Settings > Display; HANDOVER 4bb) ---------------------------
  // The game carries English, French, German, Italian and Spanish text (and
  // Japanese, not offered: its font is untested) and picks one at start-up
  // from the console's language setting, which the SDK answers from
  // user_language (1 English, 3 German, 4 French, 5 Spanish, 6 Italian). The
  // game reads it again in many places while it runs, so the setting is
  // never changed under a running game: a new choice restarts the game from
  // the front end, or during a mission waits for the next start (it is only
  // written to perfect_dark.toml, see SavePcSettings). The port's own labels
  // stay in English. Names are Windows-1252, as the game's text is.
  struct LanguageChoice {
    uint32_t id;
    const char* name;
  };
  static constexpr LanguageChoice kLanguages[] = {
      {1, "English\n"},  {4, "Fran\xE7" "ais\n"}, {3, "Deutsch\n"},
      {6, "Italiano\n"}, {5, "Espa\xF1" "ol\n"},
  };
  static constexpr int kLanguageCount = int(sizeof(kLanguages) / sizeof(kLanguages[0]));
  static inline uint32_t running_language_ = 1;   // what this run's text is in
  static inline uint32_t pending_language_ = 0;   // chosen, applies next start (0 none)
  static inline uint32_t language_strings_ = 0;   // guest: label, then the names (16 bytes each)
  static inline uint32_t camera_bob_label_ = 0;   // guest: "Camera Bob"

  // Camera Bob (pd_view_bob, src/main.cpp PdViewBobHold): Off holds the camera
  // level and steady while walking. Saved only when off (SaveConfig skips defaults).
  static void PdLabelCameraBob(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = camera_bob_label_; }
  static bool GetPcCameraBob() { return REXCVAR_GET(pd_view_bob); }
  static void SetPcCameraBob(bool enabled) {
    if (rex::cvar::SetFlagByName("pd_view_bob", enabled ? "true" : "false")) SavePcSettings();
  }
  static void PdCameraBobMenuHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetPcCameraBob, &SetPcCameraBob);
  }

  // Bodies Stay (pd_bodies_stay, src/pd_dabs.cpp): Off/On after Camera Bob and Screen Split.
  static inline uint32_t bodies_stay_label_ = 0;  // guest: "Bodies Stay"
  static void PdLabelBodiesStay(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = bodies_stay_label_; }
  static bool GetPcBodiesStay() { return REXCVAR_GET(pd_bodies_stay); }
  static void SetPcBodiesStay(bool enabled) {
    if (rex::cvar::SetFlagByName("pd_bodies_stay", enabled ? "true" : "false")) SavePcSettings();
  }
  static void PdBodiesStayMenuHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetPcBodiesStay, &SetPcBodiesStay);
  }

  // Start Armed (pd_start_armed, src/pd_dabs.cpp): a checkbox on the Combat Simulator's
  // Options pages (one per scenario), after the game's own Auto-Respawn row (the stock
  // option handler 0x821D5668 with bit 0x00200000). Type 0x09: op 8 asks the state, op 6
  // sets it from the word at r5. On a PC that joined someone else's match it shows the
  // host's choice and cannot be changed.
  static constexpr uint32_t kMpOptionHandler = 0x821D5668;
  static constexpr uint32_t kMpOptionAutoRespawn = 0x00200000;
  static inline uint32_t start_armed_label_ = 0;  // guest: "Start Armed"
  static void PdLabelStartArmed(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = start_armed_label_; }
  static void PdStartArmedCheckbox(PPCContext& ctx, uint8_t*) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    if (op == 8) {
      ctx.r3.u64 = PdStartArmedMenuGet() ? 1 : 0;
      return;
    }
    if (op == 6 && mem && ctx.r5.u32) {
      const bool on = ReadGuestU32(mem, ctx.r5.u32) != 0;
      if (on != PdStartArmedMenuGet()) {
        PdStartArmedMenuSet(on);
        SavePcSettings();
      }
    }
    ctx.r3.u64 = 0;
  }

  // (The match setup's Start Armed bit follows the setting once a game frame, on the game
  // thread: PdStartArmedTick, called from the osGetCount hook.)

  static void AddStartArmedRows() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    auto* fd = app->runtime()->function_dispatcher();
    if (!fd) return;
    constexpr uint32_t kTypeEnd = 0x1D;
    constexpr uint32_t kImageStart = 0x82000000, kImageEnd = 0x826E0000;
    start_armed_label_ = mem->SystemHeapAlloc(16);
    const uint32_t label = start_armed_label_ ? fd->AllocateThunk(&PdLabelStartArmed, 0) : 0;
    const uint32_t handler = label ? fd->AllocateThunk(&PdStartArmedCheckbox, 0) : 0;
    if (!handler) {
      REXLOG_INFO("[menu_patch] FAILED to set up the Start Armed row");
      return;
    }
    WriteGuestBytes(mem, start_armed_label_, "Start Armed\n", 13);
    auto type_of = [&](uint32_t row) { return ReadGuestU32(mem, row) >> 24; };
    // Every Auto-Respawn row; its array runs from the row after the previous end row.
    std::map<uint32_t, uint32_t> arrays;  // array start -> the Auto-Respawn row
    for (uint32_t a = kImageStart; a + 20 <= kImageEnd; a += 4) {
      if (ReadGuestU32(mem, a + 16) != kMpOptionHandler || ReadGuestU32(mem, a + 12) != kMpOptionAutoRespawn ||
          type_of(a) != 0x09) {
        continue;
      }
      uint32_t start = a;
      for (int k = 0; k < 24; ++k) {
        const uint32_t t = type_of(start - 20);
        if (t == 0 || t >= kTypeEnd) break;
        start -= 20;
      }
      arrays[start] = a;
    }
    std::map<uint32_t, uint32_t> relocated;
    int dialogs = 0;
    for (const auto& [start, row] : arrays) {
      int count = 0;
      while (count < 32 && type_of(start + uint32_t(count) * 20) != kTypeEnd && type_of(start + uint32_t(count) * 20) != 0) {
        ++count;
      }
      if (count >= 32) continue;
      const uint32_t dest = mem->SystemHeapAlloc(uint32_t(count + 2) * 20);
      if (!dest) continue;
      uint32_t out = dest;
      for (int i = 0; i < count; ++i, out += 20) {
        const uint32_t src = start + uint32_t(i) * 20;
        CopyMenuItem(mem, src, out);
        if (src == row) {
          out += 20;
          WriteGuestU32(mem, out + 0, 0x09000000);
          WriteGuestU32(mem, out + 4, ReadGuestU32(mem, row + 4));
          WriteGuestU32(mem, out + 8, label);
          WriteGuestU32(mem, out + 12, 0);
          WriteGuestU32(mem, out + 16, handler);
        }
      }
      WriteMenuEnd(mem, out);
      relocated[start] = dest;
    }
    // The dialogs: {type 0x01..., title, items, ...}.
    for (uint32_t a = kImageStart; a + 12 <= kImageEnd; a += 4) {
      const auto it = relocated.find(ReadGuestU32(mem, a + 8));
      if (it == relocated.end() || (ReadGuestU32(mem, a) >> 24) != 0x01) continue;
      WriteGuestU32(mem, a + 8, it->second);
      ++dialogs;
    }
    REXLOG_INFO("[menu_patch] Start Armed row: {} option list(s), {} dialog(s)", relocated.size(), dialogs);
  }

  // The game falls back to English for anything but 2-6 (sub_8226CA60).
  static bool GameTextIsEnglish() { return running_language_ < 2 || running_language_ > 6; }

  static uint32_t ConfiguredLanguage() {
    const std::string v = rex::cvar::GetFlagByName("user_language");
    return v.empty() ? 1u : uint32_t(std::strtoul(v.c_str(), nullptr, 10));
  }

  static int LanguageIndex(uint32_t id) {
    for (int i = 0; i < kLanguageCount; ++i) {
      if (kLanguages[i].id == id) return i;
    }
    return 0;  // Japanese or anything else set by hand shows as English
  }

  static void ApplyLanguageIndex(int index) {
    if (index < 0 || index >= kLanguageCount) return;
    const uint32_t id = kLanguages[index].id;
    if (id == running_language_) {
      pending_language_ = 0;
      SavePcSettings();
      return;
    }
    pending_language_ = id;
    SavePcSettings();
    if (RestartIsSafe()) RestartGame("Language");
    rex::kernel::xam::netplay::ShowNotice("Language changes the next time the game starts.");
  }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdLabelLanguage(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = language_strings_; }
  static void PdLanguageMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(kLanguageCount));
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kLanguageCount)) i = 0;
        ret = language_strings_ + 16 + i * 16;
        break;
      }
      case 6: {
        const uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        ApplyLanguageIndex(int(i));
        break;
      }
      case 7:
        if (mem) {
          const uint32_t shown = pending_language_ ? pending_language_ : running_language_;
          WriteGuestU32(mem, data, uint32_t(LanguageIndex(shown)));
        }
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // Settings > Display Interface (the three Display Options pages, title
  // 0x56CB; BuildDisplayPages): see there for the rows and their order.
  // The game's split-screen row ("2-Player Screen Split", label function
  // 0x821AE370 = li r3,0x56DA), moved from Video Options to Display Options
  // under the name "Screen Split" (its own handler, flags and values kept).
  static constexpr uint32_t kScreenSplitLabelFn = 0x821AE370;
  static constexpr uint32_t kScreenSplitHandler = 0x821AACC8;  // the split row's handler, on every page
  static inline uint32_t screen_split_item_[5] = {};
  static inline bool screen_split_found_ = false;
  static inline uint32_t screen_split_label_ = 0;  // guest "Screen Split\n"
  static void PdLabelScreenSplit(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = screen_split_label_; }

  // The game's Display Options rows, by handler (the same on all three pages; their labels
  // differ: 0x56CD... on two, 0x5492... on the third).
  static constexpr uint32_t kDispSightOnScreen = 0x821AB298, kDispAlwaysShowTarget = 0x821AB0F8,
                            kDispShowZoomRange = 0x821AB190, kDispAmmoOnScreen = 0x821AAF80,
                            kDispShowGunFunction = 0x821AAFF0, kDispShowCrouch = 0x821AA988,
                            kDispShowMissionTime = 0x821AB088, kDispPaintball = 0x821AB228,
                            kDispInGameSubtitles = 0x821AAEA0, kDispCutsceneSubtitles = 0x821AAF10;

  // Display Interface, top to bottom (menu clean-up, HANDOVER 4er): what is drawn over the
  // view (Sight on Screen, Always Show Target, Show Zoom Range, Crosshair, Ammo on Screen, Show
  // Gun Function, Show Crouch, Show Mission Time), then the world and the view (Paintball,
  // Camera Bob, Bodies Stay), Screen Split, Language, the Subtitles page (In-Game Subtitles and
  // Cutscene Subtitles, the game's, then Cutscene Position and Cutscene Colours, ours), and
  // any other game row in its own order (Restore Default Settings, on one page). Each page
  // keeps its own rows (its labels); a Subtitles page is made for each. The pages' title
  // becomes "Display Interface", as the Settings row.
  static void BuildDisplayPages() {
    PerfectDarkApp* app = current_instance_;
    if (!app || !app->runtime() || !app->runtime()->memory()) return;
    auto* mem = app->runtime()->memory();
    auto* fd = app->runtime()->function_dispatcher();
    if (!fd) return;
    constexpr uint32_t kDisplayOptionsTid = 0x56CB;
    constexpr uint32_t kTypeEnd = 0x1D;
    language_strings_ = mem->SystemHeapAlloc(16 + 16 * kLanguageCount);
    const uint32_t label = fd->AllocateThunk(&PdLabelLanguage, 0);
    const uint32_t handler = fd->AllocateThunk(&PdLanguageMenuHandler, 0);
    camera_bob_label_ = mem->SystemHeapAlloc(16);
    const uint32_t bob_label = fd->AllocateThunk(&PdLabelCameraBob, 0);
    const uint32_t bob_handler = fd->AllocateThunk(&PdCameraBobMenuHandler, 0);
    bodies_stay_label_ = mem->SystemHeapAlloc(16);
    const uint32_t bodies_label = fd->AllocateThunk(&PdLabelBodiesStay, 0);
    const uint32_t bodies_handler = fd->AllocateThunk(&PdBodiesStayMenuHandler, 0);
    // Ours from the Start-Up strings (BuildOtherPage, earlier in PatchVideoOptionsMenu).
    const bool have_other = other_strings_ != 0;
    const uint32_t cross_label = have_other ? fd->AllocateThunk(&PdOtherLabel<kOtherCrosshair>, 0) : 0;
    const uint32_t cross_handler = have_other ? fd->AllocateThunk(&PdCrosshairHandler, 0) : 0;
    const uint32_t subs_title = have_other ? fd->AllocateThunk(&PdOtherLabel<kOtherSubtitlesTitle>, 0) : 0;
    const uint32_t pos_label = have_other ? fd->AllocateThunk(&PdOtherLabel<kOtherSubtitles>, 0) : 0;
    const uint32_t pos_handler = have_other ? fd->AllocateThunk(&PdSubtitlesHandler, 0) : 0;
    const uint32_t col_label = have_other ? fd->AllocateThunk(&PdOtherLabel<kOtherSubtitleColours>, 0) : 0;
    const uint32_t col_handler = have_other ? fd->AllocateThunk(&PdSubtitleColoursHandler, 0) : 0;
    if (!language_strings_ || !label || !handler || !camera_bob_label_ || !bob_label || !bob_handler ||
        !bodies_stay_label_ || !bodies_label || !bodies_handler) {
      REXLOG_INFO("[menu_patch] FAILED to set up the Language and Camera Bob rows");
      return;
    }
    const bool have_cross = cross_label && cross_handler;
    const bool have_subs = subs_title && pos_label && pos_handler && col_label && col_handler;
    if (!have_cross || !have_subs) REXLOG_INFO("[menu_patch] Display Interface: no Crosshair / Subtitles rows");
    WriteGuestBytes(mem, camera_bob_label_, "Camera Bob\n", 12);
    WriteGuestBytes(mem, bodies_stay_label_, "Bodies Stay\n", 13);
    // Screen Split, when the Video Options patch found it.
    uint32_t split_label = 0;
    if (screen_split_found_) {
      screen_split_label_ = mem->SystemHeapAlloc(16);
      split_label = screen_split_label_ ? fd->AllocateThunk(&PdLabelScreenSplit, 0) : 0;
      if (split_label) WriteGuestBytes(mem, screen_split_label_, "Screen Split\n", 14);
    }
    if (!split_label) REXLOG_INFO("[menu_patch] no Screen Split row for Display Options");
    WriteGuestBytes(mem, language_strings_, "Language\n", 10);
    for (int i = 0; i < kLanguageCount; ++i) {
      WriteGuestBytes(mem, language_strings_ + 16 + uint32_t(i) * 16, kLanguages[i].name,
                      std::strlen(kLanguages[i].name) + 1);
    }
    using Row = std::array<uint32_t, 5>;
    auto spinner = [](uint32_t row_label, uint32_t row_handler) -> Row {
      return {0x0C000000, 0, row_label, 0, row_handler};
    };
    // A page of rows: the items, the end row, then the dialog {0x01000000, title, items, 0, 0, 0}.
    auto write_page = [&](const std::vector<Row>& rows, uint32_t title) -> uint32_t {
      const uint32_t items = mem->SystemHeapAlloc(uint32_t(rows.size() + 1) * 20 + 24);
      if (!items) return 0;
      for (size_t i = 0; i < rows.size(); ++i)
        for (int w = 0; w < 5; ++w) WriteGuestU32(mem, items + uint32_t(i) * 20 + uint32_t(w) * 4, rows[i][w]);
      WriteMenuEnd(mem, items + uint32_t(rows.size()) * 20);
      const uint32_t dialog = items + uint32_t(rows.size() + 1) * 20;
      const uint32_t words[6] = {0x01000000, title, items, 0, 0, 0};
      for (int w = 0; w < 6; ++w) WriteGuestU32(mem, dialog + uint32_t(w) * 4, words[w]);
      return dialog;
    };
    std::map<uint32_t, uint32_t> relocated;  // old items -> new items
    std::vector<uint32_t> pages_found;
    ForEachImageRegion(mem, [&](uint32_t region_addr, uint32_t region_size) {
      for (uint32_t a = region_addr; a + 24 <= region_addr + region_size; a += 4) {
        if (ReadGuestU32(mem, a) != 0x01000000 || ReadGuestU32(mem, a + 4) != kDisplayOptionsTid) continue;
        const uint32_t items = ReadGuestU32(mem, a + 8);
        if (items < 0x82000000 || items >= 0x826E0000 - 20) continue;
        pages_found.push_back(a);
        if (relocated.count(items)) continue;
        std::vector<Row> rows;
        while (rows.size() < 24) {
          Row r;
          for (int w = 0; w < 5; ++w) r[w] = ReadGuestU32(mem, items + uint32_t(rows.size()) * 20 + uint32_t(w) * 4);
          const uint32_t type = r[0] >> 24;
          if (type == kTypeEnd || type == 0) break;
          rows.push_back(r);
        }
        if (rows.empty() || rows.size() >= 24) continue;
        std::vector<bool> used(rows.size(), false);
        std::vector<Row> out;
        auto take = [&](uint32_t row_handler) -> int {
          for (size_t i = 0; i < rows.size(); ++i) {
            if (!used[i] && rows[i][4] == row_handler) {
              used[i] = true;
              return int(i);
            }
          }
          return -1;
        };
        auto place = [&](uint32_t row_handler) {
          const int i = take(row_handler);
          if (i >= 0) out.push_back(rows[size_t(i)]);
        };
        place(kDispSightOnScreen);
        place(kDispAlwaysShowTarget);
        place(kDispShowZoomRange);
        if (have_cross) out.push_back(spinner(cross_label, cross_handler));
        place(kDispAmmoOnScreen);
        place(kDispShowGunFunction);
        place(kDispShowCrouch);
        place(kDispShowMissionTime);
        place(kDispPaintball);
        out.push_back(spinner(bob_label, bob_handler));
        out.push_back(spinner(bodies_label, bodies_handler));
        if (split_label) {
          Row split;
          for (int w = 0; w < 5; ++w) split[w] = screen_split_item_[w];
          split[2] = split_label;
          out.push_back(split);
        }
        out.push_back(spinner(label, handler));
        // Subtitles: the game's two rows (this page's own), then ours. Without our strings the
        // game's rows stay here.
        const int in_game = have_subs ? take(kDispInGameSubtitles) : -1;
        const int cutscene = have_subs ? take(kDispCutsceneSubtitles) : -1;
        if (have_subs) {
          std::vector<Row> subs;
          if (in_game >= 0) subs.push_back(rows[size_t(in_game)]);
          if (cutscene >= 0) subs.push_back(rows[size_t(cutscene)]);
          subs.push_back(spinner(pos_label, pos_handler));
          subs.push_back(spinner(col_label, col_handler));
          const uint32_t subs_dialog = write_page(subs, subs_title);
          if (subs_dialog) {
            out.push_back({0x04000000, 0x00000004, subs_title, 0, subs_dialog});
          } else {  // no room: the game's rows stay on the page
            if (in_game >= 0) used[size_t(in_game)] = false;
            if (cutscene >= 0) used[size_t(cutscene)] = false;
          }
        }
        for (size_t i = 0; i < rows.size(); ++i)
          if (!used[i]) out.push_back(rows[i]);
        const uint32_t dest = mem->SystemHeapAlloc(uint32_t(out.size() + 1) * 20);
        if (!dest) continue;
        for (size_t i = 0; i < out.size(); ++i)
          for (int w = 0; w < 5; ++w) WriteGuestU32(mem, dest + uint32_t(i) * 20 + uint32_t(w) * 4, out[i][w]);
        WriteMenuEnd(mem, dest + uint32_t(out.size()) * 20);
        relocated.emplace(items, dest);
        REXLOG_INFO("[menu_patch] Display Interface array 0x{:08X} -> 0x{:08X}: {} -> {} rows", items, dest,
                    rows.size(), out.size());
      }
    });
    // Repointed after the scan (it matches the old title).
    for (const uint32_t a : pages_found) {
      const auto it = relocated.find(ReadGuestU32(mem, a + 8));
      if (it == relocated.end()) continue;
      WriteGuestU32(mem, a + 8, it->second);
      WriteGuestU32(mem, a + 4, kInterfaceTitleTid);
    }
    REXLOG_INFO("[menu_patch] Display Interface: {} page(s), {} item array(s); text is {}", pages_found.size(),
                relocated.size(), kLanguages[LanguageIndex(running_language_)].name);
  }

  // ---- Upscaling and Sharpness (Settings > Video; HANDOVER 4an, 4bi) --------
  // Upscaling: how the rendered picture is scaled to the window, Off (bilinear,
  // the original look) or FSR (AMD FSR 1: edge-adaptive upscaling, the one that
  // matters with Render Scale 1x on a large screen). Sharpness: Off, Low, Medium
  // or High, at any Render Scale - AMD CAS (contrast-adaptive sharpening, with
  // its own resampling when the sizes differ) with Upscaling Off, FSR's own
  // sharpening with FSR. All SDK presenter settings (present_effect,
  // present_cas_additional_sharpness, present_fsr_sharpness_reduction),
  // applied at once. Up to 0.9.0 Upscaling was Off / Sharpen / FSR: "Sharpen"
  // (CAS at 0) now reads as Upscaling Off with Sharpness Low.
  static constexpr int kSharpLevels = 4;
  // CAS additional sharpness for Low, Medium, High ([0] unused: Off is bilinear).
  static constexpr double kCasSharpness[kSharpLevels] = {0.0, 0.0, 0.5, 1.0};
  // FSR sharpness reduction in stops (less is sharper; 0.2 is FSR's default).
  static constexpr double kFsrReduction[kSharpLevels] = {2.0, 1.0, 0.2, 0.0};
  static constexpr const char* kSharpLevelNames[kSharpLevels] = {"Off\n", "Low\n", "Medium\n", "High\n"};
  static inline uint32_t sharp_strings_ = 0;  // guest: the Sharpness label (32 bytes), 4 values (16 bytes)

  static int UpscalingIndex() { return rex::cvar::GetFlagByName("present_effect") == "fsr" ? 1 : 0; }

  static int SharpnessIndex() {
    const std::string effect = rex::cvar::GetFlagByName("present_effect");
    if (effect == "fsr") return NearestLevel(kFsrReduction, CvarDouble("present_fsr_sharpness_reduction", 0.2));
    if (effect != "cas") return 0;
    const double cas = CvarDouble("present_cas_additional_sharpness", 0.0);
    int best = 1;
    for (int i = 2; i < kSharpLevels; ++i) {
      if (std::fabs(kCasSharpness[i] - cas) < std::fabs(kCasSharpness[best] - cas)) best = i;
    }
    return best;
  }

  // Sets the presenter for an Upscaling and a Sharpness choice.
  static void ApplyPresentChoice(int upscaling, int sharpness) {
    if (upscaling == 1) {
      rex::cvar::SetFlagByName("present_effect", "fsr");
      rex::cvar::SetFlagByName("present_fsr_sharpness_reduction", fmt::format("{}", kFsrReduction[sharpness]));
    } else if (sharpness > 0) {
      rex::cvar::SetFlagByName("present_effect", "cas");
      rex::cvar::SetFlagByName("present_cas_additional_sharpness", fmt::format("{}", kCasSharpness[sharpness]));
    } else {
      rex::cvar::SetFlagByName("present_effect", "bilinear");
    }
    SavePcSettings();
    REXLOG_INFO("[upscaling] present_effect = {}, Sharpness {}", rex::cvar::GetFlagByName("present_effect"),
                sharpness);
    PerfectDarkApp* app = current_instance_;
    if (!app) return;
    app->app_context().CallInUIThreadDeferred([]() {
      auto* graphics = ConcreteGraphics();
      if (graphics && graphics->presenter()) {
        graphics->presenter()->ReloadGuestOutputPaintConfigFromCVarsFromUIThread();
      }
    });
  }

  static void ApplyUpscalingIndex(int index) {
    if (index < 0 || index > 1 || index == UpscalingIndex()) return;
    ApplyPresentChoice(index, SharpnessIndex());
  }

  static void ApplySharpnessIndex(int index) {
    if (index < 0 || index >= kSharpLevels || index == SharpnessIndex()) return;
    ApplyPresentChoice(UpscalingIndex(), index);
  }

  static void PdLabelSharpness(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = sharp_strings_; }

  // ---- Screenshots (F12; HANDOVER 4bc) --------------------------------------
  // F12 saves the game's frame as a PNG in resources\userdata\screenshots: the
  // picture as the game drew it, at the Render Scale resolution, without the
  // window's scaling, upscaling or letterbox. The presenter copies the frame
  // back from the GPU (both backends); the PNG is written by Windows' own
  // encoder (WIC) on a thread of its own, so the game does not wait for it.
#if !defined(_WIN32)
  // Linux: SDL3's PNG writer (pd_image_posix.h).
  static bool WritePng(const std::filesystem::path& path, const rex::ui::RawImage& image) {
    return pd::image::WritePng(path, image.data.data(), image.width, image.height, image.stride, true);
  }
#else
  static bool WritePng(const std::filesystem::path& path, const rex::ui::RawImage& image) {
    // RawImage rows are R8 G8 B8 X8; the encoder takes B8 G8 R8.
    const uint32_t w = image.width, h = image.height;
    const UINT stride = (w * 3 + 3) & ~3u;
    std::vector<uint8_t> bgr(size_t(stride) * h);
    for (uint32_t y = 0; y < h; ++y) {
      const uint8_t* in = image.data.data() + y * image.stride;
      uint8_t* out = bgr.data() + size_t(y) * stride;
      for (uint32_t x = 0; x < w; ++x, in += 4, out += 3) {
        out[0] = in[2];
        out[1] = in[1];
        out[2] = in[0];
      }
    }
    IWICImagingFactory* factory = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    WICPixelFormatGUID format = GUID_WICPixelFormat24bppBGR;
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                         IID_PPV_ARGS(&factory))) &&
              SUCCEEDED(factory->CreateStream(&stream)) &&
              SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
              SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
              SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache)) &&
              SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) &&
              SUCCEEDED(frame->Initialize(nullptr)) && SUCCEEDED(frame->SetSize(w, h)) &&
              SUCCEEDED(frame->SetPixelFormat(&format)) &&
              IsEqualGUID(format, GUID_WICPixelFormat24bppBGR) &&
              SUCCEEDED(frame->WritePixels(h, stride, UINT(bgr.size()), bgr.data())) &&
              SUCCEEDED(frame->Commit()) && SUCCEEDED(encoder->Commit());
    if (frame) frame->Release();
    if (encoder) encoder->Release();
    if (stream) stream->Release();
    if (factory) factory->Release();
    return ok;
  }
#endif

  static void TakeScreenshot() {
    PerfectDarkApp* app = current_instance_;
    auto* graphics = ConcreteGraphics();
    if (!app || app->config_path().empty() || !graphics || !graphics->presenter()) return;
    rex::ui::RawImage image;
    if (!graphics->presenter()->CaptureGuestOutput(image) || !image.width || !image.height) {
      REXLOG_WARN("[screenshot] no frame to capture");
      return;
    }
    const std::filesystem::path folder =
        std::filesystem::path(app->config_path()).parent_path() / "screenshots";
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::time_t now = std::time(nullptr);
    std::tm local = {};
    localtime_s(&local, &now);
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H-%M-%S", &local);
    std::filesystem::path path = folder / (std::string("Perfect Dark ") + stamp + ".png");
    for (int n = 2; std::filesystem::exists(path, ec); ++n) {
      path = folder / (std::string("Perfect Dark ") + stamp + " (" + std::to_string(n) + ").png");
    }
    std::thread([image = std::move(image), path]() {
      const bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
      if (WritePng(path, image)) {
        REXLOG_INFO("[screenshot] {} x {} saved to {}", image.width, image.height,
                    path.filename().string());
        rex::kernel::xam::netplay::ShowNotice(pd_paths::CustomUserDataRoot().empty()
                                                  ? "Screenshot saved to resources\\userdata\\screenshots"
                                                  : "Screenshot saved to screenshots in your saves folder");
      } else {
        REXLOG_WARN("[screenshot] could not write {}", path.string());
      }
      if (com) CoUninitialize();
    }).detach();
  }

  // ---- Aspect Ratio (Settings > Video; HANDOVER 4ay) -------------------------
  // 16:9 (the Xbox version) or 4:3: the game's own N64 screen-ratio switch gives
  // the views the 4:3 field of view (PdHookScreenRatio), and the SDK presenter
  // shows the frame in a 4:3 box with bars at the sides (present_aspect_ratio).
  // Both take effect at once; nothing restarts.
  //
  // 21:9 and 32:9 (issue #47, pd_ultrawide.h): the game's screen is made wider and
  // Plume renders the frame at that width, so the shape is fixed for the run (read
  // once at start, like Render Scale). Choosing one, or leaving one for 16:9 / 4:3,
  // restarts the game from the front end, or during a mission waits for the next
  // start; the entries that would wait read "(requires restart)". 16:9 <-> 4:3 stay
  // live in a run that is not ultrawide. Plume only: with the Classic renderer
  // (gpu_native = false) they read "(needs Plume)" and are refused with a notice,
  // as the texture packs are. Index order: 0 and 1 kept their meaning (the list's
  // own order is kAspectRow below).
  static constexpr int kAspectCount = 4;
  static constexpr const char* kAspectNames[kAspectCount] = {"16:9", "4:3", "21:9", "32:9"};  // pd_aspect_ratio
  // Guest: the four values (16 bytes each), the same "(requires restart)" (32 each), then
  // 21:9 / 32:9 "(needs Plume)" (32 each). Without it the row offers 16:9 / 4:3 from
  // kAspectStrings, as before.
  static inline uint32_t aspect_strings_ = 0;
  static constexpr uint32_t kAspectStringsSize = kAspectCount * 16 + kAspectCount * 32 + 2 * 32;
  // The list shows them narrowest first (the user, 2026-12-24): row r is kAspectNames[kAspectRow[r]],
  // so 4:3, 16:9, 21:9, 32:9. The indices above keep their meaning (the setting is saved by name).
  // A swap of the first two, so the same table maps a value back to its row.
  static constexpr int kAspectRow[kAspectCount] = {1, 0, 2, 3};
  // The last 16:9 / 4:3 setting this run showed (SyncPresentAspect). Whether the
  // picture is 4:3 is PdAspect43 (main.cpp): the setting, read live as before; never
  // in an ultrawide run; and while a 21:9 / 32:9 choice waits for the next start (or
  // is refused under Classic) this, so the run keeps the shape it has until then.
  static inline std::atomic<bool> last_live_43_{false};
  static bool LastLive43() { return last_live_43_.load(std::memory_order_relaxed); }

  // The setting (the choice, also one waiting for the next start), as a row index.
  static int AspectRatioIndex() {
    const std::string value = rex::cvar::GetFlagByName("pd_aspect_ratio");
    for (int i = 1; i < kAspectCount; ++i) {
      if (value == kAspectNames[i]) return i;
    }
    return 0;
  }

  // Whether choosing row `index` changes this run's picture now: the running ultrawide
  // shape only, in an ultrawide run; otherwise 16:9 and 4:3.
  static bool AspectIsLive(int index) {
    const int k = pd::uw::ScaleX16();
    if (k == 21) return index == 2;
    if (k == 32) return index == 3;
    return index == 0 || index == 1;
  }

  // present_aspect_ratio follows pd_aspect_ratio (startup and every change): 4:3
  // gets the presenter's 4:3 box; 16:9 and ultrawide are "auto" (Plume passes its
  // own frame size, which is wide in an ultrawide run).
  static void SyncPresentAspect() {
    const std::string value = rex::cvar::GetFlagByName("pd_aspect_ratio");
    if (value == "4:3" || value == "16:9") last_live_43_ = value == "4:3";
    rex::cvar::SetFlagByName("present_aspect_ratio", PdAspect43() ? "4:3" : "auto");
  }

  static void ApplyAspectRatioIndex(int index) {
    if (index < 0 || index >= kAspectCount) return;
    if (index >= 2 && running_renderer_ != 0) {
      REXLOG_INFO("[aspect] picture shape {} refused: it needs the Plume renderer", kAspectNames[index]);
      rex::kernel::xam::netplay::ShowNotice("21:9 and 32:9 need the Plume renderer.");
      return;
    }
    if (index == AspectRatioIndex()) return;
    rex::cvar::SetFlagByName("pd_aspect_ratio", kAspectNames[index]);
    SyncPresentAspect();
    SavePcSettings();
    if (AspectIsLive(index)) {
      REXLOG_INFO("[aspect] picture shape {}", kAspectNames[index]);
      return;
    }
    REXLOG_INFO("[aspect] picture shape {} chosen: it applies when the game starts", kAspectNames[index]);
    if (RestartIsSafe()) {
      RestartGame("Aspect Ratio");
    }
    rex::kernel::xam::netplay::ShowNotice("Aspect Ratio changes the next time the game starts.");
  }

  // Row `index`'s text (a guest char*).
  static uint32_t AspectLabel(uint32_t index) {
    if (!aspect_strings_) return kAspectStrings + index * 16;  // (16:9 / 4:3 only)
    if (index >= 2 && running_renderer_ != 0) return aspect_strings_ + kAspectCount * 48 + (index - 2) * 32;
    if (!AspectIsLive(int(index))) return aspect_strings_ + kAspectCount * 16 + index * 32;
    return aspect_strings_ + index * 16;
  }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdAspectRatioMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    const uint32_t count = aspect_strings_ ? uint32_t(kAspectCount) : 2;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, count);
        break;
      // Rows are in display order (kAspectRow: 4:3, 16:9, 21:9, 32:9); the values keep theirs.
      case 3: {
        uint32_t r = mem ? ReadGuestU32(mem, data) : 0;
        if (r >= count) r = uint32_t(kAspectRow[0]);  // (the 16:9 row)
        ret = AspectLabel(uint32_t(kAspectRow[r]));
        break;
      }
      case 6: {
        uint32_t r = mem ? ReadGuestU32(mem, data) : 0;
        if (r >= count) r = uint32_t(kAspectRow[0]);  // (the 16:9 row)
        ApplyAspectRatioIndex(kAspectRow[r]);
        break;
      }
      case 7:
        if (mem) {
          uint32_t r = uint32_t(kAspectRow[AspectRatioIndex()]);
          if (r >= count) r = uint32_t(kAspectRow[0]);  // (the 16:9 row)
          WriteGuestU32(mem, data, r);
        }
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdUpscalingMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, 2);
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 1) i = 0;
        ret = kUpscalingStrings + i * 16;
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 1) i = 0;
        ApplyUpscalingIndex(int(i));
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, uint32_t(UpscalingIndex()));
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdSharpnessMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(kSharpLevels));
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kSharpLevels)) i = 0;
        ret = sharp_strings_ + 32 + i * 16;
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kSharpLevels)) i = 0;
        ApplySharpnessIndex(int(i));
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, uint32_t(SharpnessIndex()));
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // ---- Frame Rate (Experimental) (Settings > Graphics, under Vsync; FPS-NOTES.md 15) ----------
  // Pictures a second Plume shows (pd_frame_rate in pd_native_gpu.cpp): 60 = the game's own frames
  // (the path from before it); above, blended pictures in between - the game itself always runs at 60.
  // Unlimited = as many as the PC draws; Display = the screen's refresh rate. A rate the screen can't
  // show (over its rate by more than 3%) or Unlimited turns V-Sync off; V-Sync turned on with one set
  // sets Display (SetPcVsync). Applied from the next frame; saved. English, as the other PC rows.
  static constexpr int kSmoothLevels = 7;
  static constexpr int kSmoothValue[kSmoothLevels] = {60, 90, 120, 144, 240, 0, 1};  // pd_frame_rate
  static constexpr const char* kSmoothNames[kSmoothLevels] = {"60 (Default)\n", "90\n",        "120\n",    "144\n",
                                                              "240\n",          "Unlimited\n", "Display\n"};
  static inline uint32_t smooth_strings_ = 0;  // guest: the label (32 bytes), 7 values (16 bytes each)

  static int FrameRateValue() { return std::atoi(rex::cvar::GetFlagByName("pd_frame_rate").c_str()); }

  // Whether pd_frame_rate value v asks for more than the screen shows (V-Sync must be off for it).
  // Only Plume draws the extra pictures: under Classic (gpu_native = false) the row changes nothing
  // else, V-Sync included.
  static bool FrameRateAboveScreen(int v) {
    if (!PlumeRunning()) return false;
    return v == 0 || (v > 60 && double(v) > pd::NativeDisplayRefreshHz() * 1.03);
  }

  static int FrameSmoothingIndex() {
    const int v = FrameRateValue();
    for (int i = 0; i < kSmoothLevels; ++i)
      if (kSmoothValue[i] == v) return i;
    if (v > 1 && v < 60) return 0;
    // (Another rate, set in the file: shown on the nearest listed one's row.)
    int best = 0;
    for (int i = 1; i <= 4; ++i)
      if (std::abs(kSmoothValue[i] - v) < std::abs(kSmoothValue[best] - v)) best = i;
    return best;
  }

  static void ApplyFrameSmoothingIndex(int index) {
    // (Compared with the value, not the row: a rate from the file shows on the nearest row, and
    // choosing that row there must still set its value.)
    if (index < 0 || index >= kSmoothLevels || kSmoothValue[index] == FrameRateValue()) return;
    const int v = kSmoothValue[index];
    rex::cvar::SetFlagByName("pd_frame_rate", std::to_string(v));
    const bool vsync_off = FrameRateAboveScreen(v) && GetPcVsync();
    if (vsync_off) rex::cvar::SetFlagByName("vsync", "false");
    SavePcSettings();
    if (vsync_off) ApplyVsyncToSwapChain();
    REXLOG_INFO("[settings] Frame Rate {}{}", v == 0 ? std::string("Unlimited") : v == 1 ? std::string("Display")
                                                                                       : std::to_string(v),
                vsync_off ? " (V-Sync turned off: the screen shows fewer)" : "");
  }

  static void PdLabelFrameSmoothing(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = smooth_strings_; }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdFrameSmoothingMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(kSmoothLevels));
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kSmoothLevels)) i = 0;
        ret = smooth_strings_ + 32 + i * 16;
        if (mem && smooth_strings_ && kSmoothValue[i] == 1) {  // "Display (144)": the screen's rate now
          const std::string s = fmt::format("Display ({})\n", std::lround(pd::NativeDisplayRefreshHz()));
          if (s.size() < 16) WriteGuestBytes(mem, ret, s.c_str(), s.size() + 1);
        }
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kSmoothLevels)) i = 0;
        ApplyFrameSmoothingIndex(int(i));
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, uint32_t(FrameSmoothingIndex()));
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // ---- Vivid Colours / Black Level (Settings > Graphics; HANDOVER 4bd) -----
  // The finished frame was drawn for a CRT and looks flat on a panel. Vivid
  // Colours raises saturation and, a little, contrast (around a dark grey, as
  // the game is dark); Black Level takes a floor off the blacks so black is
  // black without crushing the shadows above it. Off, Light, Normal, Heavy;
  // both Off by default. The SDK applies them in the gamma ramp pass
  // (color_saturation, color_contrast, color_black_level), live, and
  // screenshots get them too.
  static constexpr int kColorLevels = 4;
  static constexpr double kVividSaturation[kColorLevels] = {1.0, 1.15, 1.30, 1.50};
  static constexpr double kVividContrast[kColorLevels] = {1.0, 1.03, 1.06, 1.10};
  static constexpr double kBlackLevel[kColorLevels] = {0.0, 0.02, 0.04, 0.07};
  static constexpr const char* kColorLevelNames[kColorLevels] = {"Off\n", "Light\n", "Normal\n",
                                                                 "Heavy\n"};
  static inline uint32_t color_strings_ = 0;  // guest: 2 labels (32 bytes), 4 values (16 bytes)

  static double CvarDouble(const char* name, double fallback) {
    const std::string v = rex::cvar::GetFlagByName(name);
    return v.empty() ? fallback : std::atof(v.c_str());
  }

  // The level whose value is nearest the setting (hand-edited values round).
  static int NearestLevel(const double* levels, double value) {
    int best = 0;
    for (int i = 1; i < kColorLevels; ++i) {
      if (std::fabs(levels[i] - value) < std::fabs(levels[best] - value)) best = i;
    }
    return best;
  }

  static int VividIndex() {
    return NearestLevel(kVividSaturation, CvarDouble("color_saturation", 1.0));
  }
  static int BlackLevelIndex() {
    return NearestLevel(kBlackLevel, CvarDouble("color_black_level", 0.0));
  }

  static void ApplyVividIndex(int index) {
    if (index < 0 || index >= kColorLevels) return;
    rex::cvar::SetFlagByName("color_saturation", fmt::format("{}", kVividSaturation[index]));
    rex::cvar::SetFlagByName("color_contrast", fmt::format("{}", kVividContrast[index]));
    SavePcSettings();
    REXLOG_INFO("[color] Vivid Colours {}", index);
  }

  static void ApplyBlackLevelIndex(int index) {
    if (index < 0 || index >= kColorLevels) return;
    rex::cvar::SetFlagByName("color_black_level", fmt::format("{}", kBlackLevel[index]));
    SavePcSettings();
    REXLOG_INFO("[color] Black Level {}", index);
  }

  // ---- Gamma (Settings > Graphics; issue #34, HANDOVER 4ek) ----------------
  // The whole picture's gamma, after Vivid Colours / Black Level: output =
  // input ^ (1 / gamma), so above 1.0 lifts the shadows and mid-tones of dark
  // levels while black and white stay put. 1.0 (unchanged) by default. The SDK
  // (Classic) and Plume both apply it in their output pass (color_gamma),
  // live, and screenshots get it too.
  static constexpr int kGammaLevels = 9;
  static constexpr double kGammaValues[kGammaLevels] = {0.8, 0.9, 1.0, 1.1, 1.2,
                                                        1.3, 1.4, 1.5, 1.6};
  static constexpr int kGammaDefault = 2;  // 1.0
  static constexpr const char* kGammaNames[kGammaLevels] = {
      "0.8\n", "0.9\n", "1.0 (default)\n", "1.1\n", "1.2\n", "1.3\n", "1.4\n", "1.5\n", "1.6\n"};
  static inline uint32_t gamma_strings_ = 0;  // guest: the label (32 bytes), 9 values (16 bytes)

  static int GammaIndex() {
    const double value = CvarDouble("color_gamma", 1.0);
    int best = 0;
    for (int i = 1; i < kGammaLevels; ++i) {
      if (std::fabs(kGammaValues[i] - value) < std::fabs(kGammaValues[best] - value)) best = i;
    }
    return best;
  }

  static void ApplyGammaIndex(int index) {
    if (index < 0 || index >= kGammaLevels) return;
    rex::cvar::SetFlagByName("color_gamma", fmt::format("{}", kGammaValues[index]));
    SavePcSettings();
    REXLOG_INFO("[color] Gamma {}", kGammaValues[index]);
  }

  static void PdGammaLabel(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = gamma_strings_; }

  // ---- Bloom (Settings > Graphics; issue #35) --------------------------------
  // The milky full-screen glow over bright lights and lens flares (the game's
  // overexposure; pd_bloom and its codegen hook, main.cpp). On by default, as
  // the game shipped; Off leaves the flares themselves and night vision's /
  // the IR scanner's white-out. Live, both renderers.
  static inline uint32_t bloom_label_ = 0;  // guest: "Bloom\n" (16 bytes)
  static void PdLabelBloom(PPCContext& ctx, uint8_t*) { ctx.r3.u64 = bloom_label_; }
  static bool GetPcBloom() {
    const std::string value = rex::cvar::GetFlagByName("pd_bloom");
    return value != "false" && value != "0";
  }
  static void SetPcBloom(bool enabled) {
    if (rex::cvar::SetFlagByName("pd_bloom", enabled ? "true" : "false")) {
      SavePcSettings();
      REXLOG_INFO("[settings] Bloom {}", enabled ? "on" : "off");
    }
  }
  static void PdBloomMenuHandler(PPCContext& ctx, uint8_t*) {
    PdTwoStateHandler(ctx, kStrOff, kStrOn, &GetPcBloom, &SetPcBloom);
  }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdGammaMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(kGammaLevels));
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kGammaLevels)) i = uint32_t(kGammaDefault);
        ret = gamma_strings_ + 32 + i * 16;
        break;
      }
      case 6:
        if (mem) ApplyGammaIndex(int(ReadGuestU32(mem, data)));
        break;
      case 7:
        if (mem) WriteGuestU32(mem, data, uint32_t(GammaIndex()));
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // Same op protocol as PdResolutionMenuHandler; which = 0 Vivid, 1 Black Level.
  template <int which>
  static void PdColorLabel(PPCContext& ctx, uint8_t*) {
    ctx.r3.u64 = color_strings_ + uint32_t(which) * 32;
  }
  template <int which>
  static void PdColorMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, uint32_t(kColorLevels));
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i >= uint32_t(kColorLevels)) i = 0;
        ret = color_strings_ + 64 + i * 16;
        break;
      }
      case 6: {
        const int i = mem ? int(ReadGuestU32(mem, data)) : 0;
        if (which == 0) {
          ApplyVividIndex(i);
        } else {
          ApplyBlackLevelIndex(i);
        }
        break;
      }
      case 7:
        if (mem) WriteGuestU32(mem, data, uint32_t(which == 0 ? VividIndex() : BlackLevelIndex()));
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  // Same op protocol as PdResolutionMenuHandler.
  static void PdRenderScaleMenuHandler(PPCContext& ctx, uint8_t* /*base*/) {
    PerfectDarkApp* app = current_instance_;
    auto* mem = (app && app->runtime()) ? app->runtime()->memory() : nullptr;
    const uint32_t op = ctx.r3.u32;
    const uint32_t data = ctx.r5.u32;
    uint32_t ret = 0;
    switch (op) {
      case 1:
        if (mem) WriteGuestU32(mem, data, 3);
        break;
      case 3: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 2) i = 0;
        ret = int(i) + 1 == running_render_scale_ ? kRenderScaleStrings + i * 16
                                                  : kRenderScaleRestartStrings + i * 32;
        break;
      }
      case 6: {
        uint32_t i = mem ? ReadGuestU32(mem, data) : 0;
        if (i > 2) i = 0;
        ApplyRenderScaleIndex(int(i));
        break;
      }
      case 7:
        if (mem) {
          const int shown = pending_render_scale_index_ >= 0 ? pending_render_scale_index_
                                                             : RenderScaleChoice() - 1;
          WriteGuestU32(mem, data, uint32_t(shown));
        }
        break;
      default:
        break;
    }
    ctx.r3.u64 = ret;
  }

  static void SetPcResolution(int32_t width, int32_t height, int32_t scale) {
    PerfectDarkApp* app = current_instance_;
    if (!app) {
      return;
    }
    // Render Scale alone sets the scale (issue #18): the old F-key dialog's
    // Resolution row used to change it under a running Plume.
    if (render_scale_set_) scale = running_render_scale_;

    // rex::cvar::SetFlagByName returns *success*, not *value changed* - it is
    // true even when the new value equals the old one. Comparing first matters
    // for resolution_scale: ReinitializeContext() is a full GPU teardown
    // (ShutdownContext + SetupContext), which discards every cached GPU-side
    // surface. Firing it when the scale did not actually change costs a
    // needless teardown and blacks out the menu's 3D backdrop, which the game
    // renders once and never regenerates.
    const std::string scale_str = std::to_string(scale);
    const bool scale_differs = rex::cvar::GetFlagByName("resolution_scale") != scale_str;

    bool changed = false;
    changed |= rex::cvar::SetFlagByName("video_mode_width", std::to_string(width));
    changed |= rex::cvar::SetFlagByName("video_mode_height", std::to_string(height));
    bool scale_changed = rex::cvar::SetFlagByName("resolution_scale", scale_str) && scale_differs;
    changed |= scale_changed;

    if (changed) {
      SavePcSettings();
    }

    // Rebuild scale-dependent graphics resources immediately.
    if (scale_changed && app->runtime() && app->runtime()->graphics_system()) {
      app->runtime()->graphics_system()->ReinitializeContext();
    }

    // Apply the output/window resolution immediately (an ultrawide run's window at
    // the picture's shape: WindowWidthFor).
    const int32_t window_width = WindowWidthFor(width, height);
    app->app_context().CallInUIThreadDeferred([app, window_width, height]() {
      if (app->window()) {
        auto* sdl_window = static_cast<rex::ui::WindowSDL*>(app->window());
        sdl_window->SetLogicalSize(window_width, height);
      }
    });
  }

  static int32_t GetPcResolutionIndex() {
    std::string width = rex::cvar::GetFlagByName("video_mode_width");
    std::string height = rex::cvar::GetFlagByName("video_mode_height");

    if (width == "1280" && height == "720") return 0;
    if (width == "1920" && height == "1080") return 1;
    if (width == "2560" && height == "1440") return 2;
    if (width == "3840" && height == "2160") return 3;
    return 1;
  }

  static bool GetPcVsync() {
    std::string value = rex::cvar::GetFlagByName("vsync");
    return value == "true" || value == "1";
  }

  // Vulkan reads V-Sync only when its swap chain is made (vulkan_presenter.cpp): after a change, the
  // swap chain is made again at once, as a window resize does (a Frame Rate above the screen would
  // otherwise run into mailbox V-Sync until the next start). Direct3D 12 reads it every 32 presents.
  static void ApplyVsyncToSwapChain() {
    PerfectDarkApp* app = current_instance_;
    if (!app) return;
    app->app_context().CallInUIThreadDeferred([]() {
      auto* graphics = ConcreteGraphics();
      rex::ui::Presenter* presenter = graphics ? graphics->presenter() : nullptr;
      if (!pd::native_vk::PresenterIsVulkan(presenter)) return;
      presenter->OnSurfaceResizeFromUIThread();
      REXLOG_INFO("[settings] V-Sync {}: Vulkan swap chain made again", GetPcVsync() ? "on" : "off");
    });
  }

  static void SetPcVsync(bool enabled) {
    // command_processor.cpp reads REXCVAR_GET(vsync) every loop iteration, so
    // this takes effect on the next frame - no context reinit needed. (Vulkan's
    // swap chain reads it when made: ApplyVsyncToSwapChain makes it again.)
    // V-Sync on with a Frame Rate the screen can't show: Frame Rate becomes Display.
    if (enabled && FrameRateAboveScreen(FrameRateValue())) {
      rex::cvar::SetFlagByName("pd_frame_rate", "1");
      REXLOG_INFO("[settings] Frame Rate Display (V-Sync turned on)");
    }
    if (rex::cvar::SetFlagByName("vsync", enabled ? "true" : "false")) {
      SavePcSettings();
      ApplyVsyncToSwapChain();
    }
  }

  static bool GetPcShowFps() {
    std::string value = rex::cvar::GetFlagByName("show_fps");
    return value == "true" || value == "1";
  }

  static void SetPcShowFps(bool enabled) {
    if (rex::cvar::SetFlagByName("show_fps", enabled ? "true" : "false")) {
      SavePcSettings();
    }
  }

  // F9 > Online Aim Delay (pd_mp_facing_delay_ms, see src/main.cpp).
  static int GetPcFacingDelay() { return REXCVAR_GET(pd_mp_facing_delay_ms); }

  static void SetPcFacingDelay(int ms) {
    if (rex::cvar::SetFlagByName("pd_mp_facing_delay_ms", std::to_string(ms))) {
      SavePcSettings();
    }
  }

  static bool GetPcFullscreen() {
    std::string value = rex::cvar::GetFlagByName("fullscreen");
    return value == "true" || value == "1";
  }

  static void SetPcFullscreen(bool fullscreen) {
    PerfectDarkApp* app = current_instance_;
    if (!app) {
      return;
    }

    if (rex::cvar::SetFlagByName("fullscreen", fullscreen ? "true" : "false")) {
      SavePcSettings();
    }

    app->app_context().CallInUIThreadDeferred([app, fullscreen]() {
      if (app->window()) {
        app->window()->SetFullscreen(fullscreen);
      }
    });
  }

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnPreSetup(rex::RuntimeConfig& config) override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  // void OnPostLoadXexImage() override {}
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::AchievementNotificationDialog>
  // CreateAchievementNotificationDialog() override;
  // void OnShutdown() override {}

 private:
  inline static PerfectDarkApp* current_instance_ = nullptr;
  rex::ui::ImGuiDrawer* imgui_drawer_ = nullptr;
  bool settings_dialog_open_ = false;
  bool match_picker_open_ = false;

  // TEMP_MENU_SCAN: addresses found by the last F10 scan, reused by the
  // F8/F6 write-watch feature so it doesn't need hardcoded addresses.
  inline static std::vector<uint32_t> last_scan_string_addrs_;
  inline static std::vector<uint32_t> last_scan_ptr_addrs_;
};

inline void PerfectDarkInputTracker::OnDraw(ImGuiIO& /*io*/) {
  // F9 opens the PC settings panel - only with enable_rexglue_menus set, as
  // players change these settings in the game's own menus. A dedicated key
  // nothing else in the game binds. Edge-triggered off a raw GetAsyncKeyState poll, since the
  // settings dialog and this tracker aren't part of the guest input pipeline
  // (which is suspended while a modal ImGui popup is open anyway).
  PerfectDarkApp::TickAutoMenuPatch();
  PerfectDarkApp::TickKeyCapture(app_ && app_->HasWindowFocus());
  PerfectDarkApp::TickStarterName();
  PerfectDarkApp::TickLobbyLabels();
  PerfectDarkApp::TickNameEntry();
  PerfectDarkApp::NoteTypingText();
  PerfectDarkApp::TickStoryComplete();
  PerfectDarkApp::TickFrameStats();
  PerfectDarkApp::TickDisplayInfo();
  PerfectDarkApp::TickWindowShape();
  PerfectDarkApp::TickMenuMouse();
  PerfectDarkApp::TickCutsceneSkip();
  PerfectDarkApp::DrawMenuCursor();
  PerfectDarkApp::TickMatchDetails();
  PerfectDarkApp::DrawPrivateMatchNotice();
  PerfectDarkApp::TickControllerPrompts();
  PerfectDarkApp::TickTitlePrompt();
  PerfectDarkApp::TickTextOverrides();
  PerfectDarkApp::DrawTitleVersion();
  PerfectDarkApp::TickTestPipe();
  PerfectDarkApp::EnsureGamepadFilter();
  PerfectDarkApp::TraceStickLook();
  PerfectDarkApp::TickVulkanNotice();
  PerfectDarkApp::TickExplosionDurations();
  PerfectDarkApp::TickN64Textures();
  PerfectDarkApp::TickExperimental();
  if (app_) app_->TickMatchPicker();
  if (app_) app_->TickUpdateDialog();

  if (app_ && app_->HasWindowFocus()) {
    bool f9_down = (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
    if (f9_down && !f9_was_down_ && PerfectDarkApp::DeveloperMenusEnabled() && !REXCVAR_GET(pd_light_capture)) {
      app_->OpenSettingsDialog();
    }
    f9_was_down_ = f9_down;

    // F12 saves a screenshot (see "Screenshots").
    const bool f12_shot = (GetAsyncKeyState(VK_F12) & 0x8000) != 0;
    if (f12_shot && !f12_shot_was_down_) PerfectDarkApp::TakeScreenshot();
    f12_shot_was_down_ = f12_shot;

    // The Switch Graphics key (pd_n64_textures_key, G) switches between the
    // N64 and the remastered graphics; not while text is being typed (the
    // player name / address box, any ImGui text field). D-pad Down on a pad
    // asks through FilterGamepad.
    bool n64_down = false;
    if (!PerfectDarkApp::TypingText()) {
      for (const int vk : PerfectDarkApp::N64TexturesKeys())
        if (GetAsyncKeyState(vk) & 0x8000) n64_down = true;
    }
    if (n64_down && !n64_key_was_down_) PerfectDarkApp::ToggleTextureSlot();
    n64_key_was_down_ = n64_down;

    // Lighting capture (pd_light_capture): F9 or Insert logs the next frame's
    // draws - under Plume each draw's shaders and constants
    // (gpu_native_trace_frame), under Classic the lighting summary
    // (gpu_draw_capture). Take one with the room lit and one dark, from the same
    // spot. (F9 then no longer opens the developer settings panel.)
    const bool capture_down = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0 || f9_down;
    if (capture_down && !capture_was_down_ && REXCVAR_GET(pd_light_capture) &&
        !rex::cvar::GetFlagByName("pd_light_watch").empty()) {
      // pd_light_watch = "<hex pattern>": the first press watches writes to it,
      // the next lists the code that made them.
      static bool watching = false;
      if (!watching) {
        watching = PerfectDarkApp::WatchPattern(rex::cvar::GetFlagByName("pd_light_watch"), 0x400) > 0;
      } else {
        pd_watch::DisarmMemoryWriteWatch();
        watching = false;
      }
      MessageBeep(MB_OK);
    } else if (capture_down && !capture_was_down_ && REXCVAR_GET(pd_light_capture)) {
      static int captures = 0;
      const bool plume = rex::cvar::GetFlagByName("gpu_native") == "true";
      REXLOG_INFO("[light_capture] #{} ({}): {}", ++captures, plume ? "Plume" : "Classic",
                  plume ? rex::cvar::SetFlagByName("gpu_native_trace_frame", "-1")
                        : rex::cvar::SetFlagByName("gpu_draw_capture", "4000"));
      PerfectDarkApp::DumpGuestMemory(captures);
      MessageBeep(MB_OK);  // heard: the capture was taken
    }
    capture_was_down_ = capture_down;

    // Everything below is a developer diagnostic (see pd_dev_hotkeys).
    if (!REXCVAR_GET(pd_dev_hotkeys)) return;

    // TEMP_MENU_MOUSE
    bool f3_down = (GetAsyncKeyState(VK_F3) & 0x8000) != 0;
    if (f3_down && !f3_was_down_) {
      PerfectDarkApp::DebugFindMenuState();
    }
    f3_was_down_ = f3_down;

    // TEMP_MENU_SCAN
    bool f10_down = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
    if (f10_down && !f10_was_down_) {
      PerfectDarkApp::DebugScanForMenuStrings();
    }
    f10_was_down_ = f10_down;

    // TEMP_MENU_SCAN
    // TEMP_MENU_SCAN: F11 repurposed from the (obsolete) snapshot/diff tool to
    // the native menu patch - see PatchVideoOptionsMenu.
    bool f11_down = (GetAsyncKeyState(VK_F11) & 0x8000) != 0;
    if (f11_down && !f11_was_down_) {
      PerfectDarkApp::PatchVideoOptionsMenu();
    }
    f11_was_down_ = f11_down;

    // TEMP_MENU_SCAN: F12 repurposed again - the sub_82344130 field trace
    // (g_trace_82344130_once) turned out to be a decoy (see HANDOVER.md);
    // now triggers DebugScanForFilenameStrings instead.
    bool f12_down = (GetAsyncKeyState(VK_F12) & 0x8000) != 0;
    if (f12_down && !f12_was_down_) {
      PerfectDarkApp::DebugDumpStaticImage();
    }
    f12_was_down_ = f12_down;

    // TEMP_LOOK_SCAN: F8 repurposed from the obsolete write-watch arm.
    bool f8_down = (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
    if (f8_down && !f8_was_down_) {
      PerfectDarkApp::DebugScanForLookAngles();
    }
    f8_was_down_ = f8_down;

    // TEMP_LIGHT_DIAG: F6 drops GPU caches (see DebugClearGpuCaches).
    bool f6_down = (GetAsyncKeyState(VK_F6) & 0x8000) != 0;
    if (f6_down && !f6_was_down_) {
      PerfectDarkApp::DebugClearGpuCaches();
    }
    f6_was_down_ = f6_down;

    // TEMP_LIGHT_DIAG: F5 forces a full guest-memory re-upload.
    bool f5_down = (GetAsyncKeyState(VK_F5) & 0x8000) != 0;
    if (f5_down && !f5_was_down_) {
      PerfectDarkApp::DebugInvalidateGpuMemory();
    }
    f5_was_down_ = f5_down;

    // TEMP_LIGHT_DIAG: Insert summarises pixel-shader constant c4 (the
    // per-object shade colour) over the next 4000 draws; see gpu_draw_capture
    // in the D3D12 command processor. Take one capture with the room lit and
    // one with it dark, from the same spot.
    bool ins_down = (GetAsyncKeyState(VK_INSERT) & 0x8000) != 0;
    if (ins_down && !ins_was_down_) {
      REXLOG_INFO("[draw_capture] armed for 4000 draws: {}",
                  rex::cvar::SetFlagByName("gpu_draw_capture", "4000"));
    }
    ins_was_down_ = ins_down;

    // TEMP_MENU_SCAN: F7 is reserved by the SDK achievements overlay - do not
    // bind anything here, it opens that panel and hides the guest.



    // TEMP_MENU_SCAN: F2 repurposed from the (decoy-chain) trace2 trigger to
    // ArmWriteWatchOnScreenSplitValueSlot - not F4, since the SDK itself
    // binds F4 to "toggle settings overlay" (rex_app.cpp, bind_settings),
    // which collided with this hotkey originally.
    bool f4_down = (GetAsyncKeyState(VK_F2) & 0x8000) != 0;
    if (f4_down && !f4_was_down_) {
      PerfectDarkApp::ArmWriteWatchOnScreenSplitValueSlot();
    }
    f4_was_down_ = f4_down;

    // TEMP_MENU_SCAN: F1 repurposed from ArmWriteWatchOnItemStruct (that
    // struct turned out to be an unrelated shader-parameter table, not menu
    // data) to DebugDumpStringTable instead. Press F10 first, then F1.
    bool f1_down = (GetAsyncKeyState(VK_F1) & 0x8000) != 0;
    if (f1_down && !f1_was_down_) {
      PerfectDarkApp::DebugDumpStringTable();
    }
    f1_was_down_ = f1_down;
  }
}

inline PerfectDarkSettingsDialog::InputEdges PerfectDarkSettingsDialog::PollInput() {
  InputEdges edges;

  if (!app_ || !app_->HasWindowFocus()) {
    return edges;
  }

  int vks[6] = {VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_ESCAPE};
  bool now_down[6];
  for (int i = 0; i < 6; ++i) {
    now_down[i] = (GetAsyncKeyState(vks[i]) & 0x8000) != 0;
  }

  XINPUT_STATE state{};
  bool pad_connected = XInputGetState(0, &state) == ERROR_SUCCESS;

  if (!input_primed_) {
    for (int i = 0; i < 6; ++i) {
      key_was_down_[i] = now_down[i];
    }
    if (pad_connected) {
      pad_was_connected_ = true;
      pad_buttons_prev_ = state.Gamepad.wButtons;
    }
    input_primed_ = true;
    return edges;
  }

  edges.up = now_down[0] && !key_was_down_[0];
  edges.down = now_down[1] && !key_was_down_[1];
  edges.left = now_down[2] && !key_was_down_[2];
  edges.right = now_down[3] && !key_was_down_[3];
  edges.confirm = now_down[4] && !key_was_down_[4];
  edges.back = now_down[5] && !key_was_down_[5];
  for (int i = 0; i < 6; ++i) {
    key_was_down_[i] = now_down[i];
  }

  if (pad_connected) {
    pad_was_connected_ = true;
    WORD buttons = state.Gamepad.wButtons;
    WORD pressed = buttons & ~pad_buttons_prev_;
    if (pressed & XINPUT_GAMEPAD_DPAD_UP) edges.up = true;
    if (pressed & XINPUT_GAMEPAD_DPAD_DOWN) edges.down = true;
    if (pressed & XINPUT_GAMEPAD_DPAD_LEFT) edges.left = true;
    if (pressed & XINPUT_GAMEPAD_DPAD_RIGHT) edges.right = true;
    if (pressed & XINPUT_GAMEPAD_A) edges.confirm = true;
    if (pressed & XINPUT_GAMEPAD_B) edges.back = true;
    pad_buttons_prev_ = buttons;
  } else if (pad_was_connected_) {
    pad_buttons_prev_ = 0;
  }

  return edges;
}

inline void PerfectDarkSettingsDialog::MoveSelection(int delta) {
  selected_row_ = (selected_row_ + delta + kRowCount) % kRowCount;
}

inline void PerfectDarkSettingsDialog::CycleRow(int row, int delta) {
  switch (row) {
    case kRowFullscreen:
      PerfectDarkApp::SetPcFullscreen(!PerfectDarkApp::GetPcFullscreen());
      break;
    case kRowResolution: {
      static const int32_t kW[] = {1280, 1920, 2560, 3840};
      static const int32_t kH[] = {720, 1080, 1440, 2160};
      static const int32_t kScale[] = {1, 2, 2, 3};
      int index = PerfectDarkApp::GetPcResolutionIndex();
      index = (index + delta + 4) % 4;
      PerfectDarkApp::SetPcResolution(kW[index], kH[index], kScale[index]);
      break;
    }
    case kRowShowFps:
      PerfectDarkApp::SetPcShowFps(!PerfectDarkApp::GetPcShowFps());
      break;
    case kRowFacingDelay: {
      // 200 (the game's own) down to 0; a value set by hand starts from the
      // nearest step.
      static const int kSteps[] = {200, 100, 50, 0};
      const int now = PerfectDarkApp::GetPcFacingDelay();
      auto gap = [now](int step) { return step > now ? step - now : now - step; };
      int index = 0;
      for (int i = 1; i < 4; ++i) {
        if (gap(kSteps[i]) < gap(kSteps[index])) index = i;
      }
      index = (index + delta + 4) % 4;
      PerfectDarkApp::SetPcFacingDelay(kSteps[index]);
      break;
    }
    default:
      break;
  }
}

inline void PerfectDarkSettingsDialog::ActivateRow(int row) {
  // Only Done responds to A/Enter; every other row's value only changes via
  // Left/Right, so a confirm press can't accidentally change a setting.
  if (row == kRowDone) {
    ImGui::CloseCurrentPopup();
    Close();
  }
}

inline void PerfectDarkSettingsDialog::DrawRow(ImDrawList* draw_list, ImVec2 pos, ImVec2 size,
                                               int row, bool selected, const char* label,
                                               const char* value, bool has_value) {
  using namespace pd_ui;

  ImVec2 row_max(pos.x + size.x, pos.y + size.y);
  if (selected) {
    draw_list->AddRectFilledMultiColor(pos, row_max, kRowSelectedTop, kRowSelectedTop,
                                       kRowSelectedBottom, kRowSelectedBottom);
    draw_list->AddRect(pos, row_max, kRowSelectedBorder, 6.0f, 0, 2.0f);
  } else {
    draw_list->AddRectFilled(pos, row_max, kRowIdle, 6.0f);
    draw_list->AddRect(pos, row_max, kRowIdleBorder, 6.0f, 0, 1.5f);
  }

  float label_size = ImGui::GetFontSize();
  ImVec2 label_pos(pos.x + 20.0f, pos.y + (size.y - label_size) * 0.5f);
  draw_list->AddText(nullptr, label_size, label_pos, selected ? kTextSelected : kTextNormal,
                     label);

  if (has_value) {
    float chevron_inset = 34.0f;
    ImU32 chevron_color = selected ? kChevron : kChevronDim;
    DrawChevron(draw_list, ImVec2(row_max.x - size.x * 0.42f, pos.y + size.y * 0.5f), 7.0f, false,
               chevron_color);
    DrawChevron(draw_list, ImVec2(row_max.x - chevron_inset, pos.y + size.y * 0.5f), 7.0f, true,
               chevron_color);

    ImVec2 value_text_size = ImGui::CalcTextSize(value);
    float center_x = row_max.x - (size.x * 0.42f + chevron_inset) * 0.5f;
    ImVec2 value_pos(center_x - value_text_size.x * 0.5f, pos.y + (size.y - label_size) * 0.5f);
    draw_list->AddText(nullptr, label_size, value_pos, selected ? kTextSelected : kTextDim, value);
  }
}

inline void PerfectDarkSettingsDialog::OnDraw(ImGuiIO& io) {
  if (!has_opened_shown_) {
    ImGui::OpenPopup("##PerfectDarkPcSettings");
    has_opened_shown_ = true;
  }

  using namespace pd_ui;

  InputEdges input = PollInput();
  if (input.up) MoveSelection(-1);
  if (input.down) MoveSelection(1);
  if (input.left) CycleRow(selected_row_, -1);
  if (input.right) CycleRow(selected_row_, 1);
  if (input.confirm) ActivateRow(selected_row_);

  ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImVec2 viewport_center =
      viewport ? ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                        viewport->WorkPos.y + viewport->WorkSize.y * 0.5f)
               : ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
  ImGui::SetNextWindowPos(viewport_center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));

  constexpr float kWindowWidth = 460.0f;
  ImGui::SetNextWindowSize(ImVec2(kWindowWidth, 0), ImGuiCond_Always);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 255));

  bool still_open =
      ImGui::BeginPopupModal("##PerfectDarkPcSettings", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);
  if (still_open) {
    if (input.back) {
      ImGui::CloseCurrentPopup();
      Close();
    }

    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 window_pos = ImGui::GetWindowPos();

    constexpr int kRows = kRowCount;
    constexpr float kRowHeight = 42.0f;
    constexpr float kRowSpacing = 8.0f;
    constexpr float kSideMargin = 22.0f;
    constexpr float kTopContent = 66.0f;
    constexpr float kBottomMargin = 20.0f;
    float content_height =
        kTopContent + kRows * kRowHeight + (kRows - 1) * kRowSpacing + kBottomMargin;
    ImVec2 window_size(kWindowWidth, content_height);
    ImVec2 window_end(window_pos.x + window_size.x, window_pos.y + window_size.y);

    ImGui::Dummy(window_size);

    draw_list->PushClipRect(window_pos, window_end, true);
    ImVec2 card_min(window_pos.x + 8, window_pos.y + 6);
    ImVec2 card_max(window_end.x - 8, window_end.y - 6);
    draw_list->AddRectFilledMultiColor(card_min, card_max, kCardTop, kCardTop, kCardBottom,
                                       kCardBottom);
    draw_list->AddRect(card_min, card_max, kCardBorder, 12.0f, 0, 2.0f);
    draw_list->PopClipRect();

    float heading_size = ImGui::GetFontSize() * 1.3f;
    ImVec2 heading_pos(window_pos.x + kSideMargin, window_pos.y + 18.0f);
    draw_list->AddText(nullptr, heading_size, heading_pos, kTextSelected, "DISPLAY OPTIONS");

    float accent_y = window_pos.y + 18.0f + heading_size + 6.0f;
    draw_list->AddLine(ImVec2(window_pos.x + kSideMargin, accent_y),
                       ImVec2(window_end.x - kSideMargin, accent_y), kAccentCyan, 2.0f);

    static const char* kRowLabels[kRowCount] = {
        "Display Mode",
        "Resolution",
        "Show FPS",
        "Online Aim Delay",
        "Done",
    };
    static const char* kResolutionValues[4] = {
        "1280 x 720",
        "1920 x 1080",
        "2560 x 1440",
        "3840 x 2160",
    };

    float row_y = window_pos.y + kTopContent;
    for (int row = 0; row < kRows; ++row) {
      ImVec2 row_pos(window_pos.x + kSideMargin, row_y);
      ImVec2 row_size(window_size.x - kSideMargin * 2.0f, kRowHeight);
      bool selected = (row == selected_row_);

      const char* value = nullptr;
      bool has_value = true;
      switch (row) {
        case kRowFullscreen:
          value = PerfectDarkApp::GetPcFullscreen() ? "Fullscreen" : "Windowed";
          break;
        case kRowResolution:
          value = kResolutionValues[PerfectDarkApp::GetPcResolutionIndex()];
          break;
        case kRowShowFps:
          value = PerfectDarkApp::GetPcShowFps() ? "On" : "Off";
          break;
        case kRowFacingDelay: {
          static char delay_text[24];
          const int ms = PerfectDarkApp::GetPcFacingDelay();
          std::snprintf(delay_text, sizeof(delay_text),
                        ms == 200  ? "%d ms (original)"
                        : ms == 50 ? "%d ms (default)"
                                   : "%d ms",
                        ms);
          value = delay_text;
          break;
        }
        default:
          has_value = false;
          value = "";
          break;
      }

      bool is_action_row = (row == kRowDone);
      if (is_action_row) {
        ImVec2 row_max(row_pos.x + row_size.x, row_pos.y + row_size.y);
        ImU32 top = selected ? kRowSelectedTop : IM_COL32(0x2E, 0x6F, 0xD8, 255);
        ImU32 bottom = selected ? kRowSelectedBottom : IM_COL32(0x1E, 0x49, 0x9A, 255);
        draw_list->AddRectFilledMultiColor(row_pos, row_max, top, top, bottom, bottom);
        draw_list->AddRect(row_pos, row_max, selected ? kRowSelectedBorder : kCardBorder, 6.0f, 0,
                           selected ? 2.0f : 1.5f);
        float font_size = ImGui::GetFontSize();
        ImVec2 text_size = ImGui::CalcTextSize(kRowLabels[row]);
        ImVec2 text_pos(row_pos.x + (row_size.x - text_size.x) * 0.5f,
                        row_pos.y + (row_size.y - font_size) * 0.5f);
        draw_list->AddText(nullptr, font_size, text_pos, kTextSelected, kRowLabels[row]);
      } else {
        DrawRow(draw_list, row_pos, row_size, row, selected, kRowLabels[row], value, has_value);
      }

      // Mouse fallback: Done is a single full-width activation button; every
      // other row only changes value via the drawn left/right chevrons
      // (matching Left/Right being the only way to change a value), and
      // clicking anywhere else on the row just selects it.
      ImGui::PushID(row);
      if (is_action_row) {
        ImGui::SetCursorScreenPos(row_pos);
        if (ImGui::InvisibleButton("row", row_size)) {
          ActivateRow(row);
        }
      } else if (has_value) {
        float row_right = row_pos.x + row_size.x;
        float chevron_left_x = row_right - row_size.x * 0.42f;
        float chevron_right_x = row_right - 34.0f;
        constexpr float kChevronHitHalfWidth = 20.0f;
        float band1_end = chevron_left_x - kChevronHitHalfWidth;
        float band2_end = chevron_left_x + kChevronHitHalfWidth;
        float band3_end = chevron_right_x - kChevronHitHalfWidth;
        float band4_end = chevron_right_x + kChevronHitHalfWidth;

        auto place_band = [&](const char* id, float x0, float x1b) {
          if (x1b <= x0) return false;
          ImGui::SetCursorScreenPos(ImVec2(x0, row_pos.y));
          return ImGui::InvisibleButton(id, ImVec2(x1b - x0, row_size.y));
        };

        if (place_band("b1", row_pos.x, band1_end)) selected_row_ = row;
        if (place_band("b2", band1_end, band2_end)) {
          selected_row_ = row;
          CycleRow(row, -1);
        }
        if (place_band("b3", band2_end, band3_end)) selected_row_ = row;
        if (place_band("b4", band3_end, band4_end)) {
          selected_row_ = row;
          CycleRow(row, 1);
        }
        if (place_band("b5", band4_end, row_right)) selected_row_ = row;
      } else {
        ImGui::SetCursorScreenPos(row_pos);
        if (ImGui::InvisibleButton("row", row_size)) {
          selected_row_ = row;
        }
      }
      ImGui::PopID();

      row_y += kRowHeight + kRowSpacing;
    }

    ImGui::EndPopup();
  }

  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);

  if (!still_open) {
    Close();
  }
}

inline void PdNameEntryDialog::OnDraw(ImGuiIO& io) {
  using namespace pd_ui;
  if (!has_opened_shown_) {
    ImGui::OpenPopup("##PdPlayerName");
    has_opened_shown_ = true;
  }

  // Typed characters come from ImGui's own queue (the window feeds it through
  // ImGuiDrawer::OnKeyChar); Enter, Escape and Backspace are read as edges the
  // same way the F9 panel reads its keys.
  const bool focused = app_ && app_->HasWindowFocus();
  bool now_down[3] = {};
  if (focused) {
    const int vks[3] = {VK_RETURN, VK_ESCAPE, VK_BACK};
    for (int i = 0; i < 3; ++i) now_down[i] = (GetAsyncKeyState(vks[i]) & 0x8000) != 0;
  }
  bool confirm = false, cancel = false, erase = false;
  if (!input_primed_) {
    for (int i = 0; i < 3; ++i) key_was_down_[i] = now_down[i];
    input_primed_ = true;
  } else {
    confirm = now_down[0] && !key_was_down_[0];
    cancel = now_down[1] && !key_was_down_[1];
    erase = now_down[2] && !key_was_down_[2];
    // Held backspace repeats, like any text box.
    const int64_t now_ms = PerfectDarkApp::NowMs();
    if (now_down[2] && !erase) {
      if (!repeat_at_ms_) repeat_at_ms_ = now_ms + 400;
      if (now_ms >= repeat_at_ms_) {
        erase = true;
        repeat_at_ms_ = now_ms + 45;
      }
    } else if (!now_down[2]) {
      repeat_at_ms_ = 0;
    }
    for (int i = 0; i < 3; ++i) key_was_down_[i] = now_down[i];
  }
  // The E that picked "Enter host address..." / "Change name..." arrives as a
  // typed character a frame or two later; ignore characters briefly after
  // opening so it doesn't land in the box.
  const int64_t now_ms = PerfectDarkApp::NowMs();
  if (!opened_at_ms_) opened_at_ms_ = now_ms;
  if (focused && now_ms - opened_at_ms_ >= 250) {
    for (int i = 0; i < io.InputQueueCharacters.Size; ++i) {
      const ImWchar c = io.InputQueueCharacters[i];
      if (c >= 0x20 && c < 0x7f && text_.size() < (kind_ == 1 ? kMaxAddress : kMaxName)) {
        text_.push_back(static_cast<char>(c));
      }
    }
  }
  if (erase && !text_.empty()) text_.pop_back();

  ImGuiViewport* viewport = ImGui::GetMainViewport();
  const ImVec2 center = viewport ? ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                                          viewport->WorkPos.y + viewport->WorkSize.y * 0.5f)
                                 : ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
  ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  constexpr float kWindowWidth = 460.0f;
  ImGui::SetNextWindowSize(ImVec2(kWindowWidth, 0), ImGuiCond_Always);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 255));

  const bool still_open =
      ImGui::BeginPopupModal("##PdPlayerName", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);
  if (still_open) {
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 window_pos = ImGui::GetWindowPos();
    constexpr float kSideMargin = 22.0f;
    const ImVec2 window_size(kWindowWidth, 158.0f);
    const ImVec2 window_end(window_pos.x + window_size.x, window_pos.y + window_size.y);
    ImGui::Dummy(window_size);

    draw_list->PushClipRect(window_pos, window_end, true);
    const ImVec2 card_min(window_pos.x + 8, window_pos.y + 6);
    const ImVec2 card_max(window_end.x - 8, window_end.y - 6);
    draw_list->AddRectFilledMultiColor(card_min, card_max, kCardTop, kCardTop, kCardBottom,
                                       kCardBottom);
    draw_list->AddRect(card_min, card_max, kCardBorder, 12.0f, 0, 2.0f);
    draw_list->PopClipRect();

    const float heading_size = ImGui::GetFontSize() * 1.3f;
    draw_list->AddText(nullptr, heading_size, ImVec2(window_pos.x + kSideMargin, window_pos.y + 18),
                       kTextSelected, kind_ == 1 ? "DIRECT CONNECT - HOST ADDRESS" : "PLAYER NAME");
    const float accent_y = window_pos.y + 18.0f + heading_size + 6.0f;
    draw_list->AddLine(ImVec2(window_pos.x + kSideMargin, accent_y),
                       ImVec2(window_end.x - kSideMargin, accent_y), kAccentCyan, 2.0f);

    // The box, with a caret that blinks so an empty name still looks editable.
    const ImVec2 box_min(window_pos.x + kSideMargin, accent_y + 18.0f);
    const ImVec2 box_max(window_end.x - kSideMargin, box_min.y + 46.0f);
    draw_list->AddRectFilledMultiColor(box_min, box_max, kRowSelectedTop, kRowSelectedTop,
                                       kRowSelectedBottom, kRowSelectedBottom);
    draw_list->AddRect(box_min, box_max, kRowSelectedBorder, 6.0f, 0, 2.0f);
    const float text_size = ImGui::GetFontSize() * 1.15f;
    const ImVec2 text_pos(box_min.x + 14.0f, box_min.y + 12.0f);
    draw_list->AddText(nullptr, text_size, text_pos, kTextSelected, text_.c_str());
    const float text_width =
        ImGui::GetFont()->CalcTextSizeA(text_size, FLT_MAX, 0.0f, text_.c_str()).x;
    if ((PerfectDarkApp::NowMs() / 500) % 2 == 0) {
      const ImVec2 caret(text_pos.x + text_width + 2.0f, text_pos.y);
      draw_list->AddLine(caret, ImVec2(caret.x, caret.y + text_size), kAccentCyan, 2.0f);
    }

    draw_list->AddText(nullptr, ImGui::GetFontSize() * 0.95f,
                       ImVec2(window_pos.x + kSideMargin, box_max.y + 14.0f), kTextDim,
                       kind_ == 1 ? "Enter connects    Esc cancels" : "Enter saves    Esc cancels");

    if (confirm || cancel) {
      saved_ = confirm && !text_.empty();
      ImGui::CloseCurrentPopup();
      Close();
    }
    ImGui::EndPopup();
  } else {
    Close();
  }
  ImGui::PopStyleColor();
  ImGui::PopStyleVar(3);
}

inline void PdNameEntryDialog::OnClose() {
  PerfectDarkApp::OnNameEntryClosed(saved_, text_, kind_);
}

inline void PerfectDarkSettingsDialog::OnClose() {
  if (app_) {
    app_->OnSettingsDialogClosed();
  }
}

inline PerfectDarkMatchPicker::PerfectDarkMatchPicker(rex::ui::ImGuiDrawer* imgui_drawer,
                                                      PerfectDarkApp* app)
    : rex::ui::ImGuiDialog(imgui_drawer), app_(app) {
  rex::kernel::xam::netplay::PendingMatchChoice(&matches_);
}

// Arrow keys plus the default menu keys (W/S move, E select, 1 back), and a
// controller's D-pad, A and B. The first poll only records what is held.
inline void PerfectDarkMatchPicker::PollInput(bool edges[kKeyCount], bool* any_held) {
  static const int kKeys[kKeyCount][3] = {
      {VK_UP, 'W', 0},
      {VK_DOWN, 'S', 0},
      {VK_RETURN, 'E', VK_SPACE},
      {VK_ESCAPE, VK_BACK, '1'},
  };
  static const WORD kPad[kKeyCount] = {XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
                                       XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B};
  const bool focused = app_ && app_->HasWindowFocus();
  XINPUT_STATE pad{};
  const bool pad_ok = focused && XInputGetState(0, &pad) == ERROR_SUCCESS;
  *any_held = false;
  for (int k = 0; k < kKeyCount; ++k) {
    bool down = false;
    for (int vk : kKeys[k]) {
      if (focused && vk && (GetAsyncKeyState(vk) & 0x8000)) down = true;
    }
    if (pad_ok && (pad.Gamepad.wButtons & kPad[k])) down = true;
    edges[k] = primed_ && down && !was_down_[k];
    was_down_[k] = down;
    *any_held = *any_held || down;
  }
  primed_ = true;
}

inline void PerfectDarkMatchPicker::OnDraw(ImGuiIO& io) {
  using namespace pd_ui;
  if (!opened_) {
    ImGui::OpenPopup("##PerfectDarkMatchPicker");
    opened_ = true;
  }

  const int rows = int(matches_.size()) + 1;  // the matches, then Cancel
  bool edges[kKeyCount] = {};
  bool any_held = false;
  PollInput(edges, &any_held);
  if (chosen_ < 0) {
    if (edges[kUp]) selected_ = (selected_ + rows - 1) % rows;
    if (edges[kDown]) selected_ = (selected_ + 1) % rows;
    if (edges[kConfirm]) chosen_ = selected_;
    if (edges[kBack]) chosen_ = rows - 1;
  }
  const bool finish = chosen_ >= 0 && !any_held;

  ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImVec2 viewport_center =
      viewport ? ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                        viewport->WorkPos.y + viewport->WorkSize.y * 0.5f)
               : ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
  ImGui::SetNextWindowPos(viewport_center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));

  // Sized to the window like the notice banner, so the text reads at the
  // same size as the game's own menus.
  const float scale = std::max(1.0f, io.DisplaySize.y / 720.0f);
  ImFont* font = ImGui::GetFont();
  const float font_size = 20.0f * scale;
  const float heading_size = 26.0f * scale;
  auto text_width = [&](const char* text) {
    return font->CalcTextSizeA(font_size, FLT_MAX, 0.0f, text).x;
  };
  const float window_width = 600.0f * scale;
  ImGui::SetNextWindowSize(ImVec2(window_width, 0), ImGuiCond_Always);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 255));

  const bool still_open =
      ImGui::BeginPopupModal("##PerfectDarkMatchPicker", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);
  if (still_open) {
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    ImVec2 window_pos = ImGui::GetWindowPos();

    const float kRowHeight = 50.0f * scale;
    const float kRowSpacing = 10.0f * scale;
    const float kSideMargin = 26.0f * scale;
    const float heading_y = window_pos.y + 20.0f * scale;
    const float accent_y = heading_y + heading_size + 8.0f * scale;
    const float subtitle_y = accent_y + 12.0f * scale;
    const float rows_top = subtitle_y + font_size + 22.0f * scale;
    const float kBottomMargin = 24.0f * scale;
    const float content_height = (rows_top - window_pos.y) + rows * kRowHeight +
                                 (rows - 1) * kRowSpacing + kBottomMargin;
    ImVec2 window_size(window_width, content_height);
    ImVec2 window_end(window_pos.x + window_size.x, window_pos.y + window_size.y);
    ImGui::Dummy(window_size);

    draw_list->PushClipRect(window_pos, window_end, true);
    ImVec2 card_min(window_pos.x + 8 * scale, window_pos.y + 6 * scale);
    ImVec2 card_max(window_end.x - 8 * scale, window_end.y - 6 * scale);
    draw_list->AddRectFilledMultiColor(card_min, card_max, kCardTop, kCardTop, kCardBottom,
                                       kCardBottom);
    draw_list->AddRect(card_min, card_max, kCardBorder, 12.0f * scale, 0, 2.0f * scale);
    draw_list->PopClipRect();

    draw_list->AddText(font, heading_size, ImVec2(window_pos.x + kSideMargin, heading_y),
                       kTextSelected, "JOIN AN ONLINE MATCH");
    draw_list->AddLine(ImVec2(window_pos.x + kSideMargin, accent_y),
                       ImVec2(window_end.x - kSideMargin, accent_y), kAccentCyan, 2.0f * scale);
    draw_list->AddText(font, font_size, ImVec2(window_pos.x + kSideMargin, subtitle_y), kTextDim,
                       "More than one friend is hosting. Whose match?");

    float row_y = rows_top;
    for (int row = 0; row < rows; ++row) {
      ImVec2 row_pos(window_pos.x + kSideMargin, row_y);
      ImVec2 row_size(window_size.x - kSideMargin * 2.0f, kRowHeight);
      ImVec2 row_max(row_pos.x + row_size.x, row_pos.y + row_size.y);
      const bool selected = row == selected_;
      if (selected) {
        draw_list->AddRectFilledMultiColor(row_pos, row_max, kRowSelectedTop, kRowSelectedTop,
                                           kRowSelectedBottom, kRowSelectedBottom);
        draw_list->AddRect(row_pos, row_max, kRowSelectedBorder, 6.0f * scale, 0, 2.0f * scale);
      } else {
        draw_list->AddRectFilled(row_pos, row_max, kRowIdle, 6.0f * scale);
        draw_list->AddRect(row_pos, row_max, kRowIdleBorder, 6.0f * scale, 0, 1.5f * scale);
      }
      const float text_y = row_pos.y + (row_size.y - font_size) * 0.5f;
      const float inset = 22.0f * scale;
      if (row == rows - 1) {
        const char* label = "Cancel - stay in my lobby";
        draw_list->AddText(font, font_size,
                           ImVec2(row_pos.x + (row_size.x - text_width(label)) * 0.5f, text_y),
                           selected ? kTextSelected : kTextNormal, label);
      } else {
        const auto& match = matches_[size_t(row)];
        const std::string label = match.host_name + "'s match";
        draw_list->AddText(font, font_size, ImVec2(row_pos.x + inset, text_y),
                           selected ? kTextSelected : kTextNormal, label.c_str());
        const char* address = match.address.c_str();
        draw_list->AddText(font, font_size,
                           ImVec2(row_max.x - inset - text_width(address), text_y),
                           selected ? kTextSelected : kTextDim, address);
      }
      ImGui::PushID(row);
      ImGui::SetCursorScreenPos(row_pos);
      if (ImGui::InvisibleButton("row", row_size) && chosen_ < 0) {
        selected_ = row;
        chosen_ = row;
      }
      ImGui::PopID();
      row_y += kRowHeight + kRowSpacing;
    }
    if (finish) {
      ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
  }

  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);

  if (finish || !still_open) {
    // Cancel's row index is one past the list, which ChooseMatch treats as
    // cancelling.
    rex::kernel::xam::netplay::ChooseMatch(finish ? size_t(chosen_) : SIZE_MAX);
    Close();
  }
}

inline void PerfectDarkMatchPicker::OnClose() {
  if (app_) {
    app_->OnMatchPickerClosed();
  }
}

// ---- Check for Updates dialog ----------------------------------------------
inline void PerfectDarkUpdateDialog::PollInput(bool edges[kKeyCount], bool* any_held) {
  static const int kKeys[kKeyCount][3] = {
      {VK_UP, 'W', 0},
      {VK_DOWN, 'S', 0},
      {VK_RETURN, 'E', VK_SPACE},
      {VK_ESCAPE, VK_BACK, '1'},
  };
  static const WORD kPad[kKeyCount] = {XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_A,
                                       XINPUT_GAMEPAD_B};
  const bool focused = app_ && app_->HasWindowFocus();
  XINPUT_STATE pad{};
  const bool pad_ok = focused && XInputGetState(0, &pad) == ERROR_SUCCESS;
  *any_held = false;
  for (int k = 0; k < kKeyCount; ++k) {
    bool down = false;
    for (int vk : kKeys[k]) {
      if (focused && vk && (GetAsyncKeyState(vk) & 0x8000)) down = true;
    }
    if (pad_ok && (pad.Gamepad.wButtons & kPad[k])) down = true;
    edges[k] = primed_ && down && !was_down_[k];
    was_down_[k] = down;
    *any_held = *any_held || down;
  }
  if (PerfectDarkApp::test_dialog_down_.exchange(false)) edges[kDown] = true;
  if (PerfectDarkApp::test_dialog_press_.exchange(false)) edges[kConfirm] = true;
  primed_ = true;
}

inline void PerfectDarkUpdateDialog::OnDraw(ImGuiIO& io) {
  using namespace pd_ui;
  using State = PerfectDarkApp::UpdateState;
  if (!opened_) {
    ImGui::OpenPopup("##PerfectDarkUpdate");
    opened_ = true;
  }
  const PerfectDarkApp::UpdateStatus status = PerfectDarkApp::CurrentUpdateStatus();
  const bool offer = status.state == State::kAvailable && !blocked_;
  // The text and the rows for the current answer.
  std::string line1, line2;
  std::vector<const char*> labels;
  const std::string current = PD_VERSION;
  switch (status.state) {
    case State::kIdle:
    case State::kChecking:
      line1 = "Asking GitHub for the latest release...";
      labels = {"Cancel"};
      break;
    case State::kUpToDate:
      line1 = "Perfect Dark is up to date (v" + current + ").";
      labels = {"OK"};
      break;
    case State::kFailed:
      line1 = "Could not check for updates: " + status.error + ".";
      line2 = "Check your internet connection and try again later.";
      labels = {"OK"};
      break;
    case State::kNoLauncher:
#if defined(_WIN32)
      line1 = "Updates work in the release folder: Perfect Dark.exe beside the resources folder.";
#else
      line1 = "Updates work in the release folder: Perfect Dark.sh beside the resources folder.";
#endif
      labels = {"OK"};
      break;
    case State::kRecompLauncher:
      line1 = "This copy was started by RecompLauncher, which installs new releases itself.";
      line2 = "Update the game from RecompLauncher.";
      labels = {"OK"};
      break;
    case State::kAvailable:
      if (blocked_) {
        line1 = "Updating closes the game.";
        line2 = "Quit to the main menu (and leave any network game) first, then try again.";
        labels = {"OK"};
      } else {
        line1 = "Version " + status.latest + " is available. You have " + current + ".";
#if defined(_WIN32)
        line2 = "The game closes, the update downloads" +
                (status.size ? fmt::format(" ({:.0f} MB)", status.size / 1048576.0) : std::string()) +
                " and installs, then you can play. Your saves and settings are kept.";
        labels = {"Update now", "Not now"};
#else
        if (PerfectDarkApp::CanSelfUpdate()) {
          line2 = "The game closes, the update downloads" +
                  (status.size ? fmt::format(" ({:.0f} MB)", status.size / 1048576.0) : std::string()) +
                  " and installs, then the game starts again. Your saves and settings are kept.";
          labels = {"Update now", "Not now"};
        } else {
          line2 = "Download the Linux release from its page and extract it over this folder. "
                  "Your saves and settings are kept.";
          labels = {"Open the page", "Not now"};
        }
#endif
      }
      break;
  }
  const int rows = int(labels.size());
  if (selected_ >= rows) selected_ = 0;

  bool edges[kKeyCount] = {};
  bool any_held = false;
  PollInput(edges, &any_held);
  if (chosen_ < 0) {
    if (edges[kUp]) selected_ = (selected_ + rows - 1) % rows;
    if (edges[kDown]) selected_ = (selected_ + 1) % rows;
    if (edges[kConfirm]) chosen_ = selected_;
    if (edges[kBack]) chosen_ = rows - 1;
  }
  bool finish = false;
  if (chosen_ >= 0 && !any_held) {
    if (offer && chosen_ == 0) {
#if defined(_WIN32)
      if (PerfectDarkApp::RestartIsSafe()) PerfectDarkApp::StartUpdater();
      blocked_ = true;  // asks to quit to the main menu first
      selected_ = 0;
#else
      if (!PerfectDarkApp::CanSelfUpdate()) {
        PerfectDarkApp::OpenReleasePage();
        finish = true;
      } else {
        if (PerfectDarkApp::RestartIsSafe()) PerfectDarkApp::StartUpdater();  // returns on failure only
        if (PerfectDarkApp::RestartIsSafe()) {
          finish = true;  // could not start the script: the page opened instead
        } else {
          blocked_ = true;  // asks to quit to the main menu first
          selected_ = 0;
        }
      }
#endif
    } else {
      finish = true;
    }
    chosen_ = finish ? chosen_ : -1;
  }

  ImGuiViewport* viewport = ImGui::GetMainViewport();
  const ImVec2 center = viewport ? ImVec2(viewport->WorkPos.x + viewport->WorkSize.x * 0.5f,
                                          viewport->WorkPos.y + viewport->WorkSize.y * 0.5f)
                                 : ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);
  ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
  const float scale = std::max(1.0f, io.DisplaySize.y / 720.0f);
  ImFont* font = ImGui::GetFont();
  const float font_size = 20.0f * scale, heading_size = 26.0f * scale;
  const float window_width = 640.0f * scale;
  const float kSideMargin = 26.0f * scale;
  const float wrap = window_width - kSideMargin * 2.0f;
  ImGui::SetNextWindowSize(ImVec2(window_width, 0), ImGuiCond_Always);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 10.0f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, IM_COL32(0, 0, 0, 255));
  const bool still_open =
      ImGui::BeginPopupModal("##PerfectDarkUpdate", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar);
  if (still_open) {
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    const ImVec2 window_pos = ImGui::GetWindowPos();
    const float kRowHeight = 50.0f * scale, kRowSpacing = 10.0f * scale;
    const float heading_y = window_pos.y + 20.0f * scale;
    const float accent_y = heading_y + heading_size + 8.0f * scale;
    const float text1_y = accent_y + 14.0f * scale;
    const float h1 = font->CalcTextSizeA(font_size, FLT_MAX, wrap, line1.c_str()).y;
    const float text2_y = text1_y + h1 + 8.0f * scale;
    const float h2 = line2.empty() ? 0.0f : font->CalcTextSizeA(font_size, FLT_MAX, wrap, line2.c_str()).y;
    const float rows_top = text2_y + h2 + 22.0f * scale;
    const float content_height = (rows_top - window_pos.y) + rows * kRowHeight + (rows - 1) * kRowSpacing + 24.0f * scale;
    const ImVec2 window_end(window_pos.x + window_width, window_pos.y + content_height);
    ImGui::Dummy(ImVec2(window_width, content_height));
    draw_list->PushClipRect(window_pos, window_end, true);
    const ImVec2 card_min(window_pos.x + 8 * scale, window_pos.y + 6 * scale);
    const ImVec2 card_max(window_end.x - 8 * scale, window_end.y - 6 * scale);
    draw_list->AddRectFilledMultiColor(card_min, card_max, kCardTop, kCardTop, kCardBottom, kCardBottom);
    draw_list->AddRect(card_min, card_max, kCardBorder, 12.0f * scale, 0, 2.0f * scale);
    draw_list->PopClipRect();
    draw_list->AddText(font, heading_size, ImVec2(window_pos.x + kSideMargin, heading_y), kTextSelected,
                       "CHECK FOR UPDATES");
    draw_list->AddLine(ImVec2(window_pos.x + kSideMargin, accent_y), ImVec2(window_end.x - kSideMargin, accent_y),
                       kAccentCyan, 2.0f * scale);
    draw_list->AddText(font, font_size, ImVec2(window_pos.x + kSideMargin, text1_y), kTextNormal, line1.c_str(),
                       nullptr, wrap);
    if (!line2.empty())
      draw_list->AddText(font, font_size, ImVec2(window_pos.x + kSideMargin, text2_y), kTextDim, line2.c_str(),
                         nullptr, wrap);
    float row_y = rows_top;
    for (int row = 0; row < rows; ++row) {
      const ImVec2 row_pos(window_pos.x + kSideMargin, row_y);
      const ImVec2 row_size(window_width - kSideMargin * 2.0f, kRowHeight);
      const ImVec2 row_max(row_pos.x + row_size.x, row_pos.y + row_size.y);
      const bool selected = row == selected_;
      if (selected) {
        draw_list->AddRectFilledMultiColor(row_pos, row_max, kRowSelectedTop, kRowSelectedTop, kRowSelectedBottom,
                                           kRowSelectedBottom);
        draw_list->AddRect(row_pos, row_max, kRowSelectedBorder, 6.0f * scale, 0, 2.0f * scale);
      } else {
        draw_list->AddRectFilled(row_pos, row_max, kRowIdle, 6.0f * scale);
        draw_list->AddRect(row_pos, row_max, kRowIdleBorder, 6.0f * scale, 0, 1.5f * scale);
      }
      const float text_width = font->CalcTextSizeA(font_size, FLT_MAX, 0.0f, labels[row]).x;
      draw_list->AddText(font, font_size,
                         ImVec2(row_pos.x + (row_size.x - text_width) * 0.5f, row_pos.y + (row_size.y - font_size) * 0.5f),
                         selected ? kTextSelected : kTextNormal, labels[row]);
      ImGui::PushID(row);
      ImGui::SetCursorScreenPos(row_pos);
      if (ImGui::InvisibleButton("row", row_size) && chosen_ < 0) {
        selected_ = row;
        chosen_ = row;
      }
      ImGui::PopID();
      row_y += kRowHeight + kRowSpacing;
    }
    if (finish) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
  }
  ImGui::PopStyleColor(1);
  ImGui::PopStyleVar(3);
  if (finish || !still_open) Close();
}

inline void PerfectDarkUpdateDialog::OnClose() {
  REXLOG_INFO("[update] box closed");
  if (app_) app_->OnUpdateDialogClosed();
}
