// Linux stand-ins for the few Win32 calls the PC layer makes in many places: the key state
// (GetAsyncKeyState with Win32 virtual-key codes, which the SDK's rex::ui::VirtualKey and the
// keybinds use too), the performance counter, Sleep and the exe's path. Everything bigger that
// only Windows has (file pickers, WinHTTP, crash dumps, D3D12) is kept apart with
// #if defined(_WIN32) where it is used. Windows builds never include this file.
#pragma once

#if !defined(_WIN32)

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_stdinc.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <rex/memory/utils.h>
#include <rex/ui/sdl_virtual_key.h>
#include <rex/ui/virtual_key.h>

#include "pd_msvc_compat.h"  // (force included as well; _byteswap_*, _wcsicmp, localtime_s)

#include <pthread.h>
#include <sched.h>
#include <strings.h>
#include <sys/resource.h>
#include <unistd.h>

#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <array>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

using DWORD = uint32_t;
using UINT = unsigned int;
using BOOL = int;
using HRESULT = long;

// The Win32 virtual-key codes the PC layer names (same numbers as rex::ui::VirtualKey).
constexpr int VK_LBUTTON = 0x01, VK_RBUTTON = 0x02, VK_MBUTTON = 0x04, VK_XBUTTON1 = 0x05,
              VK_XBUTTON2 = 0x06;
constexpr int VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D, VK_SHIFT = 0x10, VK_CONTROL = 0x11,
              VK_MENU = 0x12, VK_ESCAPE = 0x1B, VK_SPACE = 0x20;
constexpr int VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28, VK_SNAPSHOT = 0x2C,
              VK_INSERT = 0x2D, VK_DELETE = 0x2E;
constexpr int VK_LWIN = 0x5B, VK_RWIN = 0x5C, VK_APPS = 0x5D;
constexpr int VK_F1 = 0x70, VK_F2 = 0x71, VK_F3 = 0x72, VK_F4 = 0x73, VK_F5 = 0x74, VK_F6 = 0x75,
              VK_F7 = 0x76, VK_F8 = 0x77, VK_F9 = 0x78, VK_F10 = 0x79, VK_F11 = 0x7A, VK_F12 = 0x7B;
constexpr int VK_LSHIFT = 0xA0, VK_RSHIFT = 0xA1, VK_LCONTROL = 0xA2, VK_RCONTROL = 0xA3,
              VK_LMENU = 0xA4, VK_RMENU = 0xA5;

namespace pd_posix {

// Every SDL scancode that stands for each virtual key (the SDK's own translation, inverted once).
inline const std::array<std::vector<SDL_Scancode>, 256>& ScancodesByVk() {
  static const std::array<std::vector<SDL_Scancode>, 256> table = [] {
    std::array<std::vector<SDL_Scancode>, 256> t;
    for (int sc = 0; sc < SDL_SCANCODE_COUNT; ++sc) {
      const uint32_t vk = uint32_t(rex::ui::TranslateSDLScancode(SDL_Scancode(sc)));
      if (vk > 0 && vk < 256) t[vk].push_back(SDL_Scancode(sc));
    }
    return t;
  }();
  return table;
}

inline bool KeyDown(int vk) {
  switch (vk) {
    case VK_LBUTTON:
    case VK_RBUTTON:
    case VK_MBUTTON:
    case VK_XBUTTON1:
    case VK_XBUTTON2: {
      const SDL_MouseButtonFlags buttons = SDL_GetMouseState(nullptr, nullptr);
      const int b = vk == VK_LBUTTON    ? SDL_BUTTON_LEFT
                    : vk == VK_RBUTTON  ? SDL_BUTTON_RIGHT
                    : vk == VK_MBUTTON  ? SDL_BUTTON_MIDDLE
                    : vk == VK_XBUTTON1 ? SDL_BUTTON_X1
                                        : SDL_BUTTON_X2;
      return (buttons & SDL_BUTTON_MASK(b)) != 0;
    }
    case VK_SHIFT:
      return KeyDown(VK_LSHIFT) || KeyDown(VK_RSHIFT);
    case VK_CONTROL:
      return KeyDown(VK_LCONTROL) || KeyDown(VK_RCONTROL);
    case VK_MENU:
      return KeyDown(VK_LMENU) || KeyDown(VK_RMENU);
    default:
      break;
  }
  if (vk <= 0 || vk >= 256) return false;
  int count = 0;
  const bool* keys = SDL_GetKeyboardState(&count);
  if (!keys) return false;
  for (const SDL_Scancode sc : ScancodesByVk()[size_t(vk)])
    if (int(sc) < count && keys[sc]) return true;
  return false;
}

// UTF-8 <-> wide (UTF-32 here), as Windows' MultiByteToWideChar / WideCharToMultiByte with
// CP_UTF8 do for the PC layer's Utf8 / Wide helpers. Bad bytes become U+FFFD.
inline std::wstring Wide(const std::string& s) {
  std::wstring w;
  size_t i = 0;
  while (i < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[i]);
    size_t extra = 0;
    uint32_t cp = c;
    if (c >= 0x80) {
      if ((c >> 5) == 0x6) {
        extra = 1, cp = c & 0x1F;
      } else if ((c >> 4) == 0xE) {
        extra = 2, cp = c & 0x0F;
      } else if ((c >> 3) == 0x1E) {
        extra = 3, cp = c & 0x07;
      } else {
        w += wchar_t(0xFFFD), ++i;
        continue;
      }
    }
    bool ok = i + extra < s.size();
    for (size_t k = 1; ok && k <= extra; ++k) {
      const unsigned char cc = static_cast<unsigned char>(s[i + k]);
      if ((cc & 0xC0) != 0x80) {
        ok = false;
      } else {
        cp = (cp << 6) | (cc & 0x3F);
      }
    }
    if (ok) {
      w += wchar_t(cp), i += extra + 1;
    } else {
      w += wchar_t(0xFFFD), ++i;
    }
  }
  return w;
}
inline std::string Utf8(const std::wstring& w) {
  std::string s;
  for (const wchar_t wc : w) {
    const uint32_t cp = uint32_t(wc);
    if (cp < 0x80) {
      s += char(cp);
    } else if (cp < 0x800) {
      s += char(0xC0 | (cp >> 6)), s += char(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
      s += char(0xE0 | (cp >> 12)), s += char(0x80 | ((cp >> 6) & 0x3F)), s += char(0x80 | (cp & 0x3F));
    } else {
      s += char(0xF0 | (cp >> 18)), s += char(0x80 | ((cp >> 12) & 0x3F)), s += char(0x80 | ((cp >> 6) & 0x3F)),
          s += char(0x80 | (cp & 0x3F));
    }
  }
  return s;
}

// The running program's own path (/proc/self/exe).
inline std::filesystem::path ExePath() {
  std::error_code ec;
  const auto p = std::filesystem::read_symlink("/proc/self/exe", ec);
  return ec ? std::filesystem::path() : p;
}

}  // namespace pd_posix

// Only the high bit is used by the callers (down now).
inline int16_t GetAsyncKeyState(int vk) { return pd_posix::KeyDown(vk) ? int16_t(0x8000) : int16_t(0); }

union LARGE_INTEGER {
  struct {
    uint32_t LowPart;
    int32_t HighPart;
  };
  int64_t QuadPart;
};
inline BOOL QueryPerformanceCounter(LARGE_INTEGER* t) {
  timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  t->QuadPart = int64_t(ts.tv_sec) * 1000000000LL + ts.tv_nsec;
  return 1;
}
inline BOOL QueryPerformanceFrequency(LARGE_INTEGER* f) {
  f->QuadPart = 1000000000LL;
  return 1;
}
inline void Sleep(DWORD ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }

// Wide-path file calls with '\' separators (the renderer's shader and pipeline caches), as the
// system's own with '/'.
namespace pd_posix {
inline std::string HostPath(const wchar_t* path) {
  std::wstring w(path ? path : L"");
  for (wchar_t& c : w)
    if (c == L'\\') c = L'/';
  return Utf8(w);
}
}  // namespace pd_posix
inline std::FILE* _wfopen(const wchar_t* path, const wchar_t* mode) {
  std::string m;
  for (const wchar_t* c = mode; *c; ++c) m += char(*c);
  return std::fopen(pd_posix::HostPath(path).c_str(), m.c_str());
}
// (A std::filesystem::path's own string is char here.)
inline std::FILE* _wfopen(const char* path, const wchar_t* mode) {
  std::string m;
  for (const wchar_t* c = mode; *c; ++c) m += char(*c);
  return std::fopen(path, m.c_str());
}

// Page protection, for the few patches written into the game's read-only program image (the
// shader text fixes): the SDK's own call, page aligned.
constexpr DWORD PAGE_NOACCESS = 0x01, PAGE_READONLY = 0x02, PAGE_READWRITE = 0x04, PAGE_EXECUTE_READWRITE = 0x40;
inline BOOL VirtualProtect(void* base, size_t size, DWORD protect, DWORD* old_protect) {
  using rex::memory::PageAccess;
  const uintptr_t page = uintptr_t(sysconf(_SC_PAGESIZE));
  const uintptr_t start = uintptr_t(base) & ~(page - 1);
  const uintptr_t end = (uintptr_t(base) + size + page - 1) & ~(page - 1);
  const PageAccess want = protect == PAGE_READWRITE || protect == PAGE_EXECUTE_READWRITE ? PageAccess::kReadWrite
                          : protect == PAGE_NOACCESS                                       ? PageAccess::kNoAccess
                                                                                           : PageAccess::kReadOnly;
  PageAccess before = PageAccess::kNoAccess;
  if (!rex::memory::Protect(reinterpret_cast<void*>(start), size_t(end - start), want, &before)) return 0;
  if (old_protect)
    *old_protect = before == PageAccess::kReadWrite ? PAGE_READWRITE
                   : before == PageAccess::kNoAccess ? PAGE_NOACCESS
                                                     : PAGE_READONLY;
  return 1;
}

// A developer key's beep (Windows' MessageBeep): nothing here.
constexpr UINT MB_OK = 0;
inline BOOL MessageBeep(UINT) { return 1; }
inline BOOL CreateDirectoryW(const wchar_t* path, void*) {
  std::error_code ec;
  return std::filesystem::create_directory(pd_posix::HostPath(path), ec) ? 1 : 0;
}
constexpr DWORD INVALID_FILE_ATTRIBUTES = 0xFFFFFFFFu, FILE_ATTRIBUTE_DIRECTORY = 0x10, FILE_ATTRIBUTE_NORMAL = 0x80;
inline DWORD GetFileAttributesW(const wchar_t* path) {
  std::error_code ec;
  const auto st = std::filesystem::status(pd_posix::HostPath(path), ec);
  if (ec || !std::filesystem::exists(st)) return INVALID_FILE_ATTRIBUTES;
  return std::filesystem::is_directory(st) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
}
inline BOOL DeleteFileW(const wchar_t* path) {
  std::error_code ec;
  return std::filesystem::remove(pd_posix::HostPath(path), ec) ? 1 : 0;
}
constexpr DWORD MOVEFILE_REPLACE_EXISTING = 1;
inline BOOL MoveFileExW(const wchar_t* from, const wchar_t* to, DWORD) {
  std::error_code ec;
  std::filesystem::rename(pd_posix::HostPath(from), pd_posix::HostPath(to), ec);
  return ec ? 0 : 1;
}

// Threads: names and priorities (Linux schedules each thread by its own nice value; a priority
// above normal needs privileges and is skipped quietly where Windows would grant it).
using HANDLE = void*;
constexpr int MAX_PATH = 4096;
constexpr int THREAD_PRIORITY_LOWEST = -2, THREAD_PRIORITY_BELOW_NORMAL = -1, THREAD_PRIORITY_NORMAL = 0,
              THREAD_PRIORITY_ABOVE_NORMAL = 1, THREAD_PRIORITY_HIGHEST = 2, THREAD_PRIORITY_TIME_CRITICAL = 15;
inline HANDLE GetCurrentThread() { return nullptr; }  // (the calling thread, for the calls below)
inline DWORD GetCurrentThreadId() { return DWORD(gettid()); }
inline BOOL SetThreadPriority(HANDLE, int priority) {
  const int nice_value = priority >= THREAD_PRIORITY_HIGHEST ? -5
                         : priority == THREAD_PRIORITY_ABOVE_NORMAL ? -2
                         : priority == THREAD_PRIORITY_NORMAL ? 0
                         : priority == THREAD_PRIORITY_BELOW_NORMAL ? 5
                                                                    : 10;
  return setpriority(PRIO_PROCESS, id_t(gettid()), nice_value) == 0 ? 1 : 0;
}
inline HRESULT SetThreadDescription(HANDLE, const wchar_t* name) {
  std::string n = pd_posix::Utf8(name ? std::wstring(name) : std::wstring());
  if (n.size() > 15) n.resize(15);  // (the kernel's limit)
  pthread_setname_np(pthread_self(), n.c_str());
  return 0;
}
// The exe's own path (the only use: GetModuleFileNameW(nullptr, ...)).
inline DWORD GetModuleFileNameW(void*, wchar_t* buffer, DWORD size) {
  const std::wstring w = pd_posix::Wide(pd_posix::ExePath().string());
  const DWORD n = DWORD(std::min<size_t>(w.size(), size ? size - 1 : 0));
  std::wmemcpy(buffer, w.data(), n);
  if (size) buffer[n] = 0;
  return n;
}

inline BOOL SwitchToThread() { return sched_yield() == 0 ? 1 : 0; }

// The window handle the Windows code passes around (the SDK's SDL window has none on Linux:
// GetNativeWindowHandle() is null there), and COM, which the screenshot threads start and end
// around Windows' PNG encoder: nothing to do here (pictures go through pd_image_posix.h).
using HWND = void*;
#define SUCCEEDED(hr) (static_cast<HRESULT>(hr) >= 0)
#define FAILED(hr) (static_cast<HRESULT>(hr) < 0)
constexpr int COINIT_MULTITHREADED = 0, COINIT_APARTMENTTHREADED = 2, COINIT_DISABLE_OLE1DDE = 4;
inline HRESULT CoInitializeEx(void*, int) { return 1; }  // S_FALSE
inline void CoUninitialize() {}

// XInput, for the few places that ask a real controller directly (a cutscene skip on A, the
// menus' pad keys, "is a pad connected"): the gamepads SDL has open (the SDK's SDL driver opens
// every one), in SDL's order. Button bits and stick ranges as XInput's.
using WORD = uint16_t;
constexpr DWORD ERROR_SUCCESS = 0, ERROR_DEVICE_NOT_CONNECTED = 1167;
constexpr DWORD XUSER_MAX_COUNT = 4;
constexpr WORD XINPUT_GAMEPAD_DPAD_UP = 0x0001, XINPUT_GAMEPAD_DPAD_DOWN = 0x0002,
               XINPUT_GAMEPAD_DPAD_LEFT = 0x0004, XINPUT_GAMEPAD_DPAD_RIGHT = 0x0008,
               XINPUT_GAMEPAD_START = 0x0010, XINPUT_GAMEPAD_BACK = 0x0020, XINPUT_GAMEPAD_LEFT_THUMB = 0x0040,
               XINPUT_GAMEPAD_RIGHT_THUMB = 0x0080, XINPUT_GAMEPAD_LEFT_SHOULDER = 0x0100,
               XINPUT_GAMEPAD_RIGHT_SHOULDER = 0x0200, XINPUT_GAMEPAD_A = 0x1000, XINPUT_GAMEPAD_B = 0x2000,
               XINPUT_GAMEPAD_X = 0x4000, XINPUT_GAMEPAD_Y = 0x8000;
struct XINPUT_GAMEPAD {
  WORD wButtons;
  uint8_t bLeftTrigger;
  uint8_t bRightTrigger;
  int16_t sThumbLX, sThumbLY, sThumbRX, sThumbRY;
};
struct XINPUT_STATE {
  DWORD dwPacketNumber;
  XINPUT_GAMEPAD Gamepad;
};
inline DWORD XInputGetState(DWORD index, XINPUT_STATE* state) {
  int count = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&count);
  DWORD result = ERROR_DEVICE_NOT_CONNECTED;
  if (ids && int(index) < count) {
    if (SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[index])) {
      static constexpr std::pair<SDL_GamepadButton, WORD> kButtons[] = {
          {SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP},
          {SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN},
          {SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT},
          {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT},
          {SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START},
          {SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK},
          {SDL_GAMEPAD_BUTTON_LEFT_STICK, XINPUT_GAMEPAD_LEFT_THUMB},
          {SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB},
          {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER},
          {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER},
          {SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A},
          {SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B},
          {SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X},
          {SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y},
      };
      XINPUT_STATE s{};
      for (const auto& [b, bit] : kButtons)
        if (SDL_GetGamepadButton(pad, b)) s.Gamepad.wButtons |= bit;
      const auto trigger = [pad](SDL_GamepadAxis a) {
        return uint8_t(std::max(0, int(SDL_GetGamepadAxis(pad, a))) * 255 / 32767);
      };
      const auto stick = [pad](SDL_GamepadAxis a, bool flip) {
        const int v = SDL_GetGamepadAxis(pad, a);  // SDL: down / right positive
        return int16_t(flip ? std::clamp(-v, -32768, 32767) : v);
      };
      s.Gamepad.bLeftTrigger = trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
      s.Gamepad.bRightTrigger = trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
      s.Gamepad.sThumbLX = stick(SDL_GAMEPAD_AXIS_LEFTX, false);
      s.Gamepad.sThumbLY = stick(SDL_GAMEPAD_AXIS_LEFTY, true);
      s.Gamepad.sThumbRX = stick(SDL_GAMEPAD_AXIS_RIGHTX, false);
      s.Gamepad.sThumbRY = stick(SDL_GAMEPAD_AXIS_RIGHTY, true);
      if (state) *state = s;
      result = ERROR_SUCCESS;
    }
  }
  SDL_free(ids);
  return result;
}

#endif  // !_WIN32
