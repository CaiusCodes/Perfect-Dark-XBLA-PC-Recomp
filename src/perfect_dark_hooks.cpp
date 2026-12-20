// Perfect Dark XBLA PC Recomp - the codegen hooks named in perfect_dark_config.toml.
//
// The recompiled code is generated from the player's own default.xex, so the port's
// changes to the game cannot be edits to it: each is a hook that ReXGlue's codegen
// calls at a guest address. The registers a hook lists in the config are passed by
// reference; a hook that returns bool decides the config's return or jump. The
// behaviour itself lives in main.cpp and perfect_dark_app.h; these are the glue.

#include "generated/default/perfect_dark_init.h"

#include <cstdint>
#include <cstring>

#include <rex/system/kernel_state.h>
#include <rex/system/thread_state.h>

// main.cpp
bool PdSkipArcadeLogo();
int32_t PdLegalScreenTicks();
bool PdSkipLegalDraw();
bool PdSkipRareLogoDraw();
void PdRareLogoTick(uint8_t* base);
void PdFourJLogoTick(uint8_t* base);
void PdCrouchKeysTick(uint8_t* base);
uint32_t PdTitleNextMode(uint8_t* base, uint32_t mode);
uint32_t PdTitleFilmCount(uint8_t* base, uint32_t count);
bool PdSmoothGameClock();
uint32_t PdOsCountStep(uint32_t real_step);
void PdNoteGameFrame(uint8_t* base);
uint64_t PdTimerMicroseconds(uint64_t ticks);
void PdGpuWaitBackoff();
bool PdIdleSleep();
void PdNetFrameWaitBackoff();
int PdHighFpsRate();
uint32_t PdAudioUpdatePool(uint32_t count);
void PdMusicQueueTickWait();
bool PdMusicSkipRestop(uint8_t* base, uint32_t seqp);
bool PdTitlePromptHidden(uint32_t text_id);
uint32_t PdTitlePromptY(uint32_t text_id, uint32_t y);
uint32_t PdTitlePromptColour(uint32_t colour);
void PdSubtitleDraw(uint8_t* base, uint32_t sp, uint32_t msg, uint32_t& y, uint32_t& colour);
void PdCrosshairStart(int32_t x, int32_t y);
void PdAimBoxStart(int32_t x, int32_t y, int32_t radius);
void PdShieldShimmerTick(uint8_t* base, uint32_t chr);
bool PdCrosshairRect(uint8_t* base, uint32_t gdl, int32_t x1, int32_t y1, int32_t x2, int32_t y2);
bool PdSkipOverexposure(uint8_t* base, uint32_t player);
bool PdMenuSkipScanWanted(uint32_t dialog);
void PdMenuSkipNote(uint32_t item, uint32_t skipped);
bool PdExtraAllCheats();
bool PdExtraAllMultiplayer();
bool PdDefaultAutoAim();
uint32_t PdRoomBrightnessFloor(uint32_t brightness);
bool PdAspect43();
float PdDarkRoomObjectVisibility();
void PdViewBobHold(uint8_t* base, uint32_t sp);
bool PdN64ModelLink(uint8_t* base, uint32_t link, uint32_t model);
void PdNoteFileLoad(uint32_t fileid, uint32_t dst);
// pd_native_gpu.cpp
bool PdN64TextureDrawable(int id);
uint32_t PdN64ModelRwData(uint8_t* base, uint32_t rwdata, uint32_t gdl, uint32_t rodata, uint32_t node);
uint32_t PdN64RomRwData();  // pd_n64_models.cpp
namespace pd::n64tex { bool SkyActive(); bool StarsActive(); }  // pd_n64_textures.cpp
int64_t PdMpUpdateRate();
int64_t PdMpUpdateRateMin();
int64_t PdMpFacingDelayMs();
uint32_t PdNetLocalInput(uint32_t input);
void PdNetLookReceive(uint32_t record, uint32_t input);
void PdNetLookSend(uint32_t input, uint32_t frame);
void PdNetLookApply(uint32_t pad);
void PdMpChooseTrack(PPCContext& ctx, uint8_t* base);
uint32_t PdTextForDisplay(uint32_t text);
bool PdKeepGunFunctions();
bool PdAimSensitivityFactor(uint32_t weapon, double* factor);
void PdLegacyLook(uint8_t* base, uint32_t sp, uint32_t controller);
bool PdLockSightOn();
uint32_t PdSmokePoolSize(uint32_t count);
// pd_dabs.cpp
bool PdBodiesStayThisFrame();
bool PdBodiesStayCorpseHook();
void PdStartArmedTick();
void PdStartArmedPlayerSpawn();
uint32_t PdStartArmedRightHand(uint32_t default_weapon);
void PdStartArmedBotSpawn(uint32_t chr);

namespace {
// The calling guest thread's full context and guest memory, for a hook that needs
// more than its registers.
PPCContext& HookContext() {
  return *rex::runtime::ThreadState::Get()->context();
}
uint8_t* HookBase() {
  return rex::system::kernel_state()->memory()->virtual_membase();
}
uint32_t LoadU32(uint8_t* base, uint32_t address) {
  uint32_t value;
  std::memcpy(&value, base + address, 4);
  return __builtin_bswap32(value);
}
void StoreU8(uint8_t* base, uint32_t address, uint8_t value) {
  base[address] = value;
}
}  // namespace

// ---- Start-up ---------------------------------------------------------------------

bool PdHookSkipArcadeLogo() {
  return PdSkipArcadeLogo();
}

// After titleTickLegal's `cmpwi cr6,r11,180`.
void PdHookLegalScreenCompare(PPCRegister& r11, PPCCRRegister& cr6, PPCXERRegister& xer) {
  cr6.compare<int32_t>(r11.s32, PdLegalScreenTicks(), xer);
}

// Start-up screens (Settings > Start-Up, issue #38; main.cpp). The title drawing's tail calls to
// the Product Identification screen's and the Rare logo's drawing (true returns, the display
// list as it was); the Rare logo's tick (its start); the next title mode where it is applied
// (r11); mode 6's film word (r11).
bool PdHookTitleLegalDraw() {
  return PdSkipLegalDraw();
}
bool PdHookTitleRareDraw() {
  return PdSkipRareLogoDraw();
}
void PdHookTitleRareTick() {
  PdRareLogoTick(HookBase());
}
// Crouch Keys (issue #44): sub_821044B8, before `lwz r9,104(r30)` (the left stick's click count).
void PdHookCrouchKeys() {
  PdCrouchKeysTick(HookBase());
}
void PdHookTitleFourJTick() {
  PdFourJLogoTick(HookBase());
}
void PdHookTitleNextMode(PPCRegister& r11) {
  r11.u64 = PdTitleNextMode(HookBase(), r11.u32);
}
void PdHookTitleFilmCount(PPCRegister& r11) {
  r11.u64 = PdTitleFilmCount(HookBase(), r11.u32);
}

// ---- Game clock and CPU use -------------------------------------------------------

// osGetCount after `lwz r11,92(r1)` (r11 = the counter units since the last call).
// True jumps to 0x8224FC44 with r11 = the new total, as the game's own path does.
bool PdHookOsGetCount(PPCRegister& r9, PPCRegister& r10, PPCRegister& r11) {
  uint8_t* base = HookBase();
  PdNoteGameFrame(base);
  PdStartArmedTick();  // pd_dabs.cpp: the setup's Start Armed bit, on the game thread
  if (!PdSmoothGameClock()) return false;
  r9.s64 = -2107310080;  // 0x82650000
  r11.u64 = PdOsCountStep(r11.u32);
  r10.u64 = LoadU32(base, r9.u32 + 8340);
  r11.u64 = r10.u64 + r11.u64;
  return true;
}

void PdHookTimerR3FromR9(PPCRegister& r3, PPCRegister& r9) {
  r3.u64 = PdTimerMicroseconds(r9.u64);
}
void PdHookTimerR7FromR9(PPCRegister& r7, PPCRegister& r9) {
  r7.u64 = PdTimerMicroseconds(r9.u64);
}
void PdHookTimerR3FromR10(PPCRegister& r3, PPCRegister& r10) {
  r3.u64 = PdTimerMicroseconds(r10.u64);
}

void PdHookAudioUpdatePool(PPCRegister& r11) {
  r11.u64 = PdAudioUpdatePool(r11.u32);
}

// Defection's intro music wait (pd_music_loop_fix, main.cpp): before configure_environment's
// AIENVCMD_TICKMUSICQUEUE tick (`bl musicTickEvents`), and before the play-event handler's
// `bl` to stop a busy music player (r3 = the player): true skips that stop.
void PdHookMusicQueueTick() {
  PdMusicQueueTickWait();
}
bool PdHookMusicRestop(PPCRegister& r3) {
  return PdMusicSkipRestop(HookBase(), r3.u32);
}

// Bloom off (pd_bloom, main.cpp): in sky_render_overexposure after its "anything to show" test
// (r11 = the current player); true jumps past the full-screen rectangle to the bookkeeping.
bool PdHookOverexposure(PPCRegister& r11) {
  return PdSkipOverexposure(HookBase(), r11.u32);
}

// Title Prompt (Settings > Start-Up, pd_title_prompt, main.cpp; issue #40): before the footer
// drawer's `bl sub_822C0520` (r5 = the entry's text id, r7 = its y; true skips the call: Off),
// and before sub_822C0240's `bl` to the text renderer (r9 = the colour).
bool PdHookTitlePromptPlace(PPCRegister& r5, PPCRegister& r7) {
  if (PdTitlePromptHidden(r5.u32)) return true;
  r7.u64 = PdTitlePromptY(r5.u32, r7.u32);
  return false;
}
void PdHookTitlePromptColour(PPCRegister& r9) {
  r9.u64 = PdTitlePromptColour(r9.u32);
}

// Cut-scene subtitles (Settings > Display Interface > Subtitles, issue #39; main.cpp): in the hudmsg drawing sub_821A8F28 before
// `lwz r11,840(r31)` at loc_821A9168 (r1 = its stack, y at r1 + 116 and in r4; r30 = the text
// colour; r31 = the message).
void PdHookSubtitleDraw(PPCRegister& r1, PPCRegister& r4, PPCRegister& r30, PPCRegister& r31) {
  uint32_t y = r4.u32, colour = r30.u32;
  PdSubtitleDraw(HookBase(), r1.u32, r31.u32, y, colour);
  r4.u64 = y;
  r30.u64 = colour;
}

// Crosshair (Settings > Display Interface, issue #43; main.cpp): the small cross sub_821E8790 before its first
// call (r31 = x, r30 = y), the aiming box sub_821E62A8 at its start (r4 = x, r5 = y, r6 = radius),
// and the start of the HUD rectangle routine sub_8224FD20 (r3 = the command, r4..r7 = x1, y1, x2,
// y2; a leaf without a stack frame, so returning there is safe).
void PdHookCrosshairStart(PPCRegister& r30, PPCRegister& r31) {
  PdCrosshairStart(r31.s32, r30.s32);
}
void PdHookAimBoxStart(PPCRegister& r4, PPCRegister& r5, PPCRegister& r6) {
  PdAimBoxStart(r4.s32, r5.s32, r6.s32);
}
bool PdHookHudRect(PPCRegister& r3, PPCRegister& r4, PPCRegister& r5, PPCRegister& r6, PPCRegister& r7) {
  return PdCrosshairRect(HookBase(), r3.u32, r4.s32, r5.s32, r6.s32, r7.s32);
}

// Shield Shimmer (Settings > Graphics > Colour & Effects, issue #41; main.cpp): chr_render_shield (sub_8210F610) after
// it counts the chr's shimmer frames (loc_8210F678, r31 = the chr; both paths pass the label).
void PdHookShieldShimmer(PPCRegister& r31) {
  PdShieldShimmerTick(HookBase(), r31.u32);
}

void PdHookGpuWaitBackoff() {
  PdGpuWaitBackoff();
}

// Before `bl Sleep(0)`: true skips the call, with Sleep's result 0.
bool PdHookIdleSleep(PPCRegister& r3) {
  if (!PdIdleSleep()) return false;
  r3.u64 = 0;
  return true;
}

// After the frame wait's `cmplw cr6,r9,r6` (sub_8214D6C8): it goes round again while
// the frames counted (r9) are short of the step the game wants (r6). Only the network
// clock's path waits for real time (g_Vars+0x731 set); the local one never turns -
// except with pd_high_fps, where a frame can be shorter than half a 60 Hz frame
// (r9 = diffframe60 = 0). The local path would then spin for ever on a count that
// no longer changes, so it goes on with 0 sixtieths (the 240 Hz step, r10, is >= 1).
void PdHookNetFrameWait(PPCRegister& r9, PPCRegister& r6, PPCCRRegister& cr6, PPCXERRegister& xer) {
  if (r9.u32 >= r6.u32) return;
  if (HookBase()[0x82648BF8 + 0x731]) {
    PdNetFrameWaitBackoff();
  } else if (PdHighFpsRate()) {
    cr6.compare<uint32_t>(1, 0, xer);  // not below: no second round
  }
}

// ---- Controls ---------------------------------------------------------------------

// The three Auto-Aim hooks do nothing when pd_default_auto_aim is on: the game's
// own values (Auto-Aim on) stand.
// After `ori r9,r11,2`: the Auto-Aim bit stays off.
void PdHookAutoAimOffR9(PPCRegister& r9, PPCRegister& r11) {
  if (PdDefaultAutoAim()) return;
  r9.u64 = r11.u64 & ~uint64_t(2);
}
// After `li r4,1` (default control settings): Auto-Aim off.
void PdHookAutoAimOffR4(PPCRegister& r4) {
  if (PdDefaultAutoAim()) return;
  r4.s64 = 0;
}
// After `ori r11,r11,9130` (a new profile's controls; 9130 includes Auto-Aim, 2): the
// bit is kept only if the stored flags at r29 already had it, as `| 9128` would.
void PdHookAutoAimOffProfile(PPCRegister& r11, PPCRegister& r29) {
  if (PdDefaultAutoAim()) return;
  const uint32_t stored = LoadU32(HookBase(), r29.u32);
  r11.u64 = (r11.u64 & ~uint64_t(2)) | (stored & 2);
}

// After the storage-device call: X does not open the selector.
void PdHookNoStorageSelector(PPCRegister& r3) {
  r3.u64 = 0;
}
// Replaces `beq cr6,0x82282a70` with an unconditional jump (the config's jump_address).
void PdHookNoStorageLegend() {}

// ---- Menus ------------------------------------------------------------------------

// The dialog tick's start: report which of the dialog's rows the game would skip
// (greyed out or hidden - sub_821C1F38, the test its own focus move uses), so the
// mouse never puts the highlight on one. Rows are the dialog's item array, 20 bytes each.
void PdHookMenuSkipScan(PPCRegister& r3) {
  const uint32_t dialog = r3.u32;
  if (!dialog || !PdMenuSkipScanWanted(dialog)) return;
  uint8_t* base = HookBase();
  const uint32_t def = LoadU32(base, dialog + 0);
  const uint32_t items = def ? LoadU32(base, def + 8) : 0;
  for (uint32_t i = 0; items && i < 40; ++i) {
    const uint32_t item = items + i * 20;
    const uint32_t type = base[item];
    if (type == 0 || type == 29) break;
    PPCContext ctx = HookContext();
    ctx.r3.u64 = item;
    ctx.r4.u64 = dialog;
    sub_821C1F38(ctx, base);
    PdMenuSkipNote(item, ctx.r3.u32 != 0);
  }
}

// mpIsFeatureUnlocked / cheatIsUnlocked: true returns 1 at once while the extra is on.
bool PdHookAllMultiplayer(PPCRegister& r3) {
  if (!PdExtraAllMultiplayer()) return false;
  r3.u64 = 1;
  return true;
}
bool PdHookAllCheats(PPCRegister& r3) {
  if (!PdExtraAllCheats()) return false;
  r3.u64 = 1;
  return true;
}

// ---- Graphics ---------------------------------------------------------------------

// optionsGetScreenRatio: with Aspect Ratio 4:3 it answers 0 (normal), so views get the
// 4:3 field of view; otherwise the game's own answer (16:9).
bool PdHookScreenRatio(PPCRegister& r3) {
  if (!PdAspect43()) return false;
  r3.u64 = 0;
  return true;
}

void PdHookRoomBrightness(PPCRegister& r3) {
  r3.u64 = PdRoomBrightnessFloor(r3.u32);
}

// After `stfs f9,6092(r9)` (FogCol.a): the stored alpha goes through the dark-room
// remap. f12/f11/f10 still hold r, g, b; f9 itself is left as it was.
void PdHookShadeAlpha(PPCRegister& r9, PPCRegister& f9, PPCRegister& f10, PPCRegister& f11,
                      PPCRegister& f12) {
  constexpr float kShadeStart = 0.75f;
  const float r = float(f12.f64), g = float(f11.f64), b = float(f10.f64);
  float a = float(f9.f64);
  if (r <= 0.004f && g <= 0.004f && b <= 0.004f) {
    const float remapped = (a - kShadeStart) / (1.0f - kShadeStart);
    const float darkest = 1.0f - PdDarkRoomObjectVisibility();
    a = remapped < 0.0f ? 0.0f : (remapped > darkest ? darkest : remapped);
  }
  uint32_t bits;
  std::memcpy(&bits, &a, 4);
  bits = __builtin_bswap32(bits);
  std::memcpy(HookBase() + r9.u32 + 6092, &bits, 4);
}

// Before the head update hands on its eye offset (r1+80), look (r1+112) and up (r1+96).
void PdHookViewBobHold(PPCRegister& r1) {
  PdViewBobHold(HookBase(), r1.u32);
}

// ---- Multiplayer ------------------------------------------------------------------

// The lobby's LIVE name check: no check wanted, none in flight, every name fine; the
// function returns without sending the request (config: return).
void PdHookNameVerification(PPCRegister& r3) {
  uint8_t* base = HookBase();
  StoreU8(base, r3.u32 + 172, 0);
  StoreU8(base, r3.u32 + 173, 0);
  StoreU8(base, r3.u32 + 174, 1);
}

void PdHookUpdateRateMinR4(PPCRegister& r4) {
  r4.s64 = PdMpUpdateRateMin();
}
void PdHookUpdateRateR5(PPCRegister& r5) {
  r5.s64 = PdMpUpdateRate();
}
void PdHookUpdateRateMinR8(PPCRegister& r8) {
  r8.s64 = PdMpUpdateRateMin();
}
void PdHookUpdateRateR7(PPCRegister& r7) {
  r7.s64 = PdMpUpdateRate();
}

// After `addi r6,r10,-200`.
void PdHookFacingDelay(PPCRegister& r6, PPCRegister& r10) {
  r6.s64 = r10.s64 - PdMpFacingDelayMs();
}

void PdHookNetLocalInput(PPCRegister& r4) {
  r4.u64 = PdNetLocalInput(r4.u32);
}
void PdHookNetLookReceive(PPCRegister& r3, PPCRegister& r4) {
  PdNetLookReceive(r3.u32, r4.u32);
}
void PdHookNetLookSend(PPCRegister& r4, PPCRegister& r5) {
  PdNetLookSend(r4.u32, r5.u32);
}
void PdHookNetLookApply(PPCRegister& r4) {
  PdNetLookApply(r4.u32 & 0xFF);
}

// In place of the tail call to mpChooseTrack (config: return).
void PdHookChooseTrack() {
  PdMpChooseTrack(HookContext(), HookBase());
}

// ---- Text ---------------------------------------------------------------------------

// The game's text lookup (sub_8226C9F0) after each of its two `lwzx r3` (r3 = the
// string): with no gamepad, a copy with the button icons written as keys.
void PdHookTextLookup(PPCRegister& r3) {
  r3.u64 = PdTextForDisplay(r3.u32);
}

// ---- Advanced Control ----------------------------------------------------------

// Secondary Fire Reset off: the reset of the weapons' functions is skipped.
bool PdHookKeepGunFunctions() {
  return PdKeepGunFunctions();
}

// Aim Sensitivity: before `fmuls f12,f13,f0` in sub_820F1EA8 and sub_820F2988, where
// f0 is the fixed 0.25 (0.5 for the Farsight) and r3 the weapon: the slider's factor.
void PdHookAimSensitivity(PPCRegister& r3, PPCRegister& f0) {
  double factor = 0.0;
  if (PdAimSensitivityFactor(r3.u32, &factor)) f0.f64 = factor;
}

// Legacy's look input: at 1.3 0x820F2C3C, after the control function stored the look
// stick at r1+296 / r1+300 and before sub_820F1D20 uses them; r23 = the controller.
void PdHookLegacyLook(PPCRegister& r1, PPCRegister& r23) {
  PdLegacyLook(HookBase(), r1.u32, r23.u32);
}

// Lock Sight: at 1.3 0x820F4BA0 (`bne cr6,0x820f4c1c` after the CMP150 test, not
// aiming, no auto-aim target), true takes the target / lock-on crosshair path at
// 0x820F4BB0 for every weapon, as the title update does with its option on.
bool PdHookLockSight() {
  return PdLockSightOn();
}

// sub_82160E30 (smoke reset) before `stw r11,-7480(r10)`: r11 = the smoke count (30 / 60).
void PdHookSmokePool(PPCRegister& r11) {
  r11.u64 = PdSmokePoolSize(r11.u32);
}

// ---- N64 models ---------------------------------------------------------------------

// The model renderer (sub_82194778), DL and GUNDL nodes: after `lhz r11,2(r31); extsh`
// r11 is the node's link to its remastered companion mesh, -1 for none (then the
// N64 display list is drawn). With N64 models on, every node takes the N64 path.
void PdHookN64ModelLink(PPCRegister& r11, PPCRegister& r30) {
  if (PdN64ModelLink(HookBase(), r11.u32, r30.u32)) r11.s64 = -1;
}

// The sky (sub_8223B0C8, the N64's sky_render kept by the remaster): after
// `lbz r9,2916(r10)` (texture bank 0x82655BE0 + 2916, a flag the game leaves at 0),
// r9 = 0 draws the remaster's skybox and distant backdrop (sub_82238A68 /
// sub_822390E0), anything else the N64 sky (fill colour, clouds and water planes from
// the stage's environment). N64 mode takes the N64 path for the sky only; the flag
// itself is left alone (the texture bank and the display-list interpreter read it too).
void PdHookN64Sky(PPCRegister& r9) {
  if (pd::n64tex::SkyActive()) r9.u64 = 1;
}

// The room renderer at 0x820DA288, right after stars_render's empty stub (r3 = the
// display list): N64 mode draws the N64 star field there (pd_n64_stars.cpp).
uint32_t PdN64DrawStars(uint8_t* base, PPCContext& live, uint32_t gdl);
void PdHookN64Stars(PPCRegister& r3) {
  if (!pd::n64tex::StarsActive()) return;
  r3.u64 = PdN64DrawStars(HookBase(), HookContext(), r3.u32);
}

// sub_822549C0 (the PackedSegFile loader all file loads go through), at entry:
// r4 = the file id, r5 = where it is loaded.
void PdHookFileLoad(PPCRegister& r4, PPCRegister& r5) {
  PdNoteFileLoad(r4.u32, r5.u32);
}

// sub_82193B68 (DL node) after `lwz r11,4(r3)`: r3 = the node's rwdata, r11 = its display
// list, r29 = rodata, r28 = the node. N64 mode sets up rwdata the remaster left empty.
// A node of a ROM model copy (pd_n64_models.cpp) gets its own rwdata block instead of
// the instance's.
void PdHookN64ModelRwData(PPCRegister& r3, PPCRegister& r11, PPCRegister& r28, PPCRegister& r29) {
  if (const uint32_t rom = PdN64RomRwData()) {
    r3.u64 = rom;
    r11.u64 = _byteswap_ulong(*reinterpret_cast<const uint32_t*>(HookBase() + rom + 4));
    return;
  }
  r11.u64 = PdN64ModelRwData(HookBase(), r3.u32, r11.u32, r29.u32, r28.u32);
}

// The same renderer's translucent pass (0x82193D14, after the second `lwz r11,4(r3)`).
void PdHookN64ModelRwDataXlu(PPCRegister& r3, PPCRegister& r11) {
  if (const uint32_t rom = PdN64RomRwData()) {
    r3.u64 = rom;
    r11.u64 = _byteswap_ulong(*reinterpret_cast<const uint32_t*>(HookBase() + rom + 4));
  }
}

// The display-list interpreter's texture command (sub_822653B8, 0x82266224) after
// `extsh r9,r8`: r9 = the texture's index entry +50 (1 or 3 = loaded: bound), r10 =
// id * 52. In N64 mode an id Plume draws from the ROM counts as loaded.
void PdHookN64TextureLoaded(PPCRegister& r9, PPCRegister& r10) {
  if (r9.s32 != 1 && r9.s32 != 3 && PdN64TextureDrawable(int(r10.u32 / 52))) r9.s64 = 1;
}

// ---- Dabs list: Bodies Stay, Start Armed (src/pd_dabs.cpp) ------------------------

// chra_tick_bg's count of the dead (0x82131DD0): a dead spawned chr is not counted
// towards the "more than 10: fade one" cap while Bodies Stay is on.
bool PdHookBodiesStaySpawned() {
  return PdBodiesStayThisFrame();
}

// chra_tick_bg's corpse budget (0x82131E9C, the `beq` past it when nobody dead is on
// screen): skipped while Bodies Stay is on. The test pipe's kills run here first.
bool PdHookBodiesStayCorpses() {
  return PdBodiesStayCorpseHook();
}

// player_spawn, multiplayer (0x820FB3A4): Start Armed's weapon and ammo.
void PdHookStartArmedPlayer() {
  PdStartArmedPlayerSpawn();
}

// player_spawn's right-hand equip (0x820FB3C0): r4 = the weapon.
void PdHookStartArmedRightHand(PPCRegister& r4) {
  r4.u64 = PdStartArmedRightHand(r4.u32);
}

// bot_spawn's end (0x820C29C8): r31 = the chr.
void PdHookStartArmedBot(PPCRegister& r31) {
  PdStartArmedBotSpawn(r31.u32);
}
