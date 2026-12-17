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
| `pages.c` | home (completa e minimale), Strumenti, kit testo, articoli |
| `tools.c` | Converti, Ridimensiona, Ritaglia, Ruota, Specchia, Filtri, Colora, Taglia video, QR Code |
| `imaging.c`, `media.c` | elaborazione immagini, decodifica/salvataggio, taglio video senza ricodifica |
| `qr.c` | encoder QR completo (versioni 1-40, livelli L/M/Q/H) con stili di punti e angoli |
| `updates.c` | controllo delle release GitHub in un thread separato |
| `platform.c` | servizi Android via JNI (appunti, MediaStore, codifica, link) |
| `content.c`, `catalog.c` | testi del sito e catalogo dei 100 strumenti di testo |

I file salvati finiscono in `Download/CronoTools`.

## Versione e aggiornamenti

La versione dell'app segue quella del sito: ora **3.6.1** (versionCode 361), in `app/build.gradle`.

In Impostazioni → Aggiornamenti l'app legge le release di `gattomorto24/cronotools-pages` dall'API di GitHub (all'avvio, se attivo, oppure a richiesta). Per farla riconoscere come aggiornamento, una release deve:

- avere il numero di versione nel tag o nel titolo (per esempio tag `v3.6.2`);
- allegare il file `.apk`.

Se la versione è più alta di quella installata, l'app mostra "Disponibile la versione …" e il pulsante "Scarica APK", che apre il download nel browser. Le release senza numero (come l'attuale `debug`) vengono mostrate con il loro link, ma non confrontate.

Note: `media_tools.c`/`.h` appartengono alla versione precedente e non vengono più compilati.
