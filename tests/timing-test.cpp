// Headless harness for the mixer timing rules: it drives the real ASIO
// callback with synthetic buffers, so no driver is needed. WinMain is renamed
// so this file can own the entry point.
//
// The session runs on a synthetic 4800 Hz clock: 120 BPM in 4/4 gives one
// measure of 9600 frames and one beat of 2400, small enough to walk frame by
// frame but real enough for the click envelope to behave. Every number below is
// frames, never seconds.
#define WinMain cindylooper_unused_winmain
#include "../src/main.cpp"

#include <cstdio>
#include <vector>

static int g_failures = 0;

static void Check(bool ok, const char* what)
{
  std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++g_failures;
}

static StreamParams* g_stream = nullptr;

static void MakeStream(long frames)
{
  g_stream = new StreamParams();
  g_stream->frames = frames;
  g_stream->inType = ASIOSTFloat32LSB;
  g_stream->outType = ASIOSTFloat32LSB;
  g_stream->input.resize(frames);
  g_stream->mix.resize(frames);
  for (int b = 0; b < 2; ++b) {
    g_stream->buffers[0].buffers[b] = new float[frames]();
    g_stream->buffers[1].buffers[b] = new float[frames]();
  }
  g_active.store(g_stream, std::memory_order_release);
}

// One callback: the input is `value` on every frame, the output is read back.
static float Block(float value)
{
  static int flip = 0;
  const int index = flip & 1;
  ++flip;
  float* in = static_cast<float*>(g_stream->buffers[0].buffers[index]);
  float* out = static_cast<float*>(g_stream->buffers[1].buffers[index]);
  for (long i = 0; i < g_stream->frames; ++i) in[i] = value;
  OnBufferSwitch(index, ASIOTrue);
  return out[0];
}

static void RunSilence(int count)
{
  for (int i = 0; i < count; ++i) Block(0.0f);
}

// The clock of the audio thread, in frames since the stream started.
static unsigned long long Clock() { return g_streamFrames.load(); }
static unsigned MF() { return static_cast<unsigned>(SessionMeasureFrames(SessionRate()) + 0.5); }
static unsigned BF() { return static_cast<unsigned>(SessionBeatFrames(SessionRate()) + 0.5); }

static int ModeOf(int idx) { return g_mixer.ch[idx].mode.load(); }
static unsigned LenOf(int idx) { return g_mixer.ch[idx].length.load(); }
static int PendingOf(int idx) { return g_mixer.ch[idx].pendingMode.load(); }
static bool IsPlay(int idx) { return ModeOf(idx) == static_cast<int>(LooperMode::PLAY); }
static bool IsRec(int idx) { return ModeOf(idx) == static_cast<int>(LooperMode::REC); }
static bool IsDub(int idx) { return ModeOf(idx) == static_cast<int>(LooperMode::OVERDUB); }
static bool UndoReady(int idx) { return !g_mixer.ch[idx].undoStack.empty(); }
static int TakeOf(int idx) { return g_mixer.ch[idx].takeVersion.load(); }
static int UndoDepth(int idx) { return static_cast<int>(g_mixer.ch[idx].undoStack.size()); }
// Quanti campioni del buffer contengono davvero audio: il modo onesto per dire
// "quello che ho suonato e' dentro" senza fidarsi della lunghezza dichiarata.
static unsigned NonZero(int idx, unsigned from, unsigned to)
{
  const float* d = g_mixer.ch[idx].data.load();
  if (!d) return 0;
  unsigned n = 0;
  for (unsigned i = from; i < to; ++i) if (d[i] != 0.0f) ++n;
  return n;
}
static float* Data(int idx) { return g_mixer.ch[idx].data.load(); }

// Runs until the audio clock reaches `target`. A take parked on a boundary
// fires in the callback that starts on it, so reaching it takes target+1.
static void RunUntil(unsigned long long target)
{
  while (Clock() < target) RunSilence(1);
}

// Runs the count-in/quantize wait out so the take actually begins.
static void LetTakeStart(int idx, int cap = 200000)
{
  int guard = 0;
  while (PendingOf(idx) >= 0 && ++guard < cap) RunSilence(1);
}

// Presses REC, captures `frames` frames then presses FINE REC, the way a player
// does. A take the grid closes by itself needs no second press.
static void Record(int idx, unsigned frames, float base = 0.0f, float step = 0.0f)
{
  ChannelRec(idx);
  LetTakeStart(idx);
  for (unsigned i = 0; i < frames && IsRec(idx); ++i)
    Block(base + static_cast<float>(i) * step);
  // Arrivata alla griglia la presa ripassa in overdub (Azione Rec), come
  // sull'unita': la pressione che la chiude arriva comunque, qui, per lasciare la
  // pista in play come faceva quando il confine era un muro.
  if (IsRec(idx)) ChannelRec(idx);
  else if (IsDub(idx)) ChannelOverdub(idx);
}

// One bar of overdub with a steady input.
static void Overdub(int idx, float value)
{
  ChannelOverdub(idx);
  LetTakeStart(idx);
  const unsigned mf = MF();
  for (unsigned i = 0; i < mf && IsDub(idx); ++i) Block(value);
  if (IsDub(idx)) ChannelOverdub(idx);
}

// Runs until the audio clock sits on a bar boundary.
static void AlignBar()
{
  const unsigned mf = MF();
  int guard = 0;
  while (mf > 0 && (Clock() % mf) != 0 && ++guard < 200000) RunSilence(1);
}

// The output of the next `frames` callbacks, one sample each: what the stream
// would actually play, so a click train can be read frame by frame.
static std::vector<float> Tap(int frames, float input = 0.0f)
{
  std::vector<float> out;
  out.reserve(static_cast<size_t>(frames));
  for (int i = 0; i < frames; ++i) out.push_back(Block(input));
  return out;
}

// The loudest sample of a stretch, positive or negative: how strong a click is.
static float PeakOf(const std::vector<float>& v, int from, int to)
{
  float peak = 0.0f;
  for (int i = from; i < to && i < static_cast<int>(v.size()); ++i)
    peak = std::max(peak, std::fabs(v[static_cast<size_t>(i)]));
  return peak;
}

// Sign changes: the way to tell a TI from a TA without a FFT, since a higher
// tone crosses zero more often in the same number of frames.
static int Crossings(const std::vector<float>& v, int from, int to)
{
  int n = 0;
  for (int i = from + 1; i < to && i < static_cast<int>(v.size()); ++i) {
    const float a = v[static_cast<size_t>(i - 1)];
    const float b = v[static_cast<size_t>(i)];
    if ((a < 0.0f) != (b < 0.0f) && std::fabs(a) > 0.01f && std::fabs(b) > 0.01f) ++n;
  }
  return n;
}

// The click onsets inside a capture: the first frame of each burst, so the beat
// spacing can be measured instead of assumed. `gap` is how many quiet frames a
// burst needs to finish before the next one counts, because a sine crosses zero
// in the middle of itself.
static std::vector<int> Onsets(const std::vector<float>& v, float floor, int gap)
{
  std::vector<int> at;
  int quiet = gap;
  for (int i = 0; i < static_cast<int>(v.size()); ++i) {
    if (std::fabs(v[static_cast<size_t>(i)]) > floor) {
      if (quiet >= gap) at.push_back(i);
      quiet = 0;
    } else {
      ++quiet;
    }
  }
  return at;
}

// Base state every section starts from: no loops, no grid, no count-in and the
// REC END quantize, where a press takes effect on the spot unless it would put a
// playhead in the middle of the groove.
static void ResetSession()
{
  ChannelClear(0);
  ChannelClear(1);
  g_mixer.ch[0].measure.store(kMeasureAuto, std::memory_order_relaxed);
  g_mixer.ch[1].measure.store(kMeasureAuto, std::memory_order_relaxed);
  g_measurePref[0] = kMeasureAuto;
  g_measurePref[1] = kMeasureAuto;
  g_quantize.store(0);
  // The factory order of the unit: a take that reaches the end of the loop keeps
  // writing as an overdub instead of stopping there.
  g_recAction.store(kRecActionOverdub);
  g_countInRec.store(0);
  g_countInPlay.store(0);
  g_metronome.store(0);
  g_tempo.store(120.0);
  g_beatNum.store(4);
  g_beatDen.store(4);
  g_drv.srCurrent.store(4800.0);
  g_drv.srWanted = 4800.0;
  g_loopLenPref = 0;
  ClearSessionGrid();
  g_fadeMeasures.store(1);
  g_posOrigin.store(0);
  for (int i = 0; i < 2; ++i) {
    MixerChannel& ch = g_mixer.ch[i];
    ch.allStart.store(1);
    ch.startMode.store(kStartImmediate);
    ch.stopMode.store(kStopImmediate);
    ch.reverse.store(0);
    ch.oneShot.store(0);
    // The factory state of the unit: every track follows the loop length.
    ch.loopSync.store(1);
    g_loopSyncPref[i] = 1;
    ch.stopAt.store(0);
    ch.fadingOut.store(0);
    ch.playFade.store(kUnity);
    ch.fadeStep.store(0);
  }
}

int main()
{
  g_drv.loaded = true;
  g_drv.started = true;
  g_mixer.count.store(2);
  g_masterGain.store(1.0f);
  g_mixer.ch[0].gain.store(1.0f);
  g_mixer.ch[1].gain.store(1.0f);
  MakeStream(1);
  ResetSession();

  const unsigned mf = MF();
  const unsigned bf = BF();
  Check(mf == 9600, "120 BPM 4/4 a 4800 Hz: una misura = 9600 frame");
  Check(bf == 2400, "una battuta = 2400 frame");

  // ------------------------------------------- 1: the first take sets the grid
  ChannelRec(0);
  LetTakeStart(0);
  Check(IsRec(0), "ch1 in REC");
  Check(g_loopFrames.load() == 0, "nessuna griglia prima del primo loop");

  const unsigned short_take = 4000;
  for (unsigned i = 0; i < short_take; ++i) Block(0.0f);
  Check(LenOf(0) == short_take, "ch1 registra i suoi 4000 campioni");
  ChannelRec(0);   // FINE REC
  Check(IsPlay(0), "ch1 va in PLAY");
  Check(LenOf(0) == mf, "un take da 4000 viene allungato alla battuta (9600)");
  Check(g_gridMeasures.load() == 1, "la griglia AUTO si arrotonda a misura intera");
  Check(g_loopFrames.load() == mf, "la griglia vale 9600 frame");
  Check(g_loopRate.load() == 4800.0, "la griglia ricorda il sample rate");

  bool padded = true;
  for (unsigned i = short_take; i < mf; ++i)
    if (std::fabs(Data(0)[i]) > 1e-6f) padded = false;
  Check(padded, "la coda quantizzata e silenzio, non spazzatura del buffer");
  bool kept = true;
  for (unsigned i = 0; i < short_take; ++i)
    if (std::fabs(Data(0)[i]) > 1e-6f) kept = false;   // recorded silence on silence
  Check(kept, "la parte registrata resta intatta");

  // ------------------------------------------- 2: the grid caps the other loops
  AlignBar();
  const float base = 0.1f, step = 0.5f / static_cast<float>(mf);
  // Il confine del giro non e' un muro: arrivata li' la presa ripassa in overdub
  // (Azione Rec, il valore dell'unita') e serve la pressione dopo per chiuderla.
  ChannelRec(1);
  LetTakeStart(1);
  for (unsigned i = 0; i < mf && IsRec(1); ++i) Block(base + static_cast<float>(i) * step);
  Check(LenOf(1) == mf, "ch2 si ferma alla griglia, non uno di piu");
  Check(IsDub(1), "arrivata alla griglia ch2 ripassa in OVERDUB, non si ferma");
  ChannelOverdub(1);
  Check(IsPlay(1), "la pressione dopo il confine chiude ch2 in PLAY");
  Check(g_gridMeasures.load() == 1, "la griglia resta 1 misura");

  bool contentOk = true;
  for (unsigned i = 0; i < mf; ++i)
    if (std::fabs(Data(1)[i] - (base + static_cast<float>(i) * step)) > 1e-5f) contentOk = false;
  Check(contentOk, "ch2 tiene tutti i suoi 9600 campioni, nessuno tagliato");

  // ---------------------------------------- 3: a short take still fills a bar
  AlignBar();
  Record(0, 200);
  Check(LenOf(0) == mf, "un take da 200 frame viene quantizzato alla battuta");
  Check(g_gridMeasures.load() == 1, "un loop corto non cambia la griglia");

  // -------------------------------------- 4: the loop plays in full and wraps
  ChannelStop(0);
  ChannelStop(1);
  ChannelPlay(1);
  LetTakeStart(1);
  bool order = true;
  for (unsigned i = 0; i < mf; ++i) {
    const float o = Block(0.0f);
    if (std::fabs(o - (base + static_cast<float>(i) * step)) > 1e-4f) order = false;
  }
  Check(order, "ch2 suona tutti i 9600 campioni nell'ordine giusto");
  const float wrapped = Block(0.0f);
  Check(std::fabs(wrapped - base) < 1e-4f, "ch2 riparte dal primo campione");

  // ------------------------------------------------------ 5: play restarts
  g_mixer.ch[1].playPos.store(17);
  ChannelStop(1);
  Check(g_mixer.ch[1].playPos.load() == 0, "STOP azzera la posizione");
  Check(ModeOf(1) == static_cast<int>(LooperMode::STOPPED), "ch2 e STOPPED");
  g_mixer.ch[1].playPos.store(17);      // posizione sporca: PLAY deve azzerarla
  ChannelPlay(1);
  LetTakeStart(1);
  Check(g_mixer.ch[1].playPos.load() == 0, "PLAY riparte dal primo campione");
  const float firstOut = Block(0.0f);
  Check(std::fabs(firstOut - base) < 1e-4f, "uscita = primo campione del loop");

  // ------------------------------------------------------- 6: mute (import)
  // The strip has no mute button because the unit has none: the state only
  // arrives with a project, and the mixing path still has to honour it.
  ChannelStop(1); ChannelPlay(1); LetTakeStart(1);
  g_mixer.ch[1].mute.store(1, std::memory_order_release);
  Check(g_mixer.ch[1].mute.load() == 1, "mute importato azzera l'uscita del canale");
  float out = Block(0.25f);
  Check(std::fabs(out - 0.25f) < 1e-4f, "mutato: in uscita solo l'ingresso");
  Check(IsPlay(1), "mutato: il loop continua a girare");
  g_mixer.ch[1].mute.store(0, std::memory_order_release);
  Check(g_mixer.ch[1].mute.load() == 0, "mute rimosso dall'importazione");
  ChannelStop(1); ChannelPlay(1); LetTakeStart(1);
  out = Block(0.25f);
  Check(std::fabs(out - (0.25f + base)) < 1e-4f, "smutato: ingresso + loop");

  // --------------------------------------------- 7: re-record hits the cap
  ChannelStop(1);
  Record(1, 3 * mf, 0.0f, 0.0f);
  Check(LenOf(1) == mf && IsPlay(1), "re-record di ch2 si ferma alla griglia");

  // ------------------------------------------------ 8: clear releases the grid
  ChannelClear(0);
  Check(g_loopFrames.load() == mf, "griglia resta finche un loop e in piedi");
  ChannelClear(1);
  Check(g_loopFrames.load() == 0, "griglia liberata quando non resta nessun loop");
  Check(g_gridMeasures.load() == 0, "misura azzerata insieme alla griglia");

  AlignBar();
  Record(1, 2 * mf);   // exactly two bars, closed by the grid itself
  Check(LenOf(1) == 2 * mf, "il nuovo primo loop dura 2 misure");
  Check(g_gridMeasures.load() == 2, "il nuovo primo loop ridefinisce la griglia");
  Check(g_loopFrames.load() == 2 * mf, "la griglia vale 19200 frame");

  // ------------------------------------------ 9: rate change drops the grid
  g_drv.srCurrent.store(9600.0);
  ChannelRec(0);
  Check(g_gridMeasures.load() == 0 && g_loopFrames.load() == 0,
        "cambio di rate: griglia azzerata al REC");

  // ------------------------------------ 10: one take at a time (exclusion)
  ResetSession();
  AlignBar();
  Record(0, mf);
  Check(g_gridMeasures.load() == 1, "il take chiuso fissa la griglia a 1 misura");
  ChannelRec(1);
  Check(IsPlay(0), "REC su ch2 chiude il take di ch1");
  Check(ModeOf(1) == static_cast<int>(LooperMode::REC), "ch2 entra in REC");
  RunSilence(300);
  ChannelRec(1);
  Check(LenOf(1) == mf && IsPlay(1), "ch2 chiude quantizzato alla battuta");

  // ------------------------------ 11: overdub is closed by a take elsewhere
  AlignBar();
  ChannelOverdub(0);
  LetTakeStart(0);
  Check(IsDub(0), "ch1 in OVERDUB");
  ChannelRec(1);
  Check(IsPlay(0), "REC su ch2 chiude l'overdub di ch1");
  Check(ModeOf(1) == static_cast<int>(LooperMode::REC), "ch2 riparte in REC");
  ChannelRec(1);

  // --------------------- 12: cosa succede al confine del giro (Azione Rec)
  ResetSession();
  AlignBar();
  Check(g_recAction.load() == kRecActionOverdub, "ch1: Azione Rec parte da REC->OVERDUB");
  g_mixer.ch[0].measure.store(1, std::memory_order_relaxed);   // one bar, auto-close
  ChannelRec(0);
  LetTakeStart(0);
  RunSilence(static_cast<int>(mf) - 1);
  Check(IsRec(0), "un frame prima della fine ch1 registra ancora");
  RunSilence(1);
  Check(IsDub(0), "a fine misura ch1 passa a OVERDUB (non PLAY)");
  Check(LenOf(0) == mf, "il loop resta di una misura");
  const float before = Data(0)[0];
  Block(0.5f);
  Check(std::fabs(Data(0)[0] - (before + 0.5f)) < 1e-5f,
        "in OVERDUB il campione corrente riceve l'ingresso");
  ChannelOverdub(0);   // back to PLAY
  // The other value of the same parameter closes the take on the boundary.
  g_recAction.store(kRecActionPlay);
  ChannelClear(0);
  ChannelRec(0);
  LetTakeStart(0);
  RunSilence(static_cast<int>(mf) - 1);
  RunSilence(1);
  Check(IsPlay(0) && !IsDub(0), "con Azione Rec REC->PLAY la fine misura chiude la presa");

  // ------------------------------------------------- 13: undo multilivello
  ResetSession();
  AlignBar();
  Record(0, mf);
  Check(LenOf(0) == mf && IsPlay(0), "ch1: loop base di 1 misura");
  Check(TakeOf(0) == 1, "il loop base e il take 1");

  Overdub(0, 0.10f);
  Check(TakeOf(0) == 2 && std::fabs(Data(0)[0] - 0.10f) < 1e-5f, "take 2 = base + 0.1");
  Overdub(0, 0.20f);
  Check(TakeOf(0) == 3 && std::fabs(Data(0)[0] - 0.30f) < 1e-4f, "take 3 = base + 0.3");
  Check(UndoDepth(0) == 3, "tre livelli di storia");

  ChannelUndo(0);
  Check(TakeOf(0) == 2 && std::fabs(Data(0)[0] - 0.10f) < 1e-5f, "UNDO scende al take 2");
  Check(UndoDepth(0) == 2, "un livello in meno dopo l'annullamento");
  Check(TakeOf(0) == 2, "l'annullamento resta, non c'e' ripristino da fare");
  Overdub(0, 0.05f);
  Check(TakeOf(0) == 3 && std::fabs(Data(0)[0] - 0.15f) < 1e-4f,
        "la presa dopo UNDO riparte dal take 2");

  ChannelUndo(0);
  ChannelUndo(0);
  Check(TakeOf(0) == 1 && std::fabs(Data(0)[0]) < 1e-6f, "due UNDO riportano al loop base");

  // ---------------------------------- 14: a take shorter than the loop history
  ResetSession();
  AlignBar();
  Record(0, 2 * mf);   // two bars while no grid exists: the take keeps running
  Check(LenOf(0) == 2 * mf && g_gridMeasures.load() == 2, "due misure = griglia da 2");
  ChannelClear(0);
  ChannelClear(1);

  // --------------------------------- 15: undoing the only loop releases grid
  ResetSession();
  AlignBar();
  Record(0, mf);
  Check(g_loopFrames.load() == mf, "griglia da 1 misura dopo il loop base");
  Record(1, mf);
  ChannelClear(0);
  Check(g_loopFrames.load() == mf, "griglia resta finche il loop di ch2 esiste");
  ChannelUndo(1);   // that take started from nothing: undo means no loop at all
  Check(LenOf(1) == 0, "UNDO riporta ch2 al vuoto");
  Check(g_loopFrames.load() == 0, "senza loop la griglia si libera");
  Check(ModeOf(1) == static_cast<int>(LooperMode::STOPPED), "senza loop: STOPPED");

  // ----------------------------------- 16: multi-level history and counter
  ResetSession();
  AlignBar();
  Check(TakeOf(0) == 0 && !UndoReady(0), "AZZERA azzera la storia e il contatore");
  Record(0, mf);
  Check(TakeOf(0) == 1 && LenOf(0) == mf && UndoDepth(0) == 1, "take 1 in storia");
  for (int i = 0; i < 20; ++i) Overdub(0, 0.01f);
  Check(TakeOf(0) == 21, "contatore oltre i 3 livelli");
  for (int i = 0; i < 20; ++i) ChannelUndo(0);
  Check(TakeOf(0) == 1, "UNDO percorre tutti i livelli");
  Check(std::fabs(Data(0)[0]) < 1e-6f, "ritorna al loop base pulito");
  Check(UndoReady(0), "resta l'ultimo livello, quello prima del loop base");
  ChannelUndo(0);
  Check(LenOf(0) == 0 && ModeOf(0) == static_cast<int>(LooperMode::STOPPED),
        "l'ultimo UNDO toglie anche il loop base");
  Check(!UndoReady(0), "fondo della storia: nessun altro livello");
  ChannelUndo(0);
  Check(TakeOf(0) == 0 && LenOf(0) == 0, "un annullamento di troppo non fa niente");

  // ------------------------------------- 17: a fixed Measure closes the take
  ResetSession();
  AlignBar();
  g_mixer.ch[0].measure.store(2, std::memory_order_relaxed);
  Check(TakeFrameLimit(g_mixer.ch[0], 4800.0) == 2 * mf, "Measure 2 = 2 battute di limite");
  ChannelRec(0);
  LetTakeStart(0);
  RunSilence(static_cast<int>(2 * mf) + 500);   // nobody presses FINE REC
  Check(LenOf(0) == 2 * mf && IsDub(0), "Measure 2 chiude la presa da sola, in OVERDUB");
  ChannelOverdub(0);
  Check(IsPlay(0), "la pressione dopo chiude anche la Measure 2 in PLAY");
  Check(g_gridMeasures.load() == 2, "la griglia del giro prende 2 misure");

  // ------ 18: FREE outside Loop Sync keeps exactly what was played (free track)
  ResetSession();
  AlignBar();
  g_mixer.ch[0].loopSync.store(0, std::memory_order_relaxed);
  g_mixer.ch[0].measure.store(kMeasureFree, std::memory_order_relaxed);
  ChannelRec(0);
  LetTakeStart(0);
  RunSilence(50);
  ChannelRec(0);
  Check(LenOf(0) == 50, "FREE senza sync: il loop dura 50 frame, non viene quantizzato");
  Check(g_gridMeasures.load() == 1 && g_loopFrames.load() == mf,
        "la griglia del giro nasce comunque a misura intera");
  g_mixer.ch[1].loopSync.store(0, std::memory_order_relaxed);
  g_mixer.ch[1].measure.store(kMeasureFree, std::memory_order_relaxed);
  ChannelRec(1);
  LetTakeStart(1);
  RunSilence(static_cast<int>(mf) + 44);
  Check(IsRec(1), "FREE senza sync: la griglia non ferma la registrazione");
  ChannelRec(1);
  Check(LenOf(1) == mf + 44, "FREE senza sync: anche la chiusura manuale lascia 9644");

  // ------------------------------ 19: the grid still caps the AUTO channels
  AlignBar();
  g_mixer.ch[0].loopSync.store(1, std::memory_order_relaxed);   // back to the default
  g_mixer.ch[0].measure.store(kMeasureAuto, std::memory_order_relaxed);
  ChannelStop(0);
  ChannelStop(1);
  Record(0, 3 * mf);
  Check(LenOf(0) == mf && IsPlay(0), "AUTO torna a fermarsi alla griglia");

  // ------------------------------------- 20: Quantize MEASURE waits for a bar
  ResetSession();
  AlignBar();
  Record(1, mf);            // a loop, so the grid exists
  ChannelStop(1);
  RunSilence(10);           // now the clock is 10 frames past a bar
  const unsigned long long pressClock = Clock();
  const unsigned long long nextBar = (pressClock / mf + 1) * mf;
  g_quantize.store(1);      // MEASURE
  ChannelRec(0);
  Check(PendingOf(0) == static_cast<int>(LooperMode::REC),
        "Quantize MISURA: il REC resta in attesa della battuta");
  Check(g_mixer.ch[0].pendingAt.load() == nextBar, "atteso = prossima battuta");
  Check(!IsRec(0), "REC non ancora iniziato");
  RunSilence(static_cast<int>(nextBar - pressClock) - 1);
  Check(!IsRec(0), "un frame prima della battuta il REC non e partito");
  RunUntil(nextBar);
  Check(!IsRec(0), "il clock e sulla battuta: il take parte nel callback successivo");
  RunSilence(1);
  Check(IsRec(0) && PendingOf(0) < 0, "Quantize MISURA: il REC parte sulla battuta");
  ChannelRec(0);

  // STOP while waiting cancels the take
  ResetSession();
  g_quantize.store(1);
  RunSilence(5);
  ChannelRec(0);
  Check(PendingOf(0) >= 0, "REC in attesa dopo un press");
  ChannelStop(0);
  Check(PendingOf(0) < 0 && !IsRec(0), "STOP annulla il take in attesa");
  Check(g_countInUntil.load() == 0, "l'annullamento spegne anche il click");

  // A second press on the same pad cancels the pending take
  ResetSession();
  g_quantize.store(1);
  RunSilence(5);
  ChannelRec(0);
  Check(PendingOf(0) == static_cast<int>(LooperMode::REC), "REC in attesa");
  ChannelRec(0);
  Check(PendingOf(0) < 0 && !IsRec(0), "REC di nuovo: il take in attesa si annulla");

  // ---------------------------------------- 21: Quantize BEAT waits a beat
  ResetSession();
  AlignBar();
  Record(1, mf);
  g_quantize.store(2);      // BEAT
  RunSilence(static_cast<int>(bf / 2));   // halfway into a beat
  const unsigned long long dubClock = Clock();
  const unsigned long long nextBeat = (dubClock / bf + 1) * bf;
  const unsigned long long nextBarAfter = (dubClock / mf + 1) * mf;
  ChannelOverdub(1);
  const unsigned long long dubAt = g_mixer.ch[1].pendingAt.load();
  Check(PendingOf(1) == static_cast<int>(LooperMode::OVERDUB),
        "Quantize BATTUTA: l'overdub attende il confine");
  Check(dubAt == nextBeat, "l'attesa cade sul beat, non sulla misura");
  Check(dubAt < nextBarAfter, "il beat arriva prima della battuta");
  RunUntil(nextBeat);
  Check(!IsDub(1), "sul beat il take deve ancora partire");
  RunSilence(1);
  Check(IsDub(1) && PendingOf(1) < 0, "Quantize BATTUTA: l'overdub parte sul beat");
  ChannelOverdub(1);

  // With BEAT a recording still waits for the bar, not the beat
  ResetSession();
  AlignBar();
  Record(1, mf);
  ChannelStop(1);
  RunSilence(static_cast<int>(bf / 2));   // mid-beat, mid-bar
  g_quantize.store(2);
  const unsigned long long recClock = Clock();
  ChannelRec(0);
  const unsigned long long recAt = g_mixer.ch[0].pendingAt.load();
  Check(recAt == (recClock / mf + 1) * mf, "Quantize BATTUTA: il REC aspetta la battuta");
  RunUntil(recAt);
  Check(!IsRec(0), "il REC non e ancora partito");
  RunSilence(1);
  Check(IsRec(0), "il REC parte sulla battuta");
  ChannelRec(0);

  // ---------------------------------------- 22: count-in before a recording
  ResetSession();
  AlignBar();
  g_countInRec.store(1);
  const unsigned long long cinStart = Clock();
  ChannelRec(0);
  Check(PendingOf(0) == static_cast<int>(LooperMode::REC), "count-in: il take e atteso");
  Check(g_countInUntil.load() == cinStart + mf, "count-in: una misura di click");
  Check(!IsRec(0), "count-in: la registrazione non e ancora iniziata");

  float loudest = 0.0f;
  int clicked = 0;
  int bursts = 0;
  bool inClick = false;
  int silentRun = 0;
  for (unsigned long long f = Clock(); f < cinStart + mf; ++f) {
    const float o = Block(0.0f);
    const bool loud = std::fabs(o) > 1e-4f;
    if (loud) {
      ++clicked;
      if (!inClick) ++bursts;
      inClick = true;
      silentRun = 0;
    } else if (++silentRun > static_cast<int>(bf / 2)) {
      inClick = false;   // a new burst needs half a beat of silence first
    }
    if (std::fabs(o) > std::fabs(loudest)) loudest = o;
  }
  Check(std::fabs(loudest) > 0.05f, "count-in: l'uscita porta il click");
  Check(bursts == static_cast<int>(g_beatNum.load()),
        "count-in: un click per ogni battuta della misura");
  Check(clicked > 0 && clicked < static_cast<int>(mf / 2),
        "count-in: il click e un burst corto, non un tono continuo");
  Check(LenOf(0) == 0, "count-in: niente finisce nel loop");
  RunSilence(1);
  Check(IsRec(0) && g_countInUntil.load() == 0, "finito il count-in parte il REC");
  Check(LenOf(0) == 1, "il callback che avvia il REC scrive gia il primo frame");
  RunSilence(static_cast<int>(mf) - 1);
  Check(LenOf(0) == mf, "dopo il count-in il take riempie la misura");
  ChannelRec(0);
  Check(g_gridMeasures.load() == 1, "il take chiuso dopo il count-in fissa la griglia");

  // A count-in is skipped while something is already playing
  ResetSession();
  AlignBar();
  g_countInRec.store(1);
  Record(1, mf);
  Check(IsPlay(1), "ch2 suona");
  g_mixer.ch[0].measure.store(kMeasureAuto, std::memory_order_relaxed);
  ChannelRec(0);
  Check(g_countInUntil.load() == 0, "count-in saltato: qualcosa gira gia");
  Check(IsRec(0), "ch1 registra subito");
  ChannelRec(0);

  // Count-in for PLAY as well
  ResetSession();
  AlignBar();
  Record(0, mf);
  ChannelStop(0);
  g_countInPlay.store(1);
  const unsigned long long playPress = Clock();
  ChannelPlay(0);
  Check(PendingOf(0) == static_cast<int>(LooperMode::PLAY), "count-in anche per PLAY");
  Check(g_countInUntil.load() == playPress + mf, "una misura di click prima del PLAY");
  RunUntil(playPress + mf);
  Check(!IsPlay(0), "il click finisce sulla battuta: il loop deve ancora partire");
  RunSilence(1);
  Check(IsPlay(0) && PendingOf(0) < 0, "dopo il count-in il loop parte");
  Check(!IsDub(0), "il count-in non registra nulla");

  // --------------------------------- 23: tempo moves the grid, not the loops
  ResetSession();
  AlignBar();
  Record(0, mf);
  Check(g_gridMeasures.load() == 1 && g_loopFrames.load() == mf, "griglia a 120 BPM");
  g_tempo.store(240.0);
  RecomputeSessionGrid();
  Check(g_loopFrames.load() == mf / 2, "a 240 BPM la misura vale 4800 frame");
  Check(g_gridMeasures.load() == 1, "il numero di misure non cambia");
  Check(LenOf(0) == mf, "i loop registrati restano come sono");
  g_tempo.store(60.0);
  RecomputeSessionGrid();
  Check(g_loopFrames.load() == 2 * mf, "a 60 BPM la misura vale 19200 frame");

  // ------------------------------------- 24: the time signature moves the grid
  ResetSession();
  AlignBar();
  Record(0, mf);
  g_beatNum.store(2);
  g_beatDen.store(4);   // 2/4: half a bar at the same tempo
  RecomputeSessionGrid();
  Check(MF() == mf / 2, "in 2/4 una misura vale meta");
  Check(g_loopFrames.load() == mf / 2, "la griglia segue il nuovo Beat");
  Check(LenOf(0) == mf, "il loop resta della sua lunghezza reale");

  // ------------------------ 25: an eighth-note meter uses the same beat math
  ResetSession();
  g_beatNum.store(6);
  g_beatDen.store(8);   // 6/8 = three quarters of a 4/4 bar
  Check(MF() == static_cast<unsigned>(mf * 0.75), "6/8 a 120 BPM = 7200 frame");
  Check(BF() == static_cast<unsigned>(mf * 0.75) / 6, "6/8: un beat = 1200 frame");

  // ------------- 26: a fixed loop length is a setting, not a captured grid
  ResetSession();
  g_loopLenPref = 2;  // what "Misure del loop = 2" stores in the ini
  ClearSessionGrid();
  Check(g_gridMeasures.load() == 2, "la lunghezza fissa sopravvive a un clear");
  Check(g_loopFrames.load() == 2 * MF(), "la griglia fissa resta espressa in frame");

  AlignBar();
  Record(0, 2 * MF());
  Check(LenOf(0) == 2 * MF(), "il take si chiude alla lunghezza fissa");
  ChannelClear(0);
  Check(g_gridMeasures.load() == 2 && g_loopFrames.load() == 2 * MF(),
        "cancellato l'ultimo loop la lunghezza fissa rimane");

  ResetSession();
  Check(g_gridMeasures.load() == 0 && g_loopFrames.load() == 0,
        "AUTO resta senza griglia finche un take non la definisce");

  // --------------------- 27: ALL START plays only the tracks marked All Start
  ResetSession();
  g_quantize.store(1);              // MEASURE: a start waits for the next bar
  Record(0, mf);
  Record(1, mf);
  ChannelStop(0);
  ChannelStop(1);
  Check(!IsPlay(0) && !IsPlay(1), "le due piste sono ferme prima del gruppo");
  g_mixer.ch[0].allStart.store(1);
  g_mixer.ch[1].allStart.store(0);
  while (Clock() % mf != mf / 2) RunSilence(1);   // mid bar: the wait is visible
  AllStartStop();
  Check(PendingOf(0) >= 0, "la pista con All Start attende la battuta");
  Check(PendingOf(1) < 0 && !IsPlay(1), "la pista esclusa da All Start non parte");
  const unsigned long long bar = (Clock() / mf + 1) * mf;
  RunUntil(bar);
  Check(!IsPlay(0), "la pista non anticipa la battuta");
  RunUntil(bar + 1);
  Check(IsPlay(0), "la pista con All Start parte sulla battuta");
  Check(!IsPlay(1) && PendingOf(1) < 0, "la pista esclusa resta ferma");
  Check(g_posOrigin.load() == bar, "il conteggio parte dalla battuta del gruppo");
  AllStartStop();
  Check(!IsPlay(0) && !IsPlay(1), "la seconda pressione ferma tutto");

  // ------------------------------ 28: ALL STOP stops a take that is recording
  ResetSession();
  ChannelRec(0);
  LetTakeStart(0);
  RunSilence(500);
  Check(IsRec(0), "ch1 sta registrando");
  ChannelRec(1);
  LetTakeStart(1);
  RunSilence(300);
  Check(IsRec(1) && ModeOf(0) == static_cast<int>(LooperMode::PLAY),
        "la seconda REC chiude la prima");
  AllStartStop();
  Check(!IsRec(1) && PendingOf(1) < 0, "TUTTI ferma la ripresa in corso");
  Check(LenOf(1) == mf, "quel che era gia stato preso resta nel loop, allungato alla battuta");
  Check(!IsPlay(0), "TUTTI ferma anche le piste che suonano");

  // --------------------------- 29: Start Mode FADE IN ramps the loop level up
  ResetSession();
  g_fadeMeasures.store(1);          // one bar of fade at 4800 Hz = 9600 frames
  Record(0, mf, 0.5f);
  ChannelStop(0);
  g_mixer.ch[0].startMode.store(kStartFadeIn);
  AlignBar();
  ChannelPlay(0);
  Check(IsPlay(0), "la pista con FADE IN parte");
  float first = Block(0.0f);
  Check(std::fabs(first) < 0.01f, "la dissolvenza comincia dal silenzio");
  RunSilence(mf / 2 - 1);
  float half = Block(0.0f);
  Check(half > 0.20f && half < 0.30f, "a meta misura il livello e a meta");
  RunSilence(mf / 2);
  float full = Block(0.0f);
  Check(std::fabs(full - 0.5f) < 0.01f, "finita la dissolvenza il loop e' a pieno");
  Check(g_mixer.ch[0].fadeStep.load() == 0, "la rampa si spegne quando e' a unity");

  // --------------------- 30: Start Mode IMMEDIATE plays at full level at once
  ResetSession();
  Record(0, mf, 0.5f);
  ChannelStop(0);
  AlignBar();
  ChannelPlay(0);
  Check(std::fabs(Block(0.0f) - 0.5f) < 0.01f, "senza FADE IN il loop parte subito");

  // ----------------------- 31: the remaining time follows the take that is on
  ResetSession();
  g_mixer.ch[0].measure.store(2, std::memory_order_relaxed);   // two bars = 19200
  ChannelRec(0);
  LetTakeStart(0);
  RunSilence(4800);
  double left = TimeLeftSeconds(g_mixer.ch[0], ModeOf(0), SessionRate(), Clock());
  Check(std::fabs(left - 3.0) < 0.01, "mancano 3 s alla fine del take (2 misure)");
  RunSilence(2400);
  left = TimeLeftSeconds(g_mixer.ch[0], ModeOf(0), SessionRate(), Clock());
  Check(std::fabs(left - 2.5) < 0.01, "il tempo rimanente scende con la ripresa");
  ChannelStop(0);
  ChannelPlay(1);
  left = TimeLeftSeconds(g_mixer.ch[1], ModeOf(1), SessionRate(), Clock());
  Check(left < 0.0, "una pista ferma non ha tempo rimanente");

  // ----------------------------- 32: Track:Reverse plays the loop backwards
  ResetSession();
  Record(0, mf, 0.1f, 0.00009f);     // data[i] = 0.1 + i*0.00009, still under 1.0
  Check(IsPlay(0) && LenOf(0) == mf, "ch1: loop base di una misura");
  const float last = Data(0)[mf - 1];
  g_mixer.ch[0].reverse.store(1);
  float o1 = Block(0.0f);
  Check(std::fabs(o1 - last) < 1e-5f, "reverse: il primo campione suonato e l'ultimo del loop");
  float o2 = Block(0.0f);
  Check(std::fabs(o2 - Data(0)[mf - 2]) < 1e-5f, "reverse: il secondo e il penultimo");
  RunSilence(static_cast<int>(mf) - 3);
  Check(std::fabs(Block(0.0f) - Data(0)[0]) < 1e-5f,
        "reverse: l'ultimo campione del giro a ritroso e il primo del loop");
  ChannelOverdub(0);
  Check(!IsDub(0), "reverse: l'overdub di un loop gia registrato non e possibile");
  Check(IsPlay(0), "reverse: il canale resta in PLAY");

  // A take that ends while reverse is on plays instead of chaining an overdub.
  ResetSession();
  g_mixer.ch[0].reverse.store(1);
  Record(0, mf, 0.2f);
  Check(IsPlay(0) && !IsDub(0), "reverse: la ripresa chiusa va in PLAY, non in OVERDUB");

  // ------------------------- 33: Track:One-Shot plays one pass and then stops
  ResetSession();
  g_mixer.ch[0].oneShot.store(1);
  Record(0, mf, 0.5f);
  Check(IsPlay(0), "one shot: il loop appena registrato suona");
  Check(g_mixer.ch[0].stopAt.load() == Clock() + mf,
        "one shot: la fine e gia parcheggiata sulla clock a fine misura");
  RunSilence(static_cast<int>(mf) - 1);
  Check(IsPlay(0), "one shot: la pista suona ancora un frame prima della fine");
  RunSilence(1);
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED),
        "one shot: finita la misura la pista si ferma da sola");
  Check(g_mixer.ch[0].stopAt.load() == 0, "one shot: la fine parcheggiata si cancella");
  Check(g_mixer.ch[0].playPos.load() == 0, "one shot: la posizione torna all'inizio");

  // From the play button the single pass is measured from the grid it starts on.
  ResetSession();
  Record(0, mf, 0.5f);
  ChannelStop(0);
  g_mixer.ch[0].oneShot.store(1);
  AlignBar();
  ChannelPlay(0);
  Check(IsPlay(0) && g_mixer.ch[0].stopAt.load() == Clock() + mf,
        "one shot: PLAY arma una sola passata");
  RunSilence(static_cast<int>(mf));
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED), "one shot: si ferma dopo un giro");

  // Retrigger Playback: pressing play again restarts the phrase from the start,
  // on the next boundary of the groove rather than between two beats.
  ResetSession();
  g_mixer.ch[0].oneShot.store(1);
  Record(0, mf, 0.1f, 0.00009f);
  RunSilence(static_cast<int>(mf) / 2);
  const float midValue = Block(0.0f);
  Check(std::fabs(midValue - Data(0)[mf / 2]) < 2e-4f,
        "one shot: a meta misura la testa e a meta del loop");
  const unsigned long long retriggerOrigin = g_posOrigin.load();
  const unsigned long long retriggerClock = Clock();
  ChannelPlay(0);
  const unsigned long long rearm = g_mixer.ch[0].pendingAt.load();
  Check(PendingOf(0) == static_cast<int>(LooperMode::PLAY) && rearm > retriggerClock &&
            (rearm - retriggerOrigin) % mf == 0 && rearm - retriggerClock <= mf,
        "one shot: il riavvio parcheggia sulla battuta dopo la pressione");
  Check(std::fabs(g_mixer.ch[0].stopAt.load() - (rearm + mf)) <= 1,
        "one shot: il riavvio gioca una misura piena dal nuovo inizio");
  RunUntil(rearm);
  const float afterRetrigger = Block(0.0f);
  Check(std::fabs(afterRetrigger - Data(0)[0]) < 1e-5f,
        "one shot: al confine la ripresa riparte dal primo campione");

  // ------------------------ 34: Stop Mode IMMEDIATE stops on the button press
  ResetSession();
  Record(0, mf, 0.5f);
  ChannelStop(0);
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED),
        "arresto IMMEDIATO: la pista si ferma sul pulsante");
  Check(g_mixer.ch[0].stopAt.load() == 0, "arresto IMMEDIATO: nulla resta in attesa");

  // ----------------- 35: Stop Mode LOOP END waits for the end of the measure
  ResetSession();
  Record(0, mf, 0.5f);
  RunSilence(static_cast<int>(mf) / 2);
  g_mixer.ch[0].stopMode.store(kStopLoopEnd);
  ChannelStop(0);
  Check(IsPlay(0), "arresto FINE LOOP: la pista continua fino a fine misura");
  Check(g_mixer.ch[0].stopAt.load() == Clock() + mf / 2,
        "arresto FINE LOOP: attende i frame che mancano alla fine del giro");
  ChannelOverdub(0);
  Check(!IsDub(0), "arresto FINE LOOP: l'overdub non e possibile mentre aspetta");
  RunSilence(static_cast<int>(mf) / 2 - 1);
  Check(IsPlay(0), "arresto FINE LOOP: manca ancora un frame");
  RunSilence(1);
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED),
        "arresto FINE LOOP: a fine misura la pista si ferma");

  // A second press during the wait ends the loop right away.
  ResetSession();
  Record(0, mf, 0.5f);
  g_mixer.ch[0].stopMode.store(kStopLoopEnd);
  ChannelStop(0);
  const unsigned long long waited = Clock();
  RunSilence(100);
  ChannelStop(0);
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED),
        "arresto FINE LOOP: una seconda pressione ferma subito");
  Check(g_mixer.ch[0].stopAt.load() == 0, "arresto FINE LOOP: l'attesa si cancella");
  Check(Clock() - waited < mf, "arresto FINE LOOP: la pista non ha finito il giro");

  // ---------------------- 36: Stop Mode FADE OUT lowers the level over Fade Time
  ResetSession();
  g_fadeMeasures.store(1);           // 9600 frames of fade
  Record(0, mf, 0.5f);
  AlignBar();
  g_mixer.ch[0].stopMode.store(kStopFadeOut);
  ChannelStop(0);
  Check(IsPlay(0), "arresto FADE OUT: la pista continua mentre cala");
  Check(g_mixer.ch[0].fadingOut.load() == 1, "arresto FADE OUT: la rampa e armata");
  RunSilence(static_cast<int>(mf) / 2);
  float mid = Block(0.0f);
  Check(mid > 0.10f && mid < 0.40f, "arresto FADE OUT: a meta dissolvenza il livello e a meta");
  RunSilence(static_cast<int>(mf) / 2 - 2);
  float tail = Block(0.0f);
  Check(std::fabs(tail) < 0.02f, "arresto FADE OUT: la coda e quasi silenziosa");
  RunSilence(2);
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED) &&
        g_mixer.ch[0].fadingOut.load() == 0,
        "arresto FADE OUT: finita la dissolvenza la pista si ferma");
  Check(g_mixer.ch[0].playFade.load() == kUnity,
        "arresto FADE OUT: la rampa torna a unity per la partenza successiva");

  // Stop Mode belongs to the track: another channel still stops immediately.
  ResetSession();
  Record(0, mf, 0.4f);
  Record(1, mf, 0.3f);
  g_mixer.ch[0].stopMode.store(kStopFadeOut);
  ChannelStop(1);
  Check(ModeOf(1) == static_cast<int>(LooperMode::STOPPED) && IsPlay(0),
        "arresto: il modo e per pista, ch2 si ferma e ch1 continua");

  // ------------- 37: Loop Sync ON (the factory default) binds takes to the loop
  ResetSession();
  g_mixer.ch[0].measure.store(kMeasureFree, std::memory_order_relaxed);
  g_mixer.ch[1].measure.store(kMeasureFree, std::memory_order_relaxed);
  AlignBar();
  Record(0, 4000);
  Check(g_gridMeasures.load() == 1, "loop sync: la prima frase definisce la Loop Length");
  Check(LenOf(0) == mf, "loop sync: la frase corta viene allungata alla Loop Length");
  bool syncPad = true;
  for (unsigned i = 4000; i < mf; ++i)
    if (std::fabs(Data(0)[i]) > 1e-6f) syncPad = false;
  Check(syncPad, "loop sync: la coda aggiunta e silenzio");

  AlignBar();
  const float syncBase = 0.1f, syncStep = 0.5f / static_cast<float>(mf);
  Record(1, 2 * mf, syncBase, syncStep);
  Check(LenOf(1) == mf, "loop sync: la seconda frase viene chiusa alla Loop Length");
  bool syncKept = true;
  for (unsigned i = 0; i < mf; ++i)
    if (std::fabs(Data(1)[i] - (syncBase + static_cast<float>(i) * syncStep))
        > 1e-5f) syncKept = false;
  Check(syncKept, "loop sync: la parte tenuta all'inizio della frase resta intatta");
  ChannelStop(0); ChannelStop(1);
  ChannelPlay(0); ChannelPlay(1);
  LetTakeStart(0); LetTakeStart(1);
  bool sameLoop = true;
  for (unsigned i = 0; i < mf; ++i) {
    Block(0.0f);
    const float a = g_mixer.ch[0].playPos.load();
    const float b = g_mixer.ch[1].playPos.load();
    if (a != b) sameLoop = false;
  }
  Check(sameLoop, "loop sync: le due piste restano in fase per tutto il giro");

  // ----------------------- 38: Loop Sync OFF keeps the length the player gave
  ResetSession();
  g_mixer.ch[0].measure.store(kMeasureFree, std::memory_order_relaxed);
  g_mixer.ch[1].measure.store(kMeasureFree, std::memory_order_relaxed);
  AlignBar();
  Record(0, mf);
  Check(LenOf(0) == mf && g_loopFrames.load() == mf, "sync OFF: la pista 1 fissa il giro");
  g_mixer.ch[1].loopSync.store(0, std::memory_order_relaxed);
  AlignBar();
  Record(1, 13000, syncBase, syncStep);
  Check(LenOf(1) == 13000, "sync OFF: la pista tiene la sua durata, non viene tagliata");
  Check(g_loopFrames.load() == mf && g_gridMeasures.load() == 1,
        "sync OFF: la griglia di sessione non cambia");
  AlignBar();
  Record(0, 700);
  Check(LenOf(0) == mf, "sync ON: una ripresa successiva torna comunque alla Loop Length");

  // The cut is remembered, not thrown away: with the sync off again the track
  // loops at the length of its own phrase, like the unit.
  SetTrackLoopSync(g_mixer.ch[1], 1);
  Check(LenOf(1) == mf, "sync acceso: la frase da 13000 si chiude a 9600");
  Check(g_mixer.ch[1].phraseFrames.load() == 13000,
        "sync acceso: la durata propria della frase resta ricordata");
  SetTrackLoopSync(g_mixer.ch[1], 0);
  Check(LenOf(1) == 13000, "sync spento: la frase riprende la sua durata");
  bool tailKept = true;
  for (unsigned i = mf; i < 13000; ++i)
    if (std::fabs(Data(1)[i] - (syncBase + static_cast<float>(i) * syncStep)) > 1e-5f)
      tailKept = false;
  Check(tailKept, "sync spento: la coda oltre il giro non era stata cancellata");

  // ------------------ 39: with Loop Sync OFF the Measure of the track is inert
  ResetSession();
  AlignBar();
  Record(0, mf);
  Check(g_gridMeasures.load() == 1 && g_loopFrames.load() == mf,
        "sync OFF: la griglia la fa da padrone solo alle piste syncate");
  g_mixer.ch[1].loopSync.store(0, std::memory_order_relaxed);
  g_mixer.ch[1].measure.store(1, std::memory_order_relaxed);
  ChannelRec(1);
  LetTakeStart(1);
  RunSilence(static_cast<int>(mf) + 400);
  Check(IsRec(1), "sync OFF: la misura 1 non chiude il take da sola");
  ChannelRec(1);
  Check(LenOf(1) == mf + 400, "sync OFF: il take chiuso a mano resta piu lungo della misura");
  Check(g_gridMeasures.load() == 1 && g_loopFrames.load() == mf && LenOf(1) > g_loopFrames.load(),
        "sync OFF: la griglia non cambia, la pista suona fuori dal giro");

  // ------- 40: the settings live in the ini and a missing key keeps the default
  ResetSession();
  char tempDir[MAX_PATH] = {};
  GetTempPathA(sizeof(tempDir), tempDir);
  char savedIni[MAX_PATH];
  std::memcpy(savedIni, g_iniPath, sizeof(savedIni));
  std::sprintf(g_iniPath, "%sctindylooper-loopsync.ini", tempDir);
  DeleteFileA(g_iniPath);

  // Nothing saved yet: the track starts where the unit starts.
  LoadTimingSettings();
  Check(g_mixer.ch[1].loopSync.load() == 1, "ini vuoto: Loop Sync ON come il 505");
  Check(g_mixer.ch[1].measure.load() == kMeasureFree, "ini vuoto: Measure FREE come il 505");
  Check(g_loopSyncPref[1] == 1 && g_measurePref[1] == kMeasureFree,
        "ini vuoto: anche lo slot vuoto parte dai default del 505");

  g_mixer.ch[1].loopSync.store(0, std::memory_order_relaxed);
  g_mixer.ch[1].measure.store(3, std::memory_order_relaxed);
  SaveTimingSettings();
  char key[24], value[16];
  std::sprintf(key, "Channel%dLoopSync", 2);
  GetPrivateProfileStringA(kIniSectionTiming, key, "?", value, sizeof(value), g_iniPath);
  Check(std::strcmp(value, "0") == 0, "ini: Channel2LoopSync scritto a 0");
  g_mixer.ch[1].loopSync.store(1, std::memory_order_relaxed);
  LoadTimingSettings();
  Check(g_mixer.ch[1].loopSync.load() == 0 && g_loopSyncPref[1] == 0,
        "ini: Channel2LoopSync torna letta come 0");
  Check(g_mixer.ch[0].loopSync.load() == 1, "ini: le altre piste restano syncate");
  Check(g_mixer.ch[1].measure.load() == 3, "ini: la Measure della pista resta salvata");

  DeleteFileA(g_iniPath);
  std::memcpy(g_iniPath, savedIni, sizeof(g_iniPath));

  // ------------------------------------------- 41: il tasto rotondo della pista
  ResetSession();
  AlignBar();
  g_recAction.store(kRecActionOverdub, std::memory_order_relaxed);
  ChannelCycle(0);                       // traccia vuota: si registra
  LetTakeStart(0);
  Check(IsRec(0), "tasto: la traccia vuota entra in registrazione");
  Check(g_mixer.ch[0].led == 1, "tasto: LED rosso in registrazione");
  for (unsigned i = 0; i < 200; ++i) Block(0.1f);
  ChannelCycle(0);                       // chiude la presa e continua
  Check(IsDub(0), "tasto: REC > OVERDUB e' l'ordine di fabbrica");
  Check(g_mixer.ch[0].led == 2, "tasto: LED giallo in sovraincisione");
  const unsigned cycleLen = LenOf(0);
  Check(cycleLen > 0, "tasto: la presa chiusa resta nel buffer");
  ChannelCycle(0);
  Check(IsPlay(0), "tasto: sovraincisione -> riproduzione");
  Check(g_mixer.ch[0].led == 3, "tasto: LED verde in riproduzione");
  ChannelCycle(0);
  Check(IsDub(0), "tasto: riproduzione -> sovraincisione");
  ChannelCycle(0);
  Check(IsPlay(0), "tasto: la riproduzione torna");
  Check(LenOf(0) == cycleLen, "tasto: i passaggi non cambiano la durata del loop");

  // Arrestata: il tasto rimette in riproduzione la frase che c'e' gia'.
  ChannelStop(0);
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED), "tasto: traccia arrestata");
  Check(g_mixer.ch[0].led == 0, "tasto: LED spento quando la traccia e' arrestata");
  ChannelCycle(0);
  Check(IsPlay(0), "tasto: una frase registrata parte in riproduzione");

  // Rec Action = REC > PLAY: la presa finisce in riproduzione, senza dub.
  ChannelStop(0);
  ChannelClear(0);
  g_recAction.store(kRecActionPlay, std::memory_order_relaxed);
  ChannelCycle(0);
  LetTakeStart(0);
  for (unsigned i = 0; i < 120; ++i) Block(0.1f);
  ChannelCycle(0);
  Check(IsPlay(0), "tasto: con REC > PLAY la presa si apre in riproduzione");

  // ------------------ 42: il tasto rotondo lampeggia per il solo arresto in coda
  ResetSession();
  Record(0, mf, 0.1f);
  Overdub(0, 0.2f);
  UpdateChannelStrip(0);
  Check(UndoReady(0), "la pista ha un take da annullare");
  Check(g_mixer.ch[0].blink == 0,
        "l'Undo non fa lampeggiare niente: si preme sul pulsante della striscia");
  g_mixer.ch[0].stopMode.store(kStopLoopEnd);
  ChannelStop(0);
  Check(StopPending(g_mixer.ch[0]), "arresto in coda armato");
  UpdateChannelStrip(0);
  Check(g_mixer.ch[0].blink == 3, "arresto in coda: il tasto lampeggia verde");
  RunSilence(static_cast<int>(mf) + 2);
  UpdateChannelStrip(0);
  Check(!StopPending(g_mixer.ch[0]) && g_mixer.ch[0].blink == 0,
        "arresto raggiunto: il tasto torna spento");

  // ------------------ 43: la tastiera, una colonna di chiavi per ogni pista
  const BYTE kRowCycle[8] = {'1', '2', '3', '4', '5', '6', '7', '8'};
  const BYTE kRowStop[8]  = {'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I'};
  const BYTE kRowUndo[8]  = {'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K'};
  int kIdx = -1, kAct = -1;
  bool keysOk = true;
  for (int c = 0; c < 8; ++c) {
    if (!TrackKeyFor(kRowCycle[c], kIdx, kAct) || kIdx != c || kAct != kKeyCycle) keysOk = false;
    if (!TrackKeyFor(kRowStop[c], kIdx, kAct) || kIdx != c || kAct != kKeyStop) keysOk = false;
    if (!TrackKeyFor(kRowUndo[c], kIdx, kAct) || kIdx != c || kAct != kKeyUndo) keysOk = false;
  }
  Check(keysOk, "tasti: ogni pista ha la sua colonna, 1 q a fino a 8 i k");
  Check(!TrackKeyFor('P', kIdx, kAct) && !TrackKeyFor('9', kIdx, kAct),
        "tasti: fuori dalla griglia la chiave non e' della mixer");
  // The fourth row of the column is the mute of that track, comma key included:
  // its virtual code is not its character, so the table is checked against both.
  const BYTE kRowMute[8] = {'Z', 'X', 'C', 'V', 'B', 'N', 'M', VK_OEM_COMMA};
  bool muteKeysOk = true;
  for (int c = 0; c < 8; ++c)
    if (!TrackKeyFor(kRowMute[c], kIdx, kAct) || kIdx != c || kAct != kKeyMute) muteKeysOk = false;
  Check(muteKeysOk, "tasti: la fila Z zittisce ogni pista, dalla sua colonna fino a ,");

  ChannelStop(0);
  ChannelClear(0);
  Check(HandleTrackKey('1', 0) && IsRec(0), "tasti: 1 mette in registrazione la pista 1");
  Check(HandleTrackKey('2', 0) && IsRec(1), "tasti: 2 mette in registrazione la pista 2");
  Check(HandleTrackKey('Q', 0) && ModeOf(0) == static_cast<int>(LooperMode::STOPPED),
        "tasti: Q arresta la pista 1");
  Check(ModeOf(1) == static_cast<int>(LooperMode::REC), "tasti: Q non tocca la pista 2");
  Check(HandleTrackKey('W', 0) && ModeOf(1) == static_cast<int>(LooperMode::STOPPED),
        "tasti: W arresta la pista 2");
  // A key held down must not run through the modes by itself.
  Check(!HandleTrackKey('1', 0x40000000), "tasti: la ripetizione automatica non conta");
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED), "tasti: ripetuta non cambia nulla");
  // The channels that are not on the mixer swallow their keys without acting.
  const int untouched = ModeOf(0);
  Check(HandleTrackKey('5', 0) && ModeOf(0) == untouched,
        "tasti: la colonna di una pista assente non fa niente");

  Record(0, 200, 0.1f);
  Overdub(0, 0.2f);
  const int takesDone = TakeOf(0);
  Check(HandleTrackKey('A', 0) && TakeOf(0) == takesDone - 1,
        "tasti: A fa Undo sulla pista 1");
  const int afterUndo = TakeOf(0);
  const int modeAfterUndo = ModeOf(0);
  Check(HandleTrackKey('Z', 0) && TakeOf(0) == afterUndo && ModeOf(0) == modeAfterUndo &&
            g_mixer.ch[0].mute.load(),
        "tasti: Z zittisce la pista 1 senza toccarle ne' take ne' modo");
  Check(!HandleTrackKey('Z', 0x40000000) && g_mixer.ch[0].mute.load(),
        "tasti: Z tenuta giu' non la rimette a sentire");
  HandleTrackKey('Z', 0);
  Check(!g_mixer.ch[0].mute.load(), "tasti: ripremuta, la pista torna a uscire");

  // La macchina ha le sue otto piste gia' all'avvio: non c'e' un canale da
  // aggiungere, ne' da tastiera ne' con un pulsante.
  const int savedCount = g_mixer.count.load();
  g_mixer.count.store(kMaxMixerChannels);
  Check(kMaxMixerChannels == 8, "la macchina ha otto piste, tutte gia' all'avvio");
  Check(HandleTrackKey('8', 0) && IsRec(7),
        "tasti: la colonna 8 i k pilota anche l'ultima pista");
  ChannelStop(7);
  ChannelClear(7);
  Check(!HandleTrackKey(VK_OEM_PLUS, 0) && !HandleTrackKey(VK_ADD, 0) &&
            !HandleTrackKey(VK_OEM_3, 0),
        "tasti: il + non aggiunge niente, le piste sono gia' tutte li'");
  g_mixer.count.store(savedCount);

  // ------------- 44: una pista fermata non puo ripartire fra due battute
  // Con la grigia gia' in esecuzione la rimessa in play di una pista riporta la
  // testa al primo campione: se lo facesse sulla pressione, la frase entrerebbe
  // fuori tempo e porterebbe via il tempo a tutto il mixer.
  ResetSession();
  Record(0, mf, 0.4f);
  Record(1, mf, 0.3f, 0.00002f);
  RunSilence(static_cast<int>(mf) / 2);
  ChannelStop(1);
  Check(IsPlay(0) && ModeOf(1) == static_cast<int>(LooperMode::STOPPED),
        "riavvio: la pista ferma lascia correre l'altra");
  ChannelPlay(1);
  const unsigned long long reenterOrigin = g_posOrigin.load();
  const unsigned long long reenter = g_mixer.ch[1].pendingAt.load();
  Check(PendingOf(1) == static_cast<int>(LooperMode::PLAY) && reenter > Clock() &&
            reenter - Clock() <= mf / 2 + 1 && reenter > reenterOrigin &&
            (reenter - reenterOrigin) % mf == 0,
        "riavvio: la ripresa aspetta il confine della misura in corso");
  RunUntil(reenter - 1);
  const float stillQuiet = Block(0.0f);
  Check(std::fabs(stillQuiet - 0.4f) < 1e-4f,
        "riavvio: a meta battuta la pista e ancora zitta");
  const float onTheBar = Block(0.0f);
  Check(IsPlay(1) && std::fabs(onTheBar - 0.7f) < 1e-4f,
        "riavvio: sul confine parte dal primo campione insieme alle altre");
  // The same holds for an overdub asked for on a track that is standing still: it
  // would start the pass from the top, so it waits for the bar too.
  ChannelStop(1);
  RunSilence(100);
  ChannelOverdub(1);
  const unsigned long long dubParkAt = g_mixer.ch[1].pendingAt.load();
  Check(PendingOf(1) == static_cast<int>(LooperMode::OVERDUB) && dubParkAt > Clock() &&
            (dubParkAt - reenterOrigin) % mf == 0 && !IsDub(1),
        "dub su pista ferma: anche lui aspetta il confine della misura");
  LetTakeStart(1);
  Check(IsDub(1), "dub su pista ferma: al confine la sovraincisione parte");
  ChannelOverdub(1);
  Check(IsPlay(1), "dub su pista ferma: la chiusura resta una riproduzione");

  // ------------- 45: [TUTTI] riporta ogni pista dall'inizio, sullo stesso frame
  ResetSession();
  Record(0, mf, 0.4f, 0.00001f);
  Record(1, mf, 0.3f, 0.00002f);
  AllStartStop();
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED) &&
            ModeOf(1) == static_cast<int>(LooperMode::STOPPED),
        "tutti: la prima pressione ferma ogni pista");
  Check(Block(0.0f) < 1e-5f, "tutti: dopo l'arresto non esce piu' nulla");
  RunSilence(static_cast<int>(mf) / 2);
  const unsigned long long groupPress = Clock();
  AllStartStop();
  const unsigned long long groupOrigin = g_posOrigin.load();
  Check(IsPlay(0) && IsPlay(1), "tutti: la seconda pressione le rimette giu' entrambe");
  Check(groupOrigin == groupPress && g_mixer.ch[0].playPos.load() == 0 &&
            g_mixer.ch[1].playPos.load() == 0,
        "tutti: ogni pista riprende dal primo campione e la battuta riparte da li'");
  Check(std::fabs(Block(0.0f) - (0.4f + 0.3f)) < 1e-5f,
        "tutti: il primo frame suonato e la testa di entrambe le frasi");

  // With the count-in on, the group is one decision: both tracks park on the same
  // frame, the one the bar readout starts from, not a measure one after the other.
  ResetSession();
  Record(0, mf, 0.4f, 0.00001f);
  Record(1, mf, 0.3f, 0.00002f);
  AllStartStop();
  g_quantize.store(1);
  g_countInPlay.store(1, std::memory_order_relaxed);
  RunSilence(static_cast<int>(mf) / 3);
  AllStartStop();
  const unsigned long long parked0 = g_mixer.ch[0].pendingAt.load();
  const unsigned long long parked1 = g_mixer.ch[1].pendingAt.load();
  Check(PendingOf(0) == static_cast<int>(LooperMode::PLAY) &&
            PendingOf(1) == static_cast<int>(LooperMode::PLAY) && parked0 == parked1 &&
            parked0 == g_countInUntil.load() && parked0 == g_posOrigin.load(),
        "tutti col count-in: le piste si parcheggiano tutte sullo stesso frame");
  RunUntil(parked0 - 1);
  Check(Block(0.0f) < 1e-5f, "tutti col count-in: nell'attesa le piste stanno zitte");
  const float groupGo = Block(0.0f);
  Check(IsPlay(0) && IsPlay(1) && std::fabs(groupGo - (0.4f + 0.3f)) < 1e-5f,
        "tutti col count-in: finita l'attesa partono insieme dalla testa");

  // ------------------------- 46: il tasto undo della striscia segue la storia
  // The button paints itself from ch.undoReady, refreshed by UpdateChannelStrip
  // with the same rule ChannelUndo applies.
  ResetSession();
  Check(g_mixer.ch[0].undoReady == 0, "pista vuota: il tasto undo e' a riposo");
  Record(0, mf, 0.4f);
  Check(g_mixer.ch[0].undoReady == 1, "una presa: il tasto undo e' pronto");
  Overdub(0, 0.6f);
  Check(g_mixer.ch[0].undoReady == 1, "sovraincisione: undo sempre pronto");
  ChannelUndo(0);
  Check(g_mixer.ch[0].undoReady == 1, "dopo undo la pista ha ancora take da scalare");

  // A take in progress cannot be stepped through, so the button rests while the
  // track writes and comes back the moment the take is closed.
  ChannelRec(0);
  LetTakeStart(0);
  RunSilence(200);
  Check(IsRec(0), "ripresa: la pista sta registrando");
  Check(g_mixer.ch[0].undoReady == 0, "durante la presa il tasto e' a riposo");
  ChannelRec(0);
  Check(IsPlay(0), "presa chiusa: la pista torna in riproduzione");
  Check(g_mixer.ch[0].undoReady == 1, "presa chiusa: undo e' di nuovo pronto");

  // The erase gesture is not undoable, so it puts the button to rest as well.
  ChannelClear(0);
  Check(g_mixer.ch[0].undoReady == 0, "cancellata la pista: il tasto resta zitto");

  // Every track carries its own history: stepping ch2 leaves ch1 alone.
  ResetSession();
  Record(0, mf, 0.4f);
  Record(1, mf, 0.3f);
  Overdub(1, 0.5f);
  Check(g_mixer.ch[0].undoReady == 1 && g_mixer.ch[1].undoReady == 1,
        "due piste: ciascuna ha il suo undo pronto");
  while (UndoReady(1)) ChannelUndo(1);
  Check(g_mixer.ch[1].undoReady == 0 && g_mixer.ch[0].undoReady == 1,
        "scalata la seconda: il suo tasto si spegne, l'altro resta acceso");

  // ------------------------- 47: il metronomo a due toni sulla griglia
  const int gap = static_cast<int>(bf / 4);
  // Off by default and silent: the click only exists while the key is down.
  ResetSession();
  Check(g_metronome.load() == 0, "metronomo: spento di fabbrica");
  AlignBar();
  {
    const std::vector<float> quiet = Tap(static_cast<int>(mf));
    float loudest = 0.0f;
    for (size_t i = 0; i < quiet.size(); ++i) loudest = std::max(loudest, std::fabs(quiet[i]));
    Check(loudest < 1e-6f, "metronomo spento: dalla cassa non esce niente");
  }

  // On: one click per beat, so four in a 4/4 measure, spaced exactly bf frames,
  // the first of them on the down-beat because the bar was aligned first.
  g_metronome.store(1);
  AlignBar();
  std::vector<float> roll = Tap(static_cast<int>(mf));
  std::vector<int> beats = Onsets(roll, 0.05f, gap);
  Check(beats.size() == 4, "metronomo acceso: un click per battuta");
  bool even = beats.size() == 4 && beats[0] <= 2;
  for (size_t i = 1; i < beats.size(); ++i)
    even = even && beats[i] - beats[i - 1] == static_cast<int>(bf);
  Check(even, "i click sono lontani una battuta e il TI apre la misura");

  // TI against TA: louder and higher. The zero crossings stand in for the pitch,
  // since a finer tone flips sign more often in the same number of frames.
  const float accent = PeakOf(roll, 0, static_cast<int>(bf));
  const float normal = PeakOf(roll, static_cast<int>(bf), static_cast<int>(bf) * 2);
  Check(accent > normal * 1.2f, "il TI e' piu forte del TA");
  const int accentHz = Crossings(roll, 0, 40);
  const int normalHz = Crossings(roll, static_cast<int>(bf), static_cast<int>(bf) + 40);
  Check(accentHz > normalHz && accentHz >= 18 && normalHz >= 8 && normalHz <= 22,
        "il TI ha un tono piu acuto del TA (1500 contro 950 Hz)");

  // The train keeps counting across the bar line, so the next measure opens on a
  // TI too instead of sliding by one beat.
  roll = Tap(static_cast<int>(mf));
  beats = Onsets(roll, 0.05f, gap);
  Check(beats.size() == 4 && beats[0] <= 2 &&
            PeakOf(roll, 0, static_cast<int>(bf)) > normal * 1.2f,
        "misura dopo: il TI torna sul primo battere");

  // The metronome waits for the count-in instead of stacking on it. A take armed
  // half a beat off the grid would show eight bursts if both trains ran, so the
  // count of four says the click heard is only the count-in's.
  ResetSession();
  g_metronome.store(1);
  g_countInRec.store(1);
  AlignBar();
  RunSilence(static_cast<int>(bf / 2));
  ChannelRec(0);
  Check(PendingOf(0) == static_cast<int>(LooperMode::REC), "count-in col metronomo: attesa armata");
  {
    const std::vector<float> both = Tap(static_cast<int>(mf));
    const std::vector<int> cin = Onsets(both, 0.05f, gap);
    Check(cin.size() == 4, "count-in col metronomo: quattro click, non otto");
    Check(PeakOf(both, 0, static_cast<int>(bf)) > 0.3f &&
              std::fabs(PeakOf(both, static_cast<int>(bf), static_cast<int>(bf) * 2) - 0.3f) < 0.06f,
          "durante il count-in suona la voce del count-in");
  }
  ChannelRec(0);

  // A tempo change moves the grid and the clicks follow it, rather than keeping
  // the spacing they had when the key went down.
  ResetSession();
  g_metronome.store(1);
  g_tempo.store(60.0);
  AlignBar();
  {
    const std::vector<float> slow = Tap(static_cast<int>(MF()));
    const std::vector<int> slowBeats = Onsets(slow, 0.05f, static_cast<int>(BF() / 4));
    Check(slowBeats.size() == 4 &&
              (slowBeats.size() < 2 || slowBeats[1] - slowBeats[0] == static_cast<int>(BF())),
        "a 60 BPM i click si allungano sulla battuta nuova");
  }

  // The click is output only: a loop already playing keeps its own values while
  // the metronome runs over it, so the click can never be printed into a take.
  ResetSession();
  Record(0, mf, 0.4f);
  g_metronome.store(1);
  AlignBar();
  ChannelOverdub(0);
  LetTakeStart(0);
  RunSilence(static_cast<int>(mf) - 1);
  ChannelOverdub(0);
  float moved = 0.0f;
  for (unsigned i = 0; i < LenOf(0); ++i) moved = std::max(moved, std::fabs(Data(0)[i] - 0.4f));
  Check(moved < 1e-5f, "il metronomo non finisce dentro la frase");
  g_metronome.store(0);

  // ------------- 48: la sessione parte senza BPM e il primo loop lo provvede
  // No tempo is a real state, not a missing number: the grid has no frames, so
  // nothing quantizes, nothing counts bars and the click stays down.
  ResetSession();
  g_tempo.store(0.0);
  RecomputeSessionGrid();
  Check(!TempoDefined() && TempoText().empty(), "senza BPM la casella e' vuota");
  Check(MF() == 0 && BF() == 0, "senza BPM una misura e una battuta non hanno frame");
  Check(g_loopFrames.load() == 0, "senza BPM la griglia e' libera");
  g_quantize.store(1);
  Check(QuantizedStart(static_cast<int>(LooperMode::REC), false) == 0,
        "senza BPM il quantize non fa aspettare nessuno");
  g_quantize.store(0);
  g_metronome.store(1);
  {
    const std::vector<float> quiet = Tap(4000);
    Check(PeakOf(quiet, 0, 4000) < 1e-6f, "senza BPM il metronomo tace");
  }
  g_metronome.store(0);

  // The format of the box: digits and at most two decimals, in 40.00..250.00.
  double bpm = 0.0;
  Check(TempoValueOf("120", bpm) && bpm == 120.0, "'120' e' un BPM");
  Check(TempoValueOf("118.75", bpm) && bpm == 118.75, "'118.75' e' un BPM a due decimali");
  Check(TempoValueOf("250.00", bpm), "250.00 e' ancora dentro il formato");
  bpm = 0.0;
  Check(!TempoValueOf("118.756", bpm), "la terza cifra decimale non entra");
  Check(!TempoValueOf("120.", bpm), "'120.' e' ancora da scrivere");
  Check(!TempoValueOf("", bpm), "la casella vuota non e' un BPM");
  Check(!TempoValueOf("39.99", bpm), "sotto 40 non e' BPM");
  Check(!TempoValueOf("250.01", bpm), "sopra 250 non e' BPM");
  Check(!TempoShapeOk("12a0") && !TempoShapeOk("1.2.3") && !TempoShapeOk("1234567"),
        "lettere, due punti e cifre di troppo non entrano nella casella");
  Check(RoundTempo(148.1291) == 148.13, "il BPM si arrotonda alla seconda cifra");

  // The first take of a session with no tempo gives it one: 11520 frames are one
  // measure at 100 BPM on the synthetic 4800 Hz clock.
  ResetSession();
  g_tempo.store(0.0);
  RecomputeSessionGrid();
  {
    const unsigned frames = static_cast<unsigned>(MeasureFrames(4800.0, 100.0, 4, 4) + 0.5);
    Record(0, frames);
    Check(IsPlay(0) && LenOf(0) == frames, "la prima presa chiude e resta sua");
    Check(g_tempo.load() == 100.0, "il primo loop ha dato il BPM");
    Check(g_gridMeasures.load() == 1, "AUTO e FREE contano come una misura");
    Check(g_loopFrames.load() == frames, "la griglia e' la presa, non il BPM arrotondato");
    Check(TempoText() == "100.00", "la casella scrive 100.00");
    Check(g_tempoOutOfRange.load() == 0, "nessun avviso di BPM fuori misura");
  }

  // A take that is not a round tempo still owns the grid: his audio is never cut
  // to fit the two-decimal number that comes out of it.
  ResetSession();
  g_tempo.store(0.0);
  RecomputeSessionGrid();
  Record(0, 7777);
  Check(g_tempo.load() == 148.13, "una presa storta dice il suo BPM (148.13)");
  Check(g_loopFrames.load() == 7777 && LenOf(0) == 7777,
        "la frase non viene tagliata per il BPM arrotondato");

  // A tempo that is already there wins: the loop follows it, not the other way.
  ResetSession();
  g_tempo.store(120.0);
  RecomputeSessionGrid();
  Record(0, 7777);
  Check(g_tempo.load() == 120.0, "un BPM gia' scritto non lo cambia il primo loop");
  Check(g_loopFrames.load() == mf && LenOf(0) == mf,
        "con un BPM la presa viene portata alla misura intera");

  // The channel's own Measure says what the take is worth.
  ResetSession();
  g_tempo.store(0.0);
  RecomputeSessionGrid();
  g_mixer.ch[0].measure.store(2);
  g_measurePref[0] = 2;
  Record(0, static_cast<unsigned>(2 * MeasureFrames(4800.0, 100.0, 4, 4) + 0.5));
  Check(g_tempo.load() == 100.0 && g_gridMeasures.load() == 2,
        "con Measure 2 il BPM esce da due misure");

  // A take too long or too short for any usable tempo leaves the session without
  // one and says why, instead of inventing a number.
  ResetSession();
  g_tempo.store(0.0);
  RecomputeSessionGrid();
  Record(0, 30000);
  Check(!TempoDefined() && g_tempoOutOfRange.load() == 1,
        "un loop da 38 BPM non inventa un tempo");
  Check(g_loopFrames.load() == 0 && LenOf(0) == 30000,
        "la presa refusata suona comunque la sua durata");
  ResetSession();
  g_tempo.store(0.0);
  RecomputeSessionGrid();
  Record(0, 4000);
  Check(!TempoDefined() && g_tempoOutOfRange.load() == 1,
        "un loop da 288 BPM non inventa un tempo");

  // Setting the tempo by hand afterwards finds the claimed grid again: clearing
  // the box suspends the groove, it does not make the machine forget the loop.
  ResetSession();
  g_tempo.store(0.0);
  RecomputeSessionGrid();
  Record(0, 7777);
  Check(g_gridMeasures.load() == 1 && g_loopFrames.load() == 7777, "la griglia e' reclamata");
  SetTempoValue(0.0);
  Check(!TempoDefined() && g_loopFrames.load() == 0, "la casella vuota toglie di nuovo il tempo");
  SetTempoValue(148.13);
  Check(g_gridMeasures.load() == 1 && g_loopFrames.load() == 7777,
        "il BPM riscritto fa riprendere la griglia di prima");
  g_tempo.store(120.0);

  // ------------- 49: il buffer di ogni pista inizia con la misura, non col tasto
  // His case: one bar of drums, then REC pressed on beat 3 for a bass note. The
  // second buffer must not start at the press - index 0 is the top of the loop for
  // every track, so the note answers on beat 3 while the session runs and after a
  // [TUTTI STOP] / [TUTTI AVVIA].
  ResetSession();
  Record(0, mf, 0.2f);                             // one bar of "drums" from the 1
  Check(IsPlay(0) && LenOf(0) == mf, "pista 1: una misura dal primo campione");

  RunSilence(mf / 2);                              // now the hand is on beat 3
  ChannelRec(1);
  LetTakeStart(1);
  Block(0.7f);                                     // the note starts here
  Check(g_mixer.ch[1].recordPos.load() == mf / 2 + 1,
        "pista 2: il buffer scrive dove sta la misura, non dove ha premuto");
  for (unsigned i = 1; i < 1000; ++i) Block(0.7f);
  Check(std::fabs(Data(1)[0]) < 1e-6f, "pista 2: l'inizio del buffer e' silenzio, non la nota");
  Check(std::fabs(Data(1)[mf / 2] - 0.7f) < 1e-6f, "pista 2: la nota sta sul 3");
  Check(std::fabs(Data(1)[mf / 2 + 999] - 0.7f) < 1e-6f, "la nota arriva fino a 5800");
  ChannelRec(1);                                   // FINE REC
  Check(IsPlay(1), "pista 2 in play");
  Check(LenOf(1) == mf, "pista 2: misura identica alla prima");
  Check(g_mixer.ch[1].playPos.load() == mf / 2 + 1000,
        "la pista chiusa riprende dove sta la mano, non torna all'1");
  {
    const std::vector<float> out = Tap(static_cast<int>(mf));
    Check(std::fabs(out[100] - 0.2f) < 1e-4f, "in coda alla misura c'e' solo la batteria");
    Check(std::fabs(out[8599] - 0.2f) < 1e-4f, "la nota non scatta un campione prima");
    Check(out[8600] > 0.85f, "il basso rientra sul 3 della misura successiva");
    Check(out[static_cast<int>(mf) - 1] > 0.85f, "il basso tiene fino alla fine della nota");
  }
  AllStartStop();                                  // [TUTTI STOP]
  Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED) &&
        ModeOf(1) == static_cast<int>(LooperMode::STOPPED), "TUTTI STOP ferma entrambe");
  AllStartStop();                                  // [TUTTI AVVIA]
  {
    const std::vector<float> out = Tap(static_cast<int>(mf));
    Check(std::fabs(out[0] - 0.2f) < 1e-4f, "dopo TUTTI AVVIA sull'1 c'e' la batteria da sola");
    Check(out[mf / 2] > 0.85f, "dopo TUTTI AVVIA il basso e' ancora sul 3");
    Check(std::fabs(out[mf / 2 + 1000] - 0.2f) < 1e-4f, "finita la nota il basso tace");
  }

  // The first take of a session has no grid to fit into: its index 0 is where the
  // hand pressed, because that press is what the arrangement starts from.
  ResetSession();
  Record(0, 4000, 0.5f);
  Check(std::fabs(Data(0)[0] - 0.5f) < 1e-6f, "la prima pista della sessione parte dalla pressione");
  Check(!g_mixer.ch[0].gridTake.load(),
        "la presa che fonda la griglia non ha silenzio davanti");

  // A take that starts exactly on the bar needs no leading silence, and a track
  // outside the loop sync keeps recording where it was played.
  ResetSession();
  Record(0, mf, 0.2f);                             // closed exactly one bar later
  ChannelRec(1);
  LetTakeStart(1);
  Block(0.6f);
  Check(g_mixer.ch[1].recordPos.load() == 1, "una presa sul confine della griglia non ha silenzio");
  ChannelRec(1);
  Check(std::fabs(Data(1)[0] - 0.6f) < 1e-6f, "la presa in battuta scrive dal primo campione");
  ResetSession();
  Record(0, mf, 0.2f);
  RunSilence(mf / 2);
  g_mixer.ch[1].loopSync.store(0, std::memory_order_relaxed);
  ChannelRec(1);
  LetTakeStart(1);
  Block(0.7f);
  Check(g_mixer.ch[1].recordPos.load() == 1,
        "una pista senza loop sync registra da dove ha premuto");
  ChannelRec(1);

  // Holding the button instead of pressing FINE REC: the grid closes the take at the
  // end of the loop, which is also where the next pass begins, so the playhead there
  // is right and the phrase keeps its own place in the bar.
  ResetSession();
  Record(0, mf, 0.2f);
  RunSilence(mf / 2);
  ChannelRec(1);
  LetTakeStart(1);
  int guard = 0;
  while (IsRec(1) && ++guard < 3 * mf) Block(0.3f);
  Check(IsPlay(1) || IsDub(1), "la griglia chiude da sola la presa iniziata in mezzo");
  Check(LenOf(1) == mf, "la presa chiusa dalla griglia e' il loop");
  Check(std::fabs(Data(1)[0]) < 1e-6f && std::fabs(Data(1)[mf / 2] - 0.3f) < 1e-6f,
        "anche la presa chiusa dalla griglia tiene il suo posto nella misura");
  Check(g_mixer.ch[1].playPos.load() == 0,
        "chiusa sul confine la testa riparte dall'inizio del loop");
  {
    const std::vector<float> out = Tap(static_cast<int>(mf));
    Check(std::fabs(out[0] - 0.2f) < 1e-4f, "sull'1 la pista chiusa dalla griglia tace");
    Check(std::fabs(out[mf / 2] - 0.5f) < 1e-4f, "il basso riparte dove era stato preso");
    Check(std::fabs(out[mf - 1] - 0.5f) < 1e-4f, "il basso tiene fino alla fine della misura");
  }

  // A two-bar loop with a phrase started in its second bar: closing the take must not
  // snap down to the nearest bar, or the pad would bury the note under silence.
  ResetSession();
  g_mixer.ch[0].measure.store(2, std::memory_order_relaxed);
  g_measurePref[0] = 2;
  Record(0, 2 * mf, 0.2f);
  Check(g_loopFrames.load() == 2 * mf, "la griglia da due misure e' lunga 2*mf");
  RunSilence(12000);
  ChannelRec(1);
  LetTakeStart(1);
  for (unsigned i = 0; i < 2000; ++i) Block(0.7f);
  ChannelRec(1);
  Check(LenOf(1) == 2 * mf, "la pista dentro una griglia da due misure prende due misure");
  Check(std::fabs(Data(1)[12000] - 0.7f) < 1e-6f, "la nota e' ancora al suo posto");
  Check(std::fabs(Data(1)[13999] - 0.7f) < 1e-6f, "la fine della nota non e' tagliata dal beat");
  Check(g_mixer.ch[1].playPos.load() == 14000, "la testa continua da dove sta la mano");

  // 50) [TUTTI AVVIA] riporta ogni testa al primo campione, in qualunque modo le
  // piste si erano fermate: "quando spingo tutti play ovviamente tutti i buffer
  // devono ripartire contemporaneamente da 0. no da dove avevo stoppato."
  {
    const char* names[3] = {"IMMEDIATO", "FADE OUT", "FINE LOOP"};
    for (int sm = kStopImmediate; sm <= kStopLoopEnd; ++sm) {
      ResetSession();
      g_mixer.ch[0].stopMode.store(sm, std::memory_order_relaxed);
      g_mixer.ch[1].stopMode.store(sm, std::memory_order_relaxed);
      Record(0, mf, 0.2f);                           // one bar of drums
      RunSilence(mf / 2);
      ChannelRec(1);
      LetTakeStart(1);
      for (unsigned i = 0; i < 1000; ++i) Block(0.7f);
      ChannelRec(1);                                 // FINE REC on the 3
      Check(g_mixer.ch[1].playPos.load() == mf / 2 + 1000,
            "arresto: la presa chiusa sta dove sta la mano");
      AllStartStop();                                // [TUTTI STOP]
      int guard = 0;
      while ((IsPlay(0) || IsPlay(1) || PendingOf(0) >= 0 || PendingOf(1) >= 0 ||
              g_mixer.ch[0].stopAt.load() || g_mixer.ch[1].stopAt.load()) &&
             ++guard < 6 * static_cast<int>(mf))
        Block(0.0f);
      char msg[96];
      std::snprintf(msg, sizeof(msg), "arresto %s: entrambe ferme", names[sm]);
      Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED) &&
                ModeOf(1) == static_cast<int>(LooperMode::STOPPED), msg);
      std::snprintf(msg, sizeof(msg), "arresto %s: le teste sono a zero", names[sm]);
      Check(g_mixer.ch[0].playPos.load() == 0 && g_mixer.ch[1].playPos.load() == 0, msg);
      AllStartStop();                                // [TUTTI AVVIA]
      LetTakeStart(0);
      LetTakeStart(1);
      std::snprintf(msg, sizeof(msg), "arresto %s: TUTTI AVVIA riparte da 0", names[sm]);
      Check(g_mixer.ch[0].playPos.load() < mf / 2 &&
                g_mixer.ch[1].playPos.load() < mf / 2 &&
                PendingOf(0) < 0 && PendingOf(1) < 0, msg);
      const std::vector<float> out = Tap(static_cast<int>(mf));
      std::snprintf(msg, sizeof(msg), "arresto %s: sull'1 suona solo la batteria", names[sm]);
      Check(std::fabs(out[0] - 0.2f) < 1e-4f, msg);
      std::snprintf(msg, sizeof(msg), "arresto %s: il basso e' ancora sul 3", names[sm]);
      Check(out[mf / 2] > 0.85f, msg);
    }

    // A track stopped on its own strip, then brought back by the group: the group
    // press that finds something running stops everything, the next one starts all
    // the phrases from their first sample. Nothing may come in mid-loop.
    ResetSession();
    Record(0, mf, 0.2f);
    RunSilence(mf / 2);
    ChannelRec(1);
    LetTakeStart(1);
    for (unsigned i = 0; i < 1000; ++i) Block(0.7f);
    ChannelRec(1);
    Check(g_mixer.ch[1].playPos.load() == mf / 2 + 1000, "pista sola: la testa e' in mezzo");
    ChannelStop(1);
    Check(ModeOf(1) == static_cast<int>(LooperMode::STOPPED) &&
              g_mixer.ch[1].playPos.load() == 0 && IsPlay(0),
          "STOP di pista ferma una pista sola");
    AllStartStop();                                  // something plays: stops the rest
    Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED),
          "TUTTI con una pista ferma ferma anche l'altra");
    AllStartStop();                                  // now everything starts
    LetTakeStart(0);
    LetTakeStart(1);
    Check(g_mixer.ch[0].playPos.load() < mf / 2 && g_mixer.ch[1].playPos.load() < mf / 2,
          "TUTTI AVVIA riporta in scena anche la pista fermata a meta, da 0");
    {
      const std::vector<float> out = Tap(static_cast<int>(mf));
      Check(std::fabs(out[0] - 0.2f) < 1e-4f, "la pista ripresa da sola entra sull'1");
      Check(out[mf / 2] > 0.85f, "e la sua nota sta ancora sul 3");
    }

    // Start Mode FADE IN and Reverse move the level or the direction, never the
    // head: a group start still begins on the first sample of the buffer.
    ResetSession();
    Record(0, mf, 0.2f);
    RunSilence(mf / 2);
    ChannelRec(1);
    LetTakeStart(1);
    for (unsigned i = 0; i < 1000; ++i) Block(0.7f);
    ChannelRec(1);
    g_mixer.ch[0].startMode.store(kStartFadeIn, std::memory_order_relaxed);
    g_mixer.ch[1].startMode.store(kStartFadeIn, std::memory_order_relaxed);
    AllStartStop();
    AllStartStop();
    LetTakeStart(0);
    LetTakeStart(1);
    Check(g_mixer.ch[0].playPos.load() < mf / 2 && g_mixer.ch[1].playPos.load() < mf / 2,
          "FADE IN di partenza non sposta la testa dal primo campione");
    {
      const std::vector<float> out = Tap(static_cast<int>(mf));
      Check(out[0] < 0.2f, "la dissolvenza di partenza porta il livello da zero");
      Check(out[mf - 1] > 0.19f, "a rampa finita la batteria e' intera");
    }
    ResetSession();
    Record(0, mf, 0.2f);
    RunSilence(mf / 2);
    ChannelRec(1);
    LetTakeStart(1);
    for (unsigned i = 0; i < 1000; ++i) Block(0.7f);
    ChannelRec(1);
    g_mixer.ch[1].reverse.store(1, std::memory_order_relaxed);
    AllStartStop();
    AllStartStop();
    LetTakeStart(0);
    LetTakeStart(1);
    Check(g_mixer.ch[1].playPos.load() < mf / 2,
          "una pista invertita riparte comunque dal primo campione del buffer");
  }

  // ------------- 50: il vestito della striscia, confrontato coi pixel del riferimento
  {
    // Every number the strip paints with was read off the reference screenshot, and
    // the two the user corrected are checked against his word: the unlit channel is
    // #222222 under a #303030 stripe, the ramp runs green to amber to red with a black
    // lineetta between the rows, the peak line is #DE622F, the grip is a button_back
    // face with #1A1A1A caps, and the track is the slider green between dark pixels.
    char msg[128];
    auto Near = [](rn::Rgb c, uint32_t rgb, int tol) {
      return std::abs(static_cast<int>(c.r) - static_cast<int>((rgb >> 16) & 0xFF)) <= tol &&
             std::abs(static_cast<int>(c.g) - static_cast<int>((rgb >> 8) & 0xFF)) <= tol &&
             std::abs(static_cast<int>(c.b) - static_cast<int>(rgb & 0xFF)) <= tol;
    };

    std::snprintf(msg, sizeof(msg), "fondo del meter %02X%02X%02X contro 222222",
                  th::VuBarDark().r, th::VuBarDark().g, th::VuBarDark().b);
    Check(Near(th::VuBarDark(), 0x222222, 1), msg);
    const rn::Rgb unlitBar = rn::Mix(th::VuBarDark(), th::g_pal.vu_meter_meter, th::kUnlitMix);
    std::snprintf(msg, sizeof(msg), "segmento spento %02X%02X%02X contro 303030",
                  unlitBar.r, unlitBar.g, unlitBar.b);
    Check(Near(unlitBar, 0x303030, 2), msg);
    const rn::Rgb amber = th::MeterRamp(0.42);
    std::snprintf(msg, sizeof(msg), "giallo della rampa %02X%02X%02X contro F2A900",
                  amber.r, amber.g, amber.b);
    Check(Near(amber, 0xF2A900, 6), msg);
    // The lineetta has to be a real gap: the reference pairs its rows at 0.842, which
    // on this screen reads as one continuous bar, so the dim column is black at 75%.
    const rn::Rgb amberDim = rn::Scaled(amber, th::kStripeDim);
    std::snprintf(msg, sizeof(msg), "lineetta del giallo %02X%02X%02X contro 3C2B00",
                  amberDim.r, amberDim.g, amberDim.b);
    Check(Near(amberDim, 0x3C2B00, 1), msg);
    // Green to red, never the violet of the kit's high token: on an 11 px bar a colour
    // with more blue than green reads purple, and a VU meter is not allowed to.
    bool noViolet = true, startsGreen = false, endsRed = false;
    for (int i = 0; i <= 40; ++i) {
      const double f = i / 40.0;
      const rn::Rgb c = th::MeterRamp(f);
      if (c.b > c.g) noViolet = false;
      if (f <= 0.2 && c.g > c.r && c.g > c.b) startsGreen = true;
      if (f >= 0.8 && c.r > 0xC0 && c.g < 0x40 && c.b < 0x40) endsRed = true;
    }
    Check(noViolet, "la rampa non vira mai al viola: il blu non supera il verde");
    Check(startsGreen, "la rampa comincia verde come il vu_meter_meter_low del kit");
    Check(endsRed, "la rampa finisce rossa, non color fragola");
    std::snprintf(msg, sizeof(msg), "riga di picco %02X%02X%02X contro DE622F",
                  th::g_pal.vu_meter_peak.r, th::g_pal.vu_meter_peak.g, th::g_pal.vu_meter_peak.b);
    Check(Near(th::g_pal.vu_meter_peak, 0xDE622F, 0), msg);
    std::snprintf(msg, sizeof(msg), "verde della levetta %02X%02X%02X, lo slider del kit",
                  rn::accent_secondary(th::g_pal).r, rn::accent_secondary(th::g_pal).g,
                  rn::accent_secondary(th::g_pal).b);
    Check(Near(rn::accent_secondary(th::g_pal), 0x2A905E, 0), msg);
    std::snprintf(msg, sizeof(msg), "corpo della manopola %02X%02X%02X contro 5B5B5B",
                  rn::control_default(th::g_pal).r, rn::control_default(th::g_pal).g,
                  rn::control_default(th::g_pal).b);
    Check(Near(rn::control_default(th::g_pal), 0x5B5B5B, 0), msg);
    const rn::Rgb cap = rn::Scaled(rn::control_default(th::g_pal), th::kCapScale);
    std::snprintf(msg, sizeof(msg), "tappo della manopola %02X%02X%02X contro 1A1A1A",
                  cap.r, cap.g, cap.b);
    Check(Near(cap, 0x1A1A1A, 2), msg);
    std::snprintf(msg, sizeof(msg), "bordo della pista %02X%02X%02X contro 1A1A1A",
                  rn::surface_base(th::g_pal).r, rn::surface_base(th::g_pal).g,
                  rn::surface_base(th::g_pal).b);
    Check(Near(rn::surface_base(th::g_pal), 0x1A1A1A, 6), msg);
    const rn::Rgb gripTop = rn::Scaled(rn::control_default(th::g_pal), th::kGripTopScale);
    const rn::Rgb gripLow = rn::Scaled(rn::control_default(th::g_pal), th::kGripLowScale);
    std::snprintf(msg, sizeof(msg), "caduta del corpo 5E5E5E..585858: %02X%02X%02X sopra, "
                  "%02X%02X%02X sotto", gripTop.r, gripTop.g, gripTop.b,
                  gripLow.r, gripLow.g, gripLow.b);
    Check(Near(gripTop, 0x5E5E5E, 2) && Near(gripLow, 0x585858, 2), msg);

    // A decibel scale is only honest if the number written under a tick is the gain
    // the callback really applies at that position: FaderGainAt is what the audio
    // thread multiplies the loop by, so it has to answer 20*log10 of it.
    FaderMark marks[5];
    const int markCount = BuildFaderMarks(marks, 5);
    Check(markCount == 5, "la scala della levetta ha i cinque segni del riferimento");
    for (int i = 0; i < markCount; ++i) {
      const double db = 20.0 * std::log10(static_cast<double>(FaderGainAt(marks[i].pos)));
      const int written = std::atoi(marks[i].text);
      std::snprintf(msg, sizeof(msg), "segno '%s' a %d: il guadagno vale %.1f dB",
                    marks[i].text, marks[i].pos, db);
      Check(std::fabs(db - written) < 0.8, msg);
      if (i > 0) {
        std::snprintf(msg, sizeof(msg), "il segno '%s' sta piu' a sinistra del precedente",
                      marks[i].text);
        Check(marks[i].pos < marks[i - 1].pos, msg);
      }
    }
    Check(std::strcmp(marks[0].text, "+3") == 0 && marks[0].pos == 100,
          "la fine della corsa e' +3 dB, come sul riferimento");
    Check(FaderGainAt(80) == 1.0f, "la striscia parte a 0 dB: 1.0, non 0.8");
    Check(FaderGainAt(0) == 0.0f && FaderGainAt(5) < FaderGainAt(10) && FaderGainAt(10) > 0.0f,
          "il fondo della levetta chiude il canale, non lo lascia udibile");
    std::snprintf(msg, sizeof(msg), "+3 dB vale %.3f in lineare", FaderGainAt(100));
    Check(std::fabs(FaderGainAt(100) - 1.4125f) < 0.005f, msg);
    bool louder = true;
    for (int p = 1; p <= 100; ++p)
      if (FaderGainAt(p) < FaderGainAt(p - 1)) louder = false;
    Check(louder, "la levetta sale sempre che il valore salga");
    bool roundTrip = true;
    for (int p = 10; p <= 100; ++p)
      if (FaderPosForGain(FaderGainAt(p)) != p) roundTrip = false;
    Check(roundTrip, "ogni posizione torna al suo posto rileggendo il guadagno salvato");
    std::snprintf(msg, sizeof(msg), "un progetto salvato a 0.8 riparte a %d = %.3f",
                  FaderPosForGain(0.8f), FaderGainAt(FaderPosForGain(0.8f)));
    Check(std::fabs(FaderGainAt(FaderPosForGain(0.8f)) - 0.8f) < 0.01f, msg);

    // Where the tick of a value goes must be where the grip of that value goes, and
    // the grip must never leave the control it is painted on.
    Check(th::GripCentre(266, 0, 0, 100) == 10 && th::GripCentre(266, 100, 0, 100) == 255,
          "la manopola tocca le due estremita' della pista senza uscirne");
    Check(th::GripCentre(266, -40, 0, 100) == th::GripCentre(266, 0, 0, 100) &&
              th::GripCentre(266, 900, 0, 100) == th::GripCentre(266, 100, 0, 100),
          "un valore fuori scala non porta la manopola fuori dalla finestra");
    Check(th::GripCentre(266, 100, 0, 100) + th::kGripAlong / 2 <= 266 &&
              th::GripCentre(266, 0, 0, 100) - th::kGripAlong / 2 >= 0,
          "la manopola da 18 px sta dentro la levetta anche ai due capi");
    bool rising = true;
    for (int v = 1; v <= 100; ++v)
      if (th::GripCentre(266, v, 0, 100) < th::GripCentre(266, v - 1, 0, 100)) rising = false;
    Check(rising, "la manopola sale sempre che il valore salga");

    // Now the pixels, painted for real into a bitmap: the meter as the strip draws it.
    // The window is parked off screen and never shown, it is only the parent the
    // painting code asks for the surface colour.
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, 266, 22);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);
    HWND dummy = CreateWindowExA(0, "STATIC", "", WS_POPUP, -32000, -32000, 266, 22, nullptr,
                                 nullptr, GetModuleHandleA(nullptr), nullptr);
    const RECT mrc{ 0, 0, 108, 14 };   // the meter of a strip, 108 px of bar inside
    const uint32_t Panel = 0x161616;
    auto Pixel = [&](int x, int y) -> uint32_t {
      COLORREF c = GetPixel(mem, x, y);
      return (static_cast<uint32_t>(GetRValue(c)) << 16) |
             (static_cast<uint32_t>(GetGValue(c)) << 8) | GetBValue(c);
    };
    auto AsRgb = [&](uint32_t v) {
      return rn::Rgb{ static_cast<uint8_t>((v >> 16) & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF),
                      static_cast<uint8_t>(v & 0xFF) };
    };
    if (dummy && mem) {
      // level 0: nothing lit. The bar is the 11 measured rows, the column pairs are
      // the head of a stripe over the channel it is carved in.
      th::PaintMeter(mem, dummy, mrc, 0.0, 0.0);
      int thick = 0;
      for (int y = 0; y < 14; ++y)
        if (Pixel(20, y) != Panel) ++thick;
      std::snprintf(msg, sizeof(msg), "barra del meter alta %d px come nel riferimento", thick);
      Check(thick == th::kBarThickness, msg);
      Check(Pixel(20, 0) == Panel && Pixel(20, 13) == Panel,
            "il meter non ha cornice sua: sopra e sotto c'e' il pannello");
      bool period = true;
      for (int x = 3; x < 100; x += 2) {
        if (Pixel(x, 7) != Pixel(x + 2, 7)) period = false;   // two heads alike
        if (Pixel(x, 7) == Pixel(x + 1, 7)) period = false;   // head against channel
      }
      Check(period, "il meter spento e' a righe di 2 px, una sopra il fondo");
      Check(Near(AsRgb(Pixel(3, 7)), 0x2F2F2F, 2) && Near(AsRgb(Pixel(4, 7)), 0x222222, 0),
            "le righe spente sono 303030 sopra 222222, come nel riferimento");

      // Half lit: the ramp under the level, the channel above it, and the dim partner
      // column that only a lit stripe gets.
      th::PaintMeter(mem, dummy, mrc, 0.5, 0.5);
      bool litGreen = true, unlitGrey = true;
      for (int x = 3; x < 30; x += 2) {
        const uint32_t v = Pixel(x, 7);
        if (((v >> 8) & 0xFF) <= ((v >> 16) & 0xFF)) litGreen = false;   // green over red
      }
      for (int x = 60; x < 100; x += 2) {
        const uint32_t v = Pixel(x, 7);
        if (((v >> 16) & 0xFF) != ((v >> 8) & 0xFF) || ((v >> 8) & 0xFF) != (v & 0xFF))
          unlitGrey = false;
      }
      Check(litGreen, "inizio barra acceso: li' la rampa e' verde, non grigia");
      Check(unlitGrey, "oltre il livello il meter torna il grigio del canale");
      // The amber of the reference sits where the kit puts vu_meter_meter_middle, and
      // the ramp is built to pass exactly through that token at 0.42 of the bar.
      const uint32_t amberCol = Pixel(45, 7);
      std::snprintf(msg, sizeof(msg), "a meta' della rampa %06X contro F2AD00", amberCol);
      Check(Near(AsRgb(amberCol), 0xF2AD00, 4), "il giro dell'ambra e' quello del kit");
      const uint32_t head = Pixel(3, 7);
      const uint32_t tail = Pixel(4, 7);
      std::snprintf(msg, sizeof(msg), "coppia accesa %06X e gemella %06X", head, tail);
      Check(Near(AsRgb(tail), rn::Scaled(AsRgb(head), th::kStripeDim).argb() & 0x00FFFFFFu, 0), msg);

      // The peak is two columns of vu_meter_peak and nothing more.
      th::PaintMeter(mem, dummy, mrc, 0.3, 0.8);
      const int peakX = 1 + static_cast<int>(0.8 * 106);
      Check(Near(AsRgb(Pixel(peakX, 7)), 0xDE622F, 0) &&
                Near(AsRgb(Pixel(peakX + 1, 7)), 0xDE622F, 0),
            "il picco tiene due colonne del colore vu_meter_peak del kit");
      Check(Pixel(peakX - 1, 7) != 0xDE622F && Pixel(peakX + 2, 7) != 0xDE622F,
            "la riga di picco e' larga due px, non di piu'");

      // At the end of the travel the ramp has reached the kit's clip red, and the gap
      // column is that red at a quarter of itself.
      th::PaintMeter(mem, dummy, mrc, 1.0, 0.0);
      std::snprintf(msg, sizeof(msg), "a fondo scala l'ultima riga e' %06X sopra %06X",
                    Pixel(105, 7), Pixel(106, 7));
      Check(Near(AsRgb(Pixel(105, 7)), 0xFF1200, 0) &&
                Near(AsRgb(Pixel(106, 7)),
                     rn::Scaled(rn::Rgb{0xFF, 0x12, 0x00}, th::kStripeDim).argb() & 0x00FFFFFFu, 0),
            "la coda del meter a fondo scala e' rosso, rigato dal nero");

      // The fader, painted by the subclass of the real control at its real size.
      INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_BAR_CLASSES };
      InitCommonControlsEx(&icc);
      HWND trk = CreateWindowExA(0, "msctls_trackbar32", "", WS_CHILD | TBS_HORZ | TBS_NOTICKS,
                                 0, 0, 266, 22, dummy, nullptr, GetModuleHandleA(nullptr),
                                 nullptr);
      if (trk) {
        SendMessageA(trk, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendMessageA(trk, TBM_SETPOS, TRUE, 80);
        th::PaintThemeTrack(trk, mem);
        const int cy = 11;
        const int gx = th::GripCentre(266, 80, 0, 100);
        std::snprintf(msg, sizeof(msg), "manopola dell'80%% a %d px dal bordo", gx);
        Check(gx == 206, msg);
        const uint32_t capL = Pixel(gx - th::kGripAlong / 2, cy);
        const uint32_t capR = Pixel(gx + th::kGripAlong / 2 - 1, cy);
        const uint32_t topRow = Pixel(gx, cy - th::kGripAcross / 2);
        const uint32_t lowRow = Pixel(gx, cy + th::kGripAcross / 2 - 1);
        std::snprintf(msg, sizeof(msg), "grip 18x12: tappo %06X, corpo %06X sopra e %06X sotto",
                      capL, topRow, lowRow);
        Check(Near(AsRgb(capL), 0x1A1A1A, 0) && capL == capR,
              "la manopola ha il suo tappo scuro su entrambe le teste");
        Check(Near(AsRgb(topRow), 0x5E5E5E, 2) && Near(AsRgb(lowRow), 0x585858, 1),
              "il corpo della manopola scende dal suo grigio chiaro al piu' scuro");
        int gripRows = 0;
        for (int y = 0; y < 22; ++y)
          if (Pixel(gx, y) != Panel) ++gripRows;
        std::snprintf(msg, sizeof(msg), "manopola alta %d px contro i 12 misurati", gripRows);
        Check(gripRows == th::kGripAcross, msg);
        // Along the top row of the grip nothing else is painted: the panel there is
        // bare, so the columns that carry colour are the body between the two caps.
        int gripCols = 0;
        for (int x = gx - 12; x <= gx + 12; ++x)
          if (Pixel(x, cy - th::kGripAcross / 2) != Panel &&
              Pixel(x, cy - th::kGripAcross / 2) != capL) ++gripCols;
        std::snprintf(msg, sizeof(msg), "manopola larga %d px piu' i due tappi, il kit ne da' 18",
                      gripCols);
        Check(gripCols == th::kGripAlong - 2, msg);

        const uint32_t litGreen = Pixel(30, cy);
        const uint32_t dimGreen = Pixel(250, cy);
        std::snprintf(msg, sizeof(msg), "pista %06X, parte gia' percorsa %06X", litGreen, dimGreen);
        Check(Near(AsRgb(litGreen), 0x2A905E, 0), "la pista a sinistra della manopola e' slider verde");
        Check(dimGreen != litGreen && dimGreen < litGreen,
              "a destra della manopola la pista resta, piu' spenta");
        Check(Near(AsRgb(Pixel(30, cy - th::kChannelHigh / 2 - 1)), Panel, 0),
              "la pista verde ha il suo pixel scuro sopra, come nel riferimento");
        int greenRows = 0;
        for (int y = 0; y < 22; ++y)
          if (Pixel(30, y) == litGreen) ++greenRows;
        std::snprintf(msg, sizeof(msg), "pista alta %d px contro i 6 misurati", greenRows);
        Check(greenRows == th::kChannelHigh, msg);
        DestroyWindow(trk);
      } else {
        std::printf("SKIP  la classe msctls_trackbar32 non e' disponibile qui\n");
      }
    } else {
      std::printf("SKIP  nessun DC per dipingere il meter\n");
    }
    if (dummy) DestroyWindow(dummy);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
  }

  // ------------------ 51: premere REC un istante prima della fine del giro
  // Il caso del musicista: la batteria gira, lui aspetta la fine del giro per il
  // basso e `REC` lo preme un microsecondo troppo presto. L'unita non ha un muro
  // li' (p.30: a fine giro una pista in registrazione passa a overdub), quindi la
  // presa deve continuare a scrivere dal primo campione, non chiudere con quello
  // che restava.
  ResetSession();
  {
    const unsigned bar = MF();
    Record(0, 2 * bar, 0.2f);
    const unsigned grid = g_loopFrames.load();
    Check(grid == 2 * bar && LenOf(0) == grid, "ch1: la batteria gira su due misure");

    // Il confine del giro piu' vicino, dopo l'istante corrente.
    auto nextLoopEnd = [&]() {
      const unsigned long long origin = g_posOrigin.load();
      const unsigned long long done = (Clock() > origin) ? (Clock() - origin) : 0;
      return origin + ((done / grid) + 1) * static_cast<unsigned long long>(grid);
    };

    // Presa iniziata 100 frame prima del confine, e il bassista continua per 4800.
    RunUntil(nextLoopEnd() - 100);
    ChannelRec(1);
    LetTakeStart(1);
    Check(IsRec(1), "ch2: REC premuto dentro l'ultimo frame del giro registra");
    for (unsigned i = 0; i < 4900u; ++i) Block(0.7f);
    Check(IsDub(1), "ch2: passata la fine del giro la presa continua in OVERDUB");
    Check(LenOf(1) == grid, "ch2: la lunghezza resta il giro deciso dalla batteria");
    Check(NonZero(1, 0, grid) == 4900u,
          "ch2: dei 4900 frame suonati non ne è perso nemmeno uno");
    Check(Data(1)[grid - 1] != 0.0f && Data(1)[0] != 0.0f,
          "ch2: la coda del giro e la testa dopo il confine sono entrambe scritte");
    // La regola di fase della 0.3.8 resta: il campione suonato appena prima del
    // confine finisce nell'ultimo campione del giro, e da li' si riparte da 0.
    Check(std::fabs(Data(1)[grid - 1] - 0.7f) < 1e-5f,
          "ch2: l'ultimo campione prima del confine resta l'ultimo del giro");
    Check(std::fabs(Data(1)[0] - 0.7f) < 1e-5f, "ch2: dopo il confine si scrive dal campione 0");
    ChannelRec(1);   // FINE REC staccata dopo: il loop resta e suona
    Check(IsPlay(1), "ch2: staccare dopo il confine chiude la presa");
    Check(LenOf(1) == grid && NonZero(1, 0, grid) == 4900u,
          "ch2: chiusa, il loop tiene il giro e tutti i suoi campioni");

    // Stesso caso premuto un solo frame prima: un frame di anticipo non e' un
    // take da un campione.
    ChannelClear(1);
    RunUntil(nextLoopEnd() - 1);
    ChannelRec(1);
    LetTakeStart(1);
    for (unsigned i = 0; i < 4801u; ++i) Block(0.6f);
    Check(NonZero(1, 0, grid) == 4801u && LenOf(1) == grid,
          "ch2: un frame di anticipo registra comunque tutto il giro suonato");

    // Con l'altro valore di Azione Rec il confine e' davvero un confine, e resta
    // solo quello che c'era davanti: documentato, non dimenticato.
    ResetSession();
    Record(0, 2 * bar, 0.2f);
    g_recAction.store(kRecActionPlay);
    ChannelClear(1);
    const unsigned grid2 = g_loopFrames.load();
    const unsigned long long end2 =
        g_posOrigin.load() + ((Clock() - g_posOrigin.load()) / grid2 + 1) *
                                 static_cast<unsigned long long>(grid2);
    RunUntil(end2 - 100);
    ChannelRec(1);
    LetTakeStart(1);
    for (unsigned i = 0; i < 4900u; ++i) Block(0.7f);
    Check(IsPlay(1), "Azione Rec REC->PLAY: a fine giro la pista si mette a suonare");
    Check(NonZero(1, 0, grid2) == 100u,
          "Azione Rec REC->PLAY: del suono dopo il confine non ne entra, per scelta");
    g_recAction.store(kRecActionOverdub);
  }

  // ------------------ 52: il muto zittisce l'uscita, non il giro
  // "le pressioni del tasto mute (da aggiungere per ogni canale ai tasti
  // zxcvbnm,)" will have to be replayed by the sequencer, so the state it
  // touches has to be exactly one thing: the output. The loop, its phase, the
  // decibels of the fader and the take history stay where they are.
  {
    ResetSession();
    Record(0, MF(), 0.3f);
    Record(1, MF(), 0.2f);
    Check(IsPlay(0) && IsPlay(1), "muto: le due piste girano");
    const std::vector<float> udibile = Tap(64);
    Check(std::fabs(udibile[10] - 0.5f) < 1e-4f, "muto: senza muto escono entrambe");

    const float gain0 = g_mixer.ch[0].gain.load();
    ChannelMute(0);
    Check(g_mixer.ch[0].mute.load() == 1 && IsPlay(0), "muto: la pista resta in play");
    const std::vector<float> muta = Tap(64);
    Check(std::fabs(muta[10] - 0.2f) < 1e-4f,
          "muto: l'altra pista continua a uscire, e da sola");
    // The phrase keeps running behind the silence: that is what makes a mute
    // come back in phase, and what a STOP would destroy.
    Check(g_mixer.ch[0].playPos.load() >= 64u, "muto: la testa del giro avanza lo stesso");
    Check(NonZero(0, 0, MF()) == MF(), "muto: il buffer della pista muta e' sempre pieno");
    Check(g_mixer.ch[0].gain.load() == gain0,
          "muto: i decibels della sua levetta restano scritti dove erano");

    ChannelMute(0);
    const std::vector<float> rientrata = Tap(64);
    Check(g_mixer.ch[0].mute.load() == 0, "muto: ripremuto, la pista e' di nuovo accesa");
    Check(std::fabs(rientrata[10] - 0.5f) < 1e-4f, "muto: rientra col suo suono, non da capo");

    // Recording through a mute: the take still goes in, only the room does not
    // hear it. A mute that swallowed the input would be a stop with a new name.
    ChannelMute(0);
    ChannelClear(1);
    const unsigned before = NonZero(0, 0, g_loopFrames.load());
    ChannelOverdub(0);
    LetTakeStart(0);
    for (unsigned i = 0; i < 100u && IsDub(0); ++i) Block(0.9f);
    Check(NonZero(0, 0, g_loopFrames.load()) == before,
          "muto: cio' che entra mentre la pista e' muta non le cancella niente");
    ChannelOverdub(0);
    Check(TakeOf(0) > 1, "muto: la sovraincisione muta e' comunque un take");

    // Undo and stop keep working on a silent track: the mute is not a lock.
    const int depth = UndoDepth(0);
    Check(depth > 0, "muto: la pista ha una storia da scalare");
    ChannelUndo(0);
    Check(UndoDepth(0) == depth - 1, "muto: l'undo di una pista muta scala il take");
    ChannelStop(0);
    Check(ModeOf(0) == static_cast<int>(LooperMode::STOPPED), "muto: una pista muta si arresta");
    ChannelMute(0);
    Check(g_mixer.ch[0].mute.load() == 0, "muto: la pista si riascolta anche da fermata");
  }

  // ------------------ 53: il sequencer registra gli stati, non i tasti
  // "registri (oltre all'audio sui canali ovviamente) anche le varie pressioni dei
  // tasti nel tempo": what the log keeps is the state a track reached and the
  // frame of the session grid it reached it on, so a replay can rebuild the
  // arrangement from silence in the order it was built. Frames count from the
  // moment the recorder was armed, not from the top of the stream.
  {
    ResetSession();
    SequencerClear();
    Check(g_seqState.load() == kSeqIdle && g_seqCount.load() == 0,
          "sequencer: da spento non scrive niente");
    ChannelRec(0);
    ChannelStop(0);
    Check(g_seqCount.load() == 0, "sequencer: premere senza registro non lo riempie");
    SequencerClear();
    ChannelClear(0);

    // An arrangement built the way a player builds it: the first loop, the second
    // one on top, then one track silenced.
    AlignBar();
    SequencerArm();
    const unsigned long long origin = Clock();
    Check(g_seqState.load() == kSeqRecording && g_seqCount.load() == 0,
          "sequencer: armarlo azzera il registro e lo ancora a questo istante");
    Record(0, MF(), 0.3f);
    Record(1, MF(), 0.2f);
    ChannelMute(0);
    Check(HandleTrackKey('Z', 0x40000000) == false, "sequencer: Z tenuta giu' non e' un gesto");
    ChannelMute(0);
    const unsigned pressed = g_seqCount.load();
    Check(pressed > 0, "sequencer: i gesti del giro sono finiti nel registro");

    // The first thing a sequence has to say is where the arrangement began, and on
    // which track: armed on a bar boundary, the press of track 1 is frame zero.
    Check(g_seq[0].frame == 0 && g_seq[0].channel == 0 && g_seq[0].kind == kSeqMode &&
              g_seq[0].value == static_cast<int>(LooperMode::REC),
          "sequencer: il primo evento e' la pista 1 che entra in presa sul frame zero");

    // Monotonic and without repeats: a transition may not be written twice by the
    // path that made it, and a track may not be told to be in a state it is in.
    bool ordered = true, repeated = false;
    int lastMode[kMaxMixerChannels];
    for (int i = 0; i < kMaxMixerChannels; ++i) lastMode[i] = static_cast<int>(LooperMode::STOPPED);
    for (unsigned i = 1; i < pressed; ++i) {
      if (g_seq[i].frame < g_seq[i - 1].frame) ordered = false;
      if (g_seq[i].kind == kSeqMode && g_seq[i].value == lastMode[g_seq[i].channel])
        repeated = true;
      if (g_seq[i].kind == kSeqMode) lastMode[g_seq[i].channel] = g_seq[i].value;
    }
    Check(ordered, "sequencer: il registro cammina avanti nel tempo, non a salti");
    Check(!repeated, "sequencer: nessuna pista scrive due volte lo stesso stato");
    Check(g_seqSpan.load() == g_seq[pressed - 1].frame,
          "sequencer: la lunghezza del registro e' il suo ultimo frame");

    // The mute is in there as its own kind, with the state it put on the track.
    bool muteOn = false, muteOff = false;
    for (unsigned i = 0; i < pressed; ++i) {
      if (g_seq[i].kind != kSeqMute || g_seq[i].channel != 0) continue;
      if (g_seq[i].value == 1 && !muteOn) muteOn = true;
      if (g_seq[i].value == 0 && muteOn) muteOff = true;
    }
    Check(muteOn && muteOff,
          "sequencer: il muto e' un evento suo, con il suo acceso e il suo spento");

    // Stopping the recorder freezes the sequence and remembers the giro it was
    // built on, which is what a replay will repeat instead of the wall clock.
    const unsigned grid = g_loopFrames.load();
    SequencerStop();
    Check(g_seqState.load() == kSeqIdle && g_seqLoop.load() == grid && grid > 0,
          "sequencer: fermarlo congela il registro e gli lascia scritto il suo giro");
    ChannelRec(2);
    ChannelStop(2);
    ChannelMute(2);
    Check(g_seqCount.load() == pressed,
          "sequencer: dopo fermato le piste non ci scrivono piu' sopra");
    ChannelMute(2);
    ChannelClear(2);

    // A start parked on the grid is logged on the boundary it will happen on, not
    // on the press: the sequence stores where the state lands, which is the only
    // thing a replay can honour.
    ResetSession();
    Record(0, MF(), 0.3f);
    SequencerClear();
    AlignBar();
    g_quantize.store(1);   // MEASURE: a press during a bar waits for the next one
    SequencerArm();
    const unsigned long long armedOn = Clock();
    // Move inside the bar first, so the press and the boundary cannot coincide.
    RunSilence(static_cast<int>(MF() / 2));
    ChannelRec(1);
    const unsigned long long boundary = g_mixer.ch[1].pendingAt.load();
    Check(g_seqCount.load() == 0,
          "sequencer: una presa ancora in attesa non ha scritto niente");
    Check(boundary > armedOn, "sequencer: la pressione di prima era finita su un confine dopo");
    LetTakeStart(1);
    Check(g_seqCount.load() == 1 && g_seq[0].frame == boundary - armedOn &&
              g_seq[0].channel == 1 && g_seq[0].value == static_cast<int>(LooperMode::REC),
          "sequencer: l'evento e' sul confine della griglia, non sull'istante del dito");
    g_quantize.store(0);
    SequencerClear();
    Check(g_seqCount.load() == 0 && g_seqState.load() == kSeqIdle,
          "sequencer: cancellarlo toglie tutto, come fa il reset di una sessione");
  }

  // ------------------ 54: la sequenza la risuona il giro, non il dito
  // "a avere a registrazione terminata un play che parte con il looper in silenzio...
  // il primo loop registrato... il secondo": the arrangement is rebuilt out of the
  // log, on the grid, in the order the hands made it.
  {
    ResetSession();
    SequencerClear();
    AlignBar();
    SequencerArm();
    Record(0, MF(), 0.3f);
    Record(1, MF(), 0.2f);
    ChannelMute(0);
    SequencerStop();
    Check(g_seqCount.load() >= 5, "sequencer: l'arrangiamento da risuonare e' nel registro");
    // Where each gesture sits in the sequence, read back from the log itself rather
    // than guessed from the frame counts of the test.
    unsigned long long f1 = 0, fMute = 0;
    for (unsigned i = 0; i < g_seqCount.load(); ++i) {
      if (f1 == 0 && g_seq[i].channel == 1) f1 = g_seq[i].frame;
      if (g_seq[i].kind == kSeqMute && g_seq[i].value == 1) fMute = g_seq[i].frame;
    }
    Check(f1 > 0 && fMute > f1, "sequencer: il registro conserva l'ordine dei gesti");

    Check(IsPlay(0) && IsPlay(1) && g_mixer.ch[0].mute.load() == 1,
          "sequencer: le mani lasciano il giro cosi' come erano arrivate");
    const unsigned period = static_cast<unsigned>(SeqPeriodFrames());
    SequencerPlay();
    Check(g_seqState.load() == kSeqPlaying && period > 0,
          "sequencer: play, e il registro ha un giro suo da ripetere");
    // His words: "un play che parte con il looper in silenzio". The sequence owns
    // the arrangement from here, so it takes the mixer back to quiet and every track
    // audible instead of resuming a half-finished performance.
    Check(!IsPlay(0) && !IsPlay(1) && g_mixer.ch[0].mute.load() == 0 &&
              LenOf(0) > 0 && LenOf(1) > 0,
          "sequencer: la ripresa parte dal silenzio, e i loop restano dove sono");
    const unsigned long long origin = g_seqPlayOrigin.load();
    const unsigned long long giro = g_loopFrames.load();
    Check(giro > 0 && ((origin - g_posOrigin.load()) % giro) == 0,
          "sequencer: la ripresa parte su un confine del giro, non su un istante a caso");
    RunUntil(origin + 1);
    Check(IsPlay(0), "sequencer: il primo loop registrato rientra per primo");
    Check(!IsPlay(1), "sequencer: il secondo non ha ancora superato il suo momento");
    RunUntil(origin + f1 + 1);
    Check(IsPlay(1), "sequencer: il secondo loop entra sul frame in cui era entrato");
    const std::vector<float> prima = Tap(64);
    Check(std::fabs(prima[10] - 0.5f) < 1e-4f, "sequencer: rientrato, si sentono entrambi");
    RunUntil(origin + fMute + 1);
    Check(g_mixer.ch[0].mute.load() == 1, "sequencer: la pressione del muto arriva sul suo frame");
    const std::vector<float> dopo = Tap(64);
    Check(std::fabs(dopo[10] - 0.2f) < 1e-4f,
          "sequencer: da li' in poi esce solo quello che il registro ha lasciato");
    Check(IsPlay(0) && g_mixer.ch[0].playPos.load() > 0,
          "sequencer: la pista muta continua a girare, come dal vivo");

    // The arrangement is longer than one giro, so the second round has to come back
    // at the top of the sequence, not at the top of the loop.
    const unsigned long long again = origin + period;
    ChannelMute(0);
    ChannelStop(0);
    ChannelStop(1);
    RunUntil(again + 1);
    Check(IsPlay(0) && !IsPlay(1),
          "sequencer: il capo del registro e' il suo frame zero, sul giro dopo");
    RunUntil(again + f1 + 1);
    Check(IsPlay(1), "sequencer: anche al secondo giro il secondo entra sul suo frame");

    // Letting go of the sequence stops the hand, not the music.
    SequencerStopPlay();
    const int m0 = ModeOf(0), m1 = ModeOf(1);
    RunSilence(static_cast<int>(period));
    Check(g_seqState.load() == kSeqIdle && ModeOf(0) == m0 && ModeOf(1) == m1,
          "sequencer: fermato, non tocca piu' niente e lascia suonare le piste");

    // An empty mixer has nothing to rebuild: play must not invent states.
    SequencerClear();
    SequencerPlay();
    Check(g_seqState.load() == kSeqIdle,
          "sequencer: senza registro non c'e' niente da risuonare");
  }

  std::printf("\n");
  if (g_failures == 0) std::printf("TUTTI I TEST PASSATI\n");
  else std::printf("%d FALLIMENTI\n", g_failures);
  return g_failures == 0 ? 0 : 1;
}
