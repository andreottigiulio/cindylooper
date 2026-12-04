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
   il mixer (`CreateTimingPanel` `src/main.cpp:1613`, `RefreshTimingControls`
   `:1695`, `ApplyTimingFromMain` `:1930`). Motivo: sono dati del progetto, non
   del driver.
   - Costanti nuove: `kTimingTop` 150, `kTimingHeight` 302, `kTimingLeft` 18,
     `kTimingPitch` 96, `kTimingSlotWidth` 88, `kGroupPitch` 48,
     `kGroupWidth` 44 (`:156-164`); `kMasterTop` e `kChannelsTop` derivano da
     `kTimingHeight`, quindi la finestra è cresciuta (424x899 con 4 piste).
   - Le scelte si applicano su `CBN_SELCHANGE`/`CBN_EDITCHANGE` senza OK
     (`MainProc` `:4892-4900`), i due controlli di gruppo sul `BN_CLICKED`
     (`:4902-4907`) e il pulsante `TAP` subito dopo;
     `g_timingUiSyncInProgress` protegge dai loop di ripopolamento.
   - La griglia `Misure per canale` è fissa a otto slot (4 per riga) creata una
     volta; `RefreshTimingControls` mostra/nasconde combo e numerino
     (`IDC_ST_MEASURE_BASE + i`) secondo `g_mixer.count`, e viene richiamata da
     `AddMixerChannel`, `ImportProject` e `WinMain`.
   - `ApplyOptionsFromDialog` (`:2066`) ora fa solo audio: driver, ingresso,
     uscita, frequenza, buffer, refresh. Il dialogo è passato da 406x677 a
     406x429 (`OpenOptions` `:2128`).
   - Guida al primo avvio: passo 4 aggiornato a parlare del pannello.
7. **Corretto lo slider di volume delle piste: il cursore non si disegnava**
   (segnalazione: "lo slider del volume dei canali è malforme, non appare, poi
   se ci clicco si"). `AddControl` (`src/main.cpp:1374`) accetta ora un
   `visible` opzionale; il trackbar di ogni striscia è creato **nascosto**,
   riceve `TBM_SETRANGE`/`TBM_SETPOS` e solo dopo viene mostrato
   (`CreateChannelControls` `src/main.cpp:2486`). Il master non aveva il
   difetto perché nasce mentre la finestra è ancora occulta.
   - La finestra principale ha `WS_CLIPCHILDREN` nello stile della finestra
     (`src/main.cpp:5038`): senza, il padre ridipingeva sopra i figli.
     Lo stile **di classe** non è possibile (la `CreateWindow` falliva e
     l'app usciva con codice 1).
   - `WS_CLIPCHILDREN` però non cancella i pixel di un figlio nascosto: per gli
     slot griglia senza pista ci pensa `InvalidateFreed`
     (`src/main.cpp:1684`, chiamato da `RefreshTimingControls` `:1695`), che
     invalida il rettangolo liberato in coordinate del padre.
8. **Avvio di gruppo come sull'RC-505** (`ALL START/STOP` + `Track:StartMode` +
   `Play:All Start` + `Play:Fade Time`):
   - `TUTTI AVVIA/STOP` (`IDC_BTN_ALL = 1009`, creato in `WM_CREATE`
     `src/main.cpp:4833`, gestito `:4935`) chiama `AllStartStop()` (`:2957`):
     se qualcosa suona o è posteggiato, ferma **tutte** le piste con
     `ChannelStop`; se sono tutte ferme avvia solo quelle con `allStart`.
     Ogni pista si posteggia sullo stesso confine di `Quantize`
     (`QuantizedStart` `:2717`), quindi parte insieme. Il pulsante è
     abilitato solo con lo streaming aperto (`UpdateToggleText` `:1849`).
   - Griglia `Avvio di gruppo`: otto `BS_AUTOCHECKBOX` (`IDC_CHK_ALL_BASE + i`)
     = `Play:All Start` della pista; sotto, otto `BS_PUSHLIKE`
     (`IDC_BTN_START_BASE + i`) con didascalia `N:IMM` / `N:FADE` =
     `Track:StartMode` (`CreateTimingPanel` `:1663-1679`, sincronizzate in
     `RefreshTimingControls` `:1730-1745`, applicate in `ApplyTimingFromMain`
     `:2031-2053`).
   - `Fade` (`IDC_CMB_FADE`, combo `FillFadeTimeCombo` `:1588`) = `Play:Fade
     Time`: 1/2/4/8 misure, `g_fadeMeasures` (`:520`).
   - La dissolvenza non usa atomiche per campione: `MixerChannel::playFade` /
     `fadeStep` (`:352-353`) sono un livello fisso 16.16 (`kUnity = 1<<24`,
     `:142`) che `StartChannelMode` (`:2765`) arma a 0 con passo
     `kUnity / frames + 1` (`:2796`) e che `OnBufferSwitch` (`:1147-1164`)
     scala e porta a unity, spegnendo il passo quando arriva.
9. **Display di battuta/misura e tempo rimanente** (`Sys:Display` = `REMAIN`):
   - `IDC_ST_POSITION = 1010` (`WM_CREATE` `src/main.cpp:4843`) è una riga
     statica sotto `Mixer`, aggiornata da `UpdatePosition()` (`:2314`) a ogni
     `WM_TIMER` (`:4872`).
   - Tre stati onesti: senza streaming `Misura -- | il conteggio parte con lo
     streaming`; a riposo `A riposo | una nuova ripresa dura X s` (il minimo dei
     `TakeFrameLimit` delle piste ferme); in marcia `Misura B di M battuta P |
     finisce tra X s`, con `g_posOrigin` (`:523`) che àncora il conteggio alla
     battuta del gruppo e va a 0 quando lo streaming si ferma.
   - `TimeLeftSeconds()` (`:2286`) è l'unica fonte dei secondi rimanenti:
     REC = `recLimitFrames - recPos`, PLAY/OVERDUB = `length - playPos`,
     posteggiato = `pendingAt - clock`, pista ferma = negativo.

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
  `IDC_CHK_ALL_BASE = 2060` / `IDC_BTN_START_BASE = 2080` /
  `IDC_CMB_FADE = 2100` (`:97-99`).
- Costanti: `kBeats`/`kTempoMin`/`kTempoMax`/`kMeasureAuto`/`kMeasureFree`/
  `kMaxGridMeasures` (`:124-134`), `kStartImmediate`/`kStartFadeIn`/
  `kFadeMeasures`/`kUnity` (`:137-142`), layout `kTimingTop`/`kTimingHeight`/
  `kGroupPitch`/`kGroupWidth`/`kMasterTop` (`:156-164`), guida `kSplash*` +
  `kSplashSteps[]` + `kSplashNoteBody` (`:183-215`), `kAppVersion` (`:4145`).
- Stato tempo: `g_tempo`, `g_beatNum`, `g_beatDen`, `g_gridMeasures`,
  `g_loopFrames`, `g_loopRate`, `g_loopLenPref`, `g_quantize`, `g_countInRec`,
  `g_countInPlay`, `g_streamFrames`, `g_countInUntil`, `g_click`,
  `g_measurePref[]` (`:479-512`) + `g_startPref[]`/`g_allStartPref[]`
  (`:516-517`), `g_fadeMeasures` (`:520`), `g_posOrigin` (`:523`).
- Canale: `struct MixerChannel` (`:327`) con `measure` (`:343`),
  `startMode`/`allStart` (`:347-348`), la rampa `playFade`/`fadeStep`
  (`:352-353`), `pendingMode`/`pendingAt` (`:360-361`).
- Griglia: `MeasureFrames` (`:527`), `SessionMeasureFrames` (`:533`),
  `RecomputeSessionGrid` (`:550`), `ClearSessionGrid` (`:565`), `ClaimLoopGrid`
  (`:576`), `ReleaseGridIfEmpty` (`:2688`).
- Pannello tempo: `Fill*Combo` (`:1510-1598`, `FillFadeTimeCombo` `:1588`),
  `CreateTimingPanel` (`:1613`, righe gruppo `:1663-1679`), `InvalidateFreed`
  (`:1684`), `RefreshTimingControls` (`:1695`, coppia gruppo `:1730-1745`),
  `ApplyTimingFromMain` (`:1930`; fade `:2022-2029`, coppia `:2031-2053`),
  `TapTempo` (`:1751`). Notifiche in `MainProc`: combo `:4892-4900`,
  `BN_CLICKED` dei controlli di gruppo `:4902-4907`, `TUTTI` `:4935`.
  In `WM_CREATE`: pulsante `TUTTI` `:4833`, pannello `:4835`, riga posizione
  `:4843`; il `WM_TIMER` chiama `UpdatePosition()` (`:4872`).
- Posizione: `TimeLeftSeconds` (`:2286`) e `UpdatePosition` (`:2314`).
- Mixer/pittura: `AddControl` (`:1374`, con `visible` opzionale),
  `CreateChannelControls` (`:2486`, il trackbar nasce nascosto),
  `AddMixerChannel` (`:2558`); `WS_CLIPCHILDREN` sullo stile della finestra
  (`:5038`).
- Audio: `OnBufferSwitch` (`:1047`) con orologio `g_streamFrames`, avvii
  posteggiati (`:1071`), rampa `playFade` (`:1147-1164`), click del count-in
  (`:1181-1215`).
- Azioni canale: `EndOtherTakes` (`:2571`), `QuantizedStart` (`:2717`),
  `CancelPendingStart` (`:2743`), `FadeFrames` (`:2753`), `StartChannelMode`
  (`:2765`), `QuantizeTakeEnd` (`:2811`), `TakeFrameLimit` (`:2835`),
  `ChannelPlay` (`:2915`), `ChannelStop` (`:2928`), `AllStartStop` (`:2957`).
- Persistenza/progetto: `SaveTimingSettings` (`:771`, chiavi di gruppo
  `:799-816`), `LoadTimingSettings` (`:819`, `:866-885`), `ExportProject`
  (`:3296`; blocco timing `:3427-3444`, campi per canale `:3559`),
  `ImportProject` (`:3887-3935`, canali `:3950`).
- Opzioni/Splash/ASIO: `ApplyOptionsFromDialog` (`:2066`), `OpenOptions`
  (`:2128`), `PaintSplash` (`:4642`), `SplashProc` (`:4690`), `ShowSplash`
  (`:4726`), `EnsureAsioDrivers` (`:623`) che pubblica `asioDrivers`.

## Test

- **Harness headless**: `tests/timing-test.cpp` (include `../src/main.cpp` con
  `#define WinMain ...`, driver finto, guida `OnBufferSwitch`). Eseguirlo con
  `powershell -File tests/run-timing-test.ps1` (compila con il g++ portatile in
  `work/tools`, poi lancia). **156 controlli, tutti verdi**
  (`TUTTI I TEST PASSATI`) sull'ultima build. Copre: griglia dal primo take, cap
  sui successivi, `FINE REC` anticipato, `FREE`, misure per canale, quantize su
  misura/battuta, count-in REC e PLAY, TAP/tempo, cambio rate, undo/redo
  multilivello, "una lunghezza fissa e un'impostazione, non una griglia", e le
  sezioni nuove 27-31: `TUTTI` rispetta `All Start` e il confine di battuta
  (`la pista non anticipa la battuta`, `il conteggio parte dalla battuta del
  gruppo`, `la seconda pressione ferma tutto`), `TUTTI` ferma una ripresa in
  corso lasciando il take gia preso allungato alla battuta, la rampa `FADE IN`
  (primo frame `<0.01`, meta misura `0.20..0.30`, fine `~0.5`, `fadeStep` spento
  a unity), `IMM` a pieno subito, e i secondi rimanenti (take di 2 misure: 3.0 s
  dopo 4800 frame, 2.5 s dopo 7200; pista ferma = negativo).
- **Prova "le opzioni non fanno piu cadere l'app"**: `powershell -File
  tests/options-alive-probe.ps1` -> `alive after start / title / alive after
  options`, ultimo giro `title: CindyLooper 0.3.3`.
- **Prova del timing dalla UI**: `powershell -File tests/tempo-ui.ps1` — **58
  controlli verdi** (`==> tempo panel: tutto ok`). Verifica che i sette controlli
  del pannello stiano sulla finestra principale e **non** piu nel dialogo, che la
  griglia mostri solo gli slot dei canali esistenti (slot 4 nascosto con 3
  piste), che una selezione applichi subito (`114.7 BPM 3/4 | 2 misure 3.14 s`),
  che `TAP` con 5 colpi da 500 ms dia ~120 BPM, che `Chiudi` non tocchi l'audio
  e che dopo il riavvio pannello e driver ASIO4ALL siano ricaricati dall'ini.
  Nuovo: pulsante `TUTTI` presente e **disabilitato senza streaming**, coerenza
  tra il suo stato e la riga posizione (`attivo=False` con `Misura -- | il
  conteggio parte con lo streaming`), gli otto slot della griglia gruppo (1..3
  visibili, 4..8 no), `1:IMM` -> `1:FADE` con `BM_CLICK`, ch2 esclusa da `TUTTI`,
  `Fade` = "2 misure", le chiavi `Channel1StartMode=1`, `Channel2AllStart=0`,
  `FadeMeasures=2` e il loro ripristino dopo il riavvio. Salva
  `tests/out/timing-panel.png` e `tests/out/tempo-ui.log` e **ripristina
  `cindylooper.ini` alla fine**.
  Nota: da un processo esterno **non** si puo scrivere nel campo edit di una
  combo; si seleziona dalla lista e si notifica `CBN_SELCHANGE` con
  `WM_COMMAND`, mentre per i pulsanti funziona `BM_CLICK`.
- **Cattura dallo schermo** (l'unica che vede i pixel veri): `powershell -File
  tests/window-shot.ps1 -Channels 3` preme `Aggiungi canale` tre volte a finestra
  gia visibile e salva `tests/out/main-screen.png` e
  `tests/out/sliders-zoom.png`. Lo zoom non usa piu una coordinata fissa:
  `Shot::TopOf(parent, IDC_MASTER_SLIDER)` calcola da dove comincia la riga
  master, quindi il ritaglio segue il layout. Ultima prova: finestra 424x899 con
  4 piste, cursori disegnati, `Avvio di gruppo` e `Partenza del canale` visibili
  sopra `Mixer`, riga posizione sotto. Lo script cambia il numero di piste
  nell'ini: rimettere a posto `tests/out/cindylooper.ini.bak` dopo.
- **Screenshot guida**: `tests/splash-shot.ps1` -> `tests/out/splash.png`
  (nasconde l'ini per simulare il primo avvio, verifica `Ho capito` e `?`, e
  **rimette a posto l'ini**); output in `tests/out/` (ignorato da git).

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

## Caveat onesti

- Il percorso audio reale (driver ASIO vero) non e provabile su questa macchina:
  count-in, click, quantize, `TUTTI` e la rampa `FADE IN` sono verificati solo
  con l'harness senza driver. Nella prova GUI il driver risultava **non avviato**,
  quindi `TUTTI` era disabilitato e non e mai stato premuto con un take vero.
- **`Stop Mode` non esiste**: `TUTTI STOP`, `STOP` e la fine di un take fermano
  subito, come il default di fabbrica dell'RC-505. Mancano `FADE OUT` e
  `LOOP END`.
- La dissolvenza di partenza scala il **loop della pista**, non l'uscita master:
  due piste che partono insieme in `FADE` non scendono insieme come sulla
  macchina vera, dove `Fade Time` agisce sull'insieme.
- Il display e una sola riga fissa (misura/battuta + tempo rimanente, come
  `Sys:Display = REMAIN`): le altre pagine `LEVEL`/`REVERSE`/`1SHOT`/`MULTI` e
  il numero di memoria non ci sono.
- Il conteggio parte dalla battuta della prima partenza di gruppo dopo lo stop,
  non e una posizione assoluta del nastro.
- Il `Measure` per canale e le due impostazioni di gruppo stanno nel pannello
  `Tempo sessione`, non sulla striscia: la striscia resta di nove pulsanti.
- Il pannello ha un costo fisso: 302 px di gruppo e otto slot creati una volta
  (quattro per riga), quindi la finestra e 424x899 con 4 piste e circa 1360 px
  con 8: su uno schermo da 1080 `Aggiungi canale` finisce sotto il bordo. Se da
  fastidio, la via e un pannello che cresce con i canali e sposta il mixer.
- La cronologia undo/redo non entra in `project.json`: dopo import/export i loop
  restano ma il contatore riparte da 1.
- Con GCC manca la protezione SEH attorno a `ASIOExit`/`removeCurrentDriver`.
- Digitare il BPM a mano nella combo non e stato provato con una tastiera vera
  (l'automazione cross-process non arriva al campo edit).

## Prossimi passi suggeriti (ordine RC-505)

1. `Stop Mode` per pista (`IMMEDIATE` / `FADE OUT` / `LOOP END`) e `Fade Time`
   applicato anche all'arresto di gruppo.
2. Per canale: `OneShot`, `Reverse`, `Pan`, `PlayLevel` in dB, e l'azione di
   fine loop visibile sulla striscia.
3. `Sys:Display` completo: `MEMORY NUMBER` / `LEVEL` / `REVERSE` / `1SHOT` /
   `MULTI` come pagine selezionabili.
4. Metronomo con livello e uscita dedicati, poi sincronia MIDI.
5. Effetti `INPUT`/`TRACK` (FX A-C, MULTI/SINGLE), poi rhythm e MIDI.
6. Oltre i 5 canali: verificare che 8 piste con griglia reggano la CPU reale.
