# CronoTools Android C

App Android nativa basata su `NativeActivity`, OpenGL ES 2 e codice C. Non contiene sorgenti Java o Kotlin.

## Build

Prerequisiti: JDK 21, Android SDK Platform 36, Build Tools 36.1.0, NDK 29.0.14206865 e CMake 3.22.1.

```sh
./gradlew :app:assembleDebug
```

L'APK debug viene creato in `app/build/outputs/apk/debug/app-debug.apk`. Il package e `it.cronotools.nativeapp`; l'APK corrente e destinato ad `arm64-v8a` (API minima 30).

## Test host delle utility

Su macOS o Linux con Clang:

```sh
clang -std=c11 -Wall -Wextra -Wpedantic -Werror \
  app/src/main/cpp/utilities.c app/src/main/cpp/qr.c tests/utilities_test.c -lm -o /tmp/cronotools-utilities-test
/tmp/cronotools-utilities-test
```

## Struttura

L'interfaccia è disegnata interamente in C su OpenGL ES 2 e riprende il sito CronoTools (design CronoGlass, temi, testi e funzioni). Non carica pagine HTML: il sito è servito solo come riferimento.

| File | Ruolo |
| --- | --- |
| `main.c` | finestra, EGL, input, ciclo dei frame |
| `gfx.c` | renderer a lotti (forme SDF, ombre, testo, immagini, sfondo aurora) |
| `font.c` | font di sistema rasterizzato in un atlante, impaginazione del testo |
| `icons.c` | icone e logo da path SVG |
| `ui.c` | widget immediate-mode: vetro, pulsanti, interruttori, cursori, campi, tendine |
| `app.c` | navigazione, CronoBar con menu e impostazioni, galleria, selettore colori |
| `pages.c` | home (completa e minimale), Strumenti, kit testo, articoli, Info con schede Mobile/Web |
| `tools.c` | Converti, Ridimensiona, Ritaglia, Ruota, Specchia, Filtri, Colora, Taglia video, QR Code |
| `imaging.c`, `media.c` | elaborazione immagini, decodifica/salvataggio, taglio video senza ricodifica |
| `qr.c` | encoder QR completo (versioni 1-40, livelli L/M/Q/H) con stili di punti e angoli |
| `updates.c` | controllo delle release GitHub e download dell'APK in thread separati |
| `platform.c` | servizi Android via JNI (appunti, MediaStore, codifica, link) |
| `content.c`, `catalog.c` | testi del sito e catalogo dei 100 strumenti di testo |
| `release_notes.c` | note di rilascio dell'app (scheda Mobile della pagina Info) |

I file salvati finiscono in `Download/CronoTools`.

## Tastiera

Una vista nativa non riceve testo: `ANativeActivity_showSoftInput` viene ignorata da Android (la vista non ha il focus) e i caratteri senza tasto, come accenti ed €, andrebbero persi. Per questo `platform.c` crea via JNI, sul thread principale, un `EditText` invisibile che riceve il testo della tastiera; `ui_field` lo legge a ogni frame. Al thread principale si arriva con una pipe registrata sul suo `ALooper`, catturato nelle callback di `NativeActivity`.

## Modalità minimale

Come sul sito (`css/ios-minimal.css`, `js/ios-minimal.js`), la modalità minimale usa lo stile iOS: barra a tutta larghezza trasparente in cima, che diventa piena con una linea sottile quando i contenuti le passano sotto; titolo grande in ogni pagina che si riduce nel titolo piccolo della barra (con aggancio a fine scorrimento); tab bar in basso con CronoTools, Converti, Strumenti, Info e Altro. In questa modalità CronoGlass è spento, come sul sito.

## Note di rilascio

La pagina Info ha due schede: **Mobile** (`release_notes.c`) e **Web** (le note del sito in `content.c`, da `info/index.html`). Le versioni restano allineate: ogni versione compare in entrambe le schede; se non cambia nulla su un lato, la sua voce lo dice ("Le modifiche principali di questa versione non riguardano la versione web/mobile").

## Versione e aggiornamenti

La versione dell'app segue quella del sito: ora **3.6.3** (versionCode 363), in `app/build.gradle`.

In Impostazioni → Aggiornamenti l'app legge le release di `gattomorto24/cronotools-pages` dall'API di GitHub (all'avvio, se attivo, oppure a richiesta). Per farla riconoscere come aggiornamento, una release deve:

- avere il numero di versione nel tag o nel titolo (per esempio tag `v3.6.2`);
- allegare il file `.apk`.

Se la versione è più alta di quella installata, l'app mostra "Disponibile la versione …" e il pulsante "Aggiorna": l'APK si scarica dentro l'app (con la barra di avanzamento) in `Download/CronoTools`, poi si apre la finestra di installazione di Android. La prima volta Android chiede di consentire l'installazione da CronoTools (permesso `REQUEST_INSTALL_PACKAGES`). Le release senza numero (come l'attuale `debug`) vengono mostrate con il loro link, ma non confrontate.

Gli APK vanno firmati sempre con la stessa chiave, altrimenti Android rifiuta l'aggiornamento.

Note: `media_tools.c`/`.h` appartengono alla versione precedente e non vengono più compilati.
