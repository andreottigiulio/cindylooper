# Handoff — CindyLooper 0.3.3 (in corso)

Stato al 2026-12-04. Progetto: host ASIO minimale con mixer di loop multicanale
(Win32, C++17, un solo `src/main.cpp`), che ricalca le regole dell'RC-505 e le
estende oltre i 5 canali. Contratto: identificatori/commenti in inglese, UI in
italiano, stringhe letterali solo ASCII (le chiamate `*A` le interpreta in
CP1252, non UTF-8). Base rilasciata: `v0.3.2` (tempo/beat/misure RC-505, guida
al primo avvio); il lavoro qui sotto non è ancora rilasciato.

## Fatto in questo giro (0.3.3, in corso)

1. **Il tempo esce dalle Opzioni audio**: BPM+TAP, `Beat`, `Misure del loop`,
   `Quantize`, `Count-in REC`/`PLAY` e le `Misure per canale` stanno in un
   pannello `Tempo sessione` della finestra principale, tra i pulsanti in alto e
   il mixer (`CreateTimingPanel` `src/main.cpp:1513`, `RefreshTimingControls`
   `:1575`, `ApplyTimingFromMain` `:1787`). Motivo: sono dati del progetto, non
   del driver.
   - Costanti nuove: `kTimingTop` 150, `kTimingHeight` 216, `kTimingLeft` 18,
     `kTimingPitch` 96, `kTimingSlotWidth` 88 (`:142-146`); `kMasterTop` e
     `kChannelsTop` derivano da `kTimingHeight`, quindi la finestra è cresciuta
     di 50 px (424x787 con 3 canali).
   - Le scelte si applicano su `CBN_SELCHANGE`/`CBN_EDITCHANGE` senza OK
     (`MainProc` `:4520-4527`), e il pulsante `TAP` è gestito lì
     (`:4529-4544`); `g_timingUiSyncInProgress` protegge dai loop di
     ripopolamento.
   - La griglia `Misure per canale` è fissa a otto slot (4 per riga) creata una
     volta; `RefreshTimingControls` mostra/nasconde combo e numerino
     (`IDC_ST_MEASURE_BASE + i`) secondo `g_mixer.count`, e viene richiamata da
     `AddMixerChannel`, `ImportProject` e `WinMain`.
   - `ApplyOptionsFromDialog` (`:1875`) ora fa solo audio: driver, ingresso,
     uscita, frequenza, buffer, refresh. Il dialogo è passato da 406x677 a
     406x429 (`OpenOptions` `:1937`).
   - Guida al primo avvio: passo 4 aggiornato a parlare del pannello.
7. **Corretto lo slider di volume delle piste: il cursore non si disegnava**
   (segnalazione: "lo slider del volume dei canali è malforme, non appare, poi
   se ci clicco si"). `AddControl` (`src/main.cpp:1288`) accetta ora un
   `visible` opzionale; il trackbar di ogni striscia è creato **nascosto**,
   riceve `TBM_SETRANGE`/`TBM_SETPOS` e solo dopo viene mostrato
   (`CreateChannelControls` `src/main.cpp:2228-2237`). Il master non aveva il
   difetto perché nasce mentre la finestra è ancora occulta.
   - La finestra principale ha `WS_CLIPCHILDREN` nello stile della finestra
     (`src/main.cpp:4657`): senza, il padre ridipingeva sopra i figli.
     Lo stile **di classe** non è possibile (la `CreateWindow` falliva e
     l'app usciva con codice 1).
   - `WS_CLIPCHILDREN` però non cancella i pixel di un figlio nascosto: per gli
     slot griglia senza pista ci pensa `InvalidateFreed`
     (`src/main.cpp:1564`, chiamato da `RefreshTimingControls` `:1575`), che
     invalida il rettangolo liberato in coordinate del padre.

## Fatto in questo giro (0.3.2)

1. **Modello del tempo come sull'RC-505** (`src/main.cpp:453-470`): `g_tempo`
   40.0–250.0 BPM (default 120.0, un decimale), `g_beatNum`/`g_beatDen` con le
   firme `kBeats[]` 2/4…7/4 e 5/8…15/8 (`src/main.cpp:118-124`), e la griglia di
   sessione espressa in **misure** (`g_gridMeasures`) invece che in campioni.
   - `MeasureFrames(rate, tempo, num, den) = (60/tempo) * num * (4/den) * rate`
     (`src/main.cpp:490`), `SessionMeasureFrames` (`:496`) e
     `RecomputeSessionGrid()` (`:513`) sono l'unica fonte dei `g_loopFrames`
     che vede il thread audio.
   - Il `Beat` è bloccato quando esiste un loop: `ApplyTimingFromMain`
     controlla le lunghezze dei canali e risponde con il messaggio
     "Il Beat non si puo cambiare dopo aver registrato un loop."
     (`src/main.cpp:1806-1822`), come sulla macchina vera.
2. **`Misure del loop`: preferenza vs griglia** (`src/main.cpp:459-461`). Nuovo
   `g_loopLenPref` = cosa l'utente ha scelto (0 = AUTO, N = fisso);
   `g_gridMeasures` = la griglia viva, che può essere stata catturata da un take.
   - `ClearSessionGrid()` (`:528`) **ripristina il fisso** invece di azzerare:
     una lunghezza fissa è un'impostazione, non una griglia catturata.
   - `ClaimLoopGrid()` (`:539`) cattura in AUTO arrotondando per eccesso a un
     numero intero di misure (max `kMaxGridMeasures` = 32).
   - `RestoreSavedSettings()` ri-àncora il griglia fissa **dopo** che il rate del
     driver è reale (`g_loopRate` + `RecomputeSessionGrid`), perché il timing è
     stato caricato prima che il driver esistesse.
3. **`Measure` per canale**: `MixerChannel::measure` (`src/main.cpp:325-327`) con
   `kMeasureAuto` (-2) / `kMeasureFree` (-1) / 1…32, più `g_measurePref[]`
   (`:486`) che conserva il valore anche degli slot senza striscia.
   `TakeFrameLimit()` (`:2509`) è il tetto del take: `FREE` = solo il cap di
   30 s, numero = quel numero di misure, `AUTO` = la griglia di sessione.
4. **Quantize** (`g_quantize`, 0 = `REC END`, 1 = `MISURA`, 2 = `BATTUTA`):
   `QuantizeTakeEnd()` (`:2485`) sposta la chiusura del take al confine scelto e
   salta i canali in `FREE`. Non taglia mai audio: sposta solo il punto in cui
   il take viene dichiarato finito.
5. **Count-in e metronomo interno**: `g_countInRec` / `g_countInPlay` (OFF o una
   misura), `g_countInUntil` e `ClickState g_click` (`:471-481`). Il click è
   generato nel callback (`:1095-1130`): tono 1 kHz con envelope, accento sul
   primo beat della misura. Gli avvii in ritardo stanno su `pendingMode` /
   `pendingAt` (`:334-335`) letti sull'orologio audio `g_streamFrames`;
   `CancelPendingStart()` (`:2448`) li scarta, e un count-in già in corso viene
   saltato se qualcosa sta già suonando (`:997-1000`).
6. **UI** (poi spostata nel pannello `Tempo sessione`, vedi 0.3.3):
   `Opzioni audio` riorganizzata a due colonne con `Tempo` (combo
   editabile, si può digitare), `TAP` (`TapTempo()` su 8 pressoni, `:1609`),
   `Beat`, `Misure del loop`, `Quantize`, `Count-in REC`/`PLAY` e una combo
   `Measure` per canale (`IDC_CMB_MEASURE_BASE + i`, creata in
   `CreateTimingPanel` `:1513`). Helper nuovi:
   `FillTempoCombo`/`FillBeatCombo`/`FillMeasureChoices`/`FillLoopLengthCombo`/
   `FillQuantizeCombo`/`FillCountInCombo` (`:1424-1512`) e `ComboEditText()`
   (`:1762`) — `GetWindowText` sulla combo legge la lista, non quello che è
   stato digitato, quindi il tempo si legge dal figlio edit (id 1001, `CMC_EDIT`).
7. **Persistenza**: `SaveTimingSettings()` / `LoadTimingSettings()`
   (`src/main.cpp:734-812`) su sezione `[Timing]`: `Bpm`, `BeatNumerator`,
   `BeatDenominator`, `LoopMeasures`, `Quantize`, `CountInRec`, `CountInPlay`,
   `ChannelNMeasures`. `project.json` ha il blocco `timing` (export `:3091-3100`,
   import `:3540-3570`, tutto opzionale: un progetto vecchio usa i default) e il
   campo `measures` per canale.
8. **Guida al primo avvio** (`src/main.cpp:158-191`, `:4279-4390`): finestra
   `CindyLooperSplash` dipinta con `DrawText` (niente `.rc`), 5 passi in
   italiano + nota versione, pulsante `Ho capito` che nasconde (non distrugge),
   `?` (`IDC_BTN_HELP = 1008`) sulla finestra principale che la riapre, e
   `ShowSplash()` prima di `OpenOptions()` quando non esiste `cindylooper.ini`.
9. **Corretto l'arresto anomalo all'apertura di `Opzioni audio`** (0xC000041D):
   `ASIOExit()` scarica il driver attraverso il globale SDK `asioDrivers`, che
   l'host non pubblicava mai -> `this` nullo. Ora `EnsureAsioDrivers()`
   (`src/main.cpp:586`) imposta anche `asioDrivers`, e `WinMain` lo azzera
   alla chiusura. **Difetto presente anche in 0.3.1** (riprodotto su `HEAD`).

Extra: bump `kAppVersion` 0.3.2 (`:3782`) e CMake project 0.3.2; script e
materiali di verifica spostati da `work/` (ignorato) a `tests/` tracciato.

## Mappa del codice (`src/main.cpp`, un namespace anonimo)

- Costanti/ID: `kSplash*` + `kSplashSteps[]` + `kSplashNoteBody` (`:158-191`),
  `kBeats`/`kTempoMin`/`kTempoMax`/`kMeasureAuto`/`kMeasureFree`/
  `kMaxGridMeasures` (`:117-128`), `IDC_BTN_HELP`/`IDC_BTN_SPLASH_OK` (`:72-73`),
  `IDC_CMB_TEMPO`/`IDC_BTN_TAP`/`IDC_CMB_BEAT`/`IDC_CMB_LOOPLEN`/
  `IDC_CMB_QUANTIZE`/`IDC_CMB_CIN_REC`/`IDC_CMB_CIN_PLAY`/
  `IDC_CMB_MEASURE_BASE` (`:86-94`).
- Stato tempo: `g_tempo`, `g_beatNum`, `g_beatDen`, `g_gridMeasures`,
  `g_loopFrames`, `g_loopRate`, `g_loopLenPref`, `g_quantize`, `g_countInRec`,
  `g_countInPlay`, `g_streamFrames`, `g_countInUntil`, `g_click`,
  `g_measurePref[]` (`:453-486`).
- Griglia: `MeasureFrames`, `SessionMeasureFrames`, `RecomputeSessionGrid`
  (`:513`), `ClearSessionGrid` (`:528`), `ClaimLoopGrid`, `ReleaseGridIfEmpty`.
- Pannello tempo (finestra principale): `CreateTimingPanel` (`:1513`),
  `InvalidateFreed` (`:1564`), `RefreshTimingControls` (`:1575`),
  `ApplyTimingFromMain` (`:1787`), `TapTempo` (`:1609`), gestito in `MainProc`
  `WM_COMMAND` (`:4520-4544`); `CreateTimingPanel(h)` è chiamato in
  `WM_CREATE` (`:4468`).
- Mixer: `AddControl` (`:1288`, con `visible` opzionale),
  `CreateChannelControls` (`:2214`, il trackbar nasce nascosto `:2228-2237`),
  `AddMixerChannel` (`:2281`); stile della finestra con `WS_CLIPCHILDREN`
  (`:4657`).
- `OnBufferSwitch` (`:973`): orologio `g_streamFrames`, avvii posteggiati
  (`:997-1000`), passata di registrazione con tetto = griglia, riproduzione /
  overdub, click del count-in (`:1095-1130`).
- Canale: `StartChannelMode` (`:2458`), `CancelPendingStart`, `QuantizeTakeEnd`,
  `TakeFrameLimit`, `EndOtherTakes`, `ChannelRec/Play/Stop/Overdub/Clear/Mute/
  Undo/Redo/EndMode`.
- Opzioni: `OpenOptions` (`:1950`), `RefreshOptionsControls`, `Fill*Combo`,
  `ComboEditText`, `SelectedComboData`, `ApplyOptionsFromDialog` (`:1888`),
  `SaveTimingSettings`, `LoadTimingSettings`, `ApplySavedSettingsToDriver`.
- Splash: `PaintSplash`, `SplashProc`, `ShowSplash` (`:4279-4390`), classe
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
- **Prova del timing dalla UI**: `powershell -File tests/tempo-ui.ps1` — 35
  controlli verdi sull'ultima build. Verifica che i sette controlli del pannello
  stiano sulla finestra principale e **non** più nel dialogo, che la griglia
  mostri solo gli slot dei canali esistenti (slot 4 nascosto con 3 piste), che
  una selezione applichi subito (`115.5 BPM 3/4 | 2 misure 3.12 s`, chiavi
  `[Timing]` aggiornate), che `TAP` con 5 colpi da 500 ms dia ~120 BPM, che il
  dialogo aperto con `Chiudi` non tocchi l'audio e che dopo il riavvio pannello
  e driver ASIO4ALL siano ricaricati dall'ini. Salva
  `tests/out/timing-panel.png` e `tests/out/options-audio-only.png` e
  **ripristina `cindylooper.ini` alla fine**.
  Nota: da un processo esterno **non** si può scrivere nel campo edit di una
  combo — `SetWindowTextW`/`GetWindowTextW` cross-process non arrivano
  all'app; si seleziona dalla lista e si notifica `CBN_SELCHANGE` con
  `WM_COMMAND`. Digitare davvero il BPM con la tastiera resta da confermare a
  mano.
- **Cattura dallo schermo** (l'unica che vede i pixel veri): `powershell -File
  tests/window-shot.ps1 -Channels 2` preme `Aggiungi canale` due volte a finestra
  gia visibile - esattamente il percorso che nascondeva il cursore - e salva
  `tests/out/main-screen.png` e `tests/out/sliders-zoom.png` (colonna mixer, 3x).
  `PrintWindow` qui non serve: ridipingendo i figli copre i difetti di pittura
  del padre, quindi si BitBlt la regione dello schermo. Ultima prova: master +
  Ch 1..3 con il cursore disegnato, `window sotto (60,60)` = handle della
  finestra, slot griglia 1..3 visibili e 4..8 no.
- **Screenshot**: `tests/options-ui.ps1` -> `tests/out/options-ui.png`
  (dialogo audio a due colonne, 406x429), `tests/splash-shot.ps1` ->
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
- Il pannello `Tempo sessione` non ha OK: ogni scelta va a `ApplyTimingFromMain`
  appena arriva la notifica, e `RefreshTimingControls` deve restare coperta da
  `g_timingUiSyncInProgress`, altrimenti il ripopolamento si ri-applica da solo.
- Il trackbar di una pista si crea **nascosto**, si da range e posizione, e solo
  poi si mostra: creato visibile su una finestra gia mostrata resta disegnato
  senza cursore finche non ci si clicca sopra.
- `WS_CLIPCHILDREN` protegge i figli dalla pittura del padre, ma non cancella i
  pixel di un figlio nascosto: ogni `ShowWindow(SW_HIDE)` di uno slot griglia
  deve essere seguito da `InvalidateFreed`, e lo stile va tenuto sulla
  **finestra**, non sulla classe (in classe la `CreateWindow` fallisce).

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
- Il `Measure` per canale sta nel pannello `Tempo sessione`, non sulla
  striscia: la striscia resta di nove pulsanti e la griglia è condivisa.
- Il pannello ha un costo fisso: 216 px di gruppo e otto slot creati una volta
  (quattro per riga), quindi con 1-4 piste la seconda riga resta vuota e la
  finestra e 50 px piu alta di prima (424x787 con 3 canali, ~1247 px con 8: su un
  schermo da 1080 `Aggiungi canale` finisce sotto il bordo). Se da fastidio, la
  via e un pannello che cresce con i canali e sposta il mixer.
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
