// NON EDITARE A MANO: generato da emit_cpp.ps1 a partire da
// C:\Program Files\Renoise 3.3.2 - RENOISE 3.3.2, tema base 'Default' (86 ruoli colore).
// Header-only, C++11, zero dipendenze. Riferimento: README.md e HANDOFF.md.
//
// Copia venduta qui dentro dal kit di design, 2026-12-11.porta solo NUMERI (colori,
// misure) e non nessun bitmap della skin Renoise, che resta proprietaria: i valori
// sono fatti funzionali, le bitmap no. `tests/theme-selftest.cpp` vincola questa
// copia ai valori misurati; rigenerare dal kit se cambia qualcosa.
#pragma once

#include <cstdint>
#include <cstddef>
#include <cmath>

namespace rn {

struct Rgb {
  uint8_t r, g, b;
  constexpr uint32_t argb() const { return 0xFF000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b); }
};

// Un ruolo per ciascuno degli 86 token del tema. I nomi corrispondono 1:1
// alle variabili CSS --rn-* ( trattini -> underscore ).
struct Palette {
  Rgb main_back;                      // #161616  L=0.0080  hue=0  [Main_Back]
  Rgb main_font;                      // #D7D7D7  L=0.6795  hue=0  [Main_Font]
  Rgb alternate_main_back;            // #BDBDBD  L=0.5089  hue=0  [Alternate_Main_Back]
  Rgb alternate_main_font;            // #D0D0D0  L=0.6308  hue=0  [Alternate_Main_Font]
  Rgb body_back;                      // #464646  L=0.0612  hue=0  [Body_Back]
  Rgb body_font;                      // #999999  L=0.3185  hue=0  [Body_Font]
  Rgb strong_body_font;               // #FFFFFF  L=1.0000  hue=0  [Strong_Body_Font]
  Rgb button_back;                    // #5B5B5B  L=0.1046  hue=0  [Button_Back]
  Rgb button_font;                    // #FDFDFD  L=0.9823  hue=0  [Button_Font]
  Rgb button_highlight_font;          // #E9855C  L=0.3487  hue=17  [Button_Highlight_Font]
  Rgb selected_button_back;           // #DA602D  L=0.2346  hue=18  [Selected_Button_Back]
  Rgb selected_button_font;           // #141414  L=0.0070  hue=0  [Selected_Button_Font]
  Rgb selection_back;                 // #F16A32  L=0.2924  hue=18  [Selection_Back]
  Rgb selection_font;                 // #141414  L=0.0070  hue=0  [Selection_Font]
  Rgb stand_by_selection_back;        // #646464  L=0.1274  hue=0  [StandBy_Selection_Back]
  Rgb stand_by_selection_font;        // #FFFFFF  L=1.0000  hue=0  [StandBy_Selection_Font]
  Rgb midi_mapping_back;              // #279C63  L=0.2511  hue=151  [Midi_Mapping_Back]
  Rgb midi_mapping_font;              // #05140D  L=0.0056  hue=152  [Midi_Mapping_Font]
  Rgb tool_tip_back;                  // #FFFFFF  L=1.0000  hue=0  [ToolTip_Back]
  Rgb tool_tip_font;                  // #414141  L=0.0529  hue=0  [ToolTip_Font]
  Rgb value_box_back;                 // #2A2A2A  L=0.0232  hue=0  [ValueBox_Back]
  Rgb value_box_font;                 // #F6F6F6  L=0.9216  hue=0  [ValueBox_Font]
  Rgb value_box_font_icons;           // #ADADAD  L=0.4179  hue=0  [ValueBox_Font_Icons]
  Rgb scrollbar;                      // #4D4D4D  L=0.0742  hue=0  [Scrollbar]
  Rgb slider;                         // #2A905E  L=0.2125  hue=151  [Slider]
  Rgb folder;                         // #B95223  L=0.1647  hue=19  [Folder]
  Rgb pattern_default_back;           // #151515  L=0.0075  hue=0  [Pattern_Default_Back]
  Rgb pattern_default_font;           // #949494  L=0.2961  hue=0  [Pattern_Default_Font]
  Rgb pattern_default_font_volume;    // #D4CE2A  L=0.5831  hue=58  [Pattern_Default_Font_Volume]
  Rgb pattern_default_font_panning;   // #9ED68C  L=0.5726  hue=105  [Pattern_Default_Font_Panning]
  Rgb pattern_default_font_pitch;     // #B45022  L=0.1556  hue=19  [Pattern_Default_Font_Pitch]
  Rgb pattern_default_font_delay;     // #42C1EA  L=0.4524  hue=195  [Pattern_Default_Font_Delay]
  Rgb pattern_default_font_global;    // #FD9715  L=0.4307  hue=34  [Pattern_Default_Font_Global]
  Rgb pattern_default_font_other;     // #BA68BB  L=0.2393  hue=299  [Pattern_Default_Font_Other]
  Rgb pattern_default_font_dsp_fx;    // #DBDBDB  L=0.7084  hue=0  [Pattern_Default_Font_DspFx]
  Rgb pattern_default_font_unused;    // #9C9C9C  L=0.3325  hue=0  [Pattern_Default_Font_Unused]
  Rgb pattern_highlighted_back;       // #292929  L=0.0222  hue=0  [Pattern_Highlighted_Back]
  Rgb pattern_highlighted_font;       // #FFFFFF  L=1.0000  hue=0  [Pattern_Highlighted_Font]
  Rgb pattern_highlighted_font_volume;// #BFAE26  L=0.4149  hue=53  [Pattern_Highlighted_Font_Volume]
  Rgb pattern_highlighted_font_panning;// #81AF72  L=0.3654  hue=105  [Pattern_Highlighted_Font_Panning]
  Rgb pattern_highlighted_font_pitch; // #9B441D  L=0.1119  hue=19  [Pattern_Highlighted_Font_Pitch]
  Rgb pattern_highlighted_font_delay; // #3DB4DA  L=0.3870  hue=195  [Pattern_Highlighted_Font_Delay]
  Rgb pattern_highlighted_font_global;// #C67610  L=0.2500  hue=34  [Pattern_Highlighted_Font_Global]
  Rgb pattern_highlighted_font_other; // #9A569B  L=0.1589  hue=299  [Pattern_Highlighted_Font_Other]
  Rgb pattern_highlighted_font_dsp_fx;// #E5E5E5  L=0.7835  hue=0  [Pattern_Highlighted_Font_DspFx]
  Rgb pattern_highlighted_font_unused;// #9C9C9C  L=0.3325  hue=0  [Pattern_Highlighted_Font_Unused]
  Rgb pattern_play_position_back;     // #994000  L=0.1044  hue=25  [Pattern_PlayPosition_Back]
  Rgb pattern_play_position_font;     // #FFFFFF  L=1.0000  hue=0  [Pattern_PlayPosition_Font]
  Rgb pattern_center_bar_back;        // #282828  L=0.0212  hue=0  [Pattern_CenterBar_Back]
  Rgb pattern_center_bar_font;        // #FFFFFF  L=1.0000  hue=0  [Pattern_CenterBar_Font]
  Rgb pattern_center_bar_back_stand_by;// #202020  L=0.0144  hue=0  [Pattern_CenterBar_Back_StandBy]
  Rgb pattern_center_bar_font_stand_by;// #7D7D7D  L=0.2051  hue=0  [Pattern_CenterBar_Font_StandBy]
  Rgb pattern_selection;              // #803918  L=0.0758  hue=19  [Pattern_Selection]
  Rgb pattern_stand_by_selection;     // #565656  L=0.0931  hue=0  [Pattern_StandBy_Selection]
  Rgb pattern_mute_state;             // #B95223  L=0.1647  hue=19  [Pattern_Mute_State]
  Rgb automation_grid;                // #666666  L=0.1329  hue=0  [Automation_Grid]
  Rgb automation_line_edge;           // #72B386  L=0.3754  hue=138  [Automation_Line_Edge]
  Rgb automation_line_fill;           // #289C62  L=0.2511  hue=150  [Automation_Line_Fill]
  Rgb automation_point;               // #F1F1F1  L=0.8796  hue=0  [Automation_Point]
  Rgb automation_marker_play;         // #E34500  L=0.2059  hue=18  [Automation_Marker_Play]
  Rgb automation_marker_single;       // #E34500  L=0.2059  hue=18  [Automation_Marker_Single]
  Rgb automation_marker_pair;         // #E34500  L=0.2059  hue=18  [Automation_Marker_Pair]
  Rgb automation_marker_diamond;      // #E24400  L=0.2030  hue=18  [Automation_Marker_Diamond]
  Rgb vu_meter_meter;                 // #B7B7B7  L=0.4735  hue=0  [VuMeter_Meter]
  Rgb vu_meter_meter_low;             // #00CC5E  L=0.4399  hue=148  [VuMeter_Meter_Low]
  Rgb vu_meter_meter_middle;          // #F2AD00  L=0.4876  hue=43  [VuMeter_Meter_Middle]
  Rgb vu_meter_meter_high;            // #F00251  L=0.1916  hue=340  [VuMeter_Meter_High]
  Rgb vu_meter_peak;                  // #DE622F  L=0.2447  hue=17  [VuMeter_Peak]
  Rgb vu_meter_back_normal;           // #747474  L=0.1746  hue=0  [VuMeter_Back_Normal]
  Rgb vu_meter_back_clipped;          // #FF1200  L=0.2169  hue=4  [VuMeter_Back_Clipped]
  Rgb default_color_01;               // #A62929  L=0.0985  hue=0  [Default_Color_01]
  Rgb default_color_02;               // #A65029  L=0.1400  hue=19  [Default_Color_02]
  Rgb default_color_03;               // #A67629  L=0.2122  hue=37  [Default_Color_03]
  Rgb default_color_04;               // #A69029  L=0.2821  hue=49  [Default_Color_04]
  Rgb default_color_05;               // #A1A629  L=0.3501  hue=62  [Default_Color_05]
  Rgb default_color_06;               // #76A62F  L=0.3133  hue=84  [Default_Color_06]
  Rgb default_color_07;               // #47A62F  L=0.2882  hue=108  [Default_Color_07]
  Rgb default_color_08;               // #3FA66A  L=0.2937  hue=145  [Default_Color_08]
  Rgb default_color_09;               // #29A699  L=0.3004  hue=174  [Default_Color_09]
  Rgb default_color_10;               // #2974A6  L=0.1572  hue=204  [Default_Color_10]
  Rgb default_color_11;               // #293BA6  L=0.0635  hue=231  [Default_Color_11]
  Rgb default_color_12;               // #5F3AA6  L=0.0821  hue=261  [Default_Color_12]
  Rgb default_color_13;               // #8A29A6  L=0.0974  hue=287  [Default_Color_13]
  Rgb default_color_14;               // #8C2383  L=0.0842  hue=305  [Default_Color_14]
  Rgb default_color_15;               // #A62976  L=0.1100  hue=323  [Default_Color_15]
  Rgb default_color_16;               // #A62950  L=0.1027  hue=341  [Default_Color_16]
};

// Inizializzazione POSIZIONALE: i designated initializer (.campo = ...) sono C++20.
// LORDINE segue fedelmente la dichiarazione di Palette, e ogni valore e commentato.
constexpr Palette kDefault = {
  Rgb{0x16,0x16,0x16}, // main_back
  Rgb{0xD7,0xD7,0xD7}, // main_font
  Rgb{0xBD,0xBD,0xBD}, // alternate_main_back
  Rgb{0xD0,0xD0,0xD0}, // alternate_main_font
  Rgb{0x46,0x46,0x46}, // body_back
  Rgb{0x99,0x99,0x99}, // body_font
  Rgb{0xFF,0xFF,0xFF}, // strong_body_font
  Rgb{0x5B,0x5B,0x5B}, // button_back
  Rgb{0xFD,0xFD,0xFD}, // button_font
  Rgb{0xE9,0x85,0x5C}, // button_highlight_font
  Rgb{0xDA,0x60,0x2D}, // selected_button_back
  Rgb{0x14,0x14,0x14}, // selected_button_font
  Rgb{0xF1,0x6A,0x32}, // selection_back
  Rgb{0x14,0x14,0x14}, // selection_font
  Rgb{0x64,0x64,0x64}, // stand_by_selection_back
  Rgb{0xFF,0xFF,0xFF}, // stand_by_selection_font
  Rgb{0x27,0x9C,0x63}, // midi_mapping_back
  Rgb{0x05,0x14,0x0D}, // midi_mapping_font
  Rgb{0xFF,0xFF,0xFF}, // tool_tip_back
  Rgb{0x41,0x41,0x41}, // tool_tip_font
  Rgb{0x2A,0x2A,0x2A}, // value_box_back
  Rgb{0xF6,0xF6,0xF6}, // value_box_font
  Rgb{0xAD,0xAD,0xAD}, // value_box_font_icons
  Rgb{0x4D,0x4D,0x4D}, // scrollbar
  Rgb{0x2A,0x90,0x5E}, // slider
  Rgb{0xB9,0x52,0x23}, // folder
  Rgb{0x15,0x15,0x15}, // pattern_default_back
  Rgb{0x94,0x94,0x94}, // pattern_default_font
  Rgb{0xD4,0xCE,0x2A}, // pattern_default_font_volume
  Rgb{0x9E,0xD6,0x8C}, // pattern_default_font_panning
  Rgb{0xB4,0x50,0x22}, // pattern_default_font_pitch
  Rgb{0x42,0xC1,0xEA}, // pattern_default_font_delay
  Rgb{0xFD,0x97,0x15}, // pattern_default_font_global
  Rgb{0xBA,0x68,0xBB}, // pattern_default_font_other
  Rgb{0xDB,0xDB,0xDB}, // pattern_default_font_dsp_fx
  Rgb{0x9C,0x9C,0x9C}, // pattern_default_font_unused
  Rgb{0x29,0x29,0x29}, // pattern_highlighted_back
  Rgb{0xFF,0xFF,0xFF}, // pattern_highlighted_font
  Rgb{0xBF,0xAE,0x26}, // pattern_highlighted_font_volume
  Rgb{0x81,0xAF,0x72}, // pattern_highlighted_font_panning
  Rgb{0x9B,0x44,0x1D}, // pattern_highlighted_font_pitch
  Rgb{0x3D,0xB4,0xDA}, // pattern_highlighted_font_delay
  Rgb{0xC6,0x76,0x10}, // pattern_highlighted_font_global
  Rgb{0x9A,0x56,0x9B}, // pattern_highlighted_font_other
  Rgb{0xE5,0xE5,0xE5}, // pattern_highlighted_font_dsp_fx
  Rgb{0x9C,0x9C,0x9C}, // pattern_highlighted_font_unused
  Rgb{0x99,0x40,0x00}, // pattern_play_position_back
  Rgb{0xFF,0xFF,0xFF}, // pattern_play_position_font
  Rgb{0x28,0x28,0x28}, // pattern_center_bar_back
  Rgb{0xFF,0xFF,0xFF}, // pattern_center_bar_font
  Rgb{0x20,0x20,0x20}, // pattern_center_bar_back_stand_by
  Rgb{0x7D,0x7D,0x7D}, // pattern_center_bar_font_stand_by
  Rgb{0x80,0x39,0x18}, // pattern_selection
  Rgb{0x56,0x56,0x56}, // pattern_stand_by_selection
  Rgb{0xB9,0x52,0x23}, // pattern_mute_state
  Rgb{0x66,0x66,0x66}, // automation_grid
  Rgb{0x72,0xB3,0x86}, // automation_line_edge
  Rgb{0x28,0x9C,0x62}, // automation_line_fill
  Rgb{0xF1,0xF1,0xF1}, // automation_point
  Rgb{0xE3,0x45,0x00}, // automation_marker_play
  Rgb{0xE3,0x45,0x00}, // automation_marker_single
  Rgb{0xE3,0x45,0x00}, // automation_marker_pair
  Rgb{0xE2,0x44,0x00}, // automation_marker_diamond
  Rgb{0xB7,0xB7,0xB7}, // vu_meter_meter
  Rgb{0x00,0xCC,0x5E}, // vu_meter_meter_low
  Rgb{0xF2,0xAD,0x00}, // vu_meter_meter_middle
  Rgb{0xF0,0x02,0x51}, // vu_meter_meter_high
  Rgb{0xDE,0x62,0x2F}, // vu_meter_peak
  Rgb{0x74,0x74,0x74}, // vu_meter_back_normal
  Rgb{0xFF,0x12,0x00}, // vu_meter_back_clipped
  Rgb{0xA6,0x29,0x29}, // default_color_01
  Rgb{0xA6,0x50,0x29}, // default_color_02
  Rgb{0xA6,0x76,0x29}, // default_color_03
  Rgb{0xA6,0x90,0x29}, // default_color_04
  Rgb{0xA1,0xA6,0x29}, // default_color_05
  Rgb{0x76,0xA6,0x2F}, // default_color_06
  Rgb{0x47,0xA6,0x2F}, // default_color_07
  Rgb{0x3F,0xA6,0x6A}, // default_color_08
  Rgb{0x29,0xA6,0x99}, // default_color_09
  Rgb{0x29,0x74,0xA6}, // default_color_10
  Rgb{0x29,0x3B,0xA6}, // default_color_11
  Rgb{0x5F,0x3A,0xA6}, // default_color_12
  Rgb{0x8A,0x29,0xA6}, // default_color_13
  Rgb{0x8C,0x23,0x83}, // default_color_14
  Rgb{0xA6,0x29,0x76}, // default_color_15
  Rgb{0xA6,0x29,0x50}, // default_color_16
};

// Ruoli semantici: usa questi nel codice di layout, cosi il tema resta sostituibile.
inline constexpr const Rgb& surface_base(const Palette& p) { return p.main_back; }
inline constexpr const Rgb& surface_raised(const Palette& p) { return p.body_back; }
inline constexpr const Rgb& surface_inset(const Palette& p) { return p.value_box_back; }
inline constexpr const Rgb& surface_chrome_alt(const Palette& p) { return p.alternate_main_back; }
inline constexpr const Rgb& control_default(const Palette& p) { return p.button_back; }
inline constexpr const Rgb& control_selected(const Palette& p) { return p.selected_button_back; }
inline constexpr const Rgb& accent(const Palette& p) { return p.selection_back; }
inline constexpr const Rgb& accent_soft(const Palette& p) { return p.stand_by_selection_back; }
inline constexpr const Rgb& accent_secondary(const Palette& p) { return p.slider; }
inline constexpr const Rgb& text_primary(const Palette& p) { return p.main_font; }
inline constexpr const Rgb& text_secondary(const Palette& p) { return p.body_font; }
inline constexpr const Rgb& text_strong(const Palette& p) { return p.strong_body_font; }
inline constexpr const Rgb& text_on_accent(const Palette& p) { return p.selection_font; }
inline constexpr const Rgb& text_on_control(const Palette& p) { return p.button_font; }
inline constexpr const Rgb& text_muted(const Palette& p) { return p.pattern_default_font_unused; }
inline constexpr const Rgb& border_scroll(const Palette& p) { return p.scrollbar; }
inline constexpr const Rgb& hint_mapping(const Palette& p) { return p.midi_mapping_back; }
inline constexpr const Rgb& danger(const Palette& p) { return p.vu_meter_back_clipped; }

// Modello di rilievo misurato dal tema: moltiplicatore sui canali, non ombre.
//  ButtonBevalAmount = 1.076000   BodyBevalAmount = 1.068000   ContrastAdjustment = 0.260000
constexpr double kButtonBevel = 1.076000;
constexpr double kBodyBevel   = 1.068000;
constexpr double kContrastAdj = 0.260000;

constexpr int Clamped(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }
constexpr Rgb Scaled(Rgb c, double k) {
  return Rgb{ (uint8_t)Clamped((int)(c.r * k + 0.5)), (uint8_t)Clamped((int)(c.g * k + 0.5)), (uint8_t)Clamped((int)(c.b * k + 0.5)) };
}
struct Edges { Rgb top; Rgb bottom; };
// Bordo schiarito sopra/sinistra, scurito sotto/destra: questo e il bevel Renoise.
constexpr Edges Bevel(Rgb back, double amount) {
  return Edges{ Scaled(back, amount), Scaled(back, 1.0 - kContrastAdj) };
}
constexpr Edges ButtonBevel(Rgb back) { return Bevel(back, kButtonBevel); }
constexpr Edges BodyBevel(Rgb back)   { return Bevel(back, kBodyBevel); }
// NOTA: hover/pressed sono una interpretazione. Il tema espone solo il delta
// di contrasto, la formula esatta del motore non e ricavabile dal binario.
constexpr Rgb Hover(Rgb back)   { return Scaled(back, 1.0 + kContrastAdj * 0.5); }
constexpr Rgb Pressed(Rgb back) { return Scaled(back, 1.0 - kContrastAdj); }
constexpr Rgb Disabled(Rgb back) { return Scaled(back, 0.72); }
// Interpolazione lineare tra due colori: serve alle rampe continue (meter, strip).
constexpr Rgb Mix(Rgb a, Rgb b, double t) {
  if (t < 0.0) t = 0.0;
  if (t > 1.0) t = 1.0;
  return Rgb{ (uint8_t)Clamped((int)(a.r + (b.r - a.r) * t + 0.5)),
              (uint8_t)Clamped((int)(a.g + (b.g - a.g) * t + 0.5)),
              (uint8_t)Clamped((int)(a.b + (b.b - a.b) * t + 0.5)) };
}

// Luminanza relativa sRGB (WCAG). Runtime perche pow() non e constexpr in C++11.
inline double Luminance(Rgb c) {
  const double ch[3] = { c.r / 255.0, c.g / 255.0, c.b / 255.0 };
  const double w[3] = { 0.2126, 0.7152, 0.0722 };
  double s = 0.0;
  for (int i = 0; i < 3; ++i)
    s += w[i] * (ch[i] <= 0.03928 ? ch[i] / 12.92 : std::pow((ch[i] + 0.055) / 1.055, 2.4));
  return s;
}
inline double Contrast(Rgb fg, Rgb bg) {
  const double a = Luminance(fg), b = Luminance(bg);
  const double hi = a > b ? a : b, lo = a > b ? b : a;
  return (hi + 0.05) / (lo + 0.05);
}
// Testo chiaro o scuro in automatico: utile per temi di terze parti non campionati.
inline Rgb BestTextOn(Rgb back) { return Contrast(Rgb{255,255,255}, back) >= Contrast(Rgb{0,0,0}, back) ? Rgb{255,255,255} : Rgb{0,0,0}; }

// Scala tipografica originale (Skin/Fonts/Config.xml + PatternConfig.xml).
// Valori piccoli voluti: Renoise e una griglia pixel, non usa font di sistema.
struct FontSpec { const char* family; int px; bool anti_alias; };
constexpr FontSpec kFont_standard                  { "DejaVu Sans", 10, true };
constexpr FontSpec kFont_standard_big              { "DejaVu Sans", 13, true };
constexpr FontSpec kFont_bold                      { "DejaVu Sans", 10, true };
constexpr FontSpec kFont_italic                    { "DejaVu Sans", 10, true };
constexpr FontSpec kFont_monospaced                { "DejaVu Sans Mono", 10, true };
constexpr FontSpec kFont_pattern_small             { "DejaVu Sans Mono", 9, true };
constexpr FontSpec kFont_pattern_normal            { "DejaVu Sans Mono", 11, true };
constexpr FontSpec kFont_pattern_big               { "DejaVu Sans Mono", 13, true };
constexpr FontSpec kFont_pattern_huge              { "DejaVu Sans Mono", 15, true };
constexpr const char* kFontUiFamily   = "DejaVuSans";
constexpr const char* kFontMonoFamily = "DejaVuSansMono";
// Scala su monitor moderni: moltiplica UN fattore uniforme, non ridisegnare i ruoli.
constexpr double kPixelGridBase = 10.0; // px di riferimento per il layout

// Geometria. PROVENIENZA DIVERSA: i valori da prefs sono regolabili
// dall utente; le ALTURE controllo vengono dai BMP di blending (misurati).
constexpr int kPref_PatternHSpacing               = 1;  // preferenza utente, valore di questa installazione
constexpr int kPref_PatternVSpacing               = 1;  // preferenza utente, valore di questa installazione
constexpr int kPref_UpperFrameHeight              = 116;  // preferenza utente, valore di questa installazione
constexpr int kPref_LowerFrameHeight              = 140;  // preferenza utente, valore di questa installazione
constexpr int kPref_UpperFrameInstrumentBoxWidth  = 220;  // preferenza utente, valore di questa installazione
constexpr int kPref_InstrumentBoxHeight           = 148;  // preferenza utente, valore di questa installazione
constexpr const char* kPref_InstrumentBoxIsVisible = "true";  // preferenza utente
constexpr int kPref_InstrumentEditorSidePaneWidth = 200;  // preferenza utente, valore di questa installazione
constexpr int kPref_DiskBrowserWidth              = 280;  // preferenza utente, valore di questa installazione
constexpr int kPref_DiskBrowserDirTreeHeight      = 0;  // preferenza utente, valore di questa installazione
constexpr int kPref_AutomationListWidth           = 200;  // preferenza utente, valore di questa installazione
constexpr int kPref_ModulationListWidth           = 150;  // preferenza utente, valore di questa installazione
constexpr int kPref_DspDeviceListWidth            = 200;  // preferenza utente, valore di questa installazione
constexpr int kPref_SampleEffectsListWidth        = 200;  // preferenza utente, valore di questa installazione
constexpr const char* kPref_PatternFont = "Normal";  // preferenza utente
constexpr int kPref_MasterScopeWidthInSamples     = 1024;  // preferenza utente, valore di questa installazione
constexpr int kPref_TrackScopeWidthInSamples      = 512;  // preferenza utente, valore di questa installazione
constexpr int kPref_SpectrumWindowSize            = 2048;  // preferenza utente, valore di questa installazione
constexpr int kPref_SongBrowserSplitterHeight     = 90;  // preferenza utente, valore di questa installazione
constexpr int kPref_ScriptingDialogSplitterSize   = 240;  // preferenza utente, valore di questa installazione
constexpr const char* kPref_WindowedModeSize = "1824,928";  // preferenza utente
constexpr const char* kPref_ActiveUpperFrameView = "Track Scopes";  // preferenza utente
constexpr const char* kPref_ActiveMiddleFrameView = "Patterns";  // preferenza utente
constexpr const char* kPref_ActiveLowerFrameView = "Track DSPs";  // preferenza utente

// Altezza nativa del chrome, dai bitmap di blending (Default set):
constexpr int kTex_BodyTexture_H                = 96;  // w=96 bpp=8 bytes=10296 (Default set)
constexpr int kTex_BodyTexture_W                = 96;  // larghezza nativa
constexpr int kTex_ButtonBlending_H             = 16;  // w=30 bpp=24 bytes=1526 (Default set)
constexpr int kTex_ButtonBlending_W             = 30;  // larghezza nativa
constexpr int kTex_ControlBarBlending_H         = 22;  // w=32 bpp=8 bytes=1782 (Default set)
constexpr int kTex_ControlBarBlending_W         = 32;  // larghezza nativa
constexpr int kTex_HScrollBarBlending_H         = 20;  // w=49 bpp=32 bytes=3976 (Default set)
constexpr int kTex_HScrollBarBlending_W         = 49;  // larghezza nativa
constexpr int kTex_HSliderBlending_H            = 12;  // w=18 bpp=24 bytes=726 (Default set)
constexpr int kTex_HSliderBlending_W            = 18;  // larghezza nativa
constexpr int kTex_InnerBodyTexture_H           = 96;  // w=96 bpp=8 bytes=10296 (Default set)
constexpr int kTex_InnerBodyTexture_W           = 96;  // larghezza nativa
constexpr int kTex_PanelBlending_H              = 109;  // w=30 bpp=8 bytes=4568 (Default set)
constexpr int kTex_PanelBlending_W              = 30;  // larghezza nativa
constexpr int kTex_PressedButtonBlending_H      = 16;  // w=30 bpp=24 bytes=1526 (Default set)
constexpr int kTex_PressedButtonBlending_W      = 30;  // larghezza nativa
constexpr int kTex_PressedRoundButtonBlending_H = 32;  // w=32 bpp=8 bytes=2104 (Default set)
constexpr int kTex_PressedRoundButtonBlending_W = 32;  // larghezza nativa
constexpr int kTex_RoundButtonBlending_H        = 32;  // w=32 bpp=8 bytes=2104 (Default set)
constexpr int kTex_RoundButtonBlending_W        = 32;  // larghezza nativa
constexpr int kTex_VScrollBarBlending_H         = 49;  // w=20 bpp=32 bytes=3976 (Default set)
constexpr int kTex_VScrollBarBlending_W         = 20;  // larghezza nativa
constexpr int kTex_VSliderBlending_H            = 18;  // w=12 bpp=24 bytes=702 (Default set)
constexpr int kTex_VSliderBlending_W            = 12;  // larghezza nativa

// Spaziatura griglia pattern: 1px reale tra le celle (PatternHSpacing/VSpacing).
constexpr int kCellGap = 1;
constexpr int kChromeEdge = 1; // spessore del bordo bevel in pixel

// Rampa categorica a 16 passi: hue equidistanti (~22.5 gradi) a saturazione fissa.
constexpr Rgb kCategorical[16] = {
  Rgb{0xA6,0x29,0x29}, // Default_Color_01
  Rgb{0xA6,0x50,0x29}, // Default_Color_02
  Rgb{0xA6,0x76,0x29}, // Default_Color_03
  Rgb{0xA6,0x90,0x29}, // Default_Color_04
  Rgb{0xA1,0xA6,0x29}, // Default_Color_05
  Rgb{0x76,0xA6,0x2F}, // Default_Color_06
  Rgb{0x47,0xA6,0x2F}, // Default_Color_07
  Rgb{0x3F,0xA6,0x6A}, // Default_Color_08
  Rgb{0x29,0xA6,0x99}, // Default_Color_09
  Rgb{0x29,0x74,0xA6}, // Default_Color_10
  Rgb{0x29,0x3B,0xA6}, // Default_Color_11
  Rgb{0x5F,0x3A,0xA6}, // Default_Color_12
  Rgb{0x8A,0x29,0xA6}, // Default_Color_13
  Rgb{0x8C,0x23,0x83}, // Default_Color_14
  Rgb{0xA6,0x29,0x76}, // Default_Color_15
  Rgb{0xA6,0x29,0x50}, // Default_Color_16
};

// Tint delle colonne effetto del pattern editor.
constexpr Rgb kPatternTint_volume  = Rgb{0xD4,0xCE,0x2A};
constexpr Rgb kPatternTint_panning = Rgb{0x9E,0xD6,0x8C};
constexpr Rgb kPatternTint_pitch   = Rgb{0xB4,0x50,0x22};
constexpr Rgb kPatternTint_delay   = Rgb{0x42,0xC1,0xEA};
constexpr Rgb kPatternTint_global  = Rgb{0xFD,0x97,0x15};
constexpr Rgb kPatternTint_other   = Rgb{0xBA,0x68,0xBB};
constexpr Rgb kPatternTint_dspfx   = Rgb{0xDB,0xDB,0xDB};
constexpr Rgb kPatternTint_unused  = Rgb{0x9C,0x9C,0x9C};

// Rampa di default dei COLORI TRACCIA: non sta nel tema, ogni traccia porta il proprio
// RGB nel documento canzone (<SequencerTrack><Color>). Questa e la sequenza con cui il
// motore la assegna alle tracce nuove (verificata su 19 canzoni + screenshot del tab Mix).
constexpr Rgb kTrackColorRamp[] = {
  Rgb{0xB2,0x50,0x50}, // track-01 hue=0
  Rgb{0xB2,0x80,0x50}, // track-02 hue=29.4
  Rgb{0xA9,0xB2,0x50}, // track-03 hue=65.5
  Rgb{0x60,0xB2,0x50}, // track-04 hue=110.2
  Rgb{0x50,0xB2,0x92}, // track-05 hue=160.4
  Rgb{0x50,0x71,0xB2}, // track-06 hue=219.8
  Rgb{0x88,0x50,0xB2}, // track-07 hue=274.3
  Rgb{0xB2,0x50,0x91}, // track-08 hue=320.2
};
constexpr std::size_t kTrackColorCount = 8;

}  // namespace rn
