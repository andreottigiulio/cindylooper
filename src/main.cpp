// main.cpp e "ASIO Pass": minimal single-driver ASIO pass-through with a
// tiny Win32 UI with a lock-free multi-channel loop mixer. The input is
// monitored and summed with every playing channel into one output channel.
//
// Targets the modernized ASIO SDK (strong-typed ASIOSampleRate class).
// Project rules: identifiers/comments in English, UI strings in Italian.

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#define WIN32_LEAN_AND_MEAN
#define IEEE754_64FLOAT 1  // Ensure ASIOSampleRate is typedef'd as double, not a struct
#include <windows.h>
#include <mmsystem.h>      // timeBeginPeriod for sub-16 ms UI refresh
#include <commctrl.h>      // msctls_trackbar32 for the mixer volume strips
#include <wininet.h>       // release check and update download over HTTPS
#include <wincrypt.h>      // SHA-256 of the downloaded zip
#include <objbase.h>       // CoInitializeEx/CoUninitialize (LEAN_AND_MEAN omits ole2)
#include <shlobj.h>        // folder picker, shell notifications
#include <mfapi.h>         // Media Foundation: FLAC export via sink writer
#include <mfidl.h>
#include <mfreadwrite.h>
#include <dwmapi.h>        // title bar of the window, dark like the panel

#include <asio.h>          // SDK: common/asio.h
#include <asiodrivers.h>   // SDK: host/asiodrivers.h

#ifndef _WIN64
#include <iasiothiscallresolver.h>  // 32-bit builds only
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>        // toupper for the ASIO4ALL driver-name match
#include <cwchar>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "json.h"          // minimal project.json reader (import)
#include "renoise_theme.hpp"  // design kit: colour roles, bevel model, type scale
#include "theme.hpp"       // the suits: a named colour set, no Win32 inside
#include "theme_paint.hpp" // the GDI half of a suit: brushes, typeface, subclasses

// The SDK dereferences this global inside ASIOExit() to close the current
// driver. It stays null unless the host publishes its driver-list object,
// which made every driver reload fault with a null 'this'.
extern AsioDrivers* asioDrivers;

namespace {

// The suit module is written to be lifted into another program, so it keeps its own
// namespace. Here its names are the ones the paint code uses.
using namespace th;

// ---------------------------------------------------------------- constants
constexpr const char* kAppClass = "CindyLooperMain";
constexpr const char* kOptClass = "CindyLooperOptions";
constexpr const char* kMeterClass = "CindyLooperMeter";
constexpr const char* kFaderScaleClass = "CindyLooperFaderScale";
constexpr const char* kBtnClass = "CindyLooperTrackBtn";
constexpr const char* kStopClass = "CindyLooperStopBtn";
constexpr const char* kUndoClass = "CindyLooperUndoBtn";
constexpr const char* kMuteClass = "CindyLooperMuteBtn";
constexpr const char* kReadoutClass = "CindyLooperReadout";
constexpr const char* kSplashClass = "CindyLooperSplash";
constexpr const char* kDockClass = "CindyLooperDock";
constexpr const char* kAppTitle = "CindyLooper";
constexpr const char* kIniSectionAudio = "Audio";
constexpr const char* kIniSectionTiming = "Timing";
constexpr UINT kMsgUnloadSelectedDriver = WM_APP + 121;
constexpr UINT kMsgUnloadDriverFromOk = WM_APP + 122;
// The tempo box answers to the main window, not to itself: what it types and
// what it commits is handled one message later, outside the edit's own code.
constexpr UINT kMsgTempoTyped = WM_APP + 123;
constexpr UINT kMsgTempoCommit = WM_APP + 124;

enum : int {
  IDC_BTN_OPTIONS = 1001,
  IDC_BTN_TOGGLE  = 1002,
  IDC_ST_STATUS   = 1003,
  IDC_ST_LOOP     = 1004,
  IDC_BTN_EXPORT  = 1006,
  IDC_BTN_IMPORT  = 1007,
  IDC_BTN_HELP    = 1008,   // reopens the first-run guide
  IDC_BTN_ALL     = 1009,   // the RC-505 [ALL START/STOP] button
  IDC_ST_POSITION = 1010,   // measure/beat + remaining time readout
  IDC_BTN_SPLASH_OK = 2101,
  IDC_CMB_DRIVER  = 2001,
  IDC_CMB_IN      = 2002,
  IDC_CMB_OUT     = 2003,
  IDC_CMB_RATE    = 2004,
  IDC_CMB_BUFFER  = 2005,
  IDC_ST_INFO     = 2006,
  IDC_BTN_CLOSE   = 2007,
  IDC_BTN_REFRESH = 2008,
  IDC_BTN_CONTROL_PANEL = 2009,
  IDC_BTN_OK      = 2010,
  IDC_CMB_REFRESH = 2011,
  IDC_BTN_ASIO4ALL = 2012,
  IDC_EDIT_TEMPO   = 2013,   // the tempo box: text with a format, not a list
  IDC_BTN_TAP      = 2014,
  IDC_CMB_BEAT     = 2015,
  IDC_CMB_LOOPLEN  = 2016,
  IDC_CMB_QUANTIZE = 2017,
  IDC_CMB_CIN_REC  = 2018,
  IDC_CMB_CIN_PLAY = 2019,
  IDC_CMB_MEASURE_BASE = 2020,   // one per mixer channel: base + channel
  IDC_ST_MEASURE_BASE  = 2040,   // the channel number under each of them
  IDC_CHK_ALL_BASE     = 2060,   // "All Start": does TUTTI play this channel?
  IDC_TAB_CH_BASE      = 2080,   // which channel the per-track block below edits
  IDC_CMB_FADE         = 2100,   // Play:Fade Time, in measures
  IDC_CMB_STARTMODE    = 2120,   // Track:StartMode of the selected channel
  IDC_CMB_STOPMODE     = 2121,   // Track:StopMode of the selected channel
  IDC_CHK_REVERSE      = 2122,   // Track:Reverse of the selected channel
  IDC_CHK_ONESHOT      = 2123,   // Track:One-Shot of the selected channel
  IDC_CHK_LOOPSYNC     = 2124,   // Track:Loop Sync of the selected channel
  IDC_CMB_THEME        = 2140,   // which colour set the interface is wearing
  // Session metronome: a latching on/off, not a per-track setting.
  IDC_BTN_METRONOME    = 2130,
  // The sequencer: two keys and what they hold, inside the dock under both columns.
  IDC_BTN_SEQ_ARM      = 2150,
  IDC_BTN_SEQ_PLAY     = 2151,
  IDC_ST_SEQ           = 2152,
  // The key that opens the dock those three controls live in.
  IDC_BTN_SEQ_DOCK     = 2153,
  IDC_ST_DOCK_FRAME    = 2154,   // the panel the dock draws its keys on

  // One control block per mixer channel index (base + channel). The strip has
  // the three controls the unit has per track - the round [play/record] button,
  // the [stop] button and the volume slider - plus the level meter, the readout
  // line and the undo button of that track, which is what the unit routes
  // through its global selector.
  IDC_CH_BTN_BASE    = 3000,
  IDC_CH_STOP_BASE   = 3050,
  IDC_CH_UNDO_BASE   = 3060,
  IDC_CH_MUTE_BASE   = 3070,
  IDC_CH_SLIDER_BASE = 3200,
  IDC_CH_SCALE_BASE  = 3250,   // the decibel marks drawn under that channel's fader
  IDC_CH_METER_BASE  = 3600,
  IDC_MASTER_METER   = 3700,
  IDC_MASTER_SLIDER  = 3701,
  IDC_CH_STATUS_BASE = 4200,

  // Rec:Rec Action (the order the track button cycles through), which on the unit
  // is also what a take does when it reaches the end of the loop.
  IDC_CMB_RECACTION  = 4401,
};

enum class LooperMode { STOPPED, REC, PLAY, OVERDUB };

constexpr double kRates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
constexpr int    kNumRates    = static_cast<int>(sizeof(kRates) / sizeof(kRates[0]));
// The time signatures the RC-505 offers as Beat: beats per measure, and the
// note that carries the beat (4 = quarter, 8 = eighth).
constexpr int kBeats[][2] = { {2,4}, {3,4}, {4,4}, {5,4}, {6,4}, {7,4},
                              {5,8}, {6,8}, {7,8}, {8,8}, {9,8}, {10,8},
                              {11,8}, {12,8}, {13,8}, {14,8}, {15,8} };
constexpr int kNumBeats = static_cast<int>(sizeof(kBeats) / sizeof(kBeats[0]));
constexpr double kTempoMin = 40.0;
constexpr double kTempoMax = 250.0;
// The RC-505 "Measure" of a track: AUTO follows the session grid, FREE records
// as long as the player wants, 1..32 closes the take after that many measures.
constexpr int kMeasureAuto = -2;
constexpr int kMeasureFree = -1;
constexpr int    kMaxGridMeasures = 32;
// RC-505 Track:StartMode / Play:Fade Time. A fade always spans whole measures,
// so the list is in measures; 1 is what the unit ships with.
constexpr int kStartImmediate = 0;
constexpr int kStartFadeIn    = 1;
// RC-505 Track:StopMode. FADE OUT uses the same Play:Fade Time as FADE IN, so
// one control covers both; LOOP END keeps playing to the end of the phrase.
constexpr int kStopImmediate = 0;
constexpr int kStopFadeOut   = 1;
constexpr int kStopLoopEnd   = 2;
constexpr int kFadeMeasures[] = { 1, 2, 4, 8 };
constexpr int kNumFadeMeasures = static_cast<int>(sizeof(kFadeMeasures) / sizeof(kFadeMeasures[0]));
// Rec:Rec Action, the order the round track button walks through after REC, and
// what a take does when it reaches the end of the loop while still recording.
constexpr int kRecActionOverdub = 0;   // the factory value printed on p.15
constexpr int kRecActionPlay    = 1;
// Fixed point used by the level ramps: 2^24 keeps a whole gain step in an int.
constexpr unsigned kUnity = 1u << 24;
constexpr int    kMaxDrivers  = 64;
constexpr int    kAsioNameLen = 32;   // asiolist stores driver names in char[32]

// Mixer limits and main-window layout. The audio thread only sees the array
// under MixerState; strips are created on demand by the UI thread.
constexpr int    kMaxMixerChannels = 8;
constexpr int    kMaxLoopSeconds   = 30;   // per-channel recording length cap
// Undo snapshots only keep the audio of one take, so 64 MB per channel holds
// dozens of levels on a normal loop and drops the oldest when it is exceeded.
constexpr size_t kMaxHistoryBytes  = 64u * 1024u * 1024u;
// The session tempo belongs to the looper, not to the audio driver, so its
// panel lives on the main window between the status line and the mixer.
// The grid below is written from the text row, not from trial and error: DejaVu
// at 10 px occupies 16 px of line at 96 dpi, and a caption shorter than that gets
// its descenders cut and lands on the control under it.
constexpr int    kTextRow          = 16;    // one line of the suit's text
constexpr int    kTimingTop        = 150;
// The panel grew one more row for the sequencer: the keys have to be where the
// hands already are, not behind a dialog. Everything under it (display, master,
// the eight strips) is derived from this number, so the column just gets taller.
constexpr int    kTimingHeight     = 470;
constexpr int    kTimingLeft       = 18;    // first column of the panel
constexpr int    kTimingPitch      = 96;    // four channel slots per grid row
constexpr int    kTimingSlotWidth  = 88;    // wide enough for AUTO/FREE/32
constexpr int    kGroupPitch       = 48;    // eight slots: all-start / start mode
constexpr int    kGroupWidth       = 44;
// The readout under the panel is three lines of words, so it owns a band of its
// own and the master row starts below it: sharing the band made the text draw
// over the master fader.
constexpr int    kDisplayTop       = kTimingTop + kTimingHeight + 30;
constexpr int    kDisplayHeight    = 52;    // three wrapped lines of 16 px
constexpr int    kMasterTop        = kDisplayTop + kDisplayHeight + 10;
constexpr int    kMasterHeight     = 44;
constexpr int    kRowWidth         = 392;
constexpr int    kBtnSize          = 36;    // the round [play/record] button
constexpr int    kStopSize         = 28;     // the square [stop] button
constexpr int    kBtnLeft          = 8;     // offsets inside a strip
constexpr int    kStopLeft         = 52;
constexpr int    kStripTextLeft    = 8;     // the readout line runs over them
// The top band of a strip: the track name and its readout. DejaVu needs 16 px of
// line, so the band is a row plus two pixels of padding on each side, and both
// texts are centred in it instead of hanging from its top edge.
constexpr int    kStripBandTop     = 2;
constexpr int    kStripBandHeight  = 20;
// The undo button of the track, beside [stop] and before the fader: on stage a
// mistake on one channel is corrected on that channel, one press, without
// arming anything. The strip keeps its width, so the button takes its room from
// the fader and the window proportions stay exactly as they were.
constexpr int    kUndoSize         = 24;
constexpr int    kUndoLeft         = 86;
// The mute of the track, after its undo. The unit has no such button: a track
// there goes silent with its fader, which on stage means losing the take's level
// along with the sound. Here the loop keeps running and its gain stays put, only
// the output goes away - the same thing the mixer does on the master row.
constexpr int    kMuteSize         = 24;
constexpr int    kMuteLeft         = 114;
constexpr int    kFaderLeft        = 144;   // the fader starts beside the buttons
constexpr int    kFaderHeight      = 22;
constexpr int    kHoldClearMs      = 2000;  // the unit clears a track held 2 s
constexpr int    kBlinkMs          = 300;   // the round button blinks on a queued stop
constexpr int    kMeterWidth       = 108;
constexpr int    kMeterHeight      = 14;
constexpr int    kMeterX           = 236;
// Two columns: the session column on the left (options, transport, timing
// panel, display, master) and the mixer column on the right (the strips,
// stacked). Stacking the strips under the panel made the window 1400 px tall
// with eight of them, which no screen shows at once.
constexpr int    kLeftWidth        = 418;   // session column content width
constexpr int    kStripLeft        = 430;   // left edge of a strip frame
constexpr int    kStripTop         = 10;    // first strip, aligned with the top buttons
constexpr int    kWinWidth         = kStripLeft + kRowWidth + 12;
constexpr int    kLeftBottom       = kMasterTop + kMasterHeight + 8;
// One strip's pitch and the vertical placement inside it. The mixer column is
// filled, not padded: the eight strips share the height of the window from kStripTop
// down to its bottom edge, so no empty band is left under Ch 8. The frame keeps a gap
// between rows; the name band stays pinned to its top and the keys (round button,
// stop, undo, mute, fader) are centred in the room under it.
constexpr int    kStripGap         = 6;     // space between one frame and the next
constexpr int    kStripBottomPad   = 4;     // the column ends level with the master row
// The shortest pitch a strip can be given and still own everything it shows: the
// name band, the keys centred under it and the decibel scale under the fader. This
// is also what the window opens with, and what it refuses to shrink below.
constexpr int    kRowHeightBase    = (kLeftBottom - kStripTop - kStripBottomPad) / kMaxMixerChannels;
// The dock: a band under both columns, the way the old Reason kept its rack. It
// adds height to the window instead of taking it away from the strips, because a
// strip at its base pitch has nothing left to give: the name band, the keys and the
// decibel scale already fill it. Shut, it leaves the window the height it had before.
constexpr int    kDockSplitter     = 7;    // the grab band on the top edge
constexpr int    kDockCaption      = 18;   // the caption band the frame draws
constexpr int    kDockKeyGap       = 6;    // between the caption and the keys
constexpr int    kDockKeyRow       = 26;   // the two keys of the row
constexpr int    kDockListGap      = 8;    // between the keys and what comes under them
constexpr int    kDockInset        = 8;    // padding along the bottom edge
constexpr int    kDockListMin      = 44;   // a few rows are still a list
constexpr int    kDockLeft         = 8;    // same inset the group boxes keep
constexpr int    kDockHeightMin    = kDockSplitter + kDockCaption + kDockKeyGap +
                                     kDockKeyRow + kDockListGap + kDockListMin + kDockInset;
constexpr int    kDockHeightDefault = 150;
constexpr int    kDockHeightMax     = 420;
// The strip column at its floor, which is also where the session column ends: what
// is left of the client below this line belongs to the dock.
constexpr int    kStripAreaMin     = kStripTop + kMaxMixerChannels * kRowHeightBase + kStripBottomPad;

bool g_dockOpen = false;
int  g_dockHeight = kDockHeightDefault;
HWND g_dock = nullptr;
// The splitter owns both numbers at once: the band grows and the window grows by the
// same amount, so the top edge of the window stays where the hand left it.
bool g_dockDrag = false;
int  g_dockDragY = 0, g_dockDragBand = 0, g_dockDragWin = 0;

// What the dock band takes off the client area: nothing while it is shut.
int DockBand() { return g_dockOpen ? g_dockHeight : 0; }

// Everything below is derived from the pitch, so it lives in one place and moves
// with the window instead of being written into the stone of a constexpr. The struct
// computes itself at the base pitch on the way in: a strip created before the first
// WM_SIZE must not be placed by a layout that was never filled.
struct StripLayout {
  int rowHeight, frameHeight, keysCenter;
  int btnTop, stopTop, undoTop, muteTop, faderTop, meterTop, scaleTop, scaleHeight;
  explicit StripLayout(int row = kRowHeightBase) { Apply(row); }
  void Apply(int row)
  {
    rowHeight = row;
    frameHeight = row - kStripGap;
    keysCenter = (kStripBandTop + kStripBandHeight + frameHeight) / 2;
    btnTop = keysCenter - kBtnSize / 2;
    stopTop = keysCenter - kStopSize / 2;
    undoTop = keysCenter - kUndoSize / 2;
    muteTop = keysCenter - kMuteSize / 2;
    faderTop = keysCenter - kFaderHeight / 2;
    meterTop = kStripBandTop + (kStripBandHeight - kMeterHeight) / 2;
    scaleTop = faderTop + kFaderHeight;
    scaleHeight = frameHeight - scaleTop;
  }
};
StripLayout g_lay;

// The pitch the mixer column gets from a window of this client height: never less
// than the base, so a strip cannot be squeezed out of its own controls. The band the
// dock owns is not part of the column, so it comes off before the eight are counted.
int RowHeightForClient(int clientHeight)
{
  const int row = (clientHeight - DockBand() - kStripTop - kStripBottomPad) / kMaxMixerChannels;
  return row > kRowHeightBase ? row : kRowHeightBase;
}

void FillStripLayout(int rowHeight) { g_lay.Apply(rowHeight); }

// First-run guide window ("splash"). Pure GDI text, so the exe needs no .rc.
// The guide is as wide as it has to be to stay on the screen: every step is a
// paragraph that wraps at paint time, and with the text column at 426 px the five
// steps together asked for more height than the desktop has. The same words in a
// 716 px column take about half the rows.
constexpr int kSplashWidth   = 760;
constexpr int kSplashHeight  = 420;
constexpr int kSplashTextL   = 22;
constexpr int kSplashTextW   = kSplashWidth - 2 * kSplashTextL;
constexpr int kSplashBodyTop = 66;
constexpr int kSplashStepGap = 12;

// Kept ASCII on purpose: the UI uses the *A Win32 calls, which read the
// literals with the system ANSI code page (1252), not UTF-8.
const char* const kSplashSteps[] = {
  "1.  Opzioni audio: scegli il driver ASIO, l'ingresso e l'uscita, la "
  "frequenza e il buffer. OK salva tutto in cindylooper.ini e al prossimo "
  "avvio il driver si ricarica da solo. Se l'elenco dei driver e' vuoto, "
  "nella stessa finestra c'e' Installa ASIO4ALL.",

  "2.  AVVIA apre il flusso audio, STOP lo richiude. Nella riga sotto leggi "
  "il BPM, il tempo di battuta e la lunghezza del loop; all'avvio il BPM non "
  "c'e', perche' lo decide la sessione con te.",

  "3.  Ogni pista ha i due tasti della macchina: quello rotondo passa da "
  "registrazione (rosso) a sovraincisione (giallo) a riproduzione (verde) e "
  "su una pista arrestata rimette in riproduzione la frase gia' presa; "
  "l'altro e' STOP, che arresta la pista come vuole il parametro Arresto e, "
  "se lo tieni premuto due secondi, cancella la pista. Accanto c'e' UNDO di "
  "quella pista sola: ogni pressione toglie l'ultima presa, piu' volte se "
  "serve, e si spegne da solo quando non c'e' piu' nulla da togliere o mentre "
  "la pista sta registrando. L'ultimo e' M, la Muta della pista: il suo giro "
  "continua a suonare dentro, sparisce solo l'audio in uscita, e la levetta "
  "resta dov'era. Le otto piste sono gia' tutte li' quando apri: "
  "non c'e' un canale da aggiungere. Il disegno qui sotto da' i tasti da "
  "tastiera: ogni pista ha la sua colonna di quattro chiavi, dalla piu' in alto "
  "alla piu' in basso, e la colonna e' la stessa delle piste.",

  "4.  Con la griglia AUTO il primo take che chiudi decide la lunghezza del "
  "loop e tutte le piste si allineano a quella misura. Nel pannello Tempo "
  "sessione, sotto AVVIA, la casella del BPM parte vuota: senza tempo le "
  "battute non si contano e i comandi che le contano restano spenti. Il BPM "
  "lo metti tu a mano (solo cifre, due decimali) oppure con TAP, e se registri "
  "senza averlo scritto il primo take lo porta via con la sua durata, secondo "
  "le misure di quella pista. Il resto del pannello e' il solito: Beat, le "
  "misure del loop, il Quantize, il Count-in e le misure di ogni pista. Nella "
  "riga Parametri del canale scegli 1..8 e imposti per quella pista Partenza, "
  "Arresto, Loop sync, Reverse e One shot. Azione Rec decide l'ordine del "
  "tasto rotondo e anche cosa succede quando una presa arriva al confine del "
  "giro: con REC->OVERDUB, il valore dell'unita, la pista continua a scrivere "
  "dal primo campione, cosi' puoi premere un attimo prima della fine senza "
  "perdere il giro; con REC->PLAY il confine chiude la presa. Accanto al Fade "
  "c'e' il tasto Metronomo: "
  "premuta una volta resta giu' e fa il click a due toni, TI sul primo "
  "battere e TA sugli altri, ripremuto si rilascia; senza BPM non suona. "
  "Nell'ultima riga del pannello c'e' il Sequencer, con la sua chiave Pannello: "
  "apre la banda sotto le due colonne, dove Registra scrive i gesti delle piste "
  "sul frame del giro e Riproduci li rifà in ordine col mixer in silenzio. La "
  "striscia sopra il pannello si trascina per allargarlo e un doppio colpo lo "
  "chiude. Sotto, il display dice in parole cosa e attivo.",

  "5.  Esporta progetto salva audio e impostazioni in un unico file, Importa "
  "progetto rimette giu' tutto. Il pulsante [?] in alto a destra riapre "
  "questa guida quando vuoi.",
};
constexpr int kSplashStepCount = static_cast<int>(sizeof(kSplashSteps) / sizeof(kSplashSteps[0]));

// Painted after kAppVersion so the note always matches the real build.
const char* const kSplashNoteBody =
  "Base looping in stile RC-505: tempo, misure e quantize. Effetti e altre "
  "estensioni nelle prossime versioni.";

// The keyboard map of the guide: one column per track and four rows of keys,
// so the mapping is a drawing instead of a paragraph of text.
constexpr int kKeyCellW          = 26;
constexpr int kKeyCellH          = 20;   // a keycap is wider than it is tall
constexpr int kKeyGap            = 3;    // between the columns
constexpr int kKeyRowGap         = 6;    // between the rows
constexpr int kKeyLabelW         = 96;   // the row names on the left
constexpr int kKeyGridX          = kSplashTextL + kKeyLabelW;
constexpr int kSplashKeysHeight  = 158;  // title, headers, four rows, note

// ---------------------------------------------------- ASIOSampleRate shim
// With IEEE754_64FLOAT defined, ASIOSampleRate is a simple typedef to double.
// Converts a native double into the ASIO sample-rate type used by the SDK.
ASIOSampleRate ToAsioRate(double d)   { return d; }
// Converts the ASIO sample-rate type back to a native double value.
double         FromAsioRate(const ASIOSampleRate& r) { return r; }

// ---------------------------------------------------------------- helpers
// Clamps a value inside the [lo, hi] range.
template <typename T> T Clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Peak magnitude in integer milliunits: lets the audio thread publish meter
// levels through a plain atomic int, without float atomics or locks.
int PeakMilli(float s)
{
  const double a = std::fabs(s) * 1000.0;
  if (a > 2147483647.0) return 2147483647;
  return static_cast<int>(a);
}

// Returns sample size in bytes for supported ASIO sample formats.
long SampleWidth(long type)
{
  switch (type) {
    case ASIOSTInt16LSB:   return 2;
    case ASIOSTInt24LSB:   return 3;   // packed 3 bytes per sample
    case ASIOSTInt32LSB:   return 4;
    case ASIOSTFloat32LSB: return 4;
    default:               return 0;   // unsupported
  }
}

// Human-readable label for supported ASIO sample formats.
const char* FormatTypeName(long type)
{
  switch (type) {
    case ASIOSTInt16LSB:   return "16 bit int";
    case ASIOSTInt24LSB:   return "24 bit int";
    case ASIOSTInt32LSB:   return "32 bit int";
    case ASIOSTFloat32LSB: return "32 bit float";
    default:               return "formato non gestito";
  }
}

// Decodes a single sample from the ASIO input buffer into normalized double.
double ReadSample(const unsigned char* p, long type)
{
  switch (type) {
    case ASIOSTInt16LSB: {
      short v; std::memcpy(&v, p, 2); return v / 32768.0;
    }
    case ASIOSTInt24LSB: {
      int v = p[0] | (p[1] << 8) | (static_cast<signed char>(p[2]) << 16);
      return v / 8388608.0;
    }
    case ASIOSTInt32LSB: {
      int v; std::memcpy(&v, p, 4); return v / 2147483648.0;
    }
    case ASIOSTFloat32LSB: {
      float v; std::memcpy(&v, p, 4); return v;
    }
    default: return 0.0;
  }
}

// Encodes a normalized double sample into the target ASIO output format.
void WriteSample(unsigned char* p, long type, double s)
{
  switch (type) {
    case ASIOSTInt16LSB: {
      int v = static_cast<int>(std::lround(s * 32767.0));
      short o = static_cast<short>(Clamp(v, -32768, 32767));
      std::memcpy(p, &o, 2);
      break;
    }
    case ASIOSTInt24LSB: {
      int v = static_cast<int>(std::lround(s * 8388607.0));
      v = Clamp(v, -8388608, 8388607);
      p[0] = static_cast<unsigned char>(v & 0xFF);
      p[1] = static_cast<unsigned char>((v >> 8) & 0xFF);
      p[2] = static_cast<unsigned char>((v >> 16) & 0xFF);
      break;
    }
    case ASIOSTInt32LSB: {
      // Clamp on double: the literal -2147483648 as int is ill-formed C++
      // (unary minus applied to unsigned).
      double d = s * 2147483647.0;
      int v = static_cast<int>(Clamp(d, -2147483648.0, 2147483647.0));
      std::memcpy(p, &v, 4);
      break;
    }
    case ASIOSTFloat32LSB: {
      float o = static_cast<float>(s);
      std::memcpy(p, &o, 4);
      break;
    }
    default: break;
  }
}

// --------------------------------------------------------------- app state
// One undoable state of a channel: the loop audio as it was before the take
// that replaced it. Snapshots only hold `len` frames, never the full buffer.
struct TakeState {
  float*   buf = nullptr;
  unsigned len = 0;
  double   rate = 0.0;
  int      version = 0;   // take counter the loop was at when saved
};

// One mixer channel: a mono loop with its own gain and mute. All fields shared
// with the audio thread are atomics; the callback never locks and never
// allocates.
struct MixerChannel {
  std::atomic<float*>   data{nullptr};   // loop buffer (allocated by UI thread)
  std::atomic<unsigned> maxFrames{0};    // capacity of data
  std::atomic<unsigned> length{0};       // frames recorded so far
  std::atomic<unsigned> recordPos{0};
  // A take started in the middle of the loop is written at its own place in the grid,
  // with the stretch it missed kept silent in front: buffer index 0 stays the top of
  // the loop on every synced track, which is what lets [TUTTI AVVIA] bring the whole
  // arrangement back in phase. gridTake remembers that the grid was already there when
  // the take began, and that decides how the take is allowed to close.
  std::atomic<int>      gridTake{0};
  std::atomic<unsigned> playPos{0};
  std::atomic<int>      mode{static_cast<int>(LooperMode::STOPPED)};
  std::atomic<float>    gain{0.8f};
  std::atomic<int>      mute{0};          // output only: the loop keeps running
  std::atomic<double>   recordRate{0.0};  // sample rate of the current loop
  std::atomic<int>      peakMilli{0};     // peak since the last UI meter poll
  std::atomic<int>      takeVersion{0};   // 1 after the first take, +1 per take
  // RC-505 "Measure" of the track: kMeasureAuto follows the session, kMeasureFree
  // records as long as the player wants, 1..32 closes the take by itself after
  // that many measures. The unit ships with FREE, and the manual only offers the
  // parameter while Loop Sync is ON, so a synced track is the one that reads it.
  std::atomic<int>      measure{kMeasureFree};
  // RC-505 Track:Loop Sync, ON by default like the unit. With ON the phrase is
  // bound to the session Loop Length: the take is closed on it and playback wraps
  // there, so every synced track repeats the first one's duration and stays in
  // phase with it. With OFF the track keeps exactly what it played.
  std::atomic<int>      loopSync{1};
  // The length the phrase had before Loop Sync closed it on the Loop Length.
  // With the sync turned off again the track goes back to looping at the length
  // of its own phrase, which is what the manual says OFF means.
  std::atomic<unsigned> phraseFrames{0};
  // RC-505 Track:StartMode (0 = IMMEDIATE, 1 = FADE IN) and Play:All Start
  // (1 = the [ALL START/STOP] button plays this track). Both are per track and
  // live in the phrase memory on the unit; here they are saved in [Timing].
  std::atomic<int>      startMode{kStartImmediate};
  std::atomic<int>      allStart{1};
  // Track:StopMode (IMMEDIATE / FADE OUT / LOOP END), Track:Reverse and
  // Track:One-Shot. The last two change what the callback reads and when it
  // has to stop; StopMode only changes how the stop is requested.
  std::atomic<int>      stopMode{kStopImmediate};
  std::atomic<int>      reverse{0};
  std::atomic<int>      oneShot{0};
  // Level ramp used by Track:StartMode "FADE IN", in 16.16 (kUnity = 1.0). The
  // callback owns them: playFade scales a playing loop and fadeStep moves it up
  // to kUnity over Play:Fade Time, then stops.
  std::atomic<unsigned> playFade{kUnity};
  std::atomic<unsigned> fadeStep{0};
  // A stop that has been asked for but not reached yet: fadingOut ramps the
  // level down and stopAt is the clock frame playback ends on (LOOP END and
  // One-Shot both end on a frame, never in the middle of the phrase).
  std::atomic<int>                  fadingOut{0};
  std::atomic<unsigned long long>   stopAt{0};
  // Frames the take in course must not pass: 0 = session grid or buffer.
  // Written by the UI thread when the take starts, read by the callback.
  std::atomic<unsigned> recLimitFrames{0};
  // Quantized start: the mode to switch to and the clock frame it happens on.
  // The callback owns the transition because only it knows when the boundary
  // arrives; -1 means nothing is pending.
  std::atomic<int>                  pendingMode{-1};
  std::atomic<unsigned long long>   pendingAt{0};

  // UI thread only: undo history, the states before the live one (newest last).
  std::vector<TakeState> undoStack;

  // UI thread only: channel strip controls.
  HWND frame = nullptr;
  HWND label = nullptr;
  HWND slider = nullptr;
  HWND scale = nullptr;   // the decibel marks drawn under that slider
  HWND meter = nullptr;
  HWND btn = nullptr;
  HWND stop = nullptr;
  HWND undo = nullptr;
  HWND muteBtn = nullptr;
  HWND status = nullptr;
  // The colour the round button paints with, and the blink it shows while a stop
  // is queued. Both are recomputed by UpdateChannelStrip.
  int led = 0;      // 0 spento, 1 rosso, 2 giallo, 3 verde
  int blink = 0;    // 0 nessuna, 3 verde (arresto in coda)
  // Whether the undo button of the strip has a take to step back to, so
  // UpdateChannelStrip repaints it only when that changes.
  int undoReady = 0;
  // Whether the mute button of the strip is painted sunk, same reason.
  int muteShown = 0;
};

struct MixerState {
  std::atomic<int> count{0};             // published number of channels
  MixerChannel     ch[kMaxMixerChannels];
};

// Allocates the loop buffer on first use (UI thread only; the audio callback
// must never allocate). Freed at shutdown, after the stream has been stopped.
bool EnsureChannelBuffer(MixerChannel& ch, double sampleRate)
{
  if (ch.data.load(std::memory_order_acquire)) return true;
  if (sampleRate <= 0.0) return false;

  const double wanted = sampleRate * kMaxLoopSeconds;
  if (wanted > 4294967295.0) return false;   // maxFrames is unsigned 32-bit
  size_t frames = static_cast<size_t>(wanted);
  if (frames < 1024) frames = 1024;

  float* buf = nullptr;
  try {
    buf = new float[frames]();              // value-initialized (silence)
  } catch (const std::bad_alloc&) {
    return false;
  }
  ch.maxFrames.store(static_cast<unsigned>(frames), std::memory_order_relaxed);
  ch.data.store(buf, std::memory_order_release);
  return true;
}

// StreamParams: immutable snapshot handed to the audio thread, published via
// atomic pointer. The audio callback never touches UI-owned state.
struct StreamParams {
  long frames;
  long inType;
  long outType;
  ASIOBufferInfo buffers[2];
  std::vector<double> input;   // decoded input (monitor and overdub source)
  std::vector<double> mix;     // input + every channel contribution
};

// Runtime driver state managed mostly by the UI thread.
struct DriverState {              // UI thread only (srCurrent is shared)
  bool loaded = false;
  std::string name;
  long version = 0;
  long numIn = 0, numOut = 0;
  long bMin = 0, bMax = 0, bPref = 0, bGran = 0;
  std::atomic<double> srCurrent{0.0};   // written by driver thread on rate change
  double srWanted = 48000.0;
  long inChannel = 0, outChannel = 0;
  long bufferSize = 0;            // 0 = driver preferred
  long inType = 0, outType = 0;
  bool buffersCreated = false;
  bool started = false;

  // Explicit reset instead of whole-struct assignment: the atomic member
  // makes the implicit copy-assignment deleted.
  // Resets all cached driver/runtime fields to defaults.
  void Reset()
  {
    loaded = false;
    name.clear();
    version = 0;
    numIn = numOut = 0;
    bMin = bMax = bPref = bGran = 0;
    srCurrent.store(0.0, std::memory_order_relaxed);
    srWanted = 48000.0;
    inChannel = outChannel = 0;
    bufferSize = 0;
    inType = outType = 0;
    buffersCreated = false;
    started = false;
  }
};

HINSTANCE g_hInst = nullptr;
HWND      g_main = nullptr;
HWND      g_opts = nullptr;
HWND      g_splash = nullptr;      // first-run guide, hidden once dismissed
HFONT     g_splashTitleFont = nullptr;
DriverState g_drv;
MixerState  g_mixer;

// Master section: one gain applied to the whole output, plus its meter peak.
std::atomic<float> g_masterGain{1.0f};
std::atomic<int>   g_masterPeakMilli{0};
HWND g_masterSlider = nullptr;
HWND g_masterMeter  = nullptr;

// Session timing, the way the RC-505 describes it: one master tempo and one
// time signature for the whole session, and every loop length expressed in
// measures of that tempo. The frame cap the audio thread works with is derived
// from the measure count, so changing tempo or meter moves the cap without
// touching a single recorded loop. Frames are only meaningful with the rate
// they were captured at, so a rate change drops the grid.
std::atomic<double> g_tempo{0.0};       // 40.00..250.00 BPM, two decimals; 0 = not defined yet
// Set when a first loop was too short or too long to answer with a usable BPM:
// the readout has to say why the tempo is still missing.
std::atomic<int> g_tempoOutOfRange{0};
std::atomic<int>    g_beatNum{4};        // beats per measure, 2..15
std::atomic<int>    g_beatDen{4};        // 4 = quarter beat, 8 = eighth beat
std::atomic<int>    g_gridMeasures{0};   // session length in measures, 0 = none
std::atomic<unsigned> g_loopFrames{0};   // derived: g_gridMeasures * measure frames
std::atomic<double>   g_loopRate{0.0};
// "Misure del loop" as the user chose it: 0 = AUTO, the first finished take
// claims the grid; N > 0 = a fixed length that stays across clears and restarts.
int g_loopLenPref = 0;
// Play:Quantize (0 = REC END, 1 = MEASURE, 2 = BEAT) and the two count-ins
// (0 = OFF, 1 = one measure). Rhythm:Rec/Play Count on the RC-505.
std::atomic<int> g_quantize{1};
std::atomic<int> g_countInRec{0};
std::atomic<int> g_countInPlay{0};
// The metronome: a classic two-tone click on the session beat grid, TI on the
// first beat of every measure and TA on the others. Off by default, like the
// count-ins.
std::atomic<int> g_metronome{0};
// Frames of the audio clock; the callback owns it and the UI only reads it to
// schedule a quantized start or a count-in.
std::atomic<unsigned long long> g_streamFrames{0};
std::atomic<unsigned long long> g_countInUntil{0};

// Click generator state. The ASIO thread is the only one that touches it, so
// no atomics and no locks are needed; `seen` and `grid` notice that the thing
// the train was built for changed - a new count-in, or a grid that moved.
struct ClickState {
  unsigned long long seen = 0;        // g_countInUntil the state was built for
  unsigned long long grid = 0;        // beat length in frames it was built for
  unsigned long long nextBeat = 0;    // clock frame the next click starts on
  unsigned long long beatIndex = 0;   // beats since the anchor of this train
  float              env = 0.0f;      // click amplitude still to render
  double             phase = 0.0;     // oscillator phase of the click in progress
  double             hz = 1000.0;     // tone of the click in progress
};
ClickState g_click;   // the count-in train
ClickState g_meta;    // the metronome train, counted from the session origin

// Measure setting of each channel slot, kept even while the strip does not
// exist yet, so a channel added after a restart recovers its own value.
// 0 means "never set" and behaves as FREE, the factory default of the unit.
int g_measurePref[kMaxMixerChannels] = {};

// Same for the two group-start settings, so a strip added after a restart
// recovers the values saved for its slot.
int g_startPref[kMaxMixerChannels] = {};
int g_allStartPref[kMaxMixerChannels] = {};
// StopMode / Reverse / One-Shot / Loop Sync of each slot, same reason. Loop Sync
// has an ON default, so the slot array is pre-filled instead of using 0.
int g_stopPref[kMaxMixerChannels] = {};
int g_reversePref[kMaxMixerChannels] = {};
int g_oneShotPref[kMaxMixerChannels] = {};
int g_loopSyncPref[kMaxMixerChannels] = { 1, 1, 1, 1, 1, 1, 1, 1 };
// Which channel the per-track block of the panel edits. UI thread only.
int g_trackTab = 0;
// Rec:Rec Action, the order the round track button walks through: 0 =
// registrazione -> sovraincisione -> riproduzione (what the unit ships with),
// 1 = registrazione -> riproduzione -> sovraincisione.
std::atomic<int> g_recAction{kRecActionOverdub};
// Phase of the green blink a strip shows while its arrest is running out.
int g_blinkOn = 0;
int g_blinkTimer = 0;   // timer 2 is only alive while something blinks
// Play:Fade Time, in measures (the unit offers 1..64; the useful range for a
// loop station fit in these four steps).
std::atomic<int> g_fadeMeasures{1};
// Stream-clock frame the measure/beat display counts from: the moment the
// first take of the session starts, so "misura 1" is where the playing began.
std::atomic<unsigned long long> g_posOrigin{0};
// Set while ALL START is arming its tracks: every one of them takes the frame
// below instead of running the quantizer for itself, which would park them one
// bar apart. The frame may be zero (start on the press), so the flag is what
// marks a group start.
bool g_groupStart = false;
unsigned long long g_groupStartAt = 0;

// ------------------------------------------------------------------- sequencer
// The RC-505 remembers the audio of a phrase, not the hand that built it: on the
// unit a take has to be played again by the player. The sequencer here keeps the
// states the player put on the tracks - "pista 2 va in PLAY al frame N", "pista 1
// va in muto al frame M" - pinned to the session grid, so a replay rebuilds the
// arrangement from silence in the order it was made and follows the giro, not the
// wall clock: change the tempo and the sequence moves with it.
//
// A frame in a sequence is frames from g_seqOrigin, the clock frame the recording
// was armed on, so a start parked on a boundary keeps its distance from that
// boundary however long the session had been running. The audio thread is the one
// that fires a quantized transition, and no allocation is allowed there, so the
// log is a fixed array with an atomic count rather than a vector.
enum SeqKind { kSeqMode = 0, kSeqMute = 1 };

struct SeqEvent {
  unsigned long long frame;   // frames since g_seqOrigin
  int channel;                // 0-based track
  int kind;                   // SeqKind
  int value;                  // the LooperMode reached, or the mute state
};

// 4096 transitions is far more than an arrangement of eight tracks needs; a
// sequence that reaches the end simply stops growing rather than overwriting.
constexpr unsigned kSeqMaxEvents = 4096;
constexpr int kSeqIdle = 0, kSeqRecording = 1, kSeqPlaying = 2;

SeqEvent g_seq[kSeqMaxEvents];
std::atomic<unsigned> g_seqCount{0};
std::atomic<int> g_seqState{kSeqIdle};
std::atomic<unsigned long long> g_seqOrigin{0};
std::atomic<unsigned long long> g_seqSpan{0};   // frames of the last event
std::atomic<unsigned> g_seqLoop{0};             // giro the sequence was built on
// Where the replay is: the clock frame its frame zero sits on, the length it
// repeats over, and how far into the log the callback has already walked.
std::atomic<unsigned long long> g_seqPlayOrigin{0};
std::atomic<unsigned long long> g_seqPeriod{0};
std::atomic<unsigned> g_seqCursor{0};
std::atomic<unsigned long long> g_seqCycle{0};

// The channels live in one array, so a transition knows which track it belongs to
// without every caller carrying the index around.
int ChannelIndexOf(const MixerChannel& ch) { return static_cast<int>(&ch - g_mixer.ch); }

void SeqCaptureAt(const MixerChannel& ch, int kind, int value, unsigned long long clockFrame)
{
  if (g_seqState.load(std::memory_order_relaxed) != kSeqRecording) return;
  const unsigned long long origin = g_seqOrigin.load(std::memory_order_relaxed);
  const unsigned long long frame = clockFrame > origin ? clockFrame - origin : 0;
  const unsigned n = g_seqCount.load(std::memory_order_relaxed);
  if (n >= kSeqMaxEvents) return;
  g_seq[n] = SeqEvent{ frame, ChannelIndexOf(ch), kind, value };
  g_seqSpan.store(frame, std::memory_order_relaxed);
  g_seqCount.store(n + 1, std::memory_order_release);
}

// The clock frame of a transition is known by whoever makes it: the callback owns
// the boundary a pending action fires on, the UI thread only has the instant.
void SeqCapture(const MixerChannel& ch, int kind, int value)
{
  SeqCaptureAt(ch, kind, value, g_streamFrames.load(std::memory_order_relaxed));
}

// Every mode a track reaches goes through here, so no path can be forgotten by the
// sequence: the button, the undo, the door at the end of the giro, a one-shot that
// ends, the group start.
void SetChannelMode(MixerChannel& ch, int mode)
{
  SeqCapture(ch, kSeqMode, mode);
  ch.mode.store(mode, std::memory_order_release);
}

void SetChannelModeAt(MixerChannel& ch, int mode, unsigned long long clockFrame)
{
  SeqCaptureAt(ch, kSeqMode, mode, clockFrame);
  ch.mode.store(mode, std::memory_order_release);
}

// Arming begins an empty sequence counted from this instant. The giro the sequence
// will repeat on is only known when the player stops it, because on this unit the
// first take of the session is what defines the loop length.
void UpdateChannelStrips();   // the sequencer repaints them, and only the UI may
void SequencerArm()
{
  g_seqCount.store(0, std::memory_order_relaxed);
  g_seqSpan.store(0, std::memory_order_relaxed);
  g_seqLoop.store(0, std::memory_order_relaxed);
  g_seqOrigin.store(g_streamFrames.load(std::memory_order_relaxed), std::memory_order_relaxed);
  g_seqState.store(kSeqRecording, std::memory_order_release);
}

void SequencerStop()
{
  if (g_seqState.load(std::memory_order_relaxed) != kSeqRecording) return;
  g_seqLoop.store(g_loopFrames.load(std::memory_order_relaxed), std::memory_order_relaxed);
  g_seqState.store(kSeqIdle, std::memory_order_release);
}

void SequencerClear()
{
  g_seqState.store(kSeqIdle, std::memory_order_relaxed);
  g_seqCount.store(0, std::memory_order_relaxed);
  g_seqSpan.store(0, std::memory_order_relaxed);
  g_seqOrigin.store(0, std::memory_order_relaxed);
  g_seqLoop.store(0, std::memory_order_relaxed);
  g_seqPeriod.store(0, std::memory_order_relaxed);
  g_seqPlayOrigin.store(0, std::memory_order_relaxed);
  g_seqCursor.store(0, std::memory_order_relaxed);
  g_seqCycle.store(0, std::memory_order_relaxed);
}

// Frames the arrangement repeats over: whole giri, long enough to hold its last
// event. This is what makes a two-loop build come back after two giri instead of
// after one, while every track still enters on the same phase of the loop.
unsigned long long SeqPeriodFrames()
{
  unsigned long long loop = g_seqLoop.load(std::memory_order_relaxed);
  if (!loop) loop = g_loopFrames.load(std::memory_order_relaxed);
  const unsigned long long span = g_seqSpan.load(std::memory_order_relaxed);
  if (!loop) return span + 1;
  return ((span + 1 + loop - 1) / loop) * loop;
}

// Plays the log back. It starts on the next boundary of the session giro, the same
// anchor a quantized start waits for, so the arrangement comes in in phase with
// what is already rolling; without a session grid it starts on the press.
void SequencerPlay()
{
  if (g_seqState.load(std::memory_order_relaxed) == kSeqRecording) return;
  if (g_seqCount.load(std::memory_order_acquire) == 0) return;
  const unsigned long long period = SeqPeriodFrames();
  if (period == 0) return;
  const unsigned long long now = g_streamFrames.load(std::memory_order_relaxed);
  const unsigned long long session = g_posOrigin.load(std::memory_order_relaxed);
  unsigned long long giro = g_seqLoop.load(std::memory_order_relaxed);
  if (!giro) giro = g_loopFrames.load(std::memory_order_relaxed);
  unsigned long long start = now;
  if (giro && session) {
    const unsigned long long into = now > session ? now - session : 0;
    start = session + ((into + giro - 1) / giro) * static_cast<unsigned long long>(giro);
  }
  g_seqPeriod.store(period, std::memory_order_relaxed);
  g_seqPlayOrigin.store(start, std::memory_order_relaxed);
  g_seqCursor.store(0, std::memory_order_relaxed);
  g_seqCycle.store(0, std::memory_order_relaxed);
  // "un play che parte con il looper in silenzio": the sequence owns the whole
  // arrangement from here, so it starts from a mixer that is quiet and every track
  // audible, instead of from whatever the last take happened to leave running.
  const int n = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < n && i < kMaxMixerChannels; ++i) {
    MixerChannel& ch = g_mixer.ch[i];
    ch.pendingMode.store(-1, std::memory_order_release);
    ch.pendingAt.store(0, std::memory_order_relaxed);
    ch.stopAt.store(0, std::memory_order_relaxed);
    ch.fadingOut.store(0, std::memory_order_relaxed);
    ch.playFade.store(kUnity, std::memory_order_relaxed);
    ch.fadeStep.store(0, std::memory_order_relaxed);
    ch.mode.store(static_cast<int>(LooperMode::STOPPED), std::memory_order_release);
    ch.playPos.store(0, std::memory_order_relaxed);
    ch.mute.store(0, std::memory_order_relaxed);
  }
  UpdateChannelStrips();
  g_seqState.store(kSeqPlaying, std::memory_order_release);
}

// Letting go of the sequence leaves the loops where they are: it stops the hand,
// not the music, which is what the player expects from a button named after it.
void SequencerStopPlay()
{
  if (g_seqState.load(std::memory_order_relaxed) != kSeqPlaying) return;
  g_seqState.store(kSeqIdle, std::memory_order_release);
}

// The two keys of the panel, the way a hand uses them: press and they stay down,
// press again and they let go. Recording and replaying never run together, so
// arming hands the mixer back to the player before the log starts growing.
void SequencerToggleArm()
{
  if (g_seqState.load(std::memory_order_relaxed) == kSeqRecording) { SequencerStop(); return; }
  SequencerStopPlay();
  SequencerArm();
}

void SequencerTogglePlay()
{
  if (g_seqState.load(std::memory_order_relaxed) == kSeqPlaying) { SequencerStopPlay(); return; }
  if (g_seqState.load(std::memory_order_relaxed) == kSeqRecording) SequencerStop();
  SequencerPlay();
}

// One event reaching the track it belongs to. A mode goes through the pending
// action the callback already owns, so the transition lands on its frame with the
// bookkeeping a press gets; the mute is only an output switch and has no waiting.
void SeqApply(const SeqEvent& ev, unsigned long long due)
{
  if (ev.channel < 0 || ev.channel >= kMaxMixerChannels) return;
  MixerChannel& ch = g_mixer.ch[ev.channel];
  if (ev.kind == kSeqMute) {
    ch.mute.store(ev.value, std::memory_order_relaxed);
    return;
  }
  // A take the player started by recording is, on a replay, the loop that comes in
  // and plays: its audio is already in the buffer, and writing over it is not what
  // "riascolta come l'ho costruito" means. An overdub is the same pass again.
  int mode = ev.value;
  if (mode == static_cast<int>(LooperMode::REC) || mode == static_cast<int>(LooperMode::OVERDUB))
    mode = static_cast<int>(LooperMode::PLAY);
  if (mode == static_cast<int>(LooperMode::PLAY) &&
      ch.length.load(std::memory_order_relaxed) == 0)
    return;   // nothing was ever captured here: there is no state to come back to
  // The log of a take carries its door too (presa -> sovraincisione -> riproduzione),
  // and all three become one entrance on a replay: a track already in that state is
  // not restarted, which would throw its phase back to the top of the phrase.
  if (ch.mode.load(std::memory_order_acquire) == mode) return;
  ch.pendingAt.store(due, std::memory_order_relaxed);
  ch.pendingMode.store(mode, std::memory_order_release);
}

// The replay walks its own log on the audio clock: whatever falls inside the frames
// this callback covers is parked on its track at its frame, and the arrangement
// returns to the top of the giro when the log runs out.
void SeqStep(unsigned long long clock, unsigned long long frames)
{
  const unsigned n = g_seqCount.load(std::memory_order_acquire);
  const unsigned long long origin = g_seqPlayOrigin.load(std::memory_order_relaxed);
  const unsigned long long period = g_seqPeriod.load(std::memory_order_relaxed);
  if (n == 0 || period == 0) return;
  const unsigned long long stop = clock + frames;
  if (stop <= origin) return;   // the sequence is still waiting for its boundary
  unsigned long long cycle = g_seqCycle.load(std::memory_order_relaxed);
  unsigned i = g_seqCursor.load(std::memory_order_relaxed);
  if (i >= n) { ++cycle; i = 0; }
  // Events are stored in the order they happened, so the walk simply follows them;
  // two rounds at most can fall inside one callback, and a log that would loop
  // faster than that stops at the round it reached.
  for (int round = 0; round < 2 && i < n; ++round) {
    const unsigned long long due = origin + cycle * period + g_seq[i].frame;
    if (due >= stop) break;
    SeqApply(g_seq[i], due);
    if (++i >= n) { ++cycle; i = 0; }
  }
  g_seqCursor.store(i, std::memory_order_relaxed);
  g_seqCycle.store(cycle, std::memory_order_relaxed);
}

// Frames of one measure: beats per measure, each one worth 4/denominator of a
// minute at the given tempo. Zero when any input is unusable.
double MeasureFrames(double rate, double tempo, int num, int den)
{
  if (rate <= 0.0 || tempo <= 0.0 || num <= 0 || den <= 0) return 0.0;
  return (60.0 / tempo) * num * (4.0 / den) * rate;
}

double SessionMeasureFrames(double rate)
{
  return MeasureFrames(rate, g_tempo.load(std::memory_order_relaxed),
                       g_beatNum.load(std::memory_order_relaxed),
                       g_beatDen.load(std::memory_order_relaxed));
}

// A session has no beat until the player makes one: TAP, a typed number, or the
// first loop decide it. Until then the tempo is 0, MeasureFrames returns 0 and
// every rule that needs a grid simply has no grid to work with.
inline bool TempoDefined() { return g_tempo.load(std::memory_order_relaxed) >= kTempoMin; }
// The tempo is kept and shown with two decimals, the format of the box.
inline double RoundTempo(double bpm) { return std::round(bpm * 100.0) / 100.0; }
// What the tempo box shows: the number, or nothing at all while the session has
// no tempo. The empty box is the undefined state, not a missing value.
inline std::string TempoText()
{
  const double tempo = g_tempo.load(std::memory_order_relaxed);
  if (tempo < kTempoMin) return std::string();
  char text[32];
  std::snprintf(text, sizeof(text), "%.2f", tempo);
  return std::string(text);
}

// One beat: the count-in click lands on these.
double SessionBeatFrames(double rate)
{
  const double mf = SessionMeasureFrames(rate);
  const int num = g_beatNum.load(std::memory_order_relaxed);
  return (mf > 0.0 && num > 0) ? mf / num : 0.0;
}

// Rebuilds the frame cap from the measure count; call after anything the grid
// depends on changed (measures, tempo, meter, rate).
void RecomputeSessionGrid()
{
  const int measures = g_gridMeasures.load(std::memory_order_relaxed);
  const double rate = g_loopRate.load(std::memory_order_relaxed);
  if (measures <= 0 || rate <= 0.0) {
    g_loopFrames.store(0, std::memory_order_relaxed);
    return;
  }
  const double mf = SessionMeasureFrames(rate);
  g_loopFrames.store(mf > 0.0 ? static_cast<unsigned>(std::llround(measures * mf)) : 0u,
                     std::memory_order_relaxed);
}

double SessionRate();

void ClearSessionGrid()
{
  // A fixed loop length is a setting, not a captured grid: it comes back.
  const int fixed = g_loopLenPref;
  g_gridMeasures.store(fixed, std::memory_order_relaxed);
  g_loopRate.store(fixed > 0 ? SessionRate() : 0.0, std::memory_order_relaxed);
  RecomputeSessionGrid();
}

// The tempo a loop of `frames` frames represents when those frames are worth
// `measures` measures. Zero when the answer would fall outside 40.00..250.00,
// which is a loop too short or too long for one measure at any usable tempo.
double TempoFromLoopFrames(unsigned frames, double rate, int measures)
{
  if (frames == 0 || rate <= 0.0) return 0.0;
  const double mf = static_cast<double>(frames) / (measures < 1 ? 1 : measures);
  const double bpm = (60.0 * g_beatNum.load(std::memory_order_relaxed) *
                      (4.0 / g_beatDen.load(std::memory_order_relaxed)) * rate) / mf;
  if (bpm < kTempoMin || bpm > kTempoMax) return 0.0;
  return RoundTempo(bpm);
}

// What a finished take is worth in measures, which is what its tempo comes out
// of: a fixed Measure says so itself, AUTO and FREE are one bar.
int TakeMeasures(const MixerChannel& ch)
{
  const int m = ch.measure.load(std::memory_order_relaxed);
  return m >= 1 ? m : 1;
}

// The first finished loop claims the session timing, rounded up to a whole
// number of measures (Loop Length AUTO); later loops keep it. With no tempo yet
// the take is the tempo instead: `takeMeasures` - the channel's own Measure, one
// bar for AUTO and FREE - tells what the loop is worth, and the grid becomes the
// loop's exact length so his audio is never cut to fit a rounded BPM.
void ClaimLoopGrid(unsigned frames, double rate, int takeMeasures)
{
  if (frames == 0 || rate <= 0.0) return;
  if (g_gridMeasures.load(std::memory_order_relaxed) != 0) return;
  if (!TempoDefined()) {
    const int measures = takeMeasures < 1 ? 1 : takeMeasures;
    const double bpm = TempoFromLoopFrames(frames, rate, measures);
    if (bpm <= 0.0) {
      // No tempo fits the loop: the session stays undefined and the take plays
      // its own length, like a FREE track. The readout says so.
      g_tempoOutOfRange.store(1, std::memory_order_relaxed);
      return;
    }
    g_tempo.store(bpm, std::memory_order_relaxed);
    g_tempoOutOfRange.store(0, std::memory_order_relaxed);
    g_gridMeasures.store(measures, std::memory_order_relaxed);
    g_loopRate.store(rate, std::memory_order_relaxed);
    g_loopFrames.store(frames, std::memory_order_relaxed);
    return;
  }
  const double mf = SessionMeasureFrames(rate);
  int measures = mf > 0.0 ? static_cast<int>(std::ceil(frames / mf)) : 0;
  if (measures < 1) measures = 1;
  if (measures > kMaxGridMeasures) measures = kMaxGridMeasures;
  g_gridMeasures.store(measures, std::memory_order_relaxed);
  g_loopRate.store(rate, std::memory_order_relaxed);
  RecomputeSessionGrid();
}

// How far into the session loop the frame `at` sits: the silent stretch a take
// started there keeps in front of its own audio, so buffer index 0 stays the top of
// the loop on every synced track and [TUTTI AVVIA] can bring the whole arrangement
// back in phase. A track outside the loop sync records from the press, and a take
// started before any grid exists has nothing to line up with.
unsigned GridOffsetAt(unsigned long long at, const MixerChannel& ch)
{
  if (!ch.loopSync.load(std::memory_order_relaxed)) return 0;
  const unsigned grid = g_loopFrames.load(std::memory_order_relaxed);
  const unsigned long long origin = g_posOrigin.load(std::memory_order_relaxed);
  if (grid == 0 || origin == 0 || at < origin) return 0;
  return static_cast<unsigned>((at - origin) % grid);
}

// The playhead a take leaves behind when the hand closes it. An anchored take is
// already inside the loop, so playback goes on from the frame the writing reached:
// throwing the phrase back to the top of the bar in the middle of it would put every
// other track out of time. A take that owns the grid starts at its first sample.
// `head` is the write head, captured before the snap moves it to the new end.
unsigned GridPlayPos(const MixerChannel& ch, unsigned head)
{
  if (!ch.gridTake.load(std::memory_order_relaxed)) return 0;
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  return (len && head < len) ? head : 0;
}
AsioDrivers* g_drivers = nullptr;   // created on demand, published as asioDrivers

std::atomic<bool>          g_resetRequested{false};
std::atomic<StreamParams*> g_active{nullptr};
ASIOCallbacks g_callbacks{};
bool g_driverOpInProgress = false;
bool g_optionsUiSyncInProgress = false;
bool g_timingUiSyncInProgress = false;   // set while the tempo panel is re-filled
bool g_skipNextOptionsActivateRefresh = false;
bool g_unloadInProgress = false;
bool g_asioInitialized = false;
bool g_asio4AllRunning = false;    // one ASIO4ALL download/install job at a time
bool g_mfReady = false;            // MFStartup succeeded; FLAC export available
char g_iniPath[MAX_PATH] = {};

// Indicator refresh: the WM_TIMER tick that repaints meters and status text.
// Windows timers are ~15.6 ms granular, so options below that ask the system
// timer for 1 ms resolution; the meter decay is rescaled to stay time-based.
constexpr const char* kIniSectionDisplay = "Display";
constexpr int kMeterRefreshChoices[] = {16, 25, 50, 100, 250};
constexpr int kNumMeterRefreshChoices =
    static_cast<int>(sizeof(kMeterRefreshChoices) / sizeof(kMeterRefreshChoices[0]));
int  g_meterRefreshMs = 50;
bool g_timerPeriodRaised = false;
float g_meterDecay = 0.55f;        // per tick, recomputed from g_meterRefreshMs
float g_meterHoldDecay = 0.91f;    // same, for the peak line

struct SavedSettings {
  std::string driverName;
  double sampleRate = 48000.0;
  long inChannel = 0;
  long outChannel = 0;
  long bufferSize = 0;
};

// Lazily creates and returns the ASIO driver-list helper object.
AsioDrivers* EnsureAsioDrivers()
{
  if (!g_drivers) {
    g_drivers = new AsioDrivers();
    asioDrivers = g_drivers;  // ASIOExit() unloads the driver through this
  }
  return g_drivers;
}

// forward decls (mutually recursive UI helpers)
std::vector<std::string> EnumDrivers();
bool LoadDriver(const std::string& name, HWND sysRef);
void UnloadDriverInternal();
void StopStream();
void UpdateToggleText();
void UpdateStatus();
void UpdateInfo();
void RefreshOptionsControls();
void SafeRefreshOptions();

void ApplyOptionsFromDialog(HWND hopts);
void OpenOptions();
void ShowSplash();
void SaveSettings();
void OfferAsio4AllInstall(HWND parent);
void StartAsio4AllInstall(HWND parent);

// Session timing helpers: the grid math lives with the state, the strip and
// status refreshes are needed by both the command paths and the dialogs.
double SessionRate();
bool AnythingPlaying();
unsigned TakeFrameLimit(const MixerChannel& ch, double rate);
void CancelPendingStart(MixerChannel& ch);
// Arms the transition and returns the frame it parked it on, zero when the
// change happens on the press.
unsigned long long StartChannelMode(MixerChannel& ch, int mode);
void QuantizeTakeEnd(MixerChannel& ch);
// Loop Sync: bind a recorded phrase to the session Loop Length.
void SnapToLoopLength(MixerChannel& ch);
// Track:Loop Sync of one track, with the phrase it already holds.
void SetTrackLoopSync(MixerChannel& ch, int sync);
void UpdateChannelStrip(int idx);
// Defined with the mixer column: the height the window has decides the pitch of the
// strips and the band the dock keeps.
bool ApplyWindowHeight(int clientHeight);
void UpdateChannelStrips();
void UpdateLoopInfo();
void RefreshSequencerRow();
void SaveTimingSettings();
void RecomputeSessionGrid();
unsigned FadeFrames();
// True while a Stop Mode or a One-Shot has parked the end of the phrase on the
// audio clock and the callback has not reached it yet.
bool StopPending(const MixerChannel& ch);
void ArmPhraseEnd(MixerChannel& ch);
bool ArmDeferredStop(MixerChannel& ch);

void InitIniPath()
{
  DWORD len = GetModuleFileNameA(nullptr, g_iniPath, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) {
    std::strcpy(g_iniPath, "cindylooper.ini");
    return;
  }

  for (int i = static_cast<int>(len) - 1; i >= 0; --i) {
    if (g_iniPath[i] == '\\' || g_iniPath[i] == '/') {
      std::strcpy(g_iniPath + i + 1, "cindylooper.ini");
      return;
    }
  }
  std::strcpy(g_iniPath, "cindylooper.ini");
}

bool DriverExists(const std::vector<std::string>& names, const std::string& name)
{
  return std::find(names.begin(), names.end(), name) != names.end();
}

// The registered name is driver-version text ("ASIO4ALL v2"), so match loosely.
bool HasAsio4AllDriver(const std::vector<std::string>& names)
{
  for (const std::string& n : names) {
    std::string up;
    for (const char c : n) up.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    if (up.find("ASIO4ALL") != std::string::npos) return true;
  }
  return false;
}

bool LoadSavedSettings(SavedSettings* out)
{
  if (!out) return false;

  char driver[256] = {};
  GetPrivateProfileStringA(kIniSectionAudio, "Driver", "", driver, sizeof(driver), g_iniPath);
  if (!driver[0]) return false;

  out->driverName = driver;
  out->sampleRate = GetPrivateProfileIntA(kIniSectionAudio, "SampleRate", 48000, g_iniPath);
  out->inChannel = GetPrivateProfileIntA(kIniSectionAudio, "InputChannel", 0, g_iniPath);
  out->outChannel = GetPrivateProfileIntA(kIniSectionAudio, "OutputChannel", 0, g_iniPath);
  out->bufferSize = GetPrivateProfileIntA(kIniSectionAudio, "BufferSize", 0, g_iniPath);
  return true;
}

void ApplySavedSettingsToDriver(const SavedSettings& s)
{
  if (g_drv.numIn > 0) g_drv.inChannel = Clamp(s.inChannel, 0L, g_drv.numIn - 1);
  else g_drv.inChannel = 0;
  if (g_drv.numOut > 0) g_drv.outChannel = Clamp(s.outChannel, 0L, g_drv.numOut - 1);
  else g_drv.outChannel = 0;

  g_drv.bufferSize = s.bufferSize;
  if (g_drv.bufferSize > 0) {
    if (g_drv.bufferSize < g_drv.bMin) g_drv.bufferSize = g_drv.bMin;
    if (g_drv.bufferSize > g_drv.bMax) g_drv.bufferSize = g_drv.bMax;
  }

  g_drv.srWanted = s.sampleRate > 0.0 ? s.sampleRate : 48000.0;
}

bool RestoreSavedSettings()
{
  SavedSettings saved;
  if (!LoadSavedSettings(&saved)) return false;

  const std::vector<std::string> names = EnumDrivers();
  if (!DriverExists(names, saved.driverName)) return false;
  if (!LoadDriver(saved.driverName, g_main)) return false;

  ApplySavedSettingsToDriver(saved);
  // Measures only mean frames once the sample rate is real: the timing was
  // restored before the driver existed, so re-anchor the fixed grid here.
  if (g_loopLenPref > 0) {
    g_loopRate.store(SessionRate(), std::memory_order_relaxed);
    RecomputeSessionGrid();
  }
  UpdateToggleText();
  UpdateStatus();
  return true;
}

void SaveSettings()
{
  if (!g_drv.loaded || !g_iniPath[0]) return;

  char value[64];
  WritePrivateProfileStringA(kIniSectionAudio, "Driver", g_drv.name.c_str(), g_iniPath);

  std::sprintf(value, "%.0f", g_drv.srWanted);
  WritePrivateProfileStringA(kIniSectionAudio, "SampleRate", value, g_iniPath);

  std::sprintf(value, "%ld", g_drv.inChannel);
  WritePrivateProfileStringA(kIniSectionAudio, "InputChannel", value, g_iniPath);

  std::sprintf(value, "%ld", g_drv.outChannel);
  WritePrivateProfileStringA(kIniSectionAudio, "OutputChannel", value, g_iniPath);

  std::sprintf(value, "%ld", g_drv.bufferSize);
  WritePrivateProfileStringA(kIniSectionAudio, "BufferSize", value, g_iniPath);
}

// The timing belongs to the phrase memory, not to the audio driver, so it is
// stored in its own section and survives a driver or sample-rate change.
void SaveTimingSettings()
{
  if (!g_iniPath[0]) return;
  char value[64];

  // The tempo is not a machine setting: a session starts without one and gets
  // it from the tap, the keyboard or the first loop, so nothing here stores it.
  // An old Bpm key from an earlier build is dropped the first time this runs.
  WritePrivateProfileStringA(kIniSectionTiming, "Bpm", nullptr, g_iniPath);
  std::sprintf(value, "%d", g_beatNum.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "BeatNumerator", value, g_iniPath);
  std::sprintf(value, "%d", g_beatDen.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "BeatDenominator", value, g_iniPath);
  std::sprintf(value, "%d", g_loopLenPref);
  WritePrivateProfileStringA(kIniSectionTiming, "LoopMeasures", value, g_iniPath);
  std::sprintf(value, "%d", g_quantize.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "Quantize", value, g_iniPath);
  std::sprintf(value, "%d", g_countInRec.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "CountInRec", value, g_iniPath);
  std::sprintf(value, "%d", g_countInPlay.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "CountInPlay", value, g_iniPath);
  std::sprintf(value, "%d", g_metronome.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "Metronome", value, g_iniPath);
  std::sprintf(value, "%d", g_recAction.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "RecAction", value, g_iniPath);

  const int channels = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < channels && i < kMaxMixerChannels; ++i)
    g_measurePref[i] = g_mixer.ch[i].measure.load(std::memory_order_relaxed);
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    char key[24];
    std::sprintf(key, "Channel%dMeasures", i + 1);
    std::sprintf(value, "%d", g_measurePref[i] ? g_measurePref[i] : kMeasureFree);
    WritePrivateProfileStringA(kIniSectionTiming, key, value, g_iniPath);
  }

  std::sprintf(value, "%d", g_fadeMeasures.load(std::memory_order_relaxed));
  WritePrivateProfileStringA(kIniSectionTiming, "FadeMeasures", value, g_iniPath);
  for (int i = 0; i < channels && i < kMaxMixerChannels; ++i) {
    MixerChannel& ch = g_mixer.ch[i];
    g_allStartPref[i] = ch.allStart.load(std::memory_order_relaxed);
    g_startPref[i] = ch.startMode.load(std::memory_order_relaxed);
    g_stopPref[i] = ch.stopMode.load(std::memory_order_relaxed);
    g_reversePref[i] = ch.reverse.load(std::memory_order_relaxed);
    g_oneShotPref[i] = ch.oneShot.load(std::memory_order_relaxed);
    g_loopSyncPref[i] = ch.loopSync.load(std::memory_order_relaxed);
  }
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    char key[24];
    std::sprintf(key, "Channel%dAllStart", i + 1);
    std::sprintf(value, "%d", g_allStartPref[i]);
    WritePrivateProfileStringA(kIniSectionTiming, key, value, g_iniPath);
    std::sprintf(key, "Channel%dStartMode", i + 1);
    std::sprintf(value, "%d", g_startPref[i]);
    WritePrivateProfileStringA(kIniSectionTiming, key, value, g_iniPath);
    std::sprintf(key, "Channel%dStopMode", i + 1);
    std::sprintf(value, "%d", g_stopPref[i]);
    WritePrivateProfileStringA(kIniSectionTiming, key, value, g_iniPath);
    std::sprintf(key, "Channel%dReverse", i + 1);
    std::sprintf(value, "%d", g_reversePref[i]);
    WritePrivateProfileStringA(kIniSectionTiming, key, value, g_iniPath);
    std::sprintf(key, "Channel%dOneShot", i + 1);
    std::sprintf(value, "%d", g_oneShotPref[i]);
    WritePrivateProfileStringA(kIniSectionTiming, key, value, g_iniPath);
    std::sprintf(key, "Channel%dLoopSync", i + 1);
    std::sprintf(value, "%d", g_loopSyncPref[i]);
    WritePrivateProfileStringA(kIniSectionTiming, key, value, g_iniPath);
  }
}

// Restores the timing, dropping anything out of range back to the defaults.
void LoadTimingSettings()
{
  if (!g_iniPath[0]) return;

  char text[32];
  // No Bpm is read: the session tempo starts undefined and the player, the tap
  // or the first loop give it. See SaveTimingSettings.
  GetPrivateProfileStringA(kIniSectionTiming, "BeatNumerator", "4", text, sizeof(text), g_iniPath);
  const int num = std::atoi(text);
  GetPrivateProfileStringA(kIniSectionTiming, "BeatDenominator", "4", text, sizeof(text), g_iniPath);
  const int den = std::atoi(text);
  for (int i = 0; i < kNumBeats; ++i) {
    if (kBeats[i][0] == num && kBeats[i][1] == den) {
      g_beatNum.store(num);
      g_beatDen.store(den);
      break;
    }
  }

  const int measures = GetPrivateProfileIntA(kIniSectionTiming, "LoopMeasures", 0, g_iniPath);
  if (measures >= 0 && measures <= kMaxGridMeasures) {
    g_loopLenPref = measures;
    g_gridMeasures.store(measures);
    g_loopRate.store(measures > 0 ? SessionRate() : 0.0, std::memory_order_relaxed);
  }

  g_quantize.store(GetPrivateProfileIntA(kIniSectionTiming, "Quantize", 1, g_iniPath));
  if (g_quantize.load(std::memory_order_relaxed) < 0 || g_quantize.load(std::memory_order_relaxed) > 2)
    g_quantize.store(1);
  g_countInRec.store(GetPrivateProfileIntA(kIniSectionTiming, "CountInRec", 0, g_iniPath) ? 1 : 0);
  g_countInPlay.store(GetPrivateProfileIntA(kIniSectionTiming, "CountInPlay", 0, g_iniPath) ? 1 : 0);
  g_metronome.store(GetPrivateProfileIntA(kIniSectionTiming, "Metronome", 0, g_iniPath) ? 1 : 0);
  g_recAction.store(GetPrivateProfileIntA(kIniSectionTiming, "RecAction", kRecActionOverdub,
                                          g_iniPath) == kRecActionPlay
                        ? kRecActionPlay
                        : kRecActionOverdub);

  const int channels = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    char key[24];
    std::sprintf(key, "Channel%dMeasures", i + 1);
    char value[16];
    GetPrivateProfileStringA(kIniSectionTiming, key, "-1", value, sizeof(value), g_iniPath);
    const int m = std::atoi(value);
    if (m != kMeasureAuto && m != kMeasureFree && !(m >= 1 && m <= kMaxGridMeasures)) continue;
    g_measurePref[i] = m;
    if (i < channels) g_mixer.ch[i].measure.store(m, std::memory_order_relaxed);
  }

  const int fade = GetPrivateProfileIntA(kIniSectionTiming, "FadeMeasures", 1, g_iniPath);
  bool knownFade = false;
  for (int i = 0; i < kNumFadeMeasures; ++i)
    if (kFadeMeasures[i] == fade) knownFade = true;
  g_fadeMeasures.store(knownFade ? fade : 1, std::memory_order_relaxed);

  for (int i = 0; i < kMaxMixerChannels; ++i) {
    char key[24], value[16];
    std::sprintf(key, "Channel%dAllStart", i + 1);
    GetPrivateProfileStringA(kIniSectionTiming, key, "1", value, sizeof(value), g_iniPath);
    const int all = std::atoi(value) ? 1 : 0;
    g_allStartPref[i] = all;
    if (i < channels) g_mixer.ch[i].allStart.store(all, std::memory_order_relaxed);

    std::sprintf(key, "Channel%dStartMode", i + 1);
    GetPrivateProfileStringA(kIniSectionTiming, key, "0", value, sizeof(value), g_iniPath);
    const int start = std::atoi(value) ? kStartFadeIn : kStartImmediate;
    g_startPref[i] = start;
    if (i < channels) g_mixer.ch[i].startMode.store(start, std::memory_order_relaxed);

    std::sprintf(key, "Channel%dStopMode", i + 1);
    GetPrivateProfileStringA(kIniSectionTiming, key, "0", value, sizeof(value), g_iniPath);
    int stop = std::atoi(value);
    if (stop < kStopImmediate || stop > kStopLoopEnd) stop = kStopImmediate;
    g_stopPref[i] = stop;
    if (i < channels) g_mixer.ch[i].stopMode.store(stop, std::memory_order_relaxed);

    std::sprintf(key, "Channel%dReverse", i + 1);
    GetPrivateProfileStringA(kIniSectionTiming, key, "0", value, sizeof(value), g_iniPath);
    const int rev = std::atoi(value) ? 1 : 0;
    g_reversePref[i] = rev;
    if (i < channels) g_mixer.ch[i].reverse.store(rev, std::memory_order_relaxed);

    std::sprintf(key, "Channel%dOneShot", i + 1);
    GetPrivateProfileStringA(kIniSectionTiming, key, "0", value, sizeof(value), g_iniPath);
    const int shot = std::atoi(value) ? 1 : 0;
    g_oneShotPref[i] = shot;
    if (i < channels) g_mixer.ch[i].oneShot.store(shot, std::memory_order_relaxed);

    // ON is the factory state of the unit, so a missing key keeps the sync on.
    std::sprintf(key, "Channel%dLoopSync", i + 1);
    GetPrivateProfileStringA(kIniSectionTiming, key, "1", value, sizeof(value), g_iniPath);
    const int sync = std::atoi(value) ? 1 : 0;
    g_loopSyncPref[i] = sync;
    if (i < channels) g_mixer.ch[i].loopSync.store(sync, std::memory_order_relaxed);
  }
  RecomputeSessionGrid();
}

// Reads the saved indicator refresh; values outside the offered set fall back.
void LoadMeterRefresh()
{
  if (!g_iniPath[0]) return;
  const int ms = GetPrivateProfileIntA(kIniSectionDisplay, "IndicatorRefreshMs", 50, g_iniPath);
  for (int i = 0; i < kNumMeterRefreshChoices; ++i) {
    if (kMeterRefreshChoices[i] == ms) {
      g_meterRefreshMs = ms;
      return;
    }
  }
  g_meterRefreshMs = 50;
}

// Re-arms the UI timer and matches the system timer resolution to the chosen
// interval; the decay factor is derived from it so meters fade at the same
// speed at any refresh.
void ApplyMeterRefresh(HWND main)
{
  if (main) {
    KillTimer(main, 1);
    SetTimer(main, 1, static_cast<UINT>(g_meterRefreshMs), nullptr);
  }
  const bool fine = g_meterRefreshMs < 16;
  if (fine && !g_timerPeriodRaised) {
    timeBeginPeriod(1);
    g_timerPeriodRaised = true;
  } else if (!fine && g_timerPeriodRaised) {
    timeEndPeriod(1);
    g_timerPeriodRaised = false;
  }
  g_meterDecay = std::pow(0.55f, static_cast<float>(g_meterRefreshMs) / 250.0f);
  // The peak line is allowed two seconds to fall to a hundredth of the bar,
  // whatever the refresh interval is.
  g_meterHoldDecay = std::pow(0.01f, static_cast<float>(g_meterRefreshMs) / 2000.0f);
}

// Re-reads capabilities and runtime defaults from the currently loaded driver.
void RefreshLoadedDriverState()
{
  if (!g_drv.loaded) return;

  ASIOGetChannels(&g_drv.numIn, &g_drv.numOut);
  ASIOGetBufferSize(&g_drv.bMin, &g_drv.bMax, &g_drv.bPref, &g_drv.bGran);
  ASIOSampleRate srApi{};
  if (ASIOGetSampleRate(&srApi) == ASE_OK) {
    double sr = FromAsioRate(srApi);
    g_drv.srCurrent.store(sr);
    if (sr > 0.0) g_drv.srWanted = sr;
  }
}

// --------------------------------------------------------------- ASIO glue
// Enumerates available ASIO driver names from the SDK driver list.
std::vector<std::string> EnumDrivers()
{
  std::vector<std::string> out;
  AsioDrivers* d = EnsureAsioDrivers();

  char  store[kMaxDrivers][kAsioNameLen] = {};
  char* ptrs[kMaxDrivers];
  for (int i = 0; i < kMaxDrivers; ++i) ptrs[i] = store[i];

  long n = kMaxDrivers;
  // Compiles against both historical forms:
  //   bool getDriverNames(char**, long&)   (SDK 2.3.x e writes back n)
  //   long getDriverNames(char**, long)
  // We recover the real names by skipping empty slots either way.
  d->getDriverNames(ptrs, n);

  for (int i = 0; i < kMaxDrivers; ++i) {
    std::string s(store[i]);
    if (!s.empty()) out.push_back(s);
  }
  return out;
}

// Stops active stream and fully unloads the currently selected ASIO driver.
void UnloadDriverInternal()
{
  if (g_unloadInProgress) return;
  g_unloadInProgress = true;

  StopStream();

  if (g_asioInitialized) {
#if defined(_MSC_VER)
    __try {
      ASIOExit();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      // Some drivers are unstable during teardown; keep the UI alive.
    }
#else
    // GCC has no __try/__except; vendor faults abort the app here.
    ASIOExit();
#endif
    g_asioInitialized = false;
  }

  if (g_drivers) {
#if defined(_MSC_VER)
    __try {
      g_drivers->removeCurrentDriver();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      // Keep app alive even if the vendor unload path faults.
    }
#else
    g_drivers->removeCurrentDriver();
#endif
  }

  g_drv.Reset();
  g_unloadInProgress = false;
}

void UnloadDriver()
{
  UnloadDriverInternal();
}

// Loads and initializes one ASIO driver, then caches its capabilities.
bool LoadDriver(const std::string& name, HWND sysRef)
{
  UnloadDriver();
  g_drv.Reset();
  AsioDrivers* d = EnsureAsioDrivers();

  std::vector<char> nm(name.begin(), name.end());
  nm.push_back('\0');                    // loadDriver takes char*, not const
  if (!d->loadDriver(nm.data())) {
    MessageBoxA(g_main, "Impossibile caricare il driver.", kAppTitle, MB_ICONERROR);
    return false;
  }

  ASIODriverInfo di{};
  di.asioVersion = 2;
  di.sysRef = sysRef;
  if (ASIOInit(&di) != ASE_OK) {
    char msg[256];
    sprintf(msg, "ASIOInit fallita:\n%s",
            di.errorMessage[0] ? di.errorMessage : name.c_str());
    MessageBoxA(g_main, msg, kAppTitle, MB_ICONERROR);
    d->removeCurrentDriver();
    return false;
  }

  g_asioInitialized = true;
  g_drv.loaded  = true;
  g_drv.name    = name;
  g_drv.version = di.driverVersion;
  RefreshLoadedDriverState();
  if (g_drv.srCurrent.load() <= 0.0) g_drv.srWanted = 48000.0;
  g_drv.inChannel = 0;
  g_drv.outChannel = 0;
  g_drv.bufferSize = 0;
  return true;
}

// The two click voices. A classic metronome says TI on the down-beat and TA on
// the rest, so the accent carries a clearly higher tone as well as more level;
// the count-in keeps the single 1 kHz tone it has always had, so switching the
// metronome on does not change how a count-in sounds.
struct ClickTone {
  float  accentLevel;
  float  normalLevel;
  double accentHz;
  double normalHz;
};
constexpr ClickTone kMetronomeTone{ 0.5f, 0.34f, 1500.0, 950.0 };
constexpr ClickTone kCountInTone{ 0.5f, 0.3f, 1000.0, 1000.0 };

// Renders one click train into the mix: a burst starts on every beat frame and
// decays in about 30 ms, so the click stays short at any tempo. `beatIndex`
// counts from the anchor the train was built for, which is what decides whether
// this beat is the TI of the measure or one of the TA.
void RenderClicks(ClickState& st, double* mix, long frames, unsigned long long clock,
                  double rate, unsigned long long beatFrames, int beatsPerMeasure,
                  const ClickTone& tone)
{
  if (beatFrames == 0 || rate <= 0.0) return;
  const float decay = static_cast<float>(std::exp(std::log(0.001) / (0.03 * rate)));
  for (long i = 0; i < frames; ++i) {
    const unsigned long long f = clock + static_cast<unsigned long long>(i);
    if (f >= st.nextBeat) {
      const bool accent = beatsPerMeasure > 0 &&
                          st.beatIndex % static_cast<unsigned long long>(beatsPerMeasure) == 0;
      st.env = accent ? tone.accentLevel : tone.normalLevel;
      st.hz = accent ? tone.accentHz : tone.normalHz;
      st.phase = 0.0;
      ++st.beatIndex;
      st.nextBeat = f + beatFrames;
    }
    if (st.env > 0.002f) {
      mix[i] += static_cast<double>(std::sin(st.phase * 2.0 * 3.14159265358979) * st.env);
      st.phase += st.hz / rate;
      if (st.phase > 1.0) st.phase -= 1.0;
      st.env *= decay;
    }
  }
}

// Puts the metronome back on the session grid. The beats are counted from
// g_posOrigin - the same anchor the Misura/Battuta readout uses - so the TI
// always falls on the first beat of the measure, and a tempo or meter change
// moves the clicks with the grid instead of letting them drift.
void AlignToSessionGrid(ClickState& st, unsigned long long clock, unsigned long long beatFrames)
{
  const unsigned long long origin = g_posOrigin.load(std::memory_order_relaxed);
  if (st.seen == origin && st.grid == beatFrames && st.nextBeat > clock) return;
  st.seen = origin;
  st.grid = beatFrames;
  const unsigned long long after = clock > origin ? clock - origin : 0;
  // Round up to the next beat of the grid; a clock sitting exactly on a
  // boundary keeps that boundary, so the down-beat is never skipped.
  const unsigned long long beats = after ? (after + beatFrames - 1) / beatFrames : 0;
  st.nextBeat = origin + beats * beatFrames;
  st.beatIndex = beats;
  st.env = 0.0f;
  st.phase = 0.0;
}

// Main audio callback: decodes the input once (monitor and overdub source),
// records/plays every mixer channel and sums them into the output. Runs on the
// ASIO thread: no locks, no allocation, shared state only through atomics.
void OnBufferSwitch(long index, ASIOBool /*directProcess*/)
{
  StreamParams* p = g_active.load(std::memory_order_acquire);
  if (!p) return;
  const long wIn = SampleWidth(p->inType), wOut = SampleWidth(p->outType);
  if (wIn == 0 || wOut == 0) { ASIOOutputReady(); return; }

  const unsigned char* src = static_cast<const unsigned char*>(p->buffers[0].buffers[index]);
  unsigned char*       dst = static_cast<unsigned char*>(p->buffers[1].buffers[index]);
  double* input = p->input.data();
  double* mix = p->mix.data();

  for (long i = 0; i < p->frames; ++i)
    input[i] = ReadSample(src + i * wIn, p->inType);
  std::memcpy(mix, input, static_cast<size_t>(p->frames) * sizeof(double));

  int n = g_mixer.count.load(std::memory_order_acquire);
  if (n > kMaxMixerChannels) n = kMaxMixerChannels;

  // The audio clock is what knows when a measure or beat boundary arrives, so
  // a quantized start or a count-in is parked by the UI and fired here.
  const unsigned long long clock = g_streamFrames.load(std::memory_order_relaxed);
  // A sequence that is playing puts its transitions on the tracks before the
  // callback looks for what is due, so an event can take effect on this very pass.
  if (g_seqState.load(std::memory_order_acquire) == kSeqPlaying)
    SeqStep(clock, static_cast<unsigned long long>(p->frames));
  for (int c = 0; c < n; ++c) {
    MixerChannel& ch = g_mixer.ch[c];
    const int pending = ch.pendingMode.load(std::memory_order_acquire);
    if (pending < 0) continue;
    if (clock < ch.pendingAt.load(std::memory_order_relaxed)) continue;
    ch.pendingMode.store(-1, std::memory_order_release);
    // The boundary the press asked for, not the buffer that noticed it: the
    // sequence replays the transition on the frame it was meant to land on.
    SetChannelModeAt(ch, pending, ch.pendingAt.load(std::memory_order_relaxed));
    // The press asked for the phrase from its first sample, on this frame.
    if (pending == static_cast<int>(LooperMode::PLAY))
      ch.playPos.store(0, std::memory_order_relaxed);
    // The take it was waiting for has started: the count-in is over.
    if (g_countInUntil.load(std::memory_order_relaxed) <=
        ch.pendingAt.load(std::memory_order_relaxed))
      g_countInUntil.store(0, std::memory_order_relaxed);
  }

  // Snapshot the modes once so a UI transition cannot split a callback.
  int modes[kMaxMixerChannels];
  for (int c = 0; c < n; ++c)
    modes[c] = g_mixer.ch[c].mode.load(std::memory_order_acquire);

  // Recording pass: append the input to channels recording a fresh loop. Once
  // the session grid exists an AUTO recording stops on it, and a synced FREE
  // take is closed on it by SnapToLoopLength when the player stops it.
  for (int c = 0; c < n; ++c) {
    if (modes[c] != static_cast<int>(LooperMode::REC)) continue;
    MixerChannel& ch = g_mixer.ch[c];
    float* data = ch.data.load(std::memory_order_acquire);
    if (!data) continue;
    const unsigned maxFrames = ch.maxFrames.load(std::memory_order_relaxed);
    const unsigned grid = g_loopFrames.load(std::memory_order_relaxed);
    // A channel with a fixed Measure stops on its own length; AUTO stops on the
    // session grid, FREE only on the buffer.
    const unsigned cap = ch.recLimitFrames.load(std::memory_order_relaxed);
    unsigned limit = cap ? (cap < maxFrames ? cap : maxFrames)
                         : ((grid && grid < maxFrames) ? grid : maxFrames);
    unsigned pos = ch.recordPos.load(std::memory_order_relaxed);
    if (pos == 0) {
      // The first sample of a fresh take goes where the loop is, not where the hand
      // pressed: what the grid already covers stays silent in front of it.
      const unsigned off = GridOffsetAt(clock, ch);
      if (off && off < limit) {
        std::memset(data, 0, static_cast<size_t>(off) * sizeof(float));
        ch.gridTake.store(1, std::memory_order_relaxed);
        ch.length.store(off, std::memory_order_relaxed);
        pos = off;
      }
    }
    if (pos < limit) {
      int milli = ch.peakMilli.load(std::memory_order_relaxed);
      for (long i = 0; i < p->frames && pos < limit; ++i) {
        const float s = static_cast<float>(input[i]);
        data[pos++] = s;
        const int a = PeakMilli(s);
        if (a > milli) milli = a;               // what is being written
      }
      ch.peakMilli.store(milli, std::memory_order_relaxed);
      ch.recordPos.store(pos, std::memory_order_relaxed);
      ch.length.store(pos, std::memory_order_relaxed);
    }
    if (pos >= limit) {
      // End of the loop: either the grid was reached or the buffer is full. What
      // happens next is the unit's Rec:Rec Action (p.15, factory value
      // REC->OVERDUB): the boundary is a door, not a wall, so a take started just
      // before it keeps being written from the first sample instead of dying with
      // the handful of frames that were left. A reversed or one-shot phrase cannot
      // be overdubbed (Track:Reverse / Track:One-Shot on the unit), so it only
      // plays.
      const bool dub = g_recAction.load(std::memory_order_relaxed) == kRecActionOverdub &&
                       !ch.reverse.load(std::memory_order_relaxed) &&
                       !ch.oneShot.load(std::memory_order_relaxed);
      ch.playPos.store(0, std::memory_order_relaxed);
      // Logged on the frame of the callback that crossed the door, which is the
      // buffer it happened in rather than the exact sample.
      SetChannelModeAt(ch, static_cast<int>(dub ? LooperMode::OVERDUB : LooperMode::PLAY), clock);
      // A One-Shot phrase plays once from the start to the end and stops; the
      // first pass of it begins with the next callback.
      if (ch.oneShot.load(std::memory_order_relaxed))
        ch.stopAt.store(clock + static_cast<unsigned long long>(p->frames) +
                            static_cast<unsigned long long>(pos),
                        std::memory_order_relaxed);
      if (!grid)
        ClaimLoopGrid(pos, ch.recordRate.load(std::memory_order_relaxed),
                      TakeMeasures(ch));
    }
  }

  // Playback / overdub pass: mix each loop into the output; overdub also adds
  // the raw input into the loop buffer (clipped to avoid runaway levels).
  for (int c = 0; c < n; ++c) {
    const int m = modes[c];
    if (m != static_cast<int>(LooperMode::PLAY) &&
        m != static_cast<int>(LooperMode::OVERDUB)) continue;
    MixerChannel& ch = g_mixer.ch[c];
    float* data = ch.data.load(std::memory_order_acquire);
    const unsigned len = ch.length.load(std::memory_order_relaxed);
    if (!data || len == 0) continue;
    const double gain = ch.mute.load(std::memory_order_relaxed)
                            ? 0.0
                            : static_cast<double>(ch.gain.load(std::memory_order_relaxed));
    unsigned pos = ch.playPos.load(std::memory_order_relaxed);
    if (pos >= len) pos = 0;
    // Track:Reverse reads the same buffer from the last sample backwards.
    const bool rev = ch.reverse.load(std::memory_order_relaxed) != 0;
    // A phrase that was told to end on the clock (Stop Mode LOOP END / FADE OUT,
    // One-Shot) cuts this callback short, so the ramp finishes on the same frame
    // the loop stops on.
    const unsigned long long stopAt = ch.stopAt.load(std::memory_order_relaxed);
    const bool cut = stopAt && clock + static_cast<unsigned long long>(p->frames) > stopAt;
    const long frames = cut ? static_cast<long>(stopAt > clock ? stopAt - clock : 0)
                            : p->frames;

    if (m == static_cast<int>(LooperMode::PLAY)) {
      int milli = ch.peakMilli.load(std::memory_order_relaxed);
      // Start Mode "FADE IN" brings the level up over Fade Time; the ramp is
      // fixed point so no floating state has to be shared with the UI thread.
      // Stop Mode "FADE OUT" runs the same ramp the other way.
      unsigned fade = ch.playFade.load(std::memory_order_relaxed);
      unsigned step = ch.fadeStep.load(std::memory_order_relaxed);
      const bool out = ch.fadingOut.load(std::memory_order_relaxed) != 0;
      for (long i = 0; i < frames; ++i) {
        const double contrib = static_cast<double>(data[rev ? len - 1 - pos : pos]) *
                               gain * (static_cast<double>(fade) / kUnity);
        mix[i] += contrib;
        const int a = PeakMilli(static_cast<float>(contrib));
        if (a > milli) milli = a;
        if (step) {
          if (out) {
            fade = fade > step ? fade - step : 0u;
            if (!fade) step = 0;
          } else {
            fade += step;
            if (fade >= kUnity) { fade = kUnity; step = 0; }
          }
        }
        if (++pos >= len) pos = 0;
      }
      if (step != ch.fadeStep.load(std::memory_order_relaxed))
        ch.fadeStep.store(step, std::memory_order_relaxed);
      ch.playFade.store(fade, std::memory_order_relaxed);
      ch.peakMilli.store(milli, std::memory_order_relaxed);
    } else {
      int milli = ch.peakMilli.load(std::memory_order_relaxed);
      for (long i = 0; i < frames; ++i) {
        const double loop = data[pos];
        const double contrib = loop * gain;
        mix[i] += contrib;
        const int a = PeakMilli(static_cast<float>(contrib));
        if (a > milli) milli = a;
        data[pos] = Clamp(static_cast<float>(loop + input[i]), -1.0f, 1.0f);
        if (++pos >= len) pos = 0;
      }
      ch.peakMilli.store(milli, std::memory_order_relaxed);
    }
    ch.playPos.store(pos, std::memory_order_relaxed);
    if (stopAt && clock + static_cast<unsigned long long>(p->frames) >= stopAt) {
      // The parked end is reached: the phrase is over, exactly like the unit's
      // one-shot and "stop at loop end" behaviours.
      ch.stopAt.store(0, std::memory_order_relaxed);
      ch.fadingOut.store(0, std::memory_order_relaxed);
      ch.fadeStep.store(0, std::memory_order_relaxed);
      ch.playFade.store(kUnity, std::memory_order_relaxed);
      ch.playPos.store(0, std::memory_order_relaxed);
      // The parked frame is the exact instant the phrase ends, so it is the frame
      // the sequence has to replay.
      SetChannelModeAt(ch, static_cast<int>(LooperMode::STOPPED), stopAt);
    }
  }

  // Two click trains live on the beat: the count-in, which the unit counts with
  // its rhythm sound, and the metronome. Both go to the output only and are
  // never written into a loop, because recording reads the input, not the mix.
  const double rate = g_drv.srCurrent.load(std::memory_order_relaxed);
  const unsigned long long beatFrames =
      static_cast<unsigned long long>(SessionBeatFrames(rate));
  const int num = g_beatNum.load(std::memory_order_relaxed);

  const unsigned long long countInEnd = g_countInUntil.load(std::memory_order_relaxed);
  if (countInEnd > clock) {
    if (g_click.seen != countInEnd) {
      g_click.seen = countInEnd;
      g_click.grid = beatFrames;
      g_click.nextBeat = clock;
      g_click.beatIndex = 0;
      g_click.env = 0.0f;
      g_click.phase = 0.0;
    }
    // The count-in keeps the sound it always had: one tone, the first beat
    // louder.
    RenderClicks(g_click, mix, p->frames, clock, rate, beatFrames, num,
                 kCountInTone);
  } else {
    g_click.env = 0.0f;
    // The metronome waits while the count-in is clicking, so the two never
    // stack on the same beat.
    if (g_metronome.load(std::memory_order_relaxed) && beatFrames) {
      AlignToSessionGrid(g_meta, clock, beatFrames);
      RenderClicks(g_meta, mix, p->frames, clock, rate, beatFrames, num, kMetronomeTone);
    } else {
      g_meta.env = 0.0f;
    }
  }

  // Master gain, then the output meter peak of what actually goes to the bus.
  const double master = g_masterGain.load(std::memory_order_relaxed);
  int milli = g_masterPeakMilli.load(std::memory_order_relaxed);
  for (long i = 0; i < p->frames; ++i) {
    const double out = Clamp(mix[i] * master, -1.0, 1.0);
    const int a = PeakMilli(static_cast<float>(out));
    if (a > milli) milli = a;
    WriteSample(dst + i * wOut, p->outType, out);
  }
  g_masterPeakMilli.store(milli, std::memory_order_relaxed);
  g_streamFrames.store(clock + static_cast<unsigned long long>(p->frames),
                       std::memory_order_relaxed);
  ASIOOutputReady();
}

// ASIO callback for sample-rate changes notified by the driver.
void OnRateChange(ASIOSampleRate rate) { g_drv.srCurrent.store(FromAsioRate(rate)); }

// Time-info callback wrapper that reuses the plain buffer callback path.
ASIOTime* OnBufferSwitchTimeInfo(ASIOTime*, long index, ASIOBool direct)
{
  OnBufferSwitch(index, direct);
  return nullptr;
}

// Generic ASIO message callback used for reset/support notifications.
long OnAsioMessage(long selector, long value, void* /*message*/, double* /*opt*/)
{
  switch (selector) {
    case kAsioSelectorSupported:
      return (value == kAsioEngineVersion || value == kAsioResetRequest ||
              value == kAsioBufferSizeChange || value == kAsioResyncRequest ||
              value == kAsioLatenciesChanged) ? 1 : 0;
    case kAsioEngineVersion:    return 2;
    case kAsioSupportsTimeInfo: return 0;    // plain bufferSwitch only
    case kAsioSupportsTimeCode: return 0;
    case kAsioResetRequest:
    case kAsioBufferSizeChange:
      g_resetRequested.store(true, std::memory_order_relaxed);
      return 1;
    case kAsioResyncRequest:
    case kAsioLatenciesChanged: return 1;
    default:                    return 0;
  }
}

// Registers function pointers used by ASIO for audio and control callbacks.
void SetupCallbacks()
{
  g_callbacks.bufferSwitch         = &OnBufferSwitch;
  g_callbacks.sampleRateDidChange  = &OnRateChange;
  g_callbacks.asioMessage          = &OnAsioMessage;
  g_callbacks.bufferSwitchTimeInfo = &OnBufferSwitchTimeInfo;
}

// Creates ASIO buffers and starts real-time streaming with current settings.
bool StartStream(HWND parent)
{
  if (g_drv.started) return true;

  if (!g_drv.loaded) {
    std::vector<std::string> names = EnumDrivers();
    if (names.empty()) {
      const int ans = MessageBoxA(parent,
          "Nessun driver ASIO trovato.\n\nVuoi scaricare e installare ASIO4ALL,\n"
          "il driver ASIO gratuito per periferiche WDM?",
          kAppTitle, MB_YESNO | MB_ICONQUESTION);
      if (ans == IDYES) StartAsio4AllInstall(parent);
      return false;
    }
    if (!LoadDriver(names[0], parent)) return false;
  }
  if (g_drv.numIn <= 0 || g_drv.numOut <= 0) {
    MessageBoxA(parent, "Il driver non espone canali di ingresso o di uscita.",
                kAppTitle, MB_ICONERROR);
    return false;
  }

  // Sample rate: apply if accepted, otherwise keep the driver's own.
  double target = g_drv.srWanted;
  if (ASIOCanSampleRate(ToAsioRate(target)) == ASE_OK &&
      g_drv.srCurrent.load() != target)
    ASIOSetSampleRate(ToAsioRate(target));
  ASIOSampleRate srApi{};
  ASIOGetSampleRate(&srApi);
  g_drv.srCurrent.store(FromAsioRate(srApi));

  // Buffer size.
  long bufsz = g_drv.bufferSize ? g_drv.bufferSize : g_drv.bPref;
  if (bufsz < g_drv.bMin) bufsz = g_drv.bMin;
  if (bufsz > g_drv.bMax) bufsz = g_drv.bMax;

  auto* p = new StreamParams{};
  p->buffers[0].isInput = ASIOTrue;  p->buffers[0].channelNum = g_drv.inChannel;
  p->buffers[1].isInput = ASIOFalse; p->buffers[1].channelNum = g_drv.outChannel;
  SetupCallbacks();
  if (ASIOCreateBuffers(p->buffers, 2, bufsz, &g_callbacks) != ASE_OK) {
    delete p;
    MessageBoxA(parent, "ASIOCreateBuffers fallita.", kAppTitle, MB_ICONERROR);
    return false;
  }
  g_drv.buffersCreated = true;
  g_drv.bufferSize = bufsz;

  ASIOChannelInfo ci{};
  ci.channel = g_drv.inChannel;  ci.isInput = ASIOTrue;
  ASIOGetChannelInfo(&ci);
  g_drv.inType = ci.type;
  ci.channel = g_drv.outChannel; ci.isInput = ASIOFalse;
  ASIOGetChannelInfo(&ci);
  g_drv.outType = ci.type;

  p->frames = bufsz;
  p->inType = g_drv.inType;
  p->outType = g_drv.outType;
  p->input.assign(static_cast<size_t>(bufsz), 0.0);   // UI thread allocations
  p->mix.assign(static_cast<size_t>(bufsz), 0.0);

  if (SampleWidth(p->inType) == 0 || SampleWidth(p->outType) == 0) {
    char msg[160];
    sprintf(msg, "Formato campioni non gestito (in: %ld, out: %ld).\n"
                 "Gestiti: int16 / int24 / int32 / float32 LSB.",
            p->inType, p->outType);
    StopStream();   // disposes the buffers just created
    delete p;
    MessageBoxA(parent, msg, kAppTitle, MB_ICONERROR);
    return false;
  }

  g_active.store(p, std::memory_order_release);
  if (ASIOStart() != ASE_OK) {
    StopStream();   // publishes nullptr, disposes buffers, deletes p
    MessageBoxA(parent, "ASIOStart fallita.", kAppTitle, MB_ICONERROR);
    return false;
  }
  g_drv.started = true;
  return true;
}

// Stops ASIO processing and disposes callback snapshot and driver buffers.
void StopStream()
{
  // Order matters: detach first (callback becomes a no-op), then ASIOStop,
  // only then free the snapshot and the driver buffers.
  StreamParams* p = g_active.exchange(nullptr);
  if (g_drv.started) { ASIOStop(); g_drv.started = false; }
  delete p;
  if (g_drv.buffersCreated) { ASIODisposeBuffers(); g_drv.buffersCreated = false; }
}

// ------------------------------------------------------------------ the suit
// src/theme.hpp carries the numbers of every suit and src/theme_paint.hpp the GDI
// half that realises them. What stays here is the part that belongs to this
// program: which suit was chosen, how the windows are told about it, and where the
// choice is remembered.

// Swapping the suit while the program is open means every surface has to be laid
// down again, including the one behind each child control. Windows that do not
// exist yet simply miss it: they read the palette when they are first painted.
void ApplyTheme(int idx)
{
  if (!SetTheme(idx)) return;
  FreeThemeGdi();
  RepaintTheme(g_main);
  RepaintTheme(g_opts);
  RepaintTheme(g_splash);
}

// The three faces of the kit are packed by app.rc as RCDATA blocks. The ids are
// handed to the module because another program may number its resources otherwise.
constexpr UINT kFontSansRes = 130, kFontBoldRes = 131, kFontMonoRes = 132;

// The suit is stored by name, not by number: a table that grows keeps the choices
// already written in the file pointing at the suit they meant.
void LoadThemeSetting()
{
  if (!g_iniPath[0]) return;
  char name[32] = {};
  GetPrivateProfileStringA(kIniSectionDisplay, "Theme", kThemes[0].name,
                           name, static_cast<DWORD>(sizeof(name)), g_iniPath);
  for (int i = 0; i < kNumThemes; ++i)
    if (!std::strcmp(name, kThemes[i].name)) { SetTheme(i); return; }
  SetTheme(0);
}

void SaveThemeSetting()
{
  if (!g_iniPath[0]) return;
  WritePrivateProfileStringA(kIniSectionDisplay, "Theme", ThemeName(g_themeIndex), g_iniPath);
}

// -------------------------------------------------------------- UI helpers
// Hover help, the Windows 95 kind: every control the pointer rests on gets a
// balloon saying what it does. One tooltip control per holder window -- the window
// that owns the control and so receives the point when the control itself does not
// -- kept as a property of that window so a destroyed window takes its tooltips with
// it and a rebuilt one cannot inherit stale tools.
constexpr const char* kTipProperty = "CindyLooperTips";
std::vector<char*> g_tipTexts;

// The balloon text of the controls built by the layout code lives on the stack,
// and the tooltip control is free to read the string later, so every tip is
// copied into a buffer that stays until the process ends.
char* TipText(const char* text)
{
  const size_t n = std::strlen(text) + 1;
  char* copy = new char[n];
  std::memcpy(copy, text, n);
  g_tipTexts.push_back(copy);
  return copy;
}

HWND TipWindow(HWND holder, HWND frame)
{
  HWND tt = static_cast<HWND>(GetPropA(holder, kTipProperty));
  if (tt && IsWindow(tt)) return tt;
  tt = CreateWindowExA(0, TOOLTIPS_CLASS, nullptr,
                       WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                       CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
                       frame, nullptr, g_hInst, nullptr);
  if (!tt) return nullptr;
  // Nessuno stile topmost: il palloncino e' posseduto dalla finestra che spiega,
  // quindi le sta sopra da solo.  Topmost lo terrebbe sopra anche le finestre degli
  // altri programmi, che e' la cosa opposta a quella giusta.  Il possessore deve
  // essere una finestra vera: un WS_POPUP posseduto da un figlio non esce, e questo
  // vale anche per la nota agganciata al pannello dockato.
  SendMessageA(tt, TTM_SETDELAYTIME, TTDT_INITIAL, 250);
  SendMessageA(tt, TTM_SETDELAYTIME, TTDT_AUTOPOP, 15000);
  SendMessageA(tt, TTM_SETMAXTIPWIDTH, 0, 320);
  // Nessun TTM_SETTIPBKCOLOR/TTM_SETTIPTEXTCOLOR: senza manifest il processo
  // prende la comctl32 v5, e li' i colori propri spengono la scritta -- misurato
  // su tests/tooltip-colour-probe.cpp, che col colore di default esce chiaro e leggibile
  // (bordo 219, testo scuro) e coi due messaggi resta un rettangolo piatto
  // 107,107,107 senza una riga di testo. Il palloncino di sistema e' gia' la
  // nota chiara con la scritta scura che vuole il kit.
  SetPropA(holder, kTipProperty, tt);
  return tt;
}

// Sfila il palloncino di una finestra. Va chiamato quando la finestra perde
// l'attivazione: senza di esso il palloncino resta appeso finche' il mouse non ci
// passa sopra, e chi cambia schermata si trova una nota vecchia in faccia.
void PopTips(HWND owner)
{
  HWND tt = static_cast<HWND>(GetPropA(owner, kTipProperty));
  if (tt && IsWindow(tt)) SendMessageA(tt, TTM_POP, 0, 0);
}

// Il palloncino non viene agganciato subito: un'area appesa al genitore mentre la
// finestra e' ancora dentro il proprio WM_CREATE non scatta (misurato sul
// pulsante TUTTI AVVIA spento: muto con l'aggancio in creazione, esce con
// l'aggancio a finestra finita). Quindi gli appunti si mettono in coda e si
// installano a finestra finita.
struct PendingTip { HWND tool; char* text; };
std::vector<PendingTip> g_pendingTips;

// Un controllo prende il mouse solo se e' acceso e risponde al colpo: una scritta
// STATIC spesso risponde HTTRANSPARENT e lascia passare il punto al genitore,
// come un controllo spento.  Misurato in tests/tipprobe.cpp: se la scritta
// prende il mouse il palloncino per hwnd esce, e l'area appesa al genitore non
// scatta mai; se invece lascia passare il punto succede il contrario.  Per questo
// la scelta si fa chiedendolo al controllo, non dalla sua classe.
bool TakesMouse(HWND tool)
{
  if (!IsWindowEnabled(tool)) return false;
  RECT rc;
  GetWindowRect(tool, &rc);
  POINT pt{(rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2};
  MapWindowPoints(nullptr, tool, &pt, 1);
  return SendMessageA(tool, WM_NCHITTEST, 0, MAKELPARAM(pt.x, pt.y)) != HTTRANSPARENT;
}

void InstallTip(HWND tool, char* text)
{
  // Due finestre diverse, a seconda di che cosa fanno: il possessore del palloncino
  // deve essere una finestra vera, non un figlio, mentre l'area della nota va appesa
  // a chi riceve il punto quando il controllo non lo prende -- che per un controllo
  // del pannello dockato e' il pannello, non la finestra.
  HWND holder = GetParent(tool);
  if (!holder) holder = tool;
  HWND frame = GetAncestor(tool, GA_ROOT);
  if (!frame) frame = holder;
  HWND tt = TipWindow(holder, frame);
  if (!tt) return;
  TOOLINFOA ti;
  std::memset(&ti, 0, sizeof(ti));
  ti.cbSize = sizeof(ti);
  ti.hwnd = holder;
  ti.uId = reinterpret_cast<UINT_PTR>(tool);
  ti.lpszText = text;
  if (TakesMouse(tool))
  {
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
  }
  else
  {
    // Il punto passa oltre il controllo e arriva sul genitore: il palloncino va
    // appeso all'area che il controllo occupa li' dentro.
    RECT rc;
    GetWindowRect(tool, &rc);
    MapWindowPoints(nullptr, holder, reinterpret_cast<POINT*>(&rc), 2);
    ti.rect = rc;
    ti.uFlags = TTF_SUBCLASS;
  }
  SendMessageA(tt, TTM_ADDTOOL, 0, reinterpret_cast<LPARAM>(&ti));
}

void AddTip(HWND tool, const char* text)
{
  if (!tool || !text || !*text) return;
  g_pendingTips.push_back(PendingTip{tool, TipText(text)});
}

// Installa tutto cio' che AddTip ha messo in coda. Va chiamata dopo che la
// finestra e' stata mostrata, e nel tick dell'interfaccia per i controlli creati
// piu' tardi, come le piste ricostruite.
void FlushTips()
{
  if (g_pendingTips.empty()) return;
  std::vector<PendingTip> pending;
  pending.swap(g_pendingTips);
  for (const PendingTip& t : pending)
    if (IsWindow(t.tool)) InstallTip(t.tool, t.text);
}


// Convenience helper to create one Win32 control, give it the suit's font, the
// role its colour comes from, and the subclass that keeps that colour while the
// control itself keeps doing its job.
HWND AddControl(HWND parent, const char* cls, const char* text, DWORD style,
                int x, int y, int w, int h, int id, bool visible = true,
                const char* tip = nullptr, int role = -1)
{
  HWND c = CreateWindowExA(0, cls, text,
                           WS_CHILD | (visible ? WS_VISIBLE : 0) | style,
                           x, y, w, h, parent,
                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                           g_hInst, nullptr);
  if (role < 0) role = RoleFor(cls, text, style);
  SetPropA(c, kRoleProperty, reinterpret_cast<HANDLE>(static_cast<INT_PTR>(role)));
  // On the reference what you read out of a box is written in the mono face, while
  // captions and buttons stay in the sans one.
  SendMessageA(c, WM_SETFONT,
               reinterpret_cast<WPARAM>(role == kRoleDisplay
                                            ? MonoFontOf(rn::kFont_monospaced.px)
                                            : UiFont()),
               TRUE);
  DressControl(c, cls);
  AddTip(c, tip);
  return c;
}

// Finds a combobox item by its associated numeric item-data value.
int FindComboItemByData(HWND h, long data)
{
  int n = static_cast<int>(SendMessageA(h, CB_GETCOUNT, 0, 0));
  for (int i = 0; i < n; ++i)
    if (static_cast<long>(SendMessageA(h, CB_GETITEMDATA, i, 0)) == data) return i;
  return CB_ERR;
}

// Selects combobox item by item-data, with fallback to first element.
void SelectComboItemByData(HWND h, long data)
{
  int i = FindComboItemByData(h, data);
  if (i == CB_ERR && SendMessageA(h, CB_GETCOUNT, 0, 0) > 0) i = 0;
  if (i != CB_ERR) SendMessageA(h, CB_SETCURSEL, i, 0);
}

// Returns currently selected combobox item-data, or fallback on no selection.
long SelectedComboData(HWND h, long fallback)
{
  int i = static_cast<int>(SendMessageA(h, CB_GETCURSEL, 0, 0));
  if (i == CB_ERR) return fallback;
  return static_cast<long>(SendMessageA(h, CB_GETITEMDATA, i, 0));
}

// Selects combobox item by visible text, with fallback to first entry.
void SelectComboItemByText(HWND h, const std::string& text)
{
  int n = static_cast<int>(SendMessageA(h, CB_GETCOUNT, 0, 0));
  for (int i = 0; i < n; ++i) {
    int len = static_cast<int>(SendMessageA(h, CB_GETLBTEXTLEN, i, 0));
    if (len < 0) continue;
    std::vector<char> buf(static_cast<size_t>(len) + 1, '\0');
    if (SendMessageA(h, CB_GETLBTEXT, i, reinterpret_cast<LPARAM>(buf.data())) == CB_ERR) continue;
    if (text == buf.data()) { SendMessageA(h, CB_SETCURSEL, i, 0); return; }
  }
  if (n > 0) SendMessageA(h, CB_SETCURSEL, 0, 0);
}

// Populates input/output channel combobox from current driver channels.
void FillChannelCombo(HWND h, bool input)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  long count = input ? g_drv.numIn : g_drv.numOut;
  for (long i = 0; i < count; ++i) {
    char name[kAsioNameLen] = "";
    ASIOChannelInfo ci{};
    ci.channel = i;
    ci.isInput = input ? ASIOTrue : ASIOFalse;
    if (ASIOGetChannelInfo(&ci) == ASE_OK) {
      std::memcpy(name, ci.name, kAsioNameLen - 1);
      name[kAsioNameLen - 1] = '\0';
    }
    char label[96];
    sprintf(label, "%s %ld  %s", input ? "In" : "Out", i + 1, name);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(i));
  }
  SelectComboItemByData(h, input ? g_drv.inChannel : g_drv.outChannel);
}

// Populates available sample-rate choices supported by the current driver.
void FillRateCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i < kNumRates; ++i) {
    if (g_drv.loaded && ASIOCanSampleRate(ToAsioRate(kRates[i])) != ASE_OK) continue;
    char label[64];
    sprintf(label, "%.0f Hz", kRates[i]);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(i));
  }
  int n = static_cast<int>(SendMessageA(h, CB_GETCOUNT, 0, 0));
  int sel = n > 0 ? 0 : CB_ERR;
  for (int i = 0; i < n; ++i) {
    int ri = static_cast<int>(SendMessageA(h, CB_GETITEMDATA, i, 0));
    if (kRates[ri] == g_drv.srWanted) { sel = i; break; }
  }
  if (sel != CB_ERR) {
    SendMessageA(h, CB_SETCURSEL, sel, 0);
    g_drv.srWanted = kRates[static_cast<int>(SendMessageA(h, CB_GETITEMDATA, sel, 0))];
  }
}

// Populates buffer-size choices derived from driver limits and granularity.
void FillBufferCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  std::vector<long> cands;
  cands.push_back(g_drv.bPref);
  long v = g_drv.bMin;
  while (static_cast<long>(cands.size()) < 12 && v > 0 && v <= g_drv.bMax) {
    if (std::find(cands.begin(), cands.end(), v) == cands.end()) cands.push_back(v);
    v = (g_drv.bGran > 0) ? v + g_drv.bGran : v * 2;
  }
  if (cands.size() < 14 &&
      std::find(cands.begin(), cands.end(), g_drv.bMax) == cands.end())
    cands.push_back(g_drv.bMax);

  for (long c : cands) {
    char label[64];
    sprintf(label, "%ld campioni", c);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(c));
  }
  SelectComboItemByData(h, g_drv.bufferSize ? g_drv.bufferSize : g_drv.bPref);
}

// Fills the indicator-refresh combo; the choice is independent of the driver.
void FillRefreshCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i < kNumMeterRefreshChoices; ++i) {
    char label[32];
    std::sprintf(label, "%d ms", kMeterRefreshChoices[i]);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(kMeterRefreshChoices[i]));
  }
  SelectComboItemByData(h, g_meterRefreshMs);
}

// The list of suits. The names are written here, in this program: they are not
// the names of the design the numbers were measured from.
void FillThemeCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i < kNumThemes; ++i) {
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0,
                               reinterpret_cast<LPARAM>(kThemes[i].name));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(i));
  }
  SelectComboItemByData(h, g_themeIndex);
}

// ------------------------------------------------------- the tempo text box
void RefreshTimingControls();
void UpdatePosition();
// The tempo is typed, not picked from a list: a box that takes digits and one
// dot with at most two decimals, and that stays empty while the session has no
// tempo yet. A combobox cannot say that - an empty combo looks broken and a
// filled one looks chosen - so the empty box *is* the undefined state.
constexpr int kTempoDigits = 2;        // decimals the format allows
constexpr int kTempoTextMax = 6;       // "250.00"

// True when the characters are ones the box may hold while he types: digits, at
// most one dot, at most two decimals. Empty is legal and means no tempo.
bool TempoShapeOk(const std::string& text)
{
  if (text.size() > kTempoTextMax) return false;
  size_t dot = std::string::npos;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (c == '.') {
      if (dot != std::string::npos) return false;
      dot = i;
    } else if (c < '0' || c > '9') {
      return false;
    }
  }
  return dot == std::string::npos || text.size() - dot - 1 <= static_cast<size_t>(kTempoDigits);
}

// True when the text is a whole tempo the engine can use.
bool TempoValueOf(const std::string& text, double& out)
{
  if (text.empty() || text == "." || !TempoShapeOk(text)) return false;
  if (text.back() == '.') return false;      // "120." is still being typed
  const double v = std::strtod(text.c_str(), nullptr);
  if (v < kTempoMin || v > kTempoMax) return false;
  out = RoundTempo(v);
  return true;
}

std::string EditWindowText(HWND h)
{
  if (!h) return std::string();
  char text[32] = {};
  GetWindowTextA(h, text, static_cast<int>(sizeof(text)));
  return std::string(text);
}

// Writes the tempo of the session into the box. The flag keeps our own text
// change from looking like something he typed.
void SyncTempoEdit(HWND edit, bool force)
{
  if (!edit || (!force && GetFocus() == edit)) return;
  const std::string want = TempoText();
  if (EditWindowText(edit) == want) return;
  g_timingUiSyncInProgress = true;
  SetWindowTextA(edit, want.c_str());
  g_timingUiSyncInProgress = false;
}

void SetTempoValue(double bpm);
void ApplyTimingFromMain(HWND h);

// What the box did to the session, handled one message after the keystroke: a
// complete number in range becomes the tempo, an emptied box is no tempo at all,
// and anything still half-typed waits for Enter or for the focus to leave.
void OnTempoEditChanged(HWND edit)
{
  if (!edit || g_timingUiSyncInProgress) return;
  const std::string text = EditWindowText(edit);
  double bpm = 0.0;
  if (TempoValueOf(text, bpm)) {
    ApplyTimingFromMain(g_main);
    // The panel follows the number right away, so the controls it unlocks light
    // up while he is still holding the caret in the box.
    RefreshTimingControls();
  } else if (text.empty() && TempoDefined()) {
    SetTempoValue(0.0);
    SaveTimingSettings();
    UpdateChannelStrips();
  }
}

// The box becomes the session tempo: a whole number in range is applied, an
// empty box puts the session back to no tempo at all, and anything half typed
// or out of range is refused by giving the box back what the session has.
void CommitTempoEdit(HWND edit)
{
  if (!edit) return;
  const std::string text = EditWindowText(edit);
  double bpm = 0.0;
  if (TempoValueOf(text, bpm)) {
    // Even the number the live typing already applied is run through here: it is
    // what re-reads the box into the panel and lights the controls it unlocks.
    SetTempoValue(bpm);
    char label[32];
    std::snprintf(label, sizeof(label), "%.2f", bpm);
    if (EditWindowText(edit) != label) {
      g_timingUiSyncInProgress = true;
      SetWindowTextA(edit, label);
      g_timingUiSyncInProgress = false;
    }
    return;
  }
  if (text.empty()) {
    if (TempoDefined()) SetTempoValue(0.0);
    return;
  }
  SyncTempoEdit(edit, true);
}

// One place for every way the tempo changes: tap, typed number, first loop. The
// grid is rebuilt from it and the panel says which controls it now unlocks.
void SetTempoValue(double bpm)
{
  g_tempo.store(RoundTempo(bpm), std::memory_order_relaxed);
  g_tempoOutOfRange.store(0, std::memory_order_relaxed);
  RecomputeSessionGrid();
  RefreshTimingControls();
  UpdateLoopInfo();
  UpdateStatus();
  if (g_main) UpdatePosition();
}

// The keys the box accepts. Everything that is not a digit, the one dot it
// still needs, or an editing key never reaches the text, so the box can only
// ever hold something the parser understands.
//
// This proc only ever reads the box. Writing to it from here - the normalized
// number, the tempo of a tap - happens in the main window's own message handling
// after the character has been dealt with: an edit that is still inside its
// WM_CHAR processing does not take a SetWindowText kindly, and the text comes
// out mangled.
WNDPROC g_tempoEditPrev = nullptr;

LRESULT CALLBACK TempoEditProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  if (m == WM_CHAR && w >= 32) {
    // Everything below 32 is an editing or clipboard key and goes through
    // untouched; what is left has to keep the text a number.
    const char c = static_cast<char>(w);
    std::string text = EditWindowText(h);
    int sel = 0, end = 0;
    SendMessageA(h, EM_GETSEL, reinterpret_cast<WPARAM>(&sel),
                 reinterpret_cast<LPARAM>(&end));
    if (sel >= 0 && end >= sel && end <= static_cast<int>(text.size()))
      text.erase(static_cast<size_t>(sel), static_cast<size_t>(end - sel));
    if (c >= '0' && c <= '9') text.insert(static_cast<size_t>(sel), 1, c);
    else if (c == '.' && text.find('.') == std::string::npos)
      text.insert(static_cast<size_t>(sel), 1, '.');
    else return 0;
    if (!TempoShapeOk(text)) return 0;
  } else if (m == WM_KEYDOWN && w == VK_RETURN) {
    PostMessageA(g_main, kMsgTempoCommit, reinterpret_cast<WPARAM>(h), 0);
    return 0;
  } else if (m == WM_PASTE) {
    // Pasted text goes through the same format check as a typed character.
    std::string clip;
    if (OpenClipboard(h)) {
      HANDLE data = GetClipboardData(CF_TEXT);
      if (data) {
        const char* p = static_cast<const char*>(GlobalLock(data));
        if (p) { clip = p; GlobalUnlock(data); }
      }
      CloseClipboard();
      size_t end = clip.find_first_of(" \r\n\t,");
      if (end != std::string::npos) clip.erase(end);
      if (!TempoShapeOk(clip)) return 0;
    }
  }
  return CallWindowProcA(g_tempoEditPrev, h, m, w, l);
}

void FillBeatCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i < kNumBeats; ++i) {
    char label[16];
    std::sprintf(label, "%d/%d", kBeats[i][0], kBeats[i][1]);
    SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
  }
  int sel = 0;
  const int num = g_beatNum.load(std::memory_order_relaxed);
  const int den = g_beatDen.load(std::memory_order_relaxed);
  for (int i = 0; i < kNumBeats; ++i)
    if (kBeats[i][0] == num && kBeats[i][1] == den) sel = i;
  SendMessageA(h, CB_SETCURSEL, sel, 0);
}

// One entry per measure count: 0 means AUTO, the session follows the first take.
void FillMeasureChoices(HWND h, int selected, bool withFree)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("AUTO"));
  SendMessageA(h, CB_SETITEMDATA, idx, 0);
  if (withFree) {
    idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("FREE"));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(kMeasureFree));
  }
  for (int m = 1; m <= kMaxGridMeasures; ++m) {
    char label[16];
    std::sprintf(label, "%d", m);
    idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(m));
  }
  SelectComboItemByData(h, selected);
}

void FillLoopLengthCombo(HWND h)
{
  FillMeasureChoices(h, g_loopLenPref, false);
}

// The measure setting of one channel: AUTO follows the session, FREE records
// without a grid, a number closes the take by itself.
void FillChannelMeasureCombo(HWND h, int idx)
{
  const int m = g_mixer.ch[idx].measure.load(std::memory_order_relaxed);
  FillMeasureChoices(h, m == kMeasureAuto ? 0 : m, true);
}

void FillQuantizeCombo(HWND h)
{
  static const char* kLabels[3] = { "REC END", "MISURA", "BATTUTA" };
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i < 3; ++i) {
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(kLabels[i]));
    SendMessageA(h, CB_SETITEMDATA, idx, static_cast<LPARAM>(i));
  }
  SelectComboItemByData(h, g_quantize.load(std::memory_order_relaxed));
}

// Play:Fade Time, the length of the fade a Start Mode "FADE" (or the group
// fade-out) takes, in whole measures.
void FillFadeTimeCombo(HWND h)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  for (int i = 0; i < kNumFadeMeasures; ++i) {
    char text[16];
    std::snprintf(text, sizeof(text), i == 0 ? "%d misura" : "%d misure", kFadeMeasures[i]);
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
    SendMessageA(h, CB_SETITEMDATA, idx, kFadeMeasures[i]);
  }
  SelectComboItemByData(h, g_fadeMeasures.load(std::memory_order_relaxed));
}

// Track:StartMode and Track:StopMode of the channel picked in the panel. The
// unit abbreviates these in its display; here the words are written out.
void FillStartModeCombo(HWND h)
{
  if (!h) return;
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  LRESULT i = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("IMMEDIATA"));
  SendMessageA(h, CB_SETITEMDATA, i, kStartImmediate);
  i = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("FADE IN"));
  SendMessageA(h, CB_SETITEMDATA, i, kStartFadeIn);
  SelectComboItemByData(h, g_mixer.ch[g_trackTab].startMode.load(std::memory_order_relaxed));
}

void FillStopModeCombo(HWND h)
{
  if (!h) return;
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  LRESULT i = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("IMMEDIATO"));
  SendMessageA(h, CB_SETITEMDATA, i, kStopImmediate);
  i = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("FADE OUT"));
  SendMessageA(h, CB_SETITEMDATA, i, kStopFadeOut);
  i = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("FINE LOOP"));
  SendMessageA(h, CB_SETITEMDATA, i, kStopLoopEnd);
  SelectComboItemByData(h, g_mixer.ch[g_trackTab].stopMode.load(std::memory_order_relaxed));
}

// Rec:Rec Action, the order the round track button walks through after REC.
void FillRecActionCombo(HWND h)
{
  if (!h) return;
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  LRESULT i = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("REC > OVERDUB"));
  SendMessageA(h, CB_SETITEMDATA, i, kRecActionOverdub);
  i = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("REC > PLAY"));
  SendMessageA(h, CB_SETITEMDATA, i, kRecActionPlay);
  SelectComboItemByData(h, g_recAction.load(std::memory_order_relaxed));
}

void FillCountInCombo(HWND h, int value)
{
  SendMessageA(h, CB_RESETCONTENT, 0, 0);
  LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("OFF"));
  SendMessageA(h, CB_SETITEMDATA, idx, 0);
  idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>("1 MISURA"));
  SendMessageA(h, CB_SETITEMDATA, idx, 1);
  SelectComboItemByData(h, value);
}

// --------------------------------------------------------------- the dock band
// Pinned to the bottom edge of the client, under both columns: the window's top edge
// and everything the hands already know the position of stay where they are.
void PlaceDock()
{
  if (!g_dock || !g_main) return;
  RECT c{};
  GetClientRect(g_main, &c);
  // Chiuso, il pannello resta della sua misura e si nasconde da solo: appeso a un
  // figlio alto zero il palloncino di una chiave spenta non esce mai, perche' l'area
  // registrata finisce fuori dal client del possessore.  Aperto, la banda e' quella.
  const int band = g_dockHeight;
  RECT now{};
  GetWindowRect(g_dock, &now);
  POINT org{0, 0};
  ClientToScreen(g_main, &org);
  const int w = c.right - 2 * kDockLeft;
  const int top = org.y + c.bottom - band;
  // The band hangs off the bottom edge, so every height the window takes moves it.
  // Asking first keeps a resize that changed nothing from repainting the panel.
  if (now.left == org.x + kDockLeft && now.top == top && (now.right - now.left) == w &&
      (now.bottom - now.top) == band)
    return;
  MoveWindow(g_dock, kDockLeft, c.bottom - band, w, band, TRUE);
}

// One control of the dock. The keys live here rather than on the session panel, so
// asking the main window for them would find nothing.
HWND DockCtl(int id) { return g_dock ? GetDlgItem(g_dock, id) : nullptr; }

void CreateDock(HWND owner)
{
  g_dock = CreateWindowExA(0, kDockClass, "", WS_CHILD | WS_CLIPCHILDREN, 0, 0, 0, 0,
                           owner, nullptr, g_hInst, nullptr);
  if (!g_dock) return;
  // The same panel the timing block wears, so the keys inside it find the raised
  // surface they are cut for and the band is named like every other panel.
  AddControl(g_dock, "BUTTON", "Sequencer", BS_GROUPBOX, 0, kDockSplitter, 10, 10,
             IDC_ST_DOCK_FRAME);
  AddControl(g_dock, "BUTTON", "Registra", BS_AUTOCHECKBOX | BS_PUSHLIKE | WS_TABSTOP,
             0, 0, 0, 0, IDC_BTN_SEQ_ARM, true,
             "Da' luce al registro: da adesso ogni pista che entra in presa, si mette a "
             "suonare, si sovraincide, si ferma o va in muto viene scritta col suo frame. "
             "Ripremuto, il registro si congela come e'.");
  AddControl(g_dock, "BUTTON", "Riproduci", BS_AUTOCHECKBOX | BS_PUSHLIKE | WS_TABSTOP,
             0, 0, 0, 0, IDC_BTN_SEQ_PLAY, true,
             "Suona il registro: mette prima il mixer in silenzio, poi rifà i gesti sul "
             "confine del giro, uno dopo l'altro, e ritorna dal capo quando il giro del "
             "registro finisce. Una presa registrata diventa la pista che rientra e suona, "
             "non una ripresa nuova.");
  AddControl(g_dock, kReadoutClass, "vuoto", SS_LEFT, 0, 0, 0, 0, IDC_ST_SEQ, true,
             "Quanti gesti sono nel registro e su quanti giri sta. Il conteggio riparte "
             "quando lo armi di nuovo.");
  PlaceDock();
}

// The key in the panel says what the band does, and the band says it back: the splitter
// can shut the dock without touching the key, so neither of them trusts the other.
void UpdateDockKey()
{
  HWND key = GetDlgItem(g_main, IDC_BTN_SEQ_DOCK);
  if (!key) return;
  const int want = g_dockOpen ? BST_CHECKED : BST_UNCHECKED;
  if (SendMessageA(key, BM_GETCHECK, 0, 0) != want) SendMessageA(key, BM_SETCHECK, want, 0);
}

void SetDockOpen(bool open)
{
  if (!g_dock || open == g_dockOpen) return;
  RECT wr{};
  GetWindowRect(g_main, &wr);
  RECT cl{};
  GetClientRect(g_main, &cl);
  const int bandNow = DockBand();
  g_dockOpen = open;   // DockBand() reads the state from here on
  PlaceDock();
  // Open, the window grows by exactly what the band needs beyond the height the two
  // columns already take, so the strips keep the pitch they had. Shut, the band goes
  // back and nothing else moves. Maximized, the screen owns the edges: the band simply
  // comes out of the height there is.
  int want = static_cast<int>(cl.bottom);
  if (open) want = std::max(want, kStripAreaMin + g_dockHeight);
  else if (!IsZoomed(g_main)) want = std::max(want - bandNow, kStripAreaMin);
  const int delta = IsZoomed(g_main) ? 0 : want - static_cast<int>(cl.bottom);
  if (delta)
    SetWindowPos(g_main, nullptr, 0, 0, wr.right - wr.left, (wr.bottom - wr.top) + delta,
                 SWP_NOMOVE | SWP_NOZORDER);
  ShowWindow(g_dock, open ? SW_SHOWNOACTIVATE : SW_HIDE);
  // Read back the height the window really ended up with: the minimum the two columns
  // ask for, or the screen, can both refuse what was asked, and then the band has to
  // take the room there is instead of the room there was meant to be.
  RECT cl2{};
  GetClientRect(g_main, &cl2);
  ApplyWindowHeight(static_cast<int>(cl2.bottom));
  UpdateDockKey();
  RefreshSequencerRow();
}

// ---------------------------------------------------------- timing panel
// The groove belongs to the looper, not to the audio driver, so it lives on
// the main window: one panel between the status line and the mixer.
void CreateTimingPanel(HWND h)
{
  AddControl(h, "BUTTON", "Tempo sessione", BS_GROUPBOX,
             8, kTimingTop, kLeftWidth - 16, kTimingHeight, 0);

  // Every row is caption + gap + control, and the blocks are separated by a gap
  // that belongs to neither of them, so nothing a caption says lands on a button.
  const int ctlH = 24;
  const int labelA = kTimingTop + 20, ctlA = labelA + kTextRow + 4;
  const int labelB = ctlA + ctlH + 8, ctlB = labelB + kTextRow + 4;
  const int labelC = ctlB + ctlH + 8;
  const int ctlC1 = labelC + kTextRow + 4, numC1 = ctlC1 + ctlH + 2;
  const int ctlC2 = numC1 + kTextRow + 6, numC2 = ctlC2 + ctlH + 2;
  // The fade combo and the metronome key live on the caption row of the group
  // grid, so the checkbox row starts under their real height, not under the text.
  const int labelD = numC2 + kTextRow + 8, ctlD = labelD + kTextRow + 10;
  const int labelE = ctlD + 20 + 8, ctlE = labelE + kTextRow + 4;
  const int labelF = ctlE + 22 + 8, ctlF = labelF + kTextRow + 4;
  const int ctlG = ctlF + ctlH + 8;
  const int col1 = kTimingLeft, col2 = 178, col3 = 282;

  AddControl(h, "STATIC", "Tempo (BPM):", SS_LEFT, col1, labelA, 110, kTextRow, 0,
             true, "Tempo della sessione. Puoi scriverlo a mano, batterlo con TAP, "
                   "o farlo nascere dal primo giro registrato.");
  // The box is empty at the start because the session has no tempo yet; TAP,
  // a typed number or the first loop fill it.
  HWND tempo = AddControl(h, "EDIT", "", ES_AUTOHSCROLL | WS_TABSTOP | WS_GROUP,
                          col1, ctlA, 96, 24, IDC_EDIT_TEMPO);
  // The tempo is a number, and the kit writes numbers in the monospaced face so
  // the digits do not jump sideways while they are typed.
  SendMessageA(tempo, WM_SETFONT, reinterpret_cast<WPARAM>(MonoFontOf(rn::kFont_monospaced.px)),
               TRUE);
  g_tempoEditPrev = reinterpret_cast<WNDPROC>(
      SetWindowLongPtrA(tempo, GWLP_WNDPROC,
                        reinterpret_cast<LONG_PTR>(TempoEditProc)));
  // Il subclassing qui sopra sostituisce la window proc del controllo, e un
  // gancio messo prima cadrebbe con essa: il palloncino di questo EDIT arriva
  // per ultimo perche' FlushTips installa la coda a finestra gia' creata.
  AddTip(tempo, "BPM: cifre, un punto, due decimali. Cancellarla rimette "
                "la sessione senza tempo.");
  SendMessageA(tempo, EM_SETCUEBANNER, TRUE,
               reinterpret_cast<LPARAM>("senza tempo"));
  AddControl(h, "BUTTON", "TAP", BS_PUSHBUTTON | WS_TABSTOP,
             col1 + 102, ctlA - 1, 48, 26, IDC_BTN_TAP,
             true, "Batti il tempo qui, o sulla barra Spazi: la media degli ultimi "
                   "colpi decide i BPM.");
  AddControl(h, "STATIC", "Beat:", SS_LEFT, col2, labelA, 88, kTextRow, 0,
            true, "Battute per misura e nota che porta il battito (la voce Beat "
                  "dell'RC-505). Non si cambia con un loop gia registrato.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
             col2, ctlA, 88, 240, IDC_CMB_BEAT,
             true, "Battute per misura e nota che porta il battito (la voce Beat "
                   "dell'RC-505). Non si cambia con un loop gia registrato.");
  AddControl(h, "STATIC", "Misure del loop:", SS_LEFT, col3, labelA, 122, kTextRow, 0,
            true, "Durata del giro di tutta la sessione: AUTO la prende dal primo "
                  "take chiuso, le cifre la impongono.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
             col3, ctlA, 96, 240, IDC_CMB_LOOPLEN,
             true, "Durata del giro di tutta la sessione: AUTO la prende dal primo "
                   "take chiuso, le cifre la impongono.");

  AddControl(h, "STATIC", "Quantize:", SS_LEFT, col1, labelB, 96, kTextRow, 0,
             true, "Su quale confine cadono i comandi: con BATTUTA o MISURA il via "
                   "aspetta il bordo, con REC END risponde sulla pressione.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
             col1, ctlB, 96, 200, IDC_CMB_QUANTIZE,
             true, "Su quale confine cadono i comandi: con BATTUTA o MISURA il via "
                   "aspetta il bordo, con REC END risponde sulla pressione.");
  AddControl(h, "STATIC", "Count-in REC:", SS_LEFT, col2, labelB, 96, kTextRow, 0,
             true, "Quante misure di conteggio sente l'uscita prima che la "
                   "registrazione parta.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
             col2, ctlB, 88, 200, IDC_CMB_CIN_REC,
             true, "Quante misure di conteggio sente l'uscita prima che la "
                   "registrazione parta.");
  AddControl(h, "STATIC", "Count-in PLAY:", SS_LEFT, col3, labelB, 102, kTextRow, 0,
             true, "Quante misure di conteggio sente l'uscita prima che una pista "
                   "vuota vada in play.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
             col3, ctlB, 96, 200, IDC_CMB_CIN_PLAY,
             true, "Quante misure di conteggio sente l'uscita prima che una pista "
                   "vuota vada in play.");

  AddControl(h, "STATIC", "Misure per canale (AUTO/FREE/1-32, con Loop sync):",
             SS_LEFT, col1, labelC, 356, kTextRow, 0,
             true, "Quante misure occupa il giro di ogni pista. Vale solo con "
                   "Loop sync acceso; una pista senza sincronia tiene la durata "
                   "della sua frase.");
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    const int x = col1 + (i % 4) * kTimingPitch;
    const int ctl = (i < 4) ? ctlC1 : ctlC2;
    const int numY = (i < 4) ? numC1 : numC2;
    char tip[256];
    std::snprintf(tip, sizeof(tip), "Pista %d: misura del suo giro dentro la sessione. AUTO segue "
                      "il loop, FREE ha la durata registrata.", i + 1);
    AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP,
               x, ctl, kTimingSlotWidth, 200, IDC_CMB_MEASURE_BASE + i, true, tip);
    char num[8];
    std::sprintf(num, "%d", i + 1);
    AddControl(h, "STATIC", num, SS_CENTER, x, numY, kTimingSlotWidth, kTextRow,
               IDC_ST_MEASURE_BASE + i, true, tip);
  }

  // Play:All Start for every channel: the number says which channel the box
  // belongs to, exactly like the o/x grid of the unit.
  AddControl(h, "STATIC", "Avvio di gruppo:", SS_LEFT, col1, labelD, 138, kTextRow, 0,
             true, "Quali piste entrano quando premi TUTTI AVVIA/STOP.");
  AddControl(h, "STATIC", "Fade:", SS_LEFT, 162, labelD, 44, kTextRow, 0,
             true, "Durata della dissolvenza, in misure: e' la stessa per la "
                   "partenza e per l'arresto di ogni pista.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP,
             210, labelD - 3, 66, 200, IDC_CMB_FADE,
             true, "Durata della dissolvenza, in misure: e' la stessa per la "
                   "partenza e per l'arresto di ogni pista.");
  // The metronome is a latching key, not a checkbox: one press starts the
  // click and the button stays down, the next press lets it up. BS_AUTOCHECKBOX
  // with BS_PUSHLIKE is what the channel selector already uses for the same
  // feel; the click itself is rendered by the audio callback.
  AddControl(h, "BUTTON", "Metronomo", BS_AUTOCHECKBOX | BS_PUSHLIKE | WS_TABSTOP,
             284, labelD - 3, 124, 26, IDC_BTN_METRONOME,
             true, "Click a due toni sulla griglia della sessione: TI sul primo "
                   "battere di ogni misura, TA piu' grave sugli altri. Un colpo "
                   "l'accende, il prossimo lo spegne.");
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    const int x = col1 + i * kGroupPitch;
    char text[8];
    std::sprintf(text, "%d", i + 1);
    char tip[256];
    std::snprintf(tip, sizeof(tip), "Pista %d: entra anche lei con TUTTI AVVIA.", i + 1);
    AddControl(h, "BUTTON", text, BS_AUTOCHECKBOX | WS_TABSTOP,
               x, ctlD, kGroupWidth, 20, IDC_CHK_ALL_BASE + i, true, tip);
  }

  // The Track settings of one channel at a time. On the unit these live in the
  // display pages, where they are barely readable; here the row of numbers
  // picks the channel and the settings below are ordinary labelled controls.
  AddControl(h, "STATIC", "Parametri del canale:", SS_LEFT, col1, labelE, 200, kTextRow, 0,
             true, "La riga di numeri qui sotto sceglie quale pista modificano i "
                   "comandi di questo blocco.");
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    const int x = col1 + i * kGroupPitch;
    char text[8];
    std::sprintf(text, "%d", i + 1);
    char tip[256];
    std::snprintf(tip, sizeof(tip), "Mostra i parametri della pista %d.", i + 1);
    // BS_AUTOCHECKBOX, not BS_AUTORADIOBUTTON: the radio class walks its
    // WS_GROUP siblings inside USER32, and this window mixes panel and strip
    // controls in one z-order, so the walk never ends and the UI thread stops
    // answering. RefreshTimingControls already keeps exactly one pressed.
    AddControl(h, "BUTTON", text, BS_AUTOCHECKBOX | BS_PUSHLIKE | WS_TABSTOP,
               x, ctlE, kGroupWidth, 22, IDC_TAB_CH_BASE + i, true, tip);
  }
  AddControl(h, "STATIC", "Partenza:", SS_LEFT, col1, labelF, 92, kTextRow, 0,
             true, "Come entra la pista scelta: SUBITO, o in dissolvenza con FADE IN.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP,
             col1, ctlF, 92, 160, IDC_CMB_STARTMODE,
             true, "Come entra la pista scelta: SUBITO, o in dissolvenza con FADE IN.");
  AddControl(h, "STATIC", "Arresto:", SS_LEFT, 118, labelF, 112, kTextRow, 0,
             true, "Come si ferma: di colpo, in dissolvenza, o finita la passata "
                   "in corso. Un secondo colpo sul pulsante la ferma subito.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP,
             118, ctlF, 112, 200, IDC_CMB_STOPMODE,
             true, "Come si ferma: di colpo, in dissolvenza, o finita la passata "
                   "in corso. Un secondo colpo sul pulsante la ferma subito.");
  // Rec:Rec Action, the order the round button of every track walks through.
  AddControl(h, "STATIC", "Azione Rec:", SS_LEFT, 236, labelF, 160, kTextRow, 0,
             true, "Che ordine seguono le pressioni del pulsante rotondo di una "
                   "pista (Rec:Rec Action dell'unita), e se una presa che arriva al "
                   "confine del giro ripassa in overdub o si ferma a riprodurre.");
  AddControl(h, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP,
             236, ctlF, 160, 160, IDC_CMB_RECACTION,
             true, "Che ordine seguono le pressioni del pulsante rotondo di una "
                   "pista (Rec:Rec Action dell'unita), e se una presa che arriva al "
                   "confine del giro ripassa in overdub o si ferma a riprodurre.");
  AddControl(h, "BUTTON", "Loop sync", BS_AUTOCHECKBOX | WS_TABSTOP,
             col1, ctlG, 86, 20, IDC_CHK_LOOPSYNC,
             true, "La pista segue la durata del giro della sessione: presa a meta' "
                   "misura, il suo buffer inizia comunque dal capo del loop.");
  AddControl(h, "BUTTON", "Reverse", BS_AUTOCHECKBOX | WS_TABSTOP,
             112, ctlG, 74, 20, IDC_CHK_REVERSE,
             true, "Il loop della pista si legge dall'ultimo campione al primo "
                   "(Track:Reverse).");
  AddControl(h, "BUTTON", "One shot", BS_AUTOCHECKBOX | WS_TABSTOP,
             194, ctlG, 84, 20, IDC_CHK_ONESHOT,
             true, "La frase suona una volta sola e si ferma alla fine, invece di "
                   "andare a loop (Track:One-Shot).");

  // ------------------------------------------------------------- il sequencer
  // The keys of the register live in the dock under both columns; what stays here is
  // the hand that opens it, on the row the panel has always ended with.
  const int seqLabel = ctlG + 20 + 8, seqCtl = seqLabel + kTextRow + 4;
  AddControl(h, "STATIC", "Sequencer", SS_LEFT, kTimingLeft, seqLabel, 160, kTextRow, 0,
             true, "Registra gli stati che dai alle piste, non il suono: la ripetizione "
                   "li rimette nell'ordine in cui li hai fatti, sugli stessi frame del "
                   "giro. L'audio resta quello che hai gia' preso.");
  AddControl(h, "BUTTON", "Pannello", BS_AUTOCHECKBOX | BS_PUSHLIKE | WS_TABSTOP,
             kTimingLeft, seqCtl, 110, 26, IDC_BTN_SEQ_DOCK,
             true, "Apre e chiude il pannello del sequencer sotto la finestra: li' stanno "
                   "le due chiavi del registro e la lista dei gesti. La finestra cresce di "
                   "quanto il pannello prende, le piste restano come sono.");
}

// WS_CLIPCHILDREN keeps the parent from wiping the controls, but hiding a slot
// leaves its old pixels on screen, so the freed rectangle is repainted here.
void InvalidateFreed(HWND w)
{
  if (!w || !g_main) return;
  RECT rc;
  GetWindowRect(w, &rc);
  MapWindowPoints(nullptr, g_main, reinterpret_cast<POINT*>(&rc), 2);
  InvalidateRect(g_main, &rc, TRUE);
}

// What the sequencer row says. The engine owns the state, so the keys are read
// back from it rather than trusted from the click that asked for a change.
void RefreshSequencerRow()
{
  if (!g_main) return;
  const int state = g_seqState.load(std::memory_order_relaxed);
  const unsigned n = g_seqCount.load(std::memory_order_relaxed);
  const int armed = state == kSeqRecording ? BST_CHECKED : BST_UNCHECKED;
  const int play = state == kSeqPlaying ? BST_CHECKED : BST_UNCHECKED;
  HWND armBtn = DockCtl(IDC_BTN_SEQ_ARM);
  HWND playBtn = DockCtl(IDC_BTN_SEQ_PLAY);
  // A tick repaints the keys only when the engine moved, so the row can ride the
  // timer without flickering for nothing.
  if (armBtn && SendMessageA(armBtn, BM_GETCHECK, 0, 0) != armed)
    SendMessageA(armBtn, BM_SETCHECK, armed, 0);
  if (playBtn && SendMessageA(playBtn, BM_GETCHECK, 0, 0) != play)
    SendMessageA(playBtn, BM_SETCHECK, play, 0);
  // An empty log has nothing to replay: the key stays out of reach until there is
  // one, instead of silencing the mixer for nothing.
  const BOOL canPlay = n > 0 ? TRUE : FALSE;
  if (playBtn && IsWindowEnabled(playBtn) != canPlay) EnableWindow(playBtn, canPlay);

  unsigned long long giro = g_seqLoop.load(std::memory_order_relaxed);
  if (!giro) giro = g_loopFrames.load(std::memory_order_relaxed);
  const unsigned long long period = SeqPeriodFrames();
  const unsigned long long giri = giro ? period / giro : 1;
  char text[96];
  if (state == kSeqRecording)
    std::snprintf(text, sizeof(text), "registro acceso: %u gesti", n);
  else if (state == kSeqPlaying)
    std::snprintf(text, sizeof(text), "in riproduzione: %u gesti", n);
  else if (n)
    std::snprintf(text, sizeof(text), "%u gesti su %llu %s", n, giri,
                  giri == 1 ? "giro" : "giri");
  else
    std::snprintf(text, sizeof(text), "vuoto");
  HWND st = DockCtl(IDC_ST_SEQ);
  if (!st) return;
  char current[96] = {};
  GetWindowTextA(st, current, sizeof(current));
  if (std::strcmp(current, text) != 0) SetWindowTextA(st, text);
}

// Re-syncs the panel with the stored settings. The flag keeps our own
// CB_SETCURSEL from looking like a user choice in MainProc.
void RefreshTimingControls()
{
  if (!g_main) return;
  g_timingUiSyncInProgress = true;
  const BOOL hasTempo = TempoDefined() ? TRUE : FALSE;
  SyncTempoEdit(GetDlgItem(g_main, IDC_EDIT_TEMPO), false);
  FillBeatCombo(GetDlgItem(g_main, IDC_CMB_BEAT));
  FillLoopLengthCombo(GetDlgItem(g_main, IDC_CMB_LOOPLEN));
  FillQuantizeCombo(GetDlgItem(g_main, IDC_CMB_QUANTIZE));
  FillCountInCombo(GetDlgItem(g_main, IDC_CMB_CIN_REC),
                   g_countInRec.load(std::memory_order_relaxed));
  FillCountInCombo(GetDlgItem(g_main, IDC_CMB_CIN_PLAY),
                   g_countInPlay.load(std::memory_order_relaxed));

  // Strips can be added later, so the measure grid follows the channel count.
  const int channels = g_mixer.count.load(std::memory_order_acquire);
  FillFadeTimeCombo(GetDlgItem(g_main, IDC_CMB_FADE));
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    HWND cmb = GetDlgItem(g_main, IDC_CMB_MEASURE_BASE + i);
    if (!cmb) continue;
    HWND num = GetDlgItem(g_main, IDC_ST_MEASURE_BASE + i);
    HWND chk = GetDlgItem(g_main, IDC_CHK_ALL_BASE + i);
    HWND tab = GetDlgItem(g_main, IDC_TAB_CH_BASE + i);
    const int show = (i < channels) ? SW_SHOW : SW_HIDE;
    ShowWindow(cmb, show);
    if (num) ShowWindow(num, show);
    if (chk) ShowWindow(chk, show);
    if (tab) ShowWindow(tab, show);
    if (i >= channels) {
      InvalidateFreed(cmb);
      InvalidateFreed(num);
      InvalidateFreed(chk);
      InvalidateFreed(tab);
    }
    if (i >= channels) continue;
    FillChannelMeasureCombo(cmb, i);
    // Track:Measure only exists while that track is synced to the loop length,
    // so the cell of an unsynced track is greyed out rather than misleading. A
    // measure of its own also needs a tempo to be worth anything.
    EnableWindow(cmb, hasTempo && g_mixer.ch[i].loopSync.load(std::memory_order_relaxed)
                          ? TRUE : FALSE);
    // "All Start" of the track, and which track the block below edits.
    SendMessageA(chk, BM_SETCHECK,
                 g_mixer.ch[i].allStart.load(std::memory_order_relaxed)
                     ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageA(tab, BM_SETCHECK, i == g_trackTab ? BST_CHECKED : BST_UNCHECKED, 0);
  }
  if (g_trackTab >= channels) g_trackTab = channels > 0 ? channels - 1 : 0;
  MixerChannel& sel = g_mixer.ch[g_trackTab];
  FillStartModeCombo(GetDlgItem(g_main, IDC_CMB_STARTMODE));
  FillStopModeCombo(GetDlgItem(g_main, IDC_CMB_STOPMODE));
  FillRecActionCombo(GetDlgItem(g_main, IDC_CMB_RECACTION));
  SendMessageA(GetDlgItem(g_main, IDC_CHK_LOOPSYNC), BM_SETCHECK,
               sel.loopSync.load(std::memory_order_relaxed) ? BST_CHECKED
                                                            : BST_UNCHECKED, 0);
  SendMessageA(GetDlgItem(g_main, IDC_CHK_REVERSE), BM_SETCHECK,
               sel.reverse.load(std::memory_order_relaxed) ? BST_CHECKED
                                                           : BST_UNCHECKED, 0);
  SendMessageA(GetDlgItem(g_main, IDC_CHK_ONESHOT), BM_SETCHECK,
               sel.oneShot.load(std::memory_order_relaxed) ? BST_CHECKED
                                                           : BST_UNCHECKED, 0);
  SendMessageA(GetDlgItem(g_main, IDC_BTN_METRONOME), BM_SETCHECK,
               g_metronome.load(std::memory_order_relaxed) ? BST_CHECKED
                                                           : BST_UNCHECKED, 0);
  EnableWindow(GetDlgItem(g_main, IDC_CMB_STARTMODE), channels > 0);
  EnableWindow(GetDlgItem(g_main, IDC_CMB_STOPMODE), channels > 0);
  EnableWindow(GetDlgItem(g_main, IDC_CHK_LOOPSYNC), channels > 0);
  EnableWindow(GetDlgItem(g_main, IDC_CHK_REVERSE), channels > 0);
  EnableWindow(GetDlgItem(g_main, IDC_CHK_ONESHOT), channels > 0);

  // Nothing in that list counts anything, so it stays open with no tempo. These
  // ones do: quantize, count-in, the measure lengths, the fade, the click and the
  // group start all speak in bars, and a bar needs a BPM. They come back the
  // moment the tempo is tapped, typed, or read off the first loop.
  EnableWindow(GetDlgItem(g_main, IDC_CMB_QUANTIZE), hasTempo);
  EnableWindow(GetDlgItem(g_main, IDC_CMB_CIN_REC), hasTempo);
  EnableWindow(GetDlgItem(g_main, IDC_CMB_CIN_PLAY), hasTempo);
  EnableWindow(GetDlgItem(g_main, IDC_CMB_LOOPLEN), hasTempo);
  EnableWindow(GetDlgItem(g_main, IDC_CMB_FADE), hasTempo);
  EnableWindow(GetDlgItem(g_main, IDC_BTN_METRONOME), hasTempo);
  EnableWindow(GetDlgItem(g_main, IDC_BTN_ALL),
               g_drv.started && hasTempo ? TRUE : FALSE);
  RefreshSequencerRow();
  g_timingUiSyncInProgress = false;
}

// TAP TEMPO: the RC-505 takes the average of the recent taps. The last eight
// intervals are kept, so a change of groove is picked up quickly.
unsigned long long g_tapTimes[8] = {};
int g_tapCount = 0;
int g_tapIndex = 0;

double TapTempo()
{
  const unsigned long long now = GetTickCount64();
  if (g_tapCount > 0) {
    const unsigned long long last = g_tapTimes[(g_tapIndex + 7) % 8];
    // A tap after a long pause starts the sequence again: the pause is not a
    // tempo, and the player is choosing the beat, not measuring silence.
    if (now > last + 2500) g_tapCount = 0;
  }
  g_tapTimes[g_tapIndex] = now;
  g_tapIndex = (g_tapIndex + 1) % 8;
  if (g_tapCount < 8) ++g_tapCount;
  if (g_tapCount < 2) return 0.0;

  const int oldest = (g_tapIndex - g_tapCount + 8) % 8;
  const double span = static_cast<double>(now - g_tapTimes[oldest]);
  if (span <= 0.0) return 0.0;
  const double bpm = 60000.0 * (g_tapCount - 1) / span;
  if (bpm < kTempoMin || bpm > kTempoMax) return 0.0;
  return RoundTempo(bpm);
}

// Refreshes the driver list combobox and auto-loads the first driver if needed.
void FillDriverCombo(HWND h)
{
  g_optionsUiSyncInProgress = true;
  std::vector<std::string> names = EnumDrivers();
  SendMessageA(h, CB_RESETCONTENT, 0, 0);

  for (const std::string& n : names)
  {
    LRESULT idx = SendMessageA(h, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(n.c_str()));
    SendMessageA(h, CB_SETITEMDATA, idx, idx);
  }

  if (g_drv.loaded) {
    SelectComboItemByText(h, g_drv.name);
  } else if (!names.empty()) {
    SendMessageA(h, CB_SETCURSEL, 0, 0);
  }
  g_optionsUiSyncInProgress = false;
}

// Refreshes all option controls to reflect current driver configuration.
void RefreshOptionsControls()
{
  if (!g_opts) return;
  FillChannelCombo(GetDlgItem(g_opts, IDC_CMB_IN), true);
  FillChannelCombo(GetDlgItem(g_opts, IDC_CMB_OUT), false);
  FillRateCombo(GetDlgItem(g_opts, IDC_CMB_RATE));
  FillBufferCombo(GetDlgItem(g_opts, IDC_CMB_BUFFER));
  FillRefreshCombo(GetDlgItem(g_opts, IDC_CMB_REFRESH));
  FillThemeCombo(GetDlgItem(g_opts, IDC_CMB_THEME));
  // Only useful on a machine without any ASIO driver: advertising a second
  // driver on a system that already has one would be noise.
  if (HWND b = GetDlgItem(g_opts, IDC_BTN_ASIO4ALL))
    ShowWindow(b, (!g_drv.loaded && EnumDrivers().empty()) ? SW_SHOW : SW_HIDE);
  UpdateInfo();
}

// Centralized safe refresh path for the options window.
void SafeRefreshOptions()
{
  if (!g_opts || g_driverOpInProgress) return;

  g_driverOpInProgress = true;
  g_optionsUiSyncInProgress = true;

  if (g_drv.loaded) {
    const std::string name = g_drv.name;
    const long inChannel = g_drv.inChannel;
    const long outChannel = g_drv.outChannel;
    const long bufferSize = g_drv.bufferSize;
    const double wantedRate = g_drv.srWanted;

    if (LoadDriver(name, g_main)) {
      if (g_drv.numIn > 0) g_drv.inChannel = Clamp(inChannel, 0L, g_drv.numIn - 1);
      else g_drv.inChannel = 0;
      if (g_drv.numOut > 0) g_drv.outChannel = Clamp(outChannel, 0L, g_drv.numOut - 1);
      else g_drv.outChannel = 0;
      g_drv.bufferSize = bufferSize;
      g_drv.srWanted = wantedRate;
    }
  }

  HWND hDrv = GetDlgItem(g_opts, IDC_CMB_DRIVER);
  std::string wanted = g_drv.name;
  FillDriverCombo(hDrv);
  if (!wanted.empty()) SelectComboItemByText(hDrv, wanted);

  RefreshOptionsControls();
  UpdateToggleText();
  UpdateStatus();
  g_optionsUiSyncInProgress = false;
  g_driverOpInProgress = false;
}

// ---------------------------------------------------------------- status UI
// Updates AVVIA/FERMA label according to stream running state.
void UpdateToggleText()
{
  SetWindowTextA(GetDlgItem(g_main, IDC_BTN_TOGGLE),
                 g_drv.started ? "FERMA" : "AVVIA");
  // The group start parks every track on the same quantize boundary, which only
  // exists once the session has a tempo.
  EnableWindow(GetDlgItem(g_main, IDC_BTN_ALL),
               g_drv.started && TempoDefined() ? TRUE : FALSE);
}

// Updates main window status text with stream and latency information.
void UpdateStatus()
{
  char s[512];
  if (g_drv.started) {
    long il = 0, ol = 0;
    ASIOGetLatencies(&il, &ol);
    double sr = g_drv.srCurrent.load();
    double latms = sr > 0 ? (il + ol) * 1000.0 / sr : 0.0;
    sprintf(s, "ATTIVO\r\n%s\r\n%.0f Hz | %ld campioni | ~%.1f ms\r\nIn: %s | Out: %s",
            g_drv.name.c_str(), sr, g_drv.bufferSize, latms,
            FormatTypeName(g_drv.inType), FormatTypeName(g_drv.outType));
  } else if (g_drv.loaded) {
    sprintf(s, "Fermo\r\n%s (%ld in / %ld out)",
            g_drv.name.c_str(), g_drv.numIn, g_drv.numOut);
  } else {
    strcpy(s, "Fermo\r\nNessun driver ASIO\r\nOpzioni audio: installa ASIO4ALL");
  }
  SetWindowTextA(GetDlgItem(g_main, IDC_ST_STATUS), s);
}

// Updates detailed driver info panel in the options window.
void UpdateInfo()
{
  if (!g_opts) return;
  if (!g_drv.loaded) {
    SetWindowTextA(GetDlgItem(g_opts, IDC_ST_INFO),
                   EnumDrivers().empty()
                       ? "Nessun driver ASIO nel sistema.\r\nUsa il pulsante qui sopra per\r\ninstallare ASIO4ALL, poi seleziona\r\nil driver dal menu in alto."
                       : "Nessun driver caricato.");
    return;
  }
  char s[512];
  double sr = g_drv.srCurrent.load();
  sprintf(s, "Driver: %s (v%ld)\r\nCanali: %ld in / %ld out\r\nBuffer: %ld..%ld (pref %ld)\r\nSample rate: %.0f Hz",
          g_drv.name.c_str(), g_drv.version, g_drv.numIn, g_drv.numOut,
          g_drv.bMin, g_drv.bMax, g_drv.bPref, sr);
  if (g_drv.started) {
    long il = 0, ol = 0;
    ASIOGetLatencies(&il, &ol);
    double latms = sr > 0 ? (il + ol) * 1000.0 / sr : 0.0;
    sprintf(s + strlen(s), "\r\nLatenza (in+out): ~%.1f ms\r\nIn: %s | Out: %s",
            latms, FormatTypeName(g_drv.inType), FormatTypeName(g_drv.outType));
  }
  SetWindowTextA(GetDlgItem(g_opts, IDC_ST_INFO), s);
}

// Handles user parameter changes, stopping stream if live reconfigure is needed.
void ParamChanged()
{
  if (g_drv.started) {
    StopStream();
    UpdateToggleText();
    MessageBoxA(g_main, "Parametro modificato: premi di nuovo AVVIA.",
                kAppTitle, MB_ICONINFORMATION);
  }
  UpdateStatus();
  UpdateInfo();
}

// The groove is part of the looper, so a change in the panel applies at once:
// no OK button and no driver round-trip.
void ApplyTimingFromMain(HWND h)
{
  bool timingChanged = false;

  // A tempo the box can be read as is applied while he types, so the grid and
  // the readout follow the number straight away. A half-typed "12." or a value
  // outside 40..250 is simply not a tempo yet and leaves the session alone.
  double tempo = 0.0;
  if (TempoValueOf(EditWindowText(GetDlgItem(h, IDC_EDIT_TEMPO)), tempo) &&
      tempo != g_tempo.load(std::memory_order_relaxed)) {
    g_tempo.store(tempo, std::memory_order_relaxed);
    g_tempoOutOfRange.store(0, std::memory_order_relaxed);
    RecomputeSessionGrid();
    timingChanged = true;
  }

  const int beatSel = static_cast<int>(
      SendMessageA(GetDlgItem(h, IDC_CMB_BEAT), CB_GETCURSEL, 0, 0));
  if (beatSel >= 0 && beatSel < kNumBeats &&
      (kBeats[beatSel][0] != g_beatNum.load(std::memory_order_relaxed) ||
       kBeats[beatSel][1] != g_beatDen.load(std::memory_order_relaxed))) {
    // Like the RC-505: the time signature is fixed once a track has content.
    bool recorded = false;
    const int chans = g_mixer.count.load(std::memory_order_acquire);
    for (int i = 0; i < chans; ++i) {
      if (g_mixer.ch[i].length.load(std::memory_order_relaxed) > 0) recorded = true;
    }
    if (recorded) {
      MessageBoxA(h,
                  "Il Beat non si puo cambiare dopo aver registrato un loop.\n"
                  "Usa CLEAR su tutti i canali per tornare a modificarlo.",
                  kAppTitle, MB_ICONINFORMATION);
    } else {
      g_beatNum.store(kBeats[beatSel][0]);
      g_beatDen.store(kBeats[beatSel][1]);
      timingChanged = true;
    }
  }

  const int loopMeasures = static_cast<int>(
      SelectedComboData(GetDlgItem(h, IDC_CMB_LOOPLEN), g_loopLenPref));
  if (loopMeasures != g_loopLenPref) {
    g_loopLenPref = loopMeasures;
    if (loopMeasures <= 0) {
      // AUTO releases the grid: the next take that ends defines it again.
      ClearSessionGrid();
    } else {
      if (g_loopRate.load(std::memory_order_relaxed) <= 0.0)
        g_loopRate.store(SessionRate(), std::memory_order_relaxed);
      g_gridMeasures.store(loopMeasures, std::memory_order_relaxed);
      RecomputeSessionGrid();
    }
    timingChanged = true;
  }

  const int quantize = static_cast<int>(
      SelectedComboData(GetDlgItem(h, IDC_CMB_QUANTIZE),
                        g_quantize.load(std::memory_order_relaxed)));
  if (quantize >= 0 && quantize <= 2 && quantize != g_quantize.load(std::memory_order_relaxed)) {
    g_quantize.store(quantize, std::memory_order_relaxed);
    timingChanged = true;
  }

  const int cinRec = static_cast<int>(
      SelectedComboData(GetDlgItem(h, IDC_CMB_CIN_REC),
                        g_countInRec.load(std::memory_order_relaxed)));
  const int cinPlay = static_cast<int>(
      SelectedComboData(GetDlgItem(h, IDC_CMB_CIN_PLAY),
                        g_countInPlay.load(std::memory_order_relaxed)));
  if (cinRec != g_countInRec.load(std::memory_order_relaxed) ||
      cinPlay != g_countInPlay.load(std::memory_order_relaxed)) {
    g_countInRec.store(cinRec ? 1 : 0, std::memory_order_relaxed);
    g_countInPlay.store(cinPlay ? 1 : 0, std::memory_order_relaxed);
    timingChanged = true;
  }

  // The latching metronome key: the audio callback reads the flag on every
  // buffer, so nothing but the flag and the save changes here.
  const int meta = SendMessageA(GetDlgItem(h, IDC_BTN_METRONOME), BM_GETCHECK, 0, 0)
                       == BST_CHECKED ? 1 : 0;
  if (meta != g_metronome.load(std::memory_order_relaxed)) {
    g_metronome.store(meta, std::memory_order_relaxed);
    timingChanged = true;
  }

  const int channelCount = g_mixer.count.load(std::memory_order_acquire);
  const double streamRate = SessionRate();
  for (int i = 0; i < channelCount; ++i) {
    HWND cmb = GetDlgItem(h, IDC_CMB_MEASURE_BASE + i);
    if (!cmb) continue;
    const int wanted = static_cast<int>(
        SelectedComboData(cmb, g_mixer.ch[i].measure.load(std::memory_order_relaxed)));
    MixerChannel& ch = g_mixer.ch[i];
    if (wanted == ch.measure.load(std::memory_order_relaxed)) continue;
    ch.measure.store(wanted, std::memory_order_relaxed);
    g_measurePref[i] = wanted;
    // A take already recording follows the new length immediately.
    if (ch.mode.load(std::memory_order_acquire) == static_cast<int>(LooperMode::REC))
      ch.recLimitFrames.store(TakeFrameLimit(ch, streamRate), std::memory_order_relaxed);
    timingChanged = true;
  }

  // Play:Fade Time drives the ramp of a "FADE" start and of the group stop.
  const int fade = static_cast<int>(
      SelectedComboData(GetDlgItem(h, IDC_CMB_FADE),
                        g_fadeMeasures.load(std::memory_order_relaxed)));
  if (fade >= 1 && fade <= kMaxGridMeasures &&
      fade != g_fadeMeasures.load(std::memory_order_relaxed)) {
    g_fadeMeasures.store(fade, std::memory_order_relaxed);
    timingChanged = true;
  }

  // Rec:Rec Action, the order the round track button walks through.
  const int action = static_cast<int>(
      SelectedComboData(GetDlgItem(h, IDC_CMB_RECACTION),
                        g_recAction.load(std::memory_order_relaxed)));
  if (action != g_recAction.load(std::memory_order_relaxed)) {
    g_recAction.store(action, std::memory_order_relaxed);
    timingChanged = true;
  }

  // Play:All Start, one box per channel.
  for (int i = 0; i < channelCount; ++i) {
    HWND chk = GetDlgItem(h, IDC_CHK_ALL_BASE + i);
    if (!chk) continue;
    MixerChannel& ch = g_mixer.ch[i];
    const int all = SendMessageA(chk, BM_GETCHECK, 0, 0) == BST_CHECKED ? 1 : 0;
    if (all != ch.allStart.load(std::memory_order_relaxed)) {
      ch.allStart.store(all, std::memory_order_relaxed);
      g_allStartPref[i] = all;
      timingChanged = true;
    }
  }

  // Track:Loop Sync / Reverse / One-Shot and the start/stop modes of the
  // selected channel.
  if (channelCount > 0) {
    MixerChannel& ch = g_mixer.ch[g_trackTab];
    const int start = static_cast<int>(
        SelectedComboData(GetDlgItem(h, IDC_CMB_STARTMODE),
                          ch.startMode.load(std::memory_order_relaxed)));
    if (start != ch.startMode.load(std::memory_order_relaxed)) {
      ch.startMode.store(start, std::memory_order_relaxed);
      g_startPref[g_trackTab] = start;
      timingChanged = true;
    }
    const int stop = static_cast<int>(
        SelectedComboData(GetDlgItem(h, IDC_CMB_STOPMODE),
                          ch.stopMode.load(std::memory_order_relaxed)));
    if (stop != ch.stopMode.load(std::memory_order_relaxed)) {
      ch.stopMode.store(stop, std::memory_order_relaxed);
      g_stopPref[g_trackTab] = stop;
      timingChanged = true;
    }
    const int sync = SendMessageA(GetDlgItem(h, IDC_CHK_LOOPSYNC), BM_GETCHECK, 0, 0)
                         == BST_CHECKED ? 1 : 0;
    if (sync != ch.loopSync.load(std::memory_order_relaxed)) {
      g_loopSyncPref[g_trackTab] = sync;
      // Syncing a phrase already in the buffer brings it to the Loop Length on
      // the spot; releasing it gives back the length the player had reached,
      // which is what the track loops at with the sync off.
      SetTrackLoopSync(ch, sync);
      // Measure only means something to a synced track: the cell follows.
      EnableWindow(GetDlgItem(h, IDC_CMB_MEASURE_BASE + g_trackTab),
                   sync && TempoDefined() ? TRUE : FALSE);
      timingChanged = true;
    }
    const int rev = SendMessageA(GetDlgItem(h, IDC_CHK_REVERSE), BM_GETCHECK, 0, 0)
                        == BST_CHECKED ? 1 : 0;
    if (rev != ch.reverse.load(std::memory_order_relaxed)) {
      ch.reverse.store(rev, std::memory_order_relaxed);
      g_reversePref[g_trackTab] = rev;
      // A reversed phrase cannot be overdubbed: the running overdub closes and
      // the loop simply plays backwards from where it is.
      if (rev && ch.mode.load(std::memory_order_acquire) ==
                     static_cast<int>(LooperMode::OVERDUB))
        SetChannelMode(ch, static_cast<int>(LooperMode::PLAY));
      timingChanged = true;
    }
    const int shot = SendMessageA(GetDlgItem(h, IDC_CHK_ONESHOT), BM_GETCHECK, 0, 0)
                         == BST_CHECKED ? 1 : 0;
    if (shot != ch.oneShot.load(std::memory_order_relaxed)) {
      ch.oneShot.store(shot, std::memory_order_relaxed);
      g_oneShotPref[g_trackTab] = shot;
      // A one-shot that is already running ends with the pass in progress;
      // switching it off gives the loop its repeat back.
      const int m = ch.mode.load(std::memory_order_acquire);
      if (shot && (m == static_cast<int>(LooperMode::PLAY) ||
                   m == static_cast<int>(LooperMode::OVERDUB)))
        ArmPhraseEnd(ch);
      else if (!shot)
        ch.stopAt.store(0, std::memory_order_relaxed);
      timingChanged = true;
    }
  }

  if (timingChanged) {
    SaveTimingSettings();
    UpdateLoopInfo();
    UpdateChannelStrips();
    UpdateStatus();
  }
}


// Applies staged options only when user confirms with OK.
void ApplyOptionsFromDialog(HWND hopts)
{
  // The indicator refresh is display-only: apply it even when no driver is
  // selectable yet, so the GUI can be tuned before the audio is configured.
  const int refreshMs = static_cast<int>(
      SelectedComboData(GetDlgItem(hopts, IDC_CMB_REFRESH), g_meterRefreshMs));
  if (refreshMs != g_meterRefreshMs) {
    g_meterRefreshMs = refreshMs;
    if (g_iniPath[0]) {
      char value[16];
      std::sprintf(value, "%d", refreshMs);
      WritePrivateProfileStringA(kIniSectionDisplay, "IndicatorRefreshMs", value, g_iniPath);
    }
    ApplyMeterRefresh(g_main);
  }

  // The suit is display-only too: it is remembered and painted straight away,
  // because looking at it is how it gets chosen.
  const int theme = static_cast<int>(
      SelectedComboData(GetDlgItem(hopts, IDC_CMB_THEME), g_themeIndex));
  if (theme != g_themeIndex) {
    ApplyTheme(theme);
    SaveThemeSetting();
  }

  HWND hDrv = GetDlgItem(hopts, IDC_CMB_DRIVER);
  int sel = static_cast<int>(SendMessageA(hDrv, CB_GETCURSEL, 0, 0));
  if (sel == CB_ERR) {
    MessageBoxA(hopts, "Seleziona un driver.", kAppTitle, MB_ICONINFORMATION);
    return;
  }

  int len = static_cast<int>(SendMessageA(hDrv, CB_GETLBTEXTLEN, sel, 0));
  if (len < 0) return;
  std::vector<char> name(static_cast<size_t>(len) + 1, '\0');
  if (SendMessageA(hDrv, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(name.data())) == CB_ERR) return;

  bool driverChanged = (!g_drv.loaded || g_drv.name != name.data());
  if (driverChanged) {
    if (!LoadDriver(name.data(), g_main)) return;
    RefreshOptionsControls();
  }

  long inSel = SelectedComboData(GetDlgItem(hopts, IDC_CMB_IN), g_drv.inChannel);
  long outSel = SelectedComboData(GetDlgItem(hopts, IDC_CMB_OUT), g_drv.outChannel);
  long bufSel = SelectedComboData(GetDlgItem(hopts, IDC_CMB_BUFFER), g_drv.bufferSize);
  long rateIdx = SelectedComboData(GetDlgItem(hopts, IDC_CMB_RATE), -1);

  if (inSel >= 0 && inSel < g_drv.numIn) g_drv.inChannel = inSel;
  if (outSel >= 0 && outSel < g_drv.numOut) g_drv.outChannel = outSel;
  if (bufSel > 0) g_drv.bufferSize = bufSel;
  if (rateIdx >= 0 && rateIdx < kNumRates) g_drv.srWanted = kRates[rateIdx];

  SaveSettings();
  ParamChanged();
}

// ------------------------------------------------------------ options window
// Opens vendor ASIO control panel for the currently loaded driver.
void ShowAsioControlPanel()
{
  if (!g_drv.loaded) {
    MessageBoxA(g_opts, "Nessun driver ASIO caricato.", kAppTitle, MB_ICONINFORMATION);
    return;
  }
  if (ASIOControlPanel() != ASE_OK) {
    MessageBoxA(g_opts, "Impossibile aprire il pannello di controllo del driver.", kAppTitle, MB_ICONERROR);
  }
}

// Creates (once) and shows the options popup window and its controls.
void OpenOptions()
{
  if (!g_opts) {
    RECT rc{0, 0, 440, 424};
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    AdjustWindowRect(&rc, style, FALSE);
    g_opts = CreateWindowExA(0, kOptClass, "Opzioni audio", style,
                             CW_USEDEFAULT, CW_USEDEFAULT,
                             rc.right - rc.left, rc.bottom - rc.top,
                             g_main, nullptr, g_hInst, nullptr);
    if (!g_opts) return;
    EnableDarkTitle(g_opts);

    // Two columns of 170 px: driver and stream on the left, the timing
    // parameters of the session below them, one measure combo per channel.
    AddControl(g_opts, "STATIC", "Driver ASIO (in e uscita stanno nello stesso driver):",
               SS_LEFT, 20, 12, 400, 18, 0, true,
               "Il driver che porta l'ingresso e l'uscita: il microfono o la scheda "
               "devono stare tutti e due su questo.");
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 32, 190, 240, IDC_CMB_DRIVER, true,
               "Elenco dei driver ASIO trovati nel sistema. Cambiarlo scarica quello "
               "in uso: premi OK per ricaricare.");
    AddControl(g_opts, "BUTTON", "Opzioni driver", BS_PUSHBUTTON | WS_TABSTOP,
               230, 30, 190, 24, IDC_BTN_CONTROL_PANEL, true,
               "Apre il pannello del driver, quando ne ha uno: li si collegano le "
               "periferiche vere e si regola la latenza.");

    AddControl(g_opts, "STATIC", "Canale di ingresso:", SS_LEFT, 20, 68, 190, 18, 0,
               true, "L'ingresso che il registratore legge: uno solo, come "
                     "sull'RC-505.");
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 88, 190, 240, IDC_CMB_IN, true,
               "L'ingresso che il registratore legge: uno solo, come sull'RC-505.");
    AddControl(g_opts, "STATIC", "Canale di uscita:", SS_LEFT, 230, 68, 190, 18, 0,
               true, "L'uscita dove va il mix di tutte le piste.");
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               230, 88, 190, 240, IDC_CMB_OUT, true,
               "L'uscita dove va il mix di tutte le piste.");

    AddControl(g_opts, "STATIC", "Frequenza di campionamento:", SS_LEFT, 20, 124, 190, 18, 0,
               true, "Con che velocita si leggono i campioni. Cambiarla scarta la "
                     "griglia della sessione, perche i frame di un giro non sono "
                     "comparabili fra due frequenze.");
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 144, 190, 240, IDC_CMB_RATE, true,
               "Con che velocita si leggono i campioni. Cambiarla scarta la griglia "
               "della sessione, perche i frame di un giro non sono comparabili fra "
               "due frequenze.");
    AddControl(g_opts, "STATIC", "Buffer (latenza):", SS_LEFT, 230, 124, 190, 18, 0,
               true, "Quanti campioni per volta: piu' e' corto, prima senti la voce, "
                     "pero' la CPU e il driver lo reggono meno.");
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               230, 144, 190, 240, IDC_CMB_BUFFER, true,
               "Quanti campioni per volta: piu' e' corto, prima senti la voce, pero' "
               "la CPU e il driver lo reggono meno.");

    AddControl(g_opts, "STATIC", "Aggiornamento indicatori:", SS_LEFT, 20, 180, 190, 18, 0,
               true, "Ogni quanto si ridisegnano i livelli e le righe di stato. Non "
                     "tocca l'audio: e' solo la finestra.");
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               20, 200, 190, 200, IDC_CMB_REFRESH, true,
               "Ogni quanto si ridisegnano i livelli e le righe di stato. Non tocca "
               "l'audio: e' solo la finestra.");
    AddControl(g_opts, "BUTTON", "Installa ASIO4ALL", BS_PUSHBUTTON | WS_TABSTOP,
               230, 200, 190, 24, IDC_BTN_ASIO4ALL, true,
               "Scarica e avvia l'installer di ASIO4ALL, il driver che trasforma la "
               "scheda audio di serie in un driver ASIO.");

    // The session tempo is not a driver setting: its panel is on the main
    // window, so this dialog only carries driver and stream parameters.
    // The console of the driver: a value box, not a panel, so it reads as the
    // answer of the machine instead of as a group of controls.
    AddControl(g_opts, "STATIC", "", SS_LEFT | WS_BORDER, 20, 236, 400, 112, IDC_ST_INFO,
               true, "Che driver e' partito davvero: formati, canali e latenza "
                     "ottenuti dal flusso.", kRoleDisplay);

    // The suit is a display choice, like the refresh of the meters: nothing in
    // the audio path depends on it.
    AddControl(g_opts, "STATIC", "Tema dell'interfaccia:", SS_LEFT, 20, 356, 164, 18, 0,
               true, "I colori del pannello. Cambia solo come si vede: piste, level "
                     "e messaggi restano quelli.");
    AddControl(g_opts, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL | WS_TABSTOP,
               190, 352, 140, 240, IDC_CMB_THEME, true,
               "I nomi sono di questo programma, non del design da cui vengono le "
               "misure: e' la stessa griglia con altre tinte.");
    AddControl(g_opts, "BUTTON", "OK", BS_PUSHBUTTON | WS_TABSTOP,
               20, 386, 84, 28, IDC_BTN_OK, true,
               "Applica le scelte qui sopra e avvia il flusso nuovo.");
    AddControl(g_opts, "BUTTON", "Chiudi", BS_PUSHBUTTON | WS_TABSTOP,
               112, 386, 84, 28, IDC_BTN_CLOSE, true,
               "Chiude la finestra senza applicare: le scelte restano com'erano.");
  }
  SafeRefreshOptions();
  ShowWindow(g_opts, SW_SHOW);
  FlushTips();
  SetForegroundWindow(g_opts);
}

// --------------------------------------------------------------- mixer strips
// Writes a strip line only when its text really changed: the refresh runs on
// every indicator tick and SetWindowText repaints unconditionally.
void SetTextIfChanged(HWND w, const char* text)
{
  if (!w) return;
  char current[64] = {};
  GetWindowTextA(w, current, sizeof(current));
  if (std::strcmp(current, text) != 0) SetWindowTextA(w, text);
}

// Re-syncs one strip: the colour of the round button, the blink of a queued
// stop, and the readout line of the track.
void UpdateChannelStrip(int idx)
{
  MixerChannel& ch = g_mixer.ch[idx];
  const int mode = ch.mode.load(std::memory_order_acquire);
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  // A take that is waiting on the count-in or on the quantize grid already
  // reads as in progress, so pressing the button again cancels it.
  const int pending = ch.pendingMode.load(std::memory_order_acquire);
  const bool waiting = mode == static_cast<int>(LooperMode::STOPPED) && pending >= 0;
  const int shown = waiting ? pending : mode;

  // The LED says what the next press does, in the colours of the legend:
  // rosso registrazione, giallo sovraincisione, verde riproduzione,
  // spento arrestato.
  int led = 0;
  if (shown == static_cast<int>(LooperMode::REC)) led = 1;
  else if (shown == static_cast<int>(LooperMode::OVERDUB)) led = 2;
  else if (shown == static_cast<int>(LooperMode::PLAY)) led = 3;

  // Only a track that is writing has nothing to step through: playing ones do,
  // exactly like the unit where the selector works while the loop runs.
  const bool writing = shown == static_cast<int>(LooperMode::REC) ||
                       shown == static_cast<int>(LooperMode::OVERDUB);
  // The only blink the round button still carries: the unit keeps it green
  // until a queued arrest reaches the end of the phrase.
  const int blink = StopPending(ch) ? 3 : 0;
  if (led != ch.led || blink != ch.blink) {
    ch.led = led;
    ch.blink = blink;
    if (ch.btn) InvalidateRect(ch.btn, nullptr, FALSE);
  }

  // The undo button follows the same rule ChannelUndo applies: a take still in
  // progress cannot be stepped through, so it rests while the track writes.
  const int undoReady = (writing || waiting || ch.undoStack.empty()) ? 0 : 1;
  if (undoReady != ch.undoReady) {
    ch.undoReady = undoReady;
    if (ch.undo) InvalidateRect(ch.undo, nullptr, FALSE);
  }

  // The mute button is sunk while the track is silent, and the strip is the only
  // place that knows when the state moved (import, the button, the key).
  const int muteShown = ch.mute.load(std::memory_order_relaxed) ? 1 : 0;
  if (muteShown != ch.muteShown) {
    ch.muteShown = muteShown;
    if (ch.muteBtn) InvalidateRect(ch.muteBtn, nullptr, FALSE);
  }

  const char* muteNote = muteShown ? ", in muto" : "";
  const char* name = "Arrestata";
  if (led == 1) name = "Registrazione";
  else if (led == 2) name = "Sovraincisione";
  else if (led == 3) name = StopPending(ch) ? "Arresto alla fine" : "Riproduzione";
  char text[64];
  if (len == 0 && led == 0 && !waiting)
    std::snprintf(text, sizeof(text), "Traccia vuota%s", muteNote);
  else
    std::snprintf(text, sizeof(text), "%s%s%s, take %d", name,
                  waiting ? " in attesa" : "", muteNote,
                  ch.takeVersion.load(std::memory_order_relaxed));
  SetTextIfChanged(ch.status, text);
}

void UpdateChannelStrips()
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < n; ++i) UpdateChannelStrip(i);
  bool blinking = false;
  for (int i = 0; i < n; ++i)
    if (g_mixer.ch[i].blink) blinking = true;
  if (g_main) {
    if (blinking && !g_blinkTimer) {
      SetTimer(g_main, 2, kBlinkMs, nullptr);
      g_blinkTimer = 1;
    } else if (!blinking && g_blinkTimer) {
      KillTimer(g_main, 2);
      g_blinkTimer = 0;
      g_blinkOn = 0;
    }
  }
}

// Shows the session timing: tempo and meter always, plus the loop length in
// measures once the first finished take has claimed it.
void UpdateLoopInfo()
{
  HWND st = g_main ? GetDlgItem(g_main, IDC_ST_LOOP) : nullptr;
  if (!st) return;
  const int measures = g_gridMeasures.load(std::memory_order_relaxed);
  const unsigned frames = g_loopFrames.load(std::memory_order_relaxed);
  const double rate = g_loopRate.load(std::memory_order_relaxed);
  char text[96];
  if (!TempoDefined())
    std::snprintf(text, sizeof(text),
                  g_tempoOutOfRange.load(std::memory_order_relaxed)
                      ? "BPM non definito | loop fuori 40-250"
                      : "BPM non definito | TAP o primo REC");
  else if (measures > 0 && frames > 0 && rate > 0.0)
    std::snprintf(text, sizeof(text), "%.2f BPM %d/%d | %d misure %.2f s",
                  g_tempo.load(std::memory_order_relaxed),
                  g_beatNum.load(std::memory_order_relaxed),
                  g_beatDen.load(std::memory_order_relaxed), measures, frames / rate);
  else
    std::snprintf(text, sizeof(text), "%.2f BPM %d/%d | misure al primo REC",
                  g_tempo.load(std::memory_order_relaxed),
                  g_beatNum.load(std::memory_order_relaxed),
                  g_beatDen.load(std::memory_order_relaxed));
  char current[96] = {};
  GetWindowTextA(st, current, sizeof(current));
  if (std::strcmp(current, text) != 0) SetWindowTextA(st, text);
}

// Appends a piece of readout text, stopping at the buffer instead of running
// past it: the display lines are built from several channels of unknown length.
void AppendReadout(char* out, size_t cap, const char* text)
{
  const size_t used = std::strlen(out);
  if (used + 1 >= cap) return;
  std::strncpy(out + used, text, cap - used - 1);
  out[cap - 1] = '\0';
}

// Seconds before the take or loop that is running ends, or before a start
// waiting on the grid fires. Negative when this channel is idle.
double TimeLeftSeconds(const MixerChannel& ch, int mode, double rate,
                       unsigned long long clock)
{
  const unsigned maxFrames = ch.maxFrames.load(std::memory_order_relaxed);
  const unsigned grid = g_loopFrames.load(std::memory_order_relaxed);
  const unsigned cap = ch.recLimitFrames.load(std::memory_order_relaxed);
  if (mode == static_cast<int>(LooperMode::REC)) {
    const unsigned limit = cap ? (cap < maxFrames ? cap : maxFrames)
                               : ((grid && grid < maxFrames) ? grid : maxFrames);
    const unsigned pos = ch.recordPos.load(std::memory_order_relaxed);
    return limit > pos ? (limit - pos) / rate : 0.0;
  }
  if (mode == static_cast<int>(LooperMode::PLAY) ||
      mode == static_cast<int>(LooperMode::OVERDUB)) {
    const unsigned len = ch.length.load(std::memory_order_relaxed);
    unsigned pos = ch.playPos.load(std::memory_order_relaxed);
    if (pos >= len) pos = 0;
    return len > pos ? (len - pos) / rate : 0.0;
  }
  if (ch.pendingMode.load(std::memory_order_acquire) >= 0) {
    const unsigned long long at = ch.pendingAt.load(std::memory_order_relaxed);
    return at > clock ? static_cast<double>(at - clock) / rate : 0.0;
  }
  return -1.0;
}

// The display pages of the unit cram a few characters of status into a slot per
// parameter, which is why nobody reads them. Here the same information is
// written out in words: where the groove is, what every live channel is doing
// and how long it has left, and which track parameters are switched on.
void UpdatePosition()
{
  HWND st = g_main ? GetDlgItem(g_main, IDC_ST_POSITION) : nullptr;
  if (!st) return;
  const double rate = SessionRate();
  const int n = g_mixer.count.load(std::memory_order_acquire);
  const unsigned long long clock = g_streamFrames.load(std::memory_order_relaxed);
  const int grid = g_gridMeasures.load(std::memory_order_relaxed);

  char text[512] = {};
  char part[96];

  // --- the groove ---------------------------------------------------------
  bool running = false;
  for (int i = 0; i < n && i < kMaxMixerChannels; ++i) {
    MixerChannel& ch = g_mixer.ch[i];
    if (ch.mode.load(std::memory_order_acquire) != static_cast<int>(LooperMode::STOPPED) ||
        ch.pendingMode.load(std::memory_order_acquire) >= 0 || StopPending(ch))
      running = true;
  }
  const double bpm = g_tempo.load(std::memory_order_relaxed);
  char groove[96];
  if (!g_drv.started || rate <= 0.0)
    std::snprintf(groove, sizeof(groove), "Streaming fermo: il conteggio parte con AVVIA");
  else if (!running)
    std::snprintf(groove, sizeof(groove), "A riposo");
  else if (!TempoDefined())
    // Without a tempo there is no session bar to count: each track runs its own
    // phrase length and nothing lands on a boundary.
    std::snprintf(groove, sizeof(groove), "A tempo libero");
  else {
    const double mf = SessionMeasureFrames(rate);
    const double bf = SessionBeatFrames(rate);
    const unsigned long long origin = g_posOrigin.load(std::memory_order_relaxed);
    const unsigned long long pos = clock > origin ? clock - origin : 0;
    const int num = g_beatNum.load(std::memory_order_relaxed);
    int measure = 1, beat = 1;
    if (mf > 0.0 && bf > 0.0 && num > 0) {
      measure = static_cast<int>(pos / static_cast<unsigned long long>(mf)) + 1;
      beat = static_cast<int>((pos / static_cast<unsigned long long>(bf)) % num) + 1;
    }
    if (grid > 0)
      std::snprintf(groove, sizeof(groove), "Misura %d di %d, battuta %d",
                    ((measure - 1) % grid) + 1, grid, beat);
    else
      std::snprintf(groove, sizeof(groove), "Misura %d, battuta %d", measure, beat);
  }
  if (TempoDefined())
    std::snprintf(text, sizeof(text), "%s - %.2f BPM %d/%d", groove, bpm,
                  g_beatNum.load(std::memory_order_relaxed),
                  g_beatDen.load(std::memory_order_relaxed));
  else
    std::snprintf(text, sizeof(text), "%s - BPM non definito %d/%d", groove,
                  g_beatNum.load(std::memory_order_relaxed),
                  g_beatDen.load(std::memory_order_relaxed));
  // The unit shows the click in its display; here it is a short suffix so the
  // metronome is visible even with every track at rest.
  if (g_metronome.load(std::memory_order_relaxed) && g_drv.started && rate > 0.0)
    std::strncat(text, " - metronomo", sizeof(text) - std::strlen(text) - 1);

  // --- what every live channel is doing -----------------------------------
  int busy = 0;
  for (int i = 0; i < n && i < kMaxMixerChannels; ++i) {
    MixerChannel& ch = g_mixer.ch[i];
    const int mode = ch.mode.load(std::memory_order_acquire);
    const int pending = ch.pendingMode.load(std::memory_order_acquire);
    // A sequence plays the output from the audio thread, where a strip must not be
    // painted: this tick is where a mute the hand never pressed gets its face back.
    if ((ch.mute.load(std::memory_order_relaxed) ? 1 : 0) != ch.muteShown) UpdateChannelStrip(i);
    const bool waiting = StopPending(ch);
    const unsigned len = ch.length.load(std::memory_order_relaxed);
    const double left = TimeLeftSeconds(ch, mode, rate, clock);
    if (mode == static_cast<int>(LooperMode::STOPPED) && pending < 0 && !waiting) continue;
    ++busy;
    if (waiting && (mode == static_cast<int>(LooperMode::PLAY) ||
                    mode == static_cast<int>(LooperMode::OVERDUB))) {
      const double secs = ch.stopAt.load(std::memory_order_relaxed) > clock
                              ? (ch.stopAt.load(std::memory_order_relaxed) - clock) / rate
                              : 0.0;
      std::snprintf(part, sizeof(part), "%s%d: si ferma tra %.2f s",
                    busy == 1 ? "\r\n" : "  ", i + 1, secs);
    } else if (pending >= 0) {
      std::snprintf(part, sizeof(part), "%s%d: %s tra %.2f s", busy == 1 ? "\r\n" : "  ",
                    i + 1,
                    pending == static_cast<int>(LooperMode::REC) ? "registra" : "riparte",
                    left > 0.0 ? left : 0.0);
    } else if (mode == static_cast<int>(LooperMode::REC))
      std::snprintf(part, sizeof(part), "%s%d: registra, chiude tra %.2f s",
                    busy == 1 ? "\r\n" : "  ", i + 1, left > 0.0 ? left : 0.0);
    else if (mode == static_cast<int>(LooperMode::OVERDUB))
      std::snprintf(part, sizeof(part), "%s%d: sovraincide su %.2f s",
                    busy == 1 ? "\r\n" : "  ", i + 1, len / rate);
    else
      std::snprintf(part, sizeof(part), "%s%d: riproduce %.2f s",
                    busy == 1 ? "\r\n" : "  ", i + 1, len / rate);
    // A track that runs in silence is the one case where the meter and the ear
    // disagree, so the readout says it.
    if (ch.mute.load(std::memory_order_relaxed))
      std::strncat(part, ", muta", sizeof(part) - std::strlen(part) - 1);
    AppendReadout(text, sizeof(text), part);
  }
  if (!busy) {
    // Nothing runs: say what the next take of a channel would last, which is the
    // remaining recordable time the unit shows on its display page.
    double best = -1.0;
    for (int i = 0; i < n && i < kMaxMixerChannels; ++i) {
      MixerChannel& ch = g_mixer.ch[i];
      const unsigned cap = TakeFrameLimit(ch, rate);
      const unsigned maxFrames = ch.maxFrames.load(std::memory_order_relaxed);
      const unsigned gridFrames = g_loopFrames.load(std::memory_order_relaxed);
      unsigned frames = cap ? cap : (gridFrames ? gridFrames : maxFrames);
      if (!frames) continue;
      const double s = frames / rate;
      if (best < 0.0 || s < best) best = s;
    }
    if (best > 0.0)
      std::snprintf(part, sizeof(part), "\r\nuna nuova ripresa dura %.2f s", best);
    else
      std::snprintf(part, sizeof(part),
                    "\r\npremi il tasto di un canale, o il suo numero sulla tastiera");
    AppendReadout(text, sizeof(text), part);
  }

  // --- the track parameters, spelled out ----------------------------------
  // On the unit these are four display pages of on/off cells; here they are a
  // sentence naming the channels each one is switched on for.
  char flags[192] = {};
  int listed = 0;
  const char* names[4] = { "reverse", "one shot", "arresto in dissolvenza",
                           "partenza in dissolvenza" };
  for (int g = 0; g < 4; ++g) {
    char nums[48] = {};
    int count = 0;
    for (int i = 0; i < n && i < kMaxMixerChannels; ++i) {
      MixerChannel& ch = g_mixer.ch[i];
      bool on = false;
      if (g == 0) on = ch.reverse.load(std::memory_order_relaxed) != 0;
      else if (g == 1) on = ch.oneShot.load(std::memory_order_relaxed) != 0;
      else if (g == 2) on = ch.stopMode.load(std::memory_order_relaxed) == kStopFadeOut;
      else on = ch.startMode.load(std::memory_order_relaxed) == kStartFadeIn;
      if (!on) continue;
      char num[8];
      std::snprintf(num, sizeof(num), count ? ",%d" : "%d", i + 1);
      AppendReadout(nums, sizeof(nums), num);
      ++count;
    }
    if (!count) continue;
    char part[80];
    std::snprintf(part, sizeof(part), "%s%s su%s canale%s %s", listed ? ", " : "",
                  names[g], count == 1 ? "l" : "i", count == 1 ? "" : "i", nums);
    ++listed;
    AppendReadout(flags, sizeof(flags), part);
  }
  AppendReadout(text, sizeof(text), "\r\n");
  AppendReadout(text, sizeof(text),
                listed ? flags : "Nessun parametro attivo sui canali");

  char current[512] = {};
  GetWindowTextA(st, current, sizeof(current));
  if (std::strcmp(current, text) != 0) SetWindowTextA(st, text);
}

// ------------------------------------------------------------- readout window
// While the session runs the left column writes itself again on every refresh, and
// a STATIC answers by erasing its whole rectangle and drawing the text over it: two
// writes that reach the screen one after the other, which is the flash. This class
// keeps the text as window text - so the probes, the tooltip and GetWindowText still
// read it - and paints it the way the strips are painted: composed off-screen,
// presented with one blit.
LRESULT CALLBACK ReadoutProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                        // WM_PAINT covers the whole area
    case WM_SETTEXT: {
      const LRESULT r = DefWindowProcA(h, m, w, l);
      InvalidateRect(h, nullptr, FALSE);
      return r;
    }
    // A readout that answers its own hit-test keeps the hover note hung on the text.
    // Hung on an area of the parent instead, the note stays where the line was before
    // a resize moved it - which is exactly what the dock band does on every drag.
    case WM_NCHITTEST:
      return HTCLIENT;
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);

      const int role = RoleOf(h);
      FillRect(dc, &rc, RBrush(BackOf(h, role)));
      char text[512] = {};
      GetWindowTextA(h, text, static_cast<int>(sizeof(text)));
      if (text[0]) {
        HGDIOBJ old = SelectObject(dc, ControlFont(h));
        const int prevBk = SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, Cr(TextOf(role)));
        const DWORD type = static_cast<DWORD>(GetWindowLongA(h, GWL_STYLE)) & SS_TYPEMASK;
        UINT flags = DT_WORDBREAK | DT_TOP;
        flags |= (type == SS_RIGHT) ? DT_RIGHT
                 : (type == SS_CENTER || type == SS_CENTERIMAGE) ? DT_CENTER : DT_LEFT;
        DrawTextA(dc, text, -1, &rc, flags);
        SetBkMode(dc, prevBk);
        SelectObject(dc, old);
      }
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

// The shortest window the mixer needs: the strips at their base pitch, never less
// than the session column, and with the dock open the band's own floor on top. The
// hand can drag the window taller than this, not shorter, and what it gains goes to
// the strips.
int WindowHeightFor(int strips)
{
  const int stripsBottom = kStripTop + strips * kRowHeightBase + kStripBottomPad;
  const int columns = stripsBottom > kLeftBottom ? stripsBottom : kLeftBottom;
  return columns + (g_dockOpen ? kDockHeightMin : 0);
}

// Where the controls of one strip live for the pitch of the moment. A strip is built
// with nothing but these rectangles, so the window can be dragged and the column
// simply answers: the name band stays on top, the keys stay centred under it, and the
// decibel scale takes whatever the frame leaves free under the fader.
void PlaceStrip(int idx)
{
  MixerChannel& ch = g_mixer.ch[idx];
  const int x = kStripLeft;
  const int y = kStripTop + idx * g_lay.rowHeight;
  const int faderW = kRowWidth - kFaderLeft - 8;
  if (ch.frame) MoveWindow(ch.frame, x, y, kRowWidth, g_lay.frameHeight, TRUE);
  if (ch.label) MoveWindow(ch.label, x + kStripTextLeft, y + kStripBandTop, 40,
                           kStripBandHeight, TRUE);
  if (ch.status) MoveWindow(ch.status, x + kStripTextLeft + 44, y + kStripBandTop, 176,
                            kStripBandHeight, TRUE);
  if (ch.btn) MoveWindow(ch.btn, x + kBtnLeft, y + g_lay.btnTop, kBtnSize, kBtnSize, TRUE);
  if (ch.stop) MoveWindow(ch.stop, x + kStopLeft, y + g_lay.stopTop, kStopSize, kStopSize, TRUE);
  if (ch.undo) MoveWindow(ch.undo, x + kUndoLeft, y + g_lay.undoTop, kUndoSize, kUndoSize, TRUE);
  if (ch.muteBtn) MoveWindow(ch.muteBtn, x + kMuteLeft, y + g_lay.muteTop, kMuteSize,
                             kMuteSize, TRUE);
  if (ch.meter) MoveWindow(ch.meter, x + kMeterX, y + g_lay.meterTop, kMeterWidth,
                           kMeterHeight, TRUE);
  if (ch.slider) MoveWindow(ch.slider, x + kFaderLeft, y + g_lay.faderTop, faderW,
                            kFaderHeight, TRUE);
  if (ch.scale) MoveWindow(ch.scale, x + kFaderLeft, y + g_lay.scaleTop, faderW,
                           g_lay.scaleHeight, TRUE);
}

// Puts every strip where the pitch of the moment says it goes. Creation, resize and
// the window finding its own height all end here, so the column cannot be laid out
// two different ways.
void RelayoutStrips()
{
  for (int i = 0; i < kMaxMixerChannels; ++i) PlaceStrip(i);
  if (g_main) InvalidateRect(g_main, nullptr, TRUE);
}

// Reads the height the window actually has and gives the mixer column its pitch, and
// the dock its band. Returns false when nothing moved, so a caller does not repaint
// for nothing.
bool ApplyWindowHeight(int clientHeight)
{
  // The strips keep their floor and the dock keeps what it was handed: a window made
  // shorter than both is the dock that gives way, never the mixer.
  bool trimmed = false;
  if (g_dockOpen) {
    const int room = clientHeight - kStripAreaMin;
    const int band = Clamp(room, kDockHeightMin, g_dockHeight);
    if (band != g_dockHeight) { g_dockHeight = band; trimmed = true; }
  }
  const int row = RowHeightForClient(clientHeight);
  const bool grew = row != g_lay.rowHeight;
  if (grew) FillStripLayout(row);
  PlaceDock();
  if (grew) RelayoutStrips();
  else if (trimmed && g_dock) InvalidateRect(g_dock, nullptr, TRUE);
  return grew || trimmed;
}

// Sizes the window for the full mixer, without ever taking height away: a window the
// player made taller on purpose stays taller, and the strips simply grow.
void LayoutMainWindow()
{
  RECT rc{0, 0, kWinWidth, WindowHeightFor(kMaxMixerChannels)};
  const DWORD style = static_cast<DWORD>(GetWindowLongA(g_main, GWL_STYLE));
  AdjustWindowRect(&rc, style, FALSE);
  RECT client{};
  GetClientRect(g_main, &client);
  if (client.bottom >= WindowHeightFor(kMaxMixerChannels))
  {
    ApplyWindowHeight(client.bottom);
    return;
  }
  SetWindowPos(g_main, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top,
               SWP_NOMOVE | SWP_NOZORDER);
}

// -------------------------------------------------------------- level meters
// Each strip shows the kit's own VU, painted by PaintMeter(): a grey channel, the
// continuous green/amber/red ramp up to the level, and a two pixel peak line. The
// UI thread owns the displayed values, so the attack is instant and the decay
// happens on the indicator timer, rescaled so it fades at the same speed whatever
// the refresh interval is.
constexpr int   kMasterMeterSlot = kMaxMixerChannels;
float g_meterVal[kMaxMixerChannels + 1] = {};   // UI thread only; last is master
float g_meterHold[kMaxMixerChannels + 1] = {};  // peak line, much slower decay

LRESULT CALLBACK MeterProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                        // WM_PAINT covers the whole area
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);

      const int id = GetDlgCtrlID(h);
      const int slot = (id == IDC_MASTER_METER) ? kMasterMeterSlot
                                                : id - IDC_CH_METER_BASE;
      double level = 0.0, hold = 0.0;
      if (slot >= 0 && slot <= kMasterMeterSlot) {
        level = LevelFraction(g_meterVal[slot]);
        hold  = LevelFraction(g_meterHold[slot]);
      }
      PaintMeter(dc, h, rc, level, hold);
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

// ------------------------------------------------------------- fader law
// The fader is a decibel fader, the way the console one is: what the marks under it
// say is what the channel really does to the signal. The travel is anchored where a
// mixer anchors it and the taper between two anchors is a straight line in decibels,
// which is the only taper that reads as even to the ear:
//   100 -> +3 dB, 80 -> 0 dB (unity, where a strip starts), 60 -> -3, 40 -> -12,
//   10 -> -36, and the last ten pixels close the channel down to silence.
double FaderDbAt(int pos)
{
  struct Anchor { int pos; double db; };
  static const Anchor kAnchors[5] = {
      {10, -36.0}, {40, -12.0}, {60, -3.0}, {80, 0.0}, {100, 3.0} };
  if (pos <= kAnchors[0].pos) return kAnchors[0].db;
  for (int i = 1; i < 5; ++i) {
    if (pos <= kAnchors[i].pos) {
      const Anchor& a = kAnchors[i - 1];
      const Anchor& b = kAnchors[i];
      return a.db + (b.db - a.db) * (pos - a.pos) / (b.pos - a.pos);
    }
  }
  return kAnchors[4].db;
}

float FaderGainAt(int pos)
{
  const int p = Clamp(pos, 0, 100);
  if (p <= 0) return 0.0f;
  // Below the last mark there has to be somewhere left to go: the bottom of the
  // travel is the -inf of the unit, not a track still audible at a third of it.
  if (p < 10) return static_cast<float>(p / 10.0) * FaderGainAt(10);
  return static_cast<float>(std::pow(10.0, FaderDbAt(p) / 20.0));
}

// A project file holds the linear multiplier it was saved with, so a strip comes back
// at the gain it had: this is the position whose gain is the nearest one.
int FaderPosForGain(float gain)
{
  if (gain <= 0.0f) return 0;
  int best = 0;
  double bestErr = 1e18;
  for (int p = 0; p <= 100; ++p) {
    const double err = std::fabs(FaderGainAt(p) - gain);
    if (err < bestErr) { bestErr = err; best = p; }
  }
  return best;
}

// The marks of the reference strip, sideways: +3 at the end of the travel, 0 dB where
// a strip starts, and the taper under it. GripCentre places them, the same function the
// fader paints its grip with, so a tick is always under the grip that holds that value.
int BuildFaderMarks(FaderMark* out, int max)
{
  static const int kPos[5] = { 100, 80, 60, 40, 10 };
  static const char* kText[5] = { "+3", "0 dB", "-3", "-12", "-36" };
  const int n = max < 5 ? max : 5;
  for (int i = 0; i < n; ++i) {
    out[i].pos = kPos[i];
    std::snprintf(out[i].text, sizeof(out[i].text), "%s", kText[i]);
  }
  return n;
}

LRESULT CALLBACK FaderScaleProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                        // WM_PAINT covers the whole area
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);
      const int idx = GetDlgCtrlID(h) - IDC_CH_SCALE_BASE;
      if (idx >= 0 && idx < kMaxMixerChannels) {
        int lo = 0, hi = 100;
        HWND slider = GetDlgItem(GetParent(h), IDC_CH_SLIDER_BASE + idx);
        if (slider) {
          SendMessageA(slider, TBM_GETRANGEMIN, 0, reinterpret_cast<LPARAM>(&lo));
          SendMessageA(slider, TBM_GETRANGEMAX, 0, reinterpret_cast<LPARAM>(&hi));
        }
        FaderMark marks[5];
        PaintFaderScale(h, dc, rc, lo, hi, marks, BuildFaderMarks(marks, 5));
      } else {
        FillRect(dc, &rc, RBrush(SurfaceBehind(h)));
      }
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

// Applies attack/decay to one meter slot and repaints it when it changed.
void UpdateMeter(int slot, float peak, HWND wnd)
{
  const float cur = g_meterVal[slot];
  float next = peak > cur ? peak : cur * g_meterDecay;
  if (next < 0.001f) next = 0.0f;
  const float curHold = g_meterHold[slot];
  float nextHold = peak > curHold ? peak : curHold * g_meterHoldDecay;
  if (nextHold < 0.001f) nextHold = 0.0f;
  if (next != cur || nextHold != curHold) {
    g_meterVal[slot] = next;
    g_meterHold[slot] = nextHold;
    if (wnd) InvalidateRect(wnd, nullptr, FALSE);
  }
}

// Polls the peaks published by the callback and repaints the meters.
void UpdateMeters()
{
  int n = g_mixer.count.load(std::memory_order_acquire);
  if (n > kMaxMixerChannels) n = kMaxMixerChannels;
  for (int i = 0; i < n; ++i)
    UpdateMeter(i, g_mixer.ch[i].peakMilli.exchange(0, std::memory_order_relaxed) / 1000.0f,
                g_mixer.ch[i].meter);
  UpdateMeter(kMasterMeterSlot,
              g_masterPeakMilli.exchange(0, std::memory_order_relaxed) / 1000.0f,
              g_masterMeter);
}

// ------------------------------------------------------------- track keys
// Every track owns one column of the keyboard: its four keys are the round
// button, [stop], undo and mute, so the whole mixer never needs more than the
// eight keys of a row. Channel 1 is 1/q/a/z, channel 2 is 2/w/s/x and every
// next channel moves one key to the right. The strips are built before this is
// read by the keyboard handler, and the hover help of a strip quotes the same
// table instead of repeating the letters.
// The eighth column of the last row is the comma key, whose virtual code is not
// its character, unlike letters and digits.
constexpr int kKeyCycle = 0, kKeyStop = 1, kKeyUndo = 2, kKeyMute = 3;
const BYTE kTrackKeys[4][kMaxMixerChannels] = {
  {'1', '2', '3', '4', '5', '6', '7', '8'},
  {'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I'},
  {'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K'},
  {'Z', 'X', 'C', 'V', 'B', 'N', 'M', VK_OEM_COMMA},
};

// The character printed on a key cap, used by the strip hover help and by the
// first-run guide; defined with the guide.
const char* KeyNameFor(BYTE vk);

// Creates one channel strip. The unit has three controls per track - the round
// [play/record] button, the [stop] button and the volume fader - and this has
// the same three, plus the level meter and the readout line that stand for what
// the display shows. The controls are born without a place of their own: PlaceStrip
// gives it to them at the end, which is the same call a resize makes.
void CreateChannelControls(int idx)
{
  // A fresh strip recovers the measure setting saved for its slot.
  g_mixer.ch[idx].measure.store(g_measurePref[idx] ? g_measurePref[idx] : kMeasureFree,
                                std::memory_order_relaxed);
  g_mixer.ch[idx].startMode.store(g_startPref[idx] ? kStartFadeIn : kStartImmediate,
                                  std::memory_order_relaxed);
  g_mixer.ch[idx].allStart.store(g_allStartPref[idx] ? 1 : 0, std::memory_order_relaxed);
  g_mixer.ch[idx].stopMode.store(g_stopPref[idx], std::memory_order_relaxed);
  g_mixer.ch[idx].reverse.store(g_reversePref[idx] ? 1 : 0, std::memory_order_relaxed);
  g_mixer.ch[idx].oneShot.store(g_oneShotPref[idx] ? 1 : 0, std::memory_order_relaxed);
  g_mixer.ch[idx].loopSync.store(g_loopSyncPref[idx] ? 1 : 0, std::memory_order_relaxed);
  g_mixer.ch[idx].stopAt.store(0, std::memory_order_relaxed);
  g_mixer.ch[idx].fadingOut.store(0, std::memory_order_relaxed);
  g_mixer.ch[idx].playFade.store(kUnity, std::memory_order_relaxed);
  g_mixer.ch[idx].fadeStep.store(0, std::memory_order_relaxed);

  g_mixer.ch[idx].frame = AddControl(g_main, "STATIC", "",
                                     SS_LEFT | WS_BORDER, 0, 0, 0, 0, 0);

  char label[32];
  sprintf(label, "Ch %d", idx + 1);
  char tip[256];
  // Defined with the first-run guide, which draws the same caps.
  std::snprintf(tip, sizeof(tip), "Pista %d: il tasto rotondo registra e rimette in play, STOP la "
                    "ferma, UNDO le toglie l'ultimo take, M la zittisce, la levetta e' il suo "
                    "volume. La sua colonna sulla tastiera e' %s, %s, %s, %s.",
               idx + 1, KeyNameFor(kTrackKeys[0][idx]), KeyNameFor(kTrackKeys[1][idx]),
               KeyNameFor(kTrackKeys[2][idx]), KeyNameFor(kTrackKeys[3][idx]));
  g_mixer.ch[idx].label = AddControl(g_main, "STATIC", label, SS_LEFT | SS_CENTERIMAGE,
                                     0, 0, 0, 0, 0, true, tip);

  std::snprintf(tip, sizeof(tip), "Pista %d: che sta facendo adesso (vuota, REC, in play o overdub) "
                    "e quanto dura il suo giro.", idx + 1);
  g_mixer.ch[idx].status = AddControl(g_main, "STATIC", "", SS_LEFT | SS_CENTERIMAGE,
                                      0, 0, 0, 0, IDC_CH_STATUS_BASE + idx, true, tip);

  std::snprintf(tip, sizeof(tip), "Pista %d: premi per registrare il giro. Con un loop gia pronto "
                    "riparte in overdub, o si rimette in play: lo decide Azione Rec.",
               idx + 1);
  g_mixer.ch[idx].btn = AddControl(g_main, kBtnClass, "", WS_TABSTOP,
                                   0, 0, 0, 0, IDC_CH_BTN_BASE + idx, true, tip);

  std::snprintf(tip, sizeof(tip), "Ferma la pista %d secondo il suo Arresto; un secondo colpo la "
                    "ferma subito. Tenendola due secondi cancella anche il loop.",
               idx + 1);
  g_mixer.ch[idx].stop = AddControl(g_main, kStopClass, "", WS_TABSTOP,
                                    0, 0, 0, 0, IDC_CH_STOP_BASE + idx, true, tip);

  // The undo of this track: the unit routes the history through its global
  // selector, here a mistake on a channel is corrected on that channel.
  std::snprintf(tip, sizeof(tip), "Toglie l'ultimo take della pista %d, una passata alla volta. "
                    "Si spegne mentre la pista registra o quando non c'e' piu' "
                    "niente da scalare.", idx + 1);
  g_mixer.ch[idx].undo = AddControl(g_main, kUndoClass, "", WS_TABSTOP,
                                    0, 0, 0, 0, IDC_CH_UNDO_BASE + idx, true, tip);
  g_mixer.ch[idx].undoReady = 0;

  std::snprintf(tip, sizeof(tip), "Zittisce la pista %d senza fermarle il giro: il loop continua a "
                    "girare, la levetta resta dov'e' e sparisce solo l'audio in uscita. Il suo tasto "
                    "sulla tastiera e' %s.",
                idx + 1, KeyNameFor(kTrackKeys[kKeyMute][idx]));
  g_mixer.ch[idx].muteBtn = AddControl(g_main, kMuteClass, "", WS_TABSTOP,
                                       0, 0, 0, 0, IDC_CH_MUTE_BASE + idx, true, tip);
  g_mixer.ch[idx].muteShown = g_mixer.ch[idx].mute.load(std::memory_order_relaxed) ? 1 : 0;

  g_meterVal[idx] = 0.0f;
  g_meterHold[idx] = 0.0f;
  std::snprintf(tip, sizeof(tip), "Livello della pista %d: durante la registrazione mostra cio' che "
                    "sta entrando, in play quello che suona.", idx + 1);
  g_mixer.ch[idx].meter = AddControl(g_main, kMeterClass, "", 0,
                                     0, 0, 0, 0, IDC_CH_METER_BASE + idx, true, tip);

  // The fader of the track, beside its three buttons.
  //
  // The trackbar is created hidden: its first paint happens before the range
  // and position exist, and a strip added to a shown window keeps that
  // thumb-less picture until it is clicked. The master fader never shows the
  // defect because it is built while the window is still hidden.
  std::snprintf(tip, sizeof(tip), "Volume della pista %d in decibel, da -inf a +3: 0 dB e' il "
                    "segnale cosi' com'e'. Si somma al Master, non e' il livello del registratore.",
                    idx + 1);
  HWND slider = AddControl(g_main, "msctls_trackbar32", "",
                           TBS_HORZ | TBS_NOTICKS | WS_TABSTOP,
                           0, 0, 0, 0, IDC_CH_SLIDER_BASE + idx, false, tip);
  SendMessageA(slider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
  SendMessageA(slider, TBM_SETPOS, TRUE, 80);
  g_mixer.ch[idx].slider = slider;

  // The marks of the fader, in the band under it. They are a window of their own and
  // not part of the slider's paint because the trackbar only owns the keys' line: a
  // scale drawn inside it would take clicks meant for the grip.
  std::snprintf(tip, sizeof(tip), "Scala della pista %d in decibel: +3 e' il massimo, 0 dB e' il "
                    "segnale cosi' com'e' e la striscia ci sta ferma, -3 e' due terzi, -12 e' un "
                    "quarto, -36 e' un sessantesimo. Sotto il -36 la levetta chiude il canale.",
                    idx + 1);
  g_mixer.ch[idx].scale = AddControl(g_main, kFaderScaleClass, "", 0,
                                     0, 0, 0, 0, IDC_CH_SCALE_BASE + idx, true, tip);

  // The strip gets its rectangles from the same call a resize uses, and the fader is
  // only shown once it stands where it belongs.
  PlaceStrip(idx);
  ShowWindow(g_mixer.ch[idx].slider, SW_SHOW);
  UpdateChannelStrip(idx);
  // A strip built under an already visible window inherits the pixels the
  // frame static painted before its own text existed, so the two text lines
  // are repainted once the whole strip is there.
  InvalidateRect(g_mixer.ch[idx].label, nullptr, TRUE);
  InvalidateRect(g_mixer.ch[idx].status, nullptr, TRUE);
}

// Builds the whole mixer at once: the unit has its tracks already there, so the
// session starts with eight strips and a take can go on any of them without
// asking for a channel first.
void BuildMixerChannels()
{
  for (int i = 0; i < kMaxMixerChannels; ++i) CreateChannelControls(i);
  g_mixer.count.store(kMaxMixerChannels, std::memory_order_release);
  LayoutMainWindow();
  RefreshTimingControls();
}

// RC-505 rule: only one track records or overdubs at a time. Starting a take
// closes any other one; a recording becomes a played loop and keeps whatever
// was captured, an overdub simply returns to playback.
void EndOtherTakes(int keep)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < n; ++i) {
    if (i == keep) continue;
    MixerChannel& ch = g_mixer.ch[i];
    // One take at a time also covers a take waiting on the grid: it is dropped
    // before it records anything.
    if (ch.pendingMode.load(std::memory_order_acquire) >= 0) CancelPendingStart(ch);
    const int m = ch.mode.load(std::memory_order_acquire);
    if (m == static_cast<int>(LooperMode::REC)) {
      const unsigned head = ch.recordPos.load(std::memory_order_relaxed);
      QuantizeTakeEnd(ch);
      ClaimLoopGrid(ch.length.load(std::memory_order_relaxed),
                    ch.recordRate.load(std::memory_order_relaxed), TakeMeasures(ch));
      SnapToLoopLength(ch);
      ch.recLimitFrames.store(0, std::memory_order_relaxed);
      ch.playPos.store(GridPlayPos(ch, head), std::memory_order_relaxed);
      ch.gridTake.store(0, std::memory_order_relaxed);
      SetChannelMode(ch, static_cast<int>(LooperMode::PLAY));
      UpdateChannelStrip(i);
    } else if (m == static_cast<int>(LooperMode::OVERDUB)) {
      SetChannelMode(ch, static_cast<int>(LooperMode::PLAY));
      UpdateChannelStrip(i);
    }
  }
}

// Frees every snapshot of one history stack.
void FreeHistory(std::vector<TakeState>& stack)
{
  for (TakeState& state : stack) delete[] state.buf;
  stack.clear();
}

// Audio bytes currently kept by the undo history of a channel.
size_t HistoryBytes(const MixerChannel& ch)
{
  size_t bytes = 0;
  for (const TakeState& s : ch.undoStack) bytes += static_cast<size_t>(s.len) * sizeof(float);
  return bytes;
}

// Caps the history per channel: the oldest states are dropped first, so the
// newest takes stay undoable even on a long loop.
void TrimHistory(MixerChannel& ch)
{
  while (ch.undoStack.size() > 1 && HistoryBytes(ch) > kMaxHistoryBytes) {
    delete[] ch.undoStack.front().buf;
    ch.undoStack.erase(ch.undoStack.begin());
  }
}

// Saves the live loop before a new take changes it and moves the counter on:
// the first take is 1, every following take increments it.
void BeginTakeHistory(MixerChannel& ch)
{
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  float* live = ch.data.load(std::memory_order_acquire);
  if (len == 0 || !live) {
    // An empty channel still gets a state: undoing the first take erases it.
    TakeState empty;
    empty.version = ch.takeVersion.load(std::memory_order_relaxed);
    ch.undoStack.push_back(empty);
    ch.takeVersion.store(empty.version + 1, std::memory_order_relaxed);
    return;
  }

  TakeState state;
  state.buf = new (std::nothrow) float[len];
  if (!state.buf) {              // out of memory: this take simply won't be undoable
    ch.takeVersion.store(ch.takeVersion.load(std::memory_order_relaxed) + 1,
                         std::memory_order_relaxed);
    return;
  }
  std::memcpy(state.buf, live, static_cast<size_t>(len) * sizeof(float));
  state.len = len;
  state.rate = ch.recordRate.load(std::memory_order_relaxed);
  state.version = ch.takeVersion.load(std::memory_order_relaxed);

  ch.undoStack.push_back(state);
  ch.takeVersion.store(state.version + 1, std::memory_order_relaxed);
  TrimHistory(ch);
}

// Steps one state back: the snapshot on top of the history is copied into the
// live loop and released - an undone take is not kept anywhere, so there is no
// step forward again. The live buffer keeps its identity and its capacity, so a
// callback running in PLAY mode never sees another allocation.
void StepUndo(MixerChannel& ch)
{
  float* live = ch.data.load(std::memory_order_relaxed);
  if (!live) return;
  const TakeState previous = ch.undoStack.back();
  ch.undoStack.pop_back();
  if (previous.len > 0)
    std::memcpy(live, previous.buf, static_cast<size_t>(previous.len) * sizeof(float));
  delete[] previous.buf;
  ch.length.store(previous.len, std::memory_order_relaxed);
  ch.recordRate.store(previous.rate, std::memory_order_relaxed);
  ch.takeVersion.store(previous.version, std::memory_order_relaxed);
  // The state that comes back has its own length: nothing is waiting to be
  // un-snapped.
  ch.phraseFrames.store(0, std::memory_order_relaxed);
}

// With no loop left anywhere the session has no timing: the next recording
// defines it again (same rule as clearing a channel).
void ReleaseGridIfEmpty()
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < n; ++i)
    if (g_mixer.ch[i].length.load(std::memory_order_relaxed) > 0) return;
  ClearSessionGrid();
}

// Sample rate the timing grid is computed at: the driver's own, or the one the
// user asked for before a stream exists.
double SessionRate()
{
  double sr = g_drv.srCurrent.load(std::memory_order_relaxed);
  if (sr <= 0.0) sr = g_drv.srWanted;
  return sr;
}

// The next frame on which a step of the groove begins; a press exactly on the
// boundary is not delayed. The reference is the instant the session's first take
// started (g_posOrigin, the same one the measure/beat readout counts from), never
// a multiple of the raw stream clock: the card keeps running while the player is
// silent, so aligning to it would put a late start off phase with the loops that
// are already playing.
unsigned long long NextBoundary(unsigned long long step)
{
  if (step == 0) return 0;
  const unsigned long long now = g_streamFrames.load(std::memory_order_relaxed);
  const unsigned long long origin = g_posOrigin.load(std::memory_order_relaxed);
  const unsigned long long base = (origin > 0 && origin <= now) ? origin : 0;
  const unsigned long long rel = now - base;
  return base + ((rel % step == 0) ? rel : (rel / step + 1) * step);
}

// Where the RC-505 quantizes a start: MEASURE waits for the next bar for
// recording, overdub and playback; BEAT waits for a bar when recording and for
// a beat when overdubbing or playing; REC END never waits. Zero means act now.
// `running` is the state the track itself is in when the start is armed.
// REC END has one exception here, and it is the mixer's own rule: a start that
// puts the playhead back at the top of a phrase (a playback, or an overdub on a
// track that was standing still) has to land on the groove of the loops already
// playing, or the whole session goes out of time. A take closing into an overdub
// leaves the head running, so it stays on the press, and a fresh take is the one
// thing that establishes the groove, so REC END records it where it was played.
unsigned long long QuantizedStart(int mode, bool running)
{
  const bool recording = mode == static_cast<int>(LooperMode::REC);
  const bool headRestart =
      mode == static_cast<int>(LooperMode::PLAY) ||
      (mode == static_cast<int>(LooperMode::OVERDUB) && !running);
  const int q = g_quantize.load(std::memory_order_relaxed);
  if (q == 0 && (!headRestart || !AnythingPlaying())) return 0;
  const double rate = SessionRate();
  const double step = (q == 2 && !recording) ? SessionBeatFrames(rate)
                                             : SessionMeasureFrames(rate);
  return NextBoundary(static_cast<unsigned long long>(step));
}

// True when a loop is already running somewhere: the RC-505 skips the count-in
// in that case, because the player is already being carried by the music.
bool AnythingPlaying()
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < n; ++i) {
    const int m = g_mixer.ch[i].mode.load(std::memory_order_acquire);
    if (m == static_cast<int>(LooperMode::PLAY) || m == static_cast<int>(LooperMode::OVERDUB) ||
        m == static_cast<int>(LooperMode::REC))
      return true;
  }
  return false;
}

// Drops a parked mode change (the user pressed STOP, or another channel took
// the take) and the count-in that came with it, plus any phrase end the Stop
// Mode or One-Shot had already parked on the audio clock.
void CancelPendingStart(MixerChannel& ch)
{
  ch.pendingMode.store(-1, std::memory_order_release);
  ch.pendingAt.store(0, std::memory_order_relaxed);
  ch.playFade.store(kUnity, std::memory_order_relaxed);
  ch.fadeStep.store(0, std::memory_order_relaxed);
  ch.fadingOut.store(0, std::memory_order_relaxed);
  ch.stopAt.store(0, std::memory_order_relaxed);
  g_countInUntil.store(0, std::memory_order_relaxed);
}

// Play:Fade Time expressed in frames of the running rate; 0 when unusable.
unsigned FadeFrames()
{
  const int measures = g_fadeMeasures.load(std::memory_order_relaxed);
  const double mf = SessionMeasureFrames(SessionRate());
  if (measures <= 0 || mf <= 0.0) return 0;
  const unsigned long long frames = static_cast<unsigned long long>(measures * mf);
  return frames > 0 ? static_cast<unsigned>(frames) : 0;
}

// True while the callback still has to reach the parked end of a phrase.
bool StopPending(const MixerChannel& ch)
{
  return ch.stopAt.load(std::memory_order_relaxed) != 0;
}

// Parks the end of the current pass of the loop on the audio clock: what a
// One-Shot phrase and Stop Mode "LOOP END" both wait for.
void ArmPhraseEnd(MixerChannel& ch)
{
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  if (!len) return;
  unsigned pos = ch.playPos.load(std::memory_order_relaxed);
  if (pos >= len) pos = 0;
  ch.playFade.store(kUnity, std::memory_order_relaxed);
  ch.fadeStep.store(0, std::memory_order_relaxed);
  ch.fadingOut.store(0, std::memory_order_relaxed);
  const unsigned long long clock = g_streamFrames.load(std::memory_order_relaxed);
  ch.stopAt.store(clock + (len - pos), std::memory_order_relaxed);
}

// Track:One-Shot from the play button: the single pass is measured from the
// frame the start lands on, which is the grid when the start is still parked.
void ArmOneShotPlay(MixerChannel& ch)
{
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  if (!len || !ch.oneShot.load(std::memory_order_relaxed)) return;
  const int pending = ch.pendingMode.load(std::memory_order_acquire);
  const unsigned long long start =
      pending >= 0 ? ch.pendingAt.load(std::memory_order_relaxed)
                   : g_streamFrames.load(std::memory_order_relaxed);
  ch.stopAt.store(start + len, std::memory_order_relaxed);
}

// Stop Mode other than IMMEDIATE keeps the channel running and lets the callback
// close it: "LOOP END" waits for the end of the pass, "FADE OUT" runs the level
// down over Play:Fade Time. False means nothing could be armed, so the caller
// stops the channel on the spot. A second press of the button stops immediately.
bool ArmDeferredStop(MixerChannel& ch)
{
  const int mode = ch.stopMode.load(std::memory_order_relaxed);
  if (mode == kStopLoopEnd && ch.length.load(std::memory_order_relaxed)) {
    ArmPhraseEnd(ch);
    return true;
  }
  if (mode != kStopFadeOut) return false;
  const unsigned frames = FadeFrames();
  if (!frames) return false;
  const unsigned long long clock = g_streamFrames.load(std::memory_order_relaxed);
  if (ch.playFade.load(std::memory_order_relaxed) == 0)
    ch.playFade.store(kUnity, std::memory_order_relaxed);
  ch.fadingOut.store(1, std::memory_order_relaxed);
  ch.fadeStep.store(kUnity / frames + 1, std::memory_order_relaxed);
  ch.stopAt.store(clock + frames, std::memory_order_relaxed);
  return true;
}

// Arms the transition: immediately when the grid says so, otherwise parked on
// the audio clock, with a measure of count-in in front when the RC-505 would
// count in (and nothing is playing yet). Returns the frame the change lands on,
// zero when it happens on the press.
unsigned long long StartChannelMode(MixerChannel& ch, int mode)
{
  const bool recording = mode == static_cast<int>(LooperMode::REC);
  const int was = ch.mode.load(std::memory_order_acquire);
  const bool running = was == static_cast<int>(LooperMode::REC) ||
                       was == static_cast<int>(LooperMode::PLAY) ||
                       was == static_cast<int>(LooperMode::OVERDUB);
  // A group start already decided its frame for every track it starts; going
  // through the quantizer per track would put them one bar apart.
  const bool group = g_groupStart;
  unsigned long long at = group ? g_groupStartAt : QuantizedStart(mode, running);
  const double rate = SessionRate();
  const double mf = SessionMeasureFrames(rate);
  const bool first = !AnythingPlaying();

  const int countIn = recording ? g_countInRec.load(std::memory_order_relaxed)
                                : g_countInPlay.load(std::memory_order_relaxed);
  if (group) {
    // GroupStartFrame published the count-in and the origin for the whole group.
  } else if (countIn != 0 && mf > 0.0 && first) {
    const unsigned long long now = g_streamFrames.load(std::memory_order_relaxed);
    at = now + static_cast<unsigned long long>(mf);
    g_countInUntil.store(at, std::memory_order_relaxed);
  } else {
    g_countInUntil.store(0, std::memory_order_relaxed);
  }

  // The measure/beat read counts the groove from this first start, which the
  // quantize has just placed on a boundary of the audio clock.
  if (first && !group)
    g_posOrigin.store(at ? at : g_streamFrames.load(std::memory_order_relaxed),
                      std::memory_order_relaxed);

  ch.playFade.store(kUnity, std::memory_order_relaxed);
  ch.fadeStep.store(0, std::memory_order_relaxed);
  ch.fadingOut.store(0, std::memory_order_relaxed);
  ch.stopAt.store(0, std::memory_order_relaxed);
  // Track:StartMode "FADE IN": the loop comes in over Play:Fade Time.
  if (mode == static_cast<int>(LooperMode::PLAY) &&
      ch.startMode.load(std::memory_order_relaxed) == kStartFadeIn) {
    const unsigned frames = FadeFrames();
    if (frames) {
      ch.playFade.store(0, std::memory_order_relaxed);
      ch.fadeStep.store(kUnity / frames + 1, std::memory_order_relaxed);
    }
  }

  if (at == 0) {
    SetChannelMode(ch, mode);
    return 0;
  }
  ch.pendingAt.store(at, std::memory_order_relaxed);
  ch.pendingMode.store(mode, std::memory_order_release);
  return at;
}

// REC END and its two supersets snap the end of a take to the nearest bar, so a
// press slightly early or late still lands on the grid. Growing the take pads
// with silence: the frames after what was recorded are stale buffer content.
void QuantizeTakeEnd(MixerChannel& ch)
{
  // A track outside the loop grid keeps exactly what was played. So does FREE,
  // which is the channel that records without a length to fit.
  if (!ch.loopSync.load(std::memory_order_relaxed)) return;
  if (ch.measure.load(std::memory_order_relaxed) == kMeasureFree) return;
  const double mf = SessionMeasureFrames(SessionRate());
  if (mf <= 0.0) return;
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  if (len == 0) return;
  const unsigned maxFrames = ch.maxFrames.load(std::memory_order_relaxed);
  unsigned snapped = static_cast<unsigned>(std::llround(len / mf) * mf);
  // A take anchored inside a loop that is longer than one bar ends on the bar after
  // the last sample played, never on the one before it: rounding down would cut the
  // phrase, and the pad that follows then writes silence over what was played.
  if (ch.gridTake.load(std::memory_order_relaxed) && snapped < len)
    snapped = static_cast<unsigned>(std::ceil(len / mf) * mf);
  if (snapped == 0) snapped = static_cast<unsigned>(mf > maxFrames ? maxFrames : mf);
  if (snapped > maxFrames) snapped = maxFrames;
  if (snapped == len) { ch.recordPos.store(len, std::memory_order_relaxed); return; }
  float* data = ch.data.load(std::memory_order_acquire);
  if (!data) return;
  if (snapped > len)
    std::memset(data + len, 0, static_cast<size_t>(snapped - len) * sizeof(float));
  ch.length.store(snapped, std::memory_order_relaxed);
  ch.recordPos.store(snapped, std::memory_order_relaxed);
}

// Track:Loop Sync ON binds the phrase to the session Loop Length: what was
// recorded is closed there, padded with silence when shorter and cut when
// longer, so every synced track repeats the first loop's duration and stays in
// phase with it. Sync OFF leaves the take exactly as played.
void SnapToLoopLength(MixerChannel& ch)
{
  if (!ch.loopSync.load(std::memory_order_relaxed)) return;
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  unsigned grid = g_loopFrames.load(std::memory_order_relaxed);
  if (len == 0 || grid == 0) return;

  // The grid counts frames of the rate it was claimed on. A take recorded after
  // the sample rate changed has to reach the same duration, not the same frames.
  const double rate = ch.recordRate.load(std::memory_order_relaxed);
  const double gridRate = g_loopRate.load(std::memory_order_relaxed);
  if (rate > 0.0 && gridRate > 0.0 && rate != gridRate)
    grid = static_cast<unsigned>(std::llround(grid * (rate / gridRate)));
  const unsigned maxFrames = ch.maxFrames.load(std::memory_order_relaxed);
  if (grid > maxFrames) grid = maxFrames;
  if (grid == 0 || grid == len) return;

  float* data = ch.data.load(std::memory_order_acquire);
  if (!data) return;
  // The pad is written before the new end is published: the callback only reads
  // up to length, so it never sees the stale frames the buffer still holds.
  if (grid > len)
    std::memset(data + len, 0, static_cast<size_t>(grid - len) * sizeof(float));
  // What the player actually played stays remembered: switching the sync off
  // gives the phrase its own length back, the frames past the cut are untouched.
  ch.phraseFrames.store(len, std::memory_order_relaxed);
  ch.length.store(grid, std::memory_order_release);
  ch.recordPos.store(grid, std::memory_order_relaxed);
  // A phrase cut below the position playback had reached starts over, which is
  // where the synced loop begins anyway.
  if (ch.playPos.load(std::memory_order_relaxed) >= grid)
    ch.playPos.store(0, std::memory_order_relaxed);
}

// Turns Track:Loop Sync on or off for a track that may already hold a phrase.
// ON closes the phrase on the Loop Length; OFF returns to the length it had
// before that snap, because with the sync off the track loops at its own length.
void SetTrackLoopSync(MixerChannel& ch, int sync)
{
  ch.loopSync.store(sync, std::memory_order_relaxed);
  if (sync) {
    SnapToLoopLength(ch);
    return;
  }
  const unsigned own = ch.phraseFrames.load(std::memory_order_relaxed);
  const unsigned maxFrames = ch.maxFrames.load(std::memory_order_relaxed);
  if (own > ch.length.load(std::memory_order_relaxed) && own <= maxFrames) {
    ch.length.store(own, std::memory_order_release);
    ch.recordPos.store(own, std::memory_order_relaxed);
    if (ch.playPos.load(std::memory_order_relaxed) >= own)
      ch.playPos.store(0, std::memory_order_relaxed);
  }
  ch.phraseFrames.store(0, std::memory_order_relaxed);
}

// The frame cap a take of this channel stops on: AUTO follows the session grid
// (0 tells the callback to use it), FREE ignores the grid and stops only on the
// buffer, and a fixed Measure closes the take after that many bars.
unsigned TakeFrameLimit(const MixerChannel& ch, double rate)
{
  const int m = ch.measure.load(std::memory_order_relaxed);
  const unsigned cap = ch.maxFrames.load(std::memory_order_relaxed);
  // With Loop Sync OFF the track has no grid at all, so nothing but the buffer
  // ends the take: the manual leaves Measure unavailable in that state.
  if (!ch.loopSync.load(std::memory_order_relaxed)) return cap;
  if (m == kMeasureAuto) return 0;
  if (m == kMeasureFree) return cap;
  const double mf = MeasureFrames(rate, g_tempo.load(std::memory_order_relaxed),
                                  g_beatNum.load(std::memory_order_relaxed),
                                  g_beatDen.load(std::memory_order_relaxed));
  if (mf <= 0.0 || cap == 0) return cap;
  const unsigned long long want = std::llround(m * mf);
  return want >= cap ? cap : static_cast<unsigned>(want);
}

// Starts a fresh recording, or finishes the current one and starts the loop.
void ChannelRec(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  const int mode = ch.mode.load(std::memory_order_acquire);

  if (mode == static_cast<int>(LooperMode::REC)) {
    // Closing a take early is always allowed: a loop may be shorter than the
    // session timing, never longer. The first finished take defines it.
    const unsigned head = ch.recordPos.load(std::memory_order_relaxed);
    QuantizeTakeEnd(ch);
    ClaimLoopGrid(ch.length.load(std::memory_order_relaxed),
                  ch.recordRate.load(std::memory_order_relaxed), TakeMeasures(ch));
    SnapToLoopLength(ch);
    ch.recLimitFrames.store(0, std::memory_order_relaxed);
    ch.playPos.store(GridPlayPos(ch, head), std::memory_order_relaxed);
    ch.gridTake.store(0, std::memory_order_relaxed);
    SetChannelMode(ch, static_cast<int>(LooperMode::PLAY));
    // A One-Shot take ends with the pass that was just recorded.
    if (ch.oneShot.load(std::memory_order_relaxed)) ArmPhraseEnd(ch);
    UpdateChannelStrip(idx);
    return;
  }

  // A press during the count-in or the quantize wait cancels the take before
  // anything is recorded.
  if (ch.pendingMode.load(std::memory_order_acquire) == static_cast<int>(LooperMode::REC)) {
    CancelPendingStart(ch);
    ch.recLimitFrames.store(0, std::memory_order_relaxed);
    UpdateChannelStrip(idx);
    return;
  }

  // REC during an overdub closes the overdub and keeps the loop: a second
  // press starts a fresh take.
  if (mode == static_cast<int>(LooperMode::OVERDUB)) {
    SetChannelMode(ch, static_cast<int>(LooperMode::PLAY));
    UpdateChannelStrip(idx);
    return;
  }

  if (!g_drv.started) {
    MessageBoxA(g_main, "Avvia lo streaming prima di registrare.",
                kAppTitle, MB_ICONINFORMATION);
    return;
  }
  double sr = g_drv.srCurrent.load();
  if (sr <= 0.0) sr = g_drv.srWanted;
  // A grid captured at another sample rate is not comparable in measures: drop
  // it so this recording establishes a new timing.
  if (g_gridMeasures.load(std::memory_order_relaxed) != 0 &&
      g_loopRate.load(std::memory_order_relaxed) != sr)
    ClearSessionGrid();
  if (!EnsureChannelBuffer(ch, sr)) {
    MessageBoxA(g_main, "Memoria insufficiente per il buffer del canale.",
                kAppTitle, MB_ICONERROR);
    return;
  }
  EndOtherTakes(idx);
  BeginTakeHistory(ch);
  ch.length.store(0, std::memory_order_relaxed);
  ch.phraseFrames.store(0, std::memory_order_relaxed);
  ch.recordPos.store(0, std::memory_order_relaxed);
  ch.gridTake.store(0, std::memory_order_relaxed);
  ch.playPos.store(0, std::memory_order_relaxed);
  ch.recordRate.store(sr, std::memory_order_relaxed);
  ch.recLimitFrames.store(TakeFrameLimit(ch, sr), std::memory_order_relaxed);
  StartChannelMode(ch, static_cast<int>(LooperMode::REC));
  UpdateChannelStrip(idx);
}

void ChannelPlay(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  const int mode = ch.mode.load(std::memory_order_acquire);
  if (ch.length.load(std::memory_order_relaxed) == 0) return;
  // Track:One-Shot "Retrigger Playback": pressing play while the phrase is
  // running sends it back to the first sample instead of doing nothing.
  const bool retrigger = ch.oneShot.load(std::memory_order_relaxed) &&
                         mode == static_cast<int>(LooperMode::PLAY);
  if (!retrigger && mode != static_cast<int>(LooperMode::STOPPED)) return;
  if (StopPending(ch) && !retrigger) return;
  // Play restarts the loop from its first sample. When the quantize parks the
  // start on a boundary the jump happens there, not on the press: a phrase put
  // back between two beats would take the whole mixer out of time.
  const unsigned long long at = StartChannelMode(ch, static_cast<int>(LooperMode::PLAY));
  if (at == 0) ch.playPos.store(0, std::memory_order_relaxed);
  ArmOneShotPlay(ch);
  UpdateChannelStrip(idx);
}

void ChannelStop(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  const int mode = ch.mode.load(std::memory_order_acquire);
  const bool pending = ch.pendingMode.load(std::memory_order_acquire) >= 0;
  if (mode == static_cast<int>(LooperMode::STOPPED) && !pending && !StopPending(ch)) return;
  const bool playing = mode == static_cast<int>(LooperMode::PLAY) ||
                       mode == static_cast<int>(LooperMode::OVERDUB);
  // Track:Stop Mode other than IMMEDIATE waits for the phrase end. A second press
  // during that wait stops the loop on the spot, so fall through.
  if (playing && !StopPending(ch) && ArmDeferredStop(ch)) {
    UpdateChannelStrip(idx);
    return;
  }
  // A stop during the count-in or the quantize wait just drops the pending take:
  // nothing was recorded yet.
  if (pending) CancelPendingStart(ch);
  else if (mode == static_cast<int>(LooperMode::REC)) {
    // Stopping mid-record keeps what was captured and lets it define the timing.
    QuantizeTakeEnd(ch);
    ClaimLoopGrid(ch.length.load(std::memory_order_relaxed),
                  ch.recordRate.load(std::memory_order_relaxed), TakeMeasures(ch));
    SnapToLoopLength(ch);
    ch.gridTake.store(0, std::memory_order_relaxed);
  }
  ch.recLimitFrames.store(0, std::memory_order_relaxed);
  ch.playFade.store(kUnity, std::memory_order_relaxed);
  ch.fadeStep.store(0, std::memory_order_relaxed);
  ch.fadingOut.store(0, std::memory_order_relaxed);
  ch.stopAt.store(0, std::memory_order_relaxed);
  SetChannelMode(ch, static_cast<int>(LooperMode::STOPPED));
  ch.playPos.store(0, std::memory_order_relaxed);
  UpdateChannelStrip(idx);
}

// The frame a group start puts every track on: the count-in bar when the count-in
// is on, otherwise the next boundary of the session quantize. It is decided once,
// and it becomes the origin the measure readout counts from, so the tracks all
// come in together and on the grid. Zero means "on the spot", which every track
// then does on the same press.
unsigned long long GroupStartFrame()
{
  const double mf = SessionMeasureFrames(SessionRate());
  const unsigned long long now = g_streamFrames.load(std::memory_order_relaxed);
  const int countIn = g_countInPlay.load(std::memory_order_relaxed);
  const bool counted = countIn != 0 && mf > 0.0;
  const unsigned long long at =
      counted ? now + static_cast<unsigned long long>(mf)
              : QuantizedStart(static_cast<int>(LooperMode::PLAY), false);
  g_countInUntil.store(counted ? at : 0, std::memory_order_relaxed);
  g_posOrigin.store(at ? at : now, std::memory_order_relaxed);
  return at;
}

// The [ALL START/STOP] button of the unit: one press starts every track marked
// in "All Start" on the same grid boundary, the next one stops everything that
// is running or waiting, tracks with no phrase included.
void AllStartStop()
{
  if (!g_drv.started) {
    MessageBoxA(g_main, "Avvia lo streaming prima di usare TUTTI.",
                kAppTitle, MB_ICONINFORMATION);
    return;
  }
  const int n = g_mixer.count.load(std::memory_order_acquire);
  bool running = false;
  for (int i = 0; i < n; ++i) {
    MixerChannel& ch = g_mixer.ch[i];
    if (ch.mode.load(std::memory_order_acquire) != static_cast<int>(LooperMode::STOPPED) ||
        ch.pendingMode.load(std::memory_order_acquire) >= 0 || StopPending(ch))
      running = true;
  }
  if (running) {
    for (int i = 0; i < n; ++i) ChannelStop(i);
    return;
  }
  // Every track the group plays is restarted by ChannelPlay, which takes the
  // phrase from its first sample on the frame this press decided: nothing here
  // may come in already halfway through the loop.
  g_groupStart = true;
  g_groupStartAt = GroupStartFrame();
  for (int i = 0; i < n; ++i) {
    if (!g_mixer.ch[i].allStart.load(std::memory_order_relaxed)) continue;
    ChannelPlay(i);
  }
  g_groupStartAt = 0;
  g_groupStart = false;
}

// Toggles overdub on the existing loop: playback continues while the input is
// summed into the loop buffer.
void ChannelOverdub(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  const int mode = ch.mode.load(std::memory_order_acquire);

  if (mode == static_cast<int>(LooperMode::OVERDUB)) {
    SetChannelMode(ch, static_cast<int>(LooperMode::PLAY));
  } else if (mode == static_cast<int>(LooperMode::REC)) {
    return;
  } else if (ch.pendingMode.load(std::memory_order_acquire) ==
             static_cast<int>(LooperMode::OVERDUB)) {
    CancelPendingStart(ch);
  } else {
    if (ch.length.load(std::memory_order_relaxed) == 0) return;
    if (!ch.data.load(std::memory_order_acquire)) return;
    // The unit refuses an overdub on a reversed phrase and during the wait of a
    // Stop Mode that has not reached the loop end yet.
    if (ch.reverse.load(std::memory_order_relaxed)) return;
    if (StopPending(ch)) return;
    EndOtherTakes(idx);
    BeginTakeHistory(ch);
    StartChannelMode(ch, static_cast<int>(LooperMode::OVERDUB));
  }
  UpdateChannelStrip(idx);
}

// Clears the recorded loop but keeps the allocated buffer.
void ChannelClear(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  CancelPendingStart(ch);
  ch.recLimitFrames.store(0, std::memory_order_relaxed);
  ch.playFade.store(kUnity, std::memory_order_relaxed);
  ch.fadeStep.store(0, std::memory_order_relaxed);
  SetChannelMode(ch, static_cast<int>(LooperMode::STOPPED));
  ch.length.store(0, std::memory_order_relaxed);
  ch.phraseFrames.store(0, std::memory_order_relaxed);
  ch.recordPos.store(0, std::memory_order_relaxed);
  ch.playPos.store(0, std::memory_order_relaxed);
  ch.recordRate.store(0.0, std::memory_order_relaxed);
  // Erase is not undoable: the history would otherwise resurrect the loop.
  FreeHistory(ch.undoStack);
  ch.takeVersion.store(0, std::memory_order_relaxed);

  // With the last loop gone the session has no timing anymore: the next
  // recording defines it again.
  bool anyLoop = false;
  for (int i = 0; i < n; ++i)
    if (g_mixer.ch[i].length.load(std::memory_order_relaxed) > 0) anyLoop = true;
  if (!anyLoop) ClearSessionGrid();
  UpdateChannelStrip(idx);
}

// Steps one state back through the channel history (multi level).
void ChannelUndo(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  const int mode = ch.mode.load(std::memory_order_acquire);
  if (mode == static_cast<int>(LooperMode::REC) ||
      mode == static_cast<int>(LooperMode::OVERDUB) ||
      ch.pendingMode.load(std::memory_order_acquire) >= 0) return;
  if (ch.undoStack.empty()) return;

  StepUndo(ch);
  ch.recordPos.store(0, std::memory_order_relaxed);
  const unsigned len = ch.length.load(std::memory_order_relaxed);
  if (ch.playPos.load(std::memory_order_relaxed) >= len)
    ch.playPos.store(0, std::memory_order_relaxed);
  SetChannelMode(ch, len > 0 ? static_cast<int>(LooperMode::PLAY)
                             : static_cast<int>(LooperMode::STOPPED));
  ReleaseGridIfEmpty();
  UpdateChannelStrip(idx);
}

// Silences one track without touching anything else it owns: the loop keeps
// running in the callback, the fader keeps its decibels, the take keeps its
// place on the grid. On the unit this does not exist - a track goes silent by
// pulling its fader down, which also throws the level away when it comes back.
void ChannelMute(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  const int next = ch.mute.load(std::memory_order_relaxed) ? 0 : 1;
  // The hand that silenced a track is part of the arrangement as much as the
  // hand that started it, so the sequence keeps it with the same care.
  SeqCapture(ch, kSeqMute, next);
  ch.mute.store(next, std::memory_order_relaxed);
  UpdateChannelStrip(idx);
}

// ------------------------------------------------- the round track button
// The unit puts one round [play/record] button and one fader on every track and
// does everything else with the global buttons, so the strip does the same.

// The one press of the button walks the modes in the order Rec:Rec Action
// picked; an arrested track plays its phrase and an empty one records.
void ChannelCycle(int idx)
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  if (idx < 0 || idx >= n) return;
  MixerChannel& ch = g_mixer.ch[idx];
  const int pending = ch.pendingMode.load(std::memory_order_acquire);
  // A take still waiting on the count-in or on the quantize grid is dropped by
  // the same press that would have moved the track to the next mode.
  if (pending == static_cast<int>(LooperMode::REC)) { ChannelRec(idx); return; }
  if (pending == static_cast<int>(LooperMode::OVERDUB)) { ChannelOverdub(idx); return; }

  const int mode = ch.mode.load(std::memory_order_acquire);
  if (mode == static_cast<int>(LooperMode::REC)) {
    ChannelRec(idx);          // the take closes on the press point and loops
    if (g_recAction.load(std::memory_order_relaxed) == kRecActionOverdub &&
        ch.mode.load(std::memory_order_acquire) == static_cast<int>(LooperMode::PLAY))
      ChannelOverdub(idx);    // registrazione -> sovraincisione
    return;
  }
  if (mode == static_cast<int>(LooperMode::PLAY) ||
      mode == static_cast<int>(LooperMode::OVERDUB)) {
    ChannelOverdub(idx);      // the two play modes toggle each other
    return;
  }
  if (ch.length.load(std::memory_order_relaxed) > 0) ChannelPlay(idx);
  else ChannelRec(idx);
}

// Repaints every round button, which is how the blink reaches the screen.
void InvalidateTrackButtons()
{
  const int n = g_mixer.count.load(std::memory_order_acquire);
  for (int i = 0; i < n && i < kMaxMixerChannels; ++i)
    if (g_mixer.ch[i].btn) InvalidateRect(g_mixer.ch[i].btn, nullptr, FALSE);
}

// The LED of the button, in the colours the unit prints in its legend:
// rosso registrazione, giallo sovraincisione, verde riproduzione, spento
// arrestato. They come from the machine and not from the suit, so the same three
// roles are used in every theme.
rn::Rgb TrackLedColor(int led)
{
  switch (led) {
    case 1: return g_pal.default_color_01;
    case 2: return g_pal.pattern_default_font_volume;
    case 3: return g_pal.slider;
    default: return g_pal.stand_by_selection_back;
  }
}

LRESULT CALLBACK TrackButtonProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  const int idx = GetDlgCtrlID(h) - IDC_CH_BTN_BASE;
  const bool valid = idx >= 0 && idx < kMaxMixerChannels;
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                       // WM_PAINT covers the whole area
    case WM_LBUTTONDOWN: {
      if (!valid) return 0;
      SetCapture(h);
      // The unit reacts on the press: this button only moves the track to the
      // next mode, the erase gesture belongs to [stop].
      ChannelCycle(idx);
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    }
    case WM_LBUTTONUP:
      if (GetCapture() == h) ReleaseCapture();
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);
      FillRect(dc, &rc, RBrush(SurfaceBehind(h)));

      int led = 0;
      int blink = 0;
      if (valid) {
        led = g_mixer.ch[idx].led;
        blink = g_mixer.ch[idx].blink;
      }
      rn::Rgb col = TrackLedColor(led);
      // Both blinks are green: an undo waiting, or a stop still running out.
      if (blink) col = g_blinkOn ? TrackLedColor(3) : TrackLedColor(0);

      const int d = ((rc.right < rc.bottom ? rc.right : rc.bottom) - 6) & ~1;
      const int left = (rc.right - d) / 2;
      const int top = (rc.bottom - d) / 2;
      const rn::Edges edge = rn::ButtonBevel(col);
      HGDIOBJ oldBrush = SelectObject(dc, RBrush(col));
      HGDIOBJ oldPen = SelectObject(dc, RPen(edge.bottom, 1));
      Ellipse(dc, left, top, left + d, top + d);
      // The light side of the same relief, as an inner ring: GDI gives a shape one
      // pen only, so the highlight is drawn as its own ellipse.
      SelectObject(dc, RPen(edge.top, 1));
      SelectObject(dc, GetStockObject(NULL_BRUSH));
      Ellipse(dc, left + 1, top + 1, left + d, top + d);

      // The play/record marking printed on the button of the unit.
      SelectObject(dc, GetStockObject(NULL_PEN));
      SelectObject(dc, RBrush(rn::BestTextOn(col)));
      const int cx = left + d / 2;
      const int cy = top + d / 2;
      const int t = d / 5;
      POINT tri[3] = { { cx - t, cy - t }, { cx - t, cy + t }, { cx - t / 3, cy } };
      Polygon(dc, tri, 3);
      const int r = d / 11;
      const int dotx = cx + t / 2;
      Ellipse(dc, dotx - r, cy - r, dotx + r, cy + r);

      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    case WM_GETDLGCODE:
      return DLGC_BUTTON;
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

// The square [stop] button of the track: a press arrests it, following
// Track:Stop Mode, and holding it for two seconds erases the phrase, which is
// the gesture the unit prints next to the button.
LRESULT CALLBACK StopButtonProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  const int idx = GetDlgCtrlID(h) - IDC_CH_STOP_BASE;
  const bool valid = idx >= 0 && idx < kMaxMixerChannels;
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                       // WM_PAINT covers the whole area
    case WM_LBUTTONDOWN: {
      if (!valid) return 0;
      SetCapture(h);
      // The unit reacts on the press, so the track stops here and the erase
      // gesture only has to survive two seconds with the same finger down.
      SetTimer(h, 1, kHoldClearMs, nullptr);
      ChannelStop(idx);
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    }
    case WM_LBUTTONUP:
      KillTimer(h, 1);
      if (GetCapture() == h) ReleaseCapture();
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    case WM_TIMER:
      KillTimer(h, 1);                // the erase happens once per hold
      ChannelClear(idx);
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);
      FillRect(dc, &rc, RBrush(SurfaceBehind(h)));

      const int inset = 2;
      RECT body{inset, inset, rc.right - inset, rc.bottom - inset};
      rn::Rgb face = rn::control_default(g_pal);
      if (GetCapture() == h) face = rn::Pressed(face);
      const rn::Edges edge = rn::ButtonBevel(face);
      HGDIOBJ oldBrush = SelectObject(dc, RBrush(face));
      HGDIOBJ oldPen = SelectObject(dc, RPen(edge.bottom, 1));
      RoundRect(dc, body.left, body.top, body.right, body.bottom, 6, 6);
      SelectObject(dc, RPen(edge.top, 1));
      SelectObject(dc, GetStockObject(NULL_BRUSH));
      RoundRect(dc, body.left + 1, body.top + 1, body.right, body.bottom, 6, 6);

      // The square printed on the button of the unit.
      SelectObject(dc, GetStockObject(NULL_PEN));
      SelectObject(dc, RBrush(rn::BestTextOn(face)));
      const int s = ((rc.right < rc.bottom ? rc.right : rc.bottom) - inset * 2) / 3;
      const int cx = (rc.left + rc.right) / 2;
      const int cy = (rc.top + rc.bottom) / 2;
      Rectangle(dc, cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2);

      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    case WM_GETDLGCODE:
      return DLGC_BUTTON;
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

// Draws the hook of the undo button: an open ring walking counterclockwise from
// the lower left up to the top, where the head points back. Sampled by hand
// instead of with Arc() because the sweep direction of that call is not worth
// guessing at.
void PaintUndoGlyph(HDC dc, int cx, int cy, int r, rn::Rgb ink)
{
  const double kPi = 3.14159265358979323846;
  POINT ring[10];
  for (int i = 0; i < 10; ++i) {
    const double a = (135.0 - 25.0 * i) * kPi / 180.0;
    ring[i].x = cx + static_cast<long>(std::lround(r * std::cos(a)));
    ring[i].y = cy + static_cast<long>(std::lround(r * std::sin(a)));
  }
  HGDIOBJ old = SelectObject(dc, RPen(ink, 2));
  Polyline(dc, ring, 10);
  SelectObject(dc, old);

  const POINT head[3] = { { ring[9].x - 4, ring[9].y },
                          { ring[9].x + 1, ring[9].y - 3 },
                          { ring[9].x + 1, ring[9].y + 3 } };
  old = SelectObject(dc, RBrush(ink));
  SelectObject(dc, GetStockObject(NULL_PEN));
  Polygon(dc, head, 3);
  SelectObject(dc, old);
}

// The undo button of one track. The unit routes the history through its global
// selector, where the player has to arm the machine and then pick the track;
// here the correction of a mistake sits on the track it belongs to. A channel
// with nothing to step back to is drawn at rest.
LRESULT CALLBACK UndoButtonProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  const int idx = GetDlgCtrlID(h) - IDC_CH_UNDO_BASE;
  const bool valid = idx >= 0 && idx < kMaxMixerChannels;
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                       // WM_PAINT covers the whole area
    case WM_LBUTTONDOWN: {
      if (!valid) return 0;
      SetCapture(h);
      ChannelUndo(idx);
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    }
    case WM_LBUTTONUP:
      if (GetCapture() == h) ReleaseCapture();
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);
      FillRect(dc, &rc, RBrush(SurfaceBehind(h)));

      const int ready = valid ? g_mixer.ch[idx].undoReady : 0;
      const int inset = 1;
      RECT body{inset, inset, rc.right - inset, rc.bottom - inset};
      // A step back that exists is a control; one that does not is the same
      // control sunk into the strip, which is how the kit marks a dead value.
      rn::Rgb face = rn::control_default(g_pal);
      if (!ready) face = rn::Disabled(face);
      else if (GetCapture() == h) face = rn::Pressed(face);
      const rn::Edges edge = rn::ButtonBevel(face);
      HGDIOBJ oldBrush = SelectObject(dc, RBrush(face));
      HGDIOBJ oldPen = SelectObject(dc, RPen(edge.bottom, 1));
      RoundRect(dc, body.left, body.top, body.right, body.bottom, 6, 6);
      SelectObject(dc, RPen(edge.top, 1));
      SelectObject(dc, GetStockObject(NULL_BRUSH));
      RoundRect(dc, body.left + 1, body.top + 1, body.right, body.bottom, 6, 6);
      PaintUndoGlyph(dc, (rc.left + rc.right) / 2, (rc.top + rc.bottom) / 2, 6,
                     ready ? rn::text_on_control(g_pal)
                           : rn::Disabled(rn::text_on_control(g_pal)));

      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    case WM_GETDLGCODE:
      return DLGC_BUTTON;
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

LRESULT CALLBACK MuteButtonProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  const int idx = GetDlgCtrlID(h) - IDC_CH_MUTE_BASE;
  const bool valid = idx >= 0 && idx < kMaxMixerChannels;
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                       // WM_PAINT covers the whole area
    case WM_LBUTTONDOWN: {
      if (!valid) return 0;
      SetCapture(h);
      ChannelMute(idx);
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    }
    case WM_LBUTTONUP:
      if (GetCapture() == h) ReleaseCapture();
      InvalidateRect(h, nullptr, FALSE);
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);
      FillRect(dc, &rc, RBrush(SurfaceBehind(h)));

      const int muted = valid ? g_mixer.ch[idx].muteShown : 0;
      const int inset = 1;
      RECT body{inset, inset, rc.right - inset, rc.bottom - inset};
      // A track that is silent is the kit's armed look, the one the metronome and
      // the group-start keys already wear: the button stays down while it is on.
      rn::Rgb face = muted ? rn::control_selected(g_pal) : rn::control_default(g_pal);
      if (GetCapture() == h) face = rn::Pressed(face);
      const rn::Edges edge = rn::ButtonBevel(face);
      HGDIOBJ oldBrush = SelectObject(dc, RBrush(face));
      HGDIOBJ oldPen = SelectObject(dc, RPen(edge.bottom, 1));
      RoundRect(dc, body.left, body.top, body.right, body.bottom, 6, 6);
      SelectObject(dc, RPen(edge.top, 1));
      SelectObject(dc, GetStockObject(NULL_BRUSH));
      RoundRect(dc, body.left + 1, body.top + 1, body.right, body.bottom, 6, 6);

      const rn::Rgb ink = muted ? rn::text_on_accent(g_pal) : rn::text_on_control(g_pal);
      HGDIOBJ oldFont = SelectObject(dc, ControlFont(h));
      const int prevBk = SetBkMode(dc, TRANSPARENT);
      SetTextColor(dc, Cr(ink));
      DrawTextA(dc, "M", -1, &rc, DT_CENTER | DT_SINGLELINE | DT_VCENTER);
      SetBkMode(dc, prevBk);

      SelectObject(dc, oldFont);
      SelectObject(dc, oldBrush);
      SelectObject(dc, oldPen);
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    case WM_GETDLGCODE:
      return DLGC_BUTTON;
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

// Three short lines in the middle of the grab band: the band is not a control, it is
// the edge of the panel, and it says so the way the kit says everything - a shape,
// not a word.
void PaintDockGrip(HDC dc, const RECT& rc)
{
  RECT band{rc.left, rc.top, rc.right, rc.top + kDockSplitter};
  FillRect(dc, &band, RBrush(rn::surface_chrome_alt(g_pal)));
  HGDIOBJ old = SelectObject(dc, RPen(rn::text_muted(g_pal), 1));
  const int cx = (rc.left + rc.right) / 2;
  for (int i = -1; i <= 1; ++i)
    for (int row = 0; row < 2; ++row) {
      const int x = cx + i * 16, y = band.top + 2 + row * 2;
      MoveToEx(dc, x - 6, y, nullptr);
      LineTo(dc, x + 7, y);
    }
  SelectObject(dc, old);
}

LRESULT CALLBACK DockProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_ERASEBKGND:
      return 1;                        // WM_PAINT covers the whole area
    case WM_PAINT: {
      PAINTSTRUCT ps{};
      HDC win = BeginPaint(h, &ps);
      Offscreen buf(h, win);
      HDC dc = buf.dc();
      RECT rc{};
      GetClientRect(h, &rc);
      FillRect(dc, &rc, RBrush(rn::surface_base(g_pal)));
      PaintDockGrip(dc, rc);
      buf.Present();
      EndPaint(h, &ps);
      return 0;
    }
    case WM_SIZE: {
      const int width = LOWORD(l), height = HIWORD(l);
      if (height <= 0) return 0;
      MoveWindow(GetDlgItem(h, IDC_ST_DOCK_FRAME), 0, kDockSplitter, width,
                 height - kDockSplitter, TRUE);
      const int row = kDockSplitter + kDockCaption + kDockKeyGap;
      MoveWindow(GetDlgItem(h, IDC_BTN_SEQ_ARM), 10, row, 96, kDockKeyRow, TRUE);
      MoveWindow(GetDlgItem(h, IDC_BTN_SEQ_PLAY), 114, row, 104, kDockKeyRow, TRUE);
      const int textW = width - 228 - 12 > 60 ? width - 228 - 12 : 60;
      MoveWindow(GetDlgItem(h, IDC_ST_SEQ), 228, row + (kDockKeyRow - kTextRow) / 2, textW,
                 kTextRow, TRUE);
      return 0;
    }
    case WM_SETCURSOR:
      // The band is worth a cursor of its own: the hand has to know it found the edge
      // before it pulls, not after.
      if (LOWORD(l) == HTCLIENT) {
        POINT pt{};
        GetCursorPos(&pt);
        ScreenToClient(h, &pt);
        if (pt.y < kDockSplitter) {
          SetCursor(LoadCursor(nullptr, IDC_SIZENS));
          return 1;
        }
      }
      return DefWindowProcA(h, m, w, l);
    case WM_LBUTTONDOWN: {
      POINT sp{};
      GetCursorPos(&sp);
      POINT pt = sp;
      ScreenToClient(h, &pt);
      if (pt.y >= kDockSplitter) return DefWindowProcA(h, m, w, l);
      g_dockDrag = true;
      g_dockDragY = sp.y;
      g_dockDragBand = g_dockHeight;
      RECT wr{};
      GetWindowRect(g_main, &wr);
      g_dockDragWin = wr.bottom - wr.top;
      SetCapture(h);
      return 0;
    }
    case WM_MOUSEMOVE: {
      if (!g_dockDrag || GetCapture() != h) return 0;
      POINT sp{};
      GetCursorPos(&sp);
      RECT wr{};
      GetWindowRect(g_main, &wr);
      const int dy = static_cast<int>(sp.y) - g_dockDragY;
      int band = Clamp(g_dockDragBand + dy, kDockHeightMin, kDockHeightMax);
      int winH = g_dockDragWin + (band - g_dockDragBand);
      HMONITOR mon = MonitorFromWindow(g_main, MONITOR_DEFAULTTONEAREST);
      MONITORINFO mi{};
      mi.cbSize = sizeof(mi);
      if (GetMonitorInfo(mon, &mi) && winH > mi.rcWork.bottom - wr.top)
        winH = mi.rcWork.bottom - wr.top;   // the bottom stops at the screen, not before it
      if (band == g_dockHeight && winH == wr.bottom - wr.top) return 0;
      g_dockHeight = band;
      SetWindowPos(g_main, nullptr, 0, 0, wr.right - wr.left, winH, SWP_NOMOVE | SWP_NOZORDER);
      // The screen owns the bottom edge: when it stops the window, the band takes what
      // the window actually got rather than what the hand asked for.
      RECT cl{};
      GetClientRect(g_main, &cl);
      ApplyWindowHeight(static_cast<int>(cl.bottom));
      return 0;
    }
    case WM_LBUTTONUP:
      if (!g_dockDrag) return DefWindowProcA(h, m, w, l);
      g_dockDrag = false;
      if (GetCapture() == h) ReleaseCapture();
      return 0;
    case WM_LBUTTONDBLCLK: {
      POINT sp{};
      GetCursorPos(&sp);
      POINT pt = sp;
      ScreenToClient(h, &pt);
      if (pt.y >= kDockSplitter) return DefWindowProcA(h, m, w, l);
      SetDockOpen(false);   // the same gesture that opens a dock closes it back
      return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:
      return reinterpret_cast<LRESULT>(
          ThemeColor(reinterpret_cast<HWND>(l), reinterpret_cast<HDC>(w)));
    case WM_COMMAND:
      // The keys belong to the sequencer, and the sequencer answers to the main
      // window: the band only passes the note along.
      return SendMessageW(g_main, WM_COMMAND, w, l);
    case WM_DESTROY:
      if (g_dock == h) g_dock = nullptr;
      return 0;
    default:
      return DefWindowProcA(h, m, w, l);
  }
}

// Resolves a key into the channel it belongs to and the action it stands for.
bool TrackKeyFor(WPARAM key, int& idx, int& action)
{
  for (int r = 0; r < 4; ++r)
    for (int c = 0; c < kMaxMixerChannels; ++c)
      if (key == static_cast<WPARAM>(kTrackKeys[r][c])) {
        idx = c;
        action = r;
        return true;
      }
  return false;
}

// The keys of the mixer: one column of four per track, all eight already on
// the desk. A key held down is one press: the unit's buttons do not run through
// the modes on their own either.
bool HandleTrackKey(WPARAM key, LPARAM lparam)
{
  if (lparam & 0x40000000) return false;        // auto-repeat
  int idx = 0, action = 0;
  if (!TrackKeyFor(key, idx, action)) return false;
  if (idx >= g_mixer.count.load(std::memory_order_acquire)) return true;
  switch (action) {
    case kKeyCycle: ChannelCycle(idx); break;
    case kKeyStop:  ChannelStop(idx);  break;
    case kKeyUndo:  ChannelUndo(idx);  break;
    case kKeyMute:  ChannelMute(idx);  break;
  }
  return true;
}

// ------------------------------------------------------- project export/import
// "Esporta progetto" writes a folder-based project: project.json with the
// full audio settings, one 24-bit FLAC per recorded loop in audio\, and an
// icon.ico + desktop.ini pair that gives the folder its own icon in Explorer.
// "Importa progetto" reads the same folder back: settings, channels and loops.
// FLAC is encoded/decoded by Media Foundation, so no external codec is needed.

constexpr int kIconRawResource    = 101;  // .ico bytes embedded by app.rc
constexpr int kIconWindowResource = 102;  // window/taskbar icon resource

// WAVE_FORMAT_FLAC (0xF1AC) as a media subtype, declared locally so the code
// does not depend on an SDK header vintage that defines MFAudioFormat_FLAC.
const GUID kFlacSubtype = {0x0000F1AC, 0x0000, 0x0010,
                           {0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71}};

// Minimal JSON string escaping for the values written into project.json.
std::string JsonEscape(const std::string& in)
{
  std::string out;
  out.reserve(in.size() + 8);
  for (unsigned char c : in) {
    switch (c) {
      case '"':  out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\b': out += "\\b";  break;
      case '\f': out += "\\f";  break;
      case '\n': out += "\\n";  break;
      case '\r': out += "\\r";  break;
      case '\t': out += "\\t";  break;
      default:
        if (c < 0x20) {
          char esc[8];
          std::sprintf(esc, "\\u%04x", c);
          out += esc;
        } else {
          out += static_cast<char>(c);
        }
    }
  }
  return out;
}

// Creates or truncates a file and writes the whole buffer.
bool WriteAllBytes(const std::wstring& path, const void* data, size_t size)
{
  HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                         CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;
  DWORD written = 0;
  const bool ok = size == 0 ||
                  (WriteFile(f, data, static_cast<DWORD>(size), &written, nullptr) &&
                   written == size);
  CloseHandle(f);
  return ok;
}

// Encodes one mono loop as 24-bit FLAC through the Media Foundation sink writer.
bool WriteFlacFile(const std::wstring& path, const float* data, unsigned frames,
                   unsigned sampleRate)
{
  if (!g_mfReady || !data || frames == 0 || sampleRate == 0) return false;

  IMFAttributes* attrs = nullptr;
  if (FAILED(MFCreateAttributes(&attrs, 1))) return false;
  attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, FALSE);

  IMFSinkWriter* writer = nullptr;
  HRESULT hr = MFCreateSinkWriterFromURL(path.c_str(), nullptr, attrs, &writer);
  attrs->Release();
  if (FAILED(hr)) return false;

  IMFMediaType* out = nullptr;
  MFCreateMediaType(&out);
  out->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
  out->SetGUID(MF_MT_SUBTYPE, kFlacSubtype);
  out->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 1);
  out->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sampleRate);
  out->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 24);

  DWORD stream = 0;
  hr = writer->AddStream(out, &stream);
  out->Release();
  if (FAILED(hr)) { writer->Release(); return false; }

  // 24-bit PCM input, mono: 3 bytes per frame.
  IMFMediaType* in = nullptr;
  MFCreateMediaType(&in);
  in->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
  in->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
  in->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, 1);
  in->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, sampleRate);
  in->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 24);
  in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 3);
  in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, sampleRate * 3);
  hr = writer->SetInputMediaType(stream, in, nullptr);
  in->Release();
  if (FAILED(hr)) { writer->Release(); return false; }

  hr = writer->BeginWriting();
  if (FAILED(hr)) { writer->Release(); return false; }

  const unsigned blockFrames = 4096;
  std::vector<unsigned char> pcm(static_cast<size_t>(blockFrames) * 3);
  bool ok = true;

  for (unsigned start = 0; start < frames && ok; start += blockFrames) {
    const unsigned n = (frames - start < blockFrames) ? frames - start : blockFrames;
    for (unsigned i = 0; i < n; ++i)
      WriteSample(&pcm[i * 3], ASIOSTInt24LSB, data[start + i]);

    const DWORD bytes = n * 3;
    IMFMediaBuffer* buf = nullptr;
    IMFSample* sample = nullptr;
    BYTE* dst = nullptr;
    if (FAILED(MFCreateMemoryBuffer(bytes, &buf)) || !buf ||
        FAILED(MFCreateSample(&sample)) || !sample) {
      if (buf) buf->Release();
      if (sample) sample->Release();
      ok = false;
      break;
    }
    buf->Lock(&dst, nullptr, nullptr);
    std::memcpy(dst, pcm.data(), bytes);
    buf->Unlock();
    buf->SetCurrentLength(bytes);

    sample->AddBuffer(buf);
    sample->SetSampleTime(static_cast<LONGLONG>(start) * 10000000 / sampleRate);
    sample->SetSampleDuration(static_cast<LONGLONG>(n) * 10000000 / sampleRate);
    hr = writer->WriteSample(stream, sample);
    sample->Release();
    buf->Release();
    if (FAILED(hr)) ok = false;
  }

  if (ok) hr = writer->Finalize();
  writer->Release();
  return ok && SUCCEEDED(hr);
}

// True when the directory exists and holds no entries besides . and ..
bool IsFolderEmptyW(const std::wstring& dir)
{
  WIN32_FIND_DATAW fd{};
  HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
  if (h == INVALID_HANDLE_VALUE) return false;
  bool empty = true;
  do {
    if (std::wcscmp(fd.cFileName, L".") != 0 &&
        std::wcscmp(fd.cFileName, L"..") != 0) {
      empty = false;
      break;
    }
  } while (FindNextFileW(h, &fd));
  FindClose(h);
  return empty;
}

// Shows the classic folder picker; returns an empty string on cancel.
std::wstring PickFolder(HWND parent, const wchar_t* title)
{
  BROWSEINFOW bi{};
  bi.hwndOwner = parent;
  bi.lpszTitle = title;
  bi.ulFlags   = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
  LPITEMIDLIST item = SHBrowseForFolderW(&bi);
  if (!item) return std::wstring();

  wchar_t picked[MAX_PATH] = {};
  const bool ok = SHGetPathFromIDListW(item, picked) != FALSE;
  CoTaskMemFree(item);
  if (!ok) return std::wstring();

  std::wstring dir = picked;
  while (!dir.empty() && (dir.back() == L'\\' || dir.back() == L'/'))
    dir.pop_back();
  return dir;
}

const char* ModeName(int mode)
{
  switch (static_cast<LooperMode>(mode)) {
    case LooperMode::REC:     return "rec";
    case LooperMode::PLAY:    return "play";
    case LooperMode::OVERDUB: return "overdub";
    default:                  return "stopped";
  }
}

// Picks an empty folder and dumps the whole session into it.
void ExportProject(HWND parent)
{
  const std::wstring base =
      PickFolder(parent, L"Scegli una cartella vuota per il progetto");
  if (base.empty()) return;

  if (!IsFolderEmptyW(base)) {
    MessageBoxW(parent,
                L"La cartella scelta non è vuota.\nCrea una cartella nuova per il progetto.",
                L"CindyLooper", MB_ICONINFORMATION);
    return;
  }

  HCURSOR previous = SetCursor(LoadCursor(nullptr, IDC_WAIT));

  // Freeze the audio thread: after StopStream the loop buffers are stable and
  // can be read from the UI thread without racing the callback.
  const bool wasStreaming = g_drv.started;
  if (wasStreaming) {
    StopStream();
    UpdateToggleText();
    UpdateStatus();
  }

  const int n = g_mixer.count.load(std::memory_order_acquire);
  double streamRate = g_drv.srCurrent.load();
  if (streamRate <= 0.0) streamRate = g_drv.srWanted > 0.0 ? g_drv.srWanted : 48000.0;

  bool ok = true;
  const std::wstring audioDir = base + L"\\audio";
  if (!CreateDirectoryW(audioDir.c_str(), nullptr) &&
      GetLastError() != ERROR_ALREADY_EXISTS)
    ok = false;

  // Folder icon: copy the exact .ico bytes embedded in the executable.
  bool iconOk = false;
  {
    HRSRC res = FindResourceA(g_hInst, MAKEINTRESOURCEA(kIconRawResource), RT_RCDATA);
    HGLOBAL mem = res ? LoadResource(g_hInst, res) : nullptr;
    const void* bytes = mem ? LockResource(mem) : nullptr;
    const DWORD size = res ? SizeofResource(g_hInst, res) : 0;
    iconOk = bytes && size > 0 &&
             WriteAllBytes(base + L"\\icon.ico", bytes, size);
    if (!iconOk) ok = false;
  }

  std::string channelsJson;
  unsigned loopCount = 0;

  for (int c = 0; c < n; ++c) {
    MixerChannel& ch = g_mixer.ch[c];
    const float* data = ch.data.load(std::memory_order_acquire);
    unsigned frames = ch.length.load(std::memory_order_relaxed);
    const unsigned capacity = ch.maxFrames.load(std::memory_order_relaxed);
    if (frames > capacity) frames = capacity;
    const bool hasLoop = data && frames > 0;

    double rate = ch.recordRate.load(std::memory_order_relaxed);
    if (rate <= 0.0) rate = streamRate;
    if (rate <= 0.0) rate = 48000.0;

    char fileJson[48] = "null";
    if (hasLoop) {
      char rel[32];
      std::sprintf(rel, "audio/ch%02d.flac", c + 1);
      std::sprintf(fileJson, "\"%s\"", rel);

      wchar_t name[16];
      std::swprintf(name, 16, L"ch%02d.flac", c + 1);
      if (WriteFlacFile(audioDir + L"\\" + name, data, frames,
                        static_cast<unsigned>(rate + 0.5)))
        ++loopCount;
      else
        ok = false;
    }

    char entry[640];
    const int measure = ch.measure.load(std::memory_order_relaxed);
    char measureText[16];
    if (measure == kMeasureAuto) std::strcpy(measureText, "AUTO");
    else if (measure == kMeasureFree) std::strcpy(measureText, "FREE");
    else std::sprintf(measureText, "%d", measure);
    const int stopMode = ch.stopMode.load(std::memory_order_relaxed);
    std::sprintf(entry,
                 "%s    {\"index\": %d, \"name\": \"Ch %d\", \"gain\": %.3f, "
                 "\"mute\": %d, \"mode\": \"%s\", \"loopFrames\": %u, "
                 "\"loopSeconds\": %.3f, \"sampleRate\": %.0f, "
                 "\"measures\": \"%s\", "
                 "\"startMode\": \"%s\", \"stopMode\": \"%s\", "
                 "\"reverse\": %d, \"oneShot\": %d, \"loopSync\": %d, "
                 "\"allStart\": %d, \"file\": %s}",
                 channelsJson.empty() ? "" : ",\n",
                 c + 1, c + 1,
                 ch.gain.load(std::memory_order_relaxed),
                 ch.mute.load(std::memory_order_relaxed) ? 1 : 0,
                 ModeName(ch.mode.load(std::memory_order_acquire)),
                 hasLoop ? frames : 0u,
                 hasLoop ? frames / rate : 0.0,
                 rate,
                 measureText,
                 ch.startMode.load(std::memory_order_relaxed) == kStartFadeIn
                     ? "fade-in" : "immediate",
                 stopMode == kStopFadeOut ? "fade-out"
                     : stopMode == kStopLoopEnd ? "loop-end" : "immediate",
                 ch.reverse.load(std::memory_order_relaxed) ? 1 : 0,
                 ch.oneShot.load(std::memory_order_relaxed) ? 1 : 0,
                 ch.loopSync.load(std::memory_order_relaxed) ? 1 : 0,
                 ch.allStart.load(std::memory_order_relaxed) ? 1 : 0,
                 fileJson);
    channelsJson += entry;
  }

  SYSTEMTIME st{};
  GetLocalTime(&st);
  char savedAt[32];
  std::sprintf(savedAt, "%04u-%02u-%02uT%02u:%02u:%02u",
               st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
  const long usedBuffer = g_drv.bufferSize ? g_drv.bufferSize : g_drv.bPref;

  std::string json;
  json += "{\n";
  json += "  \"format\": \"cindylooper-project\",\n";
  json += "  \"version\": 1,\n";
  json += "  \"app\": \"CindyLooper\",\n";
  char line[512];
  std::sprintf(line, "  \"savedAt\": \"%s\",\n", savedAt); json += line;
  json += "  \"audio\": {\n";
  std::sprintf(line, "    \"driver\": \"%s\",\n",
               JsonEscape(g_drv.name).c_str()); json += line;
  std::sprintf(line, "    \"driverVersion\": %ld,\n", g_drv.version); json += line;
  std::sprintf(line, "    \"sampleRate\": %.0f,\n", streamRate); json += line;
  std::sprintf(line, "    \"masterGain\": %.3f,\n",
               g_masterGain.load(std::memory_order_relaxed)); json += line;
  std::sprintf(line, "    \"requestedSampleRate\": %.0f,\n",
               g_drv.srWanted); json += line;
  std::sprintf(line, "    \"inputChannel\": %ld,\n", g_drv.inChannel); json += line;
  std::sprintf(line, "    \"outputChannel\": %ld,\n", g_drv.outChannel); json += line;
  std::sprintf(line, "    \"bufferSize\": %ld,\n", usedBuffer); json += line;
  std::sprintf(line, "    \"inputFormat\": \"%s\",\n",
               JsonEscape(FormatTypeName(g_drv.inType)).c_str()); json += line;
  std::sprintf(line, "    \"outputFormat\": \"%s\",\n",
               JsonEscape(FormatTypeName(g_drv.outType)).c_str()); json += line;
  std::sprintf(line, "    \"streaming\": %s\n", wasStreaming ? "true" : "false");
  json += line;
  json += "  },\n";
  json += "  \"timing\": {\n";
  std::sprintf(line, "    \"bpm\": %.2f,\n", g_tempo.load(std::memory_order_relaxed)); json += line;
  std::sprintf(line, "    \"beat\": \"%d/%d\",\n",
               g_beatNum.load(std::memory_order_relaxed),
               g_beatDen.load(std::memory_order_relaxed)); json += line;
  std::sprintf(line, "    \"loopMeasures\": %d,\n", g_loopLenPref); json += line;
  std::sprintf(line, "    \"quantize\": %d,\n", g_quantize.load(std::memory_order_relaxed)); json += line;
  std::sprintf(line, "    \"countInRec\": %d,\n", g_countInRec.load(std::memory_order_relaxed)); json += line;
  std::sprintf(line, "    \"countInPlay\": %d,\n", g_countInPlay.load(std::memory_order_relaxed)); json += line;
  std::sprintf(line, "    \"fadeMeasures\": %d\n", g_fadeMeasures.load(std::memory_order_relaxed)); json += line;
  json += "  },\n";
  json += "  \"channels\": [\n";
  json += channelsJson;
  json += "\n  ]\n";
  json += "}\n";

  if (!WriteAllBytes(base + L"\\project.json", json.data(), json.size())) ok = false;

  // desktop.ini must be UTF-16LE with BOM, hidden and system.
  const std::wstring iniPath = base + L"\\desktop.ini";
  const std::wstring ini = L"\uFEFF[.ShellClassInfo]\r\n"
                           L"IconResource=icon.ico,0\r\n"
                           L"InfoTip=Progetto CindyLooper\r\n";
  const bool iniOk = WriteAllBytes(iniPath, ini.data(),
                                   ini.size() * sizeof(wchar_t));
  if (!iniOk) ok = false;
  SetFileAttributesW(iniPath.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM);

  // The folder itself must be READONLY|SYSTEM for Explorer to honour
  // desktop.ini; notify the shell so the icon shows up immediately.
  if (iconOk && iniOk) {
    const DWORD attrs = GetFileAttributesW(base.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES)
      SetFileAttributesW(base.c_str(),
                         attrs | FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_SYSTEM);
    SHChangeNotify(SHCNE_UPDATEDIR, SHCNF_PATHW | SHCNF_FLUSH, base.c_str(), nullptr);
    SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_PATHW, base.c_str(), nullptr);
  }

  SetCursor(previous);
  UpdateStatus();

  if (ok) {
    wchar_t msg[MAX_PATH + 160];
    std::swprintf(msg, MAX_PATH + 160,
                  L"Progetto esportato in:\n%ls\n\nCanali: %d, loop FLAC: %u.%ls",
                  base.c_str(), n, loopCount,
                  wasStreaming ? L"\nLo streaming è stato fermato." : L"");
    MessageBoxW(parent, msg, L"CindyLooper", MB_ICONINFORMATION);
  } else {
    MessageBoxW(parent,
                L"Esportazione non riuscita (i file creati restano nella cartella).\n"
                L"Se ci sono loop, serve Media Foundation: Windows 10/11 la include.",
                L"CindyLooper", MB_ICONERROR);
  }
}

// ------------------------------------------------------------ project import

// Reads a whole file up to maxBytes into a byte vector.
bool ReadFileBytesW(const std::wstring& path, std::vector<unsigned char>& out,
                    size_t maxBytes)
{
  HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                         OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;

  LARGE_INTEGER size{};
  bool ok = GetFileSizeEx(f, &size) != FALSE && size.QuadPart >= 0 &&
            static_cast<unsigned long long>(size.QuadPart) <= maxBytes;
  if (ok) {
    out.resize(static_cast<size_t>(size.QuadPart));
    DWORD read = 0;
    ok = out.empty() ||
         (ReadFile(f, out.data(), static_cast<DWORD>(out.size()), &read, nullptr) &&
          read == out.size());
  }
  CloseHandle(f);
  return ok;
}

std::string ReadTextFileW(const std::wstring& path)
{
  std::vector<unsigned char> bytes;
  if (!ReadFileBytesW(path, bytes, 4u * 1024u * 1024u)) return std::string();
  return std::string(bytes.begin(), bytes.end());
}

std::wstring Utf8ToWide(const std::string& s)
{
  if (s.empty()) return std::wstring();
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(),
                                    static_cast<int>(s.size()), nullptr, 0);
  if (n <= 0) return std::wstring();
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
  return w;
}

// Rejects absolute paths, drive letters and ".." segments: only plain
// relative paths inside the project folder are allowed.
bool IsSafeRelativePath(const std::string& p)
{
  if (p.empty() || p.size() > 240) return false;
  if (p[0] == '/' || p[0] == '\\') return false;
  if (p.find(':') != std::string::npos) return false;

  size_t start = 0;
  for (;;) {
    const size_t sep = p.find_first_of("/\\", start);
    const size_t stop = (sep == std::string::npos) ? p.size() : sep;
    if (stop == start) return false;                       // empty segment
    if (stop - start == 2 && p[start] == '.' && p[start + 1] == '.')
      return false;
    if (sep == std::string::npos) return true;
    start = sep + 1;
  }
}

// Removes every strip and frees its loop buffer. Only call with the stream
// stopped: the audio callback must not see a buffer being freed.
void ResetMixer()
{
  g_mixer.count.store(0, std::memory_order_release);
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    MixerChannel& ch = g_mixer.ch[i];
    HWND controls[] = {ch.frame, ch.label, ch.btn, ch.stop, ch.undo,
                       ch.status, ch.slider, ch.meter};
    for (HWND w : controls)
      if (w) DestroyWindow(w);
    ch.frame = ch.label = ch.btn = ch.stop = ch.status = ch.slider = ch.meter = nullptr;
    ch.undo = nullptr;
    ch.led = 0;
    ch.blink = 0;
    ch.undoReady = 0;
    ch.muteShown = 0;

    // With the stream stopped no callback can see the buffers, so the live one
    // and every history snapshot can be released together.
    FreeHistory(ch.undoStack);
    delete[] ch.data.exchange(nullptr);
    ch.maxFrames.store(0, std::memory_order_relaxed);
    ch.length.store(0, std::memory_order_relaxed);
    ch.recordPos.store(0, std::memory_order_relaxed);
    ch.playPos.store(0, std::memory_order_relaxed);
    ch.recordRate.store(0.0, std::memory_order_relaxed);
    ch.peakMilli.store(0, std::memory_order_relaxed);
    ch.takeVersion.store(0, std::memory_order_relaxed);
    g_meterVal[i] = 0.0f;
    g_meterHold[i] = 0.0f;
    ch.mode.store(static_cast<int>(LooperMode::STOPPED), std::memory_order_relaxed);
    ch.gain.store(FaderGainAt(80), std::memory_order_relaxed);
    ch.mute.store(0, std::memory_order_relaxed);
    ch.measure.store(kMeasureFree, std::memory_order_relaxed);
    ch.recLimitFrames.store(0, std::memory_order_relaxed);
    ch.playFade.store(kUnity, std::memory_order_relaxed);
    ch.fadeStep.store(0, std::memory_order_relaxed);
    ch.pendingMode.store(-1, std::memory_order_release);
    ch.pendingAt.store(0, std::memory_order_relaxed);
    // Only the parked phrase end goes: the Track parameters belong to the slot
    // and come back with the prefs, like Start Mode.
    ch.stopAt.store(0, std::memory_order_relaxed);
    ch.fadingOut.store(0, std::memory_order_relaxed);
  }
  g_masterPeakMilli.store(0, std::memory_order_relaxed);
  ClearSessionGrid();
  // A reset erases the loops, so the story of how they were built has nothing
  // left to describe: the sequence goes with them instead of replaying states on
  // an empty mixer.
  SequencerClear();
  g_countInUntil.store(0, std::memory_order_relaxed);
  g_streamFrames.store(0, std::memory_order_relaxed);
  g_posOrigin.store(0, std::memory_order_relaxed);
  // The clock restarts with the session, so both click trains restart with it.
  g_click = ClickState{};
  g_meta = ClickState{};
  // A refused loop length is a note about a take that no longer exists.
  g_tempoOutOfRange.store(0, std::memory_order_relaxed);
  g_meterVal[kMasterMeterSlot] = 0.0f;
  g_meterHold[kMasterMeterSlot] = 0.0f;
}

// Converts one packed PCM sample (8/16/24/32 bit) to float in [-1, 1).
float PcmToFloat(const unsigned char* p, UINT32 bits)
{
  switch (bits) {
    case 8:
      return (static_cast<int>(p[0]) - 128) / 128.0f;
    case 16: {
      short v = 0; std::memcpy(&v, p, 2); return v / 32768.0f;
    }
    case 24: {
      int v = p[0] | (p[1] << 8) | (static_cast<signed char>(p[2]) << 16);
      return v / 8388608.0f;
    }
    case 32: {
      int v = 0; std::memcpy(&v, p, 4);
      return static_cast<float>(v / 2147483648.0);
    }
    default:
      return 0.0f;
  }
}

// Decodes a FLAC file to mono float samples through the source reader.
// Returns the file's own sample rate in nativeRate.
bool DecodeFlacToFloat(const std::wstring& path, std::vector<float>& out,
                       double& nativeRate)
{
  out.clear();
  nativeRate = 0.0;
  if (!g_mfReady) return false;

  IMFAttributes* attrs = nullptr;
  MFCreateAttributes(&attrs, 1);
  if (attrs) attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, FALSE);

  IMFSourceReader* reader = nullptr;
  HRESULT hr = MFCreateSourceReaderFromURL(path.c_str(), attrs, &reader);
  if (attrs) attrs->Release();
  if (FAILED(hr) || !reader) return false;

  // Prefer float32, fall back to PCM and finally to the decoder default.
  const GUID wanted[] = {MFAudioFormat_Float, MFAudioFormat_PCM};
  bool configured = false;
  for (const GUID& sub : wanted) {
    IMFMediaType* t = nullptr;
    if (FAILED(MFCreateMediaType(&t)) || !t) continue;
    t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    t->SetGUID(MF_MT_SUBTYPE, sub);
    hr = reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, nullptr, t);
    t->Release();
    if (SUCCEEDED(hr)) { configured = true; break; }
  }
  if (!configured &&
      SUCCEEDED(reader->SetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM,
                                            nullptr, nullptr)))
    configured = true;
  if (!configured) { reader->Release(); return false; }

  UINT32 rate = 0, channels = 1, bits = 16;
  GUID subtype{};
  auto readFormat = [&]() -> bool {
    IMFMediaType* cur = nullptr;
    if (FAILED(reader->GetCurrentMediaType(MF_SOURCE_READER_FIRST_AUDIO_STREAM, &cur)) || !cur)
      return false;
    const bool got =
        SUCCEEDED(cur->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate)) &&
        SUCCEEDED(cur->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels)) &&
        SUCCEEDED(cur->GetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, &bits)) &&
        SUCCEEDED(cur->GetGUID(MF_MT_SUBTYPE, &subtype));
    cur->Release();
    if (channels == 0) channels = 1;
    return got && rate > 0;
  };
  if (!readFormat()) { reader->Release(); return false; }

  bool isFloat = (subtype == MFAudioFormat_Float);
  size_t bytesPerSample = isFloat ? 4 : (bits + 7) / 8;
  if (bytesPerSample == 0 || bytesPerSample > 4) { reader->Release(); return false; }

  // Hard cap: project loops are at most kMaxLoopSeconds long.
  const size_t decodeCapFrames = 48000u * 60u;

  bool ok = true;
  for (;;) {
    DWORD flags = 0;
    IMFSample* sample = nullptr;
    hr = reader->ReadSample(MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0,
                            nullptr, &flags, nullptr, &sample);
    if (FAILED(hr)) { ok = false; break; }   // sample is null on failure
    if (flags & MF_SOURCE_READERF_ERROR) {
      if (sample) sample->Release();
      ok = false;
      break;
    }

    if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
      if (!readFormat()) { ok = false; break; }
      isFloat = (subtype == MFAudioFormat_Float);
      bytesPerSample = isFloat ? 4 : (bits + 7) / 8;
      if (bytesPerSample == 0 || bytesPerSample > 4) { ok = false; break; }
    }
    if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
      if (sample) sample->Release();
      break;
    }

    if (sample) {
      IMFMediaBuffer* buf = nullptr;
      if (SUCCEEDED(sample->ConvertToContiguousBuffer(&buf)) && buf) {
        BYTE* p = nullptr;
        DWORD len = 0;
        if (SUCCEEDED(buf->Lock(&p, nullptr, &len))) {
          const size_t frameBytes = bytesPerSample * channels;
          const size_t frames = frameBytes ? len / frameBytes : 0;
          const size_t room =
              out.size() < decodeCapFrames ? decodeCapFrames - out.size() : 0;
          const size_t n = frames < room ? frames : room;
          for (size_t i = 0; i < n; ++i) {
            const unsigned char* base = p + i * frameBytes;
            float acc = 0.0f;
            for (UINT32 c = 0; c < channels; ++c) {
              if (isFloat) {
                float v = 0.0f;
                std::memcpy(&v, base + c * 4, 4);
                acc += v;
              } else {
                acc += PcmToFloat(base + c * bytesPerSample, bits);
              }
            }
            out.push_back(acc / static_cast<float>(channels));
          }
          buf->Unlock();
        }
        buf->Release();
      }
      sample->Release();
    }
    if (out.size() >= decodeCapFrames) break;
  }

  reader->Release();
  nativeRate = ok ? static_cast<double>(rate) : 0.0;
  return ok && nativeRate > 0.0 && !out.empty();
}

// Linear-interpolation resampler: good enough for loop material.
void ResampleLinear(const std::vector<float>& in, double inRate, double outRate,
                    size_t maxFrames, std::vector<float>& out)
{
  out.clear();
  if (in.empty() || inRate <= 0.0 || outRate <= 0.0) return;

  if (std::fabs(inRate - outRate) < 0.01) {
    const size_t n = in.size() < maxFrames ? in.size() : maxFrames;
    out.assign(in.begin(), in.begin() + static_cast<std::ptrdiff_t>(n));
    return;
  }

  const double ratio = outRate / inRate;
  size_t n = static_cast<size_t>(static_cast<double>(in.size()) * ratio);
  if (n > maxFrames) n = maxFrames;
  out.resize(n);
  for (size_t i = 0; i < n; ++i) {
    const double pos = static_cast<double>(i) / ratio;
    const size_t i0 = static_cast<size_t>(pos);
    const double frac = pos - static_cast<double>(i0);
    const float a = in[i0];
    const float b = i0 + 1 < in.size() ? in[i0 + 1] : a;
    out[i] = static_cast<float>(a + (b - a) * frac);
  }
}

// Picks a project folder and replaces the current session with its content.
void ImportProject(HWND parent)
{
  const std::wstring base =
      PickFolder(parent, L"Scegli la cartella del progetto da importare");
  if (base.empty()) return;

  const std::string text = ReadTextFileW(base + L"\\project.json");
  if (text.empty()) {
    MessageBoxW(parent, L"La cartella non contiene un project.json leggibile.",
                L"CindyLooper", MB_ICONERROR);
    return;
  }
  json::Value root;
  if (!json::Parse(text, root) || root.type != json::Value::Type::Object) {
    MessageBoxW(parent, L"project.json non è un JSON valido.",
                L"CindyLooper", MB_ICONERROR);
    return;
  }
  const json::Value* format = root.Find("format");
  if (!format || format->type != json::Value::Type::String ||
      format->text != "cindylooper-project") {
    MessageBoxW(parent, L"Il file non è un progetto CindyLooper.",
                L"CindyLooper", MB_ICONERROR);
    return;
  }

  const int oldCount = g_mixer.count.load(std::memory_order_acquire);
  bool hasLoops = false;
  for (int i = 0; i < oldCount; ++i)
    if (g_mixer.ch[i].length.load(std::memory_order_relaxed) > 0) {
      hasLoops = true;
      break;
    }
  if (hasLoops &&
      MessageBoxW(parent,
                  L"L'import sostituisce i canali e i loop attuali.\nContinuare?",
                  L"CindyLooper", MB_ICONQUESTION | MB_YESNO) != IDYES)
    return;

  HCURSOR previous = SetCursor(LoadCursor(nullptr, IDC_WAIT));

  // Freeze the audio thread before touching any loop buffer.
  const bool wasStreaming = g_drv.started;
  if (wasStreaming) StopStream();

  std::wstring warning;

  // Audio settings from the project, applied only if the driver exists.
  const json::Value* audio = root.Find("audio");
  std::string driverName;
  double savedRate = 0.0, wantedRate = 0.0, masterGain = 1.0;
  long inCh = 0, outCh = 0, bufSize = 0;
  if (audio && audio->type == json::Value::Type::Object) {
    if (const json::Value* v = audio->Find("driver")) driverName = v->Str();
    if (const json::Value* v = audio->Find("sampleRate")) savedRate = v->Num();
    if (const json::Value* v = audio->Find("masterGain")) masterGain = v->Num();
    if (const json::Value* v = audio->Find("requestedSampleRate")) wantedRate = v->Num();
    if (const json::Value* v = audio->Find("inputChannel"))
      inCh = static_cast<long>(std::lround(v->Num()));
    if (const json::Value* v = audio->Find("outputChannel"))
      outCh = static_cast<long>(std::lround(v->Num()));
    if (const json::Value* v = audio->Find("bufferSize"))
      bufSize = static_cast<long>(std::lround(v->Num()));
  }

  if (!driverName.empty()) {
    if (DriverExists(EnumDrivers(), driverName)) {
      if ((g_drv.loaded && g_drv.name == driverName) ||
          LoadDriver(driverName, parent)) {
        if (wantedRate < 8000.0 || wantedRate > 384000.0) wantedRate = savedRate;
        if (wantedRate > 0.0) g_drv.srWanted = wantedRate;
        g_drv.inChannel = g_drv.numIn > 0 ? Clamp(inCh, 0L, g_drv.numIn - 1) : 0;
        g_drv.outChannel = g_drv.numOut > 0 ? Clamp(outCh, 0L, g_drv.numOut - 1) : 0;
        if (bufSize > 0) {
          long buf = bufSize;
          if (g_drv.bMin > 0 && buf < g_drv.bMin) buf = g_drv.bMin;
          if (g_drv.bMax > 0 && buf > g_drv.bMax) buf = g_drv.bMax;
          g_drv.bufferSize = buf;
        } else {
          g_drv.bufferSize = g_drv.bPref;
        }
        SaveSettings();
      }
    } else {
      warning += L"Driver \"" + Utf8ToWide(driverName) +
                 L"\" non trovato: impostazioni audio non applicate.\n";
    }
  }

  // Loops are resampled to the rate the stream will run at: the requested
  // rate when a driver is loaded, otherwise the project's recorded rate.
  double targetRate = g_drv.loaded ? g_drv.srWanted : savedRate;
  if (targetRate <= 0.0) targetRate = g_drv.srCurrent.load();
  if (targetRate <= 0.0) targetRate = 48000.0;

  const json::Value* chanList = root.Find("channels");
  int listed = 0;
  int wanted = 1;
  if (chanList && chanList->type == json::Value::Type::Array) {
    listed = static_cast<int>(chanList->items.size());
    wanted = listed;
  }
  if (wanted < 1) wanted = 1;
  if (wanted > kMaxMixerChannels) {
    warning += L"Canali oltre il limite di 8: gli extra sono ignorati.\n";
    wanted = kMaxMixerChannels;
  }

  ResetMixer();

  // The groove belongs to the project too: tempo, meter, grid, quantize and
  // the count-ins are restored before the strips are rebuilt.
  if (const json::Value* timing = root.Find("timing")) {
    if (timing->type == json::Value::Type::Object) {
      const double bpm = timing->Find("bpm") ? timing->Find("bpm")->Num() : 0.0;
      // A project saved with no tempo comes back with no tempo: the box is empty
      // and everything that needs a grid waits, exactly like a fresh session.
      g_tempo.store(bpm >= kTempoMin && bpm <= kTempoMax ? RoundTempo(bpm)
                                                        : 0.0,
                    std::memory_order_relaxed);
      g_tempoOutOfRange.store(0, std::memory_order_relaxed);

      if (const json::Value* v = timing->Find("beat")) {
        const std::string beat = v->Str();
        const size_t slash = beat.find('/');
        if (slash != std::string::npos) {
          const int num = std::atoi(beat.c_str());
          const int den = std::atoi(beat.c_str() + slash + 1);
          for (int i = 0; i < kNumBeats; ++i) {
            if (kBeats[i][0] == num && kBeats[i][1] == den) {
              g_beatNum.store(num, std::memory_order_relaxed);
              g_beatDen.store(den, std::memory_order_relaxed);
              break;
            }
          }
        }
      }

      const int measures =
          timing->Find("loopMeasures") ? static_cast<int>(timing->Find("loopMeasures")->Num()) : 0;
      if (measures >= 0 && measures <= kMaxGridMeasures) {
        g_loopLenPref = measures;
        g_gridMeasures.store(measures, std::memory_order_relaxed);
      }

      const int quantize =
          timing->Find("quantize") ? static_cast<int>(timing->Find("quantize")->Num()) : -1;
      if (quantize >= 0 && quantize <= 2) g_quantize.store(quantize, std::memory_order_relaxed);
      g_countInRec.store(timing->Find("countInRec") &&
                             timing->Find("countInRec")->Num() != 0.0
                         ? 1 : 0, std::memory_order_relaxed);
      g_countInPlay.store(timing->Find("countInPlay") &&
                              timing->Find("countInPlay")->Num() != 0.0
                          ? 1 : 0, std::memory_order_relaxed);
      if (timing->Find("fadeMeasures")) {
        const int f = static_cast<int>(timing->Find("fadeMeasures")->Num());
        for (int i = 0; i < kNumFadeMeasures; ++i)
          if (kFadeMeasures[i] == f)
            g_fadeMeasures.store(f, std::memory_order_relaxed);
      }

      if (g_gridMeasures.load(std::memory_order_relaxed) > 0)
        g_loopRate.store(targetRate, std::memory_order_relaxed);
      RecomputeSessionGrid();
      SaveTimingSettings();
    }
  }

  const float mg = static_cast<float>(Clamp(masterGain, 0.0, 1.0));
  g_masterGain.store(mg, std::memory_order_relaxed);
  if (g_masterSlider)
    SendMessageA(g_masterSlider, TBM_SETPOS, TRUE,
                 static_cast<LPARAM>(FaderPosForGain(mg)));

  int loadedLoops = 0;
  // Every strip comes back, empty ones included: the desk always has eight.
  for (int i = 0; i < kMaxMixerChannels; ++i) {
    CreateChannelControls(i);
    g_mixer.count.store(i + 1, std::memory_order_release);

    MixerChannel& ch = g_mixer.ch[i];
    const json::Value* entry =
        (chanList && i < listed && i < wanted) ? &chanList->items[i] : nullptr;

    double gain = 0.8;
    int muted = 0;
    std::string name;
    std::string relPath;
    if (entry && entry->type == json::Value::Type::Object) {
      if (const json::Value* v = entry->Find("gain")) gain = v->Num(0.8);
      if (const json::Value* v = entry->Find("mute")) muted = v->Num(0.0) != 0.0 ? 1 : 0;
      if (const json::Value* v = entry->Find("name")) name = v->Str();
      if (const json::Value* v = entry->Find("file")) relPath = v->Str();
      if (const json::Value* v = entry->Find("measures")) {
        // A project without the field means the factory state: FREE.
        int m = kMeasureFree;
        if (v->type == json::Value::Type::Number) {
          const int n = static_cast<int>(v->Num());
          if (n >= 1 && n <= kMaxGridMeasures) m = n;
        } else if (v->Str() == "FREE") {
          m = kMeasureFree;
        } else if (v->Str() == "AUTO") {
          m = kMeasureAuto;
        } else {
          const int n = std::atoi(v->Str().c_str());
          if (n >= 1 && n <= kMaxGridMeasures) m = n;
        }
        ch.measure.store(m, std::memory_order_relaxed);
        g_measurePref[i] = m;
      }
      if (const json::Value* v = entry->Find("startMode")) {
        const int sm = v->Str() == "fade-in" ? kStartFadeIn : kStartImmediate;
        ch.startMode.store(sm, std::memory_order_relaxed);
        g_startPref[i] = sm;
      }
      if (const json::Value* v = entry->Find("allStart")) {
        const int all = v->Num() != 0.0 ? 1 : 0;
        ch.allStart.store(all, std::memory_order_relaxed);
        g_allStartPref[i] = all;
      }
      if (const json::Value* v = entry->Find("stopMode")) {
        const std::string& s = v->Str();
        const int xm = s == "fade-out" ? kStopFadeOut
                     : s == "loop-end" ? kStopLoopEnd : kStopImmediate;
        ch.stopMode.store(xm, std::memory_order_relaxed);
        g_stopPref[i] = xm;
      }
      if (const json::Value* v = entry->Find("reverse")) {
        const int rv = v->Num() != 0.0 ? 1 : 0;
        ch.reverse.store(rv, std::memory_order_relaxed);
        g_reversePref[i] = rv;
      }
      if (const json::Value* v = entry->Find("oneShot")) {
        const int os = v->Num() != 0.0 ? 1 : 0;
        ch.oneShot.store(os, std::memory_order_relaxed);
        g_oneShotPref[i] = os;
        ch.stopAt.store(0, std::memory_order_relaxed);
      }
      // Absent in a project written before the parameter existed: the unit's
      // default, which is what those loops were recorded to follow.
      if (const json::Value* v = entry->Find("loopSync")) {
        const int sy = v->Num() != 0.0 ? 1 : 0;
        ch.loopSync.store(sy, std::memory_order_relaxed);
        g_loopSyncPref[i] = sy;
      }
    }

    const float g = static_cast<float>(Clamp(gain, 0.0, 1.0));
    ch.gain.store(g, std::memory_order_relaxed);
    ch.mute.store(muted, std::memory_order_relaxed);
    if (ch.slider)
      SendMessageA(ch.slider, TBM_SETPOS, TRUE,
                   static_cast<LPARAM>(FaderPosForGain(g)));
    if (ch.label && !name.empty()) SetWindowTextW(ch.label, Utf8ToWide(name).c_str());

    if (!relPath.empty()) {
      if (!IsSafeRelativePath(relPath)) {
        warning += L"Percorso loop non valido ignorato.\n";
      } else {
        std::wstring wrel = Utf8ToWide(relPath);
        for (wchar_t& c : wrel)
          if (c == L'/') c = L'\\';
        const std::wstring path = base + L"\\" + wrel;

        std::vector<float> decoded;
        double nativeRate = 0.0;
        if (!DecodeFlacToFloat(path, decoded, nativeRate)) {
          warning += L"Loop non decodificabile: " + wrel + L"\n";
        } else {
          std::vector<float> resampled;
          const size_t cap = static_cast<size_t>(targetRate * kMaxLoopSeconds);
          ResampleLinear(decoded, nativeRate, targetRate, cap, resampled);
          if (resampled.empty()) {
            warning += L"Loop vuoto: " + wrel + L"\n";
          } else if (!EnsureChannelBuffer(ch, targetRate)) {
            warning += L"Memoria insufficiente per il loop del canale " +
                       std::to_wstring(i + 1) + L".\n";
          } else {
            const unsigned n = static_cast<unsigned>(resampled.size());
            float* dst = ch.data.load(std::memory_order_relaxed);
            std::memcpy(dst, resampled.data(),
                        static_cast<size_t>(n) * sizeof(float));
            ch.length.store(n, std::memory_order_relaxed);
            ch.recordPos.store(n, std::memory_order_relaxed);
            ch.playPos.store(0, std::memory_order_relaxed);
            ch.recordRate.store(targetRate, std::memory_order_relaxed);
            ch.takeVersion.store(1, std::memory_order_relaxed);
            ch.mode.store(static_cast<int>(LooperMode::STOPPED),
                          std::memory_order_relaxed);
            ++loadedLoops;
            // The first imported loop carries the project timing over, so a new
            // recording on this machine matches the loops already loaded.
            ClaimLoopGrid(n, targetRate, TakeMeasures(ch));
          }
        }
      }
    }
    UpdateChannelStrip(i);
  }
  LayoutMainWindow();

  UpdateToggleText();
  UpdateStatus();
  if (g_opts && IsWindowVisible(g_opts)) UpdateInfo();
  UpdateChannelStrips();
  RefreshTimingControls();   // the project may have brought its own groove

  SetCursor(previous);

  std::wstring msg = L"Progetto importato.\nCanali: " + std::to_wstring(wanted) +
                     L", loop: " + std::to_wstring(loadedLoops) + L".";
  if (wasStreaming) msg += L"\nLo streaming è stato fermato.";
  if (!warning.empty()) msg += L"\n\n" + warning;
  MessageBoxW(parent, msg.c_str(), L"CindyLooper",
              warning.empty() ? MB_ICONINFORMATION : MB_ICONWARNING);
}

// ------------------------------------------------------------- window procs
// Window procedure for the options popup (controls, combos, refresh actions).
LRESULT CALLBACK OptProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_ERASEBKGND: {
      RECT rc;
      GetClientRect(h, &rc);
      FillRect(reinterpret_cast<HDC>(w), &rc, RBrush(rn::surface_base(g_pal)));
      return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:
      return reinterpret_cast<LRESULT>(
          ThemeColor(reinterpret_cast<HWND>(l), reinterpret_cast<HDC>(w)));
    case kMsgUnloadSelectedDriver:
      if (g_driverOpInProgress) return 0;
      g_driverOpInProgress = true;
      // Keep this path minimal: unload only, avoid re-enumeration/repopulation
      // while driver teardown is in progress.
      UnloadDriver();
      g_skipNextOptionsActivateRefresh = true;
      UpdateToggleText();
      UpdateStatus();
      UpdateInfo();
      g_driverOpInProgress = false;
      return 0;
    case WM_COMMAND: {
      int id = LOWORD(w), note = HIWORD(w);
      if (note == CBN_SELCHANGE && (g_driverOpInProgress || g_optionsUiSyncInProgress)) break;
      if (note != CBN_SELCHANGE) {
        if (id == IDC_BTN_REFRESH) {
          SafeRefreshOptions();
        }
        else if (id == IDC_BTN_OK) {
          ApplyOptionsFromDialog(h);
        }
        else if (id == IDC_BTN_CONTROL_PANEL) ShowAsioControlPanel();
        else if (id == IDC_BTN_ASIO4ALL) OfferAsio4AllInstall(h);
        else if (id == IDC_BTN_CLOSE) ShowWindow(h, SW_HIDE);
        break;
      }
      switch (id) {
        case IDC_CMB_DRIVER:
          // Staged, apply on OK.
          break;
        case IDC_CMB_IN:
          // Staged, apply on OK.
          break;
        case IDC_CMB_OUT:
          // Staged, apply on OK.
          break;
        case IDC_CMB_RATE: {
          // Staged, apply on OK.
          break;
        }
        case IDC_CMB_BUFFER:
          // Staged, apply on OK.
          break;
        case IDC_CMB_REFRESH:
          // Staged, apply on OK.
          break;
        case IDC_CMB_THEME:
          // Staged, apply on OK: the suit changes with the other choices.
          break;
      }
      break;
    }
    case WM_ACTIVATE:
      if (LOWORD(w) == WA_INACTIVE) {
        PopTips(h);   // la nota si sfila da sola, senza passarci sopra
        break;
      }
      // When window regains focus (e.g., after closing ASIO control panel),
      // refresh all controls in case driver settings changed
      if (LOWORD(w) != WA_INACTIVE && !g_driverOpInProgress) {
        if (g_skipNextOptionsActivateRefresh) {
          g_skipNextOptionsActivateRefresh = false;
          break;
        }
        SafeRefreshOptions();
      }
      break;
    case WM_CLOSE:
      ShowWindow(h, SW_HIDE);
      return 0;
  }
  return DefWindowProcA(h, m, w, l);
}

// ------------------------------------------------------------- self-update
// At startup a worker thread asks GitHub for the newest release. When that
// release is newer the UI asks the user; on yes another thread downloads the
// zip, checks the SHA-256 GitHub reports, unpacks it with the tar.exe that
// ships with Windows, renames the running image and copies the new one in its
// place. The freshly installed exe is then started in /update-wait mode: it
// waits for this process to die, deletes the leftover .old file and relaunches
// the program. Only system DLLs are used and nothing but the exe is replaced,
// so cindylooper.ini and exported projects always survive an update.

constexpr const char* kAppVersion = "0.4.2";
constexpr const char* kIniSectionUpdate = "Update";
constexpr const char* kReleaseUrl =
    "https://api.github.com/repos/andreottigiulio/cindylooper/releases/latest";
constexpr UINT kMsgUpdateFound = WM_APP + 131;      // lParam: ReleaseInfo*
constexpr UINT kMsgUpdateFailed = WM_APP + 132;     // lParam: std::wstring*
constexpr UINT kMsgUpdateInstalled = WM_APP + 133;

struct ReleaseInfo {
  std::string version;   // "0.3.0", no leading v
  std::string zipUrl;    // download url of the win64 zip asset
  std::string sha256;    // lowercase hex digest, empty when the API has none
};

// Compares dotted numeric versions; a leading v and any suffix are ignored.
int CompareVersions(const std::string& a, const std::string& b)
{
  long av[3] = {0, 0, 0}, bv[3] = {0, 0, 0};
  const std::string* src[2] = {&a, &b};
  long* dst[2] = {av, bv};
  for (int n = 0; n < 2; ++n) {
    const char* p = src[n]->c_str();
    if (*p == 'v' || *p == 'V') ++p;
    for (int i = 0; i < 3 && p && *p; ++i) {
      char* stop = nullptr;
      dst[n][i] = std::strtol(p, &stop, 10);
      p = (stop && *stop == '.') ? stop + 1 : nullptr;
    }
  }
  for (int i = 0; i < 3; ++i)
    if (av[i] != bv[i]) return av[i] < bv[i] ? -1 : 1;
  return 0;
}

// Fetches an HTTPS URL with the system WinINet stack: into memory when outBody
// is given, into a file when outFile is given. Redirects are followed.
bool HttpFetch(const std::string& url, std::string* outBody, const std::wstring* outFile)
{
  if (outBody) outBody->clear();
  const HINTERNET session = InternetOpenA("cindylooper", INTERNET_OPEN_TYPE_PRECONFIG,
                                          nullptr, nullptr, 0);
  if (!session) return false;

  DWORD timeout = 15000;
  InternetSetOptionA(session, INTERNET_OPTION_CONNECT_TIMEOUT, &timeout, sizeof(timeout));
  InternetSetOptionA(session, INTERNET_OPTION_SEND_TIMEOUT, &timeout, sizeof(timeout));
  InternetSetOptionA(session, INTERNET_OPTION_RECEIVE_TIMEOUT, &timeout, sizeof(timeout));

  const std::wstring wide = Utf8ToWide(url);
  const HINTERNET req = InternetOpenUrlW(session, wide.c_str(), nullptr, 0,
                                          INTERNET_FLAG_RELOAD | INTERNET_FLAG_SECURE |
                                          INTERNET_FLAG_NO_CACHE_WRITE, 0);
  bool ok = false;
  HANDLE file = INVALID_HANDLE_VALUE;
  if (req) {
    if (outFile) {
      file = CreateFileW(outFile->c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_NORMAL, nullptr);
      ok = file != INVALID_HANDLE_VALUE;
    } else {
      ok = true;
    }

    std::vector<char> buf(65536);
    DWORD read = 0;
    while (ok && InternetReadFile(req, buf.data(), static_cast<DWORD>(buf.size()), &read) &&
           read > 0) {
      if (outFile) {
        DWORD written = 0;
        ok = WriteFile(file, buf.data(), read, &written, nullptr) && written == read;
      } else {
        if (outBody->size() + read > (4u << 20)) { ok = false; break; }
        outBody->append(buf.data(), read);
      }
    }
    if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
    InternetCloseHandle(req);
  }
  InternetCloseHandle(session);
  return ok;
}

// A release tag becomes part of a temp folder name and of the tar.exe command
// line, so anything outside a plain version token is rejected.
bool IsSafeVersion(const std::string& v)
{
  if (v.empty() || v.size() > 32) return false;
  if (v.find("..") != std::string::npos) return false;
  bool hasDigit = false;
  for (const char c : v) {
    const bool ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
                    (c >= 'A' && c <= 'Z') || c == '.' || c == '-' || c == '_';
    if (!ok) return false;
    if (c >= '0' && c <= '9') hasDigit = true;
  }
  return hasDigit;
}

// Reads the release descriptor and picks the zip asset (win64 when present).
bool ParseRelease(const std::string& body, ReleaseInfo& info)
{
  json::Value root;
  if (!json::Parse(body, root)) return false;
  const json::Value* tag = root.Find("tag_name");
  if (!tag) return false;
  info.version = tag->Str();
  if (!info.version.empty() && (info.version[0] == 'v' || info.version[0] == 'V'))
    info.version.erase(0, 1);
  if (!IsSafeVersion(info.version)) return false;

  const json::Value* assets = root.Find("assets");
  if (!assets || assets->type != json::Value::Type::Array) return false;

  const json::Value* best = nullptr;
  for (const json::Value& a : assets->items) {
    const json::Value* name = a.Find("name");
    const json::Value* url = a.Find("browser_download_url");
    if (!name || !url || url->Str().empty()) continue;
    const std::string n = name->Str();
    if (n.size() < 4 || n.compare(n.size() - 4, 4, ".zip") != 0) continue;
    if (!best || n.find("win64") != std::string::npos) best = &a;
  }
  if (!best) return false;

  info.zipUrl = best->Find("browser_download_url")->Str();
  std::string digest;
  if (const json::Value* d = best->Find("digest")) digest = d->Str();
  const std::string prefix = "sha256:";
  if (digest.compare(0, prefix.size(), prefix) == 0)
    digest = digest.substr(prefix.size());
  info.sha256 = digest;
  return true;
}

// Lowercase hex SHA-256 of a file, through the system crypto provider.
bool FileSha256(const std::wstring& path, std::string& hexOut)
{
  hexOut.clear();
  const HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (f == INVALID_HANDLE_VALUE) return false;

  bool ok = false;
  HCRYPTPROV prov = 0;
  HCRYPTHASH hash = 0;
  if (CryptAcquireContextW(&prov, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) {
    if (CryptCreateHash(prov, CALG_SHA_256, 0, 0, &hash)) {
      std::vector<unsigned char> buf(65536);
      DWORD read = 0;
      ok = true;
      while (ReadFile(f, buf.data(), static_cast<DWORD>(buf.size()), &read, nullptr) &&
             read > 0) {
        if (!CryptHashData(hash, buf.data(), read, 0)) { ok = false; break; }
      }
      unsigned char digest[32];
      DWORD len = sizeof(digest);
      if (ok && CryptGetHashParam(hash, HP_HASHVAL, digest, &len, 0)) {
        static const char kHex[] = "0123456789abcdef";
        for (DWORD i = 0; i < len; ++i) {
          hexOut.push_back(kHex[digest[i] >> 4]);
          hexOut.push_back(kHex[digest[i] & 15]);
        }
      } else {
        ok = false;
      }
      CryptDestroyHash(hash);
    }
    CryptReleaseContext(prov, 0);
  }
  CloseHandle(f);
  return ok;
}

// Looks for a file name anywhere below dir, up to a few levels deep.
bool FindInTree(const std::wstring& dir, const wchar_t* name, int depth,
                std::wstring& out)
{
  if (depth > 3) return false;
  WIN32_FIND_DATAW fd{};
  const HANDLE it = FindFirstFileW((dir + L"\\*").c_str(), &fd);
  if (it == INVALID_HANDLE_VALUE) return false;

  bool found = false;
  do {
    if (fd.cFileName[0] == L'.' && !fd.cFileName[1]) continue;
    if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
      if (FindInTree(dir + L"\\" + fd.cFileName, name, depth + 1, out)) {
        found = true;
        break;
      }
    } else if (lstrcmpiW(fd.cFileName, name) == 0) {
      out = dir + L"\\" + fd.cFileName;
      found = true;
      break;
    }
  } while (FindNextFileW(it, &fd));
  FindClose(it);
  return found;
}

// Runs a tool and waits for it, so a stalled extractor cannot hang the thread.
bool RunAndWait(const std::wstring& cmdLine, DWORD& exitCode)
{
  std::vector<wchar_t> buf(cmdLine.begin(), cmdLine.end());
  buf.push_back(0);

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(nullptr, buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                      nullptr, nullptr, &si, &pi))
    return false;

  const DWORD wait = WaitForSingleObject(pi.hProcess, 120000);
  GetExitCodeProcess(pi.hProcess, &exitCode);
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return wait == WAIT_OBJECT_0 && exitCode != STILL_ACTIVE;
}

bool StartDetached(const std::wstring& exe, const std::wstring& args)
{
  std::wstring line = L"\"" + exe + L"\"";
  if (!args.empty()) line += L" " + args;
  std::vector<wchar_t> buf(line.begin(), line.end());
  buf.push_back(0);

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(exe.c_str(), buf.data(), nullptr, nullptr, FALSE,
                      DETACHED_PROCESS, nullptr, nullptr, &si, &pi))
    return false;
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return true;
}

bool SelfModulePath(std::wstring& out)
{
  wchar_t self[MAX_PATH + 4] = {};
  const DWORD n = GetModuleFileNameW(nullptr, self, MAX_PATH + 4);
  if (n == 0 || n > MAX_PATH) return false;
  out = self;
  return true;
}

// Downloads, verifies and installs the new build. Empty result means success
// and that the cleanup helper is already running.
std::wstring InstallUpdate(const ReleaseInfo& info)
{
  wchar_t tmp[MAX_PATH] = {};
  if (GetTempPathW(MAX_PATH, tmp) == 0)
    return L"Impossibile usare la cartella temporanea di Windows.";

  // No trailing backslashes: CreateDirectoryW rejects them and tar.exe would
  // see them as an escaped quote.
  const std::wstring dir = std::wstring(tmp) + L"cindylooper-update-" +
                           Utf8ToWide(info.version);
  const std::wstring files = dir + L"\\files";
  CreateDirectoryW(dir.c_str(), nullptr);
  CreateDirectoryW(files.c_str(), nullptr);
  if ((GetFileAttributesW(files.c_str()) & FILE_ATTRIBUTE_DIRECTORY) == 0)
    return L"Impossibile creare la cartella temporanea dell'aggiornamento.";

  const std::wstring zip = dir + L"\\release.zip";
  DeleteFileW(zip.c_str());

  if (!HttpFetch(info.zipUrl, nullptr, &zip))
    return L"Download non riuscito: controlla la connessione e riprova.";

  if (!info.sha256.empty()) {
    std::string hex;
    if (!FileSha256(zip, hex) || hex != info.sha256)
      return L"Il file scaricato non corrisponde alla firma SHA-256 della release.";
  }

  wchar_t sysDir[MAX_PATH] = {};
  if (GetSystemDirectoryW(sysDir, MAX_PATH) == 0)
    return L"Impossibile individuare la cartella di sistema di Windows.";

  DWORD tarCode = 1;
  const std::wstring tarCmd = std::wstring(L"\"") + sysDir +
      L"\\tar.exe\" -xf \"" + zip + L"\" -C \"" + files + L"\"";
  if (!RunAndWait(tarCmd, tarCode))
    return L"Impossibile eseguire tar.exe di Windows.";
  if (tarCode != 0)
    return L"Estrazione dello zip non riuscita (codice " + std::to_wstring(tarCode) + L").";

  std::wstring newExe;
  if (!FindInTree(files, L"cindylooper.exe", 0, newExe))
    return L"Lo zip scaricato non contiene cindylooper.exe.";

  WIN32_FILE_ATTRIBUTE_DATA fa{};
  if (!GetFileAttributesExW(newExe.c_str(), GetFileExInfoStandard, &fa) ||
      fa.nFileSizeLow < 65536)
    return L"Il programma nello zip sembra incompleto.";

  std::wstring self;
  if (!SelfModulePath(self))
    return L"Impossibile individuare il programma in esecuzione.";

  const std::wstring old = self + L".old";
  DeleteFileW(old.c_str());

  // A loaded image cannot be overwritten but can be renamed: after this the
  // original path is free for the new file.
  if (!MoveFileW(self.c_str(), old.c_str()))
    return L"Impossibile sostituire il programma in esecuzione.";
  if (!CopyFileW(newExe.c_str(), self.c_str(), FALSE)) {
    MoveFileW(old.c_str(), self.c_str());
    return L"Impossibile scrivere il nuovo file: aggiornamento annullato.";
  }

  const std::wstring pidArg = L"/update-wait " + std::to_wstring(GetCurrentProcessId());
  if (!StartDetached(self, pidArg)) {
    return L"Nuovo programma installato: chiudi e riapri CindyLooper per usarlo.";
  }
  return std::wstring();
}

struct CheckArg {
  HWND main;
  std::string url;
  std::string skipped;
};

DWORD WINAPI UpdateCheckThread(LPVOID raw)
{
  const std::unique_ptr<CheckArg> arg(static_cast<CheckArg*>(raw));
  std::string body;
  ReleaseInfo info;
  if (HttpFetch(arg->url, &body, nullptr) && ParseRelease(body, info) &&
      !info.version.empty() && !info.zipUrl.empty() &&
      CompareVersions(info.version, kAppVersion) > 0 &&
      (arg->skipped.empty() || CompareVersions(info.version, arg->skipped) != 0)) {
    PostMessageW(arg->main, kMsgUpdateFound, 0,
                 reinterpret_cast<LPARAM>(new ReleaseInfo(info)));
  }
  return 0;
}

struct InstallArg {
  HWND main;
  ReleaseInfo info;
};

DWORD WINAPI UpdateInstallThread(LPVOID raw)
{
  const std::unique_ptr<InstallArg> arg(static_cast<InstallArg*>(raw));
  std::wstring error = InstallUpdate(arg->info);
  PostMessageW(arg->main, error.empty() ? kMsgUpdateInstalled : kMsgUpdateFailed,
               0, reinterpret_cast<LPARAM>(new std::wstring(error)));
  return 0;
}

// Kick off the startup check unless the user turned it off in the INI.
void StartUpdateCheck(HWND main)
{
  if (GetPrivateProfileIntA(kIniSectionUpdate, "AutoUpdate", 1, g_iniPath) == 0) return;

  char url[512] = {};
  GetPrivateProfileStringA(kIniSectionUpdate, "ReleaseUrl", kReleaseUrl,
                           url, sizeof(url), g_iniPath);
  char skipped[64] = {};
  GetPrivateProfileStringA(kIniSectionUpdate, "Skipped", "", skipped, sizeof(skipped),
                           g_iniPath);

  auto* arg = new CheckArg{main, url, skipped};
  const HANDLE t = CreateThread(nullptr, 0, &UpdateCheckThread, arg, 0, nullptr);
  if (t) CloseHandle(t); else delete arg;
}

// ---------------------------------------------------------- ASIO4ALL install
// A machine with no ASIO driver at all cannot run the mixer, so the UI offers
// ASIO4ALL: a free universal ASIO driver that wraps the existing WDM device.
// ASIO4ALL is free for the end user but its licence restricts commercial
// bundling, so the official installer is downloaded on demand and is never
// shipped in the release zip. kAsio4AllSha256 is the digest of the 2.22 file at
// that URL: a download that does not match is deleted instead of executed.
constexpr const char*    kAsio4AllUrl    = "https://asio4all.org/downloads/ASIO4ALL_2_22.exe";
constexpr const wchar_t* kAsio4AllFile   = L"ASIO4ALL_2_22.exe";
constexpr const char*    kAsio4AllSha256 = "0d4f0c63bf5df077e4c74f18372f72b8e875a9abea499fea78aaa9f56022ac7e";
constexpr UINT kMsgAsio4AllDone = WM_APP + 134;   // wParam: 0 finished, 1 failed. lParam: std::wstring*

struct Asio4AllArg {
  HWND main;
};

DWORD WINAPI Asio4AllThread(LPVOID raw)
{
  const std::unique_ptr<Asio4AllArg> arg(static_cast<Asio4AllArg*>(raw));
  const auto post = [&](bool failed, const std::wstring& text) {
    PostMessageW(arg->main, kMsgAsio4AllDone, failed ? 1 : 0,
                 reinterpret_cast<LPARAM>(new std::wstring(text)));
  };

  wchar_t tmp[MAX_PATH] = {};
  if (GetTempPathW(MAX_PATH, tmp) == 0) {
    post(true, L"Cartella temporanea non disponibile.");
    return 0;
  }
  const std::wstring dir = std::wstring(tmp) + L"cindylooper";
  CreateDirectoryW(dir.c_str(), nullptr);
  const std::wstring installer = dir + L"\\" + kAsio4AllFile;

  if (!HttpFetch(kAsio4AllUrl, nullptr, &installer)) {
    DeleteFileW(installer.c_str());
    post(true, L"Download non riuscito: controlla la connessione internet.");
    return 0;
  }

  std::string hex;
  if (!FileSha256(installer, hex) || hex != kAsio4AllSha256) {
    DeleteFileW(installer.c_str());
    post(true, L"Il file scaricato non corrisponde alla firma attesa: installazione annullata.");
    return 0;
  }

  // The vendor wizard runs on screen and may wait on a UAC prompt, so this
  // thread only watches it; the driver list is re-read once it is gone.
  std::wstring line = L"\"" + installer + L"\"";
  std::vector<wchar_t> cmd(line.begin(), line.end());
  cmd.push_back(0);

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(installer.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0,
                      nullptr, nullptr, &si, &pi)) {
    post(true, L"Impossibile avviare l'installer (codice " + std::to_wstring(GetLastError()) + L").");
    return 0;
  }

  for (int waited = 0; waited < 1800; waited += 1) {
    if (WaitForSingleObject(pi.hProcess, 1000) != WAIT_TIMEOUT) break;
    if (!IsWindow(arg->main)) break;   // app closed: stop watching, installer continues
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  post(false, std::wstring());
  return 0;
}

// Runs the download/install job; the result comes back on kMsgAsio4AllDone.
void StartAsio4AllInstall(HWND parent)
{
  if (g_asio4AllRunning) return;
  g_asio4AllRunning = true;

  auto* job = new Asio4AllArg{ g_main ? g_main : parent };
  const HANDLE t = CreateThread(nullptr, 0, &Asio4AllThread, job, 0, nullptr);
  if (t) CloseHandle(t);
  else { delete job; g_asio4AllRunning = false; }
}

// Confirms first: installing a driver changes the system, so it is never done
// without an explicit yes.
void OfferAsio4AllInstall(HWND parent)
{
  const int ans = MessageBoxW(parent,
      L"CindyLooper non ha trovato nessun driver ASIO.\n\n"
      L"ASIO4ALL e' un driver ASIO gratuito che espone la scheda audio WDM gia' presente.\n"
      L"Verra' scaricato l'installer ufficiale (circa 550 KB) e avviato: l'installazione\n"
      L"modifica il sistema e puo' chiedere i diritti di amministratore.\n\n"
      L"Scaricare e installare ASIO4ALL?",
      L"ASIO4ALL", MB_YESNO | MB_ICONQUESTION);
  if (ans == IDYES) StartAsio4AllInstall(parent);
}

// Second instance started right after an update: waits for the old process to
// release its image, removes it, then launches the updated program.
void RunUpdateHelper(DWORD oldPid)
{
  std::wstring self;
  if (!SelfModulePath(self)) return;

  const HANDLE proc = OpenProcess(SYNCHRONIZE, FALSE, oldPid);
  if (proc) {
    WaitForSingleObject(proc, 60000);
    CloseHandle(proc);
  } else {
    Sleep(2000);
  }

  const std::wstring old = self + L".old";
  for (int i = 0; i < 60; ++i) {
    if (DeleteFileW(old.c_str())) break;
    if (GetLastError() == ERROR_FILE_NOT_FOUND) break;
    Sleep(500);
  }
  StartDetached(self, std::wstring());
}

// ------------------------------------------------------------------- splash
// The character printed on the key cap, in lower case like the keyboard.
const char* KeyNameFor(BYTE vk)
{
  static char name[8];
  if (vk >= 'A' && vk <= 'Z') { name[0] = static_cast<char>(vk - 'A' + 'a'); name[1] = 0; }
  else if (vk >= '0' && vk <= '9') { name[0] = static_cast<char>(vk); name[1] = 0; }
  else if (vk == VK_OEM_COMMA) { name[0] = ','; name[1] = 0; }
  else std::strcpy(name, "?");
  return name;
}

// Draws the map of the track keys: every track owns one column, read from the
// round button down to undo. The rows are staggered the way a real keyboard
// staggers them - the Q row starts half a key after the digits, the A row
// three quarters - so the picture matches the keys the user is looking at, and
// a track column is a slant, not a line.
void PaintSplashKeys(HDC dc, int top)
{
  const char* const rowNames[4] = {"rotondo", "stop", "undo", "muto"};
  // Row offsets in tenths of a key pitch.
  const int rowShift[4] = {0, 5, 8, 13};
  const int pitch = kKeyCellW + kKeyGap;

  SetTextColor(dc, Cr(rn::text_secondary(g_pal)));
  RECT head{ kSplashTextL, top, kSplashTextL + kSplashTextW, top + 14 };
  DrawTextA(dc, "Tasti di una pista, dall'alto in basso:", -1, &head, DT_LEFT);

  // The track numbers, over the row that starts furthest to the left.
  for (int c = 0; c < kMaxMixerChannels; ++c) {
    const int cx = kKeyGridX + c * pitch;
    RECT num{ cx, top + 20, cx + kKeyCellW, top + 32 };
    DrawTextA(dc, KeyNameFor(kTrackKeys[0][c]), -1, &num, DT_CENTER | DT_SINGLELINE);
  }

  // The cap of a key is a control of the kit: same face, same relief.
  const rn::Rgb face = rn::control_default(g_pal);
  const rn::Edges edge = rn::ButtonBevel(face);
  HFONT caps = FontOf(rn::kFont_standard_big.px, false);
  HGDIOBJ oldFont = SelectObject(dc, caps);
  HGDIOBJ oldBrush = SelectObject(dc, RBrush(face));
  HGDIOBJ oldPen = SelectObject(dc, RPen(edge.bottom, 1));
  for (int r = 0; r < 4; ++r) {
    const int ry = top + 34 + r * (kKeyCellH + kKeyRowGap);
    const int rx = kKeyGridX + (pitch * rowShift[r]) / 10;
    SetTextColor(dc, Cr(rn::text_secondary(g_pal)));
    RECT name{ kSplashTextL, ry, rx - 6, ry + kKeyCellH };
    DrawTextA(dc, rowNames[r], -1, &name, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    SetTextColor(dc, Cr(rn::text_on_control(g_pal)));
    for (int c = 0; c < kMaxMixerChannels; ++c) {
      const int cx = rx + c * pitch;
      // The cap sits on a shadow one pixel down, like a real key.
      SelectObject(dc, RBrush(edge.bottom));
      RoundRect(dc, cx, ry + 1, cx + kKeyCellW, ry + kKeyCellH + 1, 6, 6);
      SelectObject(dc, RBrush(face));
      RoundRect(dc, cx, ry, cx + kKeyCellW, ry + kKeyCellH, 6, 6);
      RECT cell{ cx, ry, cx + kKeyCellW, ry + kKeyCellH };
      DrawTextA(dc, KeyNameFor(kTrackKeys[r][c]), -1, &cell, DT_CENTER | DT_SINGLELINE);
    }
  }
  SelectObject(dc, oldBrush);
  SelectObject(dc, oldPen);
  SelectObject(dc, oldFont);

  SetTextColor(dc, Cr(rn::text_secondary(g_pal)));
  RECT plus{ kSplashTextL, top + 34 + 4 * (kKeyCellH + kKeyRowGap),
             kSplashTextL + kSplashTextW, top + kSplashKeysHeight };
  DrawTextA(dc, "Otto piste, tutte gia' pronte quando il programma si apre.",
            -1, &plus, DT_LEFT);
}

// The height the guide needs: the steps as they wrap, the map of the keys and
// the note, so the window is sized to its content instead of cutting it.
int SplashNeededHeight(HWND h)
{
  HDC dc = GetDC(h);
  HFONT old = static_cast<HFONT>(SelectObject(dc, UiFont()));
  int y = kSplashBodyTop;
  for (int i = 0; i < kSplashStepCount; ++i) {
    RECT box{ kSplashTextL, y, kSplashTextL + kSplashTextW, y };
    y += DrawTextA(dc, kSplashSteps[i], -1, &box, DT_LEFT | DT_WORDBREAK | DT_CALCRECT) +
       kSplashStepGap;
  }
  SelectObject(dc, old);
  ReleaseDC(h, dc);
  return y + kSplashKeysHeight + 70;
}

// The guide is painted with DrawText (word-wrapped, measured with DT_CALCRECT)
// so the layout adapts when the step text changes and needs no .rc resource.
void PaintSplash(HWND h)
{
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(h, &ps);

  RECT cl;
  GetClientRect(h, &cl);
  FillRect(dc, &cl, RBrush(rn::surface_base(g_pal)));
  SetBkMode(dc, TRANSPARENT);

  RECT title{ kSplashTextL, 16, kSplashTextL + kSplashTextW, 46 };
  HFONT oldFont = static_cast<HFONT>(SelectObject(dc, g_splashTitleFont));
  SetTextColor(dc, Cr(rn::text_strong(g_pal)));
  DrawTextA(dc, "CindyLooper - come si usa", -1, &title, DT_LEFT | DT_WORDBREAK);
  SelectObject(dc, oldFont);

  RECT sep{ kSplashTextL, 52, kSplashTextL + kSplashTextW, 54 };
  FillRect(dc, &sep, RBrush(rn::border_scroll(g_pal)));

  oldFont = static_cast<HFONT>(SelectObject(dc, UiFont()));
  SetTextColor(dc, Cr(rn::text_primary(g_pal)));
  int y = kSplashBodyTop;
  for (int i = 0; i < kSplashStepCount; ++i) {
    RECT box{ kSplashTextL, y, kSplashTextL + kSplashTextW, y };
    const int tall = DrawTextA(dc, kSplashSteps[i], -1, &box,
                               DT_LEFT | DT_WORDBREAK | DT_CALCRECT);
    RECT out{ kSplashTextL, y, kSplashTextL + kSplashTextW, y + tall };
    DrawTextA(dc, kSplashSteps[i], -1, &out, DT_LEFT | DT_WORDBREAK);
    y += tall + kSplashStepGap;
  }

  PaintSplashKeys(dc, y);
  y += kSplashKeysHeight + kSplashStepGap;

  SetTextColor(dc, Cr(rn::text_muted(g_pal)));
  char note[256];
  std::snprintf(note, sizeof(note), "Versione %s - %s", kAppVersion, kSplashNoteBody);
  // Bottom-anchored, pushed down if the steps grow, and stopped short of the
  // button column so the two never overlap.
  const int noteTop = (y + 16 > cl.bottom - 70) ? y + 16 : cl.bottom - 70;
  RECT box{ kSplashTextL, noteTop, cl.right - 120, cl.bottom - 10 };
  DrawTextA(dc, note, -1, &box, DT_LEFT | DT_WORDBREAK);
  SelectObject(dc, oldFont);

  EndPaint(h, &ps);
}

LRESULT CALLBACK SplashProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    case WM_CREATE: {
      // The title of the guide is the big step of the kit's scale, bold; the font
      // itself belongs to the theme cache, so it is never deleted here.
      g_splashTitleFont = FontOf(rn::kFont_standard_big.px, true);
      AddControl(h, "BUTTON", "Ho capito", BS_PUSHBUTTON | WS_TABSTOP,
                 kSplashWidth - 112, kSplashHeight - 40, 90, 26, IDC_BTN_SPLASH_OK,
                 true, "Chiude la guida senza cambiare niente: la riapri con il "
                       "pulsante ? in alto a destra.");
      break;
    }
    case WM_SIZE: {
      // The window is as tall as its content, so the button follows the bottom
      // edge of the client area instead of a constant.
      HWND ok = GetDlgItem(h, IDC_BTN_SPLASH_OK);
      if (ok) SetWindowPos(ok, nullptr, LOWORD(l) - 112, HIWORD(l) - 40, 90, 26, SWP_NOZORDER);
      return 0;
    }
    case WM_PAINT:
      PaintSplash(h);
      return 0;
    case WM_ERASEBKGND:
      return 1;   // PaintSplash fills the whole client area
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
      return reinterpret_cast<LRESULT>(
          ThemeColor(reinterpret_cast<HWND>(l), reinterpret_cast<HDC>(w)));
    case WM_COMMAND:
      if (LOWORD(w) == IDC_BTN_SPLASH_OK) ShowWindow(h, SW_HIDE);
      return 0;
    case WM_CLOSE:
      ShowWindow(h, SW_HIDE);
      return 0;
    case WM_DESTROY:
      g_splashTitleFont = nullptr;   // owned by the theme font cache
      if (g_splash == h) g_splash = nullptr;
      return 0;
  }
  return DefWindowProcA(h, m, w, l);
}

// Shows the guide centred on the main window. Created on demand and only
// hidden afterwards, so reopening it from [?] costs nothing.
void ShowSplash()
{
  if (!g_splash) {
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    RECT rc{ 0, 0, kSplashWidth, kSplashHeight };
    AdjustWindowRect(&rc, style, FALSE);
    int w = rc.right - rc.left;
    int h = rc.bottom - rc.top;
    g_splash = CreateWindowExA(0, kSplashClass, kAppTitle, style,
                               CW_USEDEFAULT, CW_USEDEFAULT, w, h,
                               g_main, nullptr, g_hInst, nullptr);
    if (!g_splash) return;
    EnableDarkTitle(g_splash);

    // Measured once, after creation: the steps wrap with the text and the
    // keyboard map has to stay inside the window.
    const int need = SplashNeededHeight(g_splash);
    if (need > kSplashHeight) {
      RECT grown{ 0, 0, kSplashWidth, need };
      AdjustWindowRect(&grown, style, FALSE);
      h = grown.bottom - grown.top;
    }
    // The limit is the desktop the person actually has, not the panel: under the
    // taskbar and off the monitor the guide would show half of itself and say nothing
    // about the missing half.
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT work = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    if (GetMonitorInfo(MonitorFromWindow(g_main ? g_main : GetDesktopWindow(),
                                         MONITOR_DEFAULTTONEAREST),
                       &mi))
      work = mi.rcWork;
    if (w > (work.right - work.left) - 20) w = (work.right - work.left) - 20;
    if (h > (work.bottom - work.top) - 20) h = (work.bottom - work.top) - 20;

    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    if (g_main) {
      RECT owner{};
      if (GetWindowRect(g_main, &owner)) {
        const int ow = static_cast<int>(owner.right - owner.left);
        const int oh = static_cast<int>(owner.bottom - owner.top);
        x = Clamp(static_cast<int>(owner.left) + (ow - w) / 2, static_cast<int>(work.left),
                  static_cast<int>(work.right) - w);
        y = Clamp(static_cast<int>(owner.top) + (oh - h) / 2, static_cast<int>(work.top),
                  static_cast<int>(work.bottom) - h);
      }
    }
    SetWindowPos(g_splash, nullptr, x, y, w, h, SWP_NOZORDER);
  }
  ShowWindow(g_splash, SW_SHOW);
  UpdateWindow(g_splash);
  FlushTips();
  SetForegroundWindow(g_splash);
}

// Window procedure for the main app window and periodic status updates.
LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
  switch (m) {
    // The suit, asked the same way in all three windows.
    case WM_ERASEBKGND: {
      RECT rc;
      GetClientRect(h, &rc);
      FillRect(reinterpret_cast<HDC>(w), &rc, RBrush(rn::surface_base(g_pal)));
      return 1;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORLISTBOX:
      return reinterpret_cast<LRESULT>(
          ThemeColor(reinterpret_cast<HWND>(l), reinterpret_cast<HDC>(w)));
    case WM_ACTIVATE:
      // Chi cambia schermata non deve dover passare sopra al palloncino per
      // chiuderlo: si sfila da solo quando la finestra perde l'attivazione.  Il
      // pannello ha la sua schiera di note, agganciate a lui, quindi si sfila pure.
      if (LOWORD(w) == WA_INACTIVE) {
        PopTips(h);
        if (g_dock) PopTips(g_dock);
      }
      break;
    case kMsgTempoTyped:
      OnTempoEditChanged(reinterpret_cast<HWND>(w));
      return 0;
    case kMsgTempoCommit:
      if (!g_timingUiSyncInProgress) CommitTempoEdit(reinterpret_cast<HWND>(w));
      return 0;
    case kMsgUnloadDriverFromOk:
      if (g_driverOpInProgress) return 0;
      g_driverOpInProgress = true;
      UnloadDriver();
      UpdateToggleText();
      UpdateStatus();
      if (g_opts && IsWindowVisible(g_opts)) SafeRefreshOptions();
      else if (g_opts) UpdateInfo();
      g_driverOpInProgress = false;
      return 0;
    case kMsgUpdateFound: {
      const std::unique_ptr<ReleaseInfo> info(reinterpret_cast<ReleaseInfo*>(l));
      if (!info) return 0;
      const std::wstring msg =
          std::wstring(L"\u00c8 disponibile CindyLooper ") + Utf8ToWide(info->version) +
          L" (versione installata: " + Utf8ToWide(kAppVersion) + L").\n\n"
          L"Vuoi scaricarla e aggiornare adesso?\n"
          L"Il programma si chiude e riparte da solo; "
          L"impostazioni e progetti esportati restano invariati.";
      if (MessageBoxW(h, msg.c_str(), L"Aggiornamento disponibile",
                      MB_YESNO | MB_ICONQUESTION) == IDYES) {
        auto* job = new InstallArg{h, *info};
        const HANDLE t = CreateThread(nullptr, 0, &UpdateInstallThread, job, 0, nullptr);
        if (t) CloseHandle(t); else delete job;
      } else {
        WritePrivateProfileStringA(kIniSectionUpdate, "Skipped",
                                   info->version.c_str(), g_iniPath);
      }
      return 0;
    }
    case kMsgUpdateFailed: {
      const std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(l));
      if (text) MessageBoxW(h, text->c_str(), L"Aggiornamento", MB_OK | MB_ICONWARNING);
      return 0;
    }
    case kMsgUpdateInstalled:
      // The helper is already waiting: quitting frees the old image.
      DestroyWindow(h);
      return 0;
    case kMsgAsio4AllDone: {
      const std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(l));
      g_asio4AllRunning = false;
      if (text && !text->empty()) {
        MessageBoxW(h, text->c_str(), L"ASIO4ALL", MB_OK | MB_ICONWARNING);
        return 0;
      }
      if (g_opts && IsWindowVisible(g_opts)) SafeRefreshOptions();
      else UpdateStatus();
      const bool found = HasAsio4AllDriver(EnumDrivers());
      MessageBoxW(h,
                  found
                      ? L"ASIO4ALL e' ora tra i driver ASIO.\n\n"
                        L"Aprila in Opzioni audio, selezionarla nel menu Driver e usare\n"
                        L"\"Opzioni driver\" per collegare la periferica di ingresso e di uscita."
                      : L"L'installer e' terminato ma ASIO4ALL non compare ancora tra i driver.\n\n"
                        L"Se hai annullato l'installazione puoi riprovare; altrimenti riavvia\n"
                        L"CindyLooper e, se serve, avvia l'installer come amministratore.",
                  L"ASIO4ALL", MB_OK | (found ? MB_ICONINFORMATION : MB_ICONWARNING));
      return 0;
    }
    // The window can be dragged, but not below what the two columns need: under
    // that pitch a strip loses the decibel scale sitting under its fader.
    case WM_GETMINMAXINFO: {
      MINMAXINFO* mm = reinterpret_cast<MINMAXINFO*>(l);
      const DWORD st = static_cast<DWORD>(GetWindowLongA(h, GWL_STYLE));
      RECT rc{0, 0, kWinWidth, WindowHeightFor(kMaxMixerChannels)};
      AdjustWindowRect(&rc, st, FALSE);
      mm->ptMinTrackSize.x = rc.right - rc.left;
      mm->ptMinTrackSize.y = rc.bottom - rc.top;
      return 0;
    }
    case WM_SIZE:
      // The mixer column is the part that follows the drag; the session column keeps
      // its rows where they are, so the hand never has to chase a control.
      if (HIWORD(l) > 0) ApplyWindowHeight(HIWORD(l));
      return 0;
    case WM_CREATE:
      AddControl(h, "BUTTON", "Opzioni audio", BS_PUSHBUTTON | WS_TABSTOP,
                 10, 10, 118, 28, IDC_BTN_OPTIONS,
                 true, "Driver ASIO, canali di ingresso e uscita, frequenza e "
                       "latenza del flusso.");
      AddControl(h, "BUTTON", "Importa progetto", BS_PUSHBUTTON | WS_TABSTOP,
                 134, 10, 116, 28, IDC_BTN_IMPORT,
                 true, "Ricarica i loop e le impostazioni di un progetto salvato.");
      AddControl(h, "BUTTON", "Esporta progetto", BS_PUSHBUTTON | WS_TABSTOP,
                 256, 10, 114, 28, IDC_BTN_EXPORT,
                 true, "Salva i loop e le impostazioni su un file .json: la storia "
                       "di undo invece non entra nel progetto.");
      AddControl(h, "BUTTON", "?", BS_PUSHBUTTON | WS_TABSTOP,
                 378, 10, 28, 28, IDC_BTN_HELP,
                 true, "Riapre la guida dei primi passi.");
      AddControl(h, "BUTTON", "AVVIA", BS_PUSHBUTTON | WS_TABSTOP,
                 10, 44, 180, 40, IDC_BTN_TOGGLE,
                 true, "Avvia o ferma lo streaming del driver. Senza flusso non si "
                       "sente niente e non si registra.");
      // The [ALL START/STOP] button of the unit: one press starts the tracks
      // marked for it, the next one stops them again.
      AddControl(h, "BUTTON", "TUTTI AVVIA/STOP", BS_PUSHBUTTON | WS_TABSTOP,
                 196, 44, 212, 40, IDC_BTN_ALL,
                 true, "Un colpo ferma quello che suona; il successivo mette in play, "
                       "sullo stesso confine e dal primo campione, tutte le piste "
                       "segnate in Avvio di gruppo.");
      AddControl(h, kReadoutClass, "", SS_LEFT, 10, 88, kLeftWidth - 24, 56, IDC_ST_STATUS,
                 true, "Che cosa sta facendo il programma in questo momento: driver, "
                       "canali e avvisi.");
      CreateTimingPanel(h);
      CreateDock(h);
      AddControl(h, "STATIC", "Sessione", SS_LEFT, 10, kTimingTop + kTimingHeight + 8,
                 120, 18, 0, true,
                 "Riassunto del tempo in uso: BPM, battute e durata del giro.");
      AddControl(h, kReadoutClass, "", SS_LEFT | SS_RIGHT, 150, kTimingTop + kTimingHeight + 8,
                 kLeftWidth - 160, 18, IDC_ST_LOOP, true,
                 "Riassunto del tempo in uso: BPM, battute e durata del giro.");
      // Measure/beat of the session, the state of every live channel and the
      // track parameters that are switched on, in words instead of the cell
      // display of the unit.
      AddControl(h, kReadoutClass, "", SS_LEFT,
                 10, kDisplayTop,
                 kLeftWidth - 24, kDisplayHeight, IDC_ST_POSITION, true,
                 "Misura e battito in corso, quanto manca alla fine del giro, le "
                 "piste che suonano e i parametri accesi.");

      // Master row: one fader and one meter for the whole output bus.
      AddControl(h, "STATIC", "", SS_LEFT | WS_BORDER, 10, kMasterTop,
                 kRowWidth, kMasterHeight - 4, 0);
      AddControl(h, "STATIC", "Master", SS_LEFT, 18, kMasterTop + 13, 46, 18, 0, true,
                 "Volume dell'uscita generale, sopra quello delle singole piste.");
      g_masterSlider = AddControl(h, "msctls_trackbar32", "",
                                  TBS_HORZ | TBS_NOTICKS | WS_TABSTOP,
                                  68, kMasterTop + 9, 160, 26, IDC_MASTER_SLIDER,
                                  true, "Volume dell'uscita generale in decibel: 0 dB e' l'80% "
                                        " della levetta, +3 e' il massimo, giu' a zero il mix tace.");
      SendMessageA(g_masterSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
      // Unity, not the end of the travel: at +3 dB the bus would start the session
      // already hotter than the tracks it is mixing.
      SendMessageA(g_masterSlider, TBM_SETPOS, TRUE, 80);
      g_masterMeter = AddControl(h, kMeterClass, "", 0, kMeterX, kMasterTop + 15,
                                 kMeterWidth, kMeterHeight, IDC_MASTER_METER, true,
                                 "Livello del mix in uscita, dopo i volumi di pista.");

      ApplyMeterRefresh(h);
      StartUpdateCheck(h);
      break;
    case WM_TIMER:
      // Copertura per i controlli costruiti fuori dalla creazione della finestra,
      // come le piste ricostruite: la coda e' vuota quasi sempre, costa un test.
      FlushTips();
      if (w == 2) {
        // Timer 2 lives only while some strip is blinking: the phase only moves
        // pixels, the state itself is what UpdateChannelStrip decides.
        g_blinkOn = g_blinkOn ? 0 : 1;
        InvalidateTrackButtons();
        break;
      }
      if (g_resetRequested.exchange(false) && g_drv.started) {
        StopStream();
        UpdateToggleText();
        MessageBoxA(h, "Il driver ha richiesto un reset.\nParametri cambiati: premi di nuovo AVVIA.",
                    kAppTitle, MB_ICONINFORMATION);
      }
      UpdateStatus();
      UpdateChannelStrips();
      UpdateLoopInfo();
      // The sequence advances in the audio thread, so the only way the row can say
      // what it is doing now is to ask the engine on every tick.
      RefreshSequencerRow();
      UpdatePosition();
      UpdateMeters();
      if (g_opts && IsWindowVisible(g_opts)) UpdateInfo();
      break;
    case WM_HSCROLL: {
      HWND slider = reinterpret_cast<HWND>(l);
      const int id = slider ? GetDlgCtrlID(slider) : 0;
      const int pos = static_cast<int>(SendMessageA(slider, TBM_GETPOS, 0, 0));
      // The position is a decibel reading, not a fraction: the gain the callback
      // multiplies the loop by is the one the scale under the fader says.
      const float gain = FaderGainAt(Clamp(pos, 0, 100));
      if (id >= IDC_CH_SLIDER_BASE && id < IDC_CH_SLIDER_BASE + kMaxMixerChannels)
        g_mixer.ch[id - IDC_CH_SLIDER_BASE].gain.store(gain, std::memory_order_relaxed);
      else if (id == IDC_MASTER_SLIDER)
        g_masterGain.store(gain, std::memory_order_relaxed);
      break;
    }
    case WM_COMMAND: {
      const int id = LOWORD(w);
      const int note = HIWORD(w);
      // The tempo panel is part of the machine, so a choice applies at once
      // instead of waiting for an OK that no longer exists there.
      if (note == CBN_SELCHANGE || note == CBN_EDITCHANGE) {
        const bool timing =
            id == IDC_CMB_BEAT || id == IDC_CMB_LOOPLEN ||
            id == IDC_CMB_QUANTIZE || id == IDC_CMB_CIN_REC ||
            id == IDC_CMB_CIN_PLAY || id == IDC_CMB_FADE ||
            id == IDC_CMB_STARTMODE || id == IDC_CMB_STOPMODE ||
            id == IDC_CMB_RECACTION ||
            (id >= IDC_CMB_MEASURE_BASE && id < IDC_CMB_MEASURE_BASE + kMaxMixerChannels);
        if (timing && !g_timingUiSyncInProgress) ApplyTimingFromMain(h);
        break;
      }
      // The tempo box speaks in EN_* notices, not CBN_*. A number that is whole
      // and in range becomes the session tempo while he still types it; an
      // emptied box is the undefined state again; anything half-typed waits for
      // Enter or for the box to lose focus, where it gets refused.
      // The tempo box speaks in EN_* notices, not CBN_*. The work is posted to
      // ourselves: the edit is still inside its own message while these arrive,
      // and a panel refresh that writes back into it has to wait for that to
      // finish, or the text comes out mangled.
      if (note == EN_CHANGE && id == IDC_EDIT_TEMPO) {
        PostMessageA(h, kMsgTempoTyped, l, 0);
        break;
      }
      if (note == EN_KILLFOCUS && id == IDC_EDIT_TEMPO) {
        PostMessageA(h, kMsgTempoCommit, l, 0);
        break;
      }
      // The per-channel boxes toggle on the click itself.
      if (note == BN_CLICKED &&
          ((id >= IDC_CHK_ALL_BASE && id < IDC_CHK_ALL_BASE + kMaxMixerChannels) ||
           id == IDC_CHK_LOOPSYNC || id == IDC_CHK_REVERSE ||
           id == IDC_CHK_ONESHOT || id == IDC_BTN_METRONOME)) {
        if (!g_timingUiSyncInProgress) ApplyTimingFromMain(h);
        break;
      }
      // The sequencer keys are switches like the metronome, but their state lives
      // in the engine: the click asks for the change, the row is read back from it.
      if (note == BN_CLICKED && (id == IDC_BTN_SEQ_ARM || id == IDC_BTN_SEQ_PLAY)) {
        if (id == IDC_BTN_SEQ_ARM) SequencerToggleArm();
        else SequencerTogglePlay();
        RefreshSequencerRow();
        break;
      }
      // The key opens the band the two live in. What the window ends up tall is the
      // dock's business, not the key's, so the state is read back after the change.
      if (note == BN_CLICKED && id == IDC_BTN_SEQ_DOCK) {
        SetDockOpen(SendMessageA(reinterpret_cast<HWND>(l), BM_GETCHECK, 0, 0) == BST_CHECKED);
        break;
      }
      // The row of numbers picks which channel the parameters below edit.
      if (note == BN_CLICKED && id >= IDC_TAB_CH_BASE &&
          id < IDC_TAB_CH_BASE + kMaxMixerChannels) {
        if (!g_timingUiSyncInProgress) {
          g_trackTab = id - IDC_TAB_CH_BASE;
          RefreshTimingControls();
        }
        break;
      }
      if (id == IDC_BTN_TAP) {
        // TAP acts on the spot, like the pedal on the real unit: no OK needed.
        const double bpm = TapTempo();
        if (bpm > 0.0) {
          // The tap owns the tempo, so a loop recorded before it keeps its own
          // length: the grid is rebuilt from the tapped number.
          SetTempoValue(bpm);
          SyncTempoEdit(GetDlgItem(h, IDC_EDIT_TEMPO), true);
          UpdateChannelStrips();
        }
      } else if (id == IDC_BTN_OPTIONS) {
        OpenOptions();
      } else if (id == IDC_BTN_EXPORT) {
        ExportProject(h);
      } else if (id == IDC_BTN_IMPORT) {
        ImportProject(h);
      } else if (id == IDC_BTN_TOGGLE) {
        if (g_drv.started) StopStream();
        else StartStream(h);
        UpdateToggleText();
        UpdateStatus();
      } else if (id == IDC_BTN_ALL) {
        AllStartStop();
      } else if (id == IDC_BTN_HELP) {
        ShowSplash();
      }
      break;
    }
    case WM_DESTROY:
      KillTimer(h, 1);
      KillTimer(h, 2);
      if (g_timerPeriodRaised) {
        timeEndPeriod(1);
        g_timerPeriodRaised = false;
      }
      UnloadDriver();          // stop -> dispose -> ASIOExit -> remove driver
      for (int i = 0; i < g_mixer.count.load(); ++i) {
        FreeHistory(g_mixer.ch[i].undoStack);
        delete[] g_mixer.ch[i].data.exchange(nullptr);
      }
      PostQuitMessage(0);
      break;
    default:
      return DefWindowProcA(h, m, w, l);
  }
  return 0;
}

} // namespace

// Win32 entry point: registers windows, initializes COM, runs message loop.
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR cmdLine, int show)
{
  // /update-wait <pid>: cleanup helper started by the previous version.
  if (cmdLine && std::strstr(cmdLine, "/update-wait")) {
    const DWORD pid = static_cast<DWORD>(
        std::strtoul(std::strstr(cmdLine, "/update-wait") + 12, nullptr, 10));
    RunUpdateHelper(pid);
    return 0;
  }

  g_hInst = hInst;
  InitIniPath();
  // The suit has to exist before the first control is created: the fonts come out
  // of the executable and the colours are read while the window is being built.
  InitThemeFonts(hInst, kFontSansRes, kFontBoldRes, kFontMonoRes);
  LoadThemeSetting();
  LoadMeterRefresh();
  LoadTimingSettings();

  // Self-healing after an update whose helper could not clean up (for example
  // a build older than this feature): drop the leftover previous image.
  std::wstring selfPath;
  if (SelfModulePath(selfPath)) DeleteFileW((selfPath + L".old").c_str());

  WNDCLASSA wc{};
  wc.hInstance     = hInst;
  wc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon         = LoadIconA(hInst, MAKEINTRESOURCEA(kIconWindowResource));
  if (!wc.hIcon) wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
  wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
  wc.lpfnWndProc   = &MainProc;
  wc.lpszClassName = kAppClass;
  RegisterClassA(&wc);
  wc.lpfnWndProc   = &OptProc;
  wc.lpszClassName = kOptClass;
  RegisterClassA(&wc);

  WNDCLASSA mc{};
  mc.hInstance     = hInst;
  mc.lpfnWndProc   = &MeterProc;
  mc.lpszClassName = kMeterClass;
  mc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
  RegisterClassA(&mc);

  // No background brush: ReadoutProc lays the surface down itself, which is the
  // whole point of the class.
  WNDCLASSA rdwc = mc;
  rdwc.style         = CS_HREDRAW | CS_VREDRAW;
  rdwc.lpfnWndProc   = &ReadoutProc;
  rdwc.lpszClassName = kReadoutClass;
  RegisterClassA(&rdwc);

  WNDCLASSA fc = mc;
  fc.lpfnWndProc   = &FaderScaleProc;
  fc.lpszClassName = kFaderScaleClass;
  RegisterClassA(&fc);

  WNDCLASSA bc{};
  bc.hInstance     = hInst;
  bc.lpfnWndProc   = &TrackButtonProc;
  bc.lpszClassName = kBtnClass;
  bc.hCursor       = LoadCursor(nullptr, IDC_ARROW);
  bc.hbrBackground = nullptr;   // WM_PAINT owns the whole button
  RegisterClassA(&bc);

  WNDCLASSA sc = bc;
  sc.lpfnWndProc   = &StopButtonProc;
  sc.lpszClassName = kStopClass;
  RegisterClassA(&sc);

  WNDCLASSA hc = bc;
  hc.lpfnWndProc   = &UndoButtonProc;
  hc.lpszClassName = kUndoClass;
  RegisterClassA(&hc);

  WNDCLASSA uc = bc;
  uc.lpfnWndProc   = &MuteButtonProc;
  uc.lpszClassName = kMuteClass;
  RegisterClassA(&uc);

  wc.lpfnWndProc   = &SplashProc;
  wc.lpszClassName = kSplashClass;
  wc.hbrBackground = nullptr;   // PaintSplash owns the background
  RegisterClassA(&wc);

  // The dock wants its double clicks (one on the grab band shuts it) and a full
  // repaint when the window it hangs off changes shape.
  WNDCLASSA dwc = wc;
  dwc.style         = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
  dwc.lpfnWndProc   = &DockProc;
  dwc.lpszClassName = kDockClass;
  dwc.hbrBackground = nullptr;   // DockProc owns the whole band
  RegisterClassA(&dwc);

  if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
  if (SUCCEEDED(MFStartup(MF_VERSION))) g_mfReady = true;

  INITCOMMONCONTROLSEX icc{};
  icc.dwSize = sizeof(icc);
  icc.dwICC = ICC_BAR_CLASSES;   // registers msctls_trackbar32
  InitCommonControlsEx(&icc);

  RECT rc{0, 0, kWinWidth, WindowHeightFor(kMaxMixerChannels)};
  // WS_THICKFRAME so the window can be dragged: the mixer column takes whatever
  // height it is given, and the dock that will live under it needs a window that
  // can be made taller without the strips being squeezed.
  DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX |
                WS_THICKFRAME | WS_MAXIMIZEBOX | WS_CLIPCHILDREN;
  AdjustWindowRect(&rc, style, FALSE);
  char title[64];
  std::snprintf(title, sizeof(title), "%s %s", kAppTitle, kAppVersion);
  // WS_EX_COMPOSITED is the wrong lever here and was tried: with it the child
  // controls stop painting at all (the strips go blank grey), see the note in
  // handoff.md. Flicker is killed by painting each window off-screen instead.
  g_main = CreateWindowExA(0, kAppClass, title, style,
                           CW_USEDEFAULT, CW_USEDEFAULT,
                           rc.right - rc.left, rc.bottom - rc.top,
                           nullptr, nullptr, hInst, nullptr);
  if (!g_main) { CoUninitialize(); return 1; }
  EnableDarkTitle(g_main);
  // The strips are built while the window is still hidden, like the master
  // row: a control created on an already-painted window can keep an unpainted
  // label, which is what made "Ch 1" disappear.
  BuildMixerChannels();
  ShowWindow(g_main, show);
  UpdateWindow(g_main);
  // Da qui in poi la finestra e' finita: i palloncini messi in coda durante la
  // creazione possono essere agganciati.
  FlushTips();

  // The timing was read from the ini before the window existed.
  RefreshTimingControls();

  if (!RestoreSavedSettings()) {
    ShowSplash();
    OpenOptions();
  }

  MSG msg;
  while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
    // The mixer keys are read here, before the control under focus gets them:
    // the keys belong to the tracks, not to whatever the window has selected.
    // While another of our windows is up, they stay out of the way.
    if (msg.message == WM_KEYDOWN && GetActiveWindow() == g_main &&
        HandleTrackKey(msg.wParam, msg.lParam))
      continue;
    TranslateMessage(&msg);
    DispatchMessageA(&msg);
  }
  delete g_drivers;   // release the driver-list object before COM teardown
  g_drivers = nullptr;
  asioDrivers = nullptr;
  FreeThemeFonts();
  FreeThemeGdi();
  if (g_mfReady) MFShutdown();
  CoUninitialize();
  return static_cast<int>(msg.wParam);
}