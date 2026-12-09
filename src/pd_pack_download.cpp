// Downloading texture packs, pinned: see pd_pack_download.h.
#include "pd_pack_download.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <chrono>
#include <atomic>
#include <cctype>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>
#include <tuple>

#include <rex/cvar.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

#include "pd_assets_import.h"
#include "pd_texture_packs.h"
#include "pd_update.h"
#include "version.h"

REXCVAR_DEFINE_BOOL(pd_texture_pack_test_mutable, false, "PerfectDark",
                    "Test only: Download Texture Packs also takes a release GitHub doesn't mark immutable. "
                    "The file must still match the SHA-256 built into the game");

namespace pd::packdl {

namespace fs = std::filesystem;

namespace {

// ---- The approved packs ----------------------------------------------------------------
// One line per file this version of the game may download. Only files of IMMUTABLE GitHub
// releases (their files can't be replaced), each checked by the user before it goes in. Size and
// SHA-256 as GitHub lists them:
//   gh api repos/<repo>/releases/tags/<tag> --jq '.immutable, (.assets[] | .name, .size, .digest)'
// A new pack version means a new line here and a new game version (HANDOVER 4ec).
struct Pin {
  const char* repo;
  const char* tag;
  const char* file;
  uint64_t size;
  const char* sha256;
};
constexpr const char* kPackRepo = "retro-foundry/Perfect-Dark-Plus-HD-Textures";
const std::vector<Pin>& Pins() {
  static const std::vector<Pin> pins = {
      // Perfect Dark Plus HD Beta_Release_v0.11b (Parabolee, published 2026-12-08; GitHub lists it
      // "immutable": true, checked 2026-12-09; issue #29).
      {kPackRepo, "Beta_Release_v0.11b", "PD.Ultimate.Plus.HD.v0.11b.zip", 468174805,
       "969cdab686a97e1e2465f6143de532064bc83953de46979e77073414911044ce"},
      {kPackRepo, "Beta_Release_v0.11b", "PD.Forever.Plus.HD.v0.11b.zip", 301861155,
       "18a78fc2d468ce4cd6e6dadfac58e52e537cca3bc5ca82f468cf1c60e41785a1"},
      {kPackRepo, "Beta_Release_v0.11b", "PD.Forever.Plus.HD.Quest.Standalone.v0.11b.zip", 103869985,
       "15b2e8578dc89f26f19fd1bc176a8ddabf391b79636e60cd197b7106a2cbcdc8"},
      {kPackRepo, "Beta_Release_v0.11b", "XBLA.Plus.HD.v0.11b.zip", 445860285,
       "cebab514f3151768735e5a3ee0e1517617a358555de7a51e6909ed7fe84f493f"},
      {kPackRepo, "Beta_Release_v0.11b", "XBLA.Plus.HD.Quest.Standalone.v0.11b.zip", 138367992,
       "4be130d988a8b29b304d37cd6de30630ef7d9323df78c9ad766c89d392506804"},
  };
  return pins;
}

std::mutex g_mutex;  // g_status, g_results, g_test_pins
Status g_status;
std::vector<Result> g_results;
std::vector<Asset> g_test_pins;
std::atomic<bool> g_busy{false};
std::atomic<bool> g_cancel{false};
std::atomic<bool> g_test_drop{false};

void SetState(State s) {
  std::lock_guard<std::mutex> lock(g_mutex);
  g_status.state = s;
  ++g_status.version;
}

void Finish(bool ok, const std::string& message, const std::string& pack = {}, const std::string& file = {},
            const std::string& row = {}) {
  REXLOG_INFO("[packdl] {}", message);
  std::lock_guard<std::mutex> lock(g_mutex);
  g_results.push_back({ok, message, pack, file, row});
  g_status.state = g_status.assets.empty() ? State::kIdle : State::kListed;
  g_status.current = -1;
  ++g_status.version;
}

std::wstring Agent() { return L"PerfectDark-XBLA-PC-Recomp/" + pd::update::Widen(PD_VERSION); }

bool AllOf(const std::string& s, const char* extra) {
  if (s.empty()) return false;
  for (char c : s)
    if (!std::isalnum(static_cast<unsigned char>(c)) && !std::strchr(extra, c)) return false;
  return true;
}

Asset AssetFor(const std::string& repo, const std::string& tag, const std::string& file, uint64_t size,
               const std::string& sha256) {
  Asset a;
  a.repo = repo;
  a.tag = tag;
  a.file = file;
  a.size = size;
  a.sha256 = pd::update::Lower(sha256);
  a.name = PackNameFromAsset(file);
  a.shown = ShortName(a.name);
  a.base = BaseName(a.name);
  a.compact = a.base.find("quest standalone") != std::string::npos;
  a.url = "https://github.com/" + repo + "/releases/download/" + tag + "/" + file;
  return a;
}

// What a download or import cut short (the game closed) leaves in the packs folder:
// .download and .importing-* folders. Removed before new work.
void RemoveLeftovers() {
  std::error_code ec;
  const fs::path packs = pd::texpack::PacksFolder();
  for (const auto& e : fs::directory_iterator(packs, ec)) {
    const std::wstring n = e.path().filename().wstring();
    if (n == L".download" || n.rfind(L".importing-", 0) == 0) {
      fs::remove_all(e.path(), ec);
      REXLOG_INFO("[packdl] removed leftover {}", pd::update::Narrow(n));
    }
  }
}

std::string MegaBytes(uint64_t bytes) { return std::to_string((bytes + (1u << 19)) >> 20) + " MB"; }

// Asks GitHub about the pinned release: it must exist, be immutable, and list the file with
// the pinned size and SHA-256. (The download is checked against the pinned SHA-256 again.)
bool CheckRelease(const Asset& a, std::string& error) {
  std::string body;
  const std::wstring url =
      L"https://api.github.com/repos/" + pd::update::Widen(a.repo) + L"/releases/tags/" + pd::update::Widen(a.tag);
  if (!pd::update::HttpGet(url, Agent(), &body, nullptr, {}, error)) {
    error = "couldn't check its release " + a.tag + " with GitHub (" + error + ")";
    return false;
  }
  pd::update::Json root;
  if (!pd::update::JsonParser(body).Parse(root) || root.type != pd::update::Json::kObject) {
    error = "GitHub's answer about release " + a.tag + " could not be read";
    return false;
  }
  const pd::update::Json* immutable = root.Get("immutable");
  if (!immutable || immutable->type != pd::update::Json::kBool || !immutable->boolean) {
    if (!REXCVAR_GET(pd_texture_pack_test_mutable)) {
      error = "its release " + a.tag + " isn't an immutable release on GitHub";
      return false;
    }
    REXLOG_WARN("[packdl] release {} isn't immutable; taken anyway (pd_texture_pack_test_mutable, a test setting)",
                a.tag);
  }
  const pd::update::Json* list = root.Get("assets");
  if (list && list->type == pd::update::Json::kArray) {
    for (const pd::update::Json& x : list->items) {
      if (x.Str("name") != a.file) continue;
      const pd::update::Json* size = x.Get("size");
      if (!size || size->type != pd::update::Json::kNumber || uint64_t(size->number) != a.size) {
        error = "GitHub lists a different size for it than this game version expects";
        return false;
      }
      if (pd::update::Lower(x.Str("digest")) != "sha256:" + a.sha256) {
        error = "GitHub lists a different checksum for it than this game version expects";
        return false;
      }
      REXLOG_INFO("[packdl] release {} of {}: {}, {} as pinned", a.tag, a.repo,
                  immutable && immutable->boolean ? "immutable" : "NOT immutable", a.file);
      return true;
    }
  }
  error = "its release " + a.tag + " no longer has " + a.file;
  return false;
}

// Downloads asset.url into `part` (folder is its folder, for messages), resuming after a dropped
// connection. GitHub's asset servers drop a connection now and then (seen in testing: a 300 MB
// download stopped after 3 s, twice; a 103 MB one after 2 s). A dropped download carries on from
// the bytes it has (an HTTP Range request; a server that ignores it sends the whole file again),
// and gives up only after 6 tries in a row that got nothing more (waiting a little longer each
// time), or 40 in all. Progress into g_status; g_cancel stops it; g_test_drop (packdrop) cuts it.
#if defined(_WIN32)
bool Transfer(const Asset& asset, const fs::path& folder, const fs::path& part, std::string& error) {
  bool ok = false;
  HANDLE file = CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (file == INVALID_HANDLE_VALUE) error = "can't write to " + pd::update::Narrow(folder.wstring());
  uint64_t have = 0;
  int fruitless = 0;
  for (int attempt = 1; file != INVALID_HANDLE_VALUE && attempt <= 40 && !ok && !g_cancel.load(); ++attempt) {
    if (attempt > 1) {
      REXLOG_INFO("[packdl] {}: {} at {} of {} bytes; trying again ({}, {} without progress)", asset.file, error,
                  have, asset.size, attempt, fruitless);
      for (int i = 0; i < 4 * std::min(fruitless + 1, 5) && !g_cancel.load(); ++i) Sleep(500);
      if (g_cancel.load()) {
        error = "cancelled";
        break;
      }
    }
    uint64_t resumed = 0;
    const uint64_t before = have;
    bool dropped = false;  // (the test pipe's packdrop)
    ok = pd::update::HttpGet(pd::update::Widen(asset.url), Agent(), nullptr, file,
                             [&have, &dropped](uint64_t done, uint64_t total) {
                               have = done;
                               {
                                 std::lock_guard<std::mutex> lock(g_mutex);
                                 g_status.done = done;
                                 if (total) g_status.total = total;
                               }
                               if (g_test_drop.exchange(false)) dropped = true;
                               return !g_cancel.load() && !dropped;
                             },
                             error, have, &resumed);
    if (dropped && !g_cancel.load()) error = "the download was interrupted (test)";
    if (attempt > 1 && before)
      REXLOG_INFO("[packdl] {}: {}", asset.file,
                  resumed ? "carried on from byte " + std::to_string(resumed)
                          : std::string("the server sent the whole file again"));
    if (ok || error == "cancelled" || error.rfind("could not write", 0) == 0) break;
    // Where the file stands now (what was written, whatever the answer was).
    LARGE_INTEGER size{};
    have = GetFileSizeEx(file, &size) ? uint64_t(size.QuadPart) : 0;
    if (have >= asset.size) {
      // All there but the connection ended badly: start over rather than ask for nothing.
      LARGE_INTEGER zero{};
      SetFilePointerEx(file, zero, nullptr, FILE_BEGIN);
      SetEndOfFile(file);
      have = 0;
    }
    fruitless = have > before ? 0 : fruitless + 1;
    if (error.find("answered 416") != std::string::npos) {  // range not satisfiable: start over
      LARGE_INTEGER zero{};
      SetFilePointerEx(file, zero, nullptr, FILE_BEGIN);
      SetEndOfFile(file);
      have = 0;
    }
    if (fruitless >= 6) break;
  }
  if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
  return ok;
}

std::string Sha256Of(const fs::path& file) { return pd::update::FileSha256(file.wstring()); }
#else
// Linux: curl into the file (every desktop distribution and SteamOS have it): --continue-at -
// resumes from the file's size; the file's growth is the progress; a cancel stops curl.
std::string CurlError(int code) {
  switch (code) {
    case 6:
    case 7:
      return "no connection to GitHub";
    case 18:
      return "the download was interrupted";
    case 22:
      return "GitHub refused the request";
    case 23:
      return "could not write the download (disk full?)";
    case 28:
      return "the download stalled";
    case 33:
      return "the server can't resume it";
    case 56:
      return "the connection was dropped";
    default:
      return "the download failed (curl " + std::to_string(code) + ")";
  }
}

bool Transfer(const Asset& asset, const fs::path&, const fs::path& part, std::string& error) {
  std::error_code ec;
  fs::remove(part, ec);
  uint64_t have = 0;
  int fruitless = 0;
  for (int attempt = 1; attempt <= 40 && !g_cancel.load(); ++attempt) {
    if (attempt > 1) {
      REXLOG_INFO("[packdl] {}: {} at {} of {} bytes; trying again ({}, {} without progress)", asset.file, error,
                  have, asset.size, attempt, fruitless);
      for (int i = 0; i < 4 * std::min(fruitless + 1, 5) && !g_cancel.load(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
      if (g_cancel.load()) break;
    }
    const uint64_t before = have;
    pid_t pid = 0;
    if (!pd_linux::Spawn({"curl", "--silent", "--show-error", "--fail", "--location", "--proto", "=https",
                          "--proto-redir", "=https", "--continue-at", "-", "--speed-limit", "1", "--speed-time",
                          "60", "--user-agent", pd::update::Narrow(Agent()), "--output", part.string(), asset.url},
                         &pid)) {
      error = "curl is not installed";
      return false;
    }
    int status = 0;
    bool dropped = false;  // (the test pipe's packdrop)
    for (;;) {
      const pid_t done = waitpid(pid, &status, WNOHANG);
      const uint64_t size = fs::file_size(part, ec);
      have = ec ? 0 : size;
      {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_status.done = have;
        g_status.total = asset.size;
      }
      if (done == pid) break;
      if (g_test_drop.exchange(false)) dropped = true;
      if (g_cancel.load() || dropped) {
        kill(pid, SIGTERM);
        waitpid(pid, &status, 0);
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    const uint64_t size = fs::file_size(part, ec);
    have = ec ? 0 : size;
    if (g_cancel.load()) break;
    const int code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    if (attempt > 1 && before)
      REXLOG_INFO("[packdl] {}: carried on from byte {}", asset.file, before);
    if (!dropped && code == 0 && have == asset.size) return true;
    error = dropped ? std::string("the download was interrupted (test)")
            : code == 0 ? std::string("the download ended at the wrong size")
                        : CurlError(code);
    if (have >= asset.size || code == 33) {  // all there but wrong, or can't resume: start over
      fs::remove(part, ec);
      have = 0;
    }
    if (code == 23) return false;
    fruitless = have > before ? 0 : fruitless + 1;
    if (fruitless >= 6) break;
  }
  if (g_cancel.load()) error = "cancelled";
  return false;
}

std::string Sha256Of(const fs::path& file) {
  std::string out;
  int code = -1;
  if (!pd_linux::Run({"sha256sum", "--", file.string()}, &out, &code) || code != 0 || out.size() < 64) return {};
  return pd::update::Lower(out.substr(0, 64));
}
#endif

void DownloadThread(Asset asset) {
  RemoveLeftovers();
  std::string error;
  if (!CheckRelease(asset, error)) {
    if (g_cancel.load()) error = "cancelled";
    Finish(false,
           error == "cancelled" ? "Download of " + asset.name + " cancelled."
                                : asset.name + " not downloaded: " + error + ".",
           {}, asset.file,
           error == "cancelled"                              ? std::string()
           : error.rfind("couldn't check", 0) == 0           ? "Couldn't reach GitHub - press to try again"
           : error.find("isn't an immutable") != std::string::npos ? "Release not locked - not downloaded"
                                                             : "Not the approved file - not downloaded");
    g_busy = false;
    return;
  }
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_status.state = State::kDownloading;
    ++g_status.version;
  }
  const fs::path packs = pd::texpack::PacksFolder();
  const fs::path folder = packs / L".download";
  std::error_code ec;
  fs::create_directories(folder, ec);
  const fs::path part = folder / (pd::update::Widen(asset.file) + L".part");
  const fs::path zip = folder / (pd::update::Widen(asset.name) + L".zip");
  auto cleanup = [&] {
    fs::remove(part, ec);
    fs::remove(zip, ec);
    fs::remove(folder, ec);  // (only if empty)
  };
  // Room for the .zip and the pack it unpacks to, with some to spare.
  std::error_code space_ec;
  const fs::space_info space = fs::space(packs, space_ec);
  if (!space_ec && space.available < asset.size * 5 / 2 + (256ull << 20)) {
    cleanup();
    Finish(false, "Not enough disk space for " + asset.name + ": it needs about " + MegaBytes(asset.size * 5 / 2) +
                      " free.",
           {}, asset.file, "Not enough disk space");
    g_busy = false;
    return;
  }
  REXLOG_INFO("[packdl] downloading {} ({} bytes) from {}", asset.file, asset.size, asset.url);
  bool ok = Transfer(asset, folder, part, error);
  if (!ok && g_cancel.load()) error = "cancelled";
  if (ok && fs::file_size(part, ec) != asset.size) {
    ok = false;
    error = "the download was incomplete";
  }
  if (ok) {
    // The checksum built into this game version (never one read from the internet).
    SetState(State::kVerifying);
    const std::string got = Sha256Of(part);
    if (got != asset.sha256) {
      ok = false;
      error = "it didn't match the checksum this game version expects (SHA-256 " +
              (got.empty() ? std::string("unreadable") : got.substr(0, 12)) +
              "..., expected " + asset.sha256.substr(0, 12) + "...)";
    } else {
      REXLOG_INFO("[packdl] {} SHA-256 matches the pinned one ({})", asset.file, got);
    }
  }
  if (ok && g_cancel.load()) {
    ok = false;
    error = "cancelled";
  }
  std::string message, name;
  if (ok) {
    fs::remove(zip, ec);
    fs::rename(part, zip, ec);
    if (ec) {
      ok = false;
      error = "can't write to " + pd::update::Narrow(folder.wstring());
    }
  }
  if (ok) {
    SetState(State::kImporting);
    int pictures = 0;
    ok = pd::assets::ImportTexturePack(zip, packs, &name, &pictures, &message);
  }
  cleanup();
  // What the pack's row says afterwards (nothing: back to its size).
  std::string row;
  if (!ok && error != "cancelled") {
    row = error.rfind("it didn't match", 0) == 0 ? "Checksum didn't match - not installed"
          : !message.empty()                     ? "Couldn't install - press to try again"
                                                 : "Download failed - press to try again";
  }
  if (!ok && message.empty())
    message = error == "cancelled" ? "Download of " + asset.name + " cancelled."
                                   : asset.name + " not downloaded: " + error + ".";
  Finish(ok, ok ? "Downloaded. " + message : message, ok ? name : std::string(), asset.file, row);
  g_busy = false;
}

}  // namespace

std::string SourcePage() { return std::string("github.com/") + kPackRepo; }

void List() {
  std::vector<Asset> assets;
  for (const Pin& p : Pins()) assets.push_back(AssetFor(p.repo, p.tag, p.file, p.size, p.sha256));
  std::lock_guard<std::mutex> lock(g_mutex);
  for (const Asset& a : g_test_pins) assets.push_back(a);
  // Each pack's compact (Quest) version right under the full one: grouped by the name
  // without its version and " quest standalone", the full one first. The groups:
  // recommended first (Parabolee's README: Ultimate), then Forever, XBLA Plus, then any
  // other in the list's own order.
  auto group = [](const Asset& a) {
    std::string g = a.base;
    if (const size_t at = g.find(" quest standalone"); at != std::string::npos) g.erase(at, 17);
    return g;
  };
  auto rank = [](const std::string& g) {
    return g.find("ultimate") != std::string::npos  ? 0
           : g.find("forever") != std::string::npos ? 1
           : g.find("xbla") != std::string::npos    ? 2
                                                    : 3;
  };
  std::vector<std::string> order;  // groups by first appearance
  for (const Asset& a : assets)
    if (std::find(order.begin(), order.end(), group(a)) == order.end()) order.push_back(group(a));
  auto key = [&](const Asset& a) {
    const std::string g = group(a);
    const size_t first = size_t(std::find(order.begin(), order.end(), g) - order.begin());
    return std::make_tuple(rank(g), first, a.compact ? 1 : 0);
  };
  std::stable_sort(assets.begin(), assets.end(), [&](const Asset& a, const Asset& b) { return key(a) < key(b); });
  if (g_busy.load()) return;  // (the list stays as it is while a download runs)
  g_status.assets = assets;
  if (g_status.state == State::kIdle || g_status.state == State::kListed)
    g_status.state = assets.empty() ? State::kIdle : State::kListed;
  ++g_status.version;
}

bool StartDownload(int i) {
  Asset asset;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (i < 0 || size_t(i) >= g_status.assets.size()) return false;
    asset = g_status.assets[size_t(i)];
  }
  if (g_busy.exchange(true)) return false;
  g_cancel = false;
  {
    std::lock_guard<std::mutex> lock(g_mutex);
    g_status.state = State::kChecking;
    g_status.current = i;
    g_status.done = 0;
    g_status.total = asset.size;
    ++g_status.version;
  }
  std::thread(DownloadThread, asset).detach();
  return true;
}

void Cancel() { g_cancel = true; }

void DropConnectionForTest() { g_test_drop = true; }

bool AddPinForTest(const std::string& repo, const std::string& tag, const std::string& file, uint64_t size,
                   const std::string& sha256, std::string* why) {
  const size_t slash = repo.find('/');
  std::string error;
  if (slash == std::string::npos || slash == 0 || slash + 1 >= repo.size() ||
      repo.find('/', slash + 1) != std::string::npos || !AllOf(repo, "-_./"))
    error = "repository isn't owner/name";
  else if (!AllOf(tag, "-_."))
    error = "tag has other characters than letters, digits, - _ .";
  else if (!AllOf(file, "-_.") || file.size() < 5 || pd::update::Lower(file.substr(file.size() - 4)) != ".zip")
    error = "file isn't a .zip name";
  else if (!size)
    error = "no size";
  else if (!pd::update::IsSha256(pd::update::Lower(sha256)))
    error = "not a SHA-256";
  if (!error.empty()) {
    if (why) *why = error;
    return false;
  }
  std::lock_guard<std::mutex> lock(g_mutex);
  g_test_pins.push_back(AssetFor(repo, tag, file, size, sha256));
  REXLOG_INFO("[packdl] test pin: {} {} {} ({} bytes, {})", repo, tag, file, size, pd::update::Lower(sha256));
  return true;
}

bool Busy() { return g_busy.load(); }

Status Get() {
  std::lock_guard<std::mutex> lock(g_mutex);
  return g_status;
}

std::vector<Result> TakeResults() {
  std::lock_guard<std::mutex> lock(g_mutex);
  std::vector<Result> r;
  r.swap(g_results);
  return r;
}

std::string PackNameFromAsset(const std::string& file) {
  std::string stem = file;
  if (stem.size() > 4 && pd::update::Lower(stem.substr(stem.size() - 4)) == ".zip") stem.resize(stem.size() - 4);
  std::string out;
  for (size_t i = 0; i < stem.size(); ++i) {
    const char c = stem[i];
    const bool between_digits = i > 0 && i + 1 < stem.size() && std::isdigit(static_cast<unsigned char>(stem[i - 1])) &&
                                std::isdigit(static_cast<unsigned char>(stem[i + 1]));
    out += (c == '.' || c == '_') && !between_digits ? ' ' : c;
  }
  return pd::assets::SafePackName(out);
}

namespace {
// "Name v0.11" / "Name v0.11b" -> "Name" (a last word of v, digits / dots and at most one letter).
std::string WithoutVersion(const std::string& name) {
  const size_t sp = name.rfind(' ');
  if (sp == std::string::npos || sp + 2 >= name.size()) return name;
  const char v = name[sp + 1];
  if ((v != 'v' && v != 'V') || !std::isdigit(static_cast<unsigned char>(name[sp + 2]))) return name;
  for (size_t i = sp + 2; i < name.size(); ++i) {
    const char c = name[i];
    const bool last_letter = i + 1 == name.size() && std::isalpha(static_cast<unsigned char>(c));
    if (!std::isdigit(static_cast<unsigned char>(c)) && c != '.' && !last_letter) return name;
  }
  return name.substr(0, sp);
}
}  // namespace

std::string ShortName(const std::string& name) {
  std::string s = WithoutVersion(name);
  if (const size_t at = s.find(" Quest Standalone"); at != std::string::npos) s.replace(at, 17, " (compact)");
  return s;
}

std::string BaseName(const std::string& name) { return pd::update::Lower(WithoutVersion(name)); }

}  // namespace pd::packdl
