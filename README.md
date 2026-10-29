# CindyLooper

Host ASIO minimale per Windows con pass-through audio e un looper in fase embrionale.
Carica un singolo driver ASIO, prende un canale di ingresso e lo manda a un canale di
uscita dello stesso driver, con la possibilità di registrare e ripetere un loop.

> Stato: **in sviluppo**. Il pass-through e la gestione del driver sono usabili; il
> looper funziona solo come prova (vedi [Limiti noti](#limiti-noti)).

## Requisiti

- Windows 10 / 11 a 64 bit
- Un driver ASIO a 64 bit installato (scheda audio, interfaccia, driver virtuale...)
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
src/main.cpp        applicazione: ASIO, UI Win32, looper
src/test-asio.cpp   sonda di test per load/unload del driver (opzionale)
scripts/build.ps1   setup toolchain portatile + build
scripts/clean.ps1   rimozione di binari compilati e toolchain
build.cmd           entry point portatile (chiama lo script PowerShell)
clean.cmd           pulizia (chiama lo script PowerShell)
build.bat           build alternativa con MSVC
CMakeLists.txt
bin/                eseguibili compilati (ignorata da git)
work/               toolchain e directory di build (ignorata da git)
obj/                oggetti di build MSVC (ignorata da git)
```

## Come si usa

1. All'avvio, se non ci sono impostazioni salvate, si apre **Opzioni audio**.
2. Scegli il driver ASIO, il canale di ingresso e di uscita, la frequenza di
   campionamento e la dimensione del buffer; `Opzioni driver` apre il pannello del
   produttore. Conferma con `OK`.
3. `AVVIA` avvia lo streaming, `FERMA` lo interrompe. I parametri si possono cambiare
   solo a stream fermo.
4. `REC` registra dall'ingresso; premendolo di nuovo la registrazione si chiude e il
   loop parte in riproduzione (l'ingresso continua a passare in uscita).
5. Le impostazioni audio vengono salvate in `cindylooper.ini` accanto all'eseguibile.

Note d'uso: ingresso e uscita devono stare nello stesso driver; è gestito un solo
canale per direzione; i formati campione supportati sono int16, int24, int32 e
float32 LSB.

## Limiti noti

- **Looper non real-time safe**: in registrazione il callback audio fa `push_back`
  su un `std::vector` senza lock (possibili glitch o crash per riallocazione e data
  race); in riproduzione prende un `std::mutex` dentro il callback.
- **Nessuno stop reale del loop**: dopo la registrazione il tasto mostra `STOP`, ma
  premendolo si ricomincia da capo azzerando il buffer; `LooperMode::STOPPED` non
  viene mai raggiunto dall'interfaccia.
- La durata del loop è quella della registrazione: niente misure/BPM, metronomo,
  overdub o undo.
- Un solo loop e un solo canale per direzione; nessun mixer tra ingresso e loop.
- Con GCC non c'è la protezione SEH attorno a `ASIOExit`/`removeCurrentDriver`
  (disponibile solo nelle build MSVC).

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
- **Un driver instabile fa chiudere l'app allo scaricamento**: nelle build GCC manca la
  protezione SEH attorno a `ASIOExit` (vedi [Limiti noti](#limiti-noti)).

## Roadmap

- Buffer del loop preallocato e lock-free (atomics), niente allocazioni né mutex nel
  thread audio.
- Macchina a stati REC/PLAY/STOP corretta, con etichette coerenti.
- Lunghezza loop configurabile (misure/BPM), metronomo e overdub.
- Mix ingresso + loop in uscita con livelli regolabili.

## Convenzioni di codice

Identificatori e commenti in inglese, stringhe dell'interfaccia in italiano (come
indicato in testa a `src/main.cpp`).

## Licenze

- `ASIOSDK/` è distribuito da Steinberg con la propria licenza: vedi
  `ASIOSDK/LICENSE.txt` e i PDF inclusi (in particolare le linee guida per l'uso del
  marchio ASIO).
- Il codice dell'applicazione **non ha ancora una licenza**: da scegliere prima di
  distribuire binari o accettare contributi esterni.
