// Downloading texture packs from inside the game, pinned (Settings > Graphics > Texture Packs >
// Download Texture Packs..., a page of its own: one row per pack). The packs are other people's
// work (Parabolee of Retro Foundry's Perfect Dark Plus HD packs, with Howard Phillips' Perfect
// Dark Forever and others; github.com/retro-foundry/Perfect-Dark-Plus-HD-Textures): nothing of
// them is in this game or its download.
//
// Pinned (HANDOVER 4ec): the game never asks for "the latest release". It knows a fixed list of
// approved files - repository, release tag, file name, size and SHA-256 - built into this version
// (kPins in the .cpp), and downloads only those. Before a download it asks GitHub about that
// exact release, which must be immutable (its files can't be swapped; GitHub's immutable
// releases) and list the same file with the same size and checksum; after it, the file must
// match the SHA-256 built into the game. A new pack version means a new game version. Opening
// the page doesn't go online; only pressing a pack does.
//
// Download: into resources\texture-packs\.download (a dropped connection carries on where it
// stopped), checked, imported with the normal import (pd_assets_import.h), the .zip deleted.
// One at a time, cancellable; on its own thread. HANDOVER 4dj, 4dl, 4dm (the first, unpinned
// downloader, removed in 4du), 4ec.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pd::packdl {

struct Asset {
  std::string repo;     // "owner/name"
  std::string tag;      // the release's tag
  std::string file;     // the asset's name ("PD.Ultimate.Plus.HD.v0.11.zip")
  std::string name;     // the pack's name once imported ("PD Ultimate Plus HD v0.11")
  std::string shown;    // for the menu, version left out ("PD Ultimate Plus HD", "XBLA Plus HD (compact)")
  std::string base;     // the pack's name without its version, lower case (to spot an older copy)
  bool compact = false; // a Quest Standalone pack: a smaller, more compressed version
  std::string url;      // https://github.com/<repo>/releases/download/<tag>/<file>
  std::string sha256;   // 64 lowercase hex digits, built into the game
  uint64_t size = 0;
};

enum class State { kIdle, kListed, kChecking, kDownloading, kVerifying, kImporting };

struct Status {
  State state = State::kIdle;
  std::vector<Asset> assets;  // the approved packs, recommended first, each compact version under its full one
  int current = -1;           // the asset being checked / downloaded
  uint64_t done = 0, total = 0;
  uint32_t version = 0;       // bumped at every change of state or list
};

// The packs' repository page ("github.com/retro-foundry/Perfect-Dark-Plus-HD-Textures").
std::string SourcePage();

// Fills the list from the approved packs (no network). Called when the page opens.
void List();
// Starts checking the release of assets[i], downloading it, checking and importing it
// (false if busy or no such asset).
bool StartDownload(int i);
// Stops a download in progress (the partial file is deleted).
void Cancel();
// Test pipe (packdrop): the download in progress loses its connection, as GitHub's
// servers sometimes do; it should carry on from where it was.
void DropConnectionForTest();
// Test pipe (packpin): an approved pack for this run only, as a kPins line would add it
// (repository, tag, file, size, SHA-256). Logged; nothing is saved.
bool AddPinForTest(const std::string& repo, const std::string& tag, const std::string& file, uint64_t size,
                   const std::string& sha256, std::string* why);
bool Busy();
Status Get();

// Finished work for the UI thread to announce (a notice text each), and the pack
// imported (empty if none): taken once.
struct Result {
  bool ok = false;
  std::string message;
  std::string pack;  // the imported pack's name, to choose
  std::string file;  // the asset it was about
  std::string row;   // a failed download: what its row says until pressed again
};
std::vector<Result> TakeResults();

// "PD.Ultimate.Plus.HD.v0.11.zip" -> "PD Ultimate Plus HD v0.11": dots between
// letters (or a letter and a v-number) become spaces; a version's dots stay.
std::string PackNameFromAsset(const std::string& file);
// A pack name for the menu: the version left out, " Quest Standalone" shown as
// " (compact)" ("PD Forever Plus HD Quest Standalone v0.11" -> "PD Forever Plus HD (compact)").
std::string ShortName(const std::string& name);
// The pack's name without its version, lower case ("pd forever plus hd quest standalone").
std::string BaseName(const std::string& name);

}  // namespace pd::packdl
