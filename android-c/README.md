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

## Stato

Il catalogo nativo contiene 100 varianti e include strumenti di testo, codifica, dati, calcolo, date, colori e sicurezza, oltre alla guida e ai termini. Immagini e Video usa MediaStore Android per selezionare i file, applica conversioni/trasformazioni PNG, taglia video MP4 e genera QR PNG; i risultati vengono pubblicati in `Download/CronoTools`. L'encoder QR e limitato a 17 caratteri ASCII. Versione 1.0.1 (versionCode 2): verificata su emulatore Android 15 arm64 (avvio, navigazione, tastiera, esecuzione strumenti, richiesta permessi foto, salvataggio QR in Download). Il taglio video e le trasformazioni immagine non sono stati provati con file reali.
