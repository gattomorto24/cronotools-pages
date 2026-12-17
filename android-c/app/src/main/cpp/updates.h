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
} UpdateState;

typedef struct {
    UpdateState state;
    char installed[32];   /* versione installata */
    char version[32];     /* versione dell'ultima release, se indicata */
    char name[128];       /* nome dell'ultima release */
    char page[300];       /* pagina della release */
    char apk[400];        /* link diretto all'APK, se allegato */
} UpdateInfo;

void updates_init(void);              /* dal thread principale, dopo platform_init */
void updates_check(void);             /* avvia il controllo in sottofondo */
void updates_get(UpdateInfo *out);
int updates_take_notice(void);        /* 1 una sola volta quando un controllo trova una novità */

#endif
