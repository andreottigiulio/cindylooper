// src/theme.hpp -- the numbers of a suit, nothing else.
//
// Reusable half of the skin: a suit is a set of surface colours plus an accent,
// and this header turns one of the named suits into the palette the whole
// interface reads. It includes no Windows header on purpose: the same table can
// be used by a renderer, a test, or a program built for another toolkit.
//
// The numbers themselves come from src/renoise_theme.hpp, the design-kit survey:
// roles, the bevel model and the type scale. No bitmap, no icon, no file from the
// reference program is read or shipped -- only colour values.
#ifndef CINDYLOOPER_THEME_HPP
#define CINDYLOOPER_THEME_HPP

#include <cstdint>

#include "renoise_theme.hpp"

namespace th {

inline rn::Rgb Hex(unsigned v)
{
  return rn::Rgb{static_cast<uint8_t>((v >> 16) & 0xFFu),
                 static_cast<uint8_t>((v >> 8) & 0xFFu),
                 static_cast<uint8_t>(v & 0xFFu)};
}

// A variant of the kit changes surfaces and the accent only. The red, yellow and
// green of the track LEDs belong to the legend of the unit, not to the theme, so
// they keep the numbers of the reference palette in every suit below.
struct ThemeSpec {
  const char* name;
  unsigned mainBack, bodyBack, buttonBack, insetBack, accent, accentSel, standBy;
};

constexpr ThemeSpec kThemes[] = {
    {"Cenere",  0x161616, 0x464646, 0x5B5B5B, 0x2A2A2A, 0xF16A32, 0xDA602D, 0x646464},
    {"Notte",   0x121212, 0x333333, 0x3C3C3C, 0x1D1D1D, 0xF16A32, 0xDA602D, 0x4A4A4A},
    {"Morbido", 0x161616, 0x444444, 0x5B5B5B, 0x2A2A2A, 0xCD653A, 0xB85C33, 0x646464},
    {"Blu",     0x0F0F0F, 0x363636, 0x292929, 0x141414, 0x369EB3, 0x2E8799, 0x4A4A4A},
    {"Verde",   0x0F0F0F, 0x363636, 0x292929, 0x141414, 0x9EB336, 0x8A9C2F, 0x4A4A4A},
    {"Ambra",   0x0F0F0F, 0x363636, 0x292929, 0x141414, 0xB38D1B, 0x9C7B17, 0x4A4A4A},
    {"Rubino",  0x0F0F0F, 0x363636, 0x292929, 0x141414, 0xB33636, 0x9C2F2F, 0x4A4A4A},
};
constexpr int kNumThemes = static_cast<int>(sizeof(kThemes) / sizeof(kThemes[0]));

inline rn::Palette BuildPalette(int idx)
{
  rn::Palette p = rn::kDefault;
  const ThemeSpec& s = kThemes[idx];
  p.main_back               = Hex(s.mainBack);
  p.body_back               = Hex(s.bodyBack);
  p.button_back             = Hex(s.buttonBack);
  p.value_box_back          = Hex(s.insetBack);
  p.selection_back          = Hex(s.accent);
  p.selected_button_back    = Hex(s.accentSel);
  p.stand_by_selection_back = Hex(s.standBy);
  return p;
}

// The suit in use. Everything that paints reads these values instead of keeping
// a colour of its own, so one write here restyles the whole program.
inline rn::Palette g_pal = rn::kDefault;
inline int g_themeIndex = 0;

inline const char* ThemeName(int idx)
{
  return (idx >= 0 && idx < kNumThemes) ? kThemes[idx].name : kThemes[0].name;
}

// Loads one suit and returns whether a different one was worn before. The palette
// is written either way, so a program that starts on suit zero -- where the
// numbers differ from the kit's defaults -- still ends up wearing the suit named in
// its settings. The GDI objects built from the old numbers are owned by
// theme_paint.hpp, which the caller frees when this returns true.
inline bool SetTheme(int idx)
{
  if (idx < 0 || idx >= kNumThemes) idx = 0;
  const bool changed = idx != g_themeIndex;
  g_themeIndex = idx;
  g_pal = BuildPalette(idx);
  return changed;
}

}  // namespace th

#endif  // CINDYLOOPER_THEME_HPP
