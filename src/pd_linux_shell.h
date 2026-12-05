// Linux stand-ins for the Windows shell features the PC layer uses: message boxes, opening a
// folder or a web page, the file pickers of Import Texture Pack..., restarting the game, the
// clipboard, and running a helper program (curl for Check for Updates). Programs are started
// without a shell (no quoting to get wrong) and without the game's open files. Windows builds
// never include this file.
#pragma once

#if !defined(_WIN32)

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_messagebox.h>

#include <dirent.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

extern char** environ;

namespace pd_linux {

// Starts `args` (args[0] looked up in PATH), its standard output to `out_fd` (or nowhere),
// standard error nowhere, in `cwd` if given, holding none of the game's other files.
inline bool Spawn(const std::vector<std::string>& args, pid_t* pid, int out_fd = -1,
                  const std::filesystem::path& cwd = {}) {
  if (args.empty()) return false;
  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
  if (out_fd >= 0) {
    posix_spawn_file_actions_adddup2(&actions, out_fd, 1);
  } else {
    posix_spawn_file_actions_addopen(&actions, 1, "/dev/null", O_WRONLY, 0);
  }
  posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0);
  posix_spawn_file_actions_addclosefrom_np(&actions, 3);
  if (!cwd.empty()) posix_spawn_file_actions_addchdir_np(&actions, cwd.c_str());
  std::vector<char*> argv;
  for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
  argv.push_back(nullptr);
  const int rc = posix_spawnp(pid, argv[0], &actions, nullptr, argv.data(), environ);
  posix_spawn_file_actions_destroy(&actions);
  return rc == 0;
}

// Runs a program to its end and returns what it wrote; false if it could not start.
inline bool Run(const std::vector<std::string>& args, std::string* out, int* exit_code = nullptr) {
  int fds[2];
  if (pipe2(fds, O_CLOEXEC) != 0) return false;
  pid_t pid = 0;
  const bool started = Spawn(args, &pid, fds[1]);
  close(fds[1]);
  std::string data;
  if (started) {
    char buffer[16384];
    for (;;) {
      const ssize_t n = read(fds[0], buffer, sizeof(buffer));
      if (n > 0) {
        data.append(buffer, size_t(n));
      } else if (n < 0 && errno == EINTR) {
        continue;
      } else {
        break;
      }
    }
  }
  close(fds[0]);
  int status = 0;
  if (started) {
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
  }
  if (exit_code) *exit_code = started && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
  if (out) *out = std::move(data);
  return started;
}

// Starts a program and leaves it running (reaped on a thread of its own).
inline bool StartDetached(const std::vector<std::string>& args, const std::filesystem::path& cwd = {}) {
  pid_t pid = 0;
  if (!Spawn(args, &pid, -1, cwd)) return false;
  std::thread([pid] {
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
  }).detach();
  return true;
}

// Turns this process into `args` (args[0] a path): the same process id carries on as the new
// program, so whatever started the game (Steam, a desktop's launcher, a systemd unit) sees no
// exit and cannot end it. The game's own files (GPU, sound, sockets, logs) close at the switch:
// they are only marked close-on-exec here, so nothing closes under the game's other threads
// before it. Signals start out as usual. Returns only if the switch failed (errno says why).
inline void ReplaceProcess(const std::vector<std::string>& args) {
  if (args.empty()) return;
  constexpr unsigned kCloseRangeCloexec = 1u << 2;  // CLOSE_RANGE_CLOEXEC (Linux 5.11)
  bool marked = false;
#if defined(SYS_close_range)
  marked = syscall(SYS_close_range, 3u, ~0u, kCloseRangeCloexec) == 0;
#endif
  if (!marked) {
    if (DIR* dir = opendir("/proc/self/fd")) {
      while (dirent* entry = readdir(dir)) {
        const int fd = std::atoi(entry->d_name);
        if (fd >= 3) fcntl(fd, F_SETFD, fcntl(fd, F_GETFD) | FD_CLOEXEC);
      }
      closedir(dir);
    }
  }
  sigset_t none;
  sigemptyset(&none);
  pthread_sigmask(SIG_SETMASK, &none, nullptr);
  signal(SIGPIPE, SIG_DFL);
  std::vector<char*> argv;
  for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
  argv.push_back(nullptr);
  execv(argv[0], argv.data());
}

inline bool HaveProgram(const char* name) {
  const char* path = std::getenv("PATH");
  std::string list = path ? path : "/usr/local/bin:/usr/bin:/bin";
  size_t start = 0;
  while (start <= list.size()) {
    const size_t end = std::min(list.find(':', start), list.size());
    const std::filesystem::path candidate = std::filesystem::path(list.substr(start, end - start)) / name;
    if (access(candidate.c_str(), X_OK) == 0) return true;
    start = end + 1;
  }
  return false;
}

inline void ErrorBox(const std::string& text) {
  std::fprintf(stderr, "[Perfect Dark] %s\n", text.c_str());
  SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Perfect Dark", text.c_str(), nullptr);
}

// A folder in the file manager, or a web page in the browser.
inline bool Open(const std::string& path_or_url) { return StartDetached({"xdg-open", path_or_url}); }

inline bool SetClipboard(const std::string& text) { return SDL_SetClipboardText(text.c_str()); }

// The desktop's file picker: KDE's kdialog (SteamOS's desktop) or GTK's zenity. Blocks until
// the player chooses; empty when cancelled. *available = false when neither is installed.
inline std::vector<std::filesystem::path> PickFiles(const std::string& title, const std::string& patterns,
                                                    bool folder, bool* available) {
  std::vector<std::string> args;
  const std::string start = std::getenv("HOME") ? std::getenv("HOME") : "/";
  if (HaveProgram("kdialog")) {
    if (folder) {
      args = {"kdialog", "--title", title, "--getexistingdirectory", start};
    } else {
      args = {"kdialog", "--title", title, "--multiple", "--separate-output", "--getopenfilename", start,
              patterns + "|Texture packs, N64 ROMs and pictures\n*|All files"};
    }
  } else if (HaveProgram("zenity")) {
    args = {"zenity", "--file-selection", "--title=" + title, "--separator=\n"};
    if (folder) {
      args.push_back("--directory");
    } else {
      args.push_back("--multiple");
      args.push_back("--file-filter=Texture packs, N64 ROMs and pictures | " + patterns);
      args.push_back("--file-filter=All files | *");
    }
  }
  if (available) *available = !args.empty();
  std::vector<std::filesystem::path> picked;
  std::string out;
  int code = 0;
  if (args.empty() || !Run(args, &out, &code) || code != 0) return picked;
  size_t start_at = 0;
  while (start_at < out.size()) {
    size_t end = out.find('\n', start_at);
    if (end == std::string::npos) end = out.size();
    std::string line = out.substr(start_at, end - start_at);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    if (!line.empty()) picked.emplace_back(line);
    start_at = end + 1;
  }
  return picked;
}

// A yes / no question in the same desktop dialogs (true = yes).
inline bool Ask(const std::string& title, const std::string& text, const std::string& yes, const std::string& no) {
  std::vector<std::string> args;
  if (HaveProgram("kdialog")) {
    args = {"kdialog", "--title", title, "--yes-label", yes, "--no-label", no, "--yesno", text};
  } else if (HaveProgram("zenity")) {
    args = {"zenity", "--question", "--title=" + title, "--text=" + text, "--ok-label=" + yes, "--cancel-label=" + no};
  } else {
    return false;
  }
  int code = 1;
  return Run(args, nullptr, &code) && code == 0;
}

// This program's command line (argv), from /proc/self/cmdline.
inline std::vector<std::string> CommandLine() {
  std::ifstream in("/proc/self/cmdline", std::ios::binary);
  const std::string all((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  std::vector<std::string> args;
  size_t start = 0;
  while (start < all.size()) {
    const size_t end = all.find('\0', start);
    args.push_back(all.substr(start, end == std::string::npos ? std::string::npos : end - start));
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return args;
}

}  // namespace pd_linux

#endif  // !_WIN32
