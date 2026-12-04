# Handoff — CindyLooper 0.3.3 (in corso)

Stato al 2026-12-05. Progetto: host ASIO minimale con mixer di loop multicanale
(Win32, C++17, un solo `src/main.cpp`), che ricalca le regole dell'RC-505 e le
estende oltre i 5 canali. Contratto: identificatori/commenti in inglese, UI in
italiano, stringhe letterali solo ASCII (le chiamate `*A` le interpreta in
CP1252, non UTF-8). Base rilasciata: `v0.3.2` (tempo/beat/misure RC-505, guida
al primo avvio); il lavoro qui sotto non è ancora rilasciato.

## Fatto in questo giro (0.3.3, in corso)

1. **Il tempo esce dalle Opzioni audio**: BPM+TAP, `Beat`, `Misure del loop`,
   `Quantize`, `Count-in REC`/`PLAY` e le `Misure per canale` stanno in un
   pannello `Tempo sessione` della finestra principale, tra i pulsanti in alto e
   il mixer (`CreateTimingPanel` `src/main.cpp:1743`, `RefreshTimingControls`
   `:1848`, `ApplyTimingFromMain` `:2091`). Motivo: sono dati del progetto, non
   del driver.
   - Costanti nuove: `kTimingTop` 150, `kTimingHeight` 354 (`:166`),
     `kTimingLeft` 18, `kTimingPitch` 96, `kTimingSlotWidth` 88, `kGroupPitch` 48,
     `kGroupWidth` 44; `kMasterTop = kTimingTop + kTimingHeight + 58` (`:173`) e
     `kChannelsTop` (`:175`) ne derivano, quindi la finestra è cresciuta
     (424x951 con 3 piste).
   - Le scelte si applicano su `CBN_SELCHANGE`/`CBN_EDITCHANGE` senza OK
     (`MainProc` `:5312`), i controlli di gruppo e la riga parametri sul
     `BN_CLICKED` (`:5323`, `:5330`) e `TAP` subito dopo (`TapTempo` `:1912`,
     chiamato `:5340`);
     `g_timingUiSyncInProgress` protegge dai loop di ripopolamento.
   - La griglia `Misure per canale` è fissa a otto slot (4 per riga) creata una
     volta; `RefreshTimingControls` mostra/nasconde combo e numerino
     (`IDC_ST_MEASURE_BASE + i`) secondo `g_mixer.count`, e viene richiamata da
     `AddMixerChannel`, `ImportProject` e `WinMain`.
   - `ApplyOptionsFromDialog` (`:2263`) ora fa solo audio: driver, ingresso,
     uscita, frequenza, buffer, refresh. Il dialogo è passato da 406x677 a
     406x429 (`OpenOptions` `:2325`).
   - Guida al primo avvio: passo 4 aggiornato a parlare del pannello **e** della
     riga `Parametri del canale`; la finestra della guida è salita a 420 px
     (`kSplashHeight` `src/main.cpp:186`) perché il testo in più usciva dal
     bordo inferiore (`PaintSplash` `:5060` misura ogni passo con `DT_CALCRECT`).
7. **Corretto lo slider di volume delle piste: il cursore non si disegnava**
   (segnalazione: "lo slider del volume dei canali è malforme, non appare, poi
   se ci clicco si"). `AddControl` (`src/main.cpp:1478`) accetta ora un
   `visible` opzionale; il trackbar di ogni striscia è creato **nascosto**,
   riceve `TBM_SETRANGE`/`TBM_SETPOS` e solo dopo viene mostrato
   (`CreateChannelControls` `src/main.cpp:2787`). Il master non aveva il
   difetto perché nasce mentre la finestra è ancora occulta.
   - La finestra principale ha `WS_CLIPCHILDREN` nello stile della finestra
     (`src/main.cpp:5468`): senza, il padre ridipingeva sopra i figli.
     Lo stile **di classe** non è possibile (la `CreateWindow` falliva e
     l'app usciva con codice 1).
   - `WS_CLIPCHILDREN` però non cancella i pixel di un figlio nascosto: per gli
     slot griglia senza pista ci pensa `InvalidateFreed`
     (`src/main.cpp:1837`, chiamato da `RefreshTimingControls` `:1848`), che
     invalida il rettangolo liberato in coordinate del padre.
8. **Avvio di gruppo come sull'RC-505** (`ALL START/STOP` + `Track:StartMode` +
   `Play:All Start` + `Play:Fade Time`):
   - `TUTTI AVVIA/STOP` (`IDC_BTN_ALL = 1009`, creato in `WM_CREATE`
     `src/main.cpp:5251`, gestito `:5364`) chiama `AllStartStop()` (`:3343`):
     se qualcosa suona o è posteggiato, ferma **tutte** le piste con
     `ChannelStop`; se sono tutte ferme avvia solo quelle con `allStart`.
     Ogni pista si posteggia sullo stesso confine di `Quantize`
     (`QuantizedStart` `:3023`), quindi parte insieme. Il pulsante è
     abilitato solo con lo streaming aperto (`UpdateToggleText` `:2010`).
   - Griglia `Avvio di gruppo`: otto `BS_AUTOCHECKBOX` (`IDC_CHK_ALL_BASE + i`)
     = `Play:All Start` della pista; una volta c'erano sotto anche otto
     `BS_PUSHLIKE` `N:IMM`/`N:FADE`, sostituiti dalla riga `Parametri del
     canale` di questo stesso giro (vedi punto 10).
   - `Fade` (`IDC_CMB_FADE = 2100`, combo `FillFadeTimeCombo` `:1692`) =
     `Play:Fade Time`: 1/2/4/8 misure, `g_fadeMeasures` (`:550`).
   - La dissolvenza non usa atomiche per campione: `MixerChannel::playFade` /
     `fadeStep` (`:371-372`) sono un livello fisso 16.16 (`kUnity = 1<<24`,
     `:151`) che `StartChannelMode` (`:3131`) arma a 0 con passo
     `kUnity / frames + 1` e che `OnBufferSwitch` (`:1115`, rampa `:1240-1250`)
     scala e porta a unity, spegnendo il passo quando arriva.
9. **Display di battuta/misura e tempo rimanente** (`Sys:Display` = `REMAIN`):
   - `IDC_ST_POSITION = 1010` (`WM_CREATE` `src/main.cpp:5261`) è la prima riga
     del testo sotto `Mixer`, aggiornata da `UpdatePosition()` (`:2538`) a ogni
     `WM_TIMER` (`:5282`).
   - Tre stati onesti: senza streaming `Streaming fermo: il conteggio parte con
     AVVIA`; a riposo la durata di una take nuova (`una nuova ripresa dura X s`,
     il minimo dei `TakeFrameLimit` delle piste ferme, o `premi REC su un canale
     per iniziare`); in marcia `Misura B di M, battuta P` + cosa fa ogni pista
     (`1: registra, chiude tra 3.20 s`, `2: si ferma tra 1.45 s`, `3: riproduce
     4.00 s`), con `g_posOrigin` (`:553`) che àncora il conteggio alla battuta
     del gruppo e va a 0 quando lo streaming si ferma.
   - `TimeLeftSeconds()` (`:2508`) è l'unica fonte dei secondi rimanenti:
     REC = `recLimitFrames - recPos`, PLAY/OVERDUB = `length - playPos`,
     posteggiato = `pendingAt - clock` o `stopAt - clock`, pista ferma = negativo.

10. **Parametri per pista come sull'RC-505** (`Track:StartMode`,
    `Track:StopMode`, `Track:Reverse`, `Track:One-Shot`): la riga `Parametri del
    canale` (`CreateTimingPanel` `:1811-1831`) sceglie la pista con otto pulsanti
    `1`..`8` (`IDC_TAB_CH_BASE = 2080`, `g_trackTab` `:547`) e sotto ha le sue
    quattro impostazioni: `Partenza` (`IDC_CMB_STARTMODE = 2120`,
    `FillStartModeCombo` `:1706`), `Arresto` (`2121`, `FillStopModeCombo` `:1717`),
    `Reverse` (`2122`) e `One shot` (`2123`).
    - I campi stanno in `MixerChannel`: `startMode` `:360`, `stopMode` `:365`,
      `reverse` `:366`, `oneShot` `:367`; `stopAt`/`fadingOut` (`:376-377`) sono
      l'arresto chiesto e non ancora raggiunto.
    - Il giro: `ChannelStop` (`:3305`) con `FADE OUT` arma `ArmDeferredStop`
      (`:3109`, durata `FadeFrames()` `:3062`) e con `FINE LOOP` arma
      `ArmPhraseEnd` (`:3079`) che fissa `stopAt` alla fine del giro; una seconda
      pressione ferma subito. `UpdateChannelStrip` (`:2381`) mostra `STOP ORA`
      (`:2410`) finché l'arresto è in attesa.
    - `reverse`/`oneShot` li legge il callback: `OnBufferSwitch` `:1224` legge il
      buffer dall'ultimo campione all'indietro, `:1226` e `:1273` tagliano su
      `stopAt` e spengono la pista quando ci arriva; `ChannelOverdub` (`:3369`)
      e `:1190` rifiutano l'overdub di una take in reverse o one-shot, e una
      one-shot che finisce va in PLAY invece che in OVERDUB.
    - Persistenza: `SaveTimingSettings` `:841-861` e `LoadTimingSettings`
      `:919-948` scrivono/leggono `Channel%dAllStart/StartMode/StopMode/Reverse/
      OneShot` con i valori fuori range riportati ai default; una striscia nuova
      riprende le sue preferenze in `CreateChannelControls` `:2791-2802`
      (`g_stopPref`/`g_reversePref`/`g_oneShotPref`).
    - `project.json` porta gli stessi campi (`ExportProject` `:3686`, `stopMode`
      `:3768`; `ImportProject` `:4174`).
11. **Il display in testo normale** (richiesta: "il display dell'RC-505 fa
    cacare a morte... possiamo avere un testo normale"): la terza riga di
    `IDC_ST_POSITION` elenca i parametri accesi scritti per nome invece delle
    pagine a cellanine — `reverse sul canale 2, one shot sul canale 2, partenza
    in dissolvenza sul canale 2`, singolare/plurale corretti, e
    `Nessun parametro attivo sui canali` quando sono tutti spenti
    (`UpdatePosition` `:2645-2672`, `AppendReadout` `:2498`). Il controllo è alto
    52 px per stare su tre righe (`:5261-5263`).
12. **Corretto un blocco della finestra** introdotto dalla riga parametri: gli
    otto selettori di pista erano `BS_AUTORADIOBUTTON | BS_PUSHLIKE`, e la classe
    radio di Windows passa da un fratello all'altro con
    `USER32!GetNextDlgTabItem` finché trova la fine del gruppo `WS_GROUP`; qui i
    gruppi non erano delimitati, quindi un clic (anche del mouse vero) lasciava
    il thread UI al 100% di CPU e la finestra non rispondeva più. Ora sono
    `BS_AUTOCHECKBOX | BS_PUSHLIKE` (`:1818-1821`) e l'esclusiva la mantiene
    `RefreshTimingControls` `:1869-1889`. Aggiungere `WS_GROUP` **non** bastava:
    provato e scartato.

## Fatto in questo giro (0.3.2)

1. **Modello del tempo come sull'RC-505** (`src/main.cpp:479-496`): `g_tempo`
   40.0–250.0 BPM (default 120.0, un decimale), `g_beatNum`/`g_beatDen` con le
   firme `kBeats[]` 2/4…7/4 e 5/8…15/8 (`src/main.cpp:124-127`), e la griglia di
   sessione espressa in **misure** (`g_gridMeasures`) invece che in campioni.
   - `MeasureFrames(rate, tempo, num, den) = (60/tempo) * num * (4/den) * rate`
     (`src/main.cpp:527`), `SessionMeasureFrames` (`:533`) e
     `RecomputeSessionGrid()` (`:550`) sono l'unica fonte dei `g_loopFrames`
     che vede il thread audio.
   - Il `Beat` è bloccato quando esiste un loop: `ApplyTimingFromMain`
     controlla le lunghezze dei canali e risponde con il messaggio
     "Il Beat non si puo cambiare dopo aver registrato un loop."
     (`src/main.cpp:1951-1959`), come sulla macchina vera.
2. **`Misure del loop`: preferenza vs griglia** (`src/main.cpp:484-487`). Nuovo
   `g_loopLenPref` = cosa l'utente ha scelto (0 = AUTO, N = fisso);
   `g_gridMeasures` = la griglia viva, che può essere stata catturata da un take.
   - `ClearSessionGrid()` (`:565`) **ripristina il fisso** invece di azzerare:
     una lunghezza fissa è un'impostazione, non una griglia catturata.
   - `ClaimLoopGrid()` (`:576`) cattura in AUTO arrotondando per eccesso a un
     numero intero di misure (max `kMaxGridMeasures` = 32).
   - `RestoreSavedSettings()` ri-àncora il griglia fissa **dopo** che il rate del
     driver è reale (`g_loopRate` + `RecomputeSessionGrid`), perché il timing è
     stato caricato prima che il driver esistesse.
3. **`Measure` per canale**: `MixerChannel::measure` (`src/main.cpp:343`) con
   `kMeasureAuto` (-2) / `kMeasureFree` (-1) / 1…32, più `g_measurePref[]`
   (`:512`) che conserva il valore anche degli slot senza striscia.
   `TakeFrameLimit()` (`:2835`) è il tetto del take: `FREE` = solo il cap di
   30 s, numero = quel numero di misure, `AUTO` = la griglia di sessione.
4. **Quantize** (`g_quantize`, 0 = `REC END`, 1 = `MISURA`, 2 = `BATTUTA`):
   `QuantizeTakeEnd()` (`:2811`) sposta la chiusura del take al confine scelto e
   salta i canali in `FREE`. Non taglia mai audio: sposta solo il punto in cui
   il take viene dichiarato finito.
5. **Count-in e metronomo interno**: `g_countInRec` / `g_countInPlay` (OFF o una
   misura), `g_countInUntil` e `ClickState g_click` (`:498-507`). Il click è
   generato nel callback (`:1181-1215`): tono 1 kHz con envelope, accento sul
   primo beat della misura. Gli avvii in ritardo stanno su `pendingMode` /
   `pendingAt` (`:360-361`) letti sull'orologio audio `g_streamFrames`;
   `CancelPendingStart()` (`:2743`) li scarta, e un count-in già in corso viene
   saltato se qualcosa sta già suonando (`:2772-2780`).
6. **UI** (poi spostata nel pannello `Tempo sessione`, vedi 0.3.3):
   `Opzioni audio` riorganizzata a due colonne con `Tempo` (combo
   editabile, si può digitare), `TAP` (`TapTempo()` su 8 pressoni, `:1751`),
   `Beat`, `Misure del loop`, `Quantize`, `Count-in REC`/`PLAY` e una combo
   `Measure` per canale (`IDC_CMB_MEASURE_BASE + i`, creata in
   `CreateTimingPanel` `:1613`). Helper nuovi:
   `FillTempoCombo`/`FillBeatCombo`/`FillMeasureChoices`/`FillLoopLengthCombo`/
   `FillQuantizeCombo`/`FillCountInCombo` (`:1510-1598`) e `ComboEditText()`
   (`:1905`) — `GetWindowText` sulla combo legge la lista, non quello che è
   stato digitato, quindi il tempo si legge dal figlio edit (id 1001, `CMC_EDIT`).
7. **Persistenza**: `SaveTimingSettings()` / `LoadTimingSettings()`
   (`src/main.cpp:771-880`) su sezione `[Timing]`: `Bpm`, `BeatNumerator`,
   `BeatDenominator`, `LoopMeasures`, `Quantize`, `CountInRec`, `CountInPlay`,
   `ChannelNMeasures`. `project.json` ha il blocco `timing` (export `:3427-3444`,
   import `:3887-3935`, tutto opzionale: un progetto vecchio usa i default) e il
   campo `measures` per canale.
   Nuove chiavi anche per il gruppo: `FadeMeasures`, `ChannelNAllStart`,
   `ChannelNStartMode` (`SaveTimingSettings` `:799-816`, `LoadTimingSettings`
   `:866-885`) e i campi `fadeMeasures` / `startMode` / `allStart` in
   `project.json`.
8. **Guida al primo avvio** (`src/main.cpp:183-215`, `:4642-4760`): finestra
   `CindyLooperSplash` dipinta con `DrawText` (niente `.rc`), 5 passi in
   italiano + nota versione, pulsante `Ho capito` che nasconde (non distrugge),
   `?` (`IDC_BTN_HELP = 1008`) sulla finestra principale che la riapre, e
   `ShowSplash()` prima di `OpenOptions()` quando non esiste `cindylooper.ini`.
9. **Corretto l'arresto anomalo all'apertura di `Opzioni audio`** (0xC000041D):
   `ASIOExit()` scarica il driver attraverso il globale SDK `asioDrivers`, che
   l'host non pubblicava mai -> `this` nullo. Ora `EnsureAsioDrivers()`
   (`src/main.cpp:623`) imposta anche `asioDrivers`, e `WinMain` lo azzera
   alla chiusura. **Difetto presente anche in 0.3.1** (riprodotto su `HEAD`).

Extra: bump `kAppVersion` 0.3.2 (`:4145`) e CMake project 0.3.2; script e
materiali di verifica spostati da `work/` (ignorato) a `tests/` tracciato.

## Mappa del codice (`src/main.cpp`, un namespace anonimo)

- ID (`enum : int` `:64-111`): i controlli del pannello `IDC_CMB_TEMPO`..
  `IDC_CMB_MEASURE_BASE` (`:86-94`), `IDC_BTN_ALL = 1009` e
  `IDC_ST_POSITION = 1010` (`:73-74`), la griglia di gruppo
  `IDC_CHK_ALL_BASE = 2060`, la riga parametri `IDC_TAB_CH_BASE = 2080` (`:98`)
  e `IDC_CMB_STARTMODE`/`IDC_CMB_STOPMODE`/`IDC_CHK_REVERSE`/`IDC_CHK_ONESHOT`
  = 2120..2123 (`:100-103`), `IDC_CMB_FADE = 2100`.
- Costanti: `kRates`/`kBeats`/`kTempoMin`/`kTempoMax`/`kMeasureAuto`/
  `kMeasureFree`/`kMaxGridMeasures` (`:124-138`), `kStartImmediate`/
  `kStartFadeIn`/`kStopImmediate`/`kStopFadeOut`/`kStopLoopEnd`/
  `kFadeMeasures`/`kUnity` (`:141-151`), layout `kTimingTop`/`kTimingHeight`
  (`:166`)/`kMasterTop` (`:173`)/`kChannelsTop` (`:175`), guida `kSplash*`
  (`:185-190`) + `kSplashSteps[]` (`:194`) + `kSplashNoteBody` (`:223`),
  `kAppVersion` (`:4563`).
- Stato tempo: `g_tempo` (`:503`), `g_beatNum`, `g_loopFrames`, `g_loopRate`,
  `g_loopLenPref`, `g_quantize`, `g_countInRec`, `g_countInPlay`,
  `g_streamFrames` (`:503-519`), `g_measurePref[]` (`:536`),
  `g_startPref`/`g_allStartPref`/`g_stopPref`/`g_reversePref`/`g_oneShotPref`
  (`:540-545`), `g_trackTab` (`:547`),
  `g_fadeMeasures` (`:550`), `g_posOrigin` (`:553`).
- Canale: `struct MixerChannel` (`:340`) con `measure` (`:356`),
  `startMode`/`allStart` (`:360-361`), `stopMode`/`reverse`/`oneShot`
  (`:365-367`), la rampa `playFade`/`fadeStep` (`:371-372`),
  `fadingOut`/`stopAt` (`:376-377`), `pendingMode`/`pendingAt`.
- Griglia: `MeasureFrames` (`:557`), `SessionMeasureFrames` (`:563`),
  `RecomputeSessionGrid` (`:580`), `ClearSessionGrid` (`:595`), `ClaimLoopGrid`
  (`:606`), `ReleaseGridIfEmpty` (`:2994`).
- Pannello tempo: `FillMeasureChoices` (`:1648`), `FillFadeTimeCombo` (`:1692`),
  `FillStartModeCombo` (`:1706`), `FillStopModeCombo` (`:1717`),
  `CreateTimingPanel` (`:1743`, riga `Parametri del canale` `:1811-1831`),
  `InvalidateFreed` (`:1837`), `RefreshTimingControls` (`:1848`, selettore pista
  `:1869-1889`), `TapTempo` (`:1912`), `UpdateToggleText` (`:2010`),
  `ApplyTimingFromMain` (`:2091`, parametri per pista `:2213-2240`).
  Notifiche in `MainProc` (`:5174`): combo `:5312`, `BN_CLICKED` di gruppo
  `:5323`, selettori pista `:5330`, `TUTTI` `:5364`. In `WM_CREATE` (`:5237`):
  pulsante `TUTTI` `:5251`, pannello `:5253`, riga display `:5261`; il
  `WM_TIMER` (`:5282`) chiama `UpdatePosition()`.
- Display: `AppendReadout` (`:2498`), `TimeLeftSeconds` (`:2508`),
  `UpdatePosition` (`:2538`, elenco parametri accesi `:2645-2672`).
- Mixer/pittura: `AddControl` (`:1478`, con `visible` opzionale),
  `UpdateChannelStrip` (`:2381`, `STOP ORA` `:2410`), `CreateChannelControls`
  (`:2787`, preferenze riapplicate `:2791-2802`), `AddMixerChannel` (`:2864`),
  `ResetMixer` (`:3951`); `WS_CLIPCHILDREN` sullo stile della finestra
  (`:5468`).
- Audio: `OnBufferSwitch` (`:1115`) con orologio `g_streamFrames`, play reverse
  (`:1224`), taglio su `stopAt` (`:1226`), rampa `playFade` (`:1240-1250`),
  scadenza dell'arresto (`:1273-1279`), click del count-in;
  `EnsureAsioDrivers` (`:653`) che pubblica `asioDrivers`.
- Azioni canale: `EndOtherTakes` (`:2877`), `QuantizedStart` (`:3023`),
  `CancelPendingStart` (`:3050`), `FadeFrames` (`:3062`), `StopPending`
  (`:3072`), `ArmPhraseEnd` (`:3079`), `ArmDeferredStop` (`:3109`),
  `StartChannelMode` (`:3131`), `QuantizeTakeEnd` (`:3179`), `TakeFrameLimit`
  (`:3203`), `ChannelPlay` (`:3285`), `ChannelStop` (`:3305`), `AllStartStop`
  (`:3343`), `ChannelOverdub` (`:3369`).
- Persistenza/progetto: `SaveTimingSettings` (`:807`, chiavi per pista
  `:841-861`), `LoadTimingSettings` (`:868`, `:919-948`), `ExportProject`
  (`:3686`, `stopMode` `:3768`), `ImportProject` (`:4174`).
- Opzioni/Splash: `ApplyOptionsFromDialog` (`:2263`), `OpenOptions` (`:2325`),
  `PaintSplash` (`:5060`), `SplashProc` (`:5108`), `ShowSplash` (`:5144`),
  `WinMain` (`:5414`, una striscia creata all'avvio).

## Test

- **Harness headless**: `tests/timing-test.cpp` (include `../src/main.cpp` con
  `#define WinMain ...`, driver finto, guida `OnBufferSwitch`). Eseguirlo con
  `powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-timing-test.ps1`
  (compila con il g++ portatile in `work/tools`, poi lancia). **192 controlli
  verdi** (`TUTTI I TEST PASSATI`) sull'ultima build. Copre: griglia dal primo
  take, cap sui successivi, `FINE REC` anticipato, `FREE`, misure per canale,
  quantize su misura/battuta, count-in REC e PLAY, TAP/tempo, cambio rate,
  undo/redo multilivello, "una lunghezza fissa e un'impostazione, non una
  griglia", le sezioni 27-31 (`TUTTI` rispetta `All Start` e il confine di
  battuta, ferma una ripresa in corso, la rampa `FADE IN` primo frame `<0.01` /
  meta misura `0.20..0.30` / fine `~0.5` / `fadeStep` spento a unity, `IMM` a
  pieno subito, i secondi rimanenti) e le sezioni **nuove 32-36**: `Reverse`
  suona dall'ultimo campione, `One-Shot` chiude a fine giro e `PLAY` la
  riavvia, `Stop Mode IMMEDIATE` ferma sul clic, `LOOP END` completa la misura
  e una seconda pressione ferma subito (e l'attesa si cancella), `FADE OUT`
  scende sulla `Fade` (meta dissolvenza = meta livello, coda quasi silenziosa,
  rampa di nuovo a unity alla partenza successiva) e il modo e per pista: ch2
  si ferma, ch1 continua.
- **Prova "le opzioni non fanno piu cadere l'app"**: `powershell -File
  tests/options-alive-probe.ps1` -> `alive after start: True`,
  `title: CindyLooper 0.3.3`, `alive after options: True`.
- **Prova del timing dalla UI**: `powershell -File tests/tempo-ui.ps1` — **84
  controlli verdi, 0 falliti** (`==> tempo panel: tutto ok`) sull'ultima build.
  All'inizio salva `bin/cindylooper.ini` in `tests/out/cindylooper.ini.bak` e
  **azzera solo la sezione `[Timing]`** (le asserzioni descrivono lo stato di
  fabbrica), alla fine rimette a posto l'ini. Verifica: i sette controlli del
  pannello sulla finestra principale e **non** nel dialogo; la griglia mostra
  solo gli slot esistenti; una selezione applica subito; `TAP` con 5 colpi da
  500 ms -> `113.8 BPM`; `TUTTI presente e disabilitato senza streaming` con la
  coerenza del readout (`Streaming fermo`); gli otto slot di `Avvio di gruppo`;
  la riga `Parametri del canale` (selettore su 1, i quattro parametri di ch2
  cambiati e ch1 rimasto intatto, ch2 esclusa da `TUTTI`); `Fade` = "2 misure";
  le chiavi ini `Channel2StartMode=1`, `Channel2StopMode=2`,
  `Channel2Reverse=1`, `Channel2OneShot=1`, `Channel2AllStart=0`,
  `Channel1StartMode=0`, `FadeMeasures=2`; il readout in parole
  (`reverse sul canale 2, one shot sul canale 2, partenza in dissolvenza sul
  canale 2`); il riavvio (ripristino di beat/misure/quantize/count-in/`Fade` e
  del driver ASIO4ALL) e il fatto che `Chiudi` non tocchi l'audio.
  Due note: **il numero di piste non viene salvato**, quindi dopo il riavvio
  l'istanza riparte da una striscia e la prova ne riaggiunge due (`1005`) prima
  di controllare ch2; da un processo esterno **non** si puo scrivere nel campo
  edit di una combo (si seleziona dalla lista e si notifica `CBN_SELCHANGE`),
  mentre per i pulsanti funziona `BM_CLICK` — ed e proprio un `BM_CLICK` sul
  selettore di pista che ha fatto uscire il blocco del punto 12.
  Salva `tests/out/timing-panel.png` (424x951) e `tests/out/tempo-ui.log`.
- **Cattura dallo schermo** (l'unica che vede i pixel veri): `powershell -File
  tests/window-shot.ps1 -Channels 3` preme `Aggiungi canale` tre volte a finestra
  gia visibile e salva `tests/out/main-screen.png` e
  `tests/out/sliders-zoom.png`. Lo zoom non usa piu una coordinata fissa:
  `Shot::TopOf(parent, IDC_MASTER_SLIDER)` calcola da dove comincia la riga
  master, quindi il ritaglio segue il layout. Ultima prova: 4 piste con i
  cursori disegnati, `Avvio di gruppo`, `Parametri del canale` e le tre righe
  di display sopra il mixer. Lo script cambia il numero di piste
  nell'ini: rimettere a posto `tests/out/cindylooper.ini.bak` dopo.
- **Screenshot guida**: `tests/splash-shot.ps1` -> `tests/out/splash.png`
  (nasconde l'ini per simulare il primo avvio, verifica `Ho capito` e `?`, e
  **rimette a posto l'ini**); l'ultima prova mostra tutti e cinque i passi e la
  nota versione senza tagli. Output in `tests/out/` (ignorato da git).

## Semantica da non rompere

- I frame non sono niente senza il rate a cui sono stati catturati:
  `g_loopRate` + `RecomputeSessionGrid()` vanno aggiornati insieme, e un cambio
  di frequenza scarta la griglia.
- `g_loopLenPref` (scelta) e `g_gridMeasures` (griglia viva) sono due cose
  diverse: `AZZERA`/`ClearSessionGrid` riportano il fisso, non lo cancellano.
- La griglia e **solo un tetto**: niente viene mai tagliato; `FINE REC` anticipato
  e lecito; la riproduzione non deve mai tagliare.
- `Quantize` sposta il punto di chiusura, non l'audio; i canali `FREE` non si
  quantizzano e non hanno tetto in misure.
- Un solo take alla volta (`EndOtherTakes`) include i take posteggiati:
  `CancelPendingStart` li scarta prima che registrino.
- Il click si genera dentro il callback: nessuna allocazione, nessun lock, solo
  `g_click` (thread audio) e `g_countInUntil`.
- `TUTTI AVVIA/STOP` e un toggle sullo stato reale: se una pista suona **o** e
  posteggiata, la pressione ferma tutto (`ChannelStop` su tutti gli slot);
  altrimenti avvia solo le piste con `allStart`. Non esiste una versione
  "solo start".
- Le piste marcate `All Start` si posteggiano sullo stesso confine di
  `QuantizedStart`: la sincronia viene dall'orologio audio, non da un timer UI.
- La rampa `playFade`/`fadeStep` e di **proprieta del callback**: la UI la arma
  (livello 0 + passo `kUnity / frames + 1`) e `ChannelStop`/`ChannelClear`/
  `ResetMixer` la spengono; nel campione si usa aritmetica fissa 16.16, mai una
  `load()` per frame.
- `g_posOrigin` va azzerato quando lo streaming si ferma: altrimenti il
  conteggio riprende da una misura falsa.
- Il `Beat` non si cambia con loop registrati; il `Tempo` si (come sulla RC-505,
  dove il tempo agisce sulla durata gia registrata).
- `maxFrames` non cambia mai dopo la prima allocazione; gli snapshot undo/redo
  copiano dentro `data`, mai scambiando puntatori.
- Le stringhe della UI restano ASCII (le chiamate `*A` leggono CP1252).
- La guida al primo avvio non deve salvare niente: `Ho capito` nasconde, e
  `ShowSplash()` ricrea la finestra solo se era stata distrutta.
- Il pannello `Tempo sessione` non ha OK: ogni scelta va a `ApplyTimingFromMain`
  appena arriva la notifica, e `RefreshTimingControls` deve restare coperta da
  `g_timingUiSyncInProgress`, altrimenti il ripopolamento si ri-applica da solo.
- Il trackbar di una pista si crea **nascosto**, si da range e posizione, e solo
  poi si mostra: creato visibile su una finestra gia mostrata resta disegnato
  senza cursore finche non ci si clicca sopra.
- `WS_CLIPCHILDREN` protegge i figli dalla pittura del padre, ma non cancella i
  pixel di un figlio nascosto: ogni `ShowWindow(SW_HIDE)` di uno slot della
  griglia (misure **e** gruppo) deve essere seguito da `InvalidateFreed`, e lo
  stile va tenuto sulla **finestra**, non sulla classe (in classe la
  `CreateWindow` fallisce).
- Mai `BS_AUTORADIOBUTTON` su questa finestra: la classe radio cammina i
  fratelli `WS_GROUP` con `GetNextDlgTabItem` e, mischiando controlli del
  pannello e delle strisce in un solo z-order, non trova la fine e si mangia la
  CPU del thread UI. L'esclusiva del selettore di pista la fa
  `RefreshTimingControls`, con `BS_AUTOCHECKBOX | BS_PUSHLIKE`.
- `stopAt` e `fadingOut` sono **richieste di arresto**, non arresti: li scrive
  la UI, li consuma il callback quando l'orologio li raggiunge, e
  `ChannelPlay`/`AZZERA`/`ResetMixer`/`ImportProject` li azzerano (`:2248`,
  `:2799`) perche una pista che riparte o si svuota non deve portare l'attesa
  del giro precedente.
- `Reverse` e `One-Shot` cambiano anche le regole attorno alla take: overdub
  non disponibile, e una one-shot che finisce va in PLAY invece che in OVERDUB
  (come sull'unita). Non sono "due modi di fermarsi".
- `Arresto`/`Partenza` sono **per pista**: il selettore `1`..`8` cambia solo
  *quale* pista il blocco sotto modifica, non un'impostazione globale; il
  selettore non viene salvato e riparte da 1.
- Il `Fade` e una sola durata condivisa (`Play:Fade Time`): `FADE IN` di
  `Partenza` e `FADE OUT` di `Arresto` usano lo stesso `FadeFrames()`.
- Le preferenze per pista vivono **due volte**: negli `std::atomic` del canale
  acceso e in `g_startPref`/`g_stopPref`/`g_reversePref`/`g_oneShotPref`/
  `g_allStartPref`/`g_measurePref`, che servono quando la striscia non esiste
  ancora (`CreateChannelControls` `:2791-2802`). Cancellare una delle due fa
  perdere le impostazioni alle piste riaggiunte.

## Caveat onesti

- Il percorso audio reale (driver ASIO vero) non e provabile su questa macchina:
  count-in, click, quantize, `TUTTI` e la rampa `FADE IN` sono verificati solo
  con l'harness senza driver. Nella prova GUI il driver risultava **non avviato**,
  quindi `TUTTI` era disabilitato e non e mai stato premuto con un take vero.
- **`Stop Mode`, `Reverse`, `One-Shot` e `Start Mode` sono verificati solo
  dall'harness senza driver**: nella prova GUI il driver risultava **non
  avviato**, quindi `TUTTI` non e mai stato premuto con un take vero e nessuna
  delle quattro impostazioni e stata **ascoltata** con un ASIO reale.
- La dissolvenza di partenza e di arresto scala il **loop della pista**, non
  l'uscita master: due piste che partono o si fermano insieme in `FADE` non
  scendono insieme come sulla macchina vera, dove `Fade Time` agisce
  sull'insieme.
- Il display e testo normale su tre righe (groove + stato piste + parametri
  accesi), non le pagine `Sys:Display` dell'unita: `LEVEL`/`REVERSE`/`1SHOT`/
  `MULTI` come pagine selezionabili e il numero di memoria non ci sono.
- **Il numero di piste non viene salvato**: ogni istanza riparte da una
  striscia (una sola `AddMixerChannel()` in `WinMain`), quindi dopo un riavvio
  le impostazioni della pista 2 esistono nell'ini ma non si vedono finche la
  striscia non viene riaggiunta. E il motivo per cui `tests/tempo-ui.ps1`
  ripreme `Aggiungi canale` dopo il riavvio.
- Il conteggio parte dalla battuta della prima partenza di gruppo dopo lo stop,
  non e una posizione assoluta del nastro.
- Il `Measure` per canale e le impostazioni di gruppo/parametri stanno nel
  pannello `Tempo sessione`, non sulla striscia: la striscia resta di nove
  pulsanti.
- Il pannello ha un costo fisso: 354 px e otto slot creati una volta (quattro
  per riga), quindi la finestra e 424x951 con 3 piste e circa 1360 px
  con 8: su uno schermo da 1080 `Aggiungi canale` finisce sotto il bordo. Se da
  fastidio, la via e un pannello che cresce con i canali e sposta il mixer.
- La cronologia undo/redo non entra in `project.json`: dopo import/export i loop
  restano ma il contatore riparte da 1.
- Con GCC manca la protezione SEH attorno a `ASIOExit`/`removeCurrentDriver`.
- Digitare il BPM a mano nella combo non e stato provato con una tastiera vera
  (l'automazione cross-process non arriva al campo edit).

## Prossimi passi suggeriti (ordine RC-505)

1. **Provare con un ASIO reale** quello che l'harness non puo dire: count-in,
   click, `TUTTI`, `FADE IN`/`FADE OUT`, `FINE LOOP`, reverse e one-shot
   ascoltati, e il BPM digitato a mano nella combo.
2. **Salvare il numero di piste** (e la memoria corrente): senza, un riavvio
   perde le strisce e nasconde le impostazioni gia nell'ini.
3. Per canale: `Pan` e `Play Level` in dB (oggi e una posizione 0..100), poi
   `Play Mode` MULTI/SINGLE e `Loop Sync`.
4. `Sys:Display` a pagine (`MEMORY NUMBER` / `LEVEL` / `REVERSE` / `1SHOT` /
   `MULTI`) se serve fedelta, anche se il testo normale e piu leggibile.
5. Metronomo con livello e uscita dedicati, poi sincronia MIDI.
6. Effetti `INPUT`/`TRACK` (FX A-C, MULTI/SINGLE), poi rhythm e MIDI.
7. Oltre i 5 canali: verificare che 8 piste con griglia reggano la CPU reale.
