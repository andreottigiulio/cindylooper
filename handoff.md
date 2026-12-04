# Handoff — CindyLooper 0.3.2

Stato al 2026-12-04. Progetto: host ASIO minimale con mixer di loop multicanale
(Win32, C++17, un solo `src/main.cpp`), che ricalca le regole dell'RC-505 e le
estende oltre i 5 canali. Contratto: identificatori/commenti in inglese, UI in
italiano, stringhe letterali solo ASCII (le chiamate `*A` le interpreta in
CP1252, non UTF-8). Base rilasciata: `v0.3.1` (undo/redo multilivello, contatore
take, offerta ASIO4ALL).

## Fatto in questo giro (0.3.2)

1. **Modello del tempo come sull'RC-505** (`src/main.cpp:445-461`): `g_tempo`
   40.0–250.0 BPM (default 120.0, un decimale), `g_beatNum`/`g_beatDen` con le
   firme `kBeats[]` 2/4…7/4 e 5/8…15/8 (`src/main.cpp:118-124`), e la griglia di
   sessione espressa in **misure** (`g_gridMeasures`) invece che in campioni.
   - `MeasureFrames(rate, tempo, num, den) = (60/tempo) * num * (4/den) * rate`
     (`src/main.cpp:482`), `SessionMeasureFrames` (`:488`) e
     `RecomputeSessionGrid()` (`:505`) sono l'unica fonte dei `g_loopFrames`
     che vede il thread audio.
   - Il `Beat` è bloccato quando esiste un loop: `ApplyOptionsFromDialog`
     controlla le lunghezze dei canali e risponde con il messaggio
     "Il Beat non si puo cambiare dopo aver registrato un loop."
     (`src/main.cpp:1733-1750`), come sulla macchina vera.
2. **`Misure del loop`: preferenza vs griglia** (`src/main.cpp:448-453`). Nuovo
   `g_loopLenPref` = cosa l'utente ha scelto (0 = AUTO, N = fisso);
   `g_gridMeasures` = la griglia viva, che può essere stata catturata da un take.
   - `ClearSessionGrid()` (`:520`) **ripristina il fisso** invece di azzerare:
     una lunghezza fissa è un'impostazione, non una griglia catturata.
   - `ClaimLoopGrid()` (`:531`) cattura in AUTO arrotondando per eccesso a un
     numero intero di misure (max `kMaxGridMeasures` = 32).
   - `RestoreSavedSettings()` ri-àncora il griglia fissa **dopo** che il rate del
     driver è reale (`g_loopRate` + `RecomputeSessionGrid`), perché il timing è
     stato caricato prima che il driver esistesse.
3. **`Measure` per canale**: `MixerChannel::measure` (`src/main.cpp:316-319`) con
   `kMeasureAuto` (-2) / `kMeasureFree` (-1) / 1…32, più `g_measurePref[]`
   (`:478`) che conserva il valore anche degli slot senza striscia.
   `TakeFrameLimit()` (`:2465`) è il tetto del take: `FREE` = solo il cap di
   30 s, numero = quel numero di misure, `AUTO` = la griglia di sessione.
4. **Quantize** (`g_quantize`, 0 = `REC END`, 1 = `MISURA`, 2 = `BATTUTA`):
   `QuantizeTakeEnd()` (`:2441`) sposta la chiusura del take al confine scelto e
   salta i canali in `FREE`. Non taglia mai audio: sposta solo il punto in cui
   il take viene dichiarato finito.
5. **Count-in e metronomo interno**: `g_countInRec` / `g_countInPlay` (OFF o una
   misura), `g_countInUntil` e `ClickState g_click` (`:462-473`). Il click è
   generato nel callback (`:1089-1123`): tono 1 kHz con envelope, accento sul
   primo beat della misura. Gli avvii in ritardo stanno su `pendingMode` /
   `pendingAt` (`:326-327`) letti sull'orologio audio `g_streamFrames`;
   `CancelPendingStart()` (`:2404`) li scarta, e un count-in già in corso viene
   saltato se qualcosa sta già suonando (`:993-995`).
6. **UI**: `Opzioni audio` riorganizzata a due colonne con `Tempo` (combo
   editabile, si può digitare), `TAP` (`TapTempo()` su 8 pressoni, `:1505`),
   `Beat`, `Misure del loop`, `Quantize`, `Count-in REC`/`PLAY` e una combo
   `Measure` per canale (`IDC_CMB_MEASURE_BASE + i`, `:1931`). Helper nuovi:
   `FillTempoCombo`/`FillBeatCombo`/`FillMeasureChoices`/`FillLoopLengthCombo`/
   `FillQuantizeCombo`/`FillCountInCombo` (`:1413-1499`) e `ComboEditText()`
   (`:1679`) — `GetWindowText` sulla combo legge la lista, non quello che è
   stato digitato, quindi il tempo si legge dal figlio edit (id 1001, `CMC_EDIT`).
7. **Persistenza**: `SaveTimingSettings()` / `LoadTimingSettings()`
   (`src/main.cpp:724-803`) su sezione `[Timing]`: `Bpm`, `BeatNumerator`,
   `BeatDenominator`, `LoopMeasures`, `Quantize`, `CountInRec`, `CountInPlay`,
   `ChannelNMeasures`. `project.json` ha il blocco `timing` (export `:3029-3037`,
   import `:3478-3520`, tutto opzionale: un progetto vecchio usa i default) e il
   campo `measures` per canale.
8. **Guida al primo avvio** (`src/main.cpp:150-190`, `:4229-4340`): finestra
   `CindyLooperSplash` dipinta con `DrawText` (niente `.rc`), 5 passi in
   italiano + nota versione, pulsante `Ho capito` che nasconde (non distrugge),
   `?` (`IDC_BTN_HELP = 1008`) sulla finestra principale che la riapre, e
   `ShowSplash()` prima di `OpenOptions()` quando non esiste `cindylooper.ini`.
9. **Corretto l'arresto anomalo all'apertura di `Opzioni audio`** (0xC000041D):
   `ASIOExit()` scarica il driver attraverso il globale SDK `asioDrivers`, che
   l'host non pubblicava mai -> `this` nullo. Ora `EnsureAsioDrivers()`
   (`src/main.cpp:577-583`) imposta anche `asioDrivers`, e `WinMain` lo azzera
   alla chiusura. **Difetto presente anche in 0.3.1** (riprodotto su `HEAD`).

Extra: bump `kAppVersion` 0.3.2 (`:3732`) e CMake project 0.3.2; script e
materiali di verifica spostati da `work/` (ignorato) a `tests/` tracciato.

## Mappa del codice (`src/main.cpp`, un namespace anonimo)

- Costanti/ID: `kSplash*` + `kSplashSteps[]` + `kSplashNoteBody` (`:150-190`),
  `kBeats`/`kTempoMin`/`kTempoMax`/`kMeasureAuto`/`kMeasureFree`/
  `kMaxGridMeasures` (`:118-128`), `IDC_BTN_HELP`/`IDC_BTN_SPLASH_OK` (`:72-73`),
  `IDC_CMB_TEMPO`/`IDC_BTN_TAP`/`IDC_CMB_BEAT`/`IDC_CMB_LOOPLEN`/
  `IDC_CMB_QUANTIZE`/`IDC_CMB_CIN_REC`/`IDC_CMB_CIN_PLAY`/
  `IDC_CMB_MEASURE_BASE` (`:86-93`).
- Stato tempo: `g_tempo`, `g_beatNum`, `g_beatDen`, `g_gridMeasures`,
  `g_loopFrames`, `g_loopRate`, `g_loopLenPref`, `g_quantize`, `g_countInRec`,
  `g_countInPlay`, `g_streamFrames`, `g_countInUntil`, `g_click`,
  `g_measurePref[]` (`:445-478`).
- Griglia: `MeasureFrames`, `SessionMeasureFrames`, `RecomputeSessionGrid`,
  `ClearSessionGrid`, `ClaimLoopGrid`, `ReleaseGridIfEmpty` (`:2349`).
- `OnBufferSwitch` (`:963`): orologio `g_streamFrames`, avvii posteggiati
  (`:984-995`), passata di registrazione con tetto = griglia, riproduzione /
  overdub, click del count-in (`:1089-1123`).
- Canale: `StartChannelMode` (`:2414`), `CancelPendingStart`, `QuantizeTakeEnd`,
  `TakeFrameLimit`, `EndOtherTakes`, `ChannelRec/Play/Stop/Overdub/Clear/Mute/
  Undo/Redo/EndMode`.
- Opzioni: `OpenOptions` (`:1863`), `RefreshOptionsControls`, `Fill*Combo`,
  `ComboEditText`, `SelectedComboData`, `ApplyOptionsFromDialog` (`:1703`),
  `SaveTimingSettings`, `LoadTimingSettings`, `ApplySavedSettingsToDriver`.
- Splash: `PaintSplash`, `SplashProc`, `ShowSplash` (`:4229-4340`), classe
  registrata in `WinMain` insieme a `kAppClass`/`kOptClass`/`kMeterClass`.
- ASIO SDK: `EnsureAsioDrivers` pubblica `asioDrivers` per `ASIOExit()`;
  `WinMain` fa `delete g_drivers` + `asioDrivers = nullptr` prima di
  `CoUninitialize()`.

## Test

- **Harness headless**: `tests/timing-test.cpp` (include `../src/main.cpp` con
  `#define WinMain ...`, driver finto, guida `OnBufferSwitch`). Eseguirlo con
  `powershell -File tests/run-timing-test.ps1` (compila con il g++ portatile in
  `work/tools`, poi lancia). **134 controlli, tutti verdi**
  (`TUTTI I TEST PASSATI`). Copre: griglia dal primo take, cap sui successivi,
  `FINE REC` anticipato, `FREE`, misure per canale, quantize su misura/battuta,
  count-in REC e PLAY, TAP/tempo, cambio rate, undo/redo multilivello, e la
  sezione 26 = "una lunghezza fissa è un'impostazione, non una griglia"
  (sopravvive a `ChannelClear`, `AUTO` resta senza griglia finché un take non la
  definisce).
- **Prova "le opzioni non fanno più cadere l'app"**: `powershell -File
  tests/options-alive-probe.ps1` (apre il dialogo via `WM_COMMAND 1001` e
  verifica che il processo sia vivo e chiuda con codice 0).
- **Prova del timing dalla UI**: `tests/tempo-ui.ps1` (selezione dalla lista,
  lettura della riga `IDC_ST_LOOP` e delle chiavi `[Timing]` dell'inI).
  Nota: da un processo esterno **non** si può scrivere nel campo edit di una
  combo — `SetWindowTextW`/`GetWindowTextW` cross-process non arrivano
  all'app; si seleziona dalla lista. Digitare davvero il BPM con la tastiera
  resta da confermare a mano.
- **Screenshot**: `tests/options-ui.ps1` -> `tests/out/options-ui.png`
  (dialogo a due colonne), `tests/splash-shot.ps1` ->
  `tests/out/splash.png`. Lo script della guida nasconde `cindylooper.ini` per
  simulare il primo avvio, verifica `Ho capito` (nasconde) e `?` (riapre), e
  **rimette a posto l'ini** alla fine; output in `tests/out/` (ignorato da git).

## Semantica da non rompere

- I frame non sono niente senza il rate a cui sono stati catturati:
  `g_loopRate` + `RecomputeSessionGrid()` vanno aggiornati insieme, e un cambio
  di frequenza scarta la griglia.
- `g_loopLenPref` (scelta) e `g_gridMeasures` (griglia viva) sono due cose
  diverse: `AZZERA`/`ClearSessionGrid` riportano il fisso, non lo cancellano.
- La griglia è **solo un tetto**: niente viene mai tagliato; `FINE REC` anticipato
  è lecito; la riproduzione non deve mai tagliare.
- `Quantize` sposta il punto di chiusura, non l'audio; i canali `FREE` non si
  quantizzano e non hanno tetto in misure.
- Un solo take alla volta (`EndOtherTakes`) include i take posteggiati:
  `CancelPendingStart` li scarta prima che registrino.
- Il click si genera dentro il callback: nessuna allocazione, nessun lock, solo
  `g_click` (thread audio) e `g_countInUntil`.
- Il `Beat` non si cambia con loop registrati; il `Tempo` sì (come sulla RC-505,
  dove il tempo agisce sulla durata già registrata).
- `maxFrames` non cambia mai dopo la prima allocazione; gli snapshot undo/redo
  copiano dentro `data`, mai scambiando puntatori.
- Le stringhe della UI restano ASCII (le chiamate `*A` leggono CP1252).
- La guida al primo avvio non deve salvare niente: `Ho capito` nasconde, e
  `ShowSplash()` ricrea la finestra solo se era stata distrutta.

## Caveat onesti

- Il percorso audio reale (driver ASIO vero) non è provabile su questa macchina:
  count-in, click e quantize sono verificati solo con l'harness senza driver.
- Per ASIO4ALL sono verificati URL, firma, digest e pulsanti; la wizard non è
  mai stata eseguita qui, quindi né l'installazione né l'audio con ASIO4ALL sono
  provati.
- Digitare il BPM a mano nella combo non è stato provato con una tastiera vera
  (l'automazione cross-process non arriva al campo edit): il codice legge
  l'edit del figlio, ma serve una conferma manuale.
- Il click del count-in è un 1 kHz generato in-app: non è il metronomo
  dell'RC-505, il livello non è regolabile e non c'è uscita MIDI.
- Il `Measure` per canale sta nelle Opzioni audio, non sulla striscia: si vede
  solo aprendo il dialogo.
- Nessuna sincronia di gruppo (`ALL START/STOP`) e nessun contatore visibile di
  battuta/misura.
- La cronologia undo/redo non entra in `project.json`: dopo import/export i loop
  restano ma il contatore riparte da 1.
- Con GCC manca la protezione SEH attorno a `ASIOExit`/`removeCurrentDriver`.

## Prossimi passi suggeriti (ordine RC-505)

1. Per canale: `OneShot`, `Reverse`, `Pan`, `PlayLevel` in dB, e l'azione di
   fine loop visibile sulla striscia.
2. Avvio/arresto di gruppo (`ALL START` / `ALL STOP`, `StartMode`) e display di
   battuta/misura.
3. Metronomo con livello e uscita dedicati, poi sincronia MIDI.
4. Effetti `INPUT`/`TRACK` (FX A-C, MULTI/SINGLE), poi rhythm e MIDI.
5. Oltre i 5 canali: verificare che 8 piste con griglia reggano la CPU reale.
