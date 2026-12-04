# Handoff — CindyLooper 0.3.0

Stato al 2026-12-04. Progetto: host ASIO minimale con mixer di loop multicanale
(Win32, C++17, un solo `src/main.cpp`), che ricalca le regole dell'RC-505 e le
estende oltre i 5 canali. Contratto: identificatori/commenti in inglese, UI in
italiano.

## Fatto in questo giro (0.3.0)

Base già presente nel working tree e inclusa in questa release: griglia di
sessione (`g_loopFrames`/`ClaimLoopGrid`, limite di registrazione), `MUTE` per
canale, `PLAY` che riparte dal primo campione, meter/master con decay.

1. **Un solo take alla volta** (`EndOtherTakes`, chiamata da `ChannelRec` e
   `ChannelOverdub`): avviare un take chiude quello in corso su un altro canale
   (`REC` -> `PLAY` e fissa la griglia se serve; `OVERDUB` -> `PLAY`).
   `REC` premuto mentre il canale è in `OVERDUB` chiude l'overdub e resta in
   `PLAY` (un secondo `REC` apre il take nuovo, senza cancellare nulla).
2. **Fine loop per canale** (`MixerChannel::endMode`, pulsante `FINE: PLAY` /
   `FINE: DUB`): la passata di registrazione in `OnBufferSwitch`, quando
   `recordPos` raggiunge la griglia (o il buffer), va in `PLAY` o in `OVERDUB`.
3. **UNDO / REDO per canale** (un livello): `undoData` è uno snapshot grande
   quanto il buffer del canale, allocato al primo take (`EnsureUndoBuffer`).
   `SnapshotForUndo` copia prima del take; `ChannelUndo`/`ChannelRedo` fanno
   *swap* dei puntatori con `SwapUndoSlot` (mai copie: il thread audio non vede
   mai un buffer liberato). `undoValid` viene consumato dall'undo; `redoValid`
   esiste solo se il take annullato era un overdub. `AZZERA` invalida entrambi.
   Undo/redo disabilitati durante `REC`/`OVERDUB`.
4. **Refresh indicatori scelto dalla GUI** (`Opzioni audio` ->
   `Aggiornamento indicatori`, combo `IDC_CMB_REFRESH`, valori 16/25/50/100/250
   ms, default 50). Salvato in `cindylooper.ini` `[Display] IndicatorRefreshMs`.
   `ApplyMeterRefresh` riarma il timer, chiama `timeBeginPeriod(1)` sotto i 16 ms
   e ricalcola `g_meterDecay = 0.55^(ms/250)` così la dissolvenza resta
   identica. Link: `winmm`.

Extra: `endOfLoop` esportato/importato in `project.json`; layout striscia su due
righe (`kRowHeight` 92); bump `kAppVersion` 0.3.0; CMake project 0.3.0.

## Mappa del codice (`src/main.cpp`, un namespace anonimo)

- Costanti/ID: `kRowHeight`, `IDC_CH_END_BASE`/`UNDO`/`REDO`, `IDC_CMB_REFRESH`.
- `MixerChannel`: atomics `data/maxFrames/length/recordPos/playPos/mode/gain/
  mute/recordRate/peakMilli/endMode/undoData/undoLen/undoRate/undoValid/
  redoValid/lastTakeDub` + HWND della striscia.
- `OnBufferSwitch`: passata di registrazione (limite = griglia) e passata di
  riproduzione/overdub; nessuna allocazione, nessun lock.
- Griglia: `g_loopFrames`/`g_loopRate`, `ClaimLoopGrid`, `ReleaseGridIfEmpty`.
- Comandi: `ChannelRec/Play/Stop/Overdub/Clear/Mute/Undo/Redo/EndMode`,
  `EndOtherTakes`, `SnapshotForUndo`, `SwapUndoSlot`.
- UI: `UpdateChannelStrip`, `CreateChannelControls` (9 pulsanti), `LayoutMainWindow`,
  meter (`g_meterVal`, `MeterProc`, `UpdateMeter`), opzioni (`OpenOptions`,
  `RefreshOptionsControls`, `ApplyOptionsFromDialog`).
- Timer: `WM_CREATE` -> `ApplyMeterRefresh(h)`; `WM_TIMER` aggiorna stato,
  strisce, info griglia e meter.
- `ResetMixer`/`WM_DESTROY`: liberano `data` **e** `undoData`.

## Test

Harness headless senza driver (`work/timing-test.cpp` include `../src/main.cpp`
con `#define WinMain ...`, costruisce `StreamParams` finti e guida
`OnBufferSwitch`). Copre: griglia dal primo loop, cap sui loop successivi,
chiusura anticipata, riproduzione completa, riavvio `PLAY`, mute, re-record,
rilascio griglia, cambio rate, esclusione dei take, fine loop in overdub,
undo/redo (anche undo di un take nuovo e rilascio griglia). **55 controlli, tutti
verdi.** Compilazione (dalla radice del repo):

```
work/tools/mingw64/bin/g++.exe -std=c++17 -O2 -w -D_CRT_SECURE_NO_WARNINGS \
  -DIEEE754_64FLOAT=1 -IASIOSDK/common -IASIOSDK/host -IASIOSDK/host/pc -Isrc \
  work/timing-test.cpp ASIOSDK/common/asio.cpp ASIOSDK/host/asiodrivers.cpp \
  ASIOSDK/host/pc/asiolist.cpp -o work/timing-test.exe -static -lole32 -luser32 \
  -lgdi32 -ladvapi32 -lcomctl32 -lshell32 -lmfplat -lmfreadwrite -lmfuuid \
  -lwininet -lwinmm
```

UI: `powershell -File work/mixer-ui.ps1` (strisce) e `work/options-ui.ps1`
(dialogo opzioni con la combo refresh), screenshot in `work/*.png`.

## Semantica da non rompere

- La griglia è **solo un tetto**: niente viene mai tagliato; `FINE REC` anticipato
  è lecito; la riproduzione non deve mai tagliare (test esistenti).
- 0.3.0 è la prima release con griglia, `MUTE`, riavvio `PLAY` e undo: nel tag
  `v0.2.1` non c'erano, quindi non dare per verificati dall'utente quei punti
  oltre a export/import e aggiornamento automatico.
- `recordRate` cambia con il rate: una griglia a rate diverso viene scartata al
  `REC`.
- Lo swap undo/redo è sicuro perché entrambi i buffer sono `maxFrames`.

## Caveat onesti

- Il percorso audio reale (driver ASIO vero) non è provabile su questa macchina:
  verificato solo con harness e UI senza driver.
- Undo = 1 livello per canale; +30 s di RAM per canale al primo take.
- `timeBeginPeriod` resta alzato finché l'app vive se si sceglie 16 ms.
- `REC` durante `OVERDUB` chiude e torna `PLAY` (scelta: evitare di cancellare
  il loop per un tocco sbagliato). Sull'RC-505 il dubbio non esiste: il tasto e'
  lo stesso della traccia e `Rec Action` vale a fine loop.

## Prossimi passi suggeriti (ordine RC-505)

1. Misure/BPM: Measure AUTO/FREE/1..N al posto della sola griglia in frame;
   count-in e metronomo.
2. Quantize `REC END` / `MEASURE`.
3. Per canale: `OneShot`, `Reverse`, `Pan`, `PlayLevel` in dB.
4. Modalita' di avvio/arresto di gruppo (`ALL START/STOP`, `StartMode`).
5. Effetti INPUT/TRACK (FX A-C, MULTI/SINGLE), poi rhythm e MIDI.
