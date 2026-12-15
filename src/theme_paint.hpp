// src/theme_paint.hpp -- the Win32 half of the suit.
//
// Given the numbers in theme.hpp, this header paints them: cached brushes and
// pens, the embedded typeface, the surface a control sits on, the VU meter, and
// three subclasses that let the standard button, combo and trackbar keep their own
// behaviour while wearing different colours.
//
// Nothing here knows about the application: no window handle, no setting file, no
// control name. A program opts in by answering WM_CTLCOLOR* with ThemeColor(), by
// calling DressControl() for the controls it builds, and by repainting after
// SetTheme() says the suit changed.
//
// Why WM_CTLCOLOR* is enough: an executable with no application manifest runs the
// common controls in comctl32 v5 mode, which honours the brush the parent returns.
// An owner-draw rewrite of every control would buy nothing extra.
#ifndef CINDYLOOPER_THEME_PAINT_HPP
#define CINDYLOOPER_THEME_PAINT_HPP

#include <windows.h>
#include <commctrl.h>
#include <dwmapi.h>

#include <cmath>
#include <cstring>
#include <utility>
#include <vector>

#include "theme.hpp"

namespace th {

constexpr const char* kRoleProperty = "CindyRole";
constexpr int kRoleLabel   = 0;   // a caption, on whatever surface contains it
constexpr int kRolePanel   = 1;   // the frame that contains the captions
constexpr int kRoleDisplay = 2;   // the box a value is read out of
constexpr int kRoleControl = 3;   // an interactive control, painted by itself

constexpr const char* kHoverProperty = "CindyHover";
// The band a group title owns: DejaVu at 10 px needs 16 px of line, and the title
// is bold, so the band is one row plus its breathing room.
constexpr int kCaptionBand = 18;
constexpr int kEdge        = rn::kChromeEdge;

COLORREF Cr(rn::Rgb c) { return RGB(c.r, c.g, c.b); }

// The meters and the labels repaint many times a second, so every brush and pen
// goes through a cache: one object per colour, dropped when the suit changes.
inline std::vector<std::pair<uint32_t, HBRUSH>> g_brushCache;
inline std::vector<std::pair<uint32_t, HPEN>> g_penCache;

HBRUSH RBrush(rn::Rgb c)
{
  const uint32_t key = c.argb();
  for (const std::pair<uint32_t, HBRUSH>& e : g_brushCache)
    if (e.first == key) return e.second;
  HBRUSH b = CreateSolidBrush(Cr(c));
  if (b) g_brushCache.push_back(std::make_pair(key, b));
  return b;
}

HPEN RPen(rn::Rgb c, int width)
{
  const uint32_t key = c.argb() ^ (static_cast<uint32_t>(width & 0xFF) << 24);
  for (const std::pair<uint32_t, HPEN>& e : g_penCache)
    if (e.first == key) return e.second;
  HPEN p = CreatePen(PS_SOLID, width, Cr(c));
  if (p) g_penCache.push_back(std::make_pair(key, p));
  return p;
}

void FreeThemeGdi()
{
  for (const std::pair<uint32_t, HBRUSH>& e : g_brushCache) DeleteObject(e.second);
  for (const std::pair<uint32_t, HPEN>& e : g_penCache) DeleteObject(e.second);
  g_brushCache.clear();
  g_penCache.clear();
}

// ----------------------------------------------------------------- the fonts
// The kit's face is DejaVu, shipped inside the executable as RCDATA 130..132 and
// loaded with AddFontMemResourceEx: no font gets installed, the layout is the
// same on every machine, and the single-file rule holds. If a face is missing or
// does not load whole, the program falls back to the system face it used before.
inline const char* g_fontFamily = rn::kFont_standard.family;
inline const char* g_fontMonoFamily = rn::kFont_monospaced.family;
inline std::vector<HANDLE> g_fontFaces;
inline std::vector<std::pair<int, HFONT>> g_fontCache;
inline int g_fontDpiY = 96;

// Reads one face out of the executable and keeps it for the process. The handle
// stays open on purpose: the font must outlive the dialog that first needed it.
bool EmbedFont(HINSTANCE inst, UINT id)
{
  HRSRC rs = FindResourceA(inst, MAKEINTRESOURCEA(id), RT_RCDATA);
  if (!rs) return false;
  HGLOBAL re = LoadResource(inst, rs);
  const void* data = re ? LockResource(re) : nullptr;
  const DWORD size = static_cast<DWORD>(SizeofResource(inst, rs));
  if (!data || !size) return false;
  DWORD used = 0;
  const HANDLE face = AddFontMemResourceEx(const_cast<void*>(data), size, nullptr, &used);
  if (!face) return false;
  if (used != size) {   // a partial face would draw a partial alphabet
    RemoveFontMemResourceEx(face);
    return false;
  }
  g_fontFaces.push_back(face);
  return true;
}

// The three faces the kit names, taken from the RCDATA ids the caller's .rc file
// assigned them. A face that is missing does not stop the program: that family
// falls back to the system face the interface used before this kit existed.
void InitThemeFonts(HINSTANCE inst, UINT sansId, UINT boldId, UINT monoId)
{
  HDC dc = GetDC(nullptr);
  if (dc) {
    g_fontDpiY = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(nullptr, dc);
  }
  const bool sans = EmbedFont(inst, sansId);
  EmbedFont(inst, boldId);
  const bool mono = EmbedFont(inst, monoId);
  if (!sans) g_fontFamily = "Segoe UI";
  if (!mono) g_fontMonoFamily = "Segoe UI";
}

void FreeThemeFonts()
{
  for (const std::pair<int, HFONT>& e : g_fontCache) DeleteObject(e.second);
  g_fontCache.clear();
  for (HANDLE h : g_fontFaces) RemoveFontMemResourceEx(h);
  g_fontFaces.clear();
}

// One HFONT per (size, weight): the kit's scale is a handful of steps, so the
// cache never grows and no control has to own a font of its own.
HFONT FontOf(int px, bool bold)
{
  const int key = px * 2 + (bold ? 1 : 0);
  for (const std::pair<int, HFONT>& e : g_fontCache)
    if (e.first == key) return e.second;
  HFONT f = CreateFontA(-MulDiv(px, g_fontDpiY, 72), 0, 0, 0,
                        bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
                        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                        ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, g_fontFamily);
  if (f) g_fontCache.push_back(std::make_pair(key, f));
  return f;
}

HFONT MonoFontOf(int px)
{
  const int key = -(px * 2 + 1);
  for (const std::pair<int, HFONT>& e : g_fontCache)
    if (e.first == key) return e.second;
  HFONT f = CreateFontA(-MulDiv(px, g_fontDpiY, 72), 0, 0, 0, FW_NORMAL,
                        FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                        CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, FIXED_PITCH | FF_MODERN,
                        g_fontMonoFamily);
  if (f) g_fontCache.push_back(std::make_pair(key, f));
  return f;
}

HFONT UiFont() { return FontOf(rn::kFont_standard.px, false); }

// The font a control was given, so a painted control writes in the same face and
// size the system would have used for it.
HFONT ControlFont(HWND h)
{
  HFONT f = reinterpret_cast<HFONT>(SendMessageA(h, WM_GETFONT, 0, 0));
  return f ? f : UiFont();
}

// ------------------------------------------------------------------ surfaces
int RoleOf(HWND c)
{
  return static_cast<int>(reinterpret_cast<INT_PTR>(GetPropA(c, kRoleProperty)));
}

// What is behind a control. The frames of the mixer, the master row and the
// timing panel are real windows with real rectangles, so the containing panel is
// found by asking the siblings instead of by duplicating the layout numbers.
rn::Rgb SurfaceBehind(HWND c)
{
  HWND parent = GetParent(c);
  if (!parent) return rn::surface_base(g_pal);
  RECT mine;
  GetWindowRect(c, &mine);
  POINT mid{(mine.left + mine.right) / 2, mine.top + (mine.bottom - mine.top) / 2};
  for (HWND sib = GetWindow(parent, GW_CHILD); sib; sib = GetWindow(sib, GW_HWNDNEXT)) {
    if (sib == c || RoleOf(sib) != kRolePanel) continue;
    RECT r;
    GetWindowRect(sib, &r);
    if (PtInRect(&r, mid)) return rn::surface_raised(g_pal);
  }
  return rn::surface_base(g_pal);
}

rn::Rgb BackOf(HWND c, int role)
{
  if (role == kRolePanel) return rn::surface_raised(g_pal);
  if (role == kRoleDisplay) return rn::surface_inset(g_pal);
  return SurfaceBehind(c);
}

rn::Rgb TextOf(int role)
{
  // In the reference a caption is grey and only what you read out of a box is
  // white: the title of a panel is the brightest text on it.
  if (role == kRoleDisplay) return g_pal.value_box_font;
  if (role == kRolePanel) return rn::text_primary(g_pal);
  if (role == kRoleLabel) return rn::text_secondary(g_pal);
  return rn::text_primary(g_pal);
}

// Paints a control off-screen and shows it with a single blit. GDI writes reach
// the window as they happen, so a control built from a fill plus dozens of
// stripes is seen while it is being built, which is what reads as flicker on the
// strips. This is how the reference tracker presents its frame too, and it costs
// one bitmap per paint instead of one per primitive.
class Offscreen {
 public:
  Offscreen(HWND h, HDC target) : target_(target)
  {
    RECT rc{};
    GetClientRect(h, &rc);
    w_ = rc.right - rc.left;
    h_ = rc.bottom - rc.top;
    if (w_ <= 0 || h_ <= 0) return;
    mem_ = CreateCompatibleDC(target);
    if (!mem_) return;
    bmp_ = CreateCompatibleBitmap(target, w_, h_);
    if (!bmp_) { DeleteDC(mem_); mem_ = nullptr; return; }
    old_ = SelectObject(mem_, bmp_);
    // A fresh bitmap holds nothing, and a control may paint only part of its
    // area (a group box paints its frame), so the surface it sits on goes down
    // first.
    const RECT full{0, 0, w_, h_};
    FillRect(mem_, &full, RBrush(SurfaceBehind(h)));
  }

  // The DC to draw on: the memory one, or the window itself if no bitmap could
  // be made, so a paint always happens.
  HDC dc() const { return mem_ ? mem_ : target_; }

  void Present() const
  {
    if (mem_) BitBlt(target_, 0, 0, w_, h_, mem_, 0, 0, SRCCOPY);
  }

  ~Offscreen()
  {
    if (!mem_) return;
    if (old_) SelectObject(mem_, old_);
    DeleteDC(mem_);
    if (bmp_) DeleteObject(bmp_);
  }

  Offscreen(const Offscreen&) = delete;
  Offscreen& operator=(const Offscreen&) = delete;

 private:
  HDC target_ = nullptr;
  HDC mem_ = nullptr;
  HBITMAP bmp_ = nullptr;
  HGDIOBJ old_ = nullptr;
  int w_ = 0;
  int h_ = 0;
};

// The relief of the kit: a flat fill with one pixel lighter on top and left,
// darker on bottom and right. No gradient, no shadow, no bitmap.
void FillBevel(HDC dc, const RECT& rc, rn::Rgb back, const rn::Edges& edge)
{
  FillRect(dc, &rc, RBrush(back));
  if (rc.right - rc.left < 3 || rc.bottom - rc.top < 3) return;
  HGDIOBJ old = SelectObject(dc, RPen(edge.top, kEdge));
  MoveToEx(dc, rc.left, rc.bottom - 2, nullptr);
  LineTo(dc, rc.left, rc.top);
  LineTo(dc, rc.right - 1, rc.top);
  SelectObject(dc, RPen(edge.bottom, kEdge));
  MoveToEx(dc, rc.right - 1, rc.top + 1, nullptr);
  LineTo(dc, rc.right - 1, rc.bottom - 1);
  LineTo(dc, rc.left, rc.bottom - 1);
  SelectObject(dc, old);
}

// The kit sinks a value box instead of raising it: dark above, light under, so a
// readout looks carved into the panel it belongs to.
void FillSunken(HDC dc, const RECT& rc, rn::Rgb back)
{
  FillBevel(dc, rc, back, rn::Bevel(back, 1.0 - rn::kContrastAdj));
}

// ------------------------------------------------------------------ VU meter
// The kit's meter, read pixel by pixel off the reference strip: the bar is 11 px
// thick and carries no frame of its own, and it is striped on a 2 px period over a
// dark channel - a lit segment is a row of the ramp plus a row of black over it, an
// unlit one is a row of #303030 over the #222222 of the channel.
// The reference pairs its lit rows at 0.842 (#F2A900 over #CC9100), which on this
// screen is not enough: the bar reads as one continuous colour. The dim row is
// therefore the same colour at black 75%, which is what makes the dash visible.
// The peak is a 2 px band in vu_meter_peak (#DE622F, the same value the kit ships),
// and vu_meter_back_clipped is the back of the bar once the signal is at the end.
// Turned sideways for the horizontal run of this mixer: the stripes become columns,
// because in the reference they always cross the travel.
constexpr double kStripeDim      = 0.25;   // the gap row: black at 75% of the stripe
constexpr double kUnlitMix       = 0.09;   // #222222 -> #303030 against vu_meter_meter
constexpr int    kBarThickness   = 11;     // measured across the travel
constexpr int    kStripePitch    = 2;

inline double LevelFraction(float linearPeak)
{
  if (linearPeak <= 0.001f) return 0.0;
  const double db = 20.0 * std::log10(static_cast<double>(linearPeak));
  const double f = (db + 48.0) / 48.0;   // -48 dBFS at the start, 0 dBFS at the end
  return f < 0.0 ? 0.0 : (f > 1.0 ? 1.0 : f);
}

inline rn::Rgb MeterRamp(double f)
{
  // Green to amber to red. The kit's own top token, vu_meter_meter_high (#F00251),
  // carries as much blue as a third of its red and turns violet on a bar this thin,
  // so the end of the ramp is taken from vu_meter_back_clipped (#FF1200): the red the
  // meter is already allowed to show when the signal reaches the end of the travel.
  if (f <= 0.42)
    return rn::Mix(g_pal.vu_meter_meter_low, g_pal.vu_meter_meter_middle, f / 0.42);
  if (f <= 0.68)
    return rn::Mix(g_pal.vu_meter_meter_middle, g_pal.vu_meter_back_clipped, (f - 0.42) / 0.26);
  return g_pal.vu_meter_back_clipped;
}

rn::Rgb VuBarDark()
{
  // Darkened past the inset surface, which is what the reference gap row is.
  return rn::Scaled(rn::surface_inset(g_pal), 0.82);
}

inline void PaintMeter(HDC dc, HWND h, const RECT& rc, double level, double hold)
{
  FillRect(dc, &rc, RBrush(SurfaceBehind(h)));
  const int cy = (rc.top + rc.bottom) / 2;
  const RECT bar{ rc.left + 1, cy - kBarThickness / 2, rc.right - 1, cy + kBarThickness / 2 + 1 };
  const int barW = bar.right - bar.left;
  if (barW <= 0) return;

  const bool clipped = level >= 0.995;
  const rn::Rgb dark = clipped ? g_pal.vu_meter_back_clipped : VuBarDark();
  const rn::Rgb unlit = rn::Mix(dark, g_pal.vu_meter_meter, kUnlitMix);
  FillRect(dc, &bar, RBrush(dark));
  for (int x = 0; x < barW; x += kStripePitch)
  {
    const double frac = (x + 0.5) / barW;
    const bool lit = frac <= level;
    const rn::Rgb bright = lit ? MeterRamp(frac) : unlit;
    const RECT head{ bar.left + x, bar.top, bar.left + x + 1, bar.bottom };
    FillRect(dc, &head, RBrush(bright));
    // Only what is lit carries the second row of the pair: measured, the dark row of
    // an unlit segment is the channel itself (#222222), while a lit one is its colour
    // pulled down to a quarter, which is the dash the bar is read by.
    if (!lit || x + 1 >= barW) continue;
    const RECT tail{ bar.left + x + 1, bar.top, bar.left + x + 2, bar.bottom };
    FillRect(dc, &tail, RBrush(rn::Scaled(bright, kStripeDim)));
  }
  if (hold > level)
  {
    int px = bar.left + static_cast<int>(hold * barW);
    if (px > bar.right - 2) px = bar.right - 2;
    const RECT peak{ px, bar.top, px + 2, bar.bottom };
    FillRect(dc, &peak, RBrush(g_pal.vu_meter_peak));
  }
}

// ------------------------------------------------------------- fader geometry
// The grip of the kit is the size its own blending bitmap carries: HSliderBlending
// is 18x12, and the reference strip shows exactly that - a block 12 px across the
// travel, 1 px dark caps at both ends of it, body #5E5E5E at the top falling to
// #585858 at the bottom over a button_back face. The channel underneath is 6 px of
// vu slider green between two pixels of the darkest surface in the theme.
constexpr int    kGripHit      = 11;    // what comctl32 hit-tests, so a click lands
constexpr int    kGripAcross   = 12;    // measured across the travel, HSliderBlending
constexpr int    kGripAlong    = 18;    // HSliderBlending 18x12
constexpr int    kChannelHigh  = 6;     // measured green rows of the reference track
constexpr double kCapScale     = 0.29;  // #5B5B5B -> #1A1A1A, the caps of the grip
constexpr double kGripTopScale = 1.05;  // #5E5E5E at the top of the measured body
constexpr double kGripLowScale = 0.965; // #585858 at the bottom of it

// Where the centre of a fader's grip sits for a value, in that control's own
// coordinates. The scale drawn under the fader asks the same question, so the tick
// of a mark lands where the grip covers the track for that same value.
inline int GripCentre(int width, int pos, int lo, int hi)
{
  if (hi <= lo) hi = lo + 1;
  if (pos < lo) pos = lo;
  if (pos > hi) pos = hi;
  const int half = kGripHit / 2;
  const int travel = (width - half) - half - kGripHit;
  const int step = static_cast<int>(
      (static_cast<long long>(pos - lo) * travel + (hi - lo) / 2) / (hi - lo));
  return half + step + kGripHit / 2;
}

// WM_CTLCOLOR* of the three windows: one answer, so a label in the mixer, in the
// timing panel and in the options dialog all pick their colour the same way.
HBRUSH ThemeColor(HWND ctl, HDC dc)
{
  char cls[24] = {};
  GetClassNameA(ctl, cls, static_cast<int>(sizeof(cls)));
  // The drop-down list is not a control this program creates; it follows the
  // value box it was opened from.
  const int role = !std::strcmp(cls, "ComboLBox") ? kRoleDisplay : RoleOf(ctl);
  const rn::Rgb back = BackOf(ctl, role);
  SetBkColor(dc, Cr(back));
  SetTextColor(dc, Cr(TextOf(role)));
  return RBrush(back);
}

// The title bar belongs to the desktop, not to the program: with dwmapi it is
// asked for the dark variant so it matches the panel underneath it.
void EnableDarkTitle(HWND h)
{
  if (!h) return;
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
  const BOOL on = TRUE;
  DwmSetWindowAttribute(h, DWMWA_USE_IMMERSIVE_DARK_MODE, &on, sizeof(on));
}
// The suit changed while the program is open: every surface, including the one
// behind each child control, has to be laid down again.
void RepaintTheme(HWND h)
{
  if (!h || !IsWindow(h)) return;
  RedrawWindow(h, nullptr, nullptr,
               RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}
// ---------------------------------------------------------------- subclasses
// The three subclasses only answer WM_PAINT: the click, the caret, the keyboard
// and the drop-down stay with the control itself, so nothing here changes what a
// control does, only what it looks like.
inline WNDPROC g_btnPrev = nullptr;
inline WNDPROC g_cmbPrev = nullptr;
inline WNDPROC g_trkPrev = nullptr;

bool IsHovered(HWND h) { return GetPropA(h, kHoverProperty) != nullptr; }
bool IsPressed(HWND h) { return GetCapture() == h && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0; }

// A state the kit colours (mouse in, mouse out, button up, focus, enabled, new
// text) asks for a repaint; the message itself always continues unchanged.
void TouchThemeState(HWND h, UINT m)
{
  switch (m) {
    case WM_MOUSEMOVE:
      if (!IsHovered(h)) {
        SetPropA(h, kHoverProperty, reinterpret_cast<HANDLE>(1));
        TRACKMOUSEEVENT tme{};
        tme.cbSize = sizeof(tme);
        tme.dwFlags = TME_LEAVE;
        tme.hwndTrack = h;
        TrackMouseEvent(&tme);
        InvalidateRect(h, nullptr, FALSE);
      }
      break;
    case WM_MOUSELEAVE:
      if (IsHovered(h)) {
        RemovePropA(h, kHoverProperty);
        InvalidateRect(h, nullptr, FALSE);
      }
      break;
    case WM_ENABLE:
    case WM_LBUTTONUP:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_SETTEXT:
      InvalidateRect(h, nullptr, FALSE);
      break;
    default:
      break;
  }
}

void PaintThemeGroup(HWND h, HDC dc, const RECT& rc)
{
  FillRect(dc, &rc, RBrush(SurfaceBehind(h)));
  RECT body{rc.left + kEdge, rc.top + kCaptionBand, rc.right - kEdge, rc.bottom - kEdge};
  const rn::Rgb raised = rn::surface_raised(g_pal);
  FillBevel(dc, body, raised, rn::BodyBevel(raised));

  char text[96] = {};
  if (GetWindowTextA(h, text, static_cast<int>(sizeof(text)) - 1) <= 0) return;
  HGDIOBJ old = SelectObject(dc, FontOf(rn::kFont_standard.px, true));
  const int prevBk = SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, Cr(TextOf(kRolePanel)));
  RECT cap{rc.left + 8, rc.top, rc.right - 4, rc.top + kCaptionBand};
  DrawTextA(dc, text, -1, &cap, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
  SetBkMode(dc, prevBk);
  SelectObject(dc, old);
}

void PaintThemeToggle(HWND h, HDC dc, const RECT& rc, bool radio)
{
  const rn::Rgb back = SurfaceBehind(h);
  FillRect(dc, &rc, RBrush(back));
  const bool enabled = IsWindowEnabled(h);
  const bool checked = SendMessageA(h, BM_GETCHECK, 0, 0) == BST_CHECKED;

  const int box = 12;
  const int by = (rc.top + rc.bottom - box) / 2;
  RECT mark{rc.left + 1, by, rc.left + 1 + box, by + box};
  rn::Rgb face = checked ? rn::accent(g_pal) : rn::surface_inset(g_pal);
  if (!enabled) face = rn::Disabled(face);
  if (radio) {
    // A radio is a round mark, so it gets a round relief instead of the box.
    HGDIOBJ oldBrush = SelectObject(dc, RBrush(face));
    HGDIOBJ oldPen = SelectObject(dc, RPen(rn::ButtonBevel(face).bottom, kEdge));
    Ellipse(dc, mark.left, mark.top, mark.right, mark.bottom);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    if (checked) {
      RECT dot{mark.left + 4, mark.top + 4, mark.right - 3, mark.bottom - 3};
      FillRect(dc, &dot, RBrush(rn::text_on_accent(g_pal)));
    }
  } else {
    FillBevel(dc, mark, face, rn::ButtonBevel(face));
    if (checked) {
      // The tick is drawn, like the rest of the marks: no font, no image.
      const POINT v[3] = {{mark.left + 2, mark.top + 6},
                          {mark.left + 5, mark.bottom - 3},
                          {mark.right - 2, mark.top + 2}};
      HGDIOBJ old = SelectObject(dc, RPen(rn::text_on_accent(g_pal), 2));
      Polyline(dc, v, 3);
      SelectObject(dc, old);
    }
  }

  char text[96] = {};
  if (GetWindowTextA(h, text, static_cast<int>(sizeof(text)) - 1) <= 0) return;
  HGDIOBJ old = SelectObject(dc, ControlFont(h));
  const int prevBk = SetBkMode(dc, TRANSPARENT);
  rn::Rgb ink = checked ? rn::text_primary(g_pal) : rn::text_secondary(g_pal);
  if (!enabled) ink = rn::Disabled(ink);
  SetTextColor(dc, Cr(ink));
  RECT t{rc.left + box + 8, rc.top, rc.right, rc.bottom};
  DrawTextA(dc, text, -1, &t, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
  SetBkMode(dc, prevBk);
  SelectObject(dc, old);
}

void PaintThemePush(HWND h, HDC dc, const RECT& rc)
{
  const bool enabled = IsWindowEnabled(h);
  const bool checked = SendMessageA(h, BM_GETCHECK, 0, 0) == BST_CHECKED;
  rn::Rgb face = checked ? rn::control_selected(g_pal) : rn::control_default(g_pal);
  if (IsPressed(h)) face = rn::Pressed(face);
  else if (IsHovered(h) && enabled) face = rn::Hover(face);
  if (!enabled) face = rn::Disabled(face);
  FillBevel(dc, rc, face, rn::ButtonBevel(face));

  char text[96] = {};
  if (GetWindowTextA(h, text, static_cast<int>(sizeof(text)) - 1) <= 0) return;
  HGDIOBJ old = SelectObject(dc, ControlFont(h));
  const int prevBk = SetBkMode(dc, TRANSPARENT);
  rn::Rgb ink = checked ? rn::text_on_accent(g_pal) : rn::text_on_control(g_pal);
  if (!enabled) ink = rn::Disabled(ink);
  SetTextColor(dc, Cr(ink));
  RECT t{rc.left + 5, rc.top, rc.right - 5, rc.bottom};
  DrawTextA(dc, text, -1, &t, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
  SetBkMode(dc, prevBk);
  SelectObject(dc, old);
  if (GetFocus() == h) {
    RECT f{rc.left + 3, rc.top + 3, rc.right - 3, rc.bottom - 3};
    DrawFocusRect(dc, &f);
  }
}

void PaintThemeButton(HWND h, HDC dc)
{
  RECT rc;
  GetClientRect(h, &rc);
  const DWORD style = static_cast<DWORD>(GetWindowLongA(h, GWL_STYLE));
  const DWORD type = style & BS_TYPEMASK;
  if (type == BS_GROUPBOX) { PaintThemeGroup(h, dc, rc); return; }
  const bool pushLike = (style & BS_PUSHLIKE) != 0;
  const bool toggle = type == BS_CHECKBOX || type == BS_AUTOCHECKBOX ||
                      type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON;
  if (toggle && !pushLike) { PaintThemeToggle(h, dc, rc, type != BS_CHECKBOX && type != BS_AUTOCHECKBOX); return; }
  PaintThemePush(h, dc, rc);
}

LRESULT CALLBACK ThemeButtonProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  TouchThemeState(h, m);
  if (m == WM_PAINT) {
    PAINTSTRUCT ps{};
    HDC win = BeginPaint(h, &ps);
    Offscreen buf(h, win);
    PaintThemeButton(h, buf.dc());
    buf.Present();
    EndPaint(h, &ps);
    return 0;
  }
  return CallWindowProcA(g_btnPrev, h, m, w, l);
}

void PaintThemeCombo(HWND h, HDC dc)
{
  RECT rc;
  GetClientRect(h, &rc);
  const bool enabled = IsWindowEnabled(h);
  rn::Rgb face = rn::surface_inset(g_pal);
  if (IsPressed(h)) face = rn::Pressed(face);
  else if (IsHovered(h) && enabled) face = rn::Hover(face);
  if (!enabled) face = rn::Disabled(face);
  FillSunken(dc, rc, face);

  char text[128] = {};
  const LRESULT sel = SendMessageA(h, CB_GETCURSEL, 0, 0);
  if (sel >= 0) SendMessageA(h, CB_GETLBTEXT, static_cast<WPARAM>(sel),
                             reinterpret_cast<LPARAM>(text));
  HGDIOBJ old = SelectObject(dc, ControlFont(h));
  const int prevBk = SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, Cr(enabled ? g_pal.value_box_font : rn::Disabled(g_pal.value_box_font)));
  RECT t{rc.left + 6, rc.top, rc.right - 16, rc.bottom};
  DrawTextA(dc, text, -1, &t, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
  SetBkMode(dc, prevBk);
  SelectObject(dc, old);

  // The caret of the kit is a plain downward mark on the right of the box.
  const int cx = rc.right - 10, cy = (rc.top + rc.bottom) / 2;
  const POINT arrow[3] = {{cx - 3, cy - 2}, {cx + 3, cy - 2}, {cx, cy + 3}};
  HGDIOBJ oldPen = SelectObject(dc, RPen(rn::text_secondary(g_pal), 1));
  HGDIOBJ oldBrush = SelectObject(dc, RBrush(rn::text_secondary(g_pal)));
  Polygon(dc, arrow, 3);
  SelectObject(dc, oldPen);
  SelectObject(dc, oldBrush);
}

LRESULT CALLBACK ThemeComboProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  TouchThemeState(h, m);
  if (m == WM_PAINT) {
    PAINTSTRUCT ps{};
    HDC win = BeginPaint(h, &ps);
    Offscreen buf(h, win);
    PaintThemeCombo(h, buf.dc());
    buf.Present();
    EndPaint(h, &ps);
    return 0;
  }
  if (m == WM_LBUTTONUP || m == WM_CANCELMODE) InvalidateRect(h, nullptr, FALSE);
  return CallWindowProcA(g_cmbPrev, h, m, w, l);
}

void PaintThemeTrack(HWND h, HDC dc)
{
  RECT rc;
  GetClientRect(h, &rc);
  FillRect(dc, &rc, RBrush(SurfaceBehind(h)));

  // The geometry messages are not answered by the comctl32 build this program runs
  // against (no manifest, so v5), so the grip is placed from the value the control
  // holds, with the inset the control itself uses for hit-testing: the thumb lands
  // where a click expects it. The range is asked with a buffer, never with a null
  // lParam, and stays 0..100 when the control does not answer.
  int lo = 0, hi = 100;
  SendMessageA(h, TBM_GETRANGEMIN, 0, reinterpret_cast<LPARAM>(&lo));
  SendMessageA(h, TBM_GETRANGEMAX, 0, reinterpret_cast<LPARAM>(&hi));
  const int pos = static_cast<int>(SendMessageA(h, TBM_GETPOS, 0, 0));
  const int cx = GripCentre(rc.right - rc.left, pos, lo, hi);
  const int cy = (rc.top + rc.bottom) / 2;

  // The track of the reference: 6 px of vu slider green, one pixel of the darkest
  // surface on each side of it, running the whole width. In the shot the fader is at
  // the top of its travel so the green is lit end to end; the side the grip has not
  // reached yet is kept, dimmed, because on a horizontal run that is the only thing
  // that tells the two halves apart at a glance.
  const rn::Rgb edge = rn::surface_base(g_pal);   // #161616 against the measured #1A1A1A
  const RECT chan{ rc.left + 1, cy - kChannelHigh / 2 - 1, rc.right - 1,
                   cy + kChannelHigh / 2 + 1 };
  FillRect(dc, &chan, RBrush(edge));
  const rn::Rgb green = rn::accent_secondary(g_pal);
  const RECT lit{ chan.left + 1, cy - kChannelHigh / 2, cx, cy + kChannelHigh / 2 };
  FillRect(dc, &lit, RBrush(green));
  const RECT rest{ cx, cy - kChannelHigh / 2, chan.right - 1, cy + kChannelHigh / 2 };
  FillRect(dc, &rest, RBrush(rn::Scaled(green, 0.62)));

  rn::Rgb face = rn::control_default(g_pal);
  if (IsPressed(h)) face = rn::Pressed(face);
  else if (IsHovered(h)) face = rn::Hover(face);
  if (!IsWindowEnabled(h)) face = rn::Disabled(face);

  // The grip: 18x12, its body a shade brighter at the top than at the bottom exactly
  // as the measured rows of the reference fall (#5E5E5E to #585858 over a button_back
  // face), with the travel ends capped in the dark outline colour.
  const RECT grip{ cx - kGripAlong / 2, cy - kGripAcross / 2,
                   cx + kGripAlong / 2, cy + kGripAcross / 2 };
  const int high = grip.bottom - grip.top;
  for (int row = 0; row < high; ++row)
  {
    const double t = high > 1 ? static_cast<double>(row) / (high - 1) : 0.0;
    const double k = kGripTopScale + (kGripLowScale - kGripTopScale) * t;
    const RECT line{ grip.left, grip.top + row, grip.right, grip.top + row + 1 };
    FillRect(dc, &line, RBrush(rn::Scaled(face, k)));
  }
  const rn::Rgb cap = rn::Scaled(face, kCapScale);
  const RECT capL{ grip.left, grip.top, grip.left + 1, grip.bottom };
  const RECT capR{ grip.right - 1, grip.top, grip.right, grip.bottom };
  FillRect(dc, &capL, RBrush(cap));
  FillRect(dc, &capR, RBrush(cap));
}

// The scale of the reference fader, sideways: one mark per gain the track can reach,
// a tick crossing the band and the number under it in the grey of body_font, the way
// the reference writes 3 / 0 / -3 / -12 / -36 beside its channel. The marks themselves
// come from the caller: what a fader means is not a painting question.
struct FaderMark { int pos; char text[12]; };

void PaintFaderScale(HWND h, HDC dc, const RECT& rc, int lo, int hi,
                     const FaderMark* marks, int count)
{
  FillRect(dc, &rc, RBrush(SurfaceBehind(h)));
  const rn::Rgb ink = rn::text_secondary(g_pal);
  HGDIOBJ old = SelectObject(dc, UiFont());
  SetBkMode(dc, TRANSPARENT);
  const int width = rc.right - rc.left;
  for (int i = 0; i < count; ++i)
  {
    const int x = GripCentre(width, marks[i].pos, lo, hi);
    const RECT tick{ x, rc.top, x + 1, rc.top + 4 };
    FillRect(dc, &tick, RBrush(ink));
    // A mark at the very end of the travel would have half its number outside the
    // band, so the text is pushed back inside and the tick stays where the grip is.
    RECT text{ x - 16, rc.top + 4, x + 17, rc.bottom };
    if (text.left < rc.left) { text.right += rc.left - text.left; text.left = rc.left; }
    if (text.right > rc.right) { text.left -= text.right - rc.right; text.right = rc.right; }
    SetTextColor(dc, Cr(ink));
    DrawTextA(dc, marks[i].text, -1, &text, DT_CENTER | DT_SINGLELINE | DT_TOP);
  }
  SelectObject(dc, old);
}

LRESULT CALLBACK ThemeTrackProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  TouchThemeState(h, m);
  if (m == WM_PAINT) {
    // The channel and the thumb rectangles comctl32 reports are built while the
    // control paints itself. Swallowing the message leaves them empty, so the
    // native control stops hit-testing the thumb and TBM_GETTHUMBRECT answers with
    // nothing: the message is let through first and its classic pixels are covered
    // straight away, in the same pass, before anything reaches the screen.
    const LRESULT r = CallWindowProcA(g_trkPrev, h, m, w, l);
    HDC dc = GetDC(h);
    if (dc) {
      Offscreen buf(h, dc);
      PaintThemeTrack(h, buf.dc());
      buf.Present();
      ReleaseDC(h, dc);
    }
    return r;
  }
  if (m == WM_HSCROLL) {
    const LRESULT rr = CallWindowProcA(g_trkPrev, h, m, w, l);
    InvalidateRect(h, nullptr, FALSE);
    return rr;
  }
  return CallWindowProcA(g_trkPrev, h, m, w, l);
}

// Attaches the suit to one control. Done where the control is born, so a strip
// rebuilt later is dressed like the strips built at start-up.
void DressControl(HWND c, const char* cls)
{
  // The system's sunken edge is not needed: a value box is already dark, and a
  // light frame around it on a dark panel is noise. Only where the class brings
  // one along (the edit and the combo) it is taken off.
  if (!std::strcmp(cls, "EDIT") || !std::strcmp(cls, "COMBOBOX"))
    SetWindowLongPtrA(c, GWL_EXSTYLE,
                      GetWindowLongPtrA(c, GWL_EXSTYLE) &
                          ~static_cast<LONG_PTR>(WS_EX_CLIENTEDGE));
  if (!std::strcmp(cls, "BUTTON")) {
    if (!g_btnPrev)
      g_btnPrev = reinterpret_cast<WNDPROC>(
          SetWindowLongPtrA(c, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ThemeButtonProc)));
    else
      SetWindowLongPtrA(c, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ThemeButtonProc));
  } else if (!std::strcmp(cls, "COMBOBOX")) {
    if (!g_cmbPrev)
      g_cmbPrev = reinterpret_cast<WNDPROC>(
          SetWindowLongPtrA(c, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ThemeComboProc)));
    else
      SetWindowLongPtrA(c, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ThemeComboProc));
  } else if (!std::strcmp(cls, "msctls_trackbar32")) {
    if (!g_trkPrev)
      g_trkPrev = reinterpret_cast<WNDPROC>(
          SetWindowLongPtrA(c, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ThemeTrackProc)));
    else
      SetWindowLongPtrA(c, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&ThemeTrackProc));
  }
}

// The role of a control, from the way it was declared: a bordered empty static
// and a group box are frames, an empty static is where a value gets read out, a
// static with words in it is a caption.
int RoleFor(const char* cls, const char* text, DWORD style)
{
  if (!std::strcmp(cls, "BUTTON"))
    return (style & BS_TYPEMASK) == BS_GROUPBOX ? kRolePanel : kRoleControl;
  if (!std::strcmp(cls, "STATIC") || !std::strcmp(cls, "CindyLooperReadout")) {
    if (style & WS_BORDER) return kRolePanel;
    return (!text || !*text) ? kRoleDisplay : kRoleLabel;
  }
  if (!std::strcmp(cls, "EDIT") || !std::strcmp(cls, "COMBOBOX")) return kRoleDisplay;
  return kRoleControl;
}

}  // namespace th

#endif  // CINDYLOOPER_THEME_PAINT_HPP
