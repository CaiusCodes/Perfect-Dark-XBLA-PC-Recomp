// Two items from the Dabs list (DABS-NOTES.md, HANDOVER 4ee): Bodies Stay and Start Armed.
//
// Bodies Stay (pd_bodies_stay, Settings > Display Interface). A guard's body in a
// mission already never fades on a timer (chr_begin_dead gives a chr without an
// aibot fadetimer60 = -1). What takes bodies away is the per-frame bookkeeping in
// chra_tick_bg (sub_82131AB0), an N64 polygon budget:
//   - more than 10 dead *spawned* chrs (hidden2 & CHRH2FLAG_SPAWNED, +402 & 0x80):
//     a random one fades at once (the XBLA's 0x82131DD0 block);
//   - corpses on screen beyond 5 minus the living ones on screen fade at once, and
//     with 2 or more on screen a random one is marked to vanish once off screen;
//   - with 5 or more off screen a random one is marked to vanish (0x82131E9C on).
// With Bodies Stay on, two hooks skip those blocks (0x82131DD0 -> 0x82131E44, the
// loop's next chr; 0x82131E9C -> 0x82132054, the function's end). What is left
// still frees bodies when the game needs them: chr_spawn_at_coord (sub_8211E4D0)
// reaps a corpse when the chr slots run out (reinforcements keep coming), the
// vertex store reaps off-screen corpses when it runs out, and scripts that fade a
// corpse still do. Only outside Combat Simulator and network play: a simulant's
// corpse is the simulant itself (chr_tick_dead respawns it from the same chrdata),
// and the skipped blocks call the game's random(), so a network PC that skipped
// them would draw different numbers from the others.
//
// Start Armed (pd_start_armed, Combat Simulator > Game Setup > Options). Everyone
// spawns holding the match's first weapon - the first of its six weapon slots
// (g_MpSetup.weapons, 0x826418B0) holding a gun or a throwable, not an empty slot,
// the shield or a gadget - with the ammo an ammo crate at that slot holds
// (g_MpWeapons priammoqty / secammoqty, 0x825DC8E8, 10-byte rows). Players: in
// player_spawn's multiplayer path (sub_820FAD60, 0x820FB3A4, before the defaults are
// equipped) inv_give_single_weapon (sub_82107108) and bgun_set_ammo_quantity
// (sub_8217D528), then the right hand is equipped with it instead of the default
// (0x820FB3C0, r4). Simulants: at the end of bot_spawn (sub_820C2890, 0x820C29C8)
// botinv_give_single_weapon (sub_820CB078), botact_give_ammo_by_type (sub_820CCDD0)
// and botinv_switch_to_weapon (sub_820CBC58). The choice travels in the match
// setup: bit kStartArmedBit of g_MpSetup.options, which the game's own option rows
// use (the XBLA's highest is 0x00400000, Auto-Equip Gun). On this PC, or when this
// PC hosts, the bit follows the setting; a PC that joined another's match uses the
// bit as the host's setup brought it.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "generated/default/perfect_dark_init.h"
#include <rex/cvar.h>
#include <rex/kernel/xam/netplay.h>
#include <rex/logging/api.h>
#include <rex/system/kernel_state.h>
#include <rex/system/thread_state.h>

REXCVAR_DEFINE_BOOL(pd_bodies_stay, false, "PerfectDark",
                    "Bodies Stay: in solo missions and co-op, bodies stay where they fell instead of fading "
                    "(the game still clears some when it needs the room)");
REXCVAR_DEFINE_BOOL(pd_start_armed, false, "PerfectDark",
                    "Start Armed: in Combat Simulator, players and simulants spawn holding the match's first "
                    "weapon, with an ammo crate's worth of ammo");

namespace {

constexpr uint32_t kGVars = 0x82648BF8;
constexpr uint32_t kCurrentPlayer = kGVars + 1188;       // g_Vars.currentplayer
constexpr uint32_t kNormMpRunning = kGVars + 1336;       // g_Vars.normmplayerisrunning
constexpr uint32_t kNetMatchClock = kGVars + 0x731;      // byte: a network match's clock is running
constexpr uint32_t kStageNum = 0x826492E0;               // the stage being played (as pd_n64_models.cpp)
constexpr uint32_t kChrSlots = 0x8262A070;               // g_ChrSlots (pointer)
constexpr uint32_t kNumChrSlots = 0x8262A074;            // g_NumChrSlots
constexpr uint32_t kChrSize = 884;
constexpr uint32_t kMpSetup = 0x82641898;
constexpr uint32_t kMpOptions = kMpSetup + 12;
constexpr uint32_t kMpWeaponSlots = kMpSetup + 24;
constexpr uint32_t kMpWeapons = 0x825DC8E8;  // struct mpweapon[], 10 bytes a row
constexpr uint32_t kMpWeaponRows = 64;       // a safe bound for the table's index
constexpr uint32_t kStartArmedBit = 0x01000000;
// The Combat Simulator's lock type (the decomp's g_BossFile.locktype, a byte): 5 = MPLOCKTYPE_CHALLENGE
// while a challenge is the setup. The game's own menus test it (sub_821D9BC0, sub_821D9C38). Not
// challengeIsLoaded's pointer (0x826382F4): the game clears that again before the match starts.
constexpr uint32_t kMpLockType = 0x826414E8;
constexpr uint8_t kLockChallenge = 5;
bool ChallengeLoaded(const uint8_t* base) { return base[kMpLockType] == kLockChallenge; }

// chrdata (the N64's layout up to here)
constexpr uint32_t kChrActionType = 7;   // s8: 4 ACT_DIE, 5 ACT_DEAD, 31 ACT_DRUGGEDKO
constexpr uint32_t kChrFadeAlpha = 12;
constexpr uint32_t kChrHidden = 20;
constexpr uint32_t kChrProp = 28;
constexpr uint32_t kChrModel = 32;
constexpr uint32_t kChrFadeNow = 44;
constexpr uint32_t kChrFadeWhenInvis = 48;
constexpr uint32_t kChrFadeTimer = 56;
constexpr uint32_t kChrHidden2 = 402;    // u16
constexpr uint32_t kChrAibot = 724;
constexpr uint32_t kPlayerProp = 188;    // player -> prop

uint8_t* GuestBase() { return rex::system::kernel_state()->memory()->virtual_membase(); }
PPCContext& LiveContext() { return *rex::runtime::ThreadState::Get()->context(); }

uint32_t Rd32(const uint8_t* base, uint32_t a) {
  uint32_t v;
  std::memcpy(&v, base + a, 4);
  return __builtin_bswap32(v);
}
uint16_t Rd16(const uint8_t* base, uint32_t a) {
  uint16_t v;
  std::memcpy(&v, base + a, 2);
  return __builtin_bswap16(v);
}
float RdF(const uint8_t* base, uint32_t a) {
  const uint32_t u = Rd32(base, a);
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}
void Wr32(uint8_t* base, uint32_t a, uint32_t v) {
  v = __builtin_bswap32(v);
  std::memcpy(base + a, &v, 4);
}
void WrF(uint8_t* base, uint32_t a, float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  Wr32(base, a, u);
}
bool Plausible(uint32_t p) { return p >= 0x40000000u && p < 0xA0000000u; }

bool InNetworkPlay(const uint8_t* base) {
  namespace netplay = rex::kernel::xam::netplay;
  return base[kNetMatchClock] != 0 || netplay::IsHostingSession() || netplay::IsJoinedSession();
}

// ---- Start Armed -------------------------------------------------------------------

struct SpawnWeapon {
  uint32_t row = 0;       // g_MpWeapons index
  uint32_t weapon = 0;    // weaponnum
  int32_t pri_type = 0, pri_qty = 0, sec_type = 0, sec_qty = 0;
};

// Items that are not something to start a fight holding (WEAPON_* numbers).
bool HoldableAtSpawn(uint32_t weapon) {
  switch (weapon) {
    case 0x00:  // none
    case 0x01:  // unarmed
    case 0x23:  // combat boost
    case 0x2F:  // X-ray scanner
    case 0x31:  // cloaking device
    case 0x5B:  // shield
    case 0x5C:  // disabled slot
      return false;
    default:
      return weapon < 0x5D;
  }
}

// The match's first weapon: its first weapon slot holding something to fight with.
bool FirstWeapon(const uint8_t* base, SpawnWeapon* out) {
  for (uint32_t slot = 0; slot < 6; ++slot) {
    const uint32_t row = base[kMpWeaponSlots + slot];
    if (row >= kMpWeaponRows) continue;
    const uint32_t entry = kMpWeapons + row * 10;
    const uint32_t weapon = base[entry];
    if (!HoldableAtSpawn(weapon)) continue;
    out->row = row;
    out->weapon = weapon;
    out->pri_type = int8_t(base[entry + 1]);
    out->pri_qty = base[entry + 2];
    out->sec_type = int8_t(base[entry + 3]);
    out->sec_qty = base[entry + 4];
    return true;
  }
  return false;
}

std::atomic<uint32_t> player_spawn_weapon{0};  // set by the spawn hook, used by the equip hook
uint32_t logged_player_stage = 0xFFFFFFFF, logged_bot_stage = 0xFFFFFFFF;
int logged_spawns = 0;  // spawn lines logged this stage (at most 40)

// ---- Test pipe requests (done on the game thread) ---------------------------------

std::mutex test_mutex;
int test_kills = 0;          // kill this many of the nearest living chrs (test only)
int test_kill_mode = 0;      // 0 chrs without an aibot (guards), 1 simulants, 2 the current player, 3 guards on
                             // screen, 4 guards on screen that saw the player in the last 2 s (in plain view),
                             // 5 spawned guards (reinforcements: hidden2 & CHRH2FLAG_SPAWNED)
uint32_t test_scratch = 0;   // guest: a vector and a position for the damage call

}  // namespace

// The effective Start Armed of the match being set up or played: the setup's option bit,
// on every PC. A joined PC's bit is the host's (it came with the host's setup); on this PC
// or the host, PdStartArmedTick keeps it equal to the setting. Every PC going by the same
// word keeps them in step even if the host's setting and bit ever differ for a moment.
// Challenges stay stock (the user's choice, as Dabs Mod): no Start Armed while one is loaded.
bool PdStartArmedActive() {
  const uint8_t* base = GuestBase();
  return (Rd32(base, kMpOptions) & kStartArmedBit) != 0 && !ChallengeLoaded(base);
}

// Once a game frame, on the game thread (osGetCount, before the frame's spawns): unless
// this PC joined someone else's match, the setup's option bit follows the setting, so a
// match this PC hosts carries it to the others. On the game thread so it never races the
// game's own writes of the options word (its option rows, a setup loaded).
void PdStartArmedTick() {
  if (rex::kernel::xam::netplay::IsJoinedSession()) return;
  uint8_t* base = GuestBase();
  const uint32_t options = Rd32(base, kMpOptions);
  const bool on = REXCVAR_GET(pd_start_armed) && !ChallengeLoaded(base);  // challenges: always off
  const uint32_t want = on ? (options | kStartArmedBit) : (options & ~kStartArmedBit);
  if (want != options) Wr32(base, kMpOptions, want);
}

// The menu row (Combat Simulator Options).
bool PdStartArmedMenuGet() { return PdStartArmedActive(); }
void PdStartArmedMenuSet(bool on) {
  if (rex::kernel::xam::netplay::IsJoinedSession()) return;  // the host decides
  rex::cvar::SetFlagByName("pd_start_armed", on ? "true" : "false");
  PdStartArmedTick();
}

// player_spawn, multiplayer, not the counter-operative (0x820FB3A4): give the first
// weapon and its ammo to g_Vars.currentplayer before the hands are equipped.
void PdStartArmedPlayerSpawn() {
  player_spawn_weapon = 0;
  uint8_t* base = GuestBase();
  if (!Rd32(base, kNormMpRunning) || !PdStartArmedActive()) return;
  SpawnWeapon w;
  if (!FirstWeapon(base, &w)) return;
  const PPCContext& live = LiveContext();
  PPCContext ctx = live;
  ctx.r3.u64 = w.weapon;
  sub_82107108(ctx, base);  // inv_give_single_weapon
  for (const auto& [type, qty] : {std::pair{w.pri_type, w.pri_qty}, std::pair{w.sec_type, w.sec_qty}}) {
    if (type <= 0 || qty <= 0) continue;
    ctx = live;
    ctx.r3.u64 = uint32_t(type);
    ctx.r4.u64 = uint32_t(qty);
    sub_8217D528(ctx, base);  // bgun_set_ammo_quantity (clamped to the type's capacity)
  }
  player_spawn_weapon = w.weapon;
  const uint32_t stage = Rd32(base, kStageNum);
  if (stage != logged_player_stage) {
    logged_player_stage = stage;
    logged_spawns = 0;
  }
  if (logged_spawns < 40) {
    ++logged_spawns;
    REXLOG_INFO("[dabs] start armed: player {:08X} spawns with weapon {:02X} (mpweapon {}, ammo type {} x{}, {} x{})",
                Rd32(base, kCurrentPlayer), w.weapon, w.row, w.pri_type, w.pri_qty, w.sec_type, w.sec_qty);
  }
}

// The right hand's weapon at that spawn: the first weapon when one was given.
uint32_t PdStartArmedRightHand(uint32_t default_weapon) {
  const uint32_t w = player_spawn_weapon.exchange(0);
  return w ? w : default_weapon;
}

// bot_spawn's end (0x820C29C8, chr in r31): a simulant gets the first weapon too.
void PdStartArmedBotSpawn(uint32_t chr) {
  uint8_t* base = GuestBase();
  if (!chr || !Rd32(base, kNormMpRunning) || !PdStartArmedActive()) return;
  const uint32_t aibot = Rd32(base, chr + kChrAibot);
  if (!aibot) return;
  SpawnWeapon w;
  if (!FirstWeapon(base, &w)) return;
  const PPCContext& live = LiveContext();
  PPCContext ctx = live;
  ctx.r3.u64 = chr;
  ctx.r4.u64 = w.weapon;
  sub_820CB078(ctx, base);  // botinv_give_single_weapon
  for (const auto& [type, qty] : {std::pair{w.pri_type, w.pri_qty}, std::pair{w.sec_type, w.sec_qty}}) {
    if (type <= 0 || qty <= 0) continue;
    ctx = live;
    ctx.r3.u64 = aibot;
    ctx.r4.u64 = uint32_t(type);
    ctx.r5.u64 = uint32_t(qty);
    sub_820CCDD0(ctx, base);  // botact_give_ammo_by_type
  }
  ctx = live;
  ctx.r3.u64 = chr;
  ctx.r4.u64 = w.weapon;
  ctx.r5.u64 = 0;  // FUNC_PRIMARY
  sub_820CBC58(ctx, base);  // botinv_switch_to_weapon
  const uint32_t stage = Rd32(base, kStageNum);
  if (stage != logged_bot_stage) {
    logged_bot_stage = stage;
    logged_spawns = 0;
  }
  if (logged_spawns < 40) {
    ++logged_spawns;
    const uint32_t held = Rd32(base, aibot + 32);  // aibot->weaponnum
    const uint32_t ammo = Plausible(Rd32(base, aibot + 28)) && w.pri_type > 0
                              ? Rd32(base, Rd32(base, aibot + 28) + uint32_t(w.pri_type) * 4)
                              : 0;
    REXLOG_INFO("[dabs] start armed: simulant chr {:08X} spawns holding weapon {:02X} ({} rounds held; given {:02X})",
                chr, held, ammo, w.weapon);
  }
}

// ---- Bodies Stay -------------------------------------------------------------------

bool PdBodiesStayActive() {
  if (!REXCVAR_GET(pd_bodies_stay)) return false;
  const uint8_t* base = GuestBase();
  return Rd32(base, kNormMpRunning) == 0 && !InNetworkPlay(base);
}

void PdDabsGameThreadTick();

// The same, as worked out by the last frame's corpse hook: the spawned-body hook runs once
// per dead spawned chr each frame, so it does not ask the network layer every time.
namespace {
std::atomic<bool> bodies_stay_now{false};
}
bool PdBodiesStayThisFrame() { return bodies_stay_now.load(std::memory_order_relaxed); }

// Room for reinforcements. chr_spawn_at_coord refuses a spawn when one chr slot or less is
// free (it reaps a body for the next try instead), and level scripts often do not try a
// refused spawn again: in Chicago's alarm waves, with every body kept, the last guard of a
// wave was never spawned (DABS-NOTES.md). So while fewer than kReserveSlots slots are free,
// the body out of view the longest is made to vanish once out of view (fadewheninvis, as the
// game's own budget does; it goes 120 ticks after it was last seen), one at a time; with every
// body in view one of them fades instead. A marked body the player keeps in view never goes,
// so then another body out of view is marked as well, and with kCriticalSlots or fewer free
// the marked one fades where it is. Stock kept 10+ slots free in the levels tested.
namespace {
constexpr int kReserveSlots = 6;
constexpr int kCriticalSlots = 3;  // a spawn is refused at 1 free; a wave is usually 4
int room_logged = 0;
}
void PdBodiesStayKeepRoom() {
  uint8_t* base = GuestBase();
  const uint32_t slots = Rd32(base, kChrSlots);
  const uint32_t n = Rd32(base, kNumChrSlots);
  if (!Plausible(slots) || n == 0 || n > 512) return;
  int free_slots = 0;
  bool going = false;           // a body already fading or hidden: it frees its slot soon
  bool marked_unseen = false;   // a body marked to vanish, out of view: it goes within 120 ticks
  uint32_t marked_seen = 0;     // a body marked to vanish that is in view (it stays while seen)
  uint32_t pick = 0, pick_seen = 0;
  int32_t pick_invis = -1;
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t chr = slots + i * kChrSize;
    if (Rd16(base, chr) >= 0x8000) {
      ++free_slots;
      continue;
    }
    const int8_t action = int8_t(base[chr + kChrActionType]);
    if (action != 5 || !Rd32(base, chr + kChrModel) || Rd32(base, chr + kChrAibot)) continue;
    const uint32_t prop = Rd32(base, chr + kChrProp);
    const bool in_view = Plausible(prop) && (base[prop + 1] & 0x80) != 0;
    if (Rd32(base, chr + kChrFadeNow) || int32_t(Rd32(base, chr + kChrFadeTimer)) >= 0 ||
        (Rd32(base, chr + kChrHidden) & 0x20)) {
      going = true;
      continue;
    }
    if (Rd32(base, chr + kChrFadeWhenInvis)) {
      if (in_view)
        marked_seen = chr;
      else
        marked_unseen = true;
      continue;
    }
    const int32_t invis = int32_t(Rd32(base, chr + 52));  // act_dead.invistimer60
    if (!in_view && invis > pick_invis) {
      pick_invis = invis;
      pick = chr;
    }
    if (in_view && !pick_seen) pick_seen = chr;
  }
  if (free_slots >= kReserveSlots || going || marked_unseen) return;
  uint32_t chr = 0;
  bool fade_now = false;
  if (marked_seen) {
    if (free_slots <= kCriticalSlots) {
      chr = marked_seen;
      fade_now = true;
    } else {
      chr = pick;  // another one out of view, if there is one
    }
  } else if (pick) {
    chr = pick;
  } else if (pick_seen) {
    chr = pick_seen;
    fade_now = true;
  }
  if (!chr) return;
  Wr32(base, chr + (fade_now ? kChrFadeNow : kChrFadeWhenInvis), 1);
  if (room_logged < 20) {
    ++room_logged;
    REXLOG_INFO("[dabs] bodies stay: {} chr slots free, body chr {} {} to make room", free_slots,
                int16_t(Rd16(base, chr)), fade_now ? "fades" : "vanishes once out of view");
  }
}

bool PdBodiesStayCorpseHook() {
  PdDabsGameThreadTick();
  const bool on = PdBodiesStayActive();
  bodies_stay_now.store(on, std::memory_order_relaxed);
  if (on) PdBodiesStayKeepRoom();
  return on;
}

// Test pipe: "killchrs <n>" asks for the n nearest living chrs to be killed on the game
// thread (an explosion's damage, chr_damage_by_explosion), "chrs" logs the bodies.
void PdDabsRequestKills(int count, int mode) {
  std::lock_guard<std::mutex> lock(test_mutex);
  test_kills = count;
  test_kill_mode = mode;
}

void PdDabsTestScratch(uint32_t address) { test_scratch = address; }

// On the game thread, once a frame (chra_tick_bg, before the corpse bookkeeping).
void PdDabsGameThreadTick() {
  int kills = 0, mode = 0;
  {
    std::lock_guard<std::mutex> lock(test_mutex);
    kills = test_kills;
    mode = test_kill_mode;
    test_kills = 0;
  }
  if (kills <= 0 || !test_scratch) return;
  uint8_t* base = GuestBase();
  const uint32_t player = Rd32(base, kCurrentPlayer);
  const uint32_t pprop = Plausible(player) ? Rd32(base, player + kPlayerProp) : 0;
  if (!Plausible(pprop)) return;
  const float px = RdF(base, pprop + 8), py = RdF(base, pprop + 12), pz = RdF(base, pprop + 16);
  const uint32_t slots = Rd32(base, kChrSlots);
  const uint32_t n = Rd32(base, kNumChrSlots);
  std::vector<std::pair<float, uint32_t>> living;
  if (mode == 2) {
    const uint32_t chr = Rd32(base, pprop + 4);  // prop->chr
    if (Plausible(chr)) living.push_back({0.0f, chr});
  }
  for (uint32_t i = 0; mode != 2 && Plausible(slots) && i < n && i < 512; ++i) {
    const uint32_t chr = slots + i * kChrSize;
    if (Rd16(base, chr) >= 0x8000) continue;  // chrnum < 0: free slot
    const uint32_t prop = Rd32(base, chr + kChrProp);
    if (!Plausible(prop) || !Rd32(base, chr + kChrModel) || prop == pprop) continue;
    if ((Rd32(base, chr + kChrAibot) != 0) != (mode == 1)) continue;
    if ((mode == 3 || mode == 4) && !(base[prop + 1] & 0x80)) continue;  // PROPFLAG_ONANYSCREENPREVTICK
    if (mode == 5 && !(Rd16(base, chr + kChrHidden2) & 0x80)) continue;
    if (mode == 4) {
      // lastseetarget60 / lastvisibletarget60 (+224 / +228) against g_Vars.lvframe60 (+8)
      const int32_t seen = std::max(int32_t(Rd32(base, chr + 224)), int32_t(Rd32(base, chr + 228)));
      if (seen <= 0 || int32_t(Rd32(base, kGVars + 8)) - seen > 120) continue;
    }
    const int8_t action = int8_t(base[chr + kChrActionType]);
    if (action == 4 || action == 5 || action == 31) continue;
    if (!(base[prop + 1] & 0x04)) continue;  // PROPFLAG_ENABLED
    const float dx = RdF(base, prop + 8) - px, dy = RdF(base, prop + 12) - py, dz = RdF(base, prop + 16) - pz;
    living.push_back({dx * dx + dy * dy + dz * dz, chr});
  }
  std::sort(living.begin(), living.end());
  int done = 0;
  const PPCContext& live = LiveContext();
  for (const auto& [dist2, chr] : living) {
    if (done >= kills) break;
    const uint32_t prop = Rd32(base, chr + kChrProp);
    WrF(base, test_scratch + 0, 0.0f);   // vector: the push
    WrF(base, test_scratch + 4, 0.0f);
    WrF(base, test_scratch + 8, 1.0f);
    PPCContext ctx = live;
    ctx.r3.u64 = chr;
    ctx.f1.f64 = 40.0;  // enough for a guard; more throws the body across the room
    ctx.r4.u64 = uint64_t(int64_t(-1));
    ctx.r5.u64 = test_scratch;
    ctx.r6.u64 = pprop;
    ctx.r7.u64 = prop + 8;  // explosion position: the chr's own
    sub_8212DF58(ctx, base);  // chr_damage_by_explosion
    REXLOG_INFO("[dabs] test: killed chr {:08X} (chrnum {}) at {:.0f} units", chr, int16_t(Rd16(base, chr)),
                std::sqrt(dist2));
    ++done;
  }
  REXLOG_INFO("[dabs] test: {} of {} kills done ({} living chrs)", done, kills, living.size());
}

// Test pipe: "lookat <chrnum|near|last> [+deg]" turns the current player's view to a chr
// (vv_theta = player +0x14C, vv_verta = +0x15C; the look direction is (-sin theta, cos theta)
// as in the decomp's bondmove), "near" = the nearest living guard; +deg turns further.
namespace {
int32_t last_lookat = -1;
float last_x = 0.0f, last_y = 0.0f, last_z = 0.0f;  // where that chr was last looked at ("lastpos")
bool last_valid = false;
}
void PdDabsLookAt(const std::string& which, float extra_deg, bool mirror) {
  uint8_t* base = GuestBase();
  const uint32_t player = Rd32(base, kCurrentPlayer);
  const uint32_t pprop = Plausible(player) ? Rd32(base, player + kPlayerProp) : 0;
  if (!Plausible(pprop)) return;
  const float px = RdF(base, pprop + 8), py = RdF(base, pprop + 12), pz = RdF(base, pprop + 16);
  if (which.rfind("pt:", 0) == 0) {  // "pt:x,z": face that place (a test walks there in short steps)
    float tx = 0.0f, tz = 0.0f;
    std::sscanf(which.c_str() + 3, "%f,%f", &tx, &tz);
    const float dx = tx - px, dz = tz - pz;
    float theta = std::atan2(-dx, dz) * 57.29578f;
    if (theta < 0.0f) theta += 360.0f;
    WrF(base, player + 0x14C, theta);
    WrF(base, player + 0x15C, 0.0f);
    REXLOG_INFO("[dabs] test: pt {:.0f} {:.0f}: player at {:.0f} {:.0f} {:.0f}, {:.0f} units away, theta {:.1f}", tx, tz, px, py,
                pz, std::sqrt(dx * dx + dz * dz), theta);
    return;
  }
  if (which == "devices") {  // "devices <mask>": the player's active devices (player+196: 1 night vision, 8 IR scanner)
    const uint32_t was = Rd32(base, player + 196);
    Wr32(base, player + 196, uint32_t(extra_deg));
    REXLOG_INFO("[dabs] test: devices {:X} (were {:X})", uint32_t(extra_deg), was);
    return;
  }
  if (which == "theta" || which == "where") {  // "theta <deg>": face that heading; "where": log the place only
    if (which == "theta") {
      WrF(base, player + 0x14C, std::fmod(std::fmod(extra_deg, 360.0f) + 360.0f, 360.0f));
      WrF(base, player + 0x15C, 0.0f);
    }
    REXLOG_INFO("[dabs] test: {} {:.1f}: player at {:.0f} {:.0f} {:.0f}, theta {:.1f}", which, extra_deg, px, py, pz,
                RdF(base, player + 0x14C));
    return;
  }
  if (which.rfind("objt", 0) == 0) {
    // "objt<type>.<n> [pitch]" (issue #45): the objects of that obj type (6 = security camera) on the
    // active prop list, nearest first, each with its state (struct defaultobj as the N64's: flags +8,
    // flags2 +0xC, flags3 +0x10, hidden +0x40, damage / maxdamage +0x4C / +0x4E, hidden2 +2), and the
    // n-th faced, pitch included (+ the given degrees); n < 0 only logs.
    int type = 0, nth = -1;
    float dtheta_extra = 0.0f;  // "objt6.0,<deg>": that much more heading (aim sweeps)
    std::sscanf(which.c_str() + 4, "%d.%d", &type, &nth);
    if (const size_t comma = which.find(','); comma != std::string::npos) dtheta_extra = float(std::atof(which.c_str() + comma + 1));
    int list_off = -1;
    auto reaches = [&](uint32_t head) {
      int k = 0;
      for (uint32_t q = head; Plausible(q) && k < 4000; q = Rd32(base, q + 0x20), ++k)
        if (q == pprop) return true;
      return false;
    };
    for (int off = 0x300; off < 0x1000 && list_off < 0; off += 4)
      if (Plausible(Rd32(base, kGVars + off)) && reaches(Rd32(base, kGVars + off))) list_off = off;
    std::vector<std::pair<float, uint32_t>> found;
    std::map<int, int> histogram;  // "objt0": how many of each obj type
    uint32_t p = list_off >= 0 ? Rd32(base, kGVars + list_off) : 0;
    for (int k = 0; Plausible(p) && k < 4000; ++k, p = Rd32(base, p + 0x20)) {
      if (base[p] != 1) continue;
      const uint32_t obj = Rd32(base, p + 4);
      if (Plausible(obj)) ++histogram[base[obj + 3]];
      if (!Plausible(obj) || base[obj + 3] != type) continue;
      const float dx = RdF(base, p + 8) - px, dy = RdF(base, p + 12) - py, dz = RdF(base, p + 16) - pz;
      found.emplace_back(std::sqrt(dx * dx + dy * dy + dz * dz), p);
    }
    std::sort(found.begin(), found.end());
    if (type == 0) {
      std::string h;
      for (const auto& [t, count] : histogram) h += fmt::format(" {:02X}:{}", t, count);
      REXLOG_INFO("[dabs] test: objt types on the active list:{}", h);
    }
    REXLOG_INFO("[dabs] test: objt {}: {} on the active list, player at {:.0f} {:.0f} {:.0f}", type, found.size(), px, py, pz);
    for (size_t i = 0; i < found.size() && i < 12; ++i) {
      const uint32_t q = found[i].second, obj = Rd32(base, q + 4);
      REXLOG_INFO("[dabs] test:   obj {} at {:.0f} units: {:.1f} {:.1f} {:.1f}, prop {:08X} flags {:02X}, obj {:08X} model {:08X} "
                  "flags {:08X} {:08X} {:08X} hidden {:08X} hidden2 {:02X} damage {} / {}",
                  i, found[i].first, RdF(base, q + 8), RdF(base, q + 12), RdF(base, q + 16), q, base[q + 1], obj,
                  Rd32(base, obj + 0x18), Rd32(base, obj + 8), Rd32(base, obj + 0xC), Rd32(base, obj + 0x10),
                  Rd32(base, obj + 0x40), base[obj + 2], int16_t(Rd16(base, obj + 0x4C)), int16_t(Rd16(base, obj + 0x4E)));
    }
    if (nth < 0 || size_t(nth) >= found.size()) return;
    const uint32_t q = found[size_t(nth)].second;
    const float dx = RdF(base, q + 8) - px, dy = RdF(base, q + 12) - py, dz = RdF(base, q + 16) - pz;
    float theta = std::atan2(-dx, dz) * 57.29578f + dtheta_extra;
    while (theta < 0.0f) theta += 360.0f;
    while (theta >= 360.0f) theta -= 360.0f;
    const float verta = std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * 57.29578f + extra_deg;
    WrF(base, player + 0x14C, theta);
    WrF(base, player + 0x15C, std::clamp(verta, -89.0f, 89.0f));
    REXLOG_INFO("[dabs] test: objt {} {} at {:.0f} units (dy {:.0f}): theta {:.1f}, verta {:.1f}", type, nth, found[size_t(nth)].first,
                dy, theta, verta);
    return;
  }
  if (which.rfind("door", 0) == 0) {
    // "door[n]": the n-th nearest door prop (PROPTYPE_DOOR 2) on g_Vars' active prop list (found as
    // FrameScriptSnapshot finds it: the first word from g_Vars+0x300 whose list, next at +0x20,
    // reaches the player's prop). Issue #36 tests: the doors' edges in the in-between pictures.
    static int list_off = -1;
    auto reaches = [&](uint32_t head) {
      int k = 0;
      for (uint32_t q = head; Plausible(q) && k < 4000; q = Rd32(base, q + 0x20), ++k)
        if (q == pprop) return true;
      return false;
    };
    for (int off = 0x300; off < 0x1000 && list_off < 0; off += 4)
      if (Plausible(Rd32(base, kGVars + off)) && reaches(Rd32(base, kGVars + off))) list_off = off;
    std::vector<std::pair<float, uint32_t>> doors;
    uint32_t types[16] = {};
    const bool objs = which.rfind("doorobj", 0) == 0;  // "doorobj": the nearest objects instead (type 1, obj type logged)
    uint32_t p = list_off >= 0 ? Rd32(base, kGVars + list_off) : 0;
    for (int k = 0; Plausible(p) && k < 4000; ++k, p = Rd32(base, p + 0x20)) {
      ++types[base[p] & 15];
      if (base[p] != (objs ? 1 : 2)) continue;
      const float dx = RdF(base, p + 8) - px, dy = RdF(base, p + 12) - py, dz = RdF(base, p + 16) - pz;
      doors.emplace_back(std::sqrt(dx * dx + dy * dy + dz * dz), p);
    }
    std::sort(doors.begin(), doors.end());
    REXLOG_INFO("[dabs] test: lookat door: list at g_Vars+0x{:X}, prop types 1-8: {} {} {} {} {} {} {} {}, {} doors; "
                "player at {:.0f} {:.0f} {:.0f}",
                list_off, types[1], types[2], types[3], types[4], types[5], types[6], types[7], types[8], doors.size(), px,
                py, pz);
    for (size_t i = 0; i < doors.size() && i < (objs ? 40u : which == "doorall" ? 64u : 8u); ++i) {
      const uint32_t obj = Rd32(base, doors[i].second + 4);
      // (a door: the N64's struct doorobj - maxfrac +0x5C, doorflags +0x70, doortype +0x72, keyflags +0x74, frac +0x7C,
      // mode +0x84; doorflags bit 4 = the 360's cut at the wall pocket, user clip plane 0: issue #36)
      const bool door = !objs && Plausible(obj) && base[obj + 3] == 1;
      REXLOG_INFO("[dabs] test:   {} {} at {:.0f} units: {:.0f} {:.0f} {:.0f}, obj type {:02X} at {:08X}{}", objs ? "obj" : "door",
                  i, doors[i].first, RdF(base, doors[i].second + 8), RdF(base, doors[i].second + 12),
                  RdF(base, doors[i].second + 16), Plausible(obj) ? base[obj + 3] : 0xFFu, obj,
                  door ? fmt::format(": doortype {} maxfrac {:.1f} keyflags {:X} frac {:.2f} mode {} doorflags {:04X}{}",
                                     (base[obj + 0x72] << 8) | base[obj + 0x73], RdF(base, obj + 0x5C), Rd32(base, obj + 0x74),
                                     RdF(base, obj + 0x7C), int(int8_t(base[obj + 0x84])), Rd16(base, obj + 0x70),
                                     (Rd16(base, obj + 0x70) & 4) ? " (cut)" : "")
                       : std::string());
    }
    const size_t nth = size_t(std::max(0, std::atoi(which.c_str() + (objs ? 7 : 4))));
    if (nth >= doors.size()) return;
    last_x = RdF(base, doors[nth].second + 8);
    last_y = RdF(base, doors[nth].second + 12);
    last_z = RdF(base, doors[nth].second + 16);
    const float dx = last_x - px, dz = last_z - pz;
    float theta = std::atan2(-dx, dz) * 57.29578f + extra_deg;
    while (theta < 0.0f) theta += 360.0f;
    while (theta >= 360.0f) theta -= 360.0f;
    WrF(base, player + 0x14C, theta);
    WrF(base, player + 0x15C, 0.0f);
    REXLOG_INFO("[dabs] test: lookat door {} at {:.0f} units: theta {:.1f}", nth, doors[nth].first, theta);
    return;
  }
  const uint32_t slots = Rd32(base, kChrSlots);
  const uint32_t n = Rd32(base, kNumChrSlots);
  int32_t want = which == "last" || which == "lastpos" ? last_lookat : which == "near" ? -1 : std::atoi(which.c_str());
  uint32_t target = 0;
  float best = 1e30f;
  for (uint32_t i = 0; Plausible(slots) && i < n && i < 512; ++i) {
    const uint32_t chr = slots + i * kChrSize;
    const int16_t num = int16_t(Rd16(base, chr));
    const uint32_t prop = Rd32(base, chr + kChrProp);
    if (num < 0 || !Plausible(prop) || !Rd32(base, chr + kChrModel) || prop == pprop) continue;
    if (want >= 0) {
      if (num == want) target = chr;
      continue;
    }
    const int8_t action = int8_t(base[chr + kChrActionType]);
    if (Rd32(base, chr + kChrAibot) || action == 4 || action == 5 || action == 31) continue;
    const float dx = RdF(base, prop + 8) - px, dz = RdF(base, prop + 16) - pz;
    if (dx * dx + dz * dz < best) {
      best = dx * dx + dz * dz;
      target = chr;
    }
  }
  if (which == "lastpos") {
    // Where the last chr looked at was then, whether or not it is still there.
    if (!last_valid) return;
  } else if (!target) {
    REXLOG_INFO("[dabs] test: lookat {}: no such chr", which);
    return;
  } else {
    last_lookat = int16_t(Rd16(base, target));
    const uint32_t tprop = Rd32(base, target + kChrProp);
    last_x = RdF(base, tprop + 8);
    last_y = RdF(base, tprop + 12);
    last_z = RdF(base, tprop + 16);
    last_valid = true;
  }
  const float dx = last_x - px, dy = last_y - py, dz = last_z - pz;
  float theta = (mirror ? std::atan2(dx, dz) : std::atan2(-dx, dz)) * 57.29578f + extra_deg;
  while (theta < 0.0f) theta += 360.0f;
  while (theta >= 360.0f) theta -= 360.0f;
  // Pitch from prop height to prop height (the eye's own height above its prop is left out).
  const float verta = std::atan2(dy, std::sqrt(dx * dx + dz * dz)) * 57.29578f;
  const float was_theta = RdF(base, player + 0x14C), was_verta = RdF(base, player + 0x15C);
  WrF(base, player + 0x14C, theta);
  WrF(base, player + 0x15C, std::clamp(verta, -60.0f, 60.0f));
  REXLOG_INFO("[dabs] test: lookat chr {} at {:.0f} units (dy {:.0f}): theta {:.1f} (was {:.1f}), verta {:.1f} (was "
              "{:.1f}){}",
              last_lookat, std::sqrt(dx * dx + dy * dy + dz * dz), dy, theta, was_theta, verta, was_verta,
              mirror ? " (mirrored)" : "");
}

void PdDabsLogChrs(const char* tag) {
  const uint8_t* base = GuestBase();
  const uint32_t slots = Rd32(base, kChrSlots);
  const uint32_t n = Rd32(base, kNumChrSlots);
  int used = 0, alive = 0, dying = 0, dead = 0, ko = 0, fading = 0, deleting = 0, invisible = 0, spawned = 0;
  int alive_seen = 0, dead_seen = 0, in_view = 0;
  const int32_t frame = int32_t(Rd32(base, kGVars + 8));  // g_Vars.lvframe60
  for (uint32_t i = 0; Plausible(slots) && i < n && i < 512; ++i) {
    const uint32_t chr = slots + i * kChrSize;
    if (Rd16(base, chr) >= 0x8000 || !Rd32(base, chr + kChrModel)) continue;
    ++used;
    const int8_t action = int8_t(base[chr + kChrActionType]);
    const uint32_t prop = Rd32(base, chr + kChrProp);
    const bool seen = Plausible(prop) && (base[prop + 1] & 0x80) != 0;
    if (action == 4) {
      ++dying;
    } else if (action == 5 || action == 31) {
      action == 5 ? ++dead : ++ko;
      if (seen) ++dead_seen;
      if (int32_t(Rd32(base, chr + kChrFadeTimer)) >= 0 || Rd32(base, chr + kChrFadeNow)) ++fading;
      if (Rd32(base, chr + kChrFadeWhenInvis)) ++invisible;
      if (Rd32(base, chr + kChrHidden) & 0x20) ++deleting;
      if (Rd16(base, chr + kChrHidden2) & 0x80) ++spawned;
    } else {
      ++alive;
      if (seen) ++alive_seen;
      const int32_t saw = std::max(int32_t(Rd32(base, chr + 224)), int32_t(Rd32(base, chr + 228)));
      if (seen && saw > 0 && frame - saw <= 120) ++in_view;
    }
  }
  REXLOG_INFO("[dabs] chrs {}: stage {:02X}, {} slots, {} in use: {} alive, {} dying, {} dead, {} knocked out "
              "({} fading, {} to vanish off screen, {} deleting, {} spawned); on screen {} alive ({} in plain view), {} dead; bodies stay {}",
              tag, Rd32(base, kStageNum), n, used, alive, dying, dead, ko, fading, invisible, deleting, spawned, alive_seen, in_view, dead_seen,
              PdBodiesStayActive() ? "on" : "off");
}
