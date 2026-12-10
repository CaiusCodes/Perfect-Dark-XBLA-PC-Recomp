// Perfect Dark XBLA PC Recomp - launcher: paths, install state, package
// detection and import, settings and extras. No window code here (setup_window.cpp).
#include "launcher.h"

#include <bcrypt.h>
#include <shlobj.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <memory>
#include <set>

#include "resource.h"
#include "stfs.h"

namespace pd {

const char* const kMarkerName = ".pd-import-ok";

namespace {

// The port is a static recompilation of one specific build of the game
// program: its code is compiled into the game exe and the package supplies
// the data that build expects. Only a package carrying that build works.
// It was sold in two packages: the 2010 release (4287CC74..., version 1.3)
// and a re-release signed for the late-2010 dashboard (8292DB97..., version
// 1.4). Their default.xex files differ only in the header (version, media ID,
// required system version, signature); the game code is byte-identical.
constexpr uint32_t kTitleId = 0x584109C2;
constexpr uint32_t kContentType = 0x000D0000;  // Xbox LIVE Arcade title
struct KnownXex {
  const char* sha256;
  const wchar_t* name;
};
constexpr KnownXex kKnownXex[] = {
    {"530FEFF718B6C1649B7D1E4AD2FD342E9037DB058361EBBB0A2109F1CFBDB6EB", L"the 2010 release, version 1.3"},
    {"77F8F2C5FAB157FBF46BF0081524715C19A385ECCB19E3C717A04F5EF30DBCBB", L"the re-release, version 1.4"},
};
const wchar_t* const kRequiredGameFiles[] = {L"default.xex", L"ArcadeInfo.xml", L"DataFiles\\PackedSegFile"};
const wchar_t* const kRuntimeFiles[] = {L"Perfect Dark.exe",  L"rexruntime.dll",    L"rexgpu-xenos.dll",
                                        L"msvcp140.dll",      L"msvcp140_atomic_wait.dll",
                                        L"vcruntime140.dll",  L"vcruntime140_1.dll",
                                        L"dxcompiler.dll",    L"dxil.dll"};  // DXC: Plume's shaders
const wchar_t* const kGameExeName = L"Perfect Dark.exe";
const wchar_t* const kShortcutName = L"Perfect Dark.lnk";
const wchar_t* const kShortcutDescription = L"Perfect Dark (XBLA PC port)";

// Folder searches stay small: a few levels below the starting folder and a
// bounded number of entries, so a dropped drive root cannot stall setup.
constexpr int kSearchDepth = 6;
constexpr int kSearchEntryLimit = 20000;
constexpr int kHeaderCheckLimit = 400;

fs::path g_log_dir;

bool FileExists(const fs::path& path) {
  const DWORD attributes = GetFileAttributesW(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirExists(const fs::path& path) {
  const DWORD attributes = GetFileAttributesW(path.c_str());
  return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

uint64_t FileSize(const fs::path& path) {
  WIN32_FILE_ATTRIBUTE_DATA data = {};
  if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return 0;
  return (uint64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
}

uint32_t BE32(const uint8_t* p) {
  return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

// --------------------------------------------------------------- SHA-256 --
class Sha256 {
 public:
  Sha256() {
    if (BCryptOpenAlgorithmProvider(&algorithm_, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0)
      BCryptCreateHash(algorithm_, &hash_, nullptr, 0, nullptr, 0, 0);
  }
  ~Sha256() {
    if (hash_) BCryptDestroyHash(hash_);
    if (algorithm_) BCryptCloseAlgorithmProvider(algorithm_, 0);
  }
  void Add(const uint8_t* data, size_t size) {
    if (hash_) BCryptHashData(hash_, const_cast<PUCHAR>(data), static_cast<ULONG>(size), 0);
  }
  std::string Hex() {
    uint8_t digest[32] = {};
    if (!hash_ || BCryptFinishHash(hash_, digest, sizeof(digest), 0) != 0) return {};
    char text[65] = {};
    for (int i = 0; i < 32; ++i) snprintf(text + i * 2, 3, "%02X", digest[i]);
    return text;
  }

 private:
  BCRYPT_ALG_HANDLE algorithm_ = nullptr;
  BCRYPT_HASH_HANDLE hash_ = nullptr;
};

// The first bytes of the file go to *head (up to its size), for DescribeXex.
std::string HashFile(const fs::path& path, std::vector<uint8_t>* head = nullptr) {
  HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                            FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (file == INVALID_HANDLE_VALUE) return {};
  Sha256 sha;
  std::vector<uint8_t> buffer(1 << 20);
  DWORD got = 0;
  bool first = true;
  while (ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &got, nullptr) && got > 0) {
    if (head && first) head->assign(buffer.begin(), buffer.begin() + std::min<size_t>(got, head->size()));
    first = false;
    sha.Add(buffer.data(), got);
  }
  CloseHandle(file);
  return sha.Hex();
}

const KnownXex* FindKnownXex(const std::string& sha256) {
  for (const KnownXex& known : kKnownXex) {
    if (sha256 == known.sha256) return &known;
  }
  return nullptr;
}

// "version 0.0.1.4, media ID 3077A693", read from the start of a default.xex
// (its header is not encrypted), so a log shows which build a refused package holds.
std::wstring DescribeXex(const std::vector<uint8_t>& head) {
  if (head.size() < 0x18 || memcmp(head.data(), "XEX2", 4) != 0) return L"not an Xbox 360 program";
  const uint32_t count = BE32(head.data() + 0x14);
  for (uint32_t i = 0; i < count && 0x18 + (i + 1) * 8 <= head.size(); ++i) {
    const uint8_t* entry = head.data() + 0x18 + i * 8;
    if (BE32(entry) != 0x00040006) continue;  // execution info
    const uint32_t at = BE32(entry + 4);
    if (at + 8 > head.size()) break;
    const uint32_t media = BE32(head.data() + at);
    const uint32_t version = BE32(head.data() + at + 4);
    wchar_t text[80];
    swprintf(text, 80, L"version %u.%u.%u.%u, media ID %08X", version >> 28, (version >> 24) & 0xF,
             (version >> 8) & 0xFFFF, version & 0xFF, media);
    return text;
  }
  return L"no version information";
}

std::wstring XexLogLine(const std::string& sha256, const std::vector<uint8_t>& head) {
  const KnownXex* known = FindKnownXex(sha256);
  return L"SHA-256 " + Widen(sha256) + L" (" + DescribeXex(head) + L"): " +
         (known ? std::wstring(known->name) : std::wstring(L"not a build this port supports"));
}

// ------------------------------------------------------- embedded files --
std::string LoadText(int id) {
  HRSRC found = FindResourceW(nullptr, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));  // RT_RCDATA
  if (!found) return {};
  HGLOBAL loaded = LoadResource(nullptr, found);
  const char* data = loaded ? static_cast<const char*>(LockResource(loaded)) : nullptr;
  return data ? std::string(data, SizeofResource(nullptr, found)) : std::string();
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  size_t start = 0;
  while (start < text.size()) {
    size_t end = text.find('\n', start);
    if (end == std::string::npos) end = text.size();
    std::string line = text.substr(start, end - start);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    lines.push_back(line);
    start = end + 1;
  }
  return lines;
}

bool ReadAll(const fs::path& path, std::string* out) {
  HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                            OPEN_EXISTING, 0, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  const uint64_t size = FileSize(path);
  out->resize(static_cast<size_t>(size));
  DWORD got = 0;
  const bool ok = size == 0 || (ReadFile(file, out->data(), static_cast<DWORD>(size), &got, nullptr) && got == size);
  CloseHandle(file);
  return ok;
}

// Written to a temporary file first, then moved over the target, so a
// failure never leaves a half-written file behind.
bool WriteAll(const fs::path& path, const std::string& data) {
  const fs::path temp = path.wstring() + L".tmp";
  HANDLE file = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  const bool ok = data.empty() ||
                  (WriteFile(file, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
                   written == data.size());
  CloseHandle(file);
  if (!ok || !MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    DeleteFileW(temp.c_str());
    return false;
  }
  return true;
}

// --------------------------------------------------------- folder search --
struct Search {
  int entries = 0;
  int headers = 0;
};

void FindPackages(const fs::path& folder, int depth, Search& search, std::vector<Source>& out) {
  if (depth > kSearchDepth) return;
  std::error_code ec;
  fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec);
  std::vector<fs::path> subfolders;
  for (; !ec && it != fs::directory_iterator(); it.increment(ec)) {
    if (++search.entries > kSearchEntryLimit) return;
    const fs::directory_entry& entry = *it;
    std::error_code type_ec;
    if (entry.is_symlink(type_ec)) continue;  // never follow links out of the folder
    if (entry.is_directory(type_ec)) {
      subfolders.push_back(entry.path());
    } else if (entry.is_regular_file(type_ec) && search.headers < kHeaderCheckLimit) {
      const uint64_t size = entry.file_size(type_ec);
      if (size < 0xC000) continue;
      ++search.headers;
      std::wstring why;
      uint64_t bytes = 0;
      if (CheckPackageHeader(entry.path(), &why, &bytes)) out.push_back({SourceKind::Package, entry.path(), bytes});
    }
  }
  for (const fs::path& sub : subfolders) FindPackages(sub, depth + 1, search, out);
}

void AddUnique(std::vector<Source>& list, const Source& source) {
  for (const Source& s : list) {
    if (s.kind == source.kind && SameFile(s.path, source.path)) return;
  }
  list.push_back(source);
}

uint64_t FolderBytes(const fs::path& folder) {
  uint64_t total = 0;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end;
       !ec && it != end; it.increment(ec)) {
    std::error_code type_ec;
    if (it->is_regular_file(type_ec)) total += it->file_size(type_ec);
  }
  return total;
}

// ------------------------------------------------------------------ copy --
// Copies one file in 1 MB pieces so a cancel is noticed quickly.
bool CopyOne(const fs::path& from, const fs::path& to, const std::atomic<bool>* cancel,
             const std::function<void(uint64_t)>& progress) {
  HANDLE in = CreateFileW(from.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                          FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (in == INVALID_HANDLE_VALUE) return false;
  HANDLE out = CreateFileW(to.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (out == INVALID_HANDLE_VALUE) {
    CloseHandle(in);
    return false;
  }
  std::vector<uint8_t> buffer(1 << 20);
  bool ok = true;
  DWORD got = 0;
  while (ok && ReadFile(in, buffer.data(), static_cast<DWORD>(buffer.size()), &got, nullptr) && got > 0) {
    DWORD written = 0;
    ok = WriteFile(out, buffer.data(), got, &written, nullptr) && written == got;
    if (progress) progress(got);
    if (cancel && cancel->load()) ok = false;
  }
  CloseHandle(in);
  CloseHandle(out);
  if (!ok) DeleteFileW(to.c_str());
  return ok;
}

// A previous install's saves and settings, copied into this install's saves
// folder only when it has none yet (cache folders are left behind).
std::wstring MigrateUserData(const Paths& p, const fs::path& from) {
  std::error_code ec;
  fs::create_directories(p.userdata, ec);
  bool have_saves = false;
  for (fs::directory_iterator it(p.userdata, ec), end; !ec && it != end; it.increment(ec)) {
    if (_wcsicmp(it->path().filename().c_str(), L"cache") != 0 &&
        _wcsicmp(it->path().filename().c_str(), L"perfect_dark.toml") != 0)
      have_saves = true;
  }
  int copied = 0;
  const fs::path saves = UserDataIn(from);  // that install's chosen saves folder, if it had one
  if (!have_saves && !SameFile(saves, p.userdata) && DirExists(saves)) {
    for (fs::recursive_directory_iterator it(saves, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
      const fs::path relative = it->path().lexically_relative(saves);
      if (!relative.empty() && _wcsicmp(relative.begin()->c_str(), L"cache") == 0) {
        if (it->is_directory()) it.disable_recursion_pending();
        continue;
      }
      const fs::path target = p.userdata / relative;
      std::error_code item_ec;
      if (it->is_directory(item_ec)) {
        fs::create_directories(target, item_ec);
      } else if (it->is_regular_file(item_ec) && !FileExists(target)) {
        fs::create_directories(target.parent_path(), item_ec);
        if (CopyOne(it->path(), target, nullptr, nullptr)) ++copied;
      }
    }
  }
  bool settings = false;
  if (!FileExists(p.config)) {
    // An older release kept perfect_dark.toml beside the game, in its Game folder.
    for (const fs::path& old : {from / L"perfect_dark.toml", saves / L"perfect_dark.toml"}) {
      if (FileExists(old) && CopyOne(old, p.config, nullptr, nullptr)) {
        settings = true;
        break;
      }
    }
  }
  Log(L"Carried over from " + from.wstring() + L": " + std::to_wstring(copied) + L" save files" +
      (settings ? L" and perfect_dark.toml" : L""));
  if (copied == 0 && !settings) return L"";
  if (copied > 0 && settings) return L"Your saves and settings were carried over from your previous install.";
  return copied > 0 ? L"Your saves were carried over from your previous install."
                    : L"Your settings were carried over from your previous install.";
}

std::wstring Stats(int files, int total_files, uint64_t done, uint64_t total) {
  return std::to_wstring(files) + L" of " + std::to_wstring(total_files) + L" files  ·  " +
         FormatMB(done) + L" of " + FormatMB(total);
}

}  // namespace

// ================================================================ paths ==
namespace {
// The folder named in <resources>\userdata-location.txt; empty when there is none.
fs::path ReadUserDataPointer(const fs::path& resources) {
  HANDLE file = CreateFileW((resources / L"userdata-location.txt").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                            OPEN_EXISTING, 0, nullptr);
  if (file == INVALID_HANDLE_VALUE) return {};
  char buffer[4096] = {};
  DWORD got = 0;
  ReadFile(file, buffer, sizeof(buffer) - 1, &got, nullptr);
  CloseHandle(file);
  std::string line(buffer, got);
  if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xEF) line.erase(0, 3);  // BOM
  const size_t end = line.find_first_of("\r\n");
  if (end != std::string::npos) line.resize(end);
  while (!line.empty() && line.back() == ' ') line.pop_back();
  return line.empty() ? fs::path() : fs::path(Widen(line));
}

bool IsInside(const fs::path& path, const fs::path& folder) {
  std::error_code ec;
  const std::wstring a = fs::weakly_canonical(path, ec).wstring() + L"\\";
  const std::wstring b = fs::weakly_canonical(folder, ec).wstring() + L"\\";
  return a.size() >= b.size() && _wcsnicmp(a.c_str(), b.c_str(), b.size()) == 0;
}
}  // namespace

fs::path UserDataIn(const fs::path& resources) {
  const fs::path custom = ReadUserDataPointer(resources);
  return custom.empty() ? resources / L"userdata" : custom;
}

bool SetUserDataLocation(Paths& p, const fs::path& folder, std::wstring* message) {
  const fs::path target = folder.empty() ? p.resources / L"userdata" : fs::path(folder).make_preferred();
  if (!folder.empty()) {
    if (!target.is_absolute()) return *message = L"Choose a full folder path for your saves.", false;
    if (IsInside(target, p.runtime) || IsInside(target, p.assets) || IsInside(p.resources, target) ||
        IsInside(target, p.resources / L".update") || IsInside(target, p.staging) || IsInside(target, p.previous))
      return *message = L"That folder holds the game itself. Choose a folder of its own for your saves.", false;
  }
  std::error_code ec;
  fs::create_directories(target, ec);
  const fs::path probe = target / L".perfect-dark-write-test";
  HANDLE file = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return *message = L"Perfect Dark can't write to " + target.wstring() + L". Choose a folder you can save files in.",
           false;
  CloseHandle(file);
  DeleteFileW(probe.c_str());

  // Copy what is there now (not the caches, which rebuild themselves).
  int copied = 0;
  if (!SameFile(target, p.userdata) && DirExists(p.userdata)) {
    for (fs::recursive_directory_iterator it(p.userdata, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end; it.increment(ec)) {
      const fs::path relative = it->path().lexically_relative(p.userdata);
      if (!relative.empty() && _wcsicmp(relative.begin()->c_str(), L"cache") == 0) {
        if (it->is_directory()) it.disable_recursion_pending();
        continue;
      }
      const fs::path to = target / relative;
      std::error_code item_ec;
      if (it->is_directory(item_ec)) {
        fs::create_directories(to, item_ec);
      } else if (it->is_regular_file(item_ec)) {
        // A file the new folder already has is replaced only by a newer one
        // (going back to a folder used before must not bring back old saves),
        // through a temporary copy so a failed copy never costs the old file.
        if (FileExists(to)) {
          std::error_code time_ec;
          const auto mine = fs::last_write_time(it->path(), time_ec);
          const auto theirs = fs::last_write_time(to, time_ec);
          if (time_ec || mine <= theirs) continue;
          fs::path part = to;
          part += L".copying";
          if (CopyOne(it->path(), part, nullptr, nullptr) &&
              MoveFileExW(part.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            ++copied;
          else
            DeleteFileW(part.c_str());
          continue;
        }
        fs::create_directories(to.parent_path(), item_ec);
        if (CopyOne(it->path(), to, nullptr, nullptr)) ++copied;
      }
    }
  }
  if (folder.empty()) {
    DeleteFileW(p.userdata_pointer.c_str());
  } else {
    const std::string line = Narrow(target.wstring()) + "\r\n";
    HANDLE out = CreateFileW(p.userdata_pointer.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD written = 0;
    const bool ok = out != INVALID_HANDLE_VALUE &&
                    WriteFile(out, line.data(), DWORD(line.size()), &written, nullptr) && written == line.size();
    if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
    if (!ok) return *message = L"Could not record the saves folder in resources (is the folder read-only?).", false;
  }
  const fs::path from = p.userdata;
  p.userdata = target;
  p.custom_userdata = !folder.empty();
  p.config = p.userdata / L"perfect_dark.toml";
  Log(L"Saves and settings folder: " + target.wstring() + L" (" + std::to_wstring(copied) + L" files copied from " +
      from.wstring() + L")");
  *message = copied ? L"Your saves and settings were copied to:\n\n" + target.wstring() +
                          L"\n\nThe copy they came from was left as it was:\n\n" + from.wstring()
                    : L"Saves and settings will be kept in:\n\n" + target.wstring();
  return true;
}

Paths MakePaths() {
  std::vector<wchar_t> buffer(32768);
  const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
  Paths p;
  p.launcher = fs::path(std::wstring(buffer.data(), length));
  p.root = p.launcher.parent_path();
  p.resources = p.root / L"resources";
  p.runtime = p.resources / L"runtime";
  p.game_exe = p.runtime / kGameExeName;
  p.assets = p.resources / L"assets";
  p.userdata_pointer = p.resources / L"userdata-location.txt";
  p.userdata = UserDataIn(p.resources);
  p.custom_userdata = !ReadUserDataPointer(p.resources).empty();
  p.config = p.userdata / L"perfect_dark.toml";
  p.logs = p.runtime / L"logs";
  p.staging = p.resources / L".import";
  p.previous = p.resources / L".assets-previous";
  return p;
}

// ================================================================== log ==
void LogTo(const fs::path& logs_dir) { g_log_dir = logs_dir; }

void Log(const std::wstring& line) {
  if (g_log_dir.empty()) return;
  std::error_code ec;
  fs::create_directories(g_log_dir, ec);
  const fs::path file = g_log_dir / L"setup.log";
  if (FileSize(file) > (1u << 20)) MoveFileExW(file.c_str(), (g_log_dir / L"setup.old.log").c_str(), MOVEFILE_REPLACE_EXISTING);
  SYSTEMTIME now;
  GetLocalTime(&now);
  char stamp[64];
  snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d %02d:%02d:%02d  ", now.wYear, now.wMonth, now.wDay, now.wHour,
           now.wMinute, now.wSecond);
  const std::string text = stamp + Narrow(line) + "\r\n";
  HANDLE handle = CreateFileW(file.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return;
  DWORD written = 0;
  WriteFile(handle, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
  CloseHandle(handle);
}

// ================================================================ state ==
bool IsInstalled(const Paths& p, std::wstring* missing) {
  for (const wchar_t* name : kRuntimeFiles) {
    if (!FileExists(p.runtime / name)) {
      *missing = L"resources\\runtime\\" + std::wstring(name);
      return false;
    }
  }
  if (!FileExists(p.assets / kMarkerName)) {
    *missing = L"resources\\assets (no finished import)";
    return false;
  }
  for (const wchar_t* name : kRequiredGameFiles) {
    if (!FileExists(p.assets / name)) {
      *missing = L"resources\\assets\\" + std::wstring(name);
      return false;
    }
  }
  return true;
}

void RecoverInterruptedSwap(const Paths& p) {
  if (!DirExists(p.previous)) return;
  if (g_log_dir.empty()) g_log_dir = p.logs;  // there is something to report
  if (!FileExists(p.assets / kMarkerName) && FileExists(p.previous / kMarkerName)) {
    std::error_code ec;
    if (DirExists(p.assets)) fs::remove_all(p.assets, ec);
    if (MoveFileExW(p.previous.c_str(), p.assets.c_str(), 0)) Log(L"Restored resources\\assets from an interrupted import.");
    return;
  }
  if (FileExists(p.assets / kMarkerName)) {
    std::error_code ec;
    fs::remove_all(p.previous, ec);
    Log(L"Removed the old game data left over from an interrupted import.");
  }
}

bool GameRunning(const Paths& p) {
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return false;
  PROCESSENTRY32W entry = {sizeof(entry)};
  bool running = false;
  for (BOOL more = Process32FirstW(snapshot, &entry); more && !running; more = Process32NextW(snapshot, &entry)) {
    if (_wcsicmp(entry.szExeFile, kGameExeName) != 0) continue;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, entry.th32ProcessID);
    if (!process) continue;
    wchar_t image[32768];
    DWORD size = 32768;
    if (QueryFullProcessImageNameW(process, 0, image, &size) && _wcsicmp(image, p.game_exe.c_str()) == 0)
      running = true;
    CloseHandle(process);
  }
  CloseHandle(snapshot);
  return running;
}

// ============================================================== sources ==
std::wstring Describe(const Source& s) {
  if (s.kind == SourceKind::PreviousInstall) return L"Previous install: " + s.path.wstring();
  if (s.kind == SourceKind::Extracted) return L"Extracted folder: " + s.path.wstring();
  return s.path.wstring();
}

fs::path SourceData(const Source& s) { return s.kind == SourceKind::Extracted ? s.path : s.path / L"assets"; }

bool CheckPackageHeader(const fs::path& file, std::wstring* why, uint64_t* bytes) {
  HANDLE handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
  if (handle == INVALID_HANDLE_VALUE) {
    *why = L"The selected file could not be opened.";
    return false;
  }
  uint8_t header[0x1000] = {};
  DWORD got = 0;
  LARGE_INTEGER size = {};
  const bool read = GetFileSizeEx(handle, &size) && ReadFile(handle, header, sizeof(header), &got, nullptr);
  CloseHandle(handle);
  *bytes = static_cast<uint64_t>(size.QuadPart);
  if (!read || got < sizeof(header) || size.QuadPart < 0xC000) {
    *why = L"This file is too small to be an Xbox 360 package.";
    return false;
  }
  if (memcmp(header, "LIVE", 4) != 0 && memcmp(header, "PIRS", 4) != 0 && memcmp(header, "CON ", 4) != 0) {
    *why = L"This is not an Xbox 360 package. Choose the Perfect Dark package file itself.";
    return false;
  }
  const uint32_t title = BE32(header + 0x360);
  if (title != kTitleId) {
    wchar_t text[160];
    swprintf(text, 160, L"This package is for a different game (title ID %08X). Perfect Dark is 584109C2.", title);
    *why = text;
    return false;
  }
  if (BE32(header + 0x344) != kContentType) {
    *why = L"This Perfect Dark package is not the game itself (it may be a title update, save or theme).";
    return false;
  }
  return true;
}

bool CheckPreviousInstall(const fs::path& folder, fs::path* game_dir, uint64_t* bytes) {
  // A previous release folder, its Game folder (every release up to 0.9.9.2
  // installed into one), or another copy of this release (its resources folder).
  for (const fs::path& dir : {folder, folder / L"Game", folder / L"resources"}) {
    if (!FileExists(dir / L"assets" / L"default.xex")) continue;
    bool complete = true;
    for (const wchar_t* name : kRequiredGameFiles) complete = complete && FileExists(dir / L"assets" / name);
    if (!complete) continue;
    *game_dir = dir;
    *bytes = 0;
    return true;
  }
  return false;
}

bool CheckExtracted(const fs::path& folder) {
  for (const wchar_t* name : kRequiredGameFiles) {
    if (!FileExists(folder / name)) return false;
  }
  return true;
}

// The files of an extracted package: what the package itself holds (DataFiles\ and
// AvatarAwards\ with everything in them, and the top-level .xex / .xml / .png / .bin
// files), never anything else in the folder - the player may have extracted into
// Downloads, the desktop or this release's own folder.
uint64_t ExtractedFiles(const fs::path& folder, std::vector<fs::path>* files) {
  uint64_t total = 0;
  std::error_code ec;
  auto add = [&](const fs::directory_entry& e) {
    std::error_code type_ec;
    if (!e.is_regular_file(type_ec) || e.path().filename() == kMarkerName) return;
    if (files) files->push_back(e.path());
    total += e.file_size(type_ec);
  };
  for (fs::directory_iterator it(folder, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
       it.increment(ec)) {
    std::error_code type_ec;
    if (it->is_symlink(type_ec)) continue;
    const std::wstring name = it->path().filename().wstring();
    if (it->is_directory(type_ec)) {
      if (_wcsicmp(name.c_str(), L"DataFiles") != 0 && _wcsicmp(name.c_str(), L"AvatarAwards") != 0) continue;
      std::error_code sub_ec;
      for (fs::recursive_directory_iterator sub(it->path(), fs::directory_options::skip_permission_denied, sub_ec), sub_end;
           !sub_ec && sub != sub_end; sub.increment(sub_ec))
        add(*sub);
    } else {
      // (AvatarAwards is a file in the package itself, a small package of its own; a folder of
      // that name, above, is how another extractor might give it.)
      const std::wstring ext = it->path().extension().wstring();
      if (_wcsicmp(ext.c_str(), L".xex") == 0 || _wcsicmp(ext.c_str(), L".xml") == 0 ||
          _wcsicmp(ext.c_str(), L".png") == 0 || _wcsicmp(ext.c_str(), L".bin") == 0 ||
          _wcsicmp(name.c_str(), L"AvatarAwards") == 0)
        add(*it);
    }
  }
  return total;
}

std::vector<Source> SourcesIn(const fs::path& chosen, std::wstring* why) {
  std::vector<Source> found;
  std::error_code ec;
  fs::path path = fs::absolute(chosen, ec);
  // The setup window's file picker shows files only: default.xex chosen inside an
  // extracted folder stands for that folder.
  if (FileExists(path) && _wcsicmp(path.filename().wstring().c_str(), L"default.xex") == 0 &&
      CheckExtracted(path.parent_path()))
    path = path.parent_path();
  if (FileExists(path)) {
    uint64_t bytes = 0;
    if (CheckPackageHeader(path, why, &bytes)) found.push_back({SourceKind::Package, path, bytes});
    return found;
  }
  if (!DirExists(path)) {
    *why = L"The selected file or folder could not be found.";
    return found;
  }
  fs::path game_dir;
  uint64_t bytes = 0;
  if (CheckPreviousInstall(path, &game_dir, &bytes)) {
    if (SameFile(game_dir, MakePaths().resources)) {
      *why = L"That is this copy's own game data. Choose your Xbox 360 package instead.";
      return found;
    }
    found.push_back({SourceKind::PreviousInstall, game_dir, FolderBytes(game_dir / L"assets")});
    return found;
  }
  // The package's files extracted by another tool: the folder itself, or one
  // folder inside it (an archive unpacked into a folder of its own). Checked
  // (every required file, then default.xex's SHA-256) when it is imported.
  std::vector<fs::path> extracted;
  if (CheckExtracted(path)) {
    extracted.push_back(path);
  } else {
    int checked = 0;
    for (fs::directory_iterator it(path, fs::directory_options::skip_permission_denied, ec), end;
         !ec && it != end && checked < 200; it.increment(ec), ++checked) {
      std::error_code type_ec;
      if (it->is_directory(type_ec) && !it->is_symlink(type_ec) && CheckExtracted(it->path()))
        extracted.push_back(it->path());
    }
  }
  for (const fs::path& dir : extracted) {
    if (SameFile(dir, MakePaths().assets)) {
      *why = L"That is this copy's own game data. Choose your Xbox 360 package instead.";
      continue;
    }
    found.push_back({SourceKind::Extracted, dir, ExtractedFiles(dir, nullptr)});
  }
  if (!found.empty() || !extracted.empty()) return found;
  Search search;
  std::vector<Source> packages;
  FindPackages(path, 0, search, packages);
  for (const Source& s : packages) AddUnique(found, s);
  if (found.empty()) *why = L"No Perfect Dark package or extracted game folder was found in that folder.";
  return found;
}

std::vector<Source> DetectSources(const Paths& p) {
  std::vector<Source> found;
  Search search;
  std::error_code ec;
  // The launcher's own folder: its files, then every folder beside the
  // launcher ("Game Package" and the like) a few levels deep.
  std::vector<fs::path> folders;
  for (fs::directory_iterator it(p.root, fs::directory_options::skip_permission_denied, ec), end; !ec && it != end;
       it.increment(ec)) {
    std::error_code type_ec;
    if (it->is_symlink(type_ec)) continue;
    const std::wstring name = it->path().filename().wstring();
    if (it->is_directory(type_ec)) {
      if (_wcsicmp(name.c_str(), L"resources") == 0 || _wcsicmp(name.c_str(), L"licenses") == 0) continue;
      if (_wcsicmp(name.c_str(), L"Game Package") == 0)
        folders.insert(folders.begin(), it->path());
      else
        folders.push_back(it->path());
    } else if (it->is_regular_file(type_ec) && it->file_size(type_ec) >= 0xC000) {
      std::wstring why;
      uint64_t bytes = 0;
      if (CheckPackageHeader(it->path(), &why, &bytes)) AddUnique(found, {SourceKind::Package, it->path(), bytes});
    }
  }
  for (const fs::path& folder : folders) {
    fs::path game_dir;
    uint64_t bytes = 0;
    if (CheckPreviousInstall(folder, &game_dir, &bytes)) {
      AddUnique(found, {SourceKind::PreviousInstall, game_dir, 0});
      continue;  // an install's own files are not searched for packages
    }
    if (CheckExtracted(folder)) {
      AddUnique(found, {SourceKind::Extracted, folder, ExtractedFiles(folder, nullptr)});
      continue;
    }
    std::vector<Source> packages;
    FindPackages(folder, 1, search, packages);
    for (const Source& s : packages) AddUnique(found, s);
  }
  // Previous releases in sibling folders (extracted next to this one).
  const fs::path previous = FindPreviousInstall(p);
  if (!previous.empty()) AddUnique(found, {SourceKind::PreviousInstall, previous, 0});
  for (Source& s : found) {
    if (s.kind == SourceKind::PreviousInstall && s.bytes == 0) s.bytes = FolderBytes(s.path / L"assets");
  }
  return found;
}

fs::path FindPreviousInstall(const Paths& p) {
  fs::path game_dir;
  uint64_t bytes = 0;
  // Releases up to 0.9.9.2 held Setup Perfect Dark.exe beside a Game folder.
  if (CheckPreviousInstall(p.root / L"Game", &game_dir, &bytes)) return game_dir;
  const fs::path parent = p.root.parent_path();
  if (parent.empty() || parent == p.root) return {};
  // This release extracted inside an old release folder (beside its Setup and Game).
  if (FileExists(parent / L"Setup Perfect Dark.exe") && CheckPreviousInstall(parent / L"Game", &game_dir, &bytes))
    return game_dir;
  std::error_code ec;
  int checked = 0;
  for (fs::directory_iterator it(parent, fs::directory_options::skip_permission_denied, ec), end;
       !ec && it != end && checked < 200; it.increment(ec), ++checked) {
    std::error_code type_ec;
    if (!it->is_directory(type_ec) || it->is_symlink(type_ec) || SameFile(it->path(), p.root)) continue;
    // Only release folders: an old one has Setup beside Game, a new one this launcher.
    const bool old_release = FileExists(it->path() / L"Setup Perfect Dark.exe");
    const bool new_release = FileExists(it->path() / kGameExeName);
    if (!old_release && !new_release) continue;
    for (const fs::path& dir : {it->path() / L"Game", it->path() / L"resources"}) {
      if (FileExists(dir / L"assets" / L"default.xex") && CheckPreviousInstall(dir, &game_dir, &bytes)) return game_dir;
    }
  }
  return {};
}

// =============================================================== import ==
ImportResult Import(const Paths& p, const Source& source, const fs::path& saves_from,
                    const std::atomic<bool>& cancel, const Report& report) {
  ImportResult result;
  auto step = [&](int percent, const wchar_t* phase, const std::wstring& detail) {
    if (report) report(percent, phase, detail);
  };
  auto fail = [&](const std::wstring& message) {
    result.message = message;
    Log(L"FAILED: " + message);
    return result;
  };
  Log(std::wstring(L"Import ") + kVersion + L" from " + Describe(source));

  for (const wchar_t* name : kRuntimeFiles) {
    if (!FileExists(p.runtime / name))
      return fail(L"This download is incomplete (resources\\runtime\\" + std::wstring(name) +
                  L" is missing). Extract the whole ZIP again.");
  }
  if (GameRunning(p)) return fail(L"Perfect Dark is running from this folder. Close the game, then try again.");
  RecoverInterruptedSwap(p);

  std::error_code ec;
  fs::remove_all(p.staging, ec);
  fs::create_directories(p.staging, ec);
  if (ec) return fail(L"Could not create resources\\.import. Make sure this folder is writable (not inside Program Files).");

  // Anything that stops before the swap leaves only the staging folder, removed here.
  struct Cleanup {
    const fs::path& staging;
    bool keep = false;
    ~Cleanup() {
      if (!keep) {
        std::error_code ignored;
        fs::remove_all(staging, ignored);
      }
    }
  } cleanup{p.staging};

  auto cancelled = [&]() {
    result.cancelled = true;
    result.message = L"Import cancelled. Nothing was changed.";
    Log(L"Cancelled.");
    return result;
  };

  // 1. Is this the build the port was compiled from? Checked before anything is unpacked.
  step(1, L"CHECKING YOUR PACKAGE", L"Checking the game build" + std::wstring(L"…"));
  std::unique_ptr<stfs::Package> package;
  uint64_t total = 0;
  int total_files = 0;
  std::vector<fs::path> previous_files;
  const fs::path previous_assets = SourceData(source);
  const wchar_t* const copy_name = source.kind == SourceKind::Extracted ? L"extracted folder" : L"previous install";
  std::string xex_hash;
  if (source.kind == SourceKind::Package) {
    std::wstring why;
    uint64_t bytes = 0;
    if (!CheckPackageHeader(source.path, &why, &bytes)) return fail(why);
    package = std::make_unique<stfs::Package>();
    if (!package->Open(source.path.wstring(), &why)) return fail(why);
    for (const wchar_t* name : kRequiredGameFiles) {
      if (!package->Find(name))
        return fail(L"This package does not contain " + std::wstring(name) + L". It may be damaged or incomplete.");
    }
    Sha256 sha;
    std::vector<uint8_t> head;
    auto sink = [&](const uint8_t* d, size_t n) {
      if (head.size() < 0x4000) head.insert(head.end(), d, d + std::min(n, 0x4000 - head.size()));
      sha.Add(d, n);
      return true;
    };
    if (!package->Read(*package->Find(L"default.xex"), sink, &why)) return fail(why);
    xex_hash = sha.Hex();
    Log(L"default.xex " + XexLogLine(xex_hash, head));
    if (!FindKnownXex(xex_hash))
      return fail(L"This package holds a build of the game program this port cannot use. Use the package named "
                  L"4287CC74… or 8292DB97… instead. Nothing was changed.");
    total = package->total_file_bytes();
    for (const stfs::Entry& e : package->entries()) total_files += e.directory ? 0 : 1;
  } else {
    for (const wchar_t* name : kRequiredGameFiles) {
      if (!FileExists(previous_assets / name))
        return fail(L"The " + std::wstring(copy_name) + L" is missing " + std::wstring(name) +
                    L". Choose your Xbox 360 package instead.");
    }
    std::vector<uint8_t> head(0x4000);
    xex_hash = HashFile(previous_assets / L"default.xex", &head);
    Log(std::wstring(copy_name) + L" default.xex " + XexLogLine(xex_hash, head));
    if (!FindKnownXex(xex_hash))
      return fail(L"The " + std::wstring(copy_name) +
                  L" holds a build of the game program this port cannot use (it needs the package named 4287CC74… "
                  L"or 8292DB97…). Choose your Xbox 360 package instead.");
    if (source.kind == SourceKind::Extracted) {
      total = ExtractedFiles(previous_assets, &previous_files);
    } else {
      for (fs::recursive_directory_iterator it(previous_assets, fs::directory_options::skip_permission_denied, ec), end;
           !ec && it != end; it.increment(ec)) {
        std::error_code type_ec;
        if (it->is_regular_file(type_ec) && it->path().filename() != kMarkerName) {
          previous_files.push_back(it->path());
          total += it->file_size(type_ec);
        }
      }
    }
    total_files = static_cast<int>(previous_files.size());
  }
  if (cancel.load()) return cancelled();

  ULARGE_INTEGER free_bytes = {};
  if (GetDiskFreeSpaceExW(p.resources.c_str(), &free_bytes, nullptr, nullptr) &&
      free_bytes.QuadPart < total + (64ull << 20))
    return fail(L"There is not enough free disk space here. The game data needs about " + FormatMB(total) +
                L"; " + FormatMB(free_bytes.QuadPart) + L" is free.");

  // 2. Unpack (or copy) into the staging folder.
  uint64_t done = 0;
  int files = 0;
  uint64_t last_report = 0;
  auto progress = [&](uint64_t add) {
    done += add;
    if (done - last_report >= (4u << 20) || done == total) {
      last_report = done;
      const int percent = 5 + static_cast<int>(85.0 * (total ? double(done) / double(total) : 1.0));
      step(percent, L"IMPORTING YOUR GAME DATA", Stats(files, total_files, done, total));
    }
  };
  step(5, L"IMPORTING YOUR GAME DATA", Stats(0, total_files, 0, total));
  if (package) {
    std::vector<uint8_t> buffer;
    buffer.reserve(1 << 20);
    for (const stfs::Entry& entry : package->entries()) {
      const fs::path target = p.staging / entry.path;
      if (entry.directory) {
        fs::create_directories(target, ec);
        continue;
      }
      fs::create_directories(target.parent_path(), ec);
      HANDLE out = CreateFileW(target.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
      if (out == INVALID_HANDLE_VALUE) return fail(L"Could not write " + target.wstring() + L".");
      bool write_ok = true;
      auto flush = [&]() {
        DWORD written = 0;
        write_ok = write_ok && (buffer.empty() ||
                                (WriteFile(out, buffer.data(), static_cast<DWORD>(buffer.size()), &written, nullptr) &&
                                 written == buffer.size()));
        buffer.clear();
      };
      std::wstring why;
      const bool read_ok = package->Read(
          entry,
          [&](const uint8_t* data, size_t size) {
            buffer.insert(buffer.end(), data, data + size);
            if (buffer.size() >= (1u << 20)) flush();
            progress(size);
            return write_ok && !cancel.load();
          },
          &why);
      flush();
      CloseHandle(out);
      if (cancel.load()) return cancelled();
      if (!read_ok) return fail(why.empty() ? L"Could not unpack " + entry.path + L"." : why);
      if (!write_ok) return fail(L"Could not write " + target.wstring() + L". Is the disk full?");
      ++files;
    }
    package.reset();  // the package is closed before anything else happens
  } else {
    for (const fs::path& file : previous_files) {
      const fs::path target = p.staging / file.lexically_relative(previous_assets);
      fs::create_directories(target.parent_path(), ec);
      if (!CopyOne(file, target, &cancel, progress)) {
        if (cancel.load()) return cancelled();
        return fail(L"Could not copy " + file.wstring() + L".");
      }
      ++files;
    }
  }
  if (cancel.load()) return cancelled();

  // 3. The unpacked copy must still be the right build.
  step(92, L"CHECKING THE GAME DATA", L"Verifying the imported files" + std::wstring(L"…"));
  for (const wchar_t* name : kRequiredGameFiles) {
    if (!FileExists(p.staging / name)) return fail(L"After importing, " + std::wstring(name) + L" is missing.");
  }
  if (HashFile(p.staging / L"default.xex") != xex_hash)
    return fail(L"The imported default.xex does not match the package. The disk may be failing; try again.");

  // 4. This port patches nothing in the game's files: its PC menu wording and
  // fixes are applied inside the game as it runs. The marker goes in last, so
  // only a complete copy is ever "installed".
  const std::string marker = "version = " + Narrow(kVersion) + "\nsource = " + Narrow(Describe(source)) +
                             "\ndefault_xex_sha256 = " + xex_hash + "\n";
  if (!WriteAll(p.staging / kMarkerName, marker)) return fail(L"Could not write to resources\\.import.");
  if (cancel.load()) return cancelled();

  // 5. Swap the folders. From here on cancelling is no longer offered.
  step(96, L"MOVING THE GAME DATA INTO PLACE", L"");
  fs::remove_all(p.previous, ec);
  if (DirExists(p.assets) && !MoveFileExW(p.assets.c_str(), p.previous.c_str(), 0))
    return fail(L"The old game data in resources\\assets could not be replaced. Close anything using it and try again.");
  if (!MoveFileExW(p.staging.c_str(), p.assets.c_str(), 0)) {
    if (DirExists(p.previous)) MoveFileExW(p.previous.c_str(), p.assets.c_str(), 0);
    return fail(L"The imported game data could not be moved into resources\\assets.");
  }
  cleanup.keep = true;
  fs::remove_all(p.previous, ec);

  // 6. Saves and settings.
  fs::create_directories(p.userdata, ec);
  if (!saves_from.empty()) result.migrated = MigrateUserData(p, saves_from);
  EnsureSettings(p);

  step(100, L"READY TO PLAY", L"");
  Log(L"Import finished.");
  result.ok = true;
  return result;
}

// ============================================================= settings ==
bool ReadConfig(const Paths& p, const std::string& key, std::string* value) {
  std::string text;
  if (!ReadAll(p.config, &text)) return false;
  for (const std::string& line : SplitLines(text)) {
    size_t i = line.find_first_not_of(" \t");
    if (i == std::string::npos || line.compare(i, key.size(), key) != 0) continue;
    size_t j = line.find_first_not_of(" \t", i + key.size());
    if (j == std::string::npos || line[j] != '=') continue;
    std::string v = line.substr(j + 1);
    v.erase(0, v.find_first_not_of(" \t"));
    while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
    if (v.size() >= 2 && v.front() == '"' && v.back() == '"') v = v.substr(1, v.size() - 2);
    *value = v;
    return true;
  }
  return false;
}

bool WriteConfig(const Paths& p, const std::string& key, const std::string& value) {
  std::string text;
  ReadAll(p.config, &text);
  std::vector<std::string> lines = SplitLines(text);
  bool found = false;
  for (std::string& line : lines) {
    size_t i = line.find_first_not_of(" \t");
    if (i == std::string::npos || line.compare(i, key.size(), key) != 0) continue;
    size_t j = line.find_first_not_of(" \t", i + key.size());
    if (j == std::string::npos || line[j] != '=') continue;
    line = key + " = " + value;
    found = true;
  }
  if (!found) lines.push_back(key + " = " + value);
  std::string out;
  for (const std::string& line : lines) out += line + "\n";
  std::error_code ec;
  fs::create_directories(p.config.parent_path(), ec);
  return WriteAll(p.config, out);
}

void EnsureSettings(const Paths& p) {
  std::error_code ec;
  fs::create_directories(p.userdata, ec);
  if (!FileExists(p.config)) {
    std::string defaults = LoadText(IDR_DEFAULT_CONFIG);
    if (!defaults.empty() && WriteAll(p.config, defaults)) Log(L"Wrote the default perfect_dark.toml.");
  }
}

// =============================================================== extras ==
namespace {

// The settings keys of the extras that are plain true/false lines.
const char* const kKeyFullscreen = "fullscreen";
const char* const kKeyCheats = "pd_unlock_all_cheats";
const char* const kKeyStory = "pd_story_complete";
const char* const kKeyMultiplayer = "pd_unlock_all_multiplayer";
const char* const kKeyAutoAim = "pd_default_auto_aim";
const char* const kKeyLanguage = "user_language";

fs::path ShortcutPath(const fs::path& folder) {
  if (!folder.empty()) return folder / kShortcutName;
  PWSTR desktop = nullptr;
  fs::path path;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &desktop))) path = fs::path(desktop) / kShortcutName;
  CoTaskMemFree(desktop);
  return path;
}

// Reads a shortcut's target and description. False if it cannot be read.
bool ReadShortcut(const fs::path& link, std::wstring* target, std::wstring* description) {
  IShellLinkW* shell_link = nullptr;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shell_link)))) return false;
  IPersistFile* file = nullptr;
  bool ok = false;
  if (SUCCEEDED(shell_link->QueryInterface(IID_PPV_ARGS(&file)))) {
    if (SUCCEEDED(file->Load(link.c_str(), STGM_READ))) {
      wchar_t buffer[MAX_PATH * 4] = {};
      // SLGP_RAWPATH: the stored path, without resolving (and searching for) a moved target.
      if (SUCCEEDED(shell_link->GetPath(buffer, MAX_PATH * 4, nullptr, SLGP_RAWPATH))) *target = buffer;
      buffer[0] = 0;
      shell_link->GetDescription(buffer, MAX_PATH * 4);
      *description = buffer;
      ok = true;
    }
    file->Release();
  }
  shell_link->Release();
  return ok;
}

bool WriteShortcut(const Paths& p, const fs::path& link) {
  IShellLinkW* shell_link = nullptr;
  if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shell_link)))) return false;
  shell_link->SetPath(p.launcher.c_str());
  shell_link->SetWorkingDirectory(p.root.c_str());
  shell_link->SetIconLocation(p.launcher.c_str(), 0);
  shell_link->SetDescription(kShortcutDescription);
  IPersistFile* file = nullptr;
  bool ok = false;
  if (SUCCEEDED(shell_link->QueryInterface(IID_PPV_ARGS(&file)))) {
    ok = SUCCEEDED(file->Save(link.c_str(), TRUE));
    file->Release();
  }
  shell_link->Release();
  return ok;
}

bool OurShortcut(const Paths& p, const fs::path& link) {
  std::wstring target, description;
  return FileExists(link) && ReadShortcut(link, &target, &description) &&
         _wcsicmp(target.c_str(), p.launcher.c_str()) == 0;
}

bool ConfigIsTrue(const Paths& p, const char* key) {
  std::string value;
  return ReadConfig(p, key, &value) && value == "true";
}

}  // namespace

const LanguageChoice kLanguages[5] = {
    {1, L"English", L"en"},  {4, L"Fran\u00E7ais", L"fr"}, {3, L"Deutsch", L"de"},
    {6, L"Italiano", L"it"}, {5, L"Espa\u00F1ol", L"es"},
};

Extras CurrentExtras(const Paths& p, const fs::path& shortcut_folder) {
  Extras e;
  std::string value;
  // fullscreen defaults to true in the game; perfect_dark.toml says false until changed.
  e.fullscreen = FileExists(p.config) ? (!ReadConfig(p, kKeyFullscreen, &value) || value == "true") : false;
  e.cheats = ConfigIsTrue(p, kKeyCheats);
  e.story = ConfigIsTrue(p, kKeyStory);
  e.multiplayer = ConfigIsTrue(p, kKeyMultiplayer);
  e.autoaim = ConfigIsTrue(p, kKeyAutoAim);
  if (ReadConfig(p, kKeyLanguage, &value)) {
    const unsigned long id = std::strtoul(value.c_str(), nullptr, 10);
    if (id != 0) e.language = static_cast<uint32_t>(id);
  }
  e.shortcut = OurShortcut(p, ShortcutPath(shortcut_folder));
  return e;
}

std::wstring ApplyExtras(const Paths& p, const Extras& want, const Extras& was, const fs::path& shortcut_folder,
                         const std::function<bool(const fs::path&)>& ask_replace) {
  std::wstring note;
  EnsureSettings(p);
  // Only the one key per extra is written; every other setting stays as it is.
  auto set = [&](bool want_on, bool was_on, const char* key, const wchar_t* name) {
    if (want_on == was_on) return;
    WriteConfig(p, key, want_on ? "true" : "false");
    Log(std::wstring(L"Extra ") + name + L": " + (want_on ? L"on" : L"off"));
  };
  set(want.fullscreen, was.fullscreen, kKeyFullscreen, L"fullscreen");
  // The unlocks are re-applied by the game while they are on; story completion
  // is written into the save and stays when it is switched off again.
  set(want.cheats, was.cheats, kKeyCheats, L"all cheats unlocked");
  set(want.story, was.story, kKeyStory, L"100% story completion");
  set(want.multiplayer, was.multiplayer, kKeyMultiplayer, L"all multiplayer content");
  set(want.autoaim, was.autoaim, kKeyAutoAim, L"Auto-Aim on");
  if (want.language != was.language) {
    WriteConfig(p, kKeyLanguage, std::to_string(want.language));
    Log(L"Game language: " + std::to_wstring(want.language));
  }
  if (want.shortcut != was.shortcut) {
    const fs::path link = ShortcutPath(shortcut_folder);
    if (link.empty()) {
      note = L"The desktop folder could not be found, so no shortcut was made.";
    } else if (want.shortcut) {
      bool write = true;
      if (FileExists(link) && !OurShortcut(p, link)) write = ask_replace && ask_replace(link);
      if (!write) {
        note = L"A different Perfect Dark shortcut is already on your desktop, so it was left as it is.";
        Log(L"Desktop shortcut: kept the existing one at " + link.wstring());
      } else if (!WriteShortcut(p, link)) {
        note = L"The desktop shortcut could not be created.";
      } else {
        Log(L"Desktop shortcut: " + link.wstring());
      }
    } else if (OurShortcut(p, link)) {
      DeleteFileW(link.c_str());
      Log(L"Desktop shortcut removed.");
    }
  }
  return note;
}

void RepairShortcut(const Paths& p, const fs::path& shortcut_folder) {
  const fs::path link = ShortcutPath(shortcut_folder);
  std::wstring target, description;
  if (link.empty() || !FileExists(link) || !ReadShortcut(link, &target, &description)) return;
  // Ours (by its description), aimed at a launcher that is no longer there: the
  // folder was moved, so point it here. A shortcut into a Game or runtime
  // folder belongs to an older release or to the game itself and is left alone.
  if (description != kShortcutDescription || FileExists(target)) return;
  const fs::path old_target(target);
  if (_wcsicmp(old_target.filename().c_str(), kGameExeName) != 0) return;
  const std::wstring folder = old_target.parent_path().filename().wstring();
  if (_wcsicmp(folder.c_str(), L"Game") == 0 || _wcsicmp(folder.c_str(), L"runtime") == 0) return;
  if (WriteShortcut(p, link)) Log(L"Desktop shortcut updated for the moved folder.");
}

// ================================================================= game ==
bool LaunchGame(const Paths& p, const std::wstring& args, std::wstring* error) {
  std::wstring command = Quote(p.game_exe.wstring());
  if (!args.empty()) command += L" " + args;
  STARTUPINFOW startup = {sizeof(startup)};
  PROCESS_INFORMATION process = {};
  if (!CreateProcessW(p.game_exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, p.runtime.c_str(),
                      &startup, &process)) {
    *error = L"Perfect Dark could not be started (error " + std::to_wstring(GetLastError()) + L").";
    return false;
  }
  // Let the game take the foreground from the launcher.
  AllowSetForegroundWindow(process.dwProcessId);
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  return true;
}

// ================================================================ utils ==
std::wstring FormatMB(uint64_t bytes) {
  std::wstring digits = std::to_wstring((bytes + (1u << 19)) >> 20);
  for (int i = static_cast<int>(digits.size()) - 3; i > 0; i -= 3) digits.insert(i, L",");
  return digits + L" MB";
}

std::wstring Quote(const std::wstring& s) {
  std::wstring out = L"\"";
  size_t slashes = 0;
  for (wchar_t c : s) {
    if (c == L'\\') {
      ++slashes;
      continue;
    }
    out.append(c == L'"' ? slashes * 2 + 1 : slashes, L'\\');
    slashes = 0;
    out += c;
  }
  out.append(slashes * 2, L'\\');
  return out + L"\"";
}

std::wstring Widen(const std::string& s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring out(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
  return out;
}

std::string Narrow(const std::wstring& s) {
  if (s.empty()) return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0, nullptr, nullptr);
  std::string out(n, '\0');
  WideCharToMultiByte(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n, nullptr, nullptr);
  return out;
}

bool SameFile(const fs::path& a, const fs::path& b) {
  std::error_code ec;
  if (fs::equivalent(a, b, ec)) return true;
  return _wcsicmp(fs::absolute(a, ec).lexically_normal().c_str(), fs::absolute(b, ec).lexically_normal().c_str()) == 0;
}

}  // namespace pd
