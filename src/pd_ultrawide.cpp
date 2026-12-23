// Ultrawide pictures (issue #47): see pd_ultrawide.h and ULTRAWIDE-NOTES.md.
#include "pd_ultrawide.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include "pd_platform_posix.h"
#endif

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>

#include "generated/default/perfect_dark_init.h"
#include <rex/cvar.h>
#include <rex/logging/api.h>

namespace pd::uw {
namespace {
std::atomic<int> g_scale_x16{16};
uint8_t* g_base = nullptr;  // guest memory, from ApplyGameSide

uint32_t ReadU32(uint32_t addr) {
  uint32_t v;
  std::memcpy(&v, g_base + addr, 4);
  return __builtin_bswap32(v);
}

// A word in the image's read-only data (.rdata is mapped read-only: a plain write there is a
// silent crash, HANDOVER 80-92). Returns false if the word is not `expect`.
bool PatchRdata(uint32_t addr, uint32_t expect, uint32_t value, const char* what) {
  const uint32_t now = ReadU32(addr);
  if (now != expect) {
    REXLOG_WARN("[aspect] {} at 0x{:08X} is 0x{:08X}, not 0x{:08X}: left alone", what, addr, now, expect);
    return false;
  }
  uint8_t* at = g_base + addr;
  DWORD old = 0;
  if (!VirtualProtect(at, 4, PAGE_READWRITE, &old)) {
    REXLOG_WARN("[aspect] {} at 0x{:08X}: could not unprotect", what, addr);
    return false;
  }
  const uint32_t v = __builtin_bswap32(value);
  std::memcpy(at, &v, 4);
  DWORD unused = 0;
  VirtualProtect(at, 4, old, &unused);
  return true;
}

// The display-list interpreter's constants (ULTRAWIDE-NOTES.md, "Display-list interpreter"): the
// stock value and the 21:9 / 32:9 ones, each the nearest float to the exact value (the
// interpreter truncates pixel positions, and these give exact pixels for every whole unit on
// 1280 and 1920 targets; the float just below 1/W would lose the last column).
struct RdataPatch {
  uint32_t addr, stock, at21, at32;
  const char* what;
};
constexpr RdataPatch kRdata[] = {
    // f31, units -> pixels across: 1/W (viewport and scissor commands, sub_822653B8).
    {0x8201938C, 0x3ACCCCCD, 0x3A9C09C1, 0x3A4CCCCD, "units-to-pixels 1/W"},
    // The rect matrix's x scale (sub_82269EA0): d/(2W), quarter units -> clip space; d = 1 at
    // 21:9, 2 at 32:9 (32:9 encodes x in half units, so its value stays 1/1280).
    {0x82019430, 0x3A4CCCCD, 0x3A1C09C1, 0x3A4CCCCD, "rect matrix x scale"},
    // 2/W: the depth-clear rect (sub_82267F60, split-screen clears) and the lens masks' circle
    // (sub_8215A388, sub_8215B1A8: view width / 320 must stay 2 at any width).
    {0x82004E18, 0x3B4CCCCD, 0x3B1C09C1, 0x3ACCCCCD, "depth clear / lens 2/W"},
    // The pause projection's aspect, 16/11 (sub_820F7AA0: the 3D health / shield bar drawn while
    // paused, in the current view): 16/11 x W/640, so the bar keeps its shape on the wider view.
    {0x8200282C, 0x3FBA2E8C, 0x3FF45D17, 0x403A2E8C, "pause projection aspect"},
};

// The game's screen size (ULTRAWIDE-NOTES.md, "Game side"): g_ViModes' hi-res row, the one every
// stage uses (g_ViRes follows g_HiResEnabled each frame, sub_820FF678), fbwidth and width, 640 ->
// W. Each frame vi_set_size / vi_set_buf_size copy them into the vi, and from there the views (1-4
// players), the 3D aspect (view width / height x 0.4583: Hor+ by itself), the radar, ammo,
// messages and menu centring all follow. The title and credits set their own 640 each frame and
// stay 16:9 frames. Nothing else writes the row.
constexpr uint32_t kViRowFbWidth = 0x825C3BFC, kViRowWidth = 0x825C3C04;

bool g_patched = false;
}  // namespace

void InitAtStart() {
  const std::string want = rex::cvar::GetFlagByName("pd_aspect_ratio");
  int k = want == "21:9" ? 21 : want == "32:9" ? 32 : 16;
  if (k != 16 && rex::cvar::GetFlagByName("gpu_native") != "true") {
    REXLOG_WARN("[aspect] {} needs the native renderer (Plume): this run is 16:9", want);
    k = 16;
  }
  g_scale_x16.store(k, std::memory_order_relaxed);
  if (k != 16)
    REXLOG_INFO("[aspect] ultrawide {}: the game's screen is {} units wide, Plume renders {}/16 wider",
                want, 640 * k / 16, k);
}

int ScaleX16() { return g_scale_x16.load(std::memory_order_relaxed); }

// The vi being built (g_ViBackData's pointer): width at +4, a u16.
namespace {
constexpr uint32_t kViBackPtrAddr = 0x825CC15C;
int g_narrow_logged = 0;
bool g_narrow_last = false;
}  // namespace

int NarrowShift() {
  if (!Active() || !g_base) return 0;
  const uint32_t vi = ReadU32(kViBackPtrAddr);
  if (!vi) return 0;
  uint16_t w;
  std::memcpy(&w, g_base + vi + 4, 2);
  const bool narrow = __builtin_bswap16(w) == 640;
  if (narrow != g_narrow_last) {
    g_narrow_last = narrow;
    if (g_narrow_logged < 40) {
      ++g_narrow_logged;
      REXLOG_INFO("[aspect] {}", narrow ? "a 640-unit screen (start-up screens): drawn in the middle"
                                        : "back to the wide screen");
    }
  }
  return narrow ? (UnitsWidth() - 640) / 2 : 0;
}

void ApplyGameSide(uint8_t* base) {
  if (!base) return;
  g_base = base;
  if (!Active()) return;
  const int k = ScaleX16();
  int done = 0;
  for (const RdataPatch& p : kRdata) done += PatchRdata(p.addr, p.stock, k == 32 ? p.at32 : p.at21, p.what);
  const uint32_t w = uint32_t(UnitsWidth());
  const bool vi = PatchRdata(kViRowFbWidth, 640, w, "vi row fbwidth") && PatchRdata(kViRowWidth, 640, w, "vi row width");
  g_patched = true;
  REXLOG_INFO("[aspect] game side {}:9: {} of {} constants set, screen {} units wide{}", k, done,
              int(std::size(kRdata)), w, vi ? "" : " (vi row NOT widened)");
}

void PlumeFailed() {
  if (!Active()) return;
  REXLOG_WARN("[aspect] Plume did not start: this run is 16:9");
  if (g_patched && g_base) {
    for (const RdataPatch& p : kRdata) PatchRdata(p.addr, ScaleX16() == 32 ? p.at32 : p.at21, p.stock, p.what);
    PatchRdata(kViRowFbWidth, uint32_t(UnitsWidth()), 640, "vi row fbwidth");
    PatchRdata(kViRowWidth, uint32_t(UnitsWidth()), 640, "vi row width");
  }
  g_patched = false;
  g_scale_x16.store(16, std::memory_order_relaxed);
}

}  // namespace pd::uw

namespace {
// A narrow frame's fill or scissor x pair (whole units): one spanning the whole 640-unit screen (the
// black backgrounds, fades, the Perfect Dark logo's colour flash, the view and end-of-frame scissors)
// spans the whole wide screen instead; any other moves to the middle with the rest of the frame.
void NarrowSpan(PPCRegister& x0, PPCRegister& x1, int s, int full_from) {
  if (x0.s32 <= 0 && x1.s32 >= full_from) {
    x1.u64 = uint32_t(x1.s32 + (pd::uw::UnitsWidth() - 640));
  } else {
    x0.u64 = uint32_t(x0.s32 + s);
    x1.u64 = uint32_t(x1.s32 + s);
  }
}
}  // namespace

// ---- Display-list interpreter overrides (each runs the original) -------------------------------
// Only while widened; unwidened every one is a straight call of the original.
// Narrow frames (pd::uw::NarrowShift, the start-up screens): every screen x the game puts into the
// display list moves right by (W - 640) / 2 units as it is written, so the frame's stock 640-unit
// layout sits in the middle of the wide screen (fills and scissors spanning the whole 640-unit screen
// span the whole wide one instead, NarrowSpan). The encoders of every command with a screen x (the
// whole list, checked: viewport 0xAF, scissor 0xED, fill 0xF6, texture / glyph rect 0xA8, depth-clear
// rect 0x9F; the rest is clip space through the viewport, or the whole frame) are overridden here.
// Each frame starts with a hardware clear of the whole target to black (sub_82263210), so the sides
// stay black. The interpreter runs at the end of the same game tick (sub_820C15C0), and a frame
// drawn again without a rebuild keeps its moved commands.

// The full-screen texture rect (sub_82269EA0: r3 the interpreter context, r4..r7 x0, y0, x1, y1 in
// quarter units). The 0xAE effect's frame copy and blur result (sub_82261A50) ask for 0,0 to
// 2560,880 from immediates: the whole 640-unit screen, made the whole 840-unit one at 21:9 (32:9's
// half-unit x keeps 2560 meaning full width). Its texture coordinates are absolute extents, so
// they need nothing. Also the framebuffer textures' unit size (patch 6, below).
namespace {
// The set-texture command (0xA5, ids 0xFFFF / 0xFFFE / 0xFFFD: the frame itself) gives a
// framebuffer texture the screen's size in units, 640 x 220 from immediates, at ctx +2950 / +2952
// (and +2954 / +2956). Its readers are the three rect functions below: on entry, a stock 640 x 220
// becomes the wide screen's units, so the zoom / IR / night-vision / scanner effects' texture
// rects (offset by the view's left, sized by its width) sample the frame where they draw. Their texture
// coordinates count the game's own units (a step of one texel a unit; at 32:9 the step is doubled with the
// half-unit x, sub_822507F0), so the frame is W units across at 32:9 as well: left at 640 there, the frame
// came out at half width twice side by side (Area 51 - Infiltration's camera-feed intro, seen 2026-12-23).
void WidenFrameTextureUnits(uint8_t* base, uint32_t ctx_addr) {
  if (!pd::uw::Active()) return;
  auto r16 = [&](uint32_t off) {
    uint16_t v;
    std::memcpy(&v, base + ctx_addr + off, 2);
    return __builtin_bswap16(v);
  };
  const uint16_t wide = __builtin_bswap16(uint16_t(pd::uw::UnitsWidth()));
  if (r16(2950) == 640 && r16(2952) == 220) std::memcpy(base + ctx_addr + 2950, &wide, 2);
  if (r16(2954) == 640 && r16(2956) == 220) std::memcpy(base + ctx_addr + 2954, &wide, 2);
}
}  // namespace

extern "C" REX_FUNC(sub_82269EA0) {
  WidenFrameTextureUnits(base, ctx.r3.u32);
  if (pd::uw::Active() && pd::uw::ScaleX16() == 21 && ctx.r4.u32 == 0 && ctx.r5.u32 == 0 && ctx.r6.u32 == 2560 &&
      ctx.r7.u32 == 880)
    ctx.r6.u64 = uint32_t(pd::uw::UnitsWidth() * 4);
  __imp__sub_82269EA0(ctx, base);
}

extern "C" REX_FUNC(sub_82267998) {
  WidenFrameTextureUnits(base, ctx.r3.u32);
  __imp__sub_82267998(ctx, base);
}

extern "C" REX_FUNC(sub_82268178) {
  WidenFrameTextureUnits(base, ctx.r3.u32);
  __imp__sub_82268178(ctx, base);
}

// The view's background fill (sub_8224FD58: r3 the display list, r4..r7 x0, y0, x1, y1 in units,
// flagged): the interpreter turns a flagged fill of exactly 0,0 to 640,220 (2560,880 quarter
// units) into the frame's clear colour instead of drawing it. Its only caller (sub_8223AB58)
// passes the view, the whole wide screen when widened: kept as the 640-unit full screen at 21:9
// so the fill stays a clear (the clear covers the whole frame anyway).
// At 32:9 it is written in half units (below), where the whole 1280-unit screen is 2560 again.
void WriteFillRectHalf(uint8_t* base, uint32_t gdl, uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2);
extern "C" REX_FUNC(sub_8224FD58) {
  if (const int s = pd::uw::NarrowShift()) NarrowSpan(ctx.r4, ctx.r6, s, 639);
  if (pd::uw::ScaleX16() == 32) {
    WriteFillRectHalf(base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32);
    return;
  }
  if (pd::uw::Active() && pd::uw::ScaleX16() == 21 && ctx.r4.u32 == 0 && ctx.r5.u32 == 0 &&
      ctx.r6.u32 == uint32_t(pd::uw::UnitsWidth()) && ctx.r7.u32 == 220)
    ctx.r6.u64 = 640;
  __imp__sub_8224FD58(ctx, base);
}

// ---- Menu footer: the button prompts' places (ULTRAWIDE-NOTES.md, "Footer") ---------------------
// The footer drawer (sub_822BC248, once a frame) places its prompts from a table of x positions laid
// out for a 640-unit screen: right edges (the screen's width less a margin, refilled from 0x8265213C
// by sub_822BC068), centres 320, the 2- and 4-player splits 318 / 322, quarters 160 / 480. It also
// draws the title's "Press START" prompt. On a widened screen they follow its width, cw: W, or 640
// on a frame whose vi is still 640 wide. With cw 640 every value is the stock one. Its scissor (0,0
// to 640,220 from an immediate, sub_8224FDF8) is widened to match.
namespace {
constexpr uint32_t kFooterRightEdge = 0x8265213C, kFooterMargin = 0x82652134;
constexpr uint32_t kViBackPtr = 0x825CC15C;  // the vi being built: width at +4 (u16)
constexpr uint32_t kFooterRight[] = {0x82603E4C, 0x82603E74, 0x82603E9C, 0x82603D34, 0x82603D5C, 0x82603D84,
                                     0x82603DC0, 0x82603DE8, 0x82603E10, 0x82604198, 0x826041C0, 0x826041E8,
                                     0x82603F68, 0x82603F90, 0x82603FB8, 0x82604080, 0x826040A8, 0x826040D0};
struct FooterSlots {
  int32_t stock;  // at 640
  int32_t num, den, add;  // cw * num / den + add
  uint32_t addrs[9];
  int count;
};
constexpr FooterSlots kFooterSlots[] = {
    {320, 1, 2, 0, {0x82603EB0, 0x82603D98, 0x82603E24, 0x82603F40, 0x82603FCC, 0x82604058, 0x826040E4}, 7},
    {318, 1, 2, -2, {0x82603EDC, 0x82603F04, 0x82603F2C, 0x82603FF4, 0x8260401C, 0x82604044, 0x8260410C, 0x82604134, 0x8260415C}, 9},
    {322, 1, 2, 2, {0x82603F54, 0x82603F7C, 0x82603FA4, 0x8260406C, 0x82604094, 0x826040BC, 0x82604184, 0x826041AC, 0x826041D4}, 9},
    {160, 1, 4, 0, {0x82604170}, 1},
    {480, 3, 4, 0, {0x826041FC}, 1},
};
int32_t g_footer_cw = 640;  // what the table holds now
int g_footer_state = 0;     // 0 unchecked, 1 ok, -1 the table is not as expected (left alone)
thread_local bool g_in_footer = false;

int32_t GuestS32(uint8_t* base, uint32_t addr) {
  uint32_t v;
  std::memcpy(&v, base + addr, 4);
  return int32_t(__builtin_bswap32(v));
}
void SetGuestS32(uint8_t* base, uint32_t addr, int32_t value) {
  const uint32_t v = __builtin_bswap32(uint32_t(value));
  std::memcpy(base + addr, &v, 4);
}

void FooterFollowWidth(uint8_t* base) {
  if (g_footer_state < 0) return;
  if (g_footer_state == 0) {
    for (const FooterSlots& s : kFooterSlots)
      for (int i = 0; i < s.count; ++i)
        if (GuestS32(base, s.addrs[i]) != s.stock) {
          REXLOG_WARN("[aspect] footer slot 0x{:08X} is {}, not {}: footer left at 640", s.addrs[i],
                      GuestS32(base, s.addrs[i]), s.stock);
          g_footer_state = -1;
          return;
        }
    g_footer_state = 1;
  }
  uint32_t vi_ptr;
  std::memcpy(&vi_ptr, base + kViBackPtr, 4);
  vi_ptr = __builtin_bswap32(vi_ptr);
  uint16_t vi_w = 0;
  if (vi_ptr) {
    std::memcpy(&vi_w, base + vi_ptr + 4, 2);
    vi_w = __builtin_bswap16(vi_w);
  }
  const int32_t cw = vi_w == 640 || !pd::uw::Active() ? 640 : pd::uw::UnitsWidth();
  if (cw == g_footer_cw) return;
  const int32_t margin = GuestS32(base, kFooterMargin);
  SetGuestS32(base, kFooterRightEdge, cw - margin);
  for (uint32_t a : kFooterRight) SetGuestS32(base, a, cw - margin);
  for (const FooterSlots& s : kFooterSlots)
    for (int i = 0; i < s.count; ++i) SetGuestS32(base, s.addrs[i], cw * s.num / s.den + s.add);
  REXLOG_INFO("[aspect] menu footer laid out for {} units (margin {})", cw, margin);
  g_footer_cw = cw;
}
}  // namespace

extern "C" REX_FUNC(sub_822BC248) {
  if (!pd::uw::Active()) {
    if (g_footer_cw != 640) FooterFollowWidth(base);  // (laid out wide before a failed Plume start)
    __imp__sub_822BC248(ctx, base);
    return;
  }
  FooterFollowWidth(base);
  g_in_footer = true;
  __imp__sub_822BC248(ctx, base);
  g_in_footer = false;
}

// Display-list scissor (r3 the list, r4 mode, r5..r8 x0, y0, x1, y1 in whole units).
extern "C" REX_FUNC(sub_8224FDF8) {
  if (g_in_footer && ctx.r5.u32 == 0 && ctx.r6.u32 == 0 && ctx.r7.u32 == 640 && ctx.r8.u32 == 220)
    ctx.r7.u64 = uint32_t(g_footer_cw);
  if (const int s = pd::uw::NarrowShift()) NarrowSpan(ctx.r5, ctx.r7, s, 640);
  __imp__sub_8224FDF8(ctx, base);
}

// ---- Auto-aim: the same box in degrees as at 16:9 ---------------------------------------------
// The auto-aim target test (sub_821F8DD8, its one caller sub_821F9448) looks for targets in the
// middle half of the screen (left + 25% .. 75% of its width, or all of it), read through the screen
// width / left accessors. On a wider screen that box would be wider in degrees: inside it, the
// accessors answer the 16:9 part of the screen around the same centre (the 21:9 view is the 16:9
// view with more at each side, Hor+), so aiming works exactly as at 16:9, in multiplayer as well.
// The caller works out one box of its own the same way: the CMP150's follow-lock box, 12.5% .. 87.5%
// of the width (its width / left calls return to 0x821F9588 .. 0x821F95A0); answered at 16:9 too.
// Its later width / left calls (0x821F9A5C / 0x821F9A68) turn the target's place on screen into the
// aim, against the screen as drawn: left alone.
namespace {
thread_local int g_in_autoaim = 0;
bool LockBoxCall(uint64_t lr) {
  return lr == 0x821F9588 || lr == 0x821F9590 || lr == 0x821F9598 || lr == 0x821F95A0;
}
}

extern "C" REX_FUNC(sub_821F8DD8) {
  ++g_in_autoaim;
  __imp__sub_821F8DD8(ctx, base);
  --g_in_autoaim;
}

// Screen width (the player's +5932).
extern "C" REX_FUNC(sub_8214B7E8) {
  const bool box = g_in_autoaim || LockBoxCall(ctx.lr);
  __imp__sub_8214B7E8(ctx, base);
  if (box && pd::uw::Active()) ctx.f1.f64 = double(float(ctx.f1.f64 * 640.0 / pd::uw::UnitsWidth()));
}

// Screen left (the player's +5940): moved in by half of what the width loses.
extern "C" REX_FUNC(sub_8214B818) {
  const bool box = g_in_autoaim || LockBoxCall(ctx.lr);
  __imp__sub_8214B818(ctx, base);
  if (box && pd::uw::Active()) {
    PPCContext w = ctx;
    __imp__sub_8214B7E8(w, base);
    const double width = w.f1.f64;
    ctx.f1.f64 = double(float(ctx.f1.f64 + 0.5 * width * (1.0 - 640.0 / pd::uw::UnitsWidth())));
  }
}

// ---- 32:9: rectangle x in half units --------------------------------------------------------------
// The display list's rectangle commands hold x in 12 bits of quarter units (whole units up to 1023),
// short of 32:9's 1280-unit screen. At 32:9 they hold half units instead: the rect matrix's x scale
// stays the stock 1/1280 (2 / (2 x 1280)), and the interpreter's full-screen tests (2560) and the
// framebuffer textures' 640 x 220 then mean the whole 1280-unit screen again. Every rectangle
// command is written by the four encoders below (and PdWriteHudRect / the N64 stars, which encode
// x times RectXPerUnit); the y fields are as before.
bool PdCrosshairRect(uint8_t* base, uint32_t gdl, int32_t x1, int32_t y1, int32_t x2, int32_t y2);  // main.cpp

namespace {
bool HalfUnits() { return pd::uw::ScaleX16() == 32; }
// Fill rectangle 0xF6 (sub_8224FD20 / sub_8224FD58: r3 the command, r4..r7 x1, y1, x2, y2 in units):
// w0 = F6 | x2 | y2, w1 = x1 | y1, each x in 12 bits at bit 12, each y 10.2 in bits 2..11 (the masks
// keep the original's wrap-around for negative values).
void WriteFillRect(uint8_t* base, uint32_t gdl, uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2, uint32_t w1_or) {
  const uint32_t w0 = 0xF6000000u | (((x2 * 2) & 0xFFF) << 12) | ((y2 & 0x3FF) << 2);
  const uint32_t w1 = ((((x1 * 2) & 0xFFF) << 12) | ((y1 & 0x3FF) << 2)) | w1_or;
  SetGuestS32(base, gdl, int32_t(w0));
  SetGuestS32(base, gdl + 4, int32_t(w1));
}
}  // namespace

// ---- The IR scanner's lens mask: the 16:9 one, in the middle -------------------------------------
// sub_8215B1A8 (r3 the display list) blacks out everything but two overlapping circles, one fill a row:
// view left .. left circle, between the circles, right circle .. view right, or the whole row above and
// below them. The circles' centres are a third and two thirds of the view's width, their radius fixed
// (x scale view width x 2/W: 2 on the full screen at any width), so on a wider screen they move apart:
// at 32:9 a black gap opened between them, over the crosshair (seen 2026-12-23). While it runs, the
// fill encoder below moves each row's circle edges to where the 16:9 view of the same height puts them,
// in the middle of the view (the rest of the row stays black to the view's edges); a row whose gap
// between the circles is closed at 16:9 draws the left fill a second time instead.
namespace {
struct IrLens {
  bool on = false;
  int left = 0, right = 0;
  int cl = 0, cr = 0;    // the centres the game uses: left + w / 3, left + 2w / 3
  int cl16 = 0, cr16 = 0;  // the 16:9 view's, in the middle
};
IrLens g_ir;

void IrLensFill(PPCRegister& x0r, PPCRegister& x1r) {
  const int x0 = x0r.s32, x1 = x1r.s32;
  if (x0 == g_ir.left && x1 == g_ir.right) return;  // a whole row
  if (x0 == g_ir.left) {
    x1r.u64 = uint32_t(x1 + g_ir.cl16 - g_ir.cl);  // left .. left circle
  } else if (x1 == g_ir.right) {
    x0r.u64 = uint32_t(x0 + g_ir.cr16 - g_ir.cr);  // right circle .. right
  } else {
    const int half = x0 - g_ir.cl;  // between the circles: half the row's chord
    const int a = g_ir.cl16 + half, b = g_ir.cr16 - half;
    if (a < b) {
      x0r.u64 = uint32_t(a);
      x1r.u64 = uint32_t(b);
    } else {
      x0r.u64 = uint32_t(g_ir.left);
      x1r.u64 = uint32_t(g_ir.cl16 - half);
    }
  }
}
}  // namespace

extern "C" REX_FUNC(sub_8215B1A8) {
  if (!pd::uw::Active()) {
    __imp__sub_8215B1A8(ctx, base);
    return;
  }
  PPCContext a = ctx;
  sub_8214C988(a, base);  // view width
  const int w = int16_t(a.r3.u32);
  a = ctx;
  sub_8214CA10(a, base);  // view left
  const int left = int16_t(a.r3.u32);
  const int w16 = w * 640 / pd::uw::UnitsWidth();  // the 16:9 view's width
  const int left16 = left + (w - w16) / 2;
  g_ir = {true, left, left + w, left + w / 3, left + (2 * w) / 3, left16 + w16 / 3, left16 + (2 * w16) / 3};
  __imp__sub_8215B1A8(ctx, base);
  g_ir.on = false;
}

extern "C" REX_FUNC(sub_8224FD20) {
  if (g_ir.on) IrLensFill(ctx.r4, ctx.r6);
  if (const int s = pd::uw::NarrowShift()) NarrowSpan(ctx.r4, ctx.r6, s, 639);
  if (!HalfUnits()) {
    __imp__sub_8224FD20(ctx, base);  // (with the crosshair hook inside, PdHookHudRect)
    return;
  }
  // The crosshair hook first, as the original's start does (PdHookHudRect): it may write its own.
  if (PdCrosshairRect(base, ctx.r3.u32, ctx.r4.s32, ctx.r5.s32, ctx.r6.s32, ctx.r7.s32)) return;
  WriteFillRect(base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32, 0);
}

// Texture rectangle 0xA8 (sub_822507C0: r3 the command, r4..r7 x0, y0, x1, y1 in quarter units; x0
// and y0 16-bit, the width and height 12-bit): x0 and x1 halved.
extern "C" REX_FUNC(sub_822507C0) {
  if (const int s = pd::uw::NarrowShift()) {
    ctx.r4.u64 = uint32_t(ctx.r4.s32 + 4 * s);
    ctx.r6.u64 = uint32_t(ctx.r6.s32 + 4 * s);
  }
  if (HalfUnits()) {
    ctx.r4.u64 = uint32_t(ctx.r4.s32 >> 1);
    ctx.r6.u64 = uint32_t(ctx.r6.s32 >> 1);
  }
  __imp__sub_822507C0(ctx, base);
}

// Its second command (sub_822507F0: r4 the texture step across, dsdx, 16-bit; r5 down; r6 the flags):
// a rectangle mapped by its step (flag bit 0 clear) covers its texture in half the encoded width, so
// the step across doubles; text (flags 1 / 3) is mapped from its extents and needs nothing.
extern "C" REX_FUNC(sub_822507F0) {
  if (HalfUnits() && (ctx.r6.u32 & 1) == 0)
    ctx.r4.u64 = uint32_t(std::clamp(int32_t(int16_t(ctx.r4.u32 & 0xFFFF)) * 2, -32768, 32767)) & 0xFFFF;
  __imp__sub_822507F0(ctx, base);
}

// The view fill (sub_8224FD58's command, flagged: w1 bit 0) in half units.
void WriteFillRectHalf(uint8_t* base, uint32_t gdl, uint32_t x1, uint32_t y1, uint32_t x2, uint32_t y2) {
  WriteFillRect(base, gdl, x1, y1, x2, y2, 1);
}

// ---- Narrow frames: the viewport and the depth-clear rect ----------------------------------------
// The viewport command 0xAF (sub_822501D0: r3 the command, r4 the guest address of a 4J Vp, 8 s32:
// vscale x, y, z, w then vtrans x, y, z, w, in quarter units; the interpreter takes the left edge as
// vtrans.x / 4 - vscale.x / 4). Its only encoder. On a narrow frame the command gets a moved copy from
// the frame's graphics memory (sub_82147338, the game's per-frame bump allocator; the interpreter reads
// it later in the same tick): the Vp itself is not changed, as the game emits some Vps again in the
// same frame (sub_8224BD18, sub_8224BAF0's one Vp per frame), which would move them twice.
extern "C" REX_FUNC(sub_822501D0) {
  if (const int s = pd::uw::NarrowShift()) {
    PPCContext a = ctx;
    a.r3.u64 = 32;
    sub_82147338(a, base);
    const uint32_t copy = a.r3.u32;
    if (copy && ctx.r4.u32) {
      std::memcpy(base + copy, base + ctx.r4.u32, 32);
      SetGuestS32(base, copy + 16, GuestS32(base, copy + 16) + 4 * s);
      ctx.r4.u64 = copy;
    }
  }
  __imp__sub_822501D0(ctx, base);
}

// The depth-clear rect 0x9F (sub_82250098: r3 the command, r4..r7 x, y, width, height in whole units;
// its one caller sub_8214D550 clears the view's depth). Moved on a narrow frame, unless it already
// covers the whole wide screen.
extern "C" REX_FUNC(sub_82250098) {
  if (const int s = pd::uw::NarrowShift())
    if (!(ctx.r4.s32 == 0 && ctx.r6.s32 >= pd::uw::UnitsWidth())) ctx.r4.u64 = uint32_t(ctx.r4.s32 + s);
  __imp__sub_82250098(ctx, base);
}

// The credits (and the alternative title, stage 92) set the 640-unit screen at each frame's drawing
// (sub_8224A2C8, from lv_render; its other caller is a stage-78 path the game never reaches), so they
// are narrow frames, in the middle. Their projection's shape (the vi's +12, used by the perspective
// sub_8214C440 draws them with) was set once at their start (credits_reset -> player_configure_vi
// sub_820F9350) from the wide screen: 1.75 at 21:9, 2.67 at 32:9, the 640-unit view's 4/3 times W/640.
// Put back to the 640-unit view's shape, or the backdrop and particles are squeezed across. Only a
// value wider than 4/3 is changed, so a frame already put back is left alone.
extern "C" REX_FUNC(sub_8224A2C8) {
  __imp__sub_8224A2C8(ctx, base);
  if (!pd::uw::Active()) return;
  uint32_t vi;
  std::memcpy(&vi, base + 0x825CC15C, 4);
  vi = __builtin_bswap32(vi);
  if (!vi) return;
  uint32_t bits;
  std::memcpy(&bits, base + vi + 12, 4);
  bits = __builtin_bswap32(bits);
  float aspect;
  std::memcpy(&aspect, &bits, 4);
  if (!(aspect > 1.4f && aspect < 4.0f)) return;
  const float fixed = float(double(aspect) * 640.0 / pd::uw::UnitsWidth());
  std::memcpy(&bits, &fixed, 4);
  bits = __builtin_bswap32(bits);
  std::memcpy(base + vi + 12, &bits, 4);
  static int logged = 0;
  if (logged < 4) {
    ++logged;
    REXLOG_INFO("[aspect] credits: projection shape {:.4f} -> {:.4f} (the 640-unit view's)", aspect, fixed);
  }
}
