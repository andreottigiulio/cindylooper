# Handoff — CindyLooper 0.3.1

Stato al 2026-12-04. Progetto: host ASIO minimale con mixer di loop multicanale
(Win32, C++17, un solo `src/main.cpp`), che ricalca le regole dell'RC-505 e le
estende oltre i 5 canali. Contratto: identificatori/commenti in inglese, UI in
italiano.

## Fatto in questo giro (0.3.1)

Base 0.3.0 già rilasciata (tag `v0.3.0`): griglia di sessione, `MUTE`, `PLAY`
che riparte dal primo campione, un take alla volta, `FINE: PLAY`/`FINE: DUB`,
undo/redo a 1 livello, refresh indicatori da GUI.

1. **UNDO / REDO multilivello per canale**: via lo slot singolo (`undoData`,
   `undoValid`, `redoValid`, `lastTakeDub`), ora `MixerChannel::undoStack` e
   `redoStack` sono `std::vector<TakeState>` (solo thread UI).
   - `TakeState{buf,len,rate,version}`: `buf` contiene **solo `len` frame**, non
     l'intero buffer; il buffer live non cambia mai puntatore né capacità
     (`maxFrames` resta quello allocato al primo `REC`), quindi un callback in
     `PLAY` non può finire fuori limite.
   - `BeginTakeHistory(ch)` (chiamata da `ChannelRec` e `ChannelOverdub` prima
     che il take modifichi il loop): svuota `redoStack`, copia il loop live in
     uno snapshot, lo spinge su `undoStack` e incrementa `takeVersion`. Con
     `len == 0` spinge uno stato vuoto (`buf = nullptr`): l'undo del primo take
     cancella il loop.
   - `StepHistory(ch, from, to)` è lo stesso passo per undo e redo: copia lo
     snapshot in cima a `from` dentro il buffer live e posteggia in `to` lo
     stato che il live sostituiva.
   - `ChannelUndo`/`ChannelRedo`: bloccati durante `REC`/`OVERDUB`, stack vuoto =
     niente; dopo il passo `recordPos = 0`, `playPos` limitato, `mode = len > 0
     ? PLAY : STOPPED`; l'undo chiama `ReleaseGridIfEmpty()`.
   - `TrimHistory` + `kMaxHistoryBytes` (64 MB per canale, `HistoryBytes` somma
     `undoStack` + `redoStack`): si buttano gli stati più vecchi, mai l'ultimo.
   - `ChannelClear` (`AZZERA`) libera entrambi gli stack e porta `takeVersion`
     a 0; `ResetMixer` e `WM_DESTROY` liberano gli stack insieme a `data`.
2. **Indicatore numerico**: `takeVersion` è il contatore dei take (primo take 1,
   primo overdub 2, ...). `UpdateChannelStrip` scrive `Take N` nella casella
   `takeLabel` (`IDC_CH_TAKE_BASE`, statico `SS_CENTER|WS_BORDER`), `UNDO n` sul
   pulsante undo (n = take corrente, quello che viene tolto) e `REDO n` (n =
   `redoStack.back().version`, il take che viene riapplicato); senza storia i
   testi restano `UNDO`/`REDO` e la casella è vuota. Righe striscia: `UNDO` 16
   w60, `REDO` 80 w60, `FINE:` 144 w118, casella 272 w100.
3. All'import di un progetto un loop caricato vale come take 1.
4. **ASIO4ALL quando il sistema non ha nessun driver ASIO**: senza driver il
   mixer non può partire, quindi l'app lo propone lei.
   - Superfici: `AVVIA` con `EnumDrivers()` vuoto apre un `MB_YESNO`
     ("Vuoi scaricare e installare ASIO4ALL?") invece del vecchio errore;
     in `Opzioni audio` compare il pulsante `Installa ASIO4ALL`
     (`IDC_BTN_ASIO4ALL = 2012`, riga di `Aggiornamento indicatori`,
     150,312, 130x24) mostrato solo quando `!g_drv.loaded && EnumDrivers().empty()`;
     il riquadro `IDC_ST_INFO` e lo stato della finestra principale spiegano
     cosa fare (`UpdateInfo`, `UpdateStatus`).
   - `StartAsio4AllInstall(parent)` = conferma + thread `Asio4AllThread`:
     `HttpFetch(kAsio4AllUrl, nullptr, &installer)` in `%TEMP%\cindylooper\`,
     `FileSha256` contro `kAsio4AllSha256` (digest bloccato dell'installer
     2.22; file diverso = `DeleteFileW`, mai eseguito), `CreateProcessW` della
     wizard del produttore (niente `/S`: non è documentata dall'autore, e così
     si vede cosa viene scritto e la UAC resta visibile), poi attesa a secondi
     1000 ms per un massimo di 30 minuti con uscita se la main window sparisce.
     Risultato su `kMsgAsio4AllDone` (`WM_APP + 134`, `wParam` 0 ok / 1 errore,
     `lParam` `std::wstring*`): il `MainProc` rilegge i driver
     (`SafeRefreshOptions` se le opzioni sono aperte) e dice se `ASIO4ALL v2`
     è comparso.
   - `g_asio4AllRunning` impedisce due job sovrapposti; `HasAsio4AllDriver()`
     confronta in modo lasco perché il nome registrato è text del driver
     ("ASIO4ALL v2").
   - **Licenza**: ASIO4ALL è gratuito per l'utente finale ma la ridistribuzione
     commerciale è limitata, quindi l'installer **non** entra nello zip della
     release; viene scaricato da `asio4all.org` solo dopo un sì esplicito.

Extra: bump `kAppVersion` 0.3.1; CMake project 0.3.1.

## Mappa del codice (`src/main.cpp`, un namespace anonimo)

- Costanti/ID: `kRowHeight`, `kMaxHistoryBytes`, `IDC_CH_END_BASE`/`UNDO`/
  `REDO`/`TAKE_BASE`, `IDC_CMB_REFRESH`.
- `MixerChannel`: atomics `data/maxFrames/length/recordPos/playPos/mode/gain/
  mute/recordRate/peakMilli/endMode/takeVersion` + `undoStack`/`redoStack`
  (thread UI) + HWND della striscia (`takeLabel` incluso).
- `OnBufferSwitch`: passata di registrazione (limite = griglia) e passata di
  riproduzione/overdub; nessuna allocazione, nessun lock.
- Griglia: `g_loopFrames`/`g_loopRate`, `ClaimLoopGrid`, `ReleaseGridIfEmpty`.
- Comandi: `ChannelRec/Play/Stop/Overdub/Clear/Mute/Undo/Redo/EndMode`,
  `EndOtherTakes`, storia: `FreeHistory`, `HistoryBytes`, `TrimHistory`,
  `BeginTakeHistory`, `StepHistory`.
- UI: `UpdateChannelStrip` (testi numerici), `CreateChannelControls` (9 pulsanti
  + casella take), `LayoutMainWindow`, meter (`g_meterVal`, `MeterProc`,
  `UpdateMeter`), opzioni (`OpenOptions`, `RefreshOptionsControls`,
  `ApplyOptionsFromDialog`).
- Timer: `WM_CREATE` -> `ApplyMeterRefresh(h)`; `WM_TIMER` aggiorna stato,
  strisce, info griglia e meter.
- ASIO4ALL: costanti `kAsio4AllUrl`/`kAsio4AllFile`/`kAsio4AllSha256`,
  `Asio4AllArg`, `Asio4AllThread`, `StartAsio4AllInstall`,
  `OfferAsio4AllInstall`, `HasAsio4AllDriver`, `kMsgAsio4AllDone` (nel blocco
  dopo `StartUpdateCheck`, riusa `HttpFetch`/`FileSha256`/`CreateProcessW`);
  `g_asio4AllRunning` è il guard.
- `ResetMixer`/`WM_DESTROY`: liberano `data` **e** entrambi gli stack.

## Test

Harness headless senza driver (`work/timing-test.cpp` include `../src/main.cpp`
con `#define WinMain ...`, costruisce `StreamParams` finti e guida
`OnBufferSwitch`). Copre: griglia dal primo loop, cap sui loop successivi,
chiusura anticipata, riproduzione completa, riavvio `PLAY`, mute, re-record,
rilascio griglia, cambio rate, esclusione dei take, fine loop in overdub,
undo/redo su take e overdub, sezione 15 = passeggiata multilivello (take 1/2/3,
undo fino al vuoto, redo fino in cima, redo fermo all'ultimo, nuovo take che
cancella il redo, 20 overdub con `TakeOf`/`UndoDepth` e ritracciata completa).
**72 controlli, tutti verdi.** Compilazione (dalla radice del repo):

```
work/tools/mingw64/bin/g++.exe -std=c++17 -O2 -w -D_CRT_SECURE_NO_WARNINGS \
  -DIEEE754_64FLOAT=1 -IASIOSDK/common -IASIOSDK/host -IASIOSDK/host/pc -Isrc \
  work/timing-test.cpp ASIOSDK/common/asio.cpp ASIOSDK/host/asiodrivers.cpp \
  ASIOSDK/host/pc/asiolist.cpp -o work/timing-test.exe -static -lole32 -luser32 \
  -lgdi32 -ladvapi32 -lcomctl32 -lshell32 -lmfplat -lmfreadwrite -lmfuuid \
  -lwininet -lwinmm
```

UI dei take: `work/take-ui.cpp` (stessa tecnica) crea la finestra vera, guida
`ChannelRec`/`ChannelOverdub`/`ChannelUndo`/`ChannelRedo`/`ChannelClear` e
stampa `Take N` / `UNDO n` / `REDO n` + dump BMP in `work/take-ui-*.png`
(`take=Take 4 undo='UNDO 4'`, dopo 2 undo `take=Take 2 undo='UNDO 2'
redo='REDO 3'`, dopo `AZZERA` tutto vuoto). Compilare come l'harness sostituendo
`work/timing-test.cpp` con `work/take-ui.cpp`.

UI: `powershell -File work/mixer-ui.ps1` (strisce) e `work/options-ui.ps1`
(dialogo opzioni con la combo refresh), screenshot in `work/*.png`.

`work/open-dump.ps1` avvia `bin/cindylooper.exe`, apre le opzioni con
`WM_COMMAND 1001` e stampa i testi dei controlli (`2001` driver, `2011` refresh,
`2012` `Installa ASIO4ALL`, `2006` riquadro info) più lo stato della finestra
principale. Su questa macchina, senza driver ASIO, dà: pulsante presente,
info "Nessun driver ASIO nel sistema...", stato "Fermo | Nessun driver ASIO |
Opzioni audio: installa ASIO4ALL". Utile per verificare i testi senza guardare
gli screenshot (il riquadro info non si ridisegna con `PrintWindow`).

## Semantica da non rompere

- La griglia è **solo un tetto**: niente viene mai tagliato; `FINE REC` anticipato
  è lecito; la riproduzione non deve mai tagliare (test esistenti).
- `maxFrames` non cambia mai dopo la prima allocazione: gli snapshot più corti
  del buffer sono sicuri **perché** il loop live non viene mai sostituito da un
  buffer più piccolo (`StepHistory` copia dentro `data`, non scambia puntatori).
- Ogni buffer `new[]` vive o in `data` o in uno stack, mai in entrambi:
  `BeginTakeHistory` alloca e copia, `StepHistory` libera lo snapshot usato dopo
  averlo copiato, `FreeHistory`/`ResetMixer`/`WM_DESTROY` chiudono il conto.
- Un take in corso non si annulla: `ChannelUndo`/`ChannelRedo` escono se
  `REC`/`OVERDUB`.
- `AZZERA` non è annullabile e azzera `takeVersion`.
- `recordRate` cambia con il rate: una griglia a rate diverso viene scartata al
  `REC`.

## Caveat onesti

- Il percorso audio reale (driver ASIO vero) non è provabile su questa macchina:
  verificato solo con harness e UI senza driver.
- Per ASIO4ALL sono verificati URL, firma, digest e pulsanti; la wizard **non**
  è mai stata eseguita qui (tocca il sistema) e quindi né l'installazione né
  l'audio con ASIO4ALL sono provati.
- `undo`/`redo` copiano dentro il buffer live mentre il canale suona: il blocco
  in corso può contenere un mix dei due stati (un click di pochi ms). Swappare
  i puntatori eviterebbe il problema ma imporrebbe snapshot grandi quanto il
  buffer (64 MB di RAM per canale a 192 kHz).
- La cronologia non è salvata in `project.json`: dopo import/export restano solo
  i loop, il contatore riparte da 1.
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
