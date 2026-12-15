# Handoff — CindyLooper 0.4.2 (rilasciato)

Stato al 2026-12-15. Progetto: host ASIO minimale con mixer di loop multicanale
(Win32, C++17, un solo `src/main.cpp`), che ricalca le regole dell'RC-505 e le
estende oltre i 5 canali. Contratto: identificatori/commenti in inglese, UI in
italiano, stringhe letterali solo ASCII (le chiamate `*A` le interpreta in
CP1252, non UTF-8). Release di questo giro: **`v0.4.2`**, **niente sfarfallio: tutto
quello che il programma si dipinge da sé passa da un buffer fuori schermo**. Nasce
da una sua domanda dopo la 0.4.1: *"ma secondo te renoise usa directx per la grafica?
perche' al contrario del qui presente cindylooper non trovo sfarfallii
nell'interfaccia"*, e dalla sua segnalazione seguente: *"l'area di stato (dove dice
cosa sta facendo il programma) flickera allegramente"*. **Non cambia niente di audio e
niente di semantico**: e' pittura, e infatti le verifiche sono gli stessi numeri della
0.4.1 — 454 controlli senza interfaccia, 199 della prova pannello, 55 dei palloncini,
8 del testo centrato, `strip-fill` con la scala di Ch 8 dentro il client, tutti verdi
sull'exe di questa release; bonifica `tests/leak-check.ps1` pulita su exe e zip.
Dettagli, numeri e la prova `objdump` su Renoise in
`## Fatto in questo giro (0.4.2, rilasciato)`.
**Pubblicata**: tag annotato `v0.4.2` su `7298d47` (doppio buffer `f3248af`, colonna di
sessione `82d15db`, versione e documenti `7298d47`), zip
`work/dist/cindylooper-0.4.2-win64.zip` **1341814 byte = 1310 KB** (solo exe +
README, nessuna `.ini`), md5 `2ba4452d4110cd2f934de307af98f500`, sha256 del zip
`f339ee56da34c8c9e7dab1d951c7221168cea0e09021baa2817b07a502e53dc0`, sha256 dell'exe
`95c003bf8e8bbfd8a444f440c16fe2312b36026efd894aab3ecd6cd12131c30e`. Release GitHub id
`483584194`, `releases/latest` risponde `v0.4.2`, il `digest` di GitHub e' lo stesso
sha256 del file locale e la copia riscaricata e' identica byte a byte (`cmp`).
**Il verdetto visivo e' ancora suo**: lo sfarfallio non e' misurabile da qui senza un
driver ASIO che muova i meter, quindi la release esce sulla prova dei pixel (che ora
vedono i controlli dipinti) e sul suo occhio.
Base precedente rilasciata: **`v0.4.1`** (codice `4d87150` + versione e documenti
`f9cc3ac`, registro `e1dcaf7`, doppio buffer sull'exe rilasciato `f3248af`+`82d15db`
entrato poi nella 0.4.2, tag `34e7d17` su `f9cc3ac`, zip
`work/dist/cindylooper-0.4.1-win64.zip` **1337748 byte = 1306 KB**, md5
`3441242f5d5cdfff81e1fe57259e798f`, sha256
`08558c9ccbdbb3c41ac3446123dc9d7bc77b9598b1ea5b41b00de2bcdc8daf5f` (uguale al
`digest` di GitHub e alla copia riscaricata), release id `479895321`): **il confine
del giro e' una porta governata da `Azione Rec`**, nata da una sua segnalazione:
*"aspetto che finisca il giro e premo rec per registrare sul canale 2... pero'
essendo umano a volte sbaglio e premo rec un microsecondo prima della chiusura del
giro. e lui con questa impostazione non registra niente. non mi pare fosse mai
successo sul vero rc505"*, e dalla sua specifica: *"quando registro il basso lui deve
registrarmi la lunghezza esatta di una o due misure AL MASSIMO se non stacco prima.
non importa se comincio sul 1 sul 3 o sulla fine del 4. lui comunque deve registrare
la lunghezza pari alla prima traccia che decide"*. **Cambia il comportamento a fine
giro, e resta la cosa da sapere**: con l'ordine di fabbrica `REC->OVERDUB` una pista
che arriva al confine **non si ferma piu'** da sola, continua a stratificare finche'
non ripreme il tasto; la casella `Fine: dub` non c'e' piu'.
Base precedente rilasciata: **`v0.4.0`** (codice `365abba`+`90c5b78`, versione e
documenti `23a4e56`, registro della pubblicazione `e929feb`, zip
`work/dist/cindylooper-0.4.0-win64.zip` **1336851 byte = 1306 KB**, md5
`a3ce328b0e397f2b7225c91669d5ad5c`, sha256
`137e7366a6754cb134607fc4a437310a61f6e48b9136051f5e7cecb4b0400513` uguale al
`digest` di GitHub, release id `479455586`): il vestito Renoise sulle strisce e la
levetta in decibel. **Cambiava il suono**: una pista nuova partiva da `0 dB` (prima
0.8 = -1.9 dB) e il `Master` dall'80% (prima 100), quindi il mix e' circa 2 dB piu'
caldo; **vincoli che restano anche adesso: nessun bitmap dello skin nell'exe, nessun
testo del `.xrnc`, nessun marchio di terzi nei nomi delle tute** — solo valori di
colore, metriche e regole di composizione, ridisegnate in GDI.
Base precedente rilasciata: **`v0.3.9`** (tag `2339b09`, codice `103b015`..`0eacb5e`,
zip `work/dist/cindylooper-0.3.9-win64.zip` 1334002 byte, md5
`0ea0e6a2be1841170c067d960f7bce13`, sha256
`c75be137cadf1fd1621feb846bc48620a890fdc7c8f3db630b96390d49cfc208`, release id
`479006571`): il vestito su finestre, tasti, caselle, menu a tendina e cursori,
DejaVu incorporato, sette tute, i palloncini d'aiuto e le righe da 16 px.
Base precedente rilasciata: **`v0.3.8`** (commit/tag `a282553`, codice `f0a43a3`,
zip `work/dist/cindylooper-0.3.8-win64.zip` 383584 byte = 375 KB, md5
`873aa7f8b2e2ddd60dfcbff082d523e6`, sha256
`e37ec954e468fb0acb0fe53079ca3cb38b42545a9b73e99ea55821986ba2adf2` (uguale al `digest` di
GitHub), release id `478322238`). 358 controlli senza interfaccia e 199 della
prova pannello verdi, exe ricostruita e bonificata dalle stringhe del PC.
Base precedente rilasciata: **`v0.3.7`** (commit/tag `7825a11`, zip
`work/dist/cindylooper-0.3.7-win64.zip`, 382415 byte = 373 KB, md5
`6f2b50d1e1d3772b7657b2819afb4d94`, sha256
`3ced86ad8b1360278a1bcb2011fb165f188679547a1bed694bd8ae0f9a06c724`, solo exe +
README; nessuna stringa `labor`/`Users`/`.pdb`/`winlibs`/`server` nell'exe).
**`v0.3.7` era pubblicata** cosi': release GitHub id `477051160` con l'asset
`cindylooper-0.3.7-win64.zip`, `releases/latest` rispondeva `v0.3.7` e il `digest`
che GitHub espone per l'asset e' lo stesso sha256 del file locale, quindi
l'updater integrato l'ha offerta a chi aveva una build piu' vecchia; `main` e i tag
`v0.3.4` `v0.3.5` `v0.3.6` `v0.3.7` sono su origin. La 0.3.7 porta:
`ad25884` (metronomo a due toni a scatto), `ce43bdb` (sessione senza BPM),
`a85d233` + `3cb8523` + `fe93bb3` (redo fuori dal motore, dalla tastiera e dalle
guide) e `c40386a` (**il mixer si apre gia' con le otto piste**, con la fine del
selettore `UNDO` globale e di `Aggiungi canale`, vedi "Fatto in questo giro
(0.3.7)"). Prima `v0.3.6` (commit/tag `67339e6`, zip
`work/dist/cindylooper-0.3.6-win64.zip` 369 KB, md5
`4a9f05acec361a316af3cf9cb8cdd16f`, sha256
`e6f687daaea5c05b5afe06378bfe7b4e2ae3d7d02a590e50fb429188616c6839`), con l'`UNDO` per
pista sulla striscia e il redo senza pulsante. Prima `v0.3.5`
(ripartenze sul confine della griglia, `TUTTI` a decisione unica; zip 367 KB, md5
`a50a42a9125fdae32a6121215b31c6c3`), `v0.3.4` (striscia a tre
comandi, `STOP` tenuto 2 s,
tastiera `1qaz`..`8ik,`), `v0.3.3` (pannello `Tempo
sessione`, striscia mono-pulsante, finestra a due colonne) e `v0.3.2`
(tempo/beat/misure RC-505, guida al primo avvio).

## Fatto in questo giro (0.4.2, rilasciato: l'interfaccia si dipinge fuori schermo)

La domanda sua, dopo la 0.4.1: *"ma secondo te renoise usa directx per la grafica?
perche' al contrario del qui presente cindylooper non trovo sfarfallii
nell'interfaccia"*. Verificato sul suo eseguibile, non ipotizzato
(`work/tools/mingw64/bin/objdump.exe -p "C:\Program Files\Renoise 3.3.2/Renoise.exe"`):

```
DDRAW.dll  -> DirectDrawCreateEx            (una sola funzione)
DSOUND.dll DINPUT8.dll                      (audio e gamepad)
GDI32.dll  -> CreateCompatibleDC, CreateCompatibleBitmap, BitBlt, StretchBlt,
              SetStretchBltMode, CreateFontW, EnumFontFamiliesExW
USER32.dll                                  (nessuna COMCTL32, nessuna GDIPLUS)
```

**Non c'e' `D3D9`, non c'e' `DXGI`, non c'e' `OPENGL32`**: Renoise non disegna
l'interfaccia con la GPU. DirectDraw serve come *blitter* verso una superficie dove
il frame viene composto, e i caratteri sono impressi da GDI in DC fuori schermo.
Quindi lo sfarfallio del cindylooper **non era una questione GDI contro DirectX**:
era che qui ogni primitiva scritta su `HDC` della finestra arriva al video nell'
istante in cui viene disegnata, e una striscia e' fatta di un riempimento piu'
centinaia di righe da 2 px.

**Prima prova, fallita e documentata perche' non si rifaccia: `WS_EX_COMPOSITED`**
sulla finestra principale. Lui ha guardato lo schermo e ha detto *"no infatti cosi'
non va bene i controlli sono tutti spariti"* — ed era vero anche a schermo, non solo
nelle prove: con quello stile le figlie smettono di dipingere (strisce grigie vuote).
Le prove pixel ci sono cascate dentro come doveva essere: pannello **197 OK / 2
FAIL**, palloncini **28 OK / 17 FAIL**, testo centrato **0 OK / 8 FAIL** (leggeva
`rgb=70,70,70` ovunque, `righe -1--1`). Lo stile e' stato tolto; il perche' sta nel
commento a `src/main.cpp:7194`.

**Cambiamento (seconda strada, quella fedele):** in `src/theme_paint.hpp` la classe
`th::Offscreen` (**:221**): `CreateCompatibleDC` + `CreateCompatibleBitmap` del
client, riempita subito con `SurfaceBehind(h)` perche' un bitmap nuovo non ha
contenuto e un gruppo dipinge solo la cornice, e `Present()` che fa **un solo
`BitBlt`**. `dc()` ricade sull'HDC della finestra se il bitmap non si crea, quindi
un dipinto salta solo perche' non c'era memoria. I nove punti che prima scrivevano
diretto sul video ora passano di li': `ThemeButtonProc` `:590`, `ThemeComboProc`
`:638`, `ThemeTrackProc` `:742` (che continua a far passare `WM_PAINT` al nativo
prima, vedi la nota sulle geometrie della levetta), e in `src/main.cpp`
`MeterProc` **:3667**, `FaderScaleProc` **:3760**, `TrackButtonProc` **:4719**,
`StopButtonProc` **:4799**, `UndoButtonProc` **:4897**. `PaintSplash` e' rimasta
diretta: la guida si dipinge una volta e non si muove.

**Non toccato, e va detto:** i tre `InvalidateRect(..., TRUE)` di `:2634`, `:3946` e
`:3947` restano cosi' **perche' sono giusti** — `InvalidateFreed` (`:2628`) deve ridare
ai pixel del posto liberato il fondo del padre, e le due etichette sono `STATIC` che
dipingono solo il testo e hanno bisogno della cancellazione. Non e' sfarfallio
loro: e' il cancellare-e-ridipingere che per una casella di testo e' l'unico modo.
Lo stesso vale per le etichette delle strisce (`Traccia vuota`, `Registrazione`):
sono `STATIC` perche' `SetTextIfChanged` le tocca solo quando lo stato cambia, non a
ogni aggiornamento; se un giorno si vedesse anche li', la conversione a
`CindyLooperReadout` e' di una riga per controllo.

**Test.** Ricostruita l'exe (+8 KB dal solo doppio buffer; quella rilasciata e' **3109
KB**, con anche la classe readout) e rieseguita tutta la batteria: **454 controlli senza
interfaccia / 0 falliti**, pannello **199 OK / 0 FAIL / 0 SKIP**, palloncini **55 OK / 0
FAIL**, testo centrato **8 OK**, `strip-fill` OK, `options-alive` `title: CindyLooper
0.4.2` e viva prima e dopo il pannello. I 27 controlli che lo stile
aveva accecato vedono di nuovo i pixel: `LED spento` e `il tasto si vede premuto`
sono tornati verdi coi loro valori di prima (`rgb=100,100,100` e `91,91,91` contro
`218,96,45`), e `readout-centre` rilegge `righe 5-14`.

**Secondo giro, dopo la sua risposta:** *"l'area di stato (dove dice cosa sta facendo
il programma) flickera allegramente"*. Era il predetto: quelle tre caselle sono
`STATIC`, e un `STATIC` che cambia testo risponde cancellando tutto il rettangolo e
rimettendo il testo — due scritture separate, e il testo di `UpdatePosition` cambia a
ogni aggiornamento perche' porta i secondi con i decimali. Da li' la classe
**`CindyLooperReadout`** (`kReadoutClass` **:69**, proc **:3595**, registrata in
`WinMain` **:7151** senza pennello di fondo): tiene il testo come window text — cosi'
`GetWindowText`, i palloncini e le prove continuano a leggerlo — e si dipinge da sola
con `th::Offscreen`, con `BackOf`/`TextOf`/`ControlFont` quindi lo stesso colore e lo
stesso carattere di prima, e `DT_WORDBREAK` piu' l'allineamento cavato dallo stile
(`SS_RIGHT` per il riepilogo del giro). `RoleFor` di `src/theme_paint.hpp:808` tratta
la classe come trattava `STATIC`, `WM_SETTEXT` invalida senza cancellare.
**Convertite le tre caselle della colonna di sessione** (`IDC_ST_STATUS`, `IDC_ST_LOOP`,
`IDC_ST_POSITION`); restano `STATIC` i titoli (`Sessione`, `Master`, le didascalie) perche'
non cambiano mai, e restano `STATIC` le etichette delle strisce perche' `SetTextIfChanged`
le tocca solo quando lo stato cambia davvero.
Verificato dopo la conversione e **rinvenuto sull'exe di questa release**: exe **3109 KB**,
**454 / 0** senza interfaccia, **199 OK /
0 FAIL** al pannello (le prove leggono ancora il testo di `1010`, e `display ripristinato`
e' verde), **55 OK** ai palloncini (il tooltip su `1010` c'e'), **8 OK** `readout-centre`,
`strip-fill` OK, e la foto `tests/out/main-screen.png` mostra le tre righe del display al
posto di prima. **La sonda dei palloncini va rilanciata da sola quando fallisce**: in mezzo
alla batteria ha dato `54 OK / 2 FAIL` con scritta `il mouse e' altrove`, da sola e'
tornata `55 OK / 0 FAIL`; e' il mouse di chi prova che si mescola ai suoi movimenti, nota
gia' in `## Test`, non un regresso.
**Il verdetto che manca e' il suo occhio**: lo sfarfallio non e' misurabile da qui
senza un driver ASIO che muova i meter, quindi la prova e' lanciare `bin\cindylooper.exe`
e muovere una levetta con una pista che suona.

## Fatto in questo giro (0.4.1, rilasciato: il confine del giro e' una porta)

La sua segnalazione, dopo la 0.4.0: *"per registrare un giro di basso aspetto che
finisca il giro e premo rec per registrare sul canale 2... pero' essendo umano a
volte sbaglio e premo rec un microsecondo prima della chiusura del giro. e lui con
questa impostazione non registra niente. non mi pare fosse mai successo sul vero
rc505"*. Aveva ragione, e la prova senza interfaccia la misura (`Record` premuto a
-100 frame dal confine, poi 4900 frame suonati): sul ramo vecchio nel buffer
restavano **100** dei 4900 campioni, a -1 ne restava **1**.

**La causa non e' l'ancoraggio della 0.3.8, e' il tipo di limite.** La passata di
registrazione chiude a `pos >= limit` (`OnBufferSwitch`), dove `limit` e' un
**indice** del buffer: con la testa gia' ancorata a `off`, il bordo del giro e' un
muro che arriva dopo `grid - off` frame. L'unita' non ha quel muro: il manuale,
p.30, *"When recording with Loop Sync set to ON, once the end of the longest track
is reached, the RC-505 automatically switches to overdub"*, e `Rec:Rec Action`
(p.15) esce di fabbrica su `REC->OVERDUB`. Il confine e' una **porta**: la presa
continua a scrivere dal campione 0.

**Il cambiamento** (`src/main.cpp`): la transizione a fine griglia legge
`g_recAction` (`:689`, l'ini `[Timing] RecAction`) invece di un secondo parametro
per pista. `MixerChannel::endMode`, la casella **`Fine: dub`** (`IDC_CHK_ENDMODE`
4402) e il campo **`endOfLoop`** di `project.json` sono eliminati: erano la copia
locale, col default sbagliato, di una regola che sulla macchina e' una sola e sta
in `Rec:Rec Action`. `reverse` e `one shot` restano su `PLAY`, perche' sull'unita'
non si possono overdubbare.

**Cose che conseguono, da dire se le nota:**
- una pista che arriva al confine del giro (o al suo `Measure`) **non si ferma
  piu'**: suona la coda, continua a incidere dal campione 0 e si chiude con la
  pressione dopo. E' l'ordine `REC -> OVERDUB -> PLAY` della macchina.
- `ChannelUndo` rifiuta mentre la pista e' in overdub (gia' cosi' prima), quindi
  nell'uso reale la sequenza e' "suono, premo, poi undo": l'`UNDO` della striscia
  non e' diventato inaccessibile, e' solo che la presa va chiusa prima.
- un `project.json` esportato dalla 0.3.0 alla 0.3.9 porta ancora `endOfLoop`: non
  viene piu' letto, e l'esportazione non lo scrive piu'. Il comportamento a fine
  giro viene da `cindylooper.ini`, perche' sulla macchina e' un parametro solo.
- `Record()` dell'harness ora chiude anche il take nato per conto suo (preme la
  seconda pressione quando la griglia ha gia' passato in overdub), perche' le
  sezioni vecchie vogliono un loop finito in mano, non una presa aperta.

**Test.** Prova senza interfaccia: **454** controlli verdi (440 prima), sezione 51
nuova (13 controlli: -100 e -1 frame dal confine, contenuti interi, `grid - 1` e
`0` scritti, chiusura con la pressione, e il ramo `REC->PLAY` documentato), sezione
12 riscritta su `Azione Rec` invece della casella, sezioni 2 e 17 che dicono
"passa a OVERDUB, poi chiudi" invece di "si ferma". Prova pannello 199, con la
guardia nuova che il controllo 4402 **non** deve esistere; palloncini 55, con due
aghi sullo stesso `Azione Rec` (`pulsante rotondo` e `confine del giro`);
`readout-centre` 8, `strip-fill` e `options-alive` verdi.

**Rilascio.** Un commit di codice (`4d87150`) piu' `f9cc3ac` di versione e documenti;
tag annotato `v0.4.1` su `f9cc3ac`, zip e pubblicazione nei punti `Artifact della
release` e `Pubblicazione` della sezione `Test`.

## Fatto in questo giro (0.4.0, rilasciato)

Due commit di codice (`365abba`, `90c5b78`) piu' versione e documenti. Il primo e'
presentation, il secondo **tocca l'audio**: la legge del guadagno cambia.

- **`365abba` — le strisce indossano il vestito del foto**. Tutto e' stato misurato
  pixel per pixel sul riferimento, non inventato: il **meter** ha la barra da 11 px
  senza cornice propria, rigata a 2 px su un canale `#222222` (`th::VuBarDark()`),
  riga di picco di 2 px in `vu_meter_peak` `#DE622F`; la **levetta** ha la manopola
  18x12 di `HSliderBlending` con 1 px di tappo `#1A1A1A` su entrambe le teste, il
  corpo che scende `#60`→`#58` sopra `control_default` `#5B5B5B`, e sei pixel di
  `slider` `#2A905E` bordati di `#161616`; la parte non ancora percorsa resta,
  attenuata a 0.62, perche' su una corsa orizzontale e' l'unica cosa che distingue
  le due meta'. In `src/theme_paint.hpp`: `PaintMeter(dc, h, rc, level, hold)` (il
  `h` serve a `SurfaceBehind`, il meter non decide il suo fondo),
  `PaintThemeTrack`, `PaintFaderScale`, `GripCentre(width, pos, lo, hi)` e i
  `constexpr` `kStripeDim`/`kUnlitMix`/`kBarThickness`/`kStripePitch`/
  `kGripHit`/`kGripAcross`/`kGripAlong`/`kChannelHigh`/`kCapScale`/
  `kGripTopScale`/`kGripLowScale`. **`GripCentre` e' unica**: la usa il disegno della
  manopola e la usa la scala, quindi un segno sta sempre sotto la manopola che
  tiene quel valore. La scala e' una finestra sua (`kFaderScaleClass`,
  `IDC_CH_SCALE_BASE` **3250**) nella fascia di 20 px sotto i tasti
  (`kScaleTop`/`kScaleHeight` in `src/main.cpp`): dentro il trackbar avrebbe rubato
  click alla manopola. **Attenzione agli id**: 3300 era un id retired controllato
  dalla censimento di `tests/tempo-ui.ps1` ("nessun altro controllo per canale") e
  la scala ci e' cascata; `3250` e' libero, `3300` resta vietato. Tolto il vecchio
  `PaintMeter` a quattro argomenti (lo usava solo `tests/meter-render.cpp`, che ora
  possiede uno `STATIC` fuori schermo come superficie).
- **`90c5b78` — il meter va dal verde al rosso e la levetta diventa una scala di
  decibel**. `MeterRamp` chiude su `vu_meter_back_clipped` `#FF1200` invece di
  `vu_meter_meter_high` `#F00251`: quel token ha 81 di blu e su 11 px legge viola.
  `kStripeDim` passa da 0.842 a **0.25** (nero al 75%) **solo sulle righe accese**:
  sulle spente il fondo resta il `#222222` misurato, perche' annerire anche quelle
  fa sparire un meter muto. Poi la legge: in `src/main.cpp` `FaderDbAt`/
  `FaderGainAt`/`FaderPosForGain` sostituiscono `pos/100` nel `WM_HSCROLL`.
  Ancore **100→+3, 80→0, 60→-3, 40→-12, 10→-36, 0→silenzio**, lineari in decibel
  fra un'ancora e l'altra, e i primi dieci pixel sfumano a zero. I segni diventano
  quelli del riferimento (`+3 / 0 dB / -3 / -12 / -36`, cinque, `BuildFaderMarks`
  ne passa 5 a `PaintFaderScale`). `project.json` continua a salvare il lineare:
  `FaderPosForGain` e' una scansione 0..100 del guadagno piu' vicino, quindi un 0.8
  di una 0.3.x riparte da 67 (0.798).
- **`scripts/publish-release.ps1` spedisce il corpo in UTF-8** (`:42-52`). La prima
  pubblicazione di questo giro e' fallita con `{"message":"Problems parsing JSON"}`
  sul `POST /releases`: `Invoke-RestMethod` con un `-Body` **stringa** lo codifica
  nella code page della console, quindi l'`o` accentata di "senno'" nel file delle
  note partiva come `0xF2`, cioe' UTF-8 non valido, e GitHub rispondeva 400. Non
  erano le note da togliere l'accento: ora il payload e' passato come
  `[Text.Encoding]::UTF8.GetBytes(...)` con `charset=utf-8`, e le note stanno in
  italiano come le ha scritte chi prova. Le release precedenti funzionavano perche'
  i file `release-notes-0.3.*.md` erano stati tenuti ASCII-only.

## Fatto in questo giro (0.3.9, rilasciato)

Il giro e' il vestito, non la musica: nessuna regola di trasporto, di griglia o di
registrazione e' cambiata. Otto commit:

- **`103b015` — l'interfaccia prende il kit e ogni controllo la sua guida**. Tre
  file nuovi separati per ruolo: `src/renoise_theme.hpp` e' il modello del kit
  (86 ruoli di colore in una `Palette`, `kDefault`, le funzioni di rilievo
  `Scaled/Bevel/Edges/ButtonBevel/BodyBevel/Hover/Pressed/Disabled/Mix`, i font,
  `kCategorical[16]`, `kTrackColorRamp[8]`), `src/theme.hpp` e' la tabella delle
  sette tute (`ThemeSpec`, `BuildPalette`, `SetTheme`) e `src/theme_paint.hpp` e'
  la meta' GDI (spazzole, tipo di carattere, sottoclassi di BUTTON/COMBOBOX/
  trackbar, `FillBevel`/`FillSunken`, `PaintMeter`, `EnableDarkTitle`). I
  palloncini stanno in `src/main.cpp`: una finestra `tooltips_class32` per
  finestra proprietaria (proprieta' `kTipProperty`), `TTS_NOPREFIX|TTS_ALWAYSTIP`,
  `TTDT_INITIAL 250`, `TTDT_AUTOPOP 15000`, `TTM_SETMAXTIPWIDTH 320`, testi copiati
  su heap perche' il `RECT` di un tool a rettangolo vive piu' della chiamata, e
  `g_pendingTips`/`FlushTips()` perche' i tool creati prima che la finestra sia
  visibile non arrivavano mai. Unica chiamata DWM: `DWMWA_USE_IMMERSIVE_DARK_MODE`
  (20) per il titolo scuro.
- **`c3e3faf` — font e meter come nella foto del kit**: DejaVu Sans 10 px
  incorporato come RCDATA 130..132 (`app.rc`) e caricato con
  `AddFontMemResourceEx`, quindi nessun font si installa e il disegno e' identico
  su ogni PC; se una faccia non si carica intera il programma ripiega sul
  carattere di sistema invece di fermarsi. I meter delle piste e del master sono
  dipinti a mano (`PaintMeter`): canale grigio, rampa verde/ambra/rossa continua,
  linea di picco di 2 px.
- **`565e382` — la griglia respira**: `tmHeight` di DejaVu a 10 px e' **16 px**
  (misurato: `tmHeight= 16 x 98`), quindi ogni banda da 14 px tagliava i
  discendenti e le scritte finivano sopra i controlli sotto. Bande di testo a
  16, `kCaptionBand` 14 → 18.
- **`46d6ffd` — le prove smettono di mordere**: `tests/tempo-ui.ps1` e
  `tests/tooltip-ui.ps1` mettevano da parte `bin/cindylooper.ini` e non lo
  rimettevano sempre, cancellando le preferenze di chi prova; ora il file viene
  spostato in `tests/out/` e ridato indietro alla fine, e le due asserzioni di
  colore si aspettano i ruoli del kit (faccia `Disabled` di `button_back`
  #5B5B5B = 66, LED spento = `stand_by_selection_back` #646464 = 100) invece dei
  valori pre-tema.
- **`8e5802a` — i palloncini tornano leggibili**: "si ci sono ma sono dei
  rettangoli totalmente neri". Senza manifest il processo prende la **comctl32
  v5**, dove `TTM_SETTIPBKCOLOR`/`TTM_SETTIPTEXTCOLOR` spengono proprio la
  scritta. Misurato con `tests/tooltip-colour-probe.cpp` (tracciato): con i colori
  di default la nota esce chiara con la scritta scura, coi due messaggi resta un
  rettangolo piatto 107,107,107 senza una riga di testo. Tolti i due invii — la
  finestra di sistema e' gia' il `tool_tip_back` #FFFFFF con `tool_tip_font`
  #414141 del kit. La stessa prova ora misura anche la superficie del palloncino
  con `PrintWindow(hwnd, dc, 2)` (`Get-TipPaint`/`Test-Paint` in
  `tests/tooltip-ui.ps1`), perche' il ritaglio dello schermo mente: il palloncino
  non e' topmost di proposito e finisce dietro l'app sollevata.
- **`0d2f3be` — "traccia vuota" centrata**: la fascia in testa alla striscia passa
  a `kStripBandHeight = 20` (riga da 16 + 2 px per parte) e le due scritte usano
  `SS_CENTERIMAGE`. `tests/readout-centre.ps1` misura riga per riga i pixel chiari
  del riquadro: 5 px sopra e 5 px sotto su tutte e otto le piste.
- **`751a183` — la suite senza interfaccia torna a linkare**: il tema chiama
  `DwmSetWindowAttribute` e `tests/run-timing-test.ps1` non passava `-ldwmapi`,
  quindi da `103b015` **non partiva piu'** (386 controlli che credevo verdi, in
  realta' il binario di test non si costruiva).
- **`0eacb5e` — le otto piste riempiono la colonna**: "ridimensiona verticalmente
  i canali audio in modo che 8 occupino tutta l'altezza della finestra e non
  rimanga il vuoto sotto il canale 8". `kRowHeight` non e' piu' 64 fissi ma
  `(kLeftBottom - kStripTop - kStripBottomPad) / kMaxMixerChannels` = **89**, il
  riquadro `kFrameHeight = kRowHeight - kStripGap` = **83**, e i tasti stanno al
  centro del resto (`kKeysCenter = (fascia + riquadro) / 2` = 52) sulla stessa
  linea di prima. Prima: 10 + 8×64 = 522 px contro una colonna di 726.

## Fatto in questo giro (0.3.8, rilasciato)

1. **Il buffer di ogni pista ancorata inizia con il loop, non col tasto**
   (`f0a43a3`): "io registro tre tracce... poi faccio all stop, poi faccio all start e
   partono tutte completamente a cazzo di cane sfasate e fuori tempo. non è
   accettabile. una volta registrata la prima traccia e stabilito il bpm le misure
   etc, l'inizio della prima traccia deve essere linizio di tutte le altre... il
   buffer del secondo canale mica può partire da li". Radice trovata nel passaggio di
   registrazione di `OnBufferSwitch` (`:1454-1466`): il take scriveva da `data[0]`
   qualunque fosse il frame della pressione, quindi l'indice 0 di una pista era il suo
   proprio istante e `[TUTTI AVVIA]` — che giustamente riporta ogni pista all'indice 0
   sullo stesso frame — metteva in play tre origini diverse. Ora
   `GridOffsetAt(clock, ch)` (`:790`) dice quanti frame della griglia sono gia'
   scorsi, il callback riempie di silenzio quel tratto e scrive da li', segnando
   `MixerChannel::gridTake` (`:418`). L'ancoraggio scatta solo con `loopSync` ON, con
   una griglia e un `g_posOrigin` esistenti, e quindi solo registando sopra una
   sessione che gira: la prima presa della sessione continua a fondare la griglia dal
   suo primo campione, e una pista senza sincronia registra da dove premi perche'
   quello e' il suo contratto.
2. **`FINE REC` lascia la testa dove sta la mano** (`GridPlayPos` `:804`, usato in
   `ChannelRec` `:3871-3879` e `EndOtherTakes` `:3444-3450`): prima ogni chiusura
   riportava `playPos` a 0, meta' del difetto — la nota appena suonata sul `3` veniva
   risuonata sul `1`. `head` viene catturato **prima** di `QuantizeTakeEnd`/
   `SnapToLoopLength`, che spostano `recordPos` sul nuovo fine, e vale solo per una
   presa ancorata: la presa che fonda la griglia riparte comunque da 0. `ChannelStop`
   in registrazione porta ancora 0 perche' li' la pista si ferma, e la ripartenza dal
   capo del loop e' cio' che serve al `TUTTI`.
3. **Il confine di una presa ancorata puo' solo salire** (guardia in
   `QuantizeTakeEnd` `:3766-3771`): con una griglia da due misure e una nota finita a
   14000 frame, `llround(len/mf)*mf` scendeva a 9600 e il `memset` di riempimento di
   `SnapToLoopLength` scriveva silenzio sopra la nota. Ora se l'arrotondamento
   taglierebbe il registrato si sale alla battuta dopo (`std::ceil`). Verificato che
   la guardia serve: disattivandola la prova senza interfaccia diventa rossa su
   "la nota e' ancora al suo posto" e "la fine della nota non e' tagliata dal beat".
   Stessa verifica per la direzione del riempimento: azzerando tutto il range
   `snapped` invece del solo tratto oltre `len` i fallimenti diventano 7.
4. **Sezione 49 della prova senza interfaccia** (`tests/timing-test.cpp`, +28
   controlli): la tua scena esatta — una misura di batteria, `REC` premuto sul `3`,
   1000 frame di basso, `FINE REC` — con `recordPos` letto a 4801, `Data(1)[4800]`
   che contiene la nota e `Data(1)[0]` muto, il `playPos` a 5800 dopo la chiusura, un
   `Tap` di una misura che pone il basso sul `3` e poi il giro `[TUTTI STOP]` +
   `[TUTTI AVVIA]` ricatturato e ricontrollato; piu' la presa sul confine (nessun
   silenzio), la pista non sincronizzata (registra dalla pressione), la presa chiusa
   dalla griglia da sola e la griglia da due misure. **Prima della correzione questa
   sezione dava 10 fallimenti**, ora la suite ne conta 358 verdi.

## Fatto in questo giro (0.3.7, rilasciato)

1. **Metronomo a due toni, tasto a scatto** (`ad25884`): `IDC_BTN_METRONOME` 2130
   (`src/main.cpp:112`, creato in `CreateTimingPanel` `:2221`) e' `BS_AUTOCHECKBOX
   | BS_PUSHLIKE`, quindi una pressione lo lascia premuto e la seconda lo spegne.
   Il click nasce gia' a due toni (`TI` accento sul primo beat, `TA` sugli altri).
2. **La sessione parte senza BPM** (`ce43bdb`, richiesta: "il bpm inizialmente e'
   undefined"): `g_tempo` vale `0.0` (`:580`) e `TempoDefined()` (`:676`) e'
   l'unico test. La combo diventa casella di testo con il formato a due decimali:
   `IDC_EDIT_TEMPO` 2013 (`:94`), `TempoShapeOk` (`:1870`), `TempoValueOf`
   (`:1887`), `SyncTempoEdit` (`:1907`) e la subclass `TempoEditProc` (`:1992`).
   `MeasureFrames` (`:660`) con tempo non definito torna `0`, quindi la griglia e'
   libera e il primo take la reclama con `TakeMeasures` (`:739`) /
   `ClaimLoopGrid` (`:750`); `TAP` ha precedenza solo su una sessione ancora senza
   tempo. L'ini **non** salva il BPM.
3. **Il redo e' uscito del tutto, e il selettore sotto le strisce pure**
   (`a85d233`, `3cb8523`, `fe93bb3`): via `ChannelRedo`, `redoStack` e
   `StepHistory` (resta `StepUndo` `:3475`), via la quarta riga della tastiera e
   via dalle tre guide (testo, disegno, README).
4. **Otto piste gia' all'avvio, niente `Aggiungi canale` e niente selettore
   `UNDO` globale** (richiesta: "non serve il tasto undo a destra di 'aggiungi
   canale' visto che l'undo sta su ogni canale. / a pensarci bene a questo punto
   non serve manco 'aggiungi canale' / fai partire direttamente il programma con 8
   canali"). Usciti `IDC_BTN_ADD_CH` 1005 e `IDC_BTN_UNDO` 4400, e con loro
   `AddMixerChannel`, `g_undoArm`, `ApplyArmedHistory`, `ToggleUndoArm`,
   `DisarmUndo` e il ramo `+`/`VK_OEM_PLUS`/`VK_OEM_3`/`VK_ADD` di
   `HandleTrackKey` (`:4385`).
   - Al loro posto `BuildMixerChannels()` (`:3377`): crea le otto strisce e fissa
     `g_mixer.count` a `kMaxMixerChannels`, chiamato in `WinMain` `:6544` **prima**
     di `ShowWindow` (le strisce nate su una finestra gia dipinta tenevano
     l'etichetta `Ch N` bianca, lo stesso difetto del trackbar).
   - `LayoutMainWindow()` (`:3199`) non ha piu' il parametro: otto righe da 64 px
     finiscono a 522 px contro i 688 della colonna sinistra, quindi
     `WindowHeightFor(8)` (`:3192`) e' ancora `kLeftBottom` e la finestra resta
     **840x717**.
   - `ImportProject` (`:5084`) ricostruisce sempre otto strisce e carica il
     progetto solo dove esiste una traccia salvata.
   - Il lampeggio del tondo ora e' **solo** l'arresto in coda: `blink =
     StopPending(ch) ? 3 : 0` in `UpdateChannelStrip` (`:2915`), e il ciclo del
     timer 2 se lo prende `UpdateChannelStrips` (`:2942-2954`) con `g_blinkTimer`
     (`:644`), acceso solo finche' qualche striscia lampeggia. `MainProc`
     `WM_TIMER` `w == 2` (`:6328`) muove soltanto la fase (`g_blinkOn` `:643`).

## Fatto in questo giro (0.3.6, rilasciato)

1. **`UNDO` sulla striscia di ogni pista** (richiesta: "un pulsante undo ... sul
   canale a destra del tasto rotondo e stop prima dello slider del volume. ogni
   canale avra il suo undo"; poi "quando sei davanti alla gente e facile
   confonderti... se fai una cazzata su un canale undo immediato sullo stesso").
   Un pulsante da 24 px fra `STOP` e la levetta, classe `CindyLooperUndoBtn`,
   id `IDC_CH_UNDO_BASE` 3060 + canale (`src/main.cpp:116`, geometria
   `:199-206`: `kUndoSize` 24, `kUndoLeft` 86, `kUndoTop` 26, `kFaderLeft` 118).
   `WM_LBUTTONDOWN` chiama `ChannelUndo(idx)` sulla pista della striscia, senza
   armare niente (`:4046-4094`). Il disegno e' un arco campato a polyline +
   triangolo (`PaintUndoGlyph` `:4018-4041`): niente font Segoe MDL2, cosi
   l'exe resta senza prerequisiti a runtime.
2. **Il pulsante dice da solo se puo lavorare** — `MixerChannel::undoReady`
   (`:477`) e ricalcolato in `UpdateChannelStrip` con la stessa regola di
   `ChannelUndo`: `writing || waiting || undoStack.empty()` (`:2609-2614`).
   Corpo scuro `RGB(78,80,86)` quando c'e' un take da scalare, chiaro
   `RGB(205,207,212)` a riposo; `InvalidateRect` solo quando il valore cambia.
3. **Il redo non ha piu' un pulsante** (decisione: "sinceramente il redo mi
   sembra superfluo. gia un undo a piu livelli e' una roba perfetta... elimina
   il redo per ora"). Tolti id 3070, `kHistClass`, `HistoryButtonProc` e l'handle
   `ch.redo`. **Nel 0.3.7 il redo e' uscito del tutto** (decisione: "ma non ha
   senso che il bottone si chiami undo/redo. va bene UNDO. e che sia multilivello"):
   via `ChannelRedo`, `redoStack` e `StepHistory`, sostituiti da `StepUndo`, via la
   quarta chiave della colonna (`kKeyRedo` e la fila `z x c v b n m ,`) pure dalla
   guida ("ovviamente pure la mappatura tasti non ha senso che abbia il redo.
   cambiala. anche nello splash screen"), via il
   lampeggio rosso. Il selettore sotto l'ultima striscia si chiamava `UNDO`
   (`IDC_BTN_UNDO`, id 4400) e lampeggia verde solo dove c'e' un undo — **nel giro
   delle otto piste e' stato tolto del tutto**, perche' l'undo sta gia' su ogni
   striscia.
4. **Le proporzioni della finestra non cambiano**: i 24 px sono tolti alla
   levetta (`kFaderLeft` 88 -> 118), non a `kRowWidth`; la finestra resta
   840x717 con due strisce (verificato dalle sonde, non a occhio).
5. **Test**: sezione 46 di `tests/timing-test.cpp` (279 controlli,
   `TUTTI I TEST PASSATI`) — `undoReady` a zero sulla pista vuota, a uno dopo
   presa e dopo overdub, a riposo mentre la pista registra, di nuovo pronto alla
   chiusura del take, spento dalla cancellazione (non annullabile), e due piste
   che non si toccano. `tests/tempo-ui.ps1` (126 OK) verifica la classe, l'ordine
   rotondo → `STOP` → `UNDO` → levetta, l'asse verticale comune alla levetta, il
   colore a riposo campionato sul pulsante e l'assenza dell'id 3070.

## Fatto in questo giro (0.3.5, rilasciato)

1. **Le ripartenze non possono piu cadere fra due battute** (richiesta: "non ha
   senso che una volta registrati 3 4 canali vi sia modo di farli partire
   sfasati... se faccio stop all start all devono ripartire tutti dall'inizio
   altrimenti va tutto fuori tempo"). `QuantizedStart` ora riceve la **mode** che
   si va ad armare e lo stato della pista (`src/main.cpp:3171-3195`): con
   `Quantize = REC END` il via che riporterrebbe la testa al campione 0 — un
   `PLAY`, o un `OVERDUB` chiesto su una pista ferma — viene posteggiato sul
   confine della misura in corso quando c'e gia qualcosa che suona. Resta sulla
   pressione la `REC` (e la presa che fa il tempo, ed e quello che l'unita chiama
   REC END) e l'`OVERDUB` che nasce dalla chiusura di un take, perche li la testa
   non si sposta.
2. **La griglia fa capo a `g_posOrigin`, non all'orologio della scheda**
   (`NextBoundary` `src/main.cpp:3158-3171`). La scheda continua a contare anche
   mentre tutto e zitto, quindi allineare i confini a `g_streamFrames` rendeva un
   confine "corretto" che cadeva in mezzo a una battuta: ogni ripartenza portava
   il mixer fuori tempo. Ora i multipli si contano dall'istante della
   prima presa della sessione, lo stesso della riga `Misura/Battuta`.
3. **`TUTTI AVVIA/STOP` prende una decisione sola** (`GroupStartFrame`
   `src/main.cpp:3584-3601`, `AllStartStop` `:3607-3640`). I due globali nuovi
   `g_groupStart`/`g_groupStartAt` (`:618-623`) dicono a `StartChannelMode` di
   usare il frame del gruppo invece di riquantizzare pista per pista (il secondo
   canale, vedendosi gia "qualcosa che suona", si sarebbe posteggiato una misura
   dopo il primo). Il frame puo essere zero, quindi e il **flag** a segnare il
   gruppo, non il valore.
4. **La testa salta sul confine, non sulla pressione** (`ChannelPlay`
   `src/main.cpp:3527-3541`, callback `:1235-1240`). `StartChannelMode` ora
   *ritorna* il frame su cui ha posteggiato (zero = subito): `ChannelPlay` azzera
   `playPos` solo se il via e immediato, altrimenti lo azzera il callback quando
   il confine arriva. Prima un riavvio `One shot` partiva subito e poi si fermava
   al confine, cioe giocava meno di una misura.
5. **Test**: sezioni 44 e 45 di `tests/timing-test.cpp` (268 controlli in tutto,
   `TUTTI I TEST PASSATI`) — la ripresa che attende il confine e parte dal
   campione 0 insieme all'altra pista, il dub su pista ferma, `TUTTI` dopo
   l'arresto (entrambe giu' sulla stessa pressione, `playPos` a zero, origine
   rifatta) e `TUTTI` col `Count-in PLAY` (stesso frame per entrambe). La sezione
   one-shot 33 e stata riscritta per il nuovo riavvio quantizzato.

## Fatto in questo giro (0.3.4, rilasciato)

1. **La striscia e' come quella dell'unita: tre comandi per pista** (richiesta:
   "no amore, sul 505 c'e' lo stop su ogni canale"). Via i nove pulsanti per
   canale (`REC`/`FINE REC`, `PLAY`, `STOP`, `MUTE`, `OVERDUB`, `AZZERA`,
   `UNDO n`, `REDO n`, `FINE: x`), ora una striscia ha il pulsante rotondo
   `▶/●`, il `STOP` quadrato e la levetta, sopra la riga di stato. Costanti in
   `src/main.cpp:187-199`: `kRowHeight` 64, `kBtnSize` 36, `kStopSize` 28,
   `kBtnLeft` 8 / `kBtnTop` 20, `kStopLeft` 52 / `kStopTop` 24 (stesso centro),
   `kFaderLeft` 88, `kStripTextLeft` 8, `kHoldClearMs` 2000, `kBlinkMs` 300.
   - Identificatori: `IDC_CH_BTN_BASE` 3000, **`IDC_CH_STOP_BASE` 3050 (nuovo)**,
     `IDC_CH_SLIDER_BASE` 3200, `IDC_CH_METER_BASE` 3600,
     `IDC_CH_STATUS_BASE` 4200. Le vecchie basi 3100/3300/3400/3500/3800/3900/
     4000/4100 non esistono piu; la sonda le verifica assenti.
   - `CreateChannelControls` `:2926` costruisce etichetta `Ch N` (`x+8, y+4`,
     40x14), stato (`x+52, y+4`, 176x14), pulsante rotondo `kBtnClass`,
     `STOP` `kStopClass`, meter `x+236` e la levetta `x+88`; chiude con
     `UpdateChannelStrip` + `InvalidateRect` su etichetta e stato, perche'
     `WS_CLIPCHILDREN` non ridisegna da se'.
   - `ResetMixer` passa anche `ch.stop` nell'array dei distrutti e lo rimette a
     `nullptr`; `MixerChannel` ha `HWND stop` e il campo `blink` documentato
     (0 niente, 1 verde undo, 3 verde arresto in coda; il 2 rosso del redo non
     esiste piu').
   - La finestra resta **840x717** con due piste (richiesta: "bada a mantenere
     le proporzioni della finestra"): la seconda riga della striscia contiene
     pulsante + stop + levetta negli stessi 64 px di prima, e otto piste stanno
     ancora. Verificato dalla sonda e dagli screenshot.
   - `MUTE` per canale e' sparito dalla striscia perche' l'unita' non ce l'ha (la
     levetta a zero fa lo stesso lavoro sull'uscita): tolti `IDC_CH_MUTE_BASE`,
     il campo `muteBtn` e `ChannelMute`. Lo stato invece resta, perche' arriva
     dai progetti salvati: `MixerChannel::mute` (`:394`) viene ancora scritto da
     `ImportProject` (`:4826`/`:4887`), e' rispettato in uscita (`:1300`) e viene
     azzerato da `ChannelClear` (`:4447`), e `ExportProject` continua a scrivere
     la chiave `mute` (`:4236`). Un progetto salvato con un canale mutato quindi
     si importa ancora muto, e ora non c'e' un pulsante da ripremere: la voce
     torna cancellando la pista col `STOP` tenuto due secondi (che azzera anche
     il loop). E' il comportamento provato dalla sezione 6 dell'harness.
2. **`STOP` per pista: pressione = arresto, tenuto 2 s = cancella** (richiesta:
   "c'e' un tasto stop per ogni canale che se tenuto (hold) cancella il canale.
   vogliamo fare anche noi cosi?").
   - `StopButtonProc` `:3846`: `WM_LBUTTONDOWN` fa `SetCapture` +
     `SetTimer(h,1,kHoldClearMs)` + `ChannelStop(idx)`; `WM_LBUTTONUP`
     `KillTimer` + `ReleaseCapture`; `WM_TIMER` `KillTimer` + `ChannelClear(idx)`.
     Il `SetCapture` serve perche' il rilascio fuori dal pulsante non deve
     lasciare il timer attivo.
   - Disegna un quadrato arrotondato (brush `RGB(78,80,86)`, pen
     `RGB(30,31,35)`, raggio 6) con il glifo quadrato chiaro `RGB(242,242,244)`
     grande un terzo del lato; `WM_ERASEBKGND` torna 1 e `WM_GETDLGCODE`
     risponde `DLGC_BUTTON`.
   - La cancellazione col tenuto **non sta piu' sul pulsante rotondo**:
     `TrackButtonProc` `:3768` ha solo `WM_LBUTTONDOWN` (cattura + cronologia
     armata o `ChannelCycle`) e `WM_LBUTTONUP` (rilascio), nessun `WM_TIMER`.
   - L'arresto in coda lampeggia: `UpdateChannelStrip` `:2568` mette `blink = 3`
     quando `StopPending(ch)`, e il colore lo sceglie il `TrackLedColor` verde;
     la lampeggiata del selettore armato ha la priorita'.
   - Il secondo click durante l'arresto lo chiude subito (era gia' cosi' per
     `Arresto: fine loop` / `fade`, `StopPending` + `ArmPhraseEnd`).
3. **Tutta la pista si pilota da tastiera** (richiesta: "il primo canale li ha
   mappati con 1qaz / il secondo 2wsx ... 8ik,").
   - `kTrackKeys[4][8]` `:3917` = righe `1..8`, `Q W E R T Y U I`,
     `A S D F G H J K`, `Z X C V B N M VK_OEM_COMMA`; colonna = pista,
     riga = azione (`kKeyCycle`, `kKeyStop`, `kKeyUndo`, `kKeyRedo`, `:3916`).
   - `TrackKeyFor` `:3925` scandaglia la tabella, `HandleTrackKey` `:3939`
     esegue: `VK_OEM_PLUS`/`VK_OEM_3`/`VK_ADD` chiamano `AddMixerChannel()` (le
     due posizioni fisiche su cui una tastiera US e una italiana mettono il `+`),
     un indice oltre
     `g_mixer.count` viene consumato senza effetto, e il bit 30 di `lParam`
     (ripetizione automatica) fa tornare `false` senza fare nulla, quindi tenere
     un tasto non ripete il comando.
   - I tasti si prendono nel ciclo dei messaggi di `WinMain` `:6096` prima di
     `TranslateMessage`/`DispatchMessage`, perche' la finestra principale non
     chiama `IsDialogMessage` e altrimenti il tasto finira' al controllo focalizzato.
     Filtro: `msg.message == WM_KEYDOWN && GetActiveWindow() == g_main`.
4. **La guida iniziale disegna la tastiera** (richiesta: "l'help screen ...
   dovrebbe contenere un disegno della tastiera con la mappatura tasti", e poi
   "quei tasti su una tastiera non sono in linea verticale sai?").
   - Passo 3 del testo riscritto: pulsante rotondo, `STOP` e "se lo tieni premuto
     due secondi, cancella la pista", e rimanda al disegno qui sotto.
   - `PaintSplashKeys` `:5547` disegna le quattro righe staggionate con
     `rowShift[4] = {0, 5, 8, 13}` unita' di tasto (`rx = kKeyGridX + pitch *
     rowShift[r] / 10`), quindi la colonna di una pista legge in diagonale come
     sulla tastiera vera; i tasti sono `RoundRect` con ombra `RGB(206,206,202)`
     e corpo bianco pen `RGB(150,150,148)`. `KeyNameFor` `:5532` minuscolizza le
     lettere, lascia le cifre e rende `VK_OEM_COMMA` come `,`.
   - Costanti `:263-270`: `kKeyCellW` 26, `kKeyCellH` 20, `kKeyGap` 3,
     `kKeyRowGap` 6, `kKeyLabelW` 96, `kSplashKeysHeight` 158.
   - `SplashNeededHeight` `:5609` misura i passi con `DT_CALCRECT` e aggiunge
     `kSplashKeysHeight + 70`; `ShowSplash` `:5720` crea la finestra, la allarga
     se serve, la limita a `SM_CYSCREEN - 20` e la ricentra sul main;
     `SplashProc` ha un `WM_SIZE` che riposiziona `OK` sul rect del client. Cosi'
     il disegno non puo' essere tagliato e nessun offset di pixel e' fisso.
5. **Test nuovi**: sezione 43 `la tastiera, una colonna di chiavi per ogni pista`
   in `tests/timing-test.cpp` (le 32 mappature, `P`/`9` non sono chiavi mixer,
   `1`/`2` avviano REC, `Q`/`W` fermano, la ripetizione non fa nulla, i tasti di
   una pista assente vengono consumati, `A` undo e `Z` redo) e il blocco tastiera
   in `tests/tempo-ui.ps1` sull'istanza 2. Risultati di questa sessione:
   `TUTTI I TEST PASSATI` e `112 OK / 0 FAIL`, `window: 840x717`.

## Fatto in questo giro (0.3.3, rilasciato)

1. **Il tempo esce dalle Opzioni audio**: BPM+TAP, `Beat`, `Misure del loop`,
   `Quantize`, `Count-in REC`/`PLAY` e le `Misure per canale` stanno in un
   pannello `Tempo sessione` della finestra principale, tra i pulsanti in alto e
   il mixer (`CreateTimingPanel` `src/main.cpp:1754`, `RefreshTimingControls`
   `:1859`, `ApplyTimingFromMain` `:2102`). Motivo: sono dati del progetto, non
   del driver.
   - Costanti nuove: `kTimingTop` 150, `kTimingHeight` 354 (`:165`),
     `kTimingLeft` 18, `kTimingPitch` 96, `kTimingSlotWidth` 88, `kGroupPitch` 48,
     `kGroupWidth` 44. Il pannello occupa la colonna di sinistra larga
     `kLeftWidth` 418 (`:187`); vedi punto 13 per la forma della finestra.
   - Le scelte si applicano su `CBN_SELCHANGE`/`CBN_EDITCHANGE` senza OK
     (`MainProc` `:5334`), i controlli di gruppo e la riga parametri sul
     `BN_CLICKED` (`:5345`, `:5352`) e `TAP` subito dopo (`TapTempo` `:1923`,
     chiamato `:5362`);
     `g_timingUiSyncInProgress` protegge dai loop di ripopolamento.
   - La griglia `Misure per canale` è fissa a otto slot (4 per riga) creata una
     volta; `RefreshTimingControls` mostra/nasconde combo e numerino
     (`IDC_ST_MEASURE_BASE + i`) secondo `g_mixer.count`, e viene richiamata da
     `AddMixerChannel`, `ImportProject` e `WinMain`.
   - `ApplyOptionsFromDialog` (`:2274`) ora fa solo audio: driver, ingresso,
     uscita, frequenza, buffer, refresh. Il dialogo è passato da 406x677 a
     406x429 (`OpenOptions` `:2336`).
   - Guida al primo avvio: passo 4 aggiornato a parlare del pannello **e** della
     riga `Parametri del canale`; la finestra della guida è salita a 420 px
     (`kSplashHeight` `src/main.cpp:197`) perché il testo in più usciva dal
     bordo inferiore (`PaintSplash` `:5081` misura ogni passo con `DT_CALCRECT`).
7. **Corretto lo slider di volume delle piste: il cursore non si disegnava**
   (segnalazione: "lo slider del volume dei canali è malforme, non appare, poi
   se ci clicco si"). `AddControl` (`src/main.cpp:1489`) accetta ora un
   `visible` opzionale; il trackbar di ogni striscia è creato **nascosto**,
   riceve `TBM_SETRANGE`/`TBM_SETPOS` e solo dopo viene mostrato
   (`CreateChannelControls` `src/main.cpp:2807`). Il master non aveva il
   difetto perché nasce mentre la finestra è ancora occulta.
   - La finestra principale ha `WS_CLIPCHILDREN` nello stile della finestra
     (`src/main.cpp:5490`): senza, il padre ridipingeva sopra i figli.
     Lo stile **di classe** non è possibile (la `CreateWindow` falliva e
     l'app usciva con codice 1).
   - `WS_CLIPCHILDREN` però non cancella i pixel di un figlio nascosto: per gli
     slot griglia senza pista ci pensa `InvalidateFreed`
     (`src/main.cpp:1848`, chiamato da `RefreshTimingControls` `:1859`), che
     invalida il rettangolo liberato in coordinate del padre.
8. **Avvio di gruppo come sull'RC-505** (`ALL START/STOP` + `Track:StartMode` +
   `Play:All Start` + `Play:Fade Time`):
   - `TUTTI AVVIA/STOP` (`IDC_BTN_ALL = 1009`, creato in `WM_CREATE`
     `src/main.cpp:5271`, gestito `:5387`) chiama `AllStartStop()` (`:3364`):
     se qualcosa suona o è posteggiato, ferma **tutte** le piste con
     `ChannelStop`; se sono tutte ferme avvia solo quelle con `allStart`.
     Ogni pista si posteggia sullo stesso confine di `Quantize`
     (`QuantizedStart` `:3044`), quindi parte insieme. Il pulsante è
     abilitato solo con lo streaming aperto (`UpdateToggleText` `:2021`).
   - Griglia `Avvio di gruppo`: otto `BS_AUTOCHECKBOX` (`IDC_CHK_ALL_BASE + i`)
     = `Play:All Start` della pista; una volta c'erano sotto anche otto
     `BS_PUSHLIKE` `N:IMM`/`N:FADE`, sostituiti dalla riga `Parametri del
     canale` di questo stesso giro (vedi punto 10).
   - `Fade` (`IDC_CMB_FADE = 2100`, combo `FillFadeTimeCombo` `:1703`) =
     `Play:Fade Time`: 1/2/4/8 misure, `g_fadeMeasures` (`:561`).
   - La dissolvenza non usa atomiche per campione: `MixerChannel::playFade` /
     `fadeStep` (`:382-383`) sono un livello fisso 16.16 (`kUnity = 1<<24`,
     `:151`) che `StartChannelMode` (`:3152`) arma a 0 con passo
     `kUnity / frames + 1` e che `OnBufferSwitch` (`:1126`, rampa `:1246-1267`)
     scala e porta a unity, spegnendo il passo quando arriva.
9. **Display di battuta/misura e tempo rimanente** (`Sys:Display` = `REMAIN`):
   - `IDC_ST_POSITION = 1010` (`WM_CREATE` `src/main.cpp:5282`) è la riga di
     testo sotto `Sessione`, aggiornata da `UpdatePosition()` (`:2549`) a ogni
     `WM_TIMER` (`:5304`, chiamata `:5314`).
   - Tre stati onesti: senza streaming `Streaming fermo: il conteggio parte con
     AVVIA`; a riposo la durata di una take nuova (`una nuova ripresa dura X s`,
     il minimo dei `TakeFrameLimit` delle piste ferme, o `premi REC su un canale
     per iniziare`); in marcia `Misura B di M, battuta P` + cosa fa ogni pista
     (`1: registra, chiude tra 3.20 s`, `2: si ferma tra 1.45 s`, `3: riproduce
     4.00 s`), con `g_posOrigin` (`:564`) che àncora il conteggio alla battuta
     del gruppo e va a 0 quando lo streaming si ferma.
   - `TimeLeftSeconds()` (`:2519`) è l'unica fonte dei secondi rimanenti:
     REC = `recLimitFrames - recPos`, PLAY/OVERDUB = `length - playPos`,
     posteggiato = `pendingAt - clock` o `stopAt - clock`, pista ferma = negativo.

10. **Parametri per pista come sull'RC-505** (`Track:StartMode`,
    `Track:StopMode`, `Track:Reverse`, `Track:One-Shot`): la riga `Parametri del
    canale` (`CreateTimingPanel` `:1822-1843`) sceglie la pista con otto pulsanti
    `1`..`8` (`IDC_TAB_CH_BASE = 2080`, `g_trackTab` `:558`) e sotto ha le sue
    quattro impostazioni: `Partenza` (`IDC_CMB_STARTMODE = 2120`,
    `FillStartModeCombo` `:1717`), `Arresto` (`2121`, `FillStopModeCombo` `:1728`),
    `Reverse` (`2122`) e `One shot` (`2123`).
    - I campi stanno in `MixerChannel`: `startMode` `:371`, `stopMode` `:376`,
      `reverse` `:377`, `oneShot` `:378`; `stopAt`/`fadingOut` (`:387-388`) sono
      l'arresto chiesto e non ancora raggiunto.
    - Il giro: `ChannelStop` (`:3326`) con `FADE OUT` arma `ArmDeferredStop`
      (`:3130`, durata `FadeFrames()` `:3083`) e con `FINE LOOP` arma
      `ArmPhraseEnd` (`:3100`) che fissa `stopAt` alla fine del giro; una seconda
      pressione ferma subito. `UpdateChannelStrip` (`:2392`) mostra `STOP ORA`
      (`:2421`) finché l'arresto è in attesa.
    - `reverse`/`oneShot` li legge il callback: `OnBufferSwitch` `:1232` legge il
      buffer dall'ultimo campione all'indietro, `:1237` e `:1285` tagliano su
      `stopAt` e spengono la pista quando ci arriva; `ChannelOverdub` (`:3390`)
      e `:1200` rifiutano l'overdub di una take in reverse o one-shot, e una
      one-shot che finisce va in PLAY invece che in OVERDUB.
    - Persistenza: `SaveTimingSettings` `:856-870` e `LoadTimingSettings`
      `:930-951` scrivono/leggono `Channel%dAllStart/StartMode/StopMode/Reverse/
      OneShot` con i valori fuori range riportati ai default; una striscia nuova
      riprende le sue preferenze in `CreateChannelControls` `:2812-2823`
      (`g_stopPref`/`g_reversePref`/`g_oneShotPref`).
    - `project.json` porta gli stessi campi (`ExportProject` `:3707`, `stopMode`
      `:3789`; `ImportProject` `:4195`, `:4410`).
11. **Il display in testo normale** (richiesta: "il display dell'RC-505 fa
    cacare a morte... possiamo avere un testo normale"): la terza riga di
    `IDC_ST_POSITION` elenca i parametri accesi scritti per nome invece delle
    pagine a cellanine — `reverse sul canale 2, one shot sul canale 2, partenza
    in dissolvenza sul canale 2`, singolare/plurale corretti, e
    `Nessun parametro attivo sui canali` quando sono tutti spenti
    (`UpdatePosition` `:2650-2682`, `AppendReadout` `:2509`). Il controllo sta su
    una banda sua: `kDisplayTop`/`kDisplayHeight` 48 px (`:174-175`), creato
    `:5282-5284` — vedi punto 13, perché condivideva la banda del master.
12. **Corretto un blocco della finestra** introdotto dalla riga parametri: gli
    otto selettori di pista erano `BS_AUTORADIOBUTTON | BS_PUSHLIKE`, e la classe
    radio di Windows passa da un fratello all'altro con
    `USER32!GetNextDlgTabItem` finché trova la fine del gruppo `WS_GROUP`; qui i
    gruppi non erano delimitati, quindi un clic (anche del mouse vero) lasciava
    il thread UI al 100% di CPU e la finestra non rispondeva più. Ora sono
    `BS_AUTOCHECKBOX | BS_PUSHLIKE` (`:1830-1832`) e l'esclusiva la mantiene
    `RefreshTimingControls` `:1876-1899`. Aggiungere `WS_GROUP` **non** bastava:
    provato e scartato.
13. **Finestra a due colonne** (richiesta: "l'interfaccia è malformata dove ti
    ho cerchiato in rosso... è il caso di mettere i vari canali in una colonna a
    destra?", e la scelta fra tre proposte: **colonna piste a destra**):
    - A sinistra resta la **sessione**: i quattro pulsanti in alto, `AVVIA`,
      `TUTTI AVVIA/STOP`, lo stato, il pannello `Tempo sessione`, l'etichetta
      `Sessione` (prima era `Mixer`, `WM_CREATE` `src/main.cpp:5275`), il display
      e la riga `Master`, tutto largo `kLeftWidth` 418 (`:187`).
    - A destra la **colonna piste**: le strisce sono impilate orizzontali a
      `kStripLeft` 430 (`:188`) partendo da `kStripTop` 10, e `Aggiungi canale`
      (`IDC_BTN_ADD_CH`) chiude la colonna sotto l'ultima (`:5299`, spostato da
      `LayoutMainWindow` `:2699`). Ogni controllo di `CreateChannelControls`
      prende ora `x = kStripLeft` e `y = kStripTop + idx * kRowHeight`
      (`:2809-2810`) invece di coordinate assolute.
    - **Banda del display separata da quella del master**: il testo di tre righe
      stava a `kTimingTop + kTimingHeight + 30` alto 52 px mentre il master
      cominciava a `+58`, quindi le parole disegnavano sopra lo slider — è
      l'area cerchiata. Ora `kDisplayTop`/`kDisplayHeight` (`:174-175`) e
      `kMasterTop = kDisplayTop + kDisplayHeight + 10` (`:176`).
    - **L'altezza è quella della colonna più alta**: `WindowHeightFor()`
      (`:2692`) prende il max fra `kLeftBottom` (`:191`, fine del master) e
      `kStripTop + n * kRowHeight + 40`; `LayoutMainWindow(n)` (`:2699`) muove
      `Aggiungi canale`, abilita/disabilita il pulsante a 8 piste e ridimensiona
      la finestra su `kWinWidth` 842 (`:190`).
    - Con 4 piste la finestra è **840x644** (prima 424x989); con 8 è ~786 px
      contro i ~1400 di prima, quindi `Aggiungi canale` resta sullo schermo.
    - La prima striscia nasce **prima** di `ShowWindow` (`WinMain`
      `src/main.cpp:5502-5503`): con il nuovo layout l'etichetta `Ch 1` era
      creata a finestra già dipinta e restava bianca (il controllo esisteva,
      `GetDlgItem` lo trovava al rettangolo giusto — era il figlio non ridipinto,
      lo stesso difetto del punto 7).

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
2. **`Misure del loop`: preferenza vs griglia** (`src/main.cpp:563-565`). Nuovo
   `g_loopLenPref` = cosa l'utente ha scelto (0 = AUTO, N = fisso);
   `g_gridMeasures` = la griglia viva, che può essere stata catturata da un take.
   - `ClearSessionGrid()` (`:665`) **ripristina il fisso** invece di azzerare:
     una lunghezza fissa è un'impostazione, non una griglia catturata.
   - `ClaimLoopGrid()` (`:676`) cattura in AUTO arrotondando per eccesso a un
     numero intero di misure (max `kMaxGridMeasures` = 32).
   - `RestoreSavedSettings()` ri-àncora il griglia fissa **dopo** che il rate del
     driver è reale (`g_loopRate` + `RecomputeSessionGrid`), perché il timing è
     stato caricato prima che il driver esistesse.
3. **`Measure` per canale**: `MixerChannel::measure` (`src/main.cpp:403`) con
   `kMeasureAuto` (-2) / `kMeasureFree` (-1) / 1…32, più `g_measurePref[]`
   (`:590`) che conserva il valore anche degli slot senza striscia.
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

> Nota sulle righe: `src/main.cpp` e' **7174 righe** sulla 0.4.0, `src/theme_paint.hpp`
> **757**. Gli ancore `:NNNN` **in grassetto** sono verificate sulla 0.4.0; le altre
> vengono dalla 0.3.9/0.3.8 e scivolano via via che si scende nel file (+2 nella
> zona delle costanti, ~+360 a meta', ~+487 in fondo perche' li' ci sono il blocco
> della levetta in decibel e la scala). Rileggi il sorgente prima di citarne una.

- **Il vestito sta fuori da `main.cpp`, in tre file** (`#include` a `:46-48`):
  `src/renoise_theme.hpp` (391 righe) e' il **modello**, nessuna Win32 dentro —
  `struct Palette` `:24` con gli 86 ruoli, `constexpr Palette kDefault` `:115`
  (i valori del kit: `button_back` #5B5B5B, `selected_button_back` #DA602D,
  `stand_by_selection_back` #646464, `tool_tip_back` #FFFFFF, `tool_tip_font`
  #414141), le funzioni di rilievo (`Scaled/Bevel/Edges/ButtonBevel/BodyBevel/
  Hover/Pressed/Disabled/Mix`), i font `kFont_standard` 10 px `:275`,
  `kCategorical[16]` `:347`, `kTrackColorRamp[]` `:379`. `src/theme.hpp` (86
  righe) e' la **tabella delle tute**: `struct ThemeSpec` `:30`, `kThemes[]`
  `:35` (Cenere, Notte, Morbido, Blu, Verde, Ambra, Rubino), `BuildPalette`
  che ricala solo le superfici e l'accento lasciando i rosso/ambra/verde dei LED
  alla palette di riferimento. `src/theme_paint.hpp` (**757 righe**) e' la **meta'
  GDI**: `kCaptionBand` 18 **:41** (la riga di DejaVu e' 16 px), `RBrush` **:51**,
  `EmbedFont` **:92** + `InitThemeFonts` **:114** + `FontOf` **:138**, i ruoli
  `kRoleLabel/Panel/Display/Control` **:33-36**, `RoleOf` **:175**,
  `SurfaceBehind` **:183**, `BackOf` **:199**, `TextOf` **:206**, `FillBevel`
  **:218**, `FillSunken` **:235**, `EnableDarkTitle` **:365** (unica chiamata DWM,
  `DWMWA_USE_IMMERSIVE_DARK_MODE` = 20), `RepaintTheme` **:376**, `ThemeColor`
  **:350** (`WM_CTLCOLOR*` di tutto), le sottoclassi `ThemeButtonProc` **:535**,
  `ThemeComboProc` **:581**, `ThemeTrackProc` **:683**.
- **Il blocco del meter**, `src/theme_paint.hpp:252-317`: i `constexpr` `kStripeDim`
  **0.25** / `kUnlitMix` 0.09 / `kBarThickness` 11 / `kStripePitch` 2 **:252-255**,
  `LevelFraction(float linearPeak)` **:257**, `MeterRamp(double f)` **:265** (verde
  `#00CC5E` fino a 0.42, ambra `#F2AD00` fino a 0.68, poi `vu_meter_back_clipped`
  `#FF1200`: il token di chiusura del kit, `vu_meter_meter_high` `#F00251`, ha 81 di
  blu e su 11 px legge viola), `VuBarDark()` **:278** (`surface_inset` sceso a 0.82
  = il `#222222` misurato della reference) e `PaintMeter(HDC, HWND, const RECT&,
  double level, double hold)` **:284**. **L'`HWND` del `PaintMeter` non e'
  decorativo**: il meter e' rigato e il fondo della striscia buca fra una riga e
  l'altra, quindi il colore viene da `SurfaceBehind(h)`, che trova il pannello
  guardando i fratelli e non duplicando il layout. La vecchia `PaintMeter` a quattro
  argomenti non esiste piu'; `tests/meter-render.cpp` crea un `STATIC` fuori schermo
  come superficie e chiama questa. Lettore: `MeterProc` in `src/main.cpp` **:3623**,
  che prende `g_meterVal[]`/`g_meterHold[]` **:3620-3621** (fila del thread UI,
  attacco istantaneo e decadimento sul timer dell'indicatore) e li passa gia' come
  `LevelFraction`.
- **Il blocco della levetta**, `src/theme_paint.hpp:325-350` e **:595-680**: i
  `constexpr` `kGripHit` 11 / `kGripAcross` 12 / `kGripAlong` 18 /
  `kChannelHigh` 6 / `kCapScale` 0.29 / `kGripTopScale` 1.05 / `kGripLowScale`
  0.965 `:325-331`, `GripCentre(int width, int pos, int lo, int hi)` **:336**,
  `PaintThemeTrack(HWND, HDC)` **:595** (chiamata dalla sottoclasse della trackbar
  `:695`), `struct FaderMark { int pos; char text[12]; }` **:657** e
  `PaintFaderScale(HWND, HDC, const RECT&, int lo, int hi, const FaderMark*, int)`
  **:659**. `GripCentre` **unica**: il disegno della manopola e la scala passano di
  qui, quindi il segno e la manopola non possono divergere. La **manopola non puo'
  essere chiesta a comctl32**: `TBM_GETTHUMBRECT`/`TBM_GETCHANNELRECT` restano senza
  risposta nel build che stiamo usando, quindi `PaintThemeTrack` prende la posizione
  con `TBM_GETPOS`, la corsa con `TBM_GETRANGE` (**sempre con un buffer, mai
  `lParam` nullo**) e posa la manopola con l'interno che il controllo usa per i
  click, `kGripHit`. `GripCentre` **non assume 0..100**: clampa la posizione fra
  `lo`/`hi` prima di mapparla, perche' una fuori range finirebbe oltre la fine della
  traccia.
- **Il blocco della levetta in decibel**, `src/main.cpp:3651-3735`: `FaderDbAt(int pos)`
  **:3658** (le ancore 10/-36, 40/-12, 60/-3, 80/0, 100/+3, lineari in decibel fra
  un'ancora e l'altra), `FaderGainAt(int pos)` **:3674** (sotto 10 i pixel sfumano
  a zero, **richiama se stesso** su 10 perche' `FaderDbAt(-36)` e zero non sono lo
  stesso numero), `FaderPosForGain(float)` **:3686** (scansione 0..100 del guadagno
  piu' vicino, usata dal `project.json`), `BuildFaderMarks(FaderMark*, int)`
  **:3701** (+3 / 0 dB / -3 / -12 / -36) e `FaderScaleProc` **:3713**, la sottoclasse
  della finestra di scala che prende l'indice da `GetDlgCtrlID(h) -
  IDC_CH_SCALE_BASE` **:3723**. Chi scrive il guadagno: `WM_HSCROLL` **:6939**,
  `ResetMixer` `FaderGainAt(80)` **:5414**, il progetto chiama
  `FaderPosForGain` sul master **:5786** e sulla pista **:5868**.
- **I palloncini** stanno in `src/main.cpp`: `TipWindow(owner)` **:1869** (una
  `tooltips_class32` per finestra proprietaria, proprieta' `kTipProperty`,
  `TTS_NOPREFIX|TTS_ALWAYSTIP`, `TTDT_INITIAL 250`, `TTDT_AUTOPOP 15000`,
  `TTM_SETMAXTIPWIDTH` 320, **nessun `TTM_SETTIP*COLOR`**: sulla comctl v5
  spengono la scritta, vedi `0.3.9`), `PopTips` **:1897**, `TakesMouse` **:1917**
  (sceglie `TTF_IDISHWND|TTF_SUBCLASS` contro il tool ancorato a un `RECT`),
  `FlushTips` **:1965** (i tool creati prima che la finestra fosse visibile
  restavano in `g_pendingTips`), `ApplyTheme` **:1817** che aggiorna le tute e
  lascia invariati i ruoli dei palloncini.
- ID (`enum : int` `:71-135`): i pulsanti della barra `IDC_BTN_OPTIONS`..
  `IDC_ST_POSITION` = 1001..1010 (`:72-81`), i controlli del pannello
  `IDC_EDIT_TEMPO = 2013` (`:95`, la casella di testo del BPM al posto della
  combo), `IDC_BTN_TAP` 2014, `IDC_CMB_BEAT` 2015, `IDC_CMB_LOOPLEN` 2016,
  `IDC_CMB_QUANTIZE` 2017, `IDC_CMB_CIN_REC` 2018, `IDC_CMB_CIN_PLAY` 2019,
  `IDC_CMB_MEASURE_BASE = 2020` con `IDC_ST_MEASURE_BASE = 2040` (`:96-103`), la
  griglia di gruppo `IDC_CHK_ALL_BASE = 2060` e la riga parametri
  `IDC_TAB_CH_BASE = 2080` (`:104-105`), `IDC_CMB_FADE = 2100` e la fila pista
  `IDC_CMB_STARTMODE`/`IDC_CMB_STOPMODE`/`IDC_CHK_REVERSE`/`IDC_CHK_ONESHOT`/
  `IDC_CHK_LOOPSYNC` = 2120..2124 (`:106-111`), il metronomo a scatto
  `IDC_BTN_METRONOME = 2130` (`:113`). Blocco striscia (**`:129-137`**):
  `IDC_CH_BTN_BASE` 3000, `IDC_CH_STOP_BASE` 3050, `IDC_CH_UNDO_BASE` 3060,
  `IDC_CH_SLIDER_BASE` 3200, **`IDC_CH_SCALE_BASE` 3250**, `IDC_CH_METER_BASE` 3600,
  `IDC_MASTER_METER` 3700, `IDC_MASTER_SLIDER` 3701, `IDC_CH_STATUS_BASE` 4200
  (`:119-126`), `IDC_CMB_RECACTION` 4401 (`:139-141`; il 4402 di `Fine: dub` e'
  **caduto con la casella**, vedi "Fatto in questo giro: il confine del giro").
  Le basi dei pulsanti tolti (3100/3300/3400/3500/3800/3900/4000/4100, il 3070 del
  redo, il **1005 di `Aggiungi canale`**, il **4400 del selettore `UNDO`** e il
  **4402 di `Fine: dub`**) non
  esistono piu': `tests/tempo-ui.ps1` e `tests/window-shot.ps1` verificano che
  1005, 4400 e 4402 siano assenti. **La scala prende 3250 e non 3300 perche' 3300 e' una
  di quelle basi retired**, e il censimento della sonda ("nessun altro controllo per
  canale") la prima volta ce l'ha fatta fallire con "rimasti: 3300".
- Classi di pittura (`:62-70`, **otto**): `kAppClass`, `kOptClass`,
  **`kMeterClass` `CindyLooperMeter`**, **`kFaderScaleClass`
  `CindyLooperFaderScale`** `:65`, `kBtnClass` `CindyLooperTrackBtn`,
  **`kStopClass` `CindyLooperStopBtn` e `kUndoClass` `CindyLooperUndoBtn`**, piu'
  `kSplashClass`. `WinMain` **:7070-7117** le registra in sequenza riciclando il
  `WNDCLASSA` precedente (`mc` per la scala, `bc` per stop e undo) e cambiando solo
  `lpfnWndProc`; `bc` ha **`hbrBackground = nullptr`**, il `WM_PAINT` possiede tutto
  il tasto. La classe del redo (`kHistClass`) non esiste piu'.
- Costanti: `kRates`/`kBeats` (`:136`/`:140`), `kTempoMin` (`:144`),
  `kMaxGridMeasures` (`:150`), `kStartImmediate` (`:153`), `kUnity` (`:166`),
  `kMaxMixerChannels` 8 (`:172`), `kMaxLoopSeconds` 30 (`:173`), layout
  `kTimingTop` 150 / `kTimingHeight` 432 (`:192-193`), `kDisplayTop`/
  `kDisplayHeight` 52 (`:202-203`), `kMasterTop` (`:204`), **la geometria della
  striscia e' derivata, non fissata (`:247-261`)**: `kStripGap` 6,
  `kStripBottomPad` 4, **`kRowHeight` = (`kLeftBottom` - `kStripTop` - pad) / 8 =
  89**, **`kFrameHeight` = 83**, **`kKeysCenter` = 52** e da li `kBtnTop`/
  `kStopTop`/`kUndoTop`/`kFaderTop`/**`kScaleTop` 63**/**`kScaleHeight` 20**/
  `kMeterTop`; `kRowWidth` 392 (`:206`),
  `kStripBandTop` 2 / `kStripBandHeight` 20 (`:215-216`),
  `kStripLeft` 430 / `kWinWidth` = 834 client (`:220-222`), `kLeftWidth` 418
  (`:219`), guida `kSplash*` (`:230-240`) + `kSplashSteps[]` (`:237`) +
  `kSplashNoteBody` (`:281`) + le costanti del disegno tastiera (`:288-292`,
  `rowShift[3] = {0, 5, 8}` in `PaintSplashKeys` `:6051`) + `kSplashKeysHeight`
  132 per tre righe (`:293`), **`kAppVersion` `0.4.0` (`:6035`)**, che
  `CMakeLists.txt:3` (`project(CindyLooper VERSION 0.4.0)`) deve tenere a paro.
  **Attenzione pero': `kAppVersion` e' l'unica versione che si vede** - nel titolo
  della finestra e nella guida - perche' nell'exe non c'e' nessuna risorsa
  `VERSIONINFO` (`app.rc` porta solo l'icona, e `Get-Item .VersionInfo` risponde
  vuoto). Nessuna prova GUI controlla la versione nel titolo, quindi il bump non
  fa fallire niente: lo si nota solo a occhio.
- Stato tempo: `g_tempo` (`:586`, `0.0` = non definito), `g_loopFrames` (`:593`),
  `g_loopRate` (`:594`), `g_loopLenPref` (`:597`), `g_countInRec`/`g_countInPlay`
  (`:601-602`), `g_streamFrames` (`:609`), `g_click` (`:624`),
  `g_measurePref[]` (`:630`), `g_startPref`/`g_allStartPref`/`g_stopPref`/
  `g_reversePref`/`g_oneShotPref`/`g_loopSyncPref` (`:634-642`), `g_trackTab`
  (`:643`), `g_blinkOn`/`g_blinkTimer` (`:649-650`, il timer 2 vive solo mentre
  qualcosa lampeggia), `g_fadeMeasures` (`:653`), `g_posOrigin` (`:656`), e dalla
  0.3.5 `g_groupStart`/`g_groupStartAt` (`:661-662`), che dicono a
  `StartChannelMode` che il frame lo ha gia deciso `GroupStartFrame`.
- Canale: `struct MixerChannel` (`:408`, buffer creato alla prima presa da
  `EnsureChannelBuffer` `:499`, quindi otto strisce costano zero finche' una pista
  non registra) con `recordPos` (`:412`) e `gridTake` (`:418`, la presa scritta dentro
  una griglia gia' esistente: decide `GridPlayPos` e il senso dell'arrotondamento),
  `measure`, `startMode`/`allStart`, `stopMode`/`reverse`/
  `oneShot`, la rampa `playFade`/`fadeStep`, `fadingOut`/`stopAt`,
  `pendingMode`/`pendingAt`, `undoStack` (`:472`, unico contenitore della
  cronologia) e i campi UI `frame`/`label`/`slider`/`meter`/`btn`/`stop`/`undo`/
  `status` + `led` (`:484`)/`blink` (`:485`, solo 3 = arresto in coda)/
  `undoReady` (`:489`).
- Griglia: `MeasureFrames` (`:666`, `0` senza BPM), `SessionMeasureFrames`
  (`:672`), `TempoDefined` (`:682`), `RoundTempo` (`:684`), `TempoText` (`:687`),
  `RecomputeSessionGrid` (`:706`), `ClearSessionGrid` (`:721`), `TakeMeasures`
  (`:745`), `ClaimLoopGrid` (`:756`), `GridOffsetAt` (`:790`) e `GridPlayPos`
  (`:804`) dalla 0.3.8, `ReleaseGridIfEmpty` (`:3539`).
- Pannello tempo: `TempoShapeOk` (`:1913`), `TempoValueOf` (`:1930`),
  `SyncTempoEdit` (`:1950`), `OnTempoEditChanged` (`:1966`), `CommitTempoEdit`
  (`:1986`), `SetTempoValue` (`:2013`), `TempoEditProc` (`:2035`, la subclass della
  casella), `FillBeatCombo` (`:2073`), `FillMeasureChoices` (`:2090`),
  `FillFadeTimeCombo` (`:2134`), `FillStartModeCombo` (`:2148`),
  `FillStopModeCombo` (`:2159`), `FillRecActionCombo` (`:2173`),
  `CreateTimingPanel` (`:2197`, la riga `Parametri del canale`), `InvalidateFreed`
  (`:2316`), `RefreshTimingControls` (`:2327`), `TapTempo` (`:2422`),
  `UpdateToggleText` (`:2520`), `ApplyTimingFromMain` (`:2592`).
- Display: `AppendReadout` (`:3036`), `TimeLeftSeconds` (`:3046`, che durante una
  presa ancorata conta i frame che mancano alla fine del loop),
  `UpdatePosition` (`:3076`).
- Layout/mixer/pittura: `WindowHeightFor` **:3597**, `LayoutMainWindow`
  **:3604**, **senza parametro**: ridimensiona la finestra su
  `WindowHeightFor(kMaxMixerChannels)`, perche' non c'e' piu' nessun pulsante da
  riposizionare sotto le strisce), `AddControl` (`:1767`), `UpdateChannelStrip`
  (`:2933`, LED e lampeggiata `:2947-2960` — resta solo il verde 3 dell'arresto in
  coda), `undoReady` del pulsante di pista `:2967-2968`, `UpdateChannelStrips`
  (`:2985`, che accende e spegne il timer 2 secondo `g_blinkTimer`),
  `CreateChannelControls` **:3791** — e li' **la scala e' una finestra propria**
  `:3887-3890` (`AddControl(..., kFaderScaleClass, ..., x + kFaderLeft, y +
  kScaleTop, kRowWidth - kFaderLeft - 8, kScaleHeight, IDC_CH_SCALE_BASE + idx,
  true, tip)`), **dentro il trackbar avrebbe rubato click alla manopola**;
  `BuildMixerChannels` **:3903** al posto di
  `AddMixerChannel`, `ResetMixer` **:5384** (libera `undoStack` di ogni pista e
  riporta la levetta all'unita' `FaderGainAt(80)` `:5414`);
  `WS_CLIPCHILDREN` sullo stile della finestra principale.
- Pittura dei pulsanti: `TrackButtonProc` (`:4185`, il tenuto che cancellava e'
  stato tolto; `WM_LBUTTONDOWN` = `ChannelCycle` della propria pista,
  `WM_LBUTTONUP` = rilascio, `WM_PAINT` = cerchio + LED con la lampeggiata
  `:4212-4220`), `StopButtonProc` (`:4262`, press = `ChannelStop`,
  `SetTimer(h,1,kHoldClearMs)`, 2 s = `ChannelClear`, glifo quadrato) e
  `UndoButtonProc` (`:4361`, press = `ChannelUndo` della propria pista, corpo
  scuro/chiaro secondo `undoReady` `:4386`) con `PaintUndoGlyph` (`:4331`).
  `TrackLedColor` (`:4175`).
- Tastiera: `kTrackKeys[3][8]` (`:4417`) con le righe `1..8`,
  `Q W E R T Y U I`, `A S D F G H J K` (`1qa`..`8ik`, colonna = pista,
  riga = azione `kKeyCycle`/`kKeyStop`/`kKeyUndo` `:4416`); `TrackKeyFor`
  (`:4424`) e `HandleTrackKey` (`:4439`); intercettazione nel ciclo dei messaggi
  di `WinMain` (`:6615`), prima di `TranslateMessage`, vincolata a
  `GetActiveWindow() == g_main`. La quarta riga (redo) e il `+` non ci sono piu'.
- Cronologia take: `struct TakeState` (`:398`, cap `kMaxHistoryBytes` `:176`) con
  `HistoryBytes` (`:3467`), `TrimHistory` (`:3476`), `BeginTakeHistory` (`:3486`)
  e `StepUndo` (`:3520`); `MixerChannel::undoStack` e' l'unico contenitore, non
  esiste piu' `redoStack`.
- Audio: `OnBufferSwitch` (`:1442`) con l'orologio `g_streamFrames`, il via
  posteggiato che scatta (e da 0.3.5 li' `playPos` torna a zero), l'ancoraggio del
  take alla griglia `:1501-1511` (riempimento muto + `gridTake`, con
  `GridOffsetAt` `:832`), la passata che scrive fino a `limit` `:1497-1522` e la
  chiusura sul confine `:1524-1546` — dove da questo giro decide `g_recAction`
  (`:689`), non un parametro per pista; il play reverse, il taglio su `stopAt`, la
  rampa `playFade`, la scadenza dell'arresto e il click del count-in stanno nella
  stessa funzione, piu' sotto; `EnsureAsioDrivers` (`:845`) che pubblica
  `asioDrivers`.
- Azioni canale: `EndOtherTakes` (`:3431`, chiusa con `GridPlayPos` `:3448`),
  `NextBoundary` (`:3562`),
  `QuantizedStart` (`:3582`), `AnythingPlaying` (`:3598`), `CancelPendingStart`
  (`:3613`), `FadeFrames` (`:3625`), `StopPending` (`:3635`), `ArmPhraseEnd`
  (`:3642`), `ArmDeferredStop` (`:3672`), `StartChannelMode` (`:3695`),
  `QuantizeTakeEnd` (`:3754`, con la guardia `:3766-3770` che non fa scendere il
  confine sotto il registrato), `SnapToLoopLength` (`:3786`), `TakeFrameLimit` (`:3844`), `ChannelRec`
  (`:3862`, chiusura `:3871-3879` e presa nuova `:3922-3926`), `ChannelPlay`
  (`:3934`), `ChannelStop` (`:3956`, che in registrazione azzera `gridTake` `:3981`), `GroupStartFrame` (`:3998`), `AllStartStop`
  (`:4015`), `ChannelOverdub` (`:4049`), `ChannelClear` (`:4078`),
  `ChannelUndo` (`:4107`), `ChannelCycle` (`:4136`), `InvalidateTrackButtons`
  (`:4165`). Non esistono piu' `ChannelRedo`, `ApplyArmedHistory`,
  `ToggleUndoArm`, `DisarmUndo` e `AddMixerChannel`: l'undo si fa solo dal
  pulsante della striscia o dalla riga `undo` della tastiera.
- Persistenza/progetto: `SaveTimingSettings` (`:1006`, chiavi per pista, **senza
  `Bpm`**), `LoadTimingSettings` (`:1077`), `ExportProject` (`:4643`), `ImportProject`
  (`:5138`) - li' `mute` del `project.json` viene ancora letto e rimesso in
  `ch.mute`, che e' l'unico modo in cui il valore puo arrivare adesso (la
  striscia non ha il pulsante), e le strisce ricostruite sono sempre otto. Il
  `project.json` non salva la fase: i frame muti davanti restano dentro il FLAC, per
  questo un progetto della 0.3.7 importato adesso porta la sua presa alla pressione.
- Opzioni/Splash: `ApplyOptionsFromDialog` (`:2804`), `OpenOptions` (`:2866`),
  `KeyNameFor` (`:6037`), `PaintSplashKeys` (`:6051`, tre righe: `rotondo`,
  `stop`, `undo`; `rowShift[3] = {0, 5, 8}` `:6055`), `SplashNeededHeight`
  (`:6114`), `PaintSplash` (`:6131`), `SplashProc` (`:6182`, `WM_SIZE` rimette
  `OK` sul rect del client), `ShowSplash` (`:6225`, si allarga da sola),
  `MainProc` (`:6269`, `WM_CREATE` `:6338` **senza** `Aggiungi canale` ne'
  selettore `UNDO`, `WM_TIMER` di lampeggiata `:6382`), `WinMain` (rettolo
  `WindowHeightFor(kMaxMixerChannels)` e `BuildMixerChannels()` `:6598` prima di
  `ShowWindow`).

## Test

- **Harness headless**: `tests/timing-test.cpp` (include `../src/main.cpp` con
  `#define WinMain ...`, driver finto, guida `OnBufferSwitch`). Eseguirlo con
  `powershell -NoProfile -ExecutionPolicy Bypass -File tests/run-timing-test.ps1`
  (compila con il g++ portatile in `work/tools`, poi lancia). **454 controlli
  verdi** (`TUTTI I TEST PASSATI`, 0 falliti) sull'albero corrente (confine del
  giro), **440 sulla 0.4.0 rilasciata**, 386 sulla 0.3.9,
  358 sulla 0.3.8,
  325 sulla 0.3.7 e 279 fino alla 0.3.6. **Attenzione per chi continua**: dal
  commit del vestito `103b015` questa prova non compilava piu' (`undefined
  reference to __imp_DwmSetWindowAttribute`) perche' `tests/run-timing-test.ps1`
  non passava `-ldwmapi`; sistemato in `751a183`, e i "358 verdi" che avevo
  scritto erano quindi la vecchia esecuzione. Copre: griglia dal primo
  take, cap sui successivi, `FINE REC` anticipato, `FREE`, misure per canale,
  quantize su misura/battuta, count-in REC e PLAY, TAP/tempo, cambio rate,
  undo multilivello, "una lunghezza fissa e un'impostazione, non una
  griglia", le sezioni 27-31 (`TUTTI` rispetta `All Start` e il confine di
  battuta, ferma una ripresa in corso, la rampa `FADE IN` primo frame `<0.01` /
  meta misura `0.20..0.30` / fine `~0.5` / `fadeStep` spento a unity, `IMM` a
  pieno subito, i secondi rimanenti) e le sezioni **nuove 32-36**: `Reverse`
  suona dall'ultimo campione, `One-Shot` chiude a fine giro e `PLAY` la
  riavvia, `Stop Mode IMMEDIATE` ferma sul clic, `LOOP END` completa la misura
  e una seconda pressione ferma subito (e l'attesa si cancella), `FADE OUT`
  scende sulla `Fade` (meta dissolvenza = meta livello, coda quasi silenziosa,
  rampa di nuovo a unity alla partenza successiva) e il modo e per pista: ch2
  si ferma, ch1 continua. Dalla 0.3.4 c'e la **sezione 43**
  `la tastiera, una colonna di chiavi per ogni pista`, riscritta nel 0.3.7 su tre
  righe: le 24
  `TrackKeyFor` (`1qa`..`8ik`), `P` e `9` che non sono chiavi mixer, `1`/`2`
  che avviano REC e `Q`/`W` che fermano, il `lParam` con il bit 30 che non deve
  fare nulla, i tasti di una pista inesistente consumati senza effetto, `A` =
  undo, e la fila `z x c v b n m ,` che non e' piu' chiave di niente perche' il
  ripristino non esiste. La sezione 6 (mute) e rimasta quella di prima perche il
  campo `mute` e il suo ripristino dall'import non sono cambiati.
  Dalla 0.3.5 ci sono le **sezioni 44 e 45** (`una pista fermata non puo ripartire
  fra due battute`, `[TUTTI] riporta ogni pista dall'inizio, sullo stesso frame`):
  44 ferma la pista 2 a meta misura e la rimette in coda — `pendingAt` cade sul
  confine della griglia (`(reenter - origin) % mf == 0`), l'uscita e ancora `0.4`
  nel frame prima e `0.7` su quello del confine (quindi la testa riparte dal
  campione 0 insieme all'altra), e un `OVERDUB` chiesto su una pista ferma aspetta
  allo stesso modo; 45 preme `TUTTI` due volte — la prima ferma tutto, la seconda
  le rimette giu **sulla stessa pressione** con `playPos` a zero e
  `g_posOrigin == groupPress`, e il primo frame suonato e la testa di entrambe.
  C'e anche il caso con `Quantize = MISURA` e `Count-in PLAY` attivo: le due piste
  si posteggiano sullo **stesso** frame, che e pure `g_countInUntil` e
  `g_posOrigin`, nell'attesa non esce nulla, e finita l'attesa partono insieme.
  La sezione 33 one-shot e stata riscritta: il riavvio di una one-shot in
  esecuzione ora aspetta il confine (`stopAt = rearm + mf`), prima partiva a meta
  giro e si fermava dopo una misura, giocandone meno di una. Dalla 0.3.6 c'e la
  **sezione 46** `il tasto undo della striscia segue la storia`: `undoReady` a 0
  sulla pista vuota, a 1 dopo la presa e dopo l'overdub, di nuovo 1 dopo un
  `ChannelUndo` che lascia altri take, a 0 mentre la pista registra (`IsRec`) e
  di nuovo 1 alla chiusura del take, a 0 dopo `ChannelClear` perche il cancellare
  non e annullabile, e su due piste `undoReady` indipendenti (scalata la ch2, la
  ch1 resta pronta). Dal 0.3.7 le sezioni 13, 16 e 42 sono riscritte senza
  ripristino: l'ultimo livello toglie anche il loop base, una pressione di troppo
  non muove niente, e la **sezione 42** `il tasto rotondo lampeggia per il solo
  arresto in coda` verifica che un undo non faccia lampeggiare niente (`blink`
  resta `0`, perche' l'undo si preme sul pulsante della striscia) e che `blink`
  vada a `3` solo con l'arresto in coda armato, per poi spegnersi quando il
  confine arriva. La **sezione 43** ha anche `la macchina ha otto piste, tutte
  gia' all'avvio`, la colonna `8 i k` che pilota l'ultima pista e `+`/`VK_ADD`/
  `VK_OEM_3` che non aggiungono nulla.
  Dalla 0.3.7 ci sono le **sezioni 47 e 48**. 47 `il metronomo a due toni sulla
  griglia`: spento di fabbrica e silenzioso, un click per battuta col `TI` piu'
  forte del `TA` a inizio misura, il count-in che ne suona quattro non otto, e il
  click che non sconfinare nella presa. 48 `la sessione
  parte senza BPM e il primo loop lo provvede` (33 controlli): `MeasureFrames()` a
  zero finche' il tempo non c'e', la griglia libera che suona la durata vera, il
  primo take che deduce 100.00 e 148.13 conservando i frame esatti della presa, le
  misure del canale nel calcolo, `TAP` che ha precedenza solo su una sessione
  ancora senza tempo, i BPM fuori 40-250 rifiutati e la casella svuotata che
  ridà la griglia di prima.
  Dalla 0.3.8 c'e la **sezione 49** `il buffer di ogni pista inizia con la misura,
  non col tasto` (28 controlli), che e' il suo caso raccontato: una misura di
  batteria, `REC` premuto meta' misura e 1000 frame di basso, `FINE REC`. Misura
  `recordPos` a 4801 (il tratto scorso resta muto davanti), `Data(1)[4800]` = nota e
  `Data(1)[0]` = 0, `playPos` a 5800 alla chiusura, un `Tap` di una misura col basso
  che rientra esattamente sul `3` e ci resta dopo `[TUTTI STOP]` + `[TUTTI AVVIA]`;
  piu la presa sul confine (nessun silenzio), la pista `loopSync` OFF che registra
  dalla pressione, la chiusura automatica sulla griglia e la griglia da due misure
  che non perde la nota. **Sull'albero prima della correzione questa sezione dava 10
  `FAIL`**; due prove in negativo hanno verificato che le guardie servano: con la
  guardia sull'arrotondamento disattivata i fallimenti sono 2 ("la nota e' ancora al
  suo posto", "la fine della nota non e' tagliata dal beat"), riempiendo di silenzio
  tutto il range arrotondato invece del solo tratto oltre `len` diventano 7.
- **Dal 0.4.0 la sezione 50 `la striscia veste il kit: colore, righe e decibel`**
  (428 -> **440** controlli). Non si fida dei nomi, misura i pixel:
  `PaintMeter`/`PaintThemeTrack` vengono chiamate **dentro un `HDC` di memoria
  266x22** con uno `STATIC` `WS_POPUP` fuori schermo come proprietario (serve
  perche' il `PaintMeter` vuole `h` per `SurfaceBehind`, e senza una finestra vera
  `GetParent` risponderebbe vuoto e il fondo sarebbe un altro colore). Lì dentro
  chiede: **11 righe di barra e nessuna cornice** sopra il fondo della striscia,
  il periodo delle righe **2 px**, la banda di picco **2 px** `#DE622F` quando
  `hold > level`, l'ultima colonna accesa `#FF1200` sopra `Scaled(..., 0.25)`, e la
  colonna di coda **non dipinta** sul segmento spento. Poi la **levetta vera**: una
  `msctls_trackbar32` figlia (con `InitCommonControlsEx`, range 0..100, posizione
  80) e si controlla che il pollice cada a **206**, che sia **18x12**, che il canale
  verde sia **6 righe** `#2A905E` e che la riga di bordo sia `#161616` — cioe' che
  `GripCentre` e il disegno non divergano dal controllo che il mouse colpisce.
  I colori del vestito: `#222222` del canale, `#303030` dello spento, ambra
  `#F2A900` entro 6, la riga scura del giallo `3C2B00`, manopola `#5B5B5B` con il
  tappo `#1A1A1A` e il corpo che scende a `#5E`/`#58`. **La rampa senza viola** e'
  verificato spazzolando `f` da 0 a 1 e pretendendo che il blu **non superi mai** il
  verde (`c.b > c.g` falso a ogni campione), con partenza verde e arrivo rosso: e'
  il test che la correzione "non viola" lascia dietro di se. Infine la **verita' dei segni**: per ogni mark stampato
  ricalcola `20*log10(FaderGainAt(pos))` e pretende il decimale scritto (`+3`,
  `0 dB`, `-3`, `-12`, `-36`), `FaderGainAt(80) == 1.0f`, `FaderGainAt(0) == 0`,
  `+3 dB` = 1.4125, monotonia su tutta la corsa, `FaderPosForGain(FaderGainAt(p))
  == p` per 10..100 (andata e ritorno, cosi' un `project.json` non scivola), 0.8 ->
  il punto piu' vicino, e i segni che **scendono** verso sinistra (l'asserzione era
  scritta al contrario e dava 3 FAIL).
- **Dal giro "confine del giro" la sezione 51 `premere REC un istante prima della
  fine del giro`** (440 -> **454** controlli). Costruisce la sua prova sui numeri
  del difetto, non sulla lunghezza dichiarata: griglia da due misure, `REC` a
  **-100** frame dal confine, poi **4900** frame suonati con `0.7`. Chiede
  `NonZero(1, 0, grid) == 4900` — la conta dei campioni davvero scritti, perche'
  `LenOf` diceva 19200 anche quando il buffer ne conteneva 100 — piu' `IsDub`, la
  coda (`Data[grid-1]`) e la testa (`Data[0]`) scritte, e che `FINE REC` staccata
  dopo chiuda in `PLAY` senza perdere nulla. Poi il caso **1 frame** di anticipo
  (4801 suonati, 4801 dentro) e il ramo opposto di `Azione Rec` (`REC->PLAY`: 100
  campioni su 4900, perche' quello e' il suo lavoro). La sezione 12 non tocca piu'
  `endMode` (sparito) ma `g_recAction` in entrambe le direzioni; le sezioni 2 e 17
  dicono "arrivata alla griglia ripassa in OVERDUB, la pressione dopo chiude in
  PLAY"; `Record()` dell'harness aggiunge quella seconda pressione, altrimenti le
  sezioni che volevano un loop finito in mano resterebbero con una presa aperta.
  **Verifica in negativo, eseguita**: riscrivendo il confine come stava prima
  (`const bool dub = false`, cio' che `endMode{0}` produceva di fabbrica) la
  sezione 51 dava **7 controlli rossi su 13**, e `NonZero` misurava 100 campioni su
  4900 (1 su 4801 nel caso dell'unico frame) mentre `LenOf` rispondeva comunque
  19200: e' la prova che l'assertione vera e la conta dei campioni, non la
  lunghezza. In tutto l'harness su quell'albero segnava 13 fallimenti.
- **Prova "le opzioni non fanno piu cadere l'app"**: `powershell -File
  tests/options-alive-probe.ps1` -> `alive after start: True`,
  `title: CindyLooper 0.4.2`, `alive after options: True` (rieseguita sul 2026-12-15
  prima del tag). Il numero che la sonda stampa dopo `options:` **e' l'handle della
  finestra**, non una misura: cambia a ogni avvio, va letto solo come "non nullo,
  quindi il pannello Opzioni si apre".
- **Prova del timing dalla UI**: `powershell -File tests/tempo-ui.ps1` — **199
  esiti `OK`, 0 falliti** (`==> tempo panel: tutto ok`, finestra `840x755`)
  sull'albero corrente. Dal 0.3.7 la prova digita nella casella `IDC_EDIT_TEMPO`
  (2013) e legge i due decimali, controlla che i controlli legati alle battute
  siano spenti finche' il BPM non c'e', e che **le piste siano otto all'avvio** con
  gli id 1005 (`Aggiungi canale`) e 4400 (selettore `UNDO`) assenti. **Legge il
  testo della casella con UI Automation** (`W4::Name`,
  prima `ValuePattern` poi `Current.Name`): `GetWindowText` su un EDIT di un altro
  processo restituisce vuoto, e il `Current.Name` nudo risponde con l'etichetta
  `Tempo (BPM):`; per lo stesso motivo la sonda non puo tenere il caret, quindi i
  casi del filtro partono da casella vuota e usano prefissi che restano invalidi.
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
  Due note: **le otto piste ci sono senza premere niente**, prima e dopo il
  riavvio (`riavvio: otto piste senza aggiungere niente`), quindi le impostazioni
  di ch2 si vedono subito; da un processo esterno **non** si puo scrivere nel campo
  edit di una combo (si seleziona dalla lista e si notifica `CBN_SELCHANGE`),
  mentre per i pulsanti funziona `BM_CLICK` — ed e proprio un `BM_CLICK` sul
  selettore di pista che ha fatto uscire il blocco del punto 12.
  Dalla 0.3.4 la stessa prova controlla anche la striscia nuova: per ogni canale
  il pulsante `CindyLooperTrackBtn` (`3000+i`) **e** il `CindyLooperStopBtn`
  (`3050+i`) con il readout `Traccia vuota` (`4200+i`), e che le vecchie basi
  3100/3300/3400/3500/3800/3900/4000/4100 non esistano piu. Dalla 0.3.6 la
  stessa riga controlla il `CindyLooperUndoBtn` (`3060+i`), che sta a destra
  dello stop e prima della levetta (confronta i centri x dei controlli, non
  pixel fissi), che stia sull'asse verticale della levetta, che il suo corpo
  sia chiaro `RGB(205,207,212)` sulla pista vuota, e che **l'id 3070 non esista
  di nuovo**: il redo sulla striscia e' stato tolto. **Dal 0.4.0 la lista dei nove
  id retired (`tests/tempo-ui.ps1:305`) ha fatto il suo lavoro**: la finestra della
  scala in decibel era nata su `3300` e la prova ha risposto `rimasti: 3300`, quindi
  la base e' spostata a **`IDC_CH_SCALE_BASE` 3250** (3250..3257, libera) e la sonda
  non e' stata allentata. Dal 0.3.7 controlla anche
  l'assenza di 1005 e 4400 e che la griglia `Misure per canale` mostri tutti e otto
  gli slot (`2027` compreso). In coda c'e il
  blocco tastiera, fatto sull'istanza 2 perche' li' la finestra e' gia' pulita:
  `before -eq 8` (otto piste prima di toccare i tasti), le colonne `1qa`..`8ik`
  che muovono la pista giusta, e `+`/`p` che **non** aggiungono nulla perche' non
  c'e' piu' niente da aggiungere.
  Due correzioni di **sonda**, non dell'app: i cinque click di `TAP` ora sono
  ancorati a scadenze assolute (`$tap0 = Get-Date` + `Start-Sleep`) perche il
  ritmo reale usciva 108.9 BPM con i `Sleep(500)` sincroni che sommano il tempo
  degli handler, e ora legge 119.1; la cancellazione di `[Timing]` dall'ini
  usava `WritePrivateProfileStringW(section, $null, $null, path)`, che in
  PowerShell diventa una stringa vuota e **non cancella niente** (l'ini derivava
  di run in run e le asserzioni "di fabbrica" erano false) - serve
  `[NullString]::Value`.
  Salva `tests/out/timing-panel.png` (840x755) e
  `tests/out/tempo-ui.log`.
- **Bonifica dell'exe** (prima che una zip vada da qualche parte): `powershell
  -File tests/leak-check.ps1` e `... -Path work\dist\<zip>` — cerca nome utente,
  `C:\Users`, `\AppData`, `\Documents\Qoder`, `.pdb`, share e host GitHub nei
  byte CP1252 del file. Sull'exe di questa release: `==> nessuna perdita`. **Dal
  vestito il pattern degli share aveva bisogno di una forma verosimile**
  (`\\\\[a-z0-9_.-]{3,}\\[a-z0-9_$][a-z0-9_$.-]+`): i font DejaVu sono RCDATA
  dentro l'exe e il programma TrueType di una glifo contiene sequenze come
  `\NN\\NN\q`, che il pattern vecchio leggeva come `\\NN\q` e faceva fallire la
  guardia su un falso positivo. Copertura riverificata su un file sentinella:
  `\\nas01\share\a.txt` e `\\DESKTOP-AB\c$` vengono ancora segnalati, e i nomi
  veri di questa macchina restano presi dai pattern letterali (`nas\`, nome del PC).
- **Prova dei palloncini**: `powershell -File tests/tooltip-ui.ps1` — **55 esiti
  `OK`, 0 falliti** (`==> tooltip: tutto ok`) sull'exe di questa release. Muove il
  puntatore vero (il palloncino nasce dai messaggi del mouse, non da un comando
  spedito a mano), posa la punta al centro del controllo e la lascia ferma, e prima
  di ogni prova controlla con `WindowFromPoint` che il punto sia proprio li': se
  sopra c'e' un'altra finestra la prova e' `FAIL`, non un silenzio. Dalla 0.3.9 non
  si fida piu' della sola stringa: `Get-TipPaint` misura la superficie del
  palloncino con `PrintWindow(hwnd, dc, 2)` e pretende nota chiara con scritta
  scura (`dipinto=chiari/scuri/letti`), perche' e' esattamente il difetto che era
  passato con un "55 OK". **I fallimenti `@fuori` sono della sonda**, non
  dell'app: capitano quando il mouse di chi prova si mescola ai movimenti della
  prova, e spariscono rilanciandola da sola.
- **Perche' i palloncini non hanno colori propri**: `tests/tooltip-colour-probe.cpp`
  (tracciato, si compila con il g++ di `work/tools` e va lanciato da un terminale)
  e' la misura che ha chiuso la discussione: con i colori di default la nota esce
  chiara e leggibile, con `TTM_SETTIPBKCOLOR`/`TTM_SETTIPTEXTCOLOR` resta un
  rettangolo piatto 107,107,107 senza una riga di testo.
- **Prova del testo centrato nella fascia**: `powershell -File
  tests/readout-centre.ps1` — **8 `OK`** (`==> scritte di stato centrate`), stampa
  `riquadro 20 px, testo righe 5-14, sopra 5 sotto 5` per ogni pista. Scansiona le
  righe della superficie del `STATIC` di stato (`4200+i`) presa con `PrintWindow`,
  quindi non ha pixel fissi e segue il layout.
- **Prova del riempimento della colonna**: `powershell -File
  tests/strip-fill.ps1` — stampa il `pitch` fra le righe e dove finisce l'ultima
  levetta: `pitch=89` su tutte e otto e `ultima levetta finisce a 722 su client
  726: sotto restano 4 px` (prima erano ~200). E' la misura dietro "non rimanga il
  vuoto sotto il canale 8". **Dal 0.4.0 stampa anche la fascia della scala** (`scala
  {top}-{bottom}` per ogni pista, finestra `3250+i`) e **fallisce se la scala di Ch 8
  esce dal client**: `OK la scala di Ch 8 sta dentro il client, che finisce a 752:
  sopra restano 10 px`. Misura con `ClientToScreen`, non con l'altezza del controllo:
  i pixel della finestra sono relativi alla finestra, il client no, e il confronto
  diretto dava un falso "sta fuori".
- **Audit di sovrapposizione**: `tests/out/layout-audit.ps1` (sonda volante, non
  tracciata) elenca i figli della finestra principale e stampa le coppie che si
  toccano e ogni testo piu' largo del suo controllo: sull'exe di questa release
  **nessuna sovrapposizione** su 140 controlli, e l'unica scritta piu' larga del
  controllo e' il readout del display, che pero' il programma si wrap-pinge da
  solo su tre righe.
- **Cattura dallo schermo** (l'unica che vede i pixel veri): `powershell -File
  tests/window-shot.ps1` — **senza piu' il parametro `-Channels`**, perche' non c'e'
  niente da aggiungere: apre il programma e basta. Salva `tests/out/main-screen.png`
  e `tests/out/sliders-zoom.png`. Lo zoom non usa una coordinata fissa:
  `Shot::LeftOf`/`Shot::TopOf` chiedono a `GetDlgItem` + `GetWindowRect` dove sta
  il primo fader di pista (`IDC_CH_SLIDER_BASE = 3200`) e il ritaglio parte da
  li, quindi segue il layout; l'ultima prova stampa `colonna piste a (551,63)`.
  Ultima prova: `piste all'avvio: 8` con `slot1..slot8=True`, e per ognuna il
  pulsante rotondo (`IDC_CH_BTN_BASE + i`), il `STOP` (`IDC_CH_STOP_BASE + i`),
  l'`UNDO` (`IDC_CH_UNDO_BASE + i`), la levetta e il readout `Traccia vuota`; a
  sinistra `Avvio di gruppo`, `Parametri del canale` e le tre righe di display
  sopra `Master`, senza sovrapposizioni, e **sotto l'ultima striscia non c'e' piu'
  nessun pulsante** (la prova fallisce se 1005 o 4400 esistono). La finestra e'
  ora `840x755` (`kLeftBottom` 726 di client + titolo), percio' lo script non tocca l'ini.
- **Screenshot guida**: `tests/splash-shot.ps1` -> `tests/out/splash.png`
  (nasconde l'ini per simulare il primo avvio, verifica `Ho capito` e `?`, e
  **rimette a posto l'ini**); l'ultima prova mostra i tre passi, il disegno della
  tastiera a **tre righe** (`rotondo`, `stop`, `undo` + la nota "Otto piste, tutte
  gia' pronte quando il programma si apre.") e la nota
  versione senza tagli, perche' `ShowSplash` allarga la
  finestra con `SplashNeededHeight`. Output in `tests/out/` (ignorato da git).
- **Artifact della release**: `scripts/make-zip.ps1 -Version 0.4.2` mette nello zip solo
  `cindylooper.exe` e `README.md`, **mai** `cindylooper.ini`, quindi niente
  percorsi della macchina di build. Lo zip di questa release ha due voci
  (`cindylooper-0.4.2-win64\cindylooper.exe` 3183900 byte (sha256
  `95c003bf8e8bbfd8a444f440c16fe2312b36026efd894aab3ecd6cd12131c30e`) e
  `...\README.md` 61765), 1341814 byte totale; `cmp` conferma che le due copie
  stagionate sono identiche a `bin/cindylooper.exe` e alla `README.md` committata.
  **Le voci sono scritte con `\\`** (e' cosi' da sempre, `unzip` di git-bash se ne
  lamenta e vuole `-d`); non e' cambiato niente questo giro.
  Verifica sul binario rilasciato (`tests/leak-check.ps1`, eseguito tre volte: exe,
  `README.md` e lo zip con `-Path`):
  nessuna stringa `labor`, `Users`, `.pdb`, `server` o `winlibs` (`grep -ac`
  sull'exe: 0 per ognuno, controllati anche `5f34fc80`, `Qoder`, `Documents`, `NAS`)
  e import limitato alle DLL di sistema
  (`WININET`, `WINMM`, `MFPlat`, `MFReadWrite`, `ole32`, `SHELL32`, `GDI32`,
  `USER32`, `COMCTL32`, `ADVAPI32`, `KERNEL32` + le `api-ms-win-crt-*`).
- **Aggiornamento automatico**: `StartUpdateCheck` (**:6447**) confronta il tag di
  `releases/latest` con `kAppVersion` (`UpdateCheckThread` **:6417**), quindi un
  0.3.x gia' installato chiede l'aggiornamento **solo dopo** che la release nuova
  esiste su GitHub — ed esiste da questo giro (`releases/latest` risponde `v0.4.2`,
  verificato con `curl` dopo la pubblicazione). Fino al 2026-12-09
  rispondeva ancora `v0.3.3`, e per questo le build locali non venivano offerte a
  nessuno. `ParseRelease` (**:6189**) prende l'asset
  `.zip` con `win64` nel nome e, se GitHub espone il `digest`, l'installazione
  verifica lo SHA-256 prima di sostituire il file.
- **Pubblicazione**: `scripts/publish-release.ps1 -Version 0.4.2 -BodyFile
  work/dist/release-notes-0.4.2.md` legge lo slug dal remote git, prende il
  token dal credential helper di git **in memoria** (mai stampato o salvato) e
  fa i due chiamati REST che su questa macchina `gh` non puo fare: crea la
  release sul tag gia' spinto e carica lo zip come asset. Fa parte dell'HRCR,
  perche' le release sono il modo in cui prova le build sugli altri PC.
  Il corpo delle note dice per primo che l'interfaccia non sfarfalla piu' e che non
  cambia niente di audio, perche' e' la domanda da cui il giro e' nato. La correzione
  che rende possibile il corpo accentato sta in `Fatto in questo giro (0.4.0)`.
  Esito di questo giro: `main` e il tag `v0.4.2` su origin, release `v0.4.2` id
  `483584194`, asset `cindylooper-0.4.2-win64.zip` da 1341814 byte, `digest` di
  GitHub `sha256:f339ee56da34c8c9e7dab1d951c7221168cea0e09021baa2817b07a502e53dc0`
  uguale allo sha256 locale **e** a quello della copia riscaricata (`curl` + `cmp`:
  1341814 byte identici).

## Semantica da non rompere

- **Si dipinge fuori schermo, e lo stile composito non deve tornare.** Le nove
  finestre dipinte a mano passano da `th::Offscreen` (`src/theme_paint.hpp:221`) e
  presentano il client con un solo `BitBlt`; `dc()` ricade sull'HDC della finestra se
  il bitmap non si crea. Le tre caselle della colonna di sessione sono la classe
  **`CindyLooperReadout`** (`src/main.cpp:3595`), non `STATIC`: un `STATIC` che
  cambia testo cancella il rettangolo e riscrive, e quello e' il lampo. Resta `STATIC`
  cio' che non cambia mai (i titoli `Sessione`/`Master`) e cio' che cambia solo a stato
  reale (le etichette delle strisce).
  **`WS_EX_COMPOSITED` sulla principale e' stato provato ed e'
  sbagliato**: a schermo le figlie smettono di dipingere (strisce grigie vuote) e le
  prove pixel diventano cieche per lo stesso motivo. Se un domani serve di nuovo il
  compositor, la strada e' catturare dal video reale, non accecare `PrintWindow`.
- **Il confine del giro e' una porta, governata da `Azione Rec`.** Una pista in REC
  che arriva a `limit` (griglia o `Measure` che sia) passa a OVERDUB con
  `kRecActionOverdub` — il valore di fabbrica dell'unita', p.15 e p.30 — e a PLAY
  solo con `kRecActionPlay`; `reverse`/`one shot` vanno a PLAY perche' non si
  overdubbano. **Non esiste e non deve tornare un secondo parametro per pista**
  (`MixerChannel::endMode`, la casella `Fine: dub`, il campo `endOfLoop` di
  `project.json`): era la copia locale di una regola che sulla macchina e' unica,
  e il suo default `0` era il motivo per cui un `REC` premato un attimo prima del
  confine perdeva tutto quello che veniva dopo. La durata della presa resta il
  giro: `limit` continua a essere il cap, cio' che cambia e che la scrittura
  riprende dal campione 0 invece di fermarsi.
- **Il vestito porta numeri, non refurtiva**: nell'exe non finisce **nessun bitmap
  dello skin** del programma di riferimento, **nessuna stringa del suo file di
  configurazione** e **nessun nome di marchio** in interfaccia ("no assolutamente
  non copiare le icone"). Dal kit vengono solo valori di colore, metriche e regole
  di composizione. Se una modifica futura vuole un'icona, la si disegna.
- **Il font e' dentro l'exe**, non installato: RCDATA 130..132 +
  `AddFontMemResourceEx`, con il ripiego sul carattere di sistema se una faccia
  non si carica intera. Le misure della UI sono pensate su DejaVu a 10 px con
  **riga da 16 px**: chi cambia carattere deve rimisurare `tmHeight`, non
  supporre.
- **Mai piu' `TTM_SETTIPBKCOLOR`/`TTM_SETTIPTEXTCOLOR`** finche' l'app non avra' un
  manifest con comctl32 v6: sulla v5 di default spengono la scritta del palloncino
  (misurato in `tests/tooltip-colour-probe.cpp`).
- **L'accento arancione vale solo per cio' che e' attivo/selezionato**, il verde
  per un valore toccato e il rosso per l'incollamento: non sono colori decorativi
  da spostare a piacere, perche' chi prova legge lo stato dal colore. Le tute
  cambiano superfici e accento, **mai** il rosso/ambra/verde dei LED di pista.
- **Il passo delle strisce e' derivato dall'altezza della colonna di sessione**
  (`kRowHeight` da `kLeftBottom`), non un numero fisso: rimettere 64 a mano
  riporterebbe il vuoto sotto Ch 8. Se si cambia l'altezza del pannello o del
  display, il pitch e `WindowHeightFor` si aggiornano da soli.
- **La posizione della levetta e' una lettura in decibel, non una frazione.**
  `WM_HSCROLL` **:6939** chiama `FaderGainAt(Clamp(pos,0,100))`; rimettere `pos/100`
  vorrebbe dire rimettere una scala che mente, e la prova dei segni (che ricalcola
  `20*log10` di cio' che il codice fa davvero) lo becchera'. Le ancore sono
  **100→+3, 80→0, 60→-3, 40→-12, 10→-36, 0→silenzio** perche' sono quelle stampate
  sotto la levetta: cambiarle senza cambiare `BuildFaderMarks` e' il modo piu'
  veloce di rompere questo contratto.
- **`project.json` continua a salvare il moltiplicatore lineare, non la posizione**:
  `FaderPosForGain` fa una scansione 0..100 e prende il guadagno piu' vicino. Se si
  mettesse la posizione, ogni progetto della 0.3.x cambierebbe di suono da solo (uno
  0.8, che allora voleva dire "80%", oggi significherebbe +3 dB). Un 0.8 di prima
  riparte da **67**, cioe' 0.798.
- **Il livello di partenza e' 0 dB, non la fine della corsa**: `ResetMixer`
  `:5414` mette `FaderGainAt(80)` e il `Master` nasce all'**80**, non al 100. A +3
  la sessione partirebbe gia' piu' calda del segnale; "semplificare" portando tutto
  a 100 e' esattamente l'errore che la 0.3.x faceva col 0.8.
- **Il `PaintMeter` vuole l'`HWND`**: cinque argomenti, perche' il meter e' rigato e
  fra una riga e l'altra buca il fondo della striscia, che si chiede con
  `SurfaceBehind(h)` guardando i fratelli. Un valore passato a mano (il grigio del
  pannello) rende bene su una striscia e male sul `Master`, che sta su un'altra
  superficie.
- **La rampa finisce su `vu_meter_back_clipped` `#FF1200` e non torna su
  `vu_meter_meter_high` `#F00251`**: "i vu meter i colori vanno da verde a rosso.
  non viola". Il token di chiusura del kit porta 81 di blu e su una barra da 11 px
  legge viola; la prova spazzola `f` da 0 a 1 e fallisce se il blu supera il verde.
- **`kStripeDim` 0.25 annerisce solo le righe accese.** Sulle spente il canale resta
  `VuBarDark()` (`#222222`), perche' scurire anche il segmento non raggiunto rende
  il meter spento indistinguibile dalla cornice.
- **La scala e' una finestra propria `IDC_CH_SCALE_BASE` 3250, non parte del
  trackbar**: dentro al trackbar si prenderebbe i click della manopola. E **non puo'
  stare su 3300**, che e' un id retired controllato dalla censura di
  `tests/tempo-ui.ps1`.
- **Il segno e la manopola devono cadere sullo stesso pixel**: entrambi passano da
  `GripCentre(width, pos, lo, hi)`. Chi disegna la levetta senza chiedere a
  comctl32 (quei messaggi restano senza risposta nel build corrente) deve tenere il
  `kGripHit` del colpo, sennò la manopola si sposta dove il mouse non arriva.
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
- Le piste marcate `All Start` partono da **una decisione sola**: `GroupStartFrame`
  calcola un frame unico e `g_groupStart` lo impone a ogni `StartChannelMode` del
  giro. Riquantizzare pista per pista mette la seconda una misura dopo la prima,
  perche dal secondo canale in poi `AnythingPlaying()` e vero.
- Un via che riporta la testa al campione 0 (**`PLAY`**, o `OVERDUB` su pista
  ferma) su una sessione gia in esecuzione va **sempre** sul confine, anche con
  `Quantize = REC END`: due piste che partono fra due battute non si rimettono in
  tempo da sole. `REC` e l'`OVERDUB` che nasce dalla chiusura di una take restano
  sulla pressione (la prima e la presa che fa il tempo, il secondo non sposta la
  testa). Non "semplificare" riportando tutto a `at = 0`.
- `NextBoundary` si conta da `g_posOrigin`, **mai** da `g_streamFrames` diretto:
  l'orologio della scheda avanza anche nel silenzio e un confine calcolato su di
  lui cade fra due battute.
- `StartChannelMode` **ritorna il frame** su cui ha posteggiato (0 = sulla
  pressione) e `ChannelPlay` ci decide quando azzerare `playPos`; il callback,
  quando fa scattare un `PLAY` posteggiato, azzera lui la testa. Spostare lo
  `playPos = 0` sulla pressione fa partire la frase a meta battuta e poi la ferma
  al confine, cioe gioca meno di un giro.
- `TUTTI AVVIA/STOP` ribasa `g_posOrigin` sul frame del gruppo: dopo uno stop
  totale la battuta 1 e dove la sessione riparte, non dove partì la prima presa
  della giornata.
- **Il campione 0 del buffer di una pista sincronizzata e l'inizio del loop, non
  l'istante in cui e stato premuto `REC`.** `GridOffsetAt` (`:790`) sposta la
  testa della presa dove la griglia e gia arrivata e zerozza il tratto che la
  pista ha mancato; `gridTake` (`:418`) ricorda che la griglia c'era gia quando
  la presa e cominciata. Senza questo una nota presa sul `3` si ritrova sul `1`
  del proprio buffer e `TUTTI AVVIA` riporta in scena l'arrangiamento sfasato.
- La **prima** presa di una sessione (griglia ancora vuota) resta ancorata sulla
  pressione: e lei che stabilisce il tempo, non puo mettersi silenzio davanti.
  La prova 49 lo verifica con `!gridTake`; estendere l'ancoraggio la accorceria
  di una misura.
- `loopSync` OFF significa ancoraggio **e** chiusura sulla pressione: `GridOffsetAt`
  esce subito (`:792`) ed e la via di fuga per la pista libera, non un dettaglio
  da uniformare al resto.
- In `ChannelRec` (testa a `:3872`) e `EndOtherTakes` (`:3442`) la testa `head` va letta
  **prima** di `QuantizeTakeEnd`/`ClaimLoopGrid`/`SnapToLoopLength`: dopo quelle
  chiamate `recordPos` non e piu il campione suonato, e un `GridPlayPos` costruito
  tardi rimanda la testa a zero lo stesso.
- Per una presa ancorata `QuantizeTakeEnd` arrotonda **solo per eccesso**
  (`:3769`): il `ceil` e portante, perche toglierlo fa capitare la chiusura sulla
  misura **prima** dell'ultimo campione e il pad successivo scrive silenzio sopra
  la nota (2 `FAIL` nella prova 49, verificato disattivando il guard).
- `ChannelStop` continua a riportare `playPos` a 0: una pista fermata deve
  ripartire dalla testa del loop, ed e proprio questo che rende coerente `TUTTI
  AVVIA`. `FINE REC` e un'altra cosa perche e una decisione presa a meta frase.
- La rampa `playFade`/`fadeStep` e di **proprieta del callback**: la UI la arma
  (livello 0 + passo `kUnity / frames + 1`) e `ChannelStop`/`ChannelClear`/
  `ResetMixer` la spengono; nel campione si usa aritmetica fissa 16.16, mai una
  `load()` per frame.
- `g_posOrigin` va azzerato quando lo streaming si ferma: altrimenti il
  conteggio riprende da una misura falsa.
- Il `Beat` non si cambia con loop registrati; il `Tempo` si (come sulla RC-505,
  dove il tempo agisce sulla durata gia registrata).
- `maxFrames` non cambia mai dopo la prima allocazione; gli snapshot di undo
  copiano dentro `data`, mai scambiando puntatori.
- Le stringhe della UI restano ASCII (le chiamate `*A` leggono CP1252).
- La guida al primo avvio non deve salvare niente: `Ho capito` nasconde, e
  `ShowSplash()` ricrea la finestra solo se era stata distrutta.
- Il pannello `Tempo sessione` non ha OK: ogni scelta va a `ApplyTimingFromMain`
  appena arriva la notifica, e `RefreshTimingControls` deve restare coperta da
  `g_timingUiSyncInProgress`, altrimenti il ripopolamento si ri-applica da solo.
- Il trackbar di una pista si crea **nascosto**, si da range e posizione, e solo
  poi si mostra: creato visibile su una finestra gia mostrata resta disegnato
  senza cursore finche non ci si clicca sopra. **Tutte** le strisce vanno create
  prima di `ShowWindow`/`UpdateWindow` (`BuildMixerChannels()` `:6544`) per lo
  stesso motivo — vale per ogni figlio dipinto a mano, ed e cosi che `Ch 1` era
  sparito.
- La finestra ha due colonne e la sua altezza e **quella della colonna piu
  alta** (`WindowHeightFor` `:3192`): la sinistra finisce sotto il master
  (`kLeftBottom` `:223`), la destra a `kStripTop + n * kRowHeight + 40` = 522 px
  con otto piste, quindi vince la sinistra e l'altezza non cambia mai al variare
  delle strisce. `kChannelsTop` non
  esiste piu e nessuna coordinata delle strisce e assoluta: tutto parte da
  `kStripLeft`/`kStripTop` (`:220-221`) e da `kRowHeight`. Il display e il
  master occupano bande separate perche condividerle significava il testo sopra lo
  slider (`:174-176`).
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

- **Lo sfarfallio l'ha giudicato lui a meta'**: dopo la prima strada (le nove finestre
  in buffer) ha guardato lo schermo e ha segnalato che la colonna di stato sfarfallava
  ancora, e quella e' stata convertita; **il verdetto finale sulla 0.4.2 completa e'
  ancora suo**, perche' qui non c'e' un driver ASIO che muova i meter e le prove misurano
  i pixel di un quadro, non il lampo fra due quadri. La release esce comunque: le release
  sono il modo in cui prova sugli altri PC. Se dice che qualcosa sfarfalla ancora, restano
  da convertire le etichette delle strisce (`Traccia vuota`,
  `Registrazione`) e i titoli della colonna, che pero' cambiano di rado: per ciascuno e'
  una riga, da `STATIC` a `kReadoutClass`.
- **Il confine del giro non e' stato ascoltato**: i 454 controlli senza interfaccia
  girano su un clock sintetico, senza driver ASIO/WASAPI. Dicono che la presa passa a
  OVERDUB e che il buffer resta lungo la griglia della prima pista, non come suona un
  take reale premuto un istante prima del confine. Il verdetto che manca e' la sua
  prova fisica sull'unita' vera.
- **Una presa che arriva al confine ora continua a stratificare**: con `Azione Rec` =
  `REC->OVERDUB` il giro non si ferma piu' da solo alla griglia, e' lui che deve
  premere di nuovo per uscire dall'overdub. E' il comportamento dell'unita' (p.15 e
  p.30) ma e' diverso da 0.3.x, dove la chiusura arrivava con il confine: chi prova
  deve ricordarsi che il secondo premio serve.
- **Il vestito e' a meta', ed e' voluto**: le tre classi dipinte a mano sono il
  pulsante rotondo, lo `STOP` e l'`UNDO` (gia' loro) piu' meter e sottoclassi di
  BUTTON/COMBOBOX/trackbar. **Dalla 0.4.0 il pollice della levetta e' dipinto a mano**
  (`PaintThemeTrack`), mentre **non** sono ancora owner-draw completi gli stati
  hover/pressed dei pulsanti standard e il pannello interno della combo: la lista a
  tendina resta quella di sistema tinta col kit.
  Sono i moduli rimandati in `Prossimi passi`, uno alla volta.
- **La scala in decibel non e' sotto il `Master`**: i cinque segni stanno solo sotto
  le otto strisce (`3250+i`), la levetta dell'uscita resta senza segni e senza
  riga. Il `Master` per ora e' la stessa legge di guadagno applicata a una scala non
  scritta; se serve la scritta, la finestra della scala va creata anche li'.
- **Il mix di partenza e' circa 2 dB piu' caldo di prima, e non e' stato
  ascoltato**: una pista nuova sta a 0 dB (prima 0.8 = -1.9 dB) e il `Master`
  all'80 (prima 100). I controlli senza driver verificano la legge, non che il
  risultato suoni bene con una batteria vera; se dice che e' forte, la leva su cui
  agire e' `FaderGainAt(80)` in `ResetMixer` `:5414` (0 dB), oppure il -2 dB = pos 67
  come nuova partenza.
- **Le metriche della striscia sono misurate su un solo riferimento**: 11 px di
  barra, 18x12 di manopola, 6 di canale, `#222222` del fondo riga, il `3C2B00` della
  riga scura del giallo. Vengono da uno screenshot a 96 dpi del tema Cenere, non da
  una griglia ufficiale; su un monitor diverso o con un'altra tinta (`Notte`,
  `Rubino`) il confronto visivo non e' mai stato fatto.
- **Le tute non sono state guardate una per una a schermo**: la prova GUI gira su
  Cenere (quella nell'ini di chi prova) e controlla i ruoli di due pixel (faccia
  `UNDO` a riposo e LED spento). Le altre sei cambiano solo superfici e accento per
  costruzione (`BuildPalette`), ma nessuno le ha misurate.
- **Il layout e misurato a 96 dpi** (`tmHeight= 16 x 98`). Il codice legge
  `LOGPIXELSY` per i font, pero' le bande in pixel dei controlli Win32 (fascia del
  titolo, bordi della combo, altezza della trackbar) restano fisse: a 125% o 150%
  la griglia non e provata.
- **Il palloncino non e topmost di proposito**, quindi una cattura dello schermo
  lo vede dietro l'app quando l'app viene sollevata con `HWND_TOPMOST` +
  `SWP_NOOWNERZORDER`: la sua superficie si legge solo con `PrintWindow`. E' il
  motivo per cui la sonda dei palloncini sembrava mostrare "rettangoli neri" anche
  quando il programma dipingeva bene.
- `tests/theme-selftest.cpp` **non e tracciato e non compila** (cerca
  `renoise_themes_table.hpp` che non esiste in repo): da adattare o cancellare,
  la decisione e' di chi prova.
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
- **Le otto piste non sono un'impostazione**: `BuildMixerChannels()` le crea
  sempre tutte e `g_mixer.count` resta 8, quindi non c'e' piu' nulla da
  persistere sul numero di strisce (e `tests/tempo-ui.ps1` non deve piu' premere
  niente dopo il riavvio). I buffer pero' restano pigri
  (`EnsureChannelBuffer` `:493`): otto strisce vuote non costano RAM.
- Il conteggio parte dalla battuta della prima partenza di gruppo dopo lo stop,
  non e una posizione assoluta del nastro.
- **La Loop Length AUTO e misurata in misure intere, per eccesso**: con i default
  (`Loop sync` ON + `Misure del loop` AUTO) il primo take chiuso definisce il giro
  e le piste syncate vengono chiuse o allungate li, come sul 505 (manuale p.13
  `Loop Sync`, p.16 `Play:Loop Length AUTO`, p.12 `Measure AUTO`), pero un giro di
  13,7 s a 120 BPM 4/4 diventa 14,0 s = 7 misure. Il manuale esprime la Loop
  Length in numero di misure, quindi l'unita dovrebbe fare altrettanto, ma non e
  stato misurato sul 505 vero. Se vuole la durata esatta della frase, si cambia
  solo l'arrotondamento di `ClaimLoopGrid()` (`:750`); la sezione 37 dell'harness
  e` quella che prova il comportamento di fabbrica.
- Il `Measure` per canale e le impostazioni di gruppo/parametri stanno nel
  pannello `Tempo sessione`, non sulla striscia: la striscia ha il pulsante
  rotondo, il `STOP`, l'`UNDO` di quella pista e la levetta, perche' l'unita'
  per pista ha i primi due e la levetta; l'undo diretto sul canale e' una
  comodita' in piu', non una parita' col 505.
- **Il pulsante `UNDO` e' provato solo a riposo**: l'harness ne verifica il
  valore logico (`undoReady`) e la sonda GUI ne verifica posto, asse e colore
  della pista vuota, ma **il corpo scuro con un take da scalare non e' mai
  stato visto sullo schermo**, perche' serve una presa reale su ASIO. Lo
  stesso vale per la pressione: `ChannelUndo` e' provato dall'harness, il click
  sul pulsante mai.
- Il pannello ha un costo fisso: 398 px (`kTimingHeight` `:180`) e otto slot creati
  una volta (quattro per riga), e occupa la colonna di sinistra. Dalla rimessa a
  due colonne il prezzo lo paga solo la larghezza (840 px, `kWinWidth`): con otto
  piste la finestra e' **840x717** (verificato dalla sonda su questa build), perche'
  la colonna piste finisce a 522 px e la sinistra a 688. **Dalla 0.3.9 non e' piu'
  cosi'**: il passo delle strisce e' derivato (`kRowHeight` 89) e le otto piste
  arrivano in fondo alla colonna, percio' la finestra e' **840x755** (client
  834x726, misurato da `tests/tempo-ui.ps1` e `tests/strip-fill.ps1` su questa
  build). Su un netbook stretto i
  430 px di colonna piste sono pero' il vincolo nuovo, e adesso le otto strisce si
  vedono sempre: non c'e' piu' il caso "ne aggiungo due e la finestra cresce".
- I tasti della pista funzionano solo quando la finestra principale e' quella
  attiva (`GetActiveWindow() == g_main`) e vengono intercettati nel ciclo dei
  messaggi prima di `TranslateMessage`: con il dialogo `Opzioni audio` o la guida
  aperti i tasti non pilotano il mixer, come deve essere.
- La mappa `1qa`..`8ik` usa i codici virtuali, quindi riga e lettere restano
  uguali su ogni layout; non e' una scelta, e' il motivo per cui le colonne si
  leggono in diagonale come sulla tastiera vera.
- Il `mute` di `project.json` non ha piu un controllo nell'interfaccia: il campo
  resta perche' un progetto salvato con un canale mutato si importa ancora muto,
  ma sulla striscia non c'e' niente da ripremere (l'unita' non ha il muting per
  pista). La via d'uscita e' `STOP` tenuto due secondi, che pero butta anche il
  loop. Se il caso diventa reale, la scelta e' un gesto nuovo, non un nono
  pulsante.

- **La ripartenza quantizzata e una regola nostra, non dell'unita', e non e mai
  stata ascoltata**: `Quantize = REC END` sul 505 significa "il tasto risponde
  subito", qui invece un `PLAY` che riporterebbe la testa al campione 0 aspetta il
  confine della misura (fino a un giro intero: 2 s a 120 BPM). Il feedback c'e' —
  la striscia si colora come se la pista suonasse e `TimeLeftSeconds()` (`:2664`)
  conta i secondi che mancano — pero' con un ASIO reale va verificato che il gesto
  sembri ancora suo. Se da fastidio, la scelta e' se tenere l'attesa anche su
  `REC END` o legarla solo a `MISURA`/`BATTUTA`.
- Le **registrazioni** nascono fuori tempo solo su una pista con `Loop sync` OFF
  (e con `Quantize = REC END`): li la frase parte dove premi e nessun riavvio la
  rimette a posto, perche' la pista libera e libera di proposito. Su una pista
  syncata invece il tratto che manca davanti viene riempito di silenzio, quindi
  la nota presa sul `3` suona sul `3`; `Quantize = MISURA`/`BATTUTA` continua a
  decidere *quando* la presa comincia, e non va confuso con l'ancoraggio.
- **Una presa iniziata a meta giro copre solo la parte finale del giro**: la
  scrittura si ferma al `limit` (`:1466`, griglia o cap del `Measure`) e li la
  pista va in `PLAY`/`OVERDUB`, percio' su una griglia da una misura chi preme
  `REC` sul `3` ha due tempi di spazio, non quattro. E' il prezzo del silenzio
  davanti, e il 505 non allunga il loop in nessun modo.
- **I loop registrati fino alla 0.3.8 restano ancorati alla pressione**: il loro
  campione 0 e l'istante del tasto, non l'inizio del giro. Non c'e' migrazione
  perche' ne' l'ini ne `project.json` salvano la fase (export/import copiano i
  sample verbatim), e la scelta data a lui e ri-registrare la pista o tenerla
  `Loop sync` OFF come parte libera.
- L'ancoraggio nuovo e la ripartenza in fase di `TUTTI AVVIA` sono provati solo
  dall'harness senza driver: **l'ascolto con un ASIO reale lo deve fare lui**, su
  questa macchina il driver non parte.

- Il nuovo layout a due colonne e giudicato dagli screenshot automatici (finestra
  sua, `window-shot.ps1`) e non dall'uso: le proporzioni fra le due colonne
  (`kLeftWidth` 418 / `kStripLeft` 430) sono una scelta mia, e lui le deve
  vedere sul suo schermo prima che diventi la forma definitiva.
- Con un ASIO reale manca ancora l'ascolto di: `TUTTI` dopo uno stop (le piste
  devono rientrare tutte dal primo campione, sullo stesso frame), **una presa
  fatta a meta misura e risentita dopo un `TUTTI STOP`/`TUTTI AVVIA`** (il caso
  della 0.3.8), la rimessa in coda di una pista fermata a meta misura, il riavvio
  di una one-shot e il `Count-in PLAY` insieme al gruppo.

- La cronologia di undo non entra in `project.json`: dopo import/export i loop
  restano ma il contatore riparte da 1.
- Con GCC manca la protezione SEH attorno a `ASIOExit`/`removeCurrentDriver`.
- Digitare il BPM a mano nella combo non e stato provato con una tastiera vera
  (l'automazione cross-process non arriva al campo edit).

## Prossimi passi suggeriti (ordine RC-505)

**Fila del vestito**, rimandata di modulo in modulo e da fare uno alla volta: stati
hover/pressed dei pulsanti standard in owner-draw → levetta disegnata (pollice del
kit, non quello di sistema) → combo owner-draw col pannello del kit → metriche
della striscia del kit (passo 82 px, barra colore 73×6, `kTrackColorRamp` gia' nel
modello) → tipografia e griglia del display. **Il prossimo buco di parita'
dell'RC-505 resta `Pan`/`PlayLevel` per pista in dB**, che e' musica e non vernice.

1. **Provare con un ASIO reale** quello che l'harness non puo dire: count-in,
   click, `TUTTI`, `FADE IN`/`FADE OUT`, `FINE LOOP`, reverse e one-shot
   ascoltati, e il BPM digitato a mano nella combo. Dalla 0.3.4 aggiungere: la
   pressione di `STOP` con ogni `Arresto`, il `STOP` tenuto due secondi (cancellazione
   + LED che lampeggia durante l'arresto in coda), il ciclo del pulsante rotondo
   con le quattro `Azione Rec`, e le colonne `1qa`..`8ik` mentre una pista
   registra. Dalla 0.3.5 aggiungere il tempo: fermare una pista a meta misura e
   rimetterla in coda (deve entrare sul confine, non subito), e `TUTTI` dopo uno
   stop (tutte dal primo campione, sullo stesso frame). Dalla 0.3.6 aggiungere
   l'`UNDO` della striscia: premuto con prese vere, deve scalare un take alla
   volta sulla sola pista e spegnersi quando la storia finisce o mentre registra.
   Dalla 0.3.8 aggiungere il caso suo: batteria su una misura, `REC` premuto sul
   `3`, nota di basso, `FINE REC` (deve risuonare sul `3`, non sul `1`), poi
   `TUTTI STOP` e `TUTTI AVVIA` due volte (l'arrangiamento deve restare composto).
   Dalla 0.4.1 aggiungere il caso che ha aperto questo giro: batteria di una o due
   misure, `REC` della seconda pista premuto **un istante prima** del confine, e il
   basso suonato oltre il confine (deve registrarsi tutto, il giro resta della
   lunghezza della batteria, e la pista continua a stratificare finche' non
   ripreme). Poi la stessa prova con `Azione Rec` = `REC->PLAY`, dove invece il
   confine chiude.
2. **Pubblicare fa parte dell'HRCR** (chiarito il 2026-12-09: "beh lo devi
   fare. e' implicito nell'hrcr"), e questo giro e' finito li': `main` e il tag
   `v0.4.2` sono su origin, release GitHub `v0.4.2` id `483584194` con l'asset da
   1341814 byte, e `releases/latest` risponde `v0.4.2`. id e hash sono annotati nei
   due punti `Artifact della release` e `Pubblicazione` della sezione `Test`.
3. **Salvare la memoria corrente** (e lo stato della guida): il numero di piste
   non e' piu' una cosa da salvare, le otto strisce ci sono sempre; resta che un
   riavvio riporta le impostazioni per pista dall'ini ma non la memoria scelta.
4. Per canale, la meta' rimasta: **`Pan` in dB**. La meta' `Play Level`/volume e'
   fatta dalla 0.4.0 (`FaderDbAt`/`FaderGainAt`, i segni `+3 / 0 / -3 / -12 / -36`
   sotto la levetta); il `Pan` oggi non esiste proprio, e la stessa legge si
   ri-usa pari pari (centro = 0 dB, fine = ±). Poi `Play Mode` MULTI/SINGLE e
   `Loop Sync`.
4b. **Moduli del vestito ancora aperti**, quando tocca a lui: hover/pressed
   owner-draw dei pulsanti standard, i combo owner-draw (la lista a tendina e' di
   sistema), le metriche della striscia del kit (passo 82 px, barra colore 73x6,
   `kTrackColorRamp[]` per la fascia del nome) e la griglia tipografica del
   display. Uno alla volta, a sua richiesta.
5. `Sys:Display` a pagine (`MEMORY NUMBER` / `LEVEL` / `REVERSE` / `1SHOT` /
   `MULTI`) se serve fedelta, anche se il testo normale e piu leggibile.
6. Metronomo con livello e uscita dedicati, poi sincronia MIDI.
7. Effetti `INPUT`/`TRACK` (FX A-C, MULTI/SINGLE), poi rhythm e MIDI.
8. Oltre i 5 canali: verificare che 8 piste con griglia reggano la CPU reale.
