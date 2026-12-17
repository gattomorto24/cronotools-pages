#ifndef CRONOTOOLS_UPDATES_H
#define CRONOTOOLS_UPDATES_H

/* Controllo delle release pubblicate sul repository GitHub dell'app. */

#define UPDATES_REPO "gattomorto24/cronotools-pages"

typedef enum {
    UPD_IDLE,       /* mai controllato */
    UPD_CHECKING,
    UPD_LATEST,     /* la versione installata è la più recente */
    UPD_AVAILABLE,  /* c'è una versione più nuova */
    UPD_UNKNOWN,    /* c'è una release ma senza numero di versione */
    UPD_NONE,       /* nessuna release pubblicata */
    UPD_ERROR,
    UPD_DOWNLOADING,/* l'APK della nuova versione si sta scaricando */
    UPD_READY,      /* APK scaricato: si può installare */
    UPD_DL_ERROR,   /* download non riuscito */
} UpdateState;

typedef struct {
    UpdateState state;
    char installed[32];   /* versione installata */
    char version[32];     /* versione dell'ultima release, se indicata */
    char name[128];       /* nome dell'ultima release */
    char page[300];       /* pagina della release */
    char apk[400];        /* link diretto all'APK, se allegato */
    long long done, total;/* avanzamento del download in byte (total 0 se ignoto) */
    char file[300];       /* content:// dell'APK scaricato */
} UpdateInfo;

void updates_init(void);              /* dal thread principale, dopo platform_init */
void updates_check(void);             /* avvia il controllo in sottofondo */
void updates_get(UpdateInfo *out);
int updates_take_notice(void);        /* 1 una sola volta quando un controllo trova una novità */
void updates_download(void);          /* scarica l'APK della nuova versione in Download/CronoTools */
int updates_take_install(char *uri, int size); /* 1 una volta, a download finito: va aperto l'installer */

#endif
