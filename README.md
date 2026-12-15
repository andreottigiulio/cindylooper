# CindyLooper

Host ASIO minimale per Windows con pass-through audio, un mixer di loop
multicanale e l'esportazione del progetto su cartella (JSON + FLAC). Carica un
singolo driver ASIO, prende un canale di ingresso e lo somma ai loop dei canali
attivi, mandando il mix a un canale di uscita dello stesso driver.

> Stato: **in sviluppo**. Pass-through, gestione del driver, mixer multicanale,
> esportazione/importazione del progetto e aggiornamento automatico sono
> usabili; il mixer ha ancora funzioni essenziali
> (vedi [Limiti noti](#limiti-noti)).

## Novità 0.4.2

- **L'interfaccia non sfarfalla più**: "al contrario del qui presente cindylooper
  non trovo sfarfallii nell'interfaccia" (Renoise). Ogni finestra che il programma
  si dipinge da sé — i tasti pista, il tasto stop, undo, i VU meter, la scala dei
  decibel, le manopole e le levette del pannello opzioni — ora compone il proprio
  disegno in una bitmap fuori schermo e la presenta in un solo `BitBlt`. Prima le
  scritture GDI raggiungevano lo schermo nell'ordine in cui venivano fatte, e il
  riempimento del fondo si vedeva come un lampo fra un quadro e il successivo.
- **Anche la colonna di sessione**, quella che dice cosa sta facendo il programma,
  misura e battiti: "l'area di stato (dove dice cosa sta facendo il programma)
  flickera allegramente". Erano tre `STATIC`, che a ogni aggiornamento cancellavano
  tutto il rettangolo per riscrivere il testo; ora usano una classe loro,
  `CindyLooperReadout`, che resta leggibile dall'esterno come una qualsiasi casella
  di testo.
- **Perché Renoise non sfarfalla, verificato**: `objdump` sull'eseguibile installato
  mostra GDI (`CreateCompatibleDC`, `CreateCompatibleBitmap`, `BitBlt`, `StretchBlt`)
  e USER32, DirectSound/DirectInput per l'audio e i controller, nessuna traccia di
  Direct3D, DXGI o OpenGL. Disegna la sua interfaccia a mano con lo stesso trucco del
  buffer fuori schermo; CindyLooper adesso fa altrettanto.
- **Lo stile composito di Windows (`WS_EX_COMPOSITED`) è stato provato e scartato**,
  non teorizzato: con quello stile le finestre figlie smettono proprio di dipingersi
  (le strisce restavano grigie vuote) e `PrintWindow` non legge più niente. La prova
  ha dato 2 esiti falliti sul pannello e 17 palloncini illeggibili; è documentata in
  `handoff.md` perché nessuno ci ricada.
- **Niente di audio e niente di semantico è cambiato**: le verifiche sono le stesse
  della 0.4.1 — 454 controlli senza interfaccia, 199 esiti della prova pannello, 55
  dei palloncini, 8 del testo centrato — e i pixel misurati dai test hanno i valori
  di prima (`LED spento rgb=100,100,100`, tasto premuto `91,91,91`).

## Novità 0.4.1

- **Premere `REC` un istante prima della fine del giro non cancella più la
  presa**: "aspetto che finisca il giro e premo rec per registrare sul canale 2...
  però essendo umano a volte sbaglio e premo rec un microsecondo prima della
  chiusura del giro. e lui con questa impostazione non registra niente. non mi pare
  fosse mai successo sul vero rc505". Misurato: premendo 100 campioni prima del
  confine entravano 100 campioni su 4900, il resto del giro andava perso. Il
  confine ora è una porta: la pista ripassa in overdub e continua a scrivere dal
  primo campione, quindi la presa che hai suonato resta tutta.
- **La lunghezza la decide la prima traccia, sempre**: "quando registro il basso
  lui deve registrarmi la lunghezza esatta di una o due misure AL MASSIMO se non
  stacco prima. non importa se comincio sul 1 sul 3 o sulla fine del 4". Con
  `Loop sync` attivo il giro resta lungo la griglia della prima pista (una o due
  misure secondo `Measure`), indipendentemente da dove premi; la fase non cambia —
  il campione suonato appena prima del confine resta l'ultimo del giro e si
  ricomincia a scrivere dall'indice 0.
- **Comanda `Azione Rec`, che ora fa anche quello**: è `Rec:Rec Action`
  dell'unità, p.15 (valore di fabbrica `REC→OVERDUB`) e p.30, "when recording with
  Loop Sync set to ON, once the end of the longest track is reached, the RC-505
  automatically switches to overdub". Con `REC→PLAY` il confine chiude ancora la
  presa come nella 0.3.x; `reverse` e `one shot` vanno a PLAY perché non si
  overdubbano. **È cambiato il default**: una pista che arriva al confine continua
  a stratificare finché non ripremi il tasto, come sull'unità.
- **Via la casella `Fine: dub`**: era un secondo interruttore sullo stesso
  interruttore, e poteva mettersi in contraddizione con `Azione Rec`. Il campo
  `endOfLoop` dei file progetto scritti dalla 0.3.0 alla 0.3.9 non viene più letto
  (la preferenza vive in `cindylooper.ini`), quindi un progetto vecchio si apre ma
  a fine giro comanda `Azione Rec`.
- **Verifiche**: 454 controlli senza interfaccia (prima 440), con una sezione nuova
  che riproduce il tuo caso — presa a 100 campioni e a 1 campione dal confine, con
  la misura di quanti campioni contengono davvero audio — più 199 esiti della prova
  pannello, 55 dei palloncini, 8 del testo centrato.

## Novità 0.4.0

- **La levetta del canale è una scala di decibel**: prima la posizione valeva
  `pos/100` in lineare e il massimo era 0 dB senza boost. Ora la corsa è ancorata
  come su un banco: `+3 dB` in cima, `0 dB` all'80%, `-3` al 60%, `-12` al 40%,
  `-36` al 10% e silenzio assoluto a fine corsa, con i primi dieci pixel che
  chiudono il canale. I segni disegnati sotto la levetta sono quelli veri: il
  numero scritto lì è il guadagno che il callback applica davvero, misurato dai
  test (`FaderGainAt` rovesciato da `FaderPosForGain`, 440 controlli).
- **Due livelli cambiano di conseguenza, ed è giusto saperlo prima**: una pista
  nuova parte da `0 dB` invece che da 0.8 (-1.9 dB), quindi il mix è circa 2 dB
  più caldo di prima; il `Master` parte dall'80% (`0 dB`) invece che dal 100%,
  perché al massimo della levetta vorrebbe dire +3 dB sull'uscita. I file di
  progetto restano in lineare: un `0.8` salvato con la 0.3.x riparte dalla
  posizione 67, che vale 0.798, quindi il livello salvato torna quasi esatto.
- **Il vestito Renoise arriva sulle strisce**: il VU meter disegna la barra da
  11 px del riferimento, rigata su un canale scuro, con la riga di picco di 2 px
  nel colore del kit; la levetta prende la manopola 18x12 con i tappi scuri sopra
  sei pixel di verde `#2A905E` bordati di scuro, e la parte non ancora percorsa
  resta visibile, più spenta. Tutte le misure vengono dal foto del riferimento,
  letto pixel per pixel, e i test confrontano i pixel dipinti con quelle misure.
- **Il meter va dal verde al rosso**: la rampa finiva su `vu_meter_meter_high`
  (`#F00251`), che ha troppo blu e su una barra da 11 px legge viola. Chiude ora
  sul rosso del clip del kit (`#FF1200`), e la riga in mezzo alle strisce — che
  nel riferimento è a 0.842 del colore, troppo poco perché si veda — scende a
  nero al 75%, così la barra si legge a scatti e non come una striscia continua.
  Le strisce spente restano come nel riferimento (`#303030` su `#222222`).

## Novità 0.3.9

- **L'interfaccia è vestita col kit**: palette di ruoli di colore (non colori
  sparsi), il modello del tasto in rilievo, le scale di carattere e le misure di
  griglia del kit vengono applicate a finestre, pulsanti, caselle, menu a tendina
  e cursori. Il carattere è **DejaVu incorporato nell'exe** (RCDATA 130..132,
  caricato con `AddFontMemResourceEx`): non si installa nulla e il disegno è lo
  stesso su ogni macchina; se una faccia mancasse il programma ripiega sul
  carattere di sistema invece di crashare. Sette "tute" — Cenere, Notte, Morbido,
  Blu, Verde, Ambra, Rubino — si scelgono in **Opzioni audio → Tema
  dell'interfaccia** e restano salvate nell'ini. Nell'exe non c'è **nessun bitmap
  dello skin né nessuna stringa del file di configurazione del programma di
  riferimento**: solo valori di colore, misure e regole di composizione, e i nomi
  dei temi non citano marchi di terzi.
- **Ogni controllo ha il suo palloncino di aiuto**: colonna di sessione, pannello
  tempo, strisce delle piste, master, guida del primo avvio e finestra Opzioni.
  Il palloncino nasce dal mouse fermo come su Windows 95 (250 ms di attesa, 15 s
  di permanenza, 320 px di larghezza), non è messo sopra a tutto di proposito, e
  la sonda `tests/tooltip-ui.ps1` lo prova muovendo il puntatore vero e
  verificando prima che il controllo sia davvero sotto la punta.
- **I palloncini si leggono di nuovo**: "si ci sono ma sono dei rettangoli
  totalmente neri". Senza manifest il processo prende la comctl32 v5, dove
  `TTM_SETTIPBKCOLOR`/`TTM_SETTIPTEXTCOLOR` spengono la scritta insieme al colore
  proprio; i due messaggi sono stati tolti e la misura è conservata in
  `tests/tooltip-colour-probe.cpp`, che con i colori di default esce chiaro con
  la scritta scura e con quelli propri resta un rettangolo piatto senza testo.
- **Le righe di testo occupano 16 px**: "rivedi un po le dimensioni delle scritte
  e dei bottoni che tutti i controlli sono sovrapposti". DejaVu a 10 px rende
  `tmHeight = 16`, misurato; le bande da 14 px (etichette, titoli dei gruppi,
  fascia della finestra) sono state allargate alla riga reale, e il display in
  basso ha una fascia sua: la scritta non tocca più i controlli sotto.
- **"Traccia vuota" è centrata nel suo riquadro**: "guarda la scritta 'traccia
  vuota' come è troppo in basso rispetto al rettangolo che la contiene... allora
  ingrandisci il rettangolo no?". La fascia in testa a ogni striscia è ora 20 px
  (riga + due pixel per parte) e le due scritte ci stanno al centro; la misura
  riga per riga dà 5 px sopra e 5 px sotto su tutte e otto le piste
  (`tests/readout-centre.ps1`).
- **Le otto piste riempiono la colonna del mixer**: "ridimensiona verticalmente i
  canali audio in modo che 8 occupino tutta l'altezza della finestra e non rimanga
  il vuoto sotto il canale 8". Il passo di una striscia non è più 64 px fissi ma
  l'altezza della colonna di sessione divisa per otto (89 px), e il riquadro cresce
  con essa (83 px): la fascia del nome resta attaccata in alto, tasti e levetta si
  centrano nel resto. Prima le otto strisce finivano a 522 px su 726, con due
  centimetri di vuoto sotto Ch 8.
- **Test**: la prova sull'interfaccia tempo/transport resta a **199 controlli**,
  quella dei palloncini è a **55** e ora misura anche la superficie del palloncino
  (chiaro con la scritta scura) invece di fidarsi della sola stringa; è nuova
  `tests/readout-centre.ps1` (**8 controlli**, il testo centrato nel riquadro). La
  suite senza interfaccia **torna a compilare** — al tema mancava il link di
  `dwmapi`, quindi da `103b015` non partiva più — e dà **386 PASS**. Le prove non
  cancellano più le preferenze di chi prova: mettono da parte l'ini e la ridanno
  indietro alla fine.

## Novità 0.3.8

- **L'inizio del buffer è l'inizio della misura, per tutte le piste**: "una volta
  registrata la prima traccia e stabilito il bpm le misure etc, l'inizio della prima
  traccia deve essere linizio di tutte le altre… il buffer del secondo canale mica
  può partire da li". Prima la presa partiva dal campione 0 nel momento in cui
  premevi `REC`, quindi un take preso sul `3` suonava il suo `3` come se fosse l'`1`: tre
  piste registrate in momenti diversi, e `[TUTTI AVVIA]` le rimetteva tutte sfasate
  perché ognuna ripartiva dalla propria origine. Ora il callback scrive dove sta la
  griglia e lascia muto il tratto già scorso, quindi l'indice 0 di ogni pista
  sincronizzata è il capo del loop e l'arrangiamento sopravvive a `STOP`/`AVVIA`.
- **`FINE REC` non riporta più la testa all'1**: una pista chiusa a metà misura
  riprende da dove sta la mano. Il salto al primo campione era la seconda metà del
  difetto: la nota appena sentita sul `3` veniva risuonata sul `1`.
- **Una presa dentro una griglia più lunga di una misura non viene tagliata**:
  l'arrotondamento del confine può salire ma non scendere, perché il riempimento di
  silenzio successivo cancellava la frase finita dopo l'ultimo confine di battuta.
- **Il `Loop sync` resta l'interruttore**: una pista con la sincronia spenta
  registra da dove premi, che è esattamente ciò che "non sincronizzata" significa
  sull'RC-505; la prima presa della sessione continua a fondare la griglia con il
  suo primo campione, e il quantize a `BATTUTA`/`MISURA` porta il `REC` sul confine,
  quindi di silenzio davanti non ce n'è bisogno.
- **Test**: sezione 49 della prova senza interfaccia (**358 controlli**), che
  riproduce il tuo caso — una misura di batteria, un `REC` premuto sul `3`, 1000
  frame di basso, `FINE REC`, poi `[TUTTI STOP]` e `[TUTTI AVVIA]` — e verifica che
  la nota stia ancora sul `3`, che la presa chiusa dalla griglia da sola tenga il
  suo posto e che una griglia da due misure non perda la nota. La prova
  sull'interfaccia (199 controlli) è invariata.

## Novità 0.3.7

- **Metronomo classico a due toni, a scatto**: "mi aggiungi per favore un
  metronomo classico a 2 toni? TI TA TA TA". Il tasto `Metronomo` sta nel pannello
  **Tempo sessione**, a destra di `Fade`: premuto resta giù, ripremuto si rilascia.
  `TI` acceso sul primo battere di ogni misura, `TA` più grave sugli altri, tutto
  generato dentro il callback e agganciato alla griglia della sessione, quindi si
  riallinea da solo quando cambi BPM, `Beat` o quando una pista prende il confine.
  Il click esce solo in cassa e non finisce mai registrato in un loop; di fabbrica
  è spento e sta zitto finché il BPM non c'è.
- **La sessione parte senza BPM**: il pannello **Tempo sessione** non inventa più
  un 120 di fabbrica. La casella arriva vuota con il segno `senza tempo`, il
  readout dice `BPM non definito | TAP o primo REC` e il display delle piste
  scrive `A tempo libero`. Il grid non esiste finché qualcuno non lo decide.
- **Il BPM si scrive a mano in una casella di testo**, non più in una combobox:
  accetta solo cifre, un punto, due decimali e sei caratteri; tutto il resto viene
  respinto mentre si digita. Un numero completo e valido vale da subito, a
  `Enter` la casella si riscrive con i due decimali (`97.5` → `97.50`); fuori da
  40–250 il valore non entra e la casella torna quello che la sessione ha davvero.
  Cancellarla riporta la sessione senza tempo.
- **Il primo take può essere lui il tempo**: registrando senza BPM, il confine
  della griglia lo prende dalla durata della presa divisa per le misure del canale
  (`AUTO` e `FREE` contano una misura). La durata registrata resta intatta — la
  griglia è il numero esatto di frame del take, mai un taglio per far tornare un
  BPM arrotondato — e il BPM mostrato è quello dedotto, a due decimali. Se la
  durata dà un BPM fuori da 40–250 il tempo non viene inventato: il readout dice
  `loop fuori 40-250` e la frase suona per la sua lunghezza.
- **`TAP` decide il BPM quando non c'è**, e vale anche a sessione già avviata; il
  numero digitato a mano vince su quello dedotto, perché il tempo si deduce solo
  se la sessione non ce l'ha ancora.
- **Senza BPM tutto ciò che conta le battute è spento**: `Quantize`, `Count-in
  REC`, `Count-in PLAY`, `Misure del loop`, `Fade`, `Metronomo`, `TUTTI` e le
  misure per canale si accendono insieme al primo BPM. `Beat` e `TAP` restano
  attivi perché non hanno bisogno del tempo.
- **L'ini non salva più il BPM**: `cindylooper.ini` non contiene la chiave `Bpm`,
  che a ogni avvio tornerebbe come un tempo scelto da lui. Il BPM resta invece nel
  progetto esportato, insieme alle misure.
- **Il redo esce dal motore, e con lui il selettore globale**: il pulsante sotto
  l'ultima striscia faceva lampeggiare il verde per l'undo e il rosso per il redo,
  ma il redo aveva già perso il suo pulsante nella striscia. L'annullamento
  multilivello sulla pista è l'unica strada: lo `redoStack` è uscito dal motore, la
  quarta chiave da tastiera di ogni colonna (la fila `Z`, `z x c v b n m ,`) è
  libera e un take annullato si recupera solo risuonandolo. Poi il selettore
  `UNDO` non ha più ragione di esistere — "non serve il tasto undo a destra di
  aggiungi canale, visto che l'undo sta su ogni canale" — e con lui se ne vanno
  `g_undoArm`, `ToggleUndoArm`, `ApplyArmedHistory` e il lampeggio verde che
  segnalava una storia da scalare: sul tasto rotondo resta solo il lampeggio
  dell'arresto in coda.
- **Il mixer parte con otto piste, `Aggiungi canale` non c'è più**: "a pensarci
  bene a questo punto non serve manco aggiungi canale. fai partire direttamente il
  programma con 8 canali". Le strisce sono tutte create prima che la finestra sia
  visibile, il tasto `+` non è più una chiave del mixer, e importare un progetto
  ricostruisce comunque le otto piste caricando i loop dove il progetto li ha
  messi. La finestra non cambia misure: otto strisce da 64 px finiscono a 522 px,
  sopra i 688 px della colonna di sinistra, quindi l'altezza resta quella decisa
  dal pannello.
- **Test**: sezioni 47 e 48 della prova senza interfaccia (325 controlli) — il
  metronomo (spento di fabbrica, un click per battuta, `TI` più forte del `TA`,
  quattro click nel count-in, nessun click durante una ripresa) e poi sessione
  senza tempo, griglia libera, il primo take che deduce 100.00 e 148.13 con la
  durata esatta conservata, il tempo già scelto che non viene cambiato, le misure
  del canale nel calcolo, i BPM impossibili rifiutati e la casella svuotata che
  ridà la griglia di prima. La prova sull'interfaccia (199 controlli) digita nella
  casella e legge i due decimali; per farlo passa da UI Automation, perché
  `GetWindowText` non legge il testo di un controllo di un altro processo, e
  controlla che le otto piste ci siano all'avvio e che gli id dei due pulsanti
  toolti (1005 e 4400) non esistano più.

## Novità 0.3.6

- **`UNDO` sulla striscia di ogni pista**: un pulsante da 24 px fra `STOP` e la
  levetta del volume. Ogni pressione scala di un take la sola pista che lo
  porta, quante volte serve; il pulsante si spegne da solo quando la pista non
  ha più nulla da annullare e mentre sta registrando, perché un take in corso
  non è annullabile. Sul 505 la cronologia passa dal selettore globale — armare
  la macchina, poi scegliere la pista — qui l'errore si corregge sul canale dove
  è stato fatto, senza armare niente.
- **Il redo non ha più un pulsante**: per ora l'annullamento multi-livello basta
  a correggere un errore dal vivo. La cronologia dei take annullati resta com'è
  nel motore: la tastiera (quarta chiave della colonna) e il selettore
  `UNDO/REDO` lampeggiante continuano a ripristinare.
- **La finestra non cambia proporzioni**: i 24 px del pulsante sono tolti dalla
  levetta, non dalla finestra, che resta 840x717 con due strisce.
- **Test**: sezione 46 della prova senza interfaccia (279 controlli) — il pulsante
  acceso/spento seguendo la storia della pista, il riposo durante la presa, la
  cancellazione che non è annullabile, e due piste che non si toccano a
  vicenda. Le prove sull'interfaccia verificano il posto del pulsante fra
  `STOP` e la levetta e il suo disegno a riposo.

## Novità 0.3.5

- **Una pista non può più ripartire fra due battute**: rimettere in coda una
  riproduzione su una sessione che già suona la porta al **confine della misura
  in corso**, non al momento del click. Vale per il pulsante rotondo, per il
  tasto `PLAY`/`Q`/`W`…, per il riavvio di una pista `One shot` già in esecuzione
  e per la sovraincisione chiesta su una pista ferma. Restano sulla pressione la
  registrazione di una presa nuova (è lei che decide il tempo) e la chiusura di un
  take che continua in overdub (la testa non si sposta).
- **`TUTTI AVVIA/STOP` è una decisione sola**: la pressione che avvia il gruppo
  calcola **un** frame per tutte le piste marcate `All Start`, le riporta tutte
  al primo campione e da lì rifà partire il conteggio di misura e battuta. Con il
  `Count-in PLAY` attivo le piste si parcheggiano sullo stesso frame invece di
  entrare una misura dopo l'altra.
- **I confini guardano l'inizio della sessione, non l'orologio della scheda**:
  misura e battuta sono calcolati da quando è partita la prima presa — lo stesso
  punto della riga `Misura/Battuta`. Prima la scheda continuava a girare anche nei
  silenzi, quindi un confine "allineato" capitava in mezzo a una battuta e ogni
  ripartenza portava il mixer fuori tempo.
- **Test**: sezioni 44 e 45 della prova senza interfaccia (268 controlli) —
  la ripresa che attende il confine e parte dal campione 0 insieme all'altra
  pista, il dub su pista ferma, `TUTTI` dopo l'arresto e `TUTTI` col count-in.

## Novità 0.3.4

- **Ogni striscia ha tre comandi, come sul 505**: il pulsante rotondo `▶/●`,
  il pulsante `STOP` quadrato e la levetta. Via i nove pulsanti `REC`/`PLAY`/
  `MUTE`/`AZZERA`/`UNDO`/`REDO` per canale: la striscia è una riga da 64 px e
  la finestra resta 840×717 anche con otto piste.
- **Il pulsante rotondo fa il ciclo dell'unità**: la prima pressione avvia
  quello che decide `Azione Rec` (`REC`, `REC e PLAY`, `PLAY`, `DUB`), poi
  `OVERDUB` e `PLAY` si alternano, e da fermo con una frase registrata riparte
  in riproduzione. Il colore del LED dice lo stato: rosso reg, giallo dub,
  verde play.
- **`STOP` per canale**: la pressione arresta la pista secondo `Arresto`
  (fade, stop improvviso o fine loop) senza cancellare nulla; una seconda
  pressione durante l'arresto in coda lo chiude subito. **Tenendolo due
  secondi la pista si cancella**, come sull'RC-505. Durante l'arresto in attesa
  il pulsante lampeggia in verde finché la pista non è ferma.
- **`UNDO`/`REDO` è un selettore armato globale**: il pulsante `UNDO/REDO`
  sotto l'ultima striscia arma la scelta e i pulsanti rotondi lampeggiano
  (verde = undo, rosso = redo); la pressione su una pista scala di un take la
  sua cronologia. La riga alta della striscia continua a dire il take corrente.
- **`Azione Rec`** è nel riquadro `Parametri del canale`: è la `Rec:Rec Action`
  dell'unità, un parametro solo che sulla macchina decide due cose. Governa
  l'ordine che il pulsante rotondo percorre dopo `REC` e governa cosa succede
  quando una presa arriva al confine del giro. Con `REC > OVERDUB`, il valore di
  fabbrica, la pista continua a scrivere dal primo campione: premere `REC` un
  attimo prima della fine del giro non costa la parte suonata dopo. Con
  `REC > PLAY` il confine chiude la presa e la pista si mette a suonare.
- **Tutta la pista si pilota da tastiera**: ogni canale ha una colonna di
  quattro tasti, dall'alto in basso `cycle / stop / undo / redo` —
  `1qaz`, `2wsx`, `3edc`, `4rfv`, `5tgb`, `6yhn`, `7ujm`, `8ik,`. Il tasto `+`
  aggiunge un canale. La ripetizione automatica di un tasto premuto a lungo non
  ripete il comando, e i tasti di una pista non ancora creata non fanno nulla.
- **La guida iniziale disegna la tastiera**: sotto i tre passi d'uso c'è la
  mappa dei tasti disegnata con le righe staggionate come su una tastiera vera,
  quindi una pista si legge in diagonale. La finestra della guida si allarga da
  sola se il testo e il disegno non stanno nell'altezza di default, e il
  pulsante `OK` segue il bordo della finestra.
- **Test**: la sezione 43 della prova senza interfaccia verifica i 32 tasti,
  la ripetizione ignorata e i tasti di una pista assente; la sonda con
  interfaccia controlla la mappa, che ogni striscia esponga il pulsante rotondo
  e il suo `STOP`, e che il disegno della guida non venga tagliato.

## Novità 0.3.3

- **Il tempo non sta più nelle Opzioni audio**: BPM e TAP, `Beat`, `Misure del
  loop`, `Quantize`, `Count-in REC`, `Count-in PLAY` e le `Misure per canale`
  sono adesso in un pannello **Tempo sessione** della finestra principale, tra
  i pulsanti in alto e il mixer. Le Opzioni audio sono rimaste solo driver,
  ingresso, uscita, frequenza, buffer e aggiornamento indicatori, e la finestra
  si è ridotta (406×429 invece di 406×677).
- Le modifiche nel pannello si applicano subito, senza pulsante OK; la griglia
  delle misure mostra solo gli slot dei canali che esistono (quattro per riga).
- La guida al primo avvio e il testo di `?` descrivono il nuovo pannello.
- **Corretto il cursore del volume delle piste**: lo slider di una canale
  aggiunto a finestra già aperta si disegnava come una linea senza manopola, e
  la manopola compariva solo dopo un clic. Ora il cursore si vede da subito, su
  tutte le piste. Corretto anche l'alone dei pixel lasciati dagli slot della
  griglia quando una pista in più ne nasconde uno.
- **AVVIA/STOP DI GRUPPO (TUTTI)**: il pulsante `TUTTI AVVIA/STOP` accanto ad
  `AVVIA` riproduce tutte le piste marciate nella griglia `Avvio di gruppo` e,
  alla pressione successiva, ferma tutto, la ripresa in corso compresa. Ogni
  pista parte sullo stesso confine del `Quantize`, quindi arrivano insieme.
- **`All Start` per pista**: le caselle `1`…`8` della griglia dicono quali
  canali entrano nel gruppo; una pista spenta continua a partire da sola con il
  suo `PLAY`.
- **Parametri per pista come sull'RC-505**: la riga `Parametri del canale` sceglie
  quale pista modificare (i pulsanti `1`…`8`) e sotto ci sono le sue quattro
  impostazioni, tutte salvate e tutte con il nome per esteso:
  - **`Partenza`** (`Track:StartMode`): `IMMEDIATA` oppure `FADE IN`, la rampa
    dura quanto il nuovo `Fade` (1, 2, 4 o 8 misure) e lavora sul livello del
    callback, senza atomiche lette campione per campione.
  - **`Arresto`** (`Track:StopMode`): `IMMEDIATO`, `FADE OUT` (il livello scende
    sulla stessa `Fade` e la pista si ferma alla fine della rampa) o `FINE LOOP`
    (il giro in corso viene completato). Mentre aspetta, il pulsante della pista
    diventa `STOP ORA`: una seconda pressione ferma subito, come fa l'RC-505.
  - **`Reverse`** (`Track:Reverse`): il loop si gioca all'indietro; come
    sull'unità, con il reverse attivo l'overdub di una take già registrada non è
    possibile e una ripresa che finisce va in PLAY invece che in OVERDUB.
  - **`One shot`** (`Track:One-Shot`): la frase suona una volta sola e si ferma da
    sola a fine giro; premere `PLAY` mentre suona la riavvia dal primo campione
    (Retrigger Playback), e `OVERDUB` non è disponibile.
- **Il display in testo normale**: la scritta sotto la riga `Sessione` non usa più
  le cellanine dell'RC-505 (che sono illeggibili), ma tre righe di parole:
  `Misura 3 di 4, battuta 2 - 120.0 BPM 3/4`, poi cosa fa ogni pista attiva
  (`1: registra, chiude tra 3.20 s`, `2: si ferma tra 1.45 s`, `3: riproduce
  4.00 s`), e infine i parametri accesi scritti per nome
  (`reverse sul canale 2, one shot sul canale 2, partenza in dissolvenza sul
  canale 2`). A riposo dice quanto dura una take nuova e prima dell'avvio del
  driver lo dice apertamente.
- **Corretto un blocco della finestra**: i pulsanti `1`…`8` di
  `Parametri del canale` erano radiotipi; la classe Win32 della radio passa da un
  pulsante all'altro finché trova la fine del gruppo e qui non la trovava mai,
  quindi un clic sulla riga lasciava la CPU al 100% e la finestra non rispondeva
  più. Ora sono pulsanti a scelta multipla con l'esclusiva gestita dal pannello.
- **Finestra a due colonne**: a sinistra resta la sessione (pulsanti, `Tempo
  sessione`, display e `Master`), a destra i canali sono una colonna di strisce
  orizzontali impilate, con `Aggiungi canale` in fondo. L'etichetta sopra il
  display dice `Sessione` invece di `Mixer`. Con quattro piste la finestra è
  840×673 e con otto circa 786 px di altezza, non più 1400: `Aggiungi canale`
  sta sempre sullo schermo. Corretta anche la zona cerchiata a mano: il testo
  del display occupava la stessa banda del `Master` e ci disegnava sopra, ora
  ha una banda sua e il master comincia sotto.
- Le prove visive usano la posizione reale dei controlli (`GetDlgItem` +
  `GetWindowRect`), non una coordinata fissa: il ritaglio dello zoom segue la
  colonna piste quando il layout cambia.

## Novità 0.3.2

- **Tempo, BPM e misure come sull'RC-505**: la sessione ha un `Tempo` (40.0–250.0
  BPM, default 120.0) con pulsante `TAP`, un `Beat` (2/4…7/4 e 5/8…15/8) e la
  durata di sessione espressa in **misure** invece che in campioni. La riga sopra
  i canali mostra `113.8 BPM 3/4 | 2 misure 3.16 s`.
- **Misure del loop**: `AUTO` (il primo take chiuso definisce la griglia, come
  prima) oppure una lunghezza fissa da 1 a 32 misure che resta anche dopo
  `AZZERA` e al riavvio.
- **`Measure` per canale**: ogni pista ha la sua combo
  `AUTO` / `FREE` / 1…32 — `FREE` registra a tempo a piacere, i numeri chiudono
  il take dopo quel numero di misure.
- **Quantize**: `REC END` (nessuna quantizzazione), `MISURA` o `BATTUTA` — la
  chiusura di un take viene portata al confine scelto, senza mai tagliare audio.
- **Count-in e metronomo**: `Count-in REC` e `Count-in PLAY` (OFF o 1 misura)
  fanno partire registrazione e riproduzione capo a un giro di click generati
  internamente; il count-in si salta da solo quando qualcosa sta già suonando.
  Il tasto `Metronomo`, accanto a `Fade`, è una chiave a scatto: premuto una
  volta resta giù e il click parte sul primo battere, ripremuto si rilascia.
  Due toni classici — `TI` acceso sul primo battere di ogni misura, `TA` più
  grave sugli altri — e segue la griglia della sessione, quindi si allinea da
  solo quando cambi BPM, `Beat` o quando una pista prende il confine. Il click
  esce solo in cassa e non finisce mai dentro un loop.
- **Guida al primo avvio**: una finestra "come si usa" compare quando non esiste
  `cindylooper.ini`; il pulsante `?` in alto a destra la riapre quando serve.
- Corretto l'arresto anomalo all'apertura di **Opzioni audio** quando il driver
  non era ancora stato caricato.

## Novità 0.3.1

- **UNDO / REDO multilivello**: ogni canale tiene una cronologia di tutti i take
  (registrazioni e overdub), non più solo l'ultimo. Con `UNDO` si scende take per
  take, con `REDO` si risale; un take nuovo cancella il REDO dei livelli annullati.
- **Contatore dei take**: la casella `Take N` sulla riga bassa della striscia
  mostra il take corrente — il primo take è 1, il primo overdub 2, il secondo
  overdub 3 e così via — e i pulsanti riportano il numero del take su cui agiscono
  (`UNDO 3`, `REDO 3`).
- **Cronologia con limite di memoria**: gli stati salvati occupano solo gli
  audio che contengono, con un tetto di 64 MB per canale; oltre, si perdono i
  take più vecchi. `AZZERA` azzera contatore e cronologia.
- **ASIO4ALL quando non c'è nessun driver**: se il sistema non espone alcun
  driver ASIO, `AVVIA` e `Opzioni audio` propongono di scaricare l'installer
  ufficiale di ASIO4ALL e avviarlo (vedi
  [ASIO4ALL integrato](#asio4all-integrato)).

## Novità 0.3.0

- **Durata di sessione**: il primo loop completato fissa la griglia (massima
  durata in campioni); i loop successivi si fermano su quella lunghezza — o prima,
  chiudendoli con `FINE REC` — e non vengono mai tagliati. Un cambio di frequenza
  scarta la griglia. La riga sopra i canali mostra la durata fissata.
- **MUTE per canale**: zittisce il canale sull'uscita senza fermare il loop né
  toccare l'audio registrato; `PLAY` riparte sempre dal primo campione.
- **Un solo take alla volta**: come sull'RC-505, avviare `REC` o `OVERDUB` su un
  canale chiude il take in corso su un altro (`REC` diventa `PLAY` con quello che
  è stato registrato, l'overdub torna a `PLAY`).
- **Fine loop per canale**: il nuovo pulsante `FINE: PLAY` / `FINE: DUB` sceglie
  cosa fa il canale quando la registrazione raggiunge la durata della griglia
  (di default riproduce; con `FINE: DUB` incatena subito un overdub).
- **UNDO / REDO per canale**: due pulsanti, senza pressione prolungata.
  `UNDO` annulla l'ultimo take (registrazione o overdub); `REDO` riapplica
  l'overdub annullato. Un livello di cronologia per canale.
- **Aggiornamento indicatori**: in `Opzioni audio` si sceglie ogni quanto si
  aggiornano meter e stato (`16, 25, 50, 100, 250 ms`, salvato in
  `cindylooper.ini`). Sotto i 16 ms il programma chiede a Windows il timer a
  1 ms; la dissolvenza dei meter resta identica a ogni intervallo.
- **project.json**: nuovi campi `mute` (0/1) e `endOfLoop` (`play`/`overdub`),
  letti anche all'import.

Versioni precedenti: 0.2.1 introduce l'aggiornamento automatico dall'app;
0.2.0 esportazione/importazione del progetto con meter e master; 0.1.x il
pass-through ASIO con mixer multicanale.

## Requisiti

- Windows 10 1803 / 11 a 64 bit (gli aggiornamenti usano `tar.exe` di sistema)
- Un driver ASIO a 64 bit installato (scheda audio, interfaccia, driver virtuale...).
  Se non ce n'è, il programma può scaricare e avviare l'installer di ASIO4ALL
  (vedi [ASIO4ALL integrato](#asio4all-integrato))
- Solo per la build: connessione a internet al primo avvio (la toolchain viene scaricata)

## Build portatile (consigliata)

Su una macchina appena installata basta:

```bat
build.cmd
```

Lo script (`scripts/build.ps1`) fa tutto dentro il repository:

1. scarica **Git**, **CMake** e **GCC (winlibs)** in `work\tools\` (versioni fissate,
   niente `latest`);
2. configura il progetto con CMake (`work\build\` come directory di build);
3. compila con GCC e lascia l'eseguibile in **`bin\cindylooper.exe`**.

Non servono privilegi di amministratore, non viene installato nulla nel sistema e il
`PATH` non viene modificato in modo permanente (viene esteso solo nel processo dello
script, perché il compilatore trovi le proprie DLL).

Al primo avvio lo script scarica circa 370 MB (Git 57 MB, CMake 52 MB, GCC 263 MB) e
occupa circa 1,8 GB in `work\`; le build successive sono incrementali e funzionano anche
offline. Servono solo PowerShell 5.1 (incluso in Windows 10), `curl.exe` e `tar.exe` di
sistema (Windows 10 1803+); se mancano, lo script usa i fallback nativi di PowerShell.

Opzioni utili:

```bat
scripts\build.ps1 -SetupOnly     :: scarica solo la toolchain
scripts\build.ps1 -Force         :: riscarica e re-installa tutto
scripts\build.ps1 -BuildType Debug
scripts\build.ps1 -AsioTest      :: compila anche bin\asio-test.exe
```

`work/` e `bin/` sono in `.gitignore`: sono ricostruibili e non vanno committati.

### Pulizia

```bat
clean.cmd                  :: due domande: binari compilati e toolchain
clean.cmd -Binaries        :: elimina bin\, obj\ e work\build (senza domande)
clean.cmd -Tools           :: elimina solo work\tools e work\downloads
clean.cmd -All             :: elimina tutto
clean.cmd -All -WhatIf     :: mostra solo cosa verrebbe eliminato
```

`clean.cmd` non tocca `cindylooper.ini` né i sorgenti. Dopo una pulizia completa
la toolchain viene riscaricata al successivo `build.cmd`.

### Toolchain fissata

| Strumento | Versione | Cartella |
|-----------|----------|----------|
| Git for Windows (PortableGit) | 2.56.0.4 | `work\tools\git` |
| CMake | 4.4.5 | `work\tools\cmake` |
| winlibs GCC (posix-seh, UCRT) | 16.2.0 | `work\tools\mingw64` |

Per aggiornare una versione si modificano URL e nome file nella tabella `$Toolchain`
all'inizio di `scripts/build.ps1`. Lo script stampa lo SHA-256 di ogni archivio
scaricato; il controllo di hash *pin* non è ancora applicato.

### Git portatile e credenziali

Il Git scaricato non viene messo nel `PATH`: per usarlo manualmente serve il percorso
completo.

```bat
work\tools\git\bin\git.exe status
work\tools\git\bin\git.exe push origin main
```

La prima volta che un'operazione verso GitHub richiede credenziali, Git Credential
Manager apre la finestra *Select a credential helper*: scegli **manager**, spunta
*Always use this from now on* e premi *Select*, poi completa il login nel browser.
`wincred` e `<no helper>` non supportano più l'autenticazione GitHub e producono
`Invalid username or token`.

La credenziale viene salvata da GCM nel Windows Credential Manager ed è quindi valida
anche per il Git di sistema; se la finestra dell'helper ricompare, rispondi allo stesso
modo.

### Build con CMake già installato

Se hai già CMake e un compilatore (GCC o MSVC x64):

```bat
cmake -S . -B work\build -DCMAKE_BUILD_TYPE=Release
cmake --build work\build --parallel
```

Opzioni CMake:

- `-DASIOSDK_DIR=<path>`: usa un SDK ASIO diverso da `ASIOSDK/`
- `-DCINDYLOOPER_BUILD_ASIO_TEST=ON`: compila anche `bin\asio-test.exe`
  (`src/test-asio.cpp`, sonda per provare caricamento/scaricamento driver)

### Build con MSVC

Serve Visual Studio (o Build Tools) con il workload *Desktop development with C++*:
da *x64 Native Tools Command Prompt*:

```bat
build.bat
```

Compila in `bin\cindylooper.exe` con CRT statico (`/MT`), quindi non serve il
redistributable Visual C++. Gli oggetti intermedi finiscono in `obj\`. La variabile
`ASIOSDK` può puntare a un SDK esterno.

## Layout del repository

```
ASIOSDK/            ASIO SDK 2.3 (Steinberg, incluso nel repo con la sua licenza)
src/main.cpp        applicazione: ASIO, UI Win32, mixer di loop, progetto
src/json.h          lettore JSON minimale per project.json (import)
src/test-asio.cpp   sonda di test per load/unload del driver (opzionale)
app.rc              risorse dell'eseguibile (icona integrata)
assets/project.ico  icona dell'app e delle cartelle di progetto
assets/make-icon.ps1  rigenera project.ico (PowerShell + System.Drawing)
scripts/build.ps1   setup toolchain portatile + build
scripts/clean.ps1   rimozione di binari compilati e toolchain
build.cmd           entry point portatile (chiama lo script PowerShell)
clean.cmd           pulizia (chiama lo script PowerShell)
build.bat           build alternativa con MSVC
CMakeLists.txt
tests/              verifica tracciate: harness headless + prove della UI
tests/out/          screenshot e backup generati dalle prove (ignorata da git)
bin/                eseguibili compilati (ignorata da git)
work/               toolchain e directory di build (ignorata da git)
obj/                oggetti di build MSVC (ignorata da git)
```

## Come si usa

1. All'avvio, se non ci sono impostazioni salvate, si apre **Opzioni audio**
   insieme alla guida "CindyLooper - come si usa"; il pulsante `?` in alto a
   destra la riapre quando vuoi.
2. Scegli il driver ASIO, il canale di ingresso e di uscita, la frequenza di
   campionamento e la dimensione del buffer; `Opzioni driver` apre il pannello del
   produttore. Conferma con `OK`.
3. `AVVIA` avvia lo streaming, `FERMA` lo interrompe. I parametri si possono cambiare
   solo a stream fermo.
4. Il mixer si apre con le sue otto piste già pronte: non c'è un canale da
   aggiungere, la presa va su quella che si preme. L'ingresso selezionato viene
   sempre monitorato in uscita.
   La riga `Master` sopra i canali ha la levetta che regola il volume dell'intera
   uscita — anche lei in decibel, ferma a `0 dB` all'80% — e il meter del picco
   del mix.
5. Ogni striscia ha l'etichetta `Ch N`, una riga di stato (`Registrazione, take 2`,
   `Arresto alla fine, take 3`, `Traccia vuota`), un meter a segmenti
   (verde/giallo/rosso) sul picco del canale e quattro comandi, i tre
   dell'unità per pista più l'annullamento diretto della pista:
   - Il pulsante rotondo `▶/●`: la prima pressione avvia quello che decide
     `Azione Rec` (`REC`, `REC e PLAY`, `PLAY`, `DUB`), poi passa da
     `OVERDUB` a `PLAY` e viceversa; da fermo, con una frase registrata, riparte
     in riproduzione. Il colore del LED dice la prossima azione: rosso
     registrazione, giallo sovraincisione, verde riproduzione.
   - `STOP` ferma la pista secondo `Arresto` (uscita in fade, stop improvviso o
     fine loop) senza cancellare il loop; durante un arresto in coda una seconda
     pressione lo chiude subito. **Tenendolo premuto due secondi la pista viene
     cancellata**, cronologia inclusa, come sull'RC-505.
   - `UNDO`, a destra di `STOP` e prima della levetta, scala di un take **questa
     pista**: una pressione per ogni presa da togliere, senza armare nulla. Il
     pulsante è scuro quando c'è qualcosa da annullare e chiaro quando la storia
     è vuota; si mette a riposo anche mentre la pista sta scrivendo, perché un
     take in corso non è annullabile. Di ripristino non c'è niente: un take
     scalato torna solo risuonandolo.
   - La levetta regola il livello del canale **in decibel**: i segni sotto la
     striscia dicono il guadagno vero — `+3` in cima, `0 dB` all'80% (il segnale
     così com'è, dove la pista parte), `-12` a un quarto, `-36` quasi in fondo,
     e gli ultimi dieci pixel chiudono il canale.
   Sotto l'ultima striscia non c'è più niente: il selettore armato dell'unità è
   uscito di scena perché l'annullamento si fa sul pulsante della pista, e il
   pulsante per aggiungere canali non serve perché le piste sono già otto.
   Il take corrente si legge nella riga di stato.
   Da tastiera ogni pista ha una colonna di tre tasti, dall'alto in basso
   `cycle / stop / undo`: `1qa` per la pista 1, `2ws` per la 2, `3ed`
   per la 3 e così fino a `8ik` per l'8. Un tasto tenuto
   premuto non ripete il comando.
   Un solo canale alla volta registra o sovraincide: premere il pulsante rotondo
   su un altro canale chiude il take in corso.
6. Il tempo della sessione sta nel pannello **Tempo sessione** della finestra
   principale, sopra il mixer, e all'avvio **non c'è**: la casella `Tempo` arriva
   vuota. Gli dai un BPM in tre modi — `TAP` dalle pressioni, scrivendolo nella
   casella (solo cifre, un punto, due decimali, 40–250), oppure chiudendo il primo
   take, che deduce il BPM dalla sua durata divisa per le misure di quel canale
   (`AUTO` e `FREE` contano una misura) senza toccare la registrazione. Finché non
   c'è un BPM i comandi che contano le battute sono spenti: `Quantize`, `Count-in
   REC`, `Count-in PLAY`, `Misure del loop`, `Fade`, `Metronomo`, `TUTTI` e le
   misure per canale. Restano attivi solo `Beat` (2/4…7/4 e 5/8…15/8) e `TAP`,
   che il tempo lo possono dare. Sotto, la griglia `Misure per canale` assegna a ogni pista `AUTO`,
   `FREE` o un numero di misure (uno slot per canale esistente, quattro per
   riga); `Quantize` decide se la chiusura di un take va al confine di `MISURA`
   o di `BATTUTA`, e `Count-in REC` / `Count-in PLAY` inseriscono una misura di
   click prima di partire. Con `REC END` la registrazione resta libera — è la
   presa che fa il tempo — mentre una riproduzione rimessa in coda su una
   sessione che già suona va comunque al confine della misura, perché due piste
   che partono fra due battute non si rimettono più in tempo da sole. Le scelte si applicano appena le cambi. Nella riga di `Avvio di gruppo`, a destra di `Fade`, il tasto `Metronomo` è una chiave a scatto: premuto resta giù e il click va sul primo battere della sessione, ripremuto si rilascia; senza BPM sta zitto. Il `Beat`
   non si può cambiare mentre esiste un loop. La riga `Parametri del canale`
   sceglie la pista su cui lavorano i comandi sotto: `Partenza` e `Arresto`
   (`Track:Start Mode` / `Stop Mode`), `Azione Rec` (`Rec:Rec Action`, l'ordine
   che il pulsante rotondo percorre alla prima pressione e cosa fa una presa
   arrivata al confine del giro) e, sulla riga finale,
   `Loop sync`, `Reverse` e `One shot`.
7. `Importa progetto` carica una cartella esportata in precedenza e sostituisce
   la sessione attuale (impostazioni audio, canali, volumi e loop); `Esporta
   progetto` salva l'intera sessione in una cartella vuota: `project.json` con
   le impostazioni audio e i canali, i loop in `audio\chNN.flac` e
   `icon.ico`/`desktop.ini` per l'icona della cartella (vedi
   [Esporta e importa progetti](#esporta-e-importa-progetti)).
8. Le impostazioni audio, il tempo della sessione e l'intervallo degli
   indicatori vengono salvati in `cindylooper.ini` accanto all'eseguibile;
   canali, volumi e loop si conservano
   solo con `Esporta progetto`.
9. All'avvio il programma controlla le release GitHub: se ne trova una più
   recente della versione mostrata nella barra del titolo, chiede se aggiornare
   (vedi [Aggiornamenti automatici](#aggiornamenti-automatici)).

Note d'uso: ingresso e uscita devono stare nello stesso driver; ogni canale è mono e
registra lo stesso canale di ingresso; il loop dura al massimo 30 secondi alla
frequenza corrente (buffer allocato alla prima registrazione); i formati campione supportati
sono int16, int24, int32 e float32 LSB. Registrare richiede lo streaming attivo; in
overdub il campione memorizzato viene limitato a ±1 per evitare accumuli fuori scala.
Il primo loop completato fissa la **Loop Length** della sessione, arrotondata al numero
di misure intero successivo. Con `Loop sync` attivo — è il default di fabbrica, quindi
non devi impostare niente — le piste successive si chiudono su quella durata: se la
frase è più corta viene allungata con silenzio, se è più lunga viene tagliata al giro,
come sull'RC-505. Con `Loop sync` spento la pista ripete invece la propria frase, e
riaccendendolo riprende il giro della sessione (la coda oltre il giro non è persa).
Con `Misure del loop` fisse, invece, la griglia la decide l'impostazione e resta
anche dopo aver cancellato la pista (il `STOP` tenuto due secondi).

Chiavi in `cindylooper.ini`:

| Sezione | Chiave | Effetto |
| --- | --- | --- |
| `[Audio]` | `Driver`, `SampleRate`, `InputChannel`, `OutputChannel`, `BufferSize` | impostazioni del driver ASIO |
| `[Display]` | `IndicatorRefreshMs` | intervallo meter/stato in ms (16, 25, 50, 100, 250) |
| `[Timing]` | `BeatNumerator`, `BeatDenominator` | tempo di battuta (es. 3 e 4 = 3/4) |
| `[Timing]` | `LoopMeasures` | `Misure del loop`: 0 = AUTO, 1…32 = lunghezza fissa |
| `[Timing]` | `Quantize` | 0 = REC END, 1 = MISURA, 2 = BATTUTA |
| `[Timing]` | `CountInRec`, `CountInPlay` | count-in di una misura: 0 = OFF, 1 = ON |
| `[Timing]` | `Metronome` | metronomo a due toni: 0 = spento, 1 = attivo (il tasto resta giù) |
| `[Timing]` | `ChannelNMeasures` | `Measure` della pista N: -2 = AUTO, -1 = FREE, 1…32 = misure |

Il BPM non c'è: la sessione parte senza tempo e glielo danno `TAP`, la casella o
il primo take, quindi `cindylooper.ini` non conserva una scelta che lui non ha
fatto. Il progetto esportato invece il `bpm` lo scrive, perché lì il tempo è parte
della sessione salvata.

## Esporta e importa progetti

`Esporta progetto` chiede una cartella **vuota** e la riempie con:

```
<progetto>\
  project.json      impostazioni audio e descrizione dei canali
  audio\ch01.flac   un FLAC 24 bit mono per ogni canale con un loop (ch02, ...)
  icon.ico          icona della cartella (copia incorporata nell'eseguibile)
  desktop.ini       [.ShellClassInfo] con IconResource=icon.ico,0
```

Se lo streaming è attivo viene fermato prima di leggere i buffer, così i loop sono
stabili durante la scrittura; il messaggio finale lo ricorda. I canali senza loop
non producono file (`loopFrames: 0`, `file: null`).

La codifica FLAC usa **Media Foundation**, inclusa in Windows 10/11: non serve
ffmpeg né un codec esterno. Ogni loop viene salvato alla frequenza con cui è stato
registrato (annotata in `sampleRate`), in 24 bit.

Per l'icona la cartella viene marcata *sola lettura + sistema* e `desktop.ini`
viene nascosto e marcato di sistema; sono i requisiti classici perché Explorer
mostri l'icona personalizzata. Un `SHChangeNotify` aggiorna la vista di Explorer
subito dopo l'esportazione.

`project.json` (formato `cindylooper-project`, versione 1) contiene:

```json
{
  "format": "cindylooper-project",
  "version": 1,
  "app": "CindyLooper",
  "savedAt": "2026-12-02T14:30:00",
  "audio": {
    "driver": "ASIO4ALL v2",
    "driverVersion": 2,
    "sampleRate": 48000,
    "masterGain": 1.000,
    "requestedSampleRate": 48000,
    "inputChannel": 0,
    "outputChannel": 0,
    "bufferSize": 256,
    "inputFormat": "16 bit int",
    "outputFormat": "32 bit float",
    "streaming": false
  },
  "timing": {
    "bpm": 120.0,
    "beat": "4/4",
    "loopMeasures": 0,
    "quantize": 1,
    "countInRec": 0,
    "countInPlay": 0
  },
  "channels": [
    {
      "index": 1,
      "name": "Ch 1",
      "gain": 0.800,
      "mute": 0,
      "mode": "stopped",
      "loopFrames": 96000,
      "loopSeconds": 2.000,
      "sampleRate": 48000,
      "measures": "AUTO",
      "file": "audio/ch01.flac"
    }
  ]
}
```

`mode` è `stopped`, `rec`, `play` o `overdub`; `gain` e `masterGain` sono lineari
0–1; `mute` è 0/1. Il campo `endOfLoop` dei progetti dalla 0.3.0 alla 0.3.9 non
viene più letto: a fine giro ci pensa `Azione Rec`, che è un parametro della
sessione e resta in `cindylooper.ini`.
`timing` porta il blocco tempo della sessione: `loopMeasures` è 0 per `AUTO` o
1…32 per una lunghezza fissa, `quantize` è 0/1/2 (`REC END`/`MISURA`/`BATTUTA`) e
`countInRec`/`countInPlay` sono 0/1. `measures` è la `Measure` della pista:
`"AUTO"`, `"FREE"` o il numero di misure come testo. Un progetto esportato da una
versione senza questi campi viene importato lo stesso e usa i default.

### Importa progetto

`Importa progetto` chiede la cartella di un progetto esportato e la rilegge:

- Se la sessione attuale contiene loop, chiede conferma prima di sostituirla;
  eventuale streaming attivo viene fermato.
- `project.json` viene letto con un parser interno; se manca o non ha
  `"format": "cindylooper-project"` l'import si interrompe con un errore.
- Se il driver salvato è installato, viene caricato e ricevono i parametri del
  progetto: frequenza (in `requestedSampleRate`), canali di ingresso/uscita e
  buffer, limitati a quelli dichiarati dal driver. Il volume `masterGain` viene
  ripristinato in ogni caso. Se il driver non c'è, compare un avviso e le
  impostazioni audio attuali restano invariate.
- I loop FLAC vengono decodificati con Media Foundation e, se la loro frequenza
  differisce da quella della sessione, risamplati (interpolazione lineare) a
  quella corrente. Volume e mute di ogni canale vengono ripristinati; a fine
  giro comanda `Azione Rec`, che è della sessione e non del singolo canale.
- I canali importati partono fermi: premere il pulsante rotondo della pista per
  ascoltarli. Il campo
  `mode` di `project.json` viene ignorato all'import.
- Oltre gli 8 canali gli extra vengono ignorati; percorsi che escono dalla
  cartella del progetto e FLAC illeggibili vengono saltati. Il messaggio finale
  riassume canali e loop caricati, con gli eventuali avvisi.

## Aggiornamenti automatici

All'avvio, in un thread separato, il programma legge
`https://api.github.com/repos/andreottigiulio/cindylooper/releases/latest` e
confronta il tag con la versione compilata (`kAppVersion` in `src\main.cpp`,
mostrata anche nella barra del titolo). Se la release è più recente compare una
finestra di scelta; con `No` la versione viene annotata in `cindylooper.ini` e
non viene più riproposta.

Con `Sì`:

1. lo zip della release viene scaricato nella cartella temporanea di Windows;
2. ne viene verificato l'SHA-256 con il `digest` dichiarato da GitHub
   (CryptoAPI, nessuna libreria esterna);
3. lo zip viene scompattato con `tar.exe` incluso in Windows 10 1803 e 11;
4. il file `cindylooper.exe` in esecuzione viene rinominato in
   `cindylooper.exe.old` (Windows permette di rinominare un'immagine carica) e
   il nuovo eseguibile viene copiato al suo posto;
5. il nuovo eseguibile viene avviato con `/update-wait <pid>`: aspetta che la
   vecchia istanza chiuda, cancella `cindylooper.exe.old` e riapre il programma.

Se qualcosa va storto (rete, zip senza `cindylooper.exe`, cartelle in sola
lettura) compare il motivo e il programma resta quello precedente; un `.old`
rimasto indietro viene rimosso al successivo avvio.

Chiavi in `cindylooper.ini`, sezione `[Update]`:

| Chiave | Effetto |
| --- | --- |
| `AutoUpdate=0` | disattiva il controllo all'avvio |
| `Skipped=0.3.0` | versione già rifiutata, non viene riproposta |
| `ReleaseUrl=...` | punta il controllo a un'altra release (test) |

Vengono sostituiti solo l'eseguibile: `cindylooper.ini`, i progetti esportati e
le cartelle dell'app non vengono toccati.

## ASIO4ALL integrato

Senza alcun driver ASIO il mixer non può aprire lo streaming. In quel caso:

- `AVVIA` chiede se si vuole scaricare e installare ASIO4ALL;
- in `Opzioni audio` compare il pulsante `Installa ASIO4ALL` (compare solo
  quando l'elenco driver è vuoto) e il riquadro informativo spiega cosa fare;
- il testo di stato della finestra principale ricorda che il driver manca.

Cosa succede dopo la conferma:

1. l'installer ufficiale viene scaricato in `%TEMP%\cindylooper\` con la stessa
   HTTPS di sistema usata per gli aggiornamenti;
2. il file viene confrontato con l'SHA-256 bloccato nel codice
   (`kAsio4AllSha256`, quello dell'installer 2.22): se non corrisponde viene
   cancellato e non eseguito;
3. la procedura del produttore viene avviata così com'è — niente installazione
   silenziosa: si vede cosa viene scritto e Windows può chiedere i diritti di
   amministratore;
4. alla chiusura dell'installer l'elenco dei driver viene riletto e il programma
   dice se `ASIO4ALL v2` è disponibile.

A quel punto si seleziona ASIO4ALL nel menu `Driver` e si usa `Opzioni driver`
per collegare la periferica WDM di registrazione e riproduzione.

L'installer **non** è incluso nello zip della release: ASIO4ALL è gratuito per
l'utente finale ma la sua licenza limita la ridistribuzione commerciale, quindi
viene scaricato al momento del bisogno. Il programma non lo tocca se non quando
glielo si chiede.

## Limiti noti

- **Mixer essenziale**: massimo 8 canali, sempre tutti in vista (non si possono
  togliere né riordinare, e una pista si svuota solo col `STOP` tenuto due
  secondi), un solo canale di ingresso condiviso, niente pan, volume lineare 0-100
  (non in dB) sia
  sui canali sia sul master, che agisce solo sull'uscita e non sui meter dei
  singoli canali.
  Il meter è un picco (non RMS) su scala dB da -48 dB a 0 dB, aggiornato
  all'intervallo scelto in `Opzioni audio` (default 50 ms), e non c'è meter
  sull'ingresso monitorato.
- **Loop mono e di durata fissa**: il buffer è allocato alla prima registrazione per almeno
  30 secondi alla frequenza in uso; cambiare frequenza dopo non ridimensiona i
  buffer già allocati.
- **Presa a metà loop = solo la parte finale del loop**: su una pista dove premi
  `REC` dopo il confine la scrittura arriva fino alla fine del loop e lì si chiude
  (o incatena l'overdub); la parte iniziale della misura si aggiunge con `OVERDUB` sul secondo
  giro. I loop registrati con una build precedente la 0.3.8 restano ancorati alla
  pressione di allora: importando un progetto vecchio quella fase non si recupera.
- **Stato non persistito**: canali, volumi, master e loop vivono solo in memoria e si
  perdono alla chiusura; per conservarli si esporta il progetto.
- **Undo multilivello ma solo in RAM**: la cronologia di ogni canale conserva i
  take con un tetto di 64 MB per canale (oltre si perdono i più vecchi); non
  sopravvive alla cancellazione della pista (il `STOP` tenuto due secondi, che la
  azzera) né alla chiusura del programma.
  Un take in corso non è annullabile: l'`UNDO` agisce solo a take chiuso.
- **Tempo senza display di battute**: il BPM e la durata del loop si vedono, ma
  non c'è un contatore `battuta/misura` durante la riproduzione. Il click del
  count-in è generato dal programma (un tono di 1 kHz, accentato sul primo
  beat) e il metronomo pure (1500 Hz il `TI`, 950 Hz il `TA`): non sono audio
  dell'RC-505 e il loro livello non è regolabile; il
  count-in dura una sola misura e viene saltato quando qualche canale sta già
  suonando. Non esiste sincronia MIDI né un rhythm pattern. L'overdub è
  cumulativo: ogni passata aggiunge l'ingresso al loop e si annulla con l'`UNDO`
  della pista o cancellandola.
- **Riavvio**: fermando e riavviando lo streaming i canali mantengono il proprio
  stato; una registrazione interrotta da `FERMA` riprende all'avvio successivo.
- **Aggiornamenti**: il controllo usa l'API GitHub senza token (limite 60
  richieste/ora per IP) e sostituisce solo l'eseguibile, quindi serve un
  permesso di scrittura nella cartella dell'app; non c'è un pulsante
  "Controlla aggiornamenti" né il ritorno automatico alla versione precedente.
- Con GCC non c'è la protezione SEH attorno a `ASIOExit`/`removeCurrentDriver`
  (disponibile solo nelle build MSVC).

Il percorso audio è lock-free: buffer preallocati sul thread UI, nessuna
allocazione e nessun mutex nel callback; lo stato condiviso passa solo da atomics.

## Risoluzione problemi

- **Prima build lenta**: circa 370 MB di download e 1,8 GB di estrazione; antivirus e
  indicizzazione possono allungare i tempi. Le build successive sono incrementali.
- **`sh.exe was found in your PATH`**: capita solo lanciando CMake a mano da Git Bash,
  perché il generatore *MinGW Makefiles* non convive con `sh.exe` nel `PATH`. Usa
  `build.cmd` (lo script lo rimuove solo dal proprio processo) o avvia CMake da `cmd`.
- **Build incoerenti dopo aver cambiato compilatore o generatore**: svuota la cache con
  `clean.cmd -Binaries` (rimuove anche `work\build`) e ricompila.
- **SDK ASIO in un'altra cartella**: passa `-DASIOSDK_DIR=<percorso>` a CMake.
- **`Invalid username or token` al push**: vedi
  [Git portatile e credenziali](#git-portatile-e-credenziali).
- **"Il driver ha richiesto un reset"**: il driver ha cambiato parametri mentre lo
  stream era attivo; premere di nuovo `AVVIA`.
- **"Nessun driver ASIO" e il menu `Driver` è vuoto**: nessuna scheda espone un
  driver ASIO a 64 bit. Si può far scaricare a CindyLooper l'installer di
  ASIO4ALL (pulsante `Installa ASIO4ALL` in `Opzioni audio`) oppure installare il
  driver del produttore. Al termine l'elenco viene riletto da solo; se la
  finestra è chiusa, riaprire `Opzioni audio`.
- **Il pulsante rotondo risponde "Avvia lo streaming prima di registrare"**: è
  voluto; i canali
  registrano solo a stream attivo.
- **"Il Beat non si puo cambiare dopo aver registrato un loop"**: come
  sull'RC-505 il tempo di battuta è bloccato finché esiste un loop; cancella le
  piste (il `STOP` tenuto due secondi per ciascuna) o importa un progetto senza
  loop, e poi cambia il `Beat`.
- **Il take non si chiude sulla misura**: `Quantize` su `REC END` non sposta
  niente, la chiusura resta dove l'hai premuta; scegli `MISURA` o `BATTUTA` nel
  pannello `Tempo sessione`.
- **Due piste sembrano fuori tempo**: se la frase è stata *registrata* fra due
  battute, con `REC END` resta dov'è (l'unità fa così); `Quantize` su `MISURA` o
  `BATTUTA` quantizza anche l'inizio della registrazione. Una pista fermata e
  rimessa in coda, invece, non può più uscire dal tempo: parte dal confine della
  misura in corso. Per rimettere giu tutto insieme dall'inizio usa `TUTTI
  AVVIA/STOP`.
- **Un canale non si sente**: controlla che non sia in `STOP`, che il volume non sia
  a zero e che il loop sia stato registrato (`FINE REC`).
- **Un driver instabile fa chiudere l'app allo scaricamento**: nelle build GCC manca la
  protezione SEH attorno a `ASIOExit` (vedi [Limiti noti](#limiti-noti)).
- **La cartella esportata non mostra l'icona**: la cartella deve restare marcata
  *sola lettura + sistema* e contenere `desktop.ini` e `icon.ico`; se hai copiato
  la cartella dopo l'esportazione, premi `F5` in Explorer o riapri la finestra.
- **L'esportazione segnala un errore**: se ci sono loop FLAC, serve Media
  Foundation (Windows 10/11 la include). Controlla anche che la cartella scelta
  fosse vuota e scrivibile.
- **L'import avvisa che il driver del progetto non è stato trovato**: quel
  driver non è installato su questa macchina. Canali e loop vengono caricati lo
  stesso; apri `Opzioni audio`, scegli un driver e conferma, poi premi `AVVIA`.
- **Un loop importato non si sente**: i canali importati partono fermi e con
  il volume salvato; premi il pulsante rotondo della pista e controlla la
  levetta. Se il progetto era stato salvato con il canale mutato (il campo
  `mute` di `project.json`, che nell'interfaccia non ha più un pulsante `MUTE`),
  la pista resta muta finché non la cancelli col `STOP` tenuto due secondi.

## Roadmap

- Rimozione/riordino dei canali, nome e pan per canale, volumi in dB.
- Persistenza di canali, volumi e loop in `cindylooper.ini` (o file dedicato).
- Per canale: `OneShot`, `Reverse`, pan e livello in dB.
- Avvio/arresto di gruppo (`ALL START` / `ALL STOP`, `StartMode`).
- Effetti `INPUT`/`TRACK` (FX A-C, MULTI/SINGLE), poi rhythm e MIDI.
- Meter dell'ingresso e valori numerici (percentuale o dB) sulle strisce.
- Mix ingresso + loop con livelli regolabili.

## Convenzioni di codice

Identificatori e commenti in inglese, stringhe dell'interfaccia in italiano (come
indicato in testa a `src/main.cpp`).

## Licenze

- `ASIOSDK/` è distribuito da Steinberg con la propria licenza: vedi
  `ASIOSDK/LICENSE.txt` e i PDF inclusi (in particolare le linee guida per l'uso del
  marchio ASIO).
- ASIO4ALL è un driver gratuito di Michael Tippach, distribuito dal suo sito
  ufficiale: CindyLooper lo scarica e avvia l'installer solo su richiesta, e non
  lo include nella release perché la licenza limita la ridistribuzione
  commerciale.
- I tre corpi di scrittura DejaVu (`assets/fonts/DejaVuSans.ttf`,
  `DejaVuSans-Bold.ttf`, `DejaVuSansMono.ttf`) sono incorporati nell'eseguibile come
  risorsa: il programma resta un file solo e non installa nulla. Sono distribuiti con
  la licenza libera di Bitstream/Vera, riprodotta in
  `assets/fonts/LICENSE_DEJAVU.TXT`.
- Il codice dell'applicazione **non ha ancora una licenza**: da scegliere prima di
  distribuire binari o accettare contributi esterni.
