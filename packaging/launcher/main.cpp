// Perfect Dark XBLA PC Recomp - launcher entry point.
//
//   Perfect Dark.exe                  start the game; shows setup first when the
//                                     game data has not been imported (or a
//                                     needed file is missing)
//   Perfect Dark.exe --setup          open the setup window
//
// For automated tests (no window):
//   --setup --unattended [--package <file or folder>] [--extras fullscreen,shortcut,cheats,story,multiplayer,autoaim]
//           [--language en|fr|de|it|es] [--shortcut-folder <dir>] [--saves-folder <dir>]
//           [--n64-rom <file>] [--texture-pack <.zip or folder>]
//   (--saves-folder: saves and settings in that folder instead of resources\userdata)
//   (--n64-rom / --texture-pack, experimental: the player's own N64 Perfect Dark
//   ROM for N64 textures, a texture pack; both switched on. On an installed copy
//   without --package only these are done.)
//   Exit code 0 imported, 1 failed, 2 several packages found (pass --package), 3 none found.
//   --package=<path> and --game=<path> (or --game <path>) are the same as --package <path>.
//   Unattended, the launcher also writes to its standard output when it has one
//   (RecompLauncher's setup step, HANDOVER 4dy): "progress <0..1> <text>" lines
//   as the import goes, then one plain line saying how it ended. Without a
//   package, a copy whose import is already complete counts as set up (exit 0).
//
// Started by RecompLauncher (RECOMPLAUNCHER=1), --update refuses: the
// launcher installs every release itself.
//
// Any other arguments are passed on to the game.
//
// A GUI-subsystem program, so starting it never flashes a console.
#include "launcher.h"

#include "../../src/pd_assets_import.h"

#include <objbase.h>
#include <shellapi.h>

#define PD_WIDEN2(x) L##x
#define PD_WIDEN(x) PD_WIDEN2(x)
#define PD_STRINGIZE2(x) #x
#define PD_STRINGIZE(x) PD_STRINGIZE2(x)

namespace pd {
const wchar_t* const kVersion = PD_WIDEN(PD_STRINGIZE(PD_LAUNCHER_VERSION));
}

namespace {

using namespace pd;

bool StartedByRecompLauncher() {
  wchar_t value[8] = {};
  const DWORD n = GetEnvironmentVariableW(L"RECOMPLAUNCHER", value, 8);
  return n > 0 && n < 8 && value[0] != L'\0' && wcscmp(value, L"0") != 0;
}

// One UTF-8 line to standard output, when the program that started us gave us
// one (a GUI-subsystem program has none otherwise, and then this does nothing).
void Say(const std::wstring& line) {
  HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
  if (out == nullptr || out == INVALID_HANDLE_VALUE) return;
  const std::string text = Narrow(line) + "\n";
  DWORD written = 0;
  WriteFile(out, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
}

// "CHECKING YOUR PACKAGE" -> "Checking your package".
std::wstring Sentence(const std::wstring& phase) {
  std::wstring s = phase;
  for (size_t i = 1; i < s.size(); ++i) s[i] = static_cast<wchar_t>(towlower(s[i]));
  return s;
}

int RunUnattended(Paths& p, const SetupOptions& options, const std::wstring& extras,
                  const std::wstring& language, const fs::path& saves_folder) {
  Log(L"Unattended setup");
  std::vector<Source> found;
  std::wstring why;
  Say(L"progress 0 Looking for your Perfect Dark package");
  if (!options.package.empty()) {
    found = SourcesIn(options.package, &why);
  } else {
    found = DetectSources(p);
    why = L"no package found";
  }
  if (found.empty() && options.package.empty()) {
    // Nothing given and nothing found: a copy that is already imported is set
    // up (RecompLauncher runs this step again without the package once the
    // player's copy is gone, HANDOVER 4dy).
    std::wstring missing;
    if (IsInstalled(p, &missing)) {
      Log(L"Unattended: no package, the game data is already imported");
      Say(L"progress 1 Ready to play");
      Say(L"Perfect Dark is already set up.");
      return 0;
    }
  }
  if (found.size() != 1) {
    Log(L"Unattended: " + (found.empty() ? why : std::to_wstring(found.size()) + L" candidates, pass --package"));
    if (!why.empty() && why.back() != L'.') why += L".";
    Say(found.empty() ? L"No Perfect Dark package found: " + why
                      : std::to_wstring(found.size()) + L" Perfect Dark packages found; choose one.");
    return found.empty() ? 3 : 2;
  }
  std::atomic<bool> cancel{false};
  const fs::path saves_from = found[0].kind == SourceKind::PreviousInstall ? found[0].path : FindPreviousInstall(p);
  int last_percent = -1;
  std::wstring last_phase;
  const Report report = [&](int percent, const std::wstring& phase, const std::wstring&) {
    if (percent == last_percent && phase == last_phase) return;
    last_percent = percent;
    last_phase = phase;
    wchar_t fraction[16];
    swprintf(fraction, 16, L"%.2f", percent / 100.0);
    Say(std::wstring(L"progress ") + fraction + L" " + Sentence(phase));
  };
  ImportResult result = Import(p, found[0], saves_from, cancel, report);
  if (!result.ok) {
    Say(result.message.empty() ? L"The import failed (see resources\\runtime\\logs\\setup.log)." : result.message);
    return 1;
  }
  Extras want;
  want.fullscreen = extras.find(L"fullscreen") != std::wstring::npos;
  want.shortcut = extras.find(L"shortcut") != std::wstring::npos;
  want.cheats = extras.find(L"cheats") != std::wstring::npos;
  want.story = extras.find(L"story") != std::wstring::npos;
  want.multiplayer = extras.find(L"multiplayer") != std::wstring::npos;
  want.autoaim = extras.find(L"autoaim") != std::wstring::npos;
  for (const LanguageChoice& l : kLanguages) {
    if (language == l.code) want.language = l.id;
  }
  // As on a first setup: unticked extras change nothing; never replace a shortcut that is not ours.
  const std::wstring note = ApplyExtras(p, want, Extras{}, options.shortcut_folder, nullptr);
  if (!note.empty()) Log(L"Unattended: " + note);
  if (!saves_folder.empty()) {
    std::wstring message;
    // On success SetUserDataLocation logs the folder itself.
    if (!SetUserDataLocation(p, saves_folder, &message)) {
      Log(L"Unattended: " + message);
      Say(message);
      return 1;
    }
  }
  Say(L"Perfect Dark is set up: the game data is imported from " + Describe(found[0]) + L".");
  return 0;
}

// Experimental extras (Settings > Graphics > Experimental in the game): the
// player's N64 ROM into resources\n64 (the look left as it is: Texture Pack 1 / 2
// stay the player's choice, HANDOVER 4dn); a texture pack into
// resources\texture-packs and put in Texture Pack 1, shown. Same code as the game's
// Import rows.
bool ImportExperimental(const Paths& p, const fs::path& rom, const fs::path& pack) {
  bool ok = true;
  if (!rom.empty()) {
    std::string version, message;
    const bool done = pd::assets::ImportN64Rom(rom, p.resources / L"n64", &version, &message);
    Log(L"N64 ROM " + rom.wstring() + L": " + Widen(message));
    ok = ok && done;
  }
  if (!pack.empty()) {
    std::string name, message;
    int pictures = 0;
    fs::path src = pack;
    std::error_code ec;
    if (!fs::is_directory(src, ec) && pd::assets::IsIdPicture(src)) src = pd::assets::PackFolderOf(src);
    const bool done = pd::assets::ImportTexturePack(src, p.resources / L"texture-packs", &name, &pictures, &message);
    Log(L"Texture pack " + pack.wstring() + L": " + Widen(message));
    if (done) {
      EnsureSettings(p);
      WriteConfig(p, "pd_texture_pack", "\"" + name + "\"");
      WriteConfig(p, "pd_texture_slot1", "\"" + name + "\"");
      WriteConfig(p, "pd_texture_slot_active", "1");
    }
    ok = ok && done;
  }
  return ok;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
  int argc = 0;
  LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  bool setup = false, unattended = false, update = false;
  std::wstring extras, language;
  fs::path saves_folder, n64_rom, texture_pack;
  SetupOptions options;
  for (int i = 1; i < argc; ++i) {
    const std::wstring arg = argv[i];
    if (arg == L"--setup") {
      setup = true;
    } else if (arg == L"--update") {
      update = true;
    } else if (arg == L"--unattended") {
      unattended = true;
    } else if ((arg == L"--package" || arg == L"--game") && i + 1 < argc) {
      options.package = argv[++i];
    } else if (arg.rfind(L"--package=", 0) == 0 || arg.rfind(L"--game=", 0) == 0) {
      options.package = arg.substr(arg.find(L'=') + 1);
    } else if (arg == L"--extras" && i + 1 < argc) {
      extras = argv[++i];
    } else if (arg == L"--language" && i + 1 < argc) {
      language = argv[++i];
    } else if (arg == L"--saves-folder" && i + 1 < argc) {
      saves_folder = argv[++i];
    } else if (arg == L"--shortcut-folder" && i + 1 < argc) {
      options.shortcut_folder = argv[++i];
    } else if (arg == L"--n64-rom" && i + 1 < argc) {
      n64_rom = argv[++i];
    } else if (arg == L"--texture-pack" && i + 1 < argc) {
      texture_pack = argv[++i];
    } else {
      options.game_args += (options.game_args.empty() ? L"" : L" ") + Quote(arg);
    }
  }
  if (argv) LocalFree(argv);
  // Holding Shift while opening Perfect Dark.exe opens the setup window, the
  // same as --setup: the easy way back to it once the game is installed.
  if ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0) setup = true;

  Paths p = MakePaths();
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

  // The normal case: everything is in place, so start the game at once. A
  // copy left over from an import that was cut off while swapping folders is
  // put back, or cleared away, first (a cheap check: one folder lookup).
  std::wstring missing;
  RecoverInterruptedSwap(p);
  RecoverInterruptedUpdate(p);
  // --update (Help & Options > Check for Updates in the game, once the player
  // chose Update): the latest release replaces the program files.
  if (update && StartedByRecompLauncher()) {
    // RecompLauncher installs every release itself; two updaters on one
    // folder would fight (HANDOVER 4dy).
    LogTo(p.logs);
    Log(L"--update refused: started by RecompLauncher, which installs new releases itself");
    MessageBoxW(nullptr, L"This copy of Perfect Dark is managed by RecompLauncher, which installs new releases itself.\n\n"
                         L"Update the game from RecompLauncher.",
                L"Perfect Dark", MB_OK | MB_ICONINFORMATION);
    CoUninitialize();
    return 1;
  }
  if (update) {
    HANDLE update_mutex = CreateMutexW(nullptr, TRUE, L"Local\\PerfectDarkUpdate");
    if (update_mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
      CloseHandle(update_mutex);
      CoUninitialize();
      return 0;
    }
    LogTo(p.logs);
    const int code = RunUpdateWindow(instance, p);
    if (update_mutex) {
      ReleaseMutex(update_mutex);
      CloseHandle(update_mutex);
    }
    CoUninitialize();
    return code;
  }
  const bool installed = IsInstalled(p, &missing);
  if (installed && !setup && options.package.empty()) {
    // A saves folder chosen in setup that is gone (a drive not connected):
    // never start the game with empty saves in its place.
    if (p.custom_userdata && GetFileAttributesW(p.userdata.c_str()) == INVALID_FILE_ATTRIBUTES) {
      LogTo(p.logs);
      Log(L"The saves folder is missing: " + p.userdata.wstring());
      const std::wstring text = L"Perfect Dark can't find your saves and settings folder:\n\n" + p.userdata.wstring() +
                                L"\n\nConnect the drive it is on and try again, or press OK to open setup "
                                L"and choose another folder.";
      if (MessageBoxW(nullptr, text.c_str(), L"Perfect Dark", MB_OKCANCEL | MB_ICONWARNING) != IDOK) {
        CoUninitialize();
        return 1;
      }
      setup = true;
    }
  }
  if (installed && !setup && options.package.empty()) {
    if (GetFileAttributesW(p.config.c_str()) == INVALID_FILE_ATTRIBUTES) {
      LogTo(p.logs);
      EnsureSettings(p);
    }
    RepairShortcut(p, options.shortcut_folder);
    std::wstring error;
    int code = 0;
    if (!LaunchGame(p, options.game_args, &error)) {
      LogTo(p.logs);
      Log(L"FAILED to start the game: " + error);
      MessageBoxW(nullptr, error.c_str(), L"Perfect Dark", MB_OK | MB_ICONERROR);
      code = 1;
    }
    CoUninitialize();
    return code;
  }

  // Setup. One window per folder: a second launch brings the first to the front.
  std::wstring mutex_name = L"Local\\PerfectDarkSetup-";
  for (wchar_t c : p.root.wstring()) mutex_name += (c == L'\\' || c == L':') ? L'_' : static_cast<wchar_t>(towlower(c));
  if (mutex_name.size() > 250) mutex_name.resize(250);
  HANDLE mutex = CreateMutexW(nullptr, TRUE, mutex_name.c_str());
  if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
    if (unattended) {
      // Never report success for an import that did not run.
      LogTo(p.logs);
      Log(L"Unattended: setup is already open for this folder");
      Say(L"Perfect Dark's setup is already open for this folder. Close it and try again.");
      CloseHandle(mutex);
      CoUninitialize();
      return 1;
    }
    if (HWND other = FindWindowW(L"PerfectDarkSetup", nullptr)) {
      ShowWindow(other, SW_RESTORE);
      SetForegroundWindow(other);
    }
    CloseHandle(mutex);
    CoUninitialize();
    return 0;
  }

  LogTo(p.logs);
  options.forced = installed;
  options.reason = installed ? L"--setup" : L"missing " + missing;
  int code = 0;
  const bool experimental = !n64_rom.empty() || !texture_pack.empty();
  if (unattended && experimental && installed && options.package.empty()) {
    code = ImportExperimental(p, n64_rom, texture_pack) ? 0 : 1;
  } else {
    code = unattended ? RunUnattended(p, options, extras, language, saves_folder) : RunSetupWindow(instance, p, options);
    if (unattended && code == 0 && experimental && !ImportExperimental(p, n64_rom, texture_pack)) code = 1;
  }
  if (mutex) {
    ReleaseMutex(mutex);
    CloseHandle(mutex);
  }
  CoUninitialize();
  return code;
}
