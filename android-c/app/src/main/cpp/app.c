/* Nucleo dell'app: navigazione, CronoBar con i suoi due menu, impostazioni salvate,
 * galleria del dispositivo e foglio dei colori. */
#include "app.h"
#include "updates.h"
#include "media.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

const MainTool main_tools[T_COUNT] = {
    {"Converti", "PNG, JPG, PDF e altri formati", 0x007aff, ICON_CONVERT, PG_CONVERT},
    {"Ridimensiona", "Cambia le dimensioni", 0x34c759, ICON_RESIZE, PG_RESIZE},
    {"QR Code", "Crea e personalizza", 0x636366, ICON_QR, PG_QR},
    {"Ritaglia", "Taglia la parte che serve", 0x0a84ff, ICON_CROP, PG_CROP},
    {"Ruota", "Gira di qualsiasi angolo", 0xff3b30, ICON_ROTATE, PG_ROTATE},
    {"Specchia", "Capovolgi in orizzontale o verticale", 0x5856d6, ICON_FLIP, PG_FLIP},
    {"Filtri", "Effetti e regolazioni", 0xaf52de, ICON_FILTERS, PG_FILTERS},
    {"Colora", "Versione monocolore", 0xff2d55, ICON_COLOR, PG_COLOR},
    {"Taglia video", "Ritaglia una clip", 0xff9500, ICON_VIDEO, PG_VIDEO},
};

int app_usage_n[T_COUNT];
long long app_usage_t[T_COUNT];
Layout L;

/* ---------- pila delle pagine ---------- */

typedef struct {
    PageId page;
    int arg;
    Scroll scroll;
    float pending_scroll;
} Entry;

static Entry stack[24];
static int depth = 1;
static float transition = 1, trans_dir = 1;
static int menu, menu_target;          /* 0 nessuno, 1 navigazione, 2 impostazioni */
static float menu_t, menu_v;
static Scroll settings_scroll;

static Entry *top_entry(void) { return &stack[depth - 1]; }
int app_page_arg(void) { return top_entry()->arg; }
void app_page_scroll_to(float y) { top_entry()->pending_scroll = y; }

static int tool_of_page(PageId page) {
    for (int i = 0; i < T_COUNT; ++i) if (main_tools[i].page == page) return i;
    return -1;
}

void app_open(PageId page, int arg) {
    ui_unfocus();
    menu_target = 0;
    if (page == PG_HOME) depth = 1;
    else if (depth < 24) depth++;
    Entry *e = top_entry();
    memset(e, 0, sizeof(*e));
    e->page = page;
    e->arg = arg;
    e->pending_scroll = -1;
    transition = 0;
    trans_dir = 1;
    int t = tool_of_page(page);
    if (t >= 0) {
        app_usage_n[t]++;
        app_usage_t[t] = (long long)time(NULL);
        app_save();
    }
    tools_on_enter(page);
}

void app_back(void) {
    ui_unfocus();
    if (depth > 1) {
        depth--;
        transition = 0;
        trans_dir = -1;
        tools_on_enter(top_entry()->page);
    }
}

/* ---------- salvataggio ---------- */

static void settings_path(char *out, size_t size) { snprintf(out, size, "%s/settings.txt", platform_data_dir()); }

void app_save(void) {
    char path[600];
    settings_path(path, sizeof(path));
    FILE *f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "theme %s\nglass %d\nopacity %d\nminimal %d\nbottom %d\n", themes[S.theme].id, S.glass,
            S.glass_opacity, S.minimal, S.bottom_bar);
    fprintf(f, "transparency %d\nborders %d\nbold %d\nsaturated %d\nmonochrome %d\nmotion %d\ncontrast %d\n",
            S.transparency, S.borders, S.bold, S.saturated, S.monochrome, S.motion, S.contrast);
    fprintf(f, "updates %d\n", S.auto_update);
    for (int i = 0; i < T_COUNT; ++i) fprintf(f, "usage %d %d %lld\n", i, app_usage_n[i], app_usage_t[i]);
    fclose(f);
}

void app_load(void) {
    char path[600];
    settings_path(path, sizeof(path));
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char key[32], value[64];
        if (sscanf(line, "%31s %63s", key, value) != 2) continue;
        int v = atoi(value);
        if (!strcmp(key, "theme")) {
            for (int i = 0; i < THEME_COUNT; ++i) if (!strcmp(themes[i].id, value)) S.theme = i;
        } else if (!strcmp(key, "glass")) S.glass = v;
        else if (!strcmp(key, "opacity")) S.glass_opacity = v;
        else if (!strcmp(key, "minimal")) S.minimal = v;
        else if (!strcmp(key, "bottom")) S.bottom_bar = v;
        else if (!strcmp(key, "transparency")) S.transparency = v;
        else if (!strcmp(key, "borders")) S.borders = v;
        else if (!strcmp(key, "bold")) S.bold = v;
        else if (!strcmp(key, "saturated")) S.saturated = v;
        else if (!strcmp(key, "monochrome")) S.monochrome = v;
        else if (!strcmp(key, "motion")) S.motion = v;
        else if (!strcmp(key, "contrast")) S.contrast = v;
        else if (!strcmp(key, "updates")) S.auto_update = v;
        else if (!strcmp(key, "usage")) {
            int i, n;
            long long t;
            if (sscanf(line, "usage %d %d %lld", &i, &n, &t) == 3 && i >= 0 && i < T_COUNT) {
                app_usage_n[i] = n;
                app_usage_t[i] = t;
            }
        }
    }
    fclose(f);
}

/* ---------- aiuti di testo ---------- */

Color tool_color(uint32_t rgb) { return col_hex(rgb, 1); }

float label_caps(const char *text, float x, float y, Color c) {
    char up[160];
    int n = 0;
    for (const char *p = text; *p && n < 158; ++p) {
        unsigned char ch = (unsigned char)*p;
        if (ch >= 'a' && ch <= 'z') ch = (unsigned char)(ch - 32);
        else if (ch == 0xC3 && p[1] && (unsigned char)p[1] >= 0xA0 && (unsigned char)p[1] <= 0xBF) {
            up[n++] = (char)ch;
            ch = (unsigned char)(p[1] - 0x20);
            p++;
        }
        up[n++] = (char)ch;
    }
    up[n] = '\0';
    Font f = FT(12, 750, 0.08f);
    font_draw(f, x, y, up, -1, c);
    return y + font_line_height(f);
}

float section_title(const char *text, float y) {
    Font f = FT(28, 800, -0.03f);
    float h = text_wrap(f, text, L.x, y, L.w, 34, P.text, ALIGN_LEFT, 1);
    return y + h + 14;
}

/* ---------- modalità minimale: barre in stile iOS ---------- */

#define IOS_BAR 56.0f     /* barra di navigazione (sotto la barra di stato) */
#define IOS_TITLE 52.0f   /* blocco del titolo grande */
#define IOS_TAB 64.0f     /* tab bar */

static char nav_title[80];
static int title_seen;          /* questo frame la pagina ha disegnato un titolo grande */
static float title_y = -1;      /* posizione del titolo grande nel contenuto */
static float page_scroll;       /* scorrimento della pagina corrente */

static float ios_bar_bottom(void) { return ui.inset[0] + IOS_BAR; }

float app_tabbar_height(void) {
    return S.minimal && ui.w <= 700 ? IOS_TAB + ui.inset[2] : 0;
}

float large_title(const char *title, float y) {
    snprintf(nav_title, sizeof(nav_title), "%s", title);
    title_seen = 1;
    title_y = y;
    /* il titolo scivola sotto la barra e lì viene tagliato */
    ui_push_clip(0, ios_bar_bottom() + page_scroll, ui.w, 1e6f);
    Font f = FT(34, 700, 0.01f);
    ui_text_fit(f, L.x, y + (IOS_TITLE - font_line_height(f)) * 0.5f, L.w, title, P.text);
    ui_pop_clip();
    return y + IOS_TITLE + 4;
}

float page_header(const char *title, const char *subtitle, float y) {
    if (S.minimal) {
        y = large_title(title, y);
        if (subtitle) y += ui_para(F(15, 450), subtitle, L.x, y, L.w, 21, P.text2) + 4;
        return y + 16;
    }
    float h = text_wrap(TXT_TITLE, title, L.x, y, L.w, 40, P.text, ALIGN_LEFT, 1);
    y += h + 6;
    if (subtitle) y += ui_para(F(16, 450), subtitle, L.x, y, L.w, 22, P.text2) + 4;
    return y + 18;
}

/* ---------- CronoBar e menu ---------- */

typedef struct { const char *label; IconId icon; uint32_t color; PageId page; } NavItem;
static const NavItem nav_items[] = {
    {"Home", ICON_HOME, 0x0a84ff, PG_HOME},
    {"Strumenti", ICON_TOOLBOX, 0x636366, PG_TOOLS},
    {"Converti", ICON_CONVERT, 0x007aff, PG_CONVERT},
    {"Filtri", ICON_FILTERS, 0xaf52de, PG_FILTERS},
    {"Ritaglia", ICON_CROP, 0x0a84ff, PG_CROP},
    {"Ridimensiona", ICON_RESIZE, 0x34c759, PG_RESIZE},
    {"Taglia Video", ICON_VIDEO, 0xff9500, PG_VIDEO},
    {"Guida motozappa", ICON_SPROUT, 0x4c6a3d, PG_GUIDE},
    {"Termini", ICON_FILE, 0x636366, PG_TERMS},
    {"FAQ", ICON_HELP, 0x5856d6, PG_FAQ},
    {"Info", ICON_INFO, 0xff9500, PG_INFO},
};
#define NAV_COUNT ((int)(sizeof(nav_items) / sizeof(nav_items[0])))

static float bar_geometry(float *x, float *y, float *w) {
    float bw = fminf(ui.w * 0.94f, 600);
    *x = (ui.w - bw) * 0.5f;
    *w = bw;
    const float h = 60;
    *y = S.bottom_bar && !S.minimal ? ui.h - ui.inset[2] - 10 - h : ui.inset[0] + 8;
    return h;
}

static int toggle_row(const char *label, const char *note, int *value, float x, float y, float w, int highlight) {
    float h = note ? 62 : 52;
    if (highlight) {
        gfx_rrect(x, y, w, h, 16, col_alpha(P.accent, 0.14f));
        gfx_rrect_border(x, y, w, h, 16, 1, P.accent);
    } else {
        gfx_rrect(x, y, w, h, 16, P.dark ? col_rgba(1, 1, 1, 0.06f) : col_rgba(0, 0, 0, 0.04f));
        if (S.borders || S.contrast) gfx_rrect_border(x, y, w, h, 16, 1, col_alpha(P.text, 0.4f));
    }
    Font f = F(15, 650);
    if (note) {
        font_draw(f, x + 16, y + 11, label, -1, P.text);
        font_draw(F(11.5f, 450), x + 16, y + 34, note, -1, col_alpha(P.text, 0.7f));
    } else font_draw(f, x + 16, y + (h - font_line_height(f)) * 0.5f, label, -1, P.text);
    int changed = ui_toggle(value, x + w - 51 - 14, y + (h - 31) * 0.5f);
    if (!changed && ui_clicked(x, y, w - 80, h)) { *value = !*value; changed = 1; }
    return changed;
}

static float updates_section(float x, float y, float w, int *changed) {
    UpdateInfo u;
    updates_get(&u);
    y = label_caps("Aggiornamenti", x, y + 14, P.text2) + 8;
    Color row = P.dark ? col_rgba(1, 1, 1, 0.06f) : col_rgba(0, 0, 0, 0.04f);
    gfx_rrect(x, y, w, 52, 16, row);
    font_draw(F(15, 650), x + 16, y + (52 - font_line_height(F(15, 650))) * 0.5f, "Versione installata", -1, P.text);
    ui_text_right(F(15, 700), x + w - 16, y + (52 - font_line_height(F(15, 700))) * 0.5f, u.installed, P.text2);
    y += 60;
    if (toggle_row("Controlla all’avvio", "Cerca nuove release su GitHub", &S.auto_update, x, y, w, 0)) *changed = 1;
    y += 70;
    char line1[200] = "", line2[200] = "";
    Color tone = P.text;
    char size_done[32], size_total[32];
    media_format_size((unsigned long long)u.done, size_done, sizeof(size_done));
    media_format_size((unsigned long long)u.total, size_total, sizeof(size_total));
    switch (u.state) {
    case UPD_IDLE: snprintf(line1, sizeof(line1), "Non ancora controllato"); snprintf(line2, sizeof(line2), "Tocca il pulsante per cercare l’ultima release."); break;
    case UPD_CHECKING: snprintf(line1, sizeof(line1), "Controllo in corso…"); snprintf(line2, sizeof(line2), "Collegamento a GitHub"); ui.dirty = 1; break;
    case UPD_LATEST: snprintf(line1, sizeof(line1), "Hai l’ultima versione"); snprintf(line2, sizeof(line2), "Ultima release: %s", u.version); tone = col_hex(0x34c759, 1); break;
    case UPD_AVAILABLE: snprintf(line1, sizeof(line1), "Disponibile la versione %s", u.version); snprintf(line2, sizeof(line2), "%s", u.name); tone = P.accent; break;
    case UPD_UNKNOWN: snprintf(line1, sizeof(line1), "Ultima release: %s", u.name); snprintf(line2, sizeof(line2), "Non indica un numero di versione"); break;
    case UPD_NONE: snprintf(line1, sizeof(line1), "Nessuna release pubblicata"); snprintf(line2, sizeof(line2), "Il repository non ha ancora release."); break;
    case UPD_DOWNLOADING:
        snprintf(line1, sizeof(line1), "Scaricamento della versione %s…", u.version);
        if (u.total > 0) snprintf(line2, sizeof(line2), "%s di %s", size_done, size_total);
        else snprintf(line2, sizeof(line2), "%s scaricati", size_done);
        tone = P.accent;
        break;
    case UPD_READY: snprintf(line1, sizeof(line1), "Versione %s pronta", u.version); snprintf(line2, sizeof(line2), "Conferma l’installazione nella finestra di Android."); tone = col_hex(0x34c759, 1); break;
    case UPD_DL_ERROR: snprintf(line1, sizeof(line1), "Download non riuscito"); snprintf(line2, sizeof(line2), "Controlla la connessione e riprova."); tone = col_hex(0xff3b30, 1); break;
    default: snprintf(line1, sizeof(line1), "Impossibile contattare GitHub"); snprintf(line2, sizeof(line2), "Controlla la connessione e riprova."); tone = col_hex(0xff3b30, 1); break;
    }
    float box_h = u.state == UPD_DOWNLOADING ? 82 : 66;
    gfx_rrect(x, y, w, box_h, 16, row);
    ui_text_fit(F(15, 700), x + 16, y + 12, w - 32, line1, tone);
    ui_text_fit(F(12.5f, 450), x + 16, y + 38, w - 32, line2, col_alpha(P.text, 0.7f));
    if (u.state == UPD_DOWNLOADING) {
        /* barra di avanzamento; senza dimensione nota scorre avanti e indietro */
        float bx = x + 16, bw2 = w - 32, by2 = y + 64;
        gfx_rrect(bx, by2, bw2, 6, 3, col_alpha(P.text, 0.12f));
        if (u.total > 0) {
            float f = fminf(1, (float)u.done / (float)u.total);
            gfx_rrect(bx, by2, fmaxf(6, bw2 * f), 6, 3, P.accent);
        } else {
            float t = 0.5f + 0.5f * sinf(ui.time * 3);
            gfx_rrect(bx + (bw2 - bw2 * 0.3f) * t, by2, bw2 * 0.3f, 6, 3, P.accent);
        }
        ui.dirty = 1;
    }
    y += box_h + 10;
    int busy = u.state == UPD_CHECKING || u.state == UPD_DOWNLOADING;
    int can_update = (u.state == UPD_AVAILABLE || u.state == UPD_DL_ERROR) && u.apk[0];
    int can_install = u.state == UPD_READY && u.file[0];
    int open_page = u.state == UPD_UNKNOWN && (u.apk[0] || u.page[0]);
    int second = can_update || can_install || open_page;
    float bw = second ? (w - 8) / 2 : w;
    if (ui_button_ghost(busy ? "Attendi…" : second ? "Ricontrolla" : "Cerca aggiornamenti", ICON_ROTATE_RIGHT, x, y, bw, 46) && !busy)
        updates_check();
    if (can_update && ui_button(u.state == UPD_DL_ERROR ? "Riprova" : "Aggiorna", ICON_DOWNLOAD, x + bw + 8, y, bw, 46))
        updates_download();
    if (can_install && ui_button("Installa", ICON_DOWNLOAD, x + bw + 8, y, bw, 46)) {
        if (!platform_install_apk(u.file)) ui_toast("Impossibile aprire l’installazione.");
    }
    if (open_page && ui_button("Apri release", ICON_LINK, x + bw + 8, y, bw, 46)) {
        if (!platform_open_url(u.page)) ui_toast("Impossibile aprire il link.");
    }
    y += 54;
    y += ui_para(F(11.5f, 450), "Le release arrivano da github.com/" UPDATES_REPO ". L’aggiornamento si scarica nell’app (in Download/CronoTools) e poi Android chiede di installarlo.",
                 x + 4, y + 4, w - 8, 16, col_alpha(P.text, 0.65f));
    return y + 8;
}

static float settings_content(float x, float y, float w) {
    int changed = 0;
    Font lf = F(13, 700);
    font_draw(lf, x, y + 8, "Lingua", -1, P.text);
    ui_chip("ITA", 1, x + 70, y, 64, 32);
    y += 46;
    int glass = GLASS_ON;
    if (toggle_row("CronoGlass", S.minimal ? "Non disponibile in modalità minimale" : "Spento: design Classico", &glass, x, y, w, !S.minimal)) {
        if (!S.minimal) { S.glass = glass; changed = 1; }
        else ui_toast("Non disponibile in modalità minimale");
    }
    y += 72;
    gfx_rrect(x, y, w, 96, 16, P.dark ? col_rgba(1, 1, 1, 0.06f) : col_rgba(0, 0, 0, 0.04f));
    char pct[16];
    snprintf(pct, sizeof(pct), "%d%%", S.glass_opacity);
    font_draw(F(15, 650), x + 16, y + 12, "Opacità del vetro", -1, GLASS_ON ? P.text : P.text3);
    ui_text_right(F(15, 650), x + w - 16, y + 12, pct, GLASS_ON ? P.text : P.text3);
    float v = (float)S.glass_opacity;
    if (ui_slider(901, &v, 0, 100, 1, x + 16, y + 38, w - 32)) { S.glass_opacity = (int)v; changed = 1; }
    font_draw(F(11.5f, 450), x + 16, y + 72, "Più è bassa, più si vede il contenuto sotto", -1, col_alpha(P.text, 0.7f));
    y += 108;
    y = label_caps("Layout", x, y + 10, P.text2) + 8;
    if (toggle_row("Modalità minimale", NULL, &S.minimal, x, y, w, 0)) changed = 1;
    y += 60;
    int bottom = S.bottom_bar;
    if (toggle_row("Barra in basso", S.minimal ? "Non disponibile in modalità minimale" : NULL, &bottom, x, y, w, 0)) {
        if (!S.minimal) { S.bottom_bar = bottom; changed = 1; }
        else ui_toast("Non disponibile in modalità minimale");
    }
    y += S.minimal ? 70 : 60;
    y = label_caps("Accessibilità", x, y + 14, P.text2) + 8;
    struct { const char *label; int *v; } acc[] = {
        {"Rimuovi Trasparenza", &S.transparency}, {"Mostra Bordi", &S.borders}, {"Testo in Grassetto", &S.bold},
        {"Colori Saturi", &S.saturated}, {"Scala di Grigi (Focus)", &S.monochrome}, {"Riduci Movimento", &S.motion},
        {"Contrasto Elevato", &S.contrast},
    };
    for (int i = 0; i < 7; ++i) {
        if (toggle_row(acc[i].label, NULL, acc[i].v, x, y, w, 0)) changed = 1;
        y += 60;
    }
    y = label_caps("Temi", x, y + 14, P.text2) + 8;
    static const int order[THEME_COUNT] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    float cw = (w - 8) / 2, ch = 46;
    for (int i = 0; i < THEME_COUNT; ++i) {
        const ThemeDef *t = &themes[order[i]];
        int last = i == THEME_COUNT - 1;
        float cx = last ? x : x + (i % 2) * (cw + 8), cy = y + (i / 2) * (ch + 8), ww = last ? w : cw;
        Color bg = col_hex(t->surface, 1), fg = col_hex(t->text, 1), ac = col_hex(t->accent, 1);
        int sel = S.theme == order[i];
        gfx_rrect(cx, cy, ww, ch, 14, bg);
        gfx_rrect_border(cx, cy, ww, ch, 14, sel ? 2.5f : 1, sel ? P.accent : col_alpha(fg, 0.25f));
        gfx_circle(cx + 20, cy + ch * 0.5f, 6, ac);
        font_draw(F(14, sel ? 750 : 600), cx + 34, cy + (ch - font_line_height(F(14, 600))) * 0.5f, t->name, -1, fg);
        if (ui_clicked(cx, cy, ww, ch)) { S.theme = order[i]; changed = 1; }
    }
    y += ((THEME_COUNT + 1) / 2) * (ch + 8);
    y = updates_section(x, y, w, &changed);
    if (changed) {
        ui_apply_settings();
        app_save();
    }
    return y;
}

static void draw_menu_button_icon(int open_kind, float x, float y, int which) {
    (void)open_kind;
    if (which == 1) icon_draw(ICON_MENU, x, y, 24, 2.2f, P.text);
    else icon_draw(ICON_GEAR, x, y, 24, 2.0f, P.text);
}

static Color ios_bar_color(void) {
    /* il sito usa vetro sfocato; senza sfocatura una tinta piena fra superficie e sfondo
       evita di vedere i testi sotto come fantasmi */
    return (S.transparency || S.contrast) ? P.surface : col_mix(P.surface, P.bg, 0.25f);
}

static int tab_of_page(PageId p) {
    switch (p) {
    case PG_HOME: return 0;
    case PG_CONVERT: return 1;
    case PG_TOOLS: case PG_KIT: case PG_RESIZE: case PG_CROP: case PG_ROTATE: case PG_FLIP:
    case PG_FILTERS: case PG_COLOR: case PG_VIDEO: case PG_QR: return 2;
    case PG_INFO: return 3;
    default: return -1;
    }
}

static void tab_icon(int i, float cx, float cy, Color c, Color bg) {
    const float s = 28;
    float x = cx - s * 0.5f, y = cy - s * 0.5f;
    switch (i) {
    case 0: icon_draw(ICON_HOME, x + 1, y + 1, s - 2, 2.4f, c); break;
    case 1: icon_draw(ICON_CONVERT, x + 1, y + 1, s - 2, 2.4f, c); break;
    case 2: {
        float q = 10.5f, g = 3;
        for (int k = 0; k < 4; ++k)
            gfx_rrect(x + 2 + (k % 2) * (q + g), y + 2 + (k / 2) * (q + g), q, q, 3, c);
        break;
    }
    case 3:
        gfx_circle(cx, cy, 12.5f, c);
        gfx_rrect(cx - 1.6f, cy - 1.5f, 3.2f, 9, 1.6f, bg);
        gfx_circle(cx, cy - 5.5f, 2, bg);
        break;
    default:
        for (int k = -1; k <= 1; ++k) gfx_circle(cx + k * 7.5f, cy, 2.5f, c);
        break;
    }
}

/* Barra di navigazione a tutta larghezza: trasparente in cima, piena con una linea
   sottile quando i contenuti ci passano sotto; titolo piccolo in dissolvenza. */
static void ios_bars(void) {
    float bar_bottom = ios_bar_bottom();
    float glass = 1, small = 1;
    if (title_seen) {
        float top = title_y - page_scroll;                       /* titolo grande sullo schermo */
        float hidden = fmaxf(0, fminf(IOS_TITLE, bar_bottom - top));
        small = fmaxf(0, fminf(1, (hidden / IOS_TITLE - 0.55f) / 0.35f));
        glass = fmaxf(0, fminf(1, (bar_bottom - (top + IOS_TITLE) + 2) / 10));
    }
    ui_set_layer(20);
    ui_block(0, 0, ui.w, bar_bottom);
    if (glass > 0.001f) {
        gfx_set_opacity(glass);
        gfx_rect(0, 0, ui.w, bar_bottom, ios_bar_color());
        gfx_rect(0, bar_bottom - 0.5f, ui.w, 0.5f, col_alpha(P.text, P.dark ? 0.22f : 0.16f));
        gfx_set_opacity(1);
    }
    if (!P.dark)   /* le icone di stato restano chiare: la velatura le rende leggibili anche sulla barra */
        gfx_rrect_vgrad(0, 0, ui.w, ui.inset[0] + 12, 0, col_rgba(0, 0, 0, 0.28f), col_rgba(0, 0, 0, 0));
    float cy = ui.inset[0] + IOS_BAR * 0.5f;
    float lx = ui.inset[3] + 8, rx = ui.w - ui.inset[1] - 8 - 48;
    int pl = ui_pressing(lx, cy - 24, 48, 48), pr = ui_pressing(rx, cy - 24, 48, 48);
    icon_draw(ICON_MENU, lx + 10.5f, cy - 13.5f, 27, 2.2f, col_alpha(P.accent, pl ? 0.35f : 1));
    icon_draw(ICON_GEAR, rx + 10.5f, cy - 13.5f, 27, 2.0f, col_alpha(P.accent, pr ? 0.35f : 1));
    if (!menu) {
        if (ui_clicked(lx, cy - 24, 48, 48)) { menu_target = 1; ui_unfocus(); }
        else if (ui_clicked(rx, cy - 24, 48, 48)) { menu_target = 2; settings_scroll.y = 0; ui_unfocus(); }
    }
    if (small > 0.001f) {
        gfx_set_opacity(small);
        Font tf = FT(19, 650, -0.01f);
        float tw = fminf(font_width(tf, nav_title, -1), ui.w - 200);
        ui_text_fit(tf, ui.w * 0.5f - tw * 0.5f, cy - font_line_height(tf) * 0.5f, tw + 1, nav_title, P.text);
        gfx_set_opacity(1);
    }

    float th = app_tabbar_height();
    if (th > 0) {
        float ty = ui.h - th;
        ui_block(0, ty, ui.w, th);
        Color bg = ios_bar_color();
        gfx_rect(0, ty, ui.w, th, bg);
        gfx_rect(0, ty, ui.w, 0.5f, col_alpha(P.text, P.dark ? 0.22f : 0.16f));
        static const char *const labels[5] = {"CronoTools", "Converti", "Strumenti", "Info", "Altro"};
        static const PageId targets[4] = {PG_HOME, PG_CONVERT, PG_TOOLS, PG_INFO};
        int current = tab_of_page(top_entry()->page);
        float x0 = ui.inset[3], tw = (ui.w - ui.inset[1] - ui.inset[3]) / 5;
        Color solid = P.surface;   /* la "i" dell'icona Info è un ritaglio del colore della barra */
        for (int i = 0; i < 5; ++i) {
            float tx = x0 + i * tw;
            int on = i == current && !(i == 4);
            Color c = on ? P.accent : col_alpha(P.text, 0.45f);
            if (ui_pressing(tx, ty, tw, IOS_TAB)) c = col_alpha(c, 0.5f);
            tab_icon(i, tx + tw * 0.5f, ty + 22, c, solid);
            Font lf = F(ui.w <= 360 ? 10.5f : 11.5f, 550);
            ui_text_center(lf, tx + tw * 0.5f, ty + 40, labels[i], c);
            if (ui_clicked(tx, ty, tw, IOS_TAB)) {
                if (i == 4) { menu_target = menu ? 0 : 1; ui_unfocus(); }
                else if (i != current || top_entry()->page != targets[i]) app_open(targets[i], 0);
                else app_page_scroll_to(0);
            }
        }
    }
    ui_set_layer(0);
}

static void cronobar(void) {
    float bx, by, bw;
    float bh = bar_geometry(&bx, &by, &bw);
    int bottom = S.bottom_bar && !S.minimal;
    if (menu_target != menu && menu_t < 0.02f) menu = menu_target;
    float target = menu_target && menu == menu_target ? 1 : 0;
    if (menu_target && !menu) menu = menu_target;
    ui_spring(&menu_t, &menu_v, target, 260, 24);
    if (menu_t < 0.001f && !menu_target) menu = 0;
    float m = fmaxf(0, fminf(1.08f, menu_t));
    if (menu) {
        gfx_rect(0, 0, ui.w, ui.h, col_rgba(0, 0, 0, 0.28f * fminf(1, m)));
        ui_set_layer(20);
        ui_block(0, 0, ui.w, ui.h);
    } else ui_set_layer(20);
    float panel_h = menu == 1 ? 64 + NAV_COUNT * 50 + 18 : fminf(ui.h - ui.inset[0] - ui.inset[2] - 40, 720);
    if (S.minimal) {
        /* in minimale la barra è quella iOS: il pannello del menu scende sotto di essa */
        if (!menu) { ui_set_layer(0); return; }
        by = ios_bar_bottom() + 6;
        bh = 0;
        panel_h = fminf(panel_h, ui.h - by - app_tabbar_height() - 12);
    }
    float h = bh + (panel_h - bh) * m;
    float y = bottom ? by + bh - h : by;
    float r = 30;
    ui_block(bx, y, bw, h);
    if (S.minimal) gfx_set_opacity(fminf(1, m * 2));
    /* senza sfocatura dello sfondo, il pannello aperto diventa quasi pieno per restare leggibile */
    ui_glass_level(bx, y, bw, h, r, 0.5f + 0.32f * fminf(1, m));
    if (S.minimal) gfx_set_opacity(1);
    float fade_bar = S.minimal ? 0 : 1 - fminf(1, m * 2.2f);
    if (fade_bar > 0.01f) {
        gfx_set_opacity(fade_bar);
        float iy = y + (bh - 24) * 0.5f;
        if (bottom) iy = y + h - bh + (bh - 24) * 0.5f;
        draw_menu_button_icon(menu, bx + 18, iy, 1);
        draw_menu_button_icon(menu, bx + bw - 42, iy, 2);
        Font tf = FT(19, 800, -0.02f);
        ui_text_center(tf, bx + bw * 0.5f, iy + 12 - font_line_height(tf) * 0.5f, "CronoTools", P.text);
        gfx_set_opacity(1);
        float hy = bottom ? y + h - bh : y;
        if (!menu) {
            if (ui_clicked(bx, hy, 64, bh)) { menu_target = 1; ui_unfocus(); }
            else if (ui_clicked(bx + bw - 64, hy, 64, bh)) { menu_target = 2; settings_scroll.y = 0; ui_unfocus(); }
            else if (ui_clicked(bx + 64, hy, bw - 128, bh) && top_entry()->page != PG_HOME) app_open(PG_HOME, 0);
        }
    }
    if (menu && m > 0.05f) {
        float a = fminf(1, (m - 0.05f) * 1.6f);
        gfx_set_opacity(a);
        ui_push_clip(bx, y, bw, h);
        float hx = bx + 22, hy = y + 20;
        font_draw(FT(20, 800, -0.02f), hx, hy, menu == 1 ? "Navigazione" : "Impostazioni", -1, P.text);
        float cx = bx + bw - 50;
        gfx_circle(cx + 17, hy + 12, 17, P.dark ? col_rgba(1, 1, 1, 0.12f) : col_rgba(0, 0, 0, 0.06f));
        if (ui_icon_button(ICON_CLOSE, cx, hy - 5, 34)) menu_target = 0;
        if (menu == 1) {
            for (int i = 0; i < NAV_COUNT; ++i) {
                float d = fmaxf(0, fminf(1, m * 1.4f - i * 0.04f));
                float iy = hy + 44 + i * 50 + (1 - ease_out(d)) * 18 + (i == NAV_COUNT - 1 ? 10 : 0);
                if (i == NAV_COUNT - 1)
                    gfx_rect(bx + 22, iy - 8, bw - 44, 1, P.border);
                gfx_set_opacity(a * d);
                int current = top_entry()->page == nav_items[i].page;
                if (ui_row_button(bx + 10, iy, bw - 20, 46)) {
                    menu_target = 0;
                    if (!current) app_open(nav_items[i].page, 0);
                }
                if (current) gfx_rrect(bx + 10, iy, bw - 20, 46, 14, col_alpha(P.accent, 0.14f));
                ui_icon_tile(nav_items[i].icon, col_hex(nav_items[i].color, 1), bx + 20, iy + 7, 32, 9);
                Font f = F(16, current ? 750 : 600);
                font_draw(f, bx + 64, iy + (46 - font_line_height(f)) * 0.5f, nav_items[i].label, -1, current ? P.accent : P.text);
            }
        } else {
            float top = hy + 44;
            ui_scroll_begin(&settings_scroll, bx, top, bw, y + h - top - 8);
            float end = settings_content(bx + 18, top + 4, bw - 36);
            ui_scroll_end(&settings_scroll, end - top + 24);
        }
        ui_pop_clip();
        gfx_set_opacity(1);
        if (ui_clicked(0, 0, ui.w, ui.h)) menu_target = 0;
    }
    ui_set_layer(0);
}

/* ---------- galleria ---------- */

static struct {
    int open, owner, video, multiple, granted, asked, count, done_count;
    double last_check;
    MediaItem *items;
    unsigned char *selected;
    GLuint *thumbs;
    int *thumb_state;   /* 0 da caricare, 1 pronto, 2 errore */
    MediaItem result[64];
    int result_count, result_owner;
    float t;
    Scroll scroll;
} G;

int gallery_is_open(void) { return G.open; }

static void gallery_free(void) {
    if (G.thumbs) for (int i = 0; i < G.count; ++i) gfx_texture_free(&G.thumbs[i]);
    free(G.items); free(G.selected); free(G.thumbs); free(G.thumb_state);
    G.items = NULL; G.selected = NULL; G.thumbs = NULL; G.thumb_state = NULL;
    G.count = 0;
}

void gallery_close(void) {
    G.open = 0;
    gallery_free();
}

void gallery_open(int owner, int video, int multiple) {
    ui_unfocus();
    gallery_free();
    G.open = 1;
    G.owner = owner;
    G.video = video;
    G.multiple = multiple;
    G.granted = 0;
    G.asked = 0;
    G.t = 0;
    G.last_check = -10;
    memset(&G.scroll, 0, sizeof(G.scroll));
}

int gallery_take(int owner, MediaItem *items, int capacity) {
    if (G.result_owner != owner || G.result_count <= 0) return 0;
    int n = G.result_count < capacity ? G.result_count : capacity;
    memcpy(items, G.result, sizeof(MediaItem) * (size_t)n);
    G.result_count = 0;
    G.result_owner = 0;
    return n;
}

static void gallery_finish(void) {
    G.result_count = 0;
    for (int i = 0; i < G.count && G.result_count < 64; ++i)
        if (G.selected[i]) G.result[G.result_count++] = G.items[i];
    G.result_owner = G.owner;
    gallery_close();
    ui.dirty = 1;
}

static void gallery_load(void) {
    G.items = calloc(GALLERY_MAX, sizeof(MediaItem));
    if (!G.items) return;
    G.count = platform_media_query(G.video, G.items, GALLERY_MAX);
    G.selected = calloc((size_t)(G.count + 1), 1);
    G.thumbs = calloc((size_t)(G.count + 1), sizeof(GLuint));
    G.thumb_state = calloc((size_t)(G.count + 1), sizeof(int));
}

void gallery_draw(void) {
    if (!G.open) return;
    if (ui.back) { ui.back = 0; gallery_close(); return; }
    ui_set_layer(40);
    G.t = fminf(1, G.t + ui.dt * (ui.animate ? 4.5f : 100));
    float e = ease_out(G.t);
    gfx_rect(0, 0, ui.w, ui.h, col_rgba(0, 0, 0, 0.4f * e));
    ui_block(0, 0, ui.w, ui.h);
    float top = ui.inset[0] + 24;
    float sx = 10, sw = ui.w - 20, sh = ui.h - top - ui.inset[2] - 10;
    float sy = top + (1 - e) * sh;
    ui_glass_level(sx, sy, sw, sh, 28, 0.7f);
    if (!G.granted && ui.time - G.last_check > 0.5) {
        G.last_check = ui.time;
        G.granted = platform_media_permission(G.video, 0);
        if (!G.granted && !G.asked) {
            G.asked = 1;
            platform_media_permission(G.video, 1);
        }
        if (G.granted) gallery_load();
    }
    if (!G.granted) ui.dirty = 1;
    Font tf = FT(20, 800, -0.02f);
    font_draw(tf, sx + 20, sy + 20, G.video ? "Scegli un video" : (G.multiple ? "Scegli le immagini" : "Scegli un’immagine"), -1, P.text);
    gfx_circle(sx + sw - 33, sy + 32, 17, P.dark ? col_rgba(1, 1, 1, 0.12f) : col_rgba(0, 0, 0, 0.06f));
    if (ui_icon_button(ICON_CLOSE, sx + sw - 50, sy + 15, 34)) { gallery_close(); return; }
    float gy = sy + 64;
    if (!G.granted) {
        ui_para(F(15, 450), G.video ? "Consenti l’accesso ai video del dispositivo per scegliere un file. Tutto resta sul tuo dispositivo."
                                    : "Consenti l’accesso alle foto del dispositivo per scegliere un file. Tutto resta sul tuo dispositivo.",
                sx + 20, gy, sw - 40, 21, P.text2);
        if (ui_button("Consenti accesso", ICON_LOCK, sx + 20, gy + 80, sw - 40, 50)) platform_media_permission(G.video, 1);
        return;
    }
    if (G.count == 0) {
        ui_para(F(15, 450), G.video ? "Nessun video trovato sul dispositivo." : "Nessuna immagine trovata sul dispositivo.",
                sx + 20, gy, sw - 40, 21, P.text2);
        return;
    }
    int nsel = 0;
    for (int i = 0; i < G.count; ++i) nsel += G.selected[i];
    float footer = G.multiple ? 74 : 0;
    float gh = sh - 64 - footer - 8;
    int cols = sw > 600 ? 5 : 3;
    float gap = 4, cell = (sw - 24 - gap * (cols - 1)) / cols;
    ui_scroll_begin(&G.scroll, sx, gy, sw, gh);
    int loads = 0;
    for (int i = 0; i < G.count; ++i) {
        float cx = sx + 12 + (i % cols) * (cell + gap), cy = gy + (i / cols) * (cell + gap);
        float vis = cy - G.scroll.y;
        if (vis + cell < gy - cell || vis > gy + gh + cell) continue;
        if (G.thumb_state[i] == 0 && loads < 3) {
            unsigned char *rgba = NULL;
            int w = 0, h = 0;
            loads++;
            if (platform_thumbnail(G.items[i].uri, 256, &rgba, &w, &h)) {
                G.thumbs[i] = gfx_texture_rgba(rgba, w, h, 1);
                G.thumb_state[i] = 1;
                free(rgba);
            } else G.thumb_state[i] = 2;
            ui.dirty = 1;
        }
        gfx_rrect(cx, cy, cell, cell, 10, P.dark ? col_rgba(1, 1, 1, 0.08f) : col_rgba(0, 0, 0, 0.06f));
        if (G.thumb_state[i] == 1) {
            int tw = G.items[i].width, th = G.items[i].height;
            (void)tw; (void)th;
            gfx_image(G.thumbs[i], cx, cy, cell, cell, 0, 0, 1, 1, 10, col_hex(0xffffff, 1));
        } else if (G.thumb_state[i] == 2) {
            icon_draw(G.video ? ICON_VIDEO : ICON_IMAGE, cx + cell * 0.35f, cy + cell * 0.35f, cell * 0.3f, 2, P.text3);
        }
        if (G.video && G.items[i].duration_ms > 0) {
            char d[16];
            long s = (long)(G.items[i].duration_ms / 1000);
            snprintf(d, sizeof(d), "%ld:%02ld", s / 60, s % 60);
            Font f = F(12, 700);
            float w = font_width(f, d, -1) + 12;
            gfx_rrect(cx + cell - w - 6, cy + cell - 24, w, 18, 9, col_rgba(0, 0, 0, 0.55f));
            font_draw(f, cx + cell - w, cy + cell - 23, d, -1, col_hex(0xffffff, 1));
        }
        if (G.selected[i]) {
            gfx_rrect_border(cx, cy, cell, cell, 10, 3, P.accent);
            gfx_circle(cx + cell - 16, cy + 16, 11, P.accent);
            icon_draw(ICON_CHECK, cx + cell - 24, cy + 8, 16, 2.6f, P.on_accent);
        }
        if (ui_clicked(cx, cy, cell, cell)) {
            if (G.multiple) G.selected[i] = !G.selected[i];
            else {
                G.selected[i] = 1;
                gallery_finish();
                ui_scroll_end(&G.scroll, 0);
                return;
            }
        }
    }
    int rows = (G.count + cols - 1) / cols;
    ui_scroll_end(&G.scroll, rows * (cell + gap) + 12);
    if (G.multiple) {
        char label[48];
        snprintf(label, sizeof(label), nsel ? "Aggiungi (%d)" : "Seleziona una o più immagini", nsel);
        float by = sy + sh - footer + 10;
        if (nsel) {
            if (ui_button(label, ICON_CHECK, sx + 16, by, sw - 32, 52)) gallery_finish();
        } else ui_text_center(F(14, 600), sx + sw * 0.5f, by + 16, label, P.text2);
    }
}

/* ---------- foglio colori ---------- */

static struct {
    int open;
    unsigned char *target;
    char title[64];
    char hex[16];
    float t;
} CS;

static const uint32_t sheet_colors[] = {
    0x000000, 0xffffff, 0x007aff, 0x34c759, 0xff9500, 0xff3b30, 0xaf52de, 0xffcc00,
    0x5856d6, 0xff2d55, 0x00c7be, 0x8e8e93, 0x1c1c1e, 0xa2845e, 0x30b0c7, 0x0a84ff,
};

int color_sheet_is_open(void) { return CS.open; }

void color_sheet_open(unsigned char *rgb, const char *title) {
    ui_unfocus();
    CS.open = 1;
    CS.target = rgb;
    CS.t = 0;
    snprintf(CS.title, sizeof(CS.title), "%s", title);
    snprintf(CS.hex, sizeof(CS.hex), "#%02x%02x%02x", rgb[0], rgb[1], rgb[2]);
}

static int parse_hex(const char *s, unsigned char out[3]) {
    while (*s == ' ' || *s == '#') s++;
    unsigned v;
    if (strlen(s) == 6 && sscanf(s, "%6x", &v) == 1) {
        out[0] = (unsigned char)(v >> 16); out[1] = (unsigned char)(v >> 8); out[2] = (unsigned char)v;
        return 1;
    }
    if (strlen(s) == 3 && sscanf(s, "%3x", &v) == 1) {
        out[0] = (unsigned char)(((v >> 8) & 15) * 17); out[1] = (unsigned char)(((v >> 4) & 15) * 17); out[2] = (unsigned char)((v & 15) * 17);
        return 1;
    }
    return 0;
}

void color_sheet_draw(void) {
    if (!CS.open) return;
    if (ui.back) { ui.back = 0; CS.open = 0; ui_unfocus(); return; }
    ui_set_layer(45);
    CS.t = fminf(1, CS.t + ui.dt * (ui.animate ? 5 : 100));
    float e = ease_out(CS.t);
    gfx_rect(0, 0, ui.w, ui.h, col_rgba(0, 0, 0, 0.4f * e));
    ui_block(0, 0, ui.w, ui.h);
    float sw = fminf(ui.w - 20, 520), sh = 360;
    float sx = (ui.w - sw) * 0.5f;
    float sy = ui.h - ui.inset[2] - ui.ime - 10 - sh + (1 - e) * (sh + 40);
    ui_glass_level(sx, sy, sw, sh, 28, 0.7f);
    font_draw(FT(20, 800, -0.02f), sx + 20, sy + 20, CS.title, -1, P.text);
    gfx_circle(sx + 20 + 210, sy + 32, 0, P.text);
    Color current = col_rgba(CS.target[0] / 255.0f, CS.target[1] / 255.0f, CS.target[2] / 255.0f, 1);
    gfx_rrect(sx + sw - 64, sy + 16, 44, 32, 10, current);
    gfx_rrect_border(sx + sw - 64, sy + 16, 44, 32, 10, 1, col_alpha(P.text, 0.3f));
    int cols = 8;
    float gap = 10, cell = (sw - 40 - gap * (cols - 1)) / cols;
    for (int i = 0; i < 16; ++i) {
        float cx = sx + 20 + (i % cols) * (cell + gap), cy = sy + 68 + (i / cols) * (cell + gap);
        Color c = col_hex(sheet_colors[i], 1);
        gfx_circle(cx + cell * 0.5f, cy + cell * 0.5f, cell * 0.5f, c);
        gfx_ring(cx + cell * 0.5f, cy + cell * 0.5f, cell * 0.5f, 1, col_alpha(P.text, 0.25f));
        uint32_t cur = (uint32_t)CS.target[0] << 16 | (uint32_t)CS.target[1] << 8 | CS.target[2];
        if (cur == sheet_colors[i]) gfx_ring(cx + cell * 0.5f, cy + cell * 0.5f, cell * 0.5f + 4, 2.5f, P.accent);
        if (ui_clicked(cx, cy, cell, cell)) {
            CS.target[0] = (unsigned char)(sheet_colors[i] >> 16);
            CS.target[1] = (unsigned char)(sheet_colors[i] >> 8);
            CS.target[2] = (unsigned char)sheet_colors[i];
            snprintf(CS.hex, sizeof(CS.hex), "#%06x", sheet_colors[i]);
        }
    }
    float fy = sy + 68 + 2 * (cell + gap) + 10;
    label_caps("Codice esadecimale", sx + 20, fy, P.text2);
    if (ui_field(950, CS.hex, sizeof(CS.hex), "#007aff", sx + 20, fy + 24, sw - 40, 50, 0)) {
        unsigned char rgb[3];
        if (parse_hex(CS.hex, rgb)) memcpy(CS.target, rgb, 3);
    }
    if (ui_button("Fatto", ICON_CHECK, sx + 20, sy + sh - 70, sw - 40, 52)) {
        CS.open = 0;
        ui_unfocus();
    }
}

/* ---------- frame ---------- */

static void compute_layout(PageId page) {
    float margin = ui.w < 420 ? 20 : 28;
    L.w = fminf(ui.w - margin * 2 - ui.inset[1] - ui.inset[3], 680);
    L.x = (ui.w - L.w) * 0.5f;
    int bottom = S.bottom_bar && !S.minimal;
    L.top = bottom ? ui.inset[0] + 20 : ui.inset[0] + 8 + 60 + 22;
    if (S.minimal) L.top = ios_bar_bottom() + 2;
    L.sticky = 0;
    (void)page;
    L.bottom = ui.inset[2] + (bottom ? 90 : 30);
    if (S.minimal) L.bottom = (app_tabbar_height() > 0 ? app_tabbar_height() : ui.inset[2]) + 40;
}

static float page_draw(PageId page, float y) {
    switch (page) {
    case PG_HOME: return page_home(y);
    case PG_TOOLS: return page_tools(y);
    case PG_KIT: return page_kit(y);
    case PG_CONVERT: return page_convert(y);
    case PG_RESIZE: case PG_CROP: case PG_ROTATE: case PG_FLIP: case PG_FILTERS: case PG_COLOR:
        return page_image_tool(y, page);
    case PG_VIDEO: return page_video(y);
    case PG_QR: return page_qr(y);
    case PG_INFO: case PG_TERMS: case PG_FAQ: case PG_GUIDE: return page_article(y, page);
    default: return y;
    }
}

void app_frame(void) {
    Entry *e = top_entry();
    PageId page = e->page;
    compute_layout(page);
    if (updates_take_notice()) {
        UpdateInfo u;
        updates_get(&u);
        char msg[96];
        snprintf(msg, sizeof(msg), "Disponibile CronoTools %s: aggiorna da Impostazioni.", u.version);
        ui_toast(msg);
    }
    char apk_uri[300];
    if (updates_take_install(apk_uri, sizeof(apk_uri)) && !platform_install_apk(apk_uri))
        ui_toast("Impossibile aprire l’installazione.");
    if (ui.back) {
        if (color_sheet_is_open() || gallery_is_open() || ui_overlay_open()) {
            /* gestito dai rispettivi disegni */
        } else if (menu_target || menu) { menu_target = 0; ui.back = 0; }
        else if (ui.focus) { ui_unfocus(); ui.back = 0; }
        else if (depth > 1) { app_back(); ui.back = 0; e = top_entry(); page = e->page; compute_layout(page); }
    }
    AuroraTheme at;
    ui_aurora_theme(&at);
    gfx_aurora(&at, e->scroll.y, ui.time, ui.animate && GLASS_ON && !S.transparency);
    if (!GLASS_ON || S.transparency) {
        /* design Classico: sfondo pieno del tema */
    }
    if (ui.animate && GLASS_ON && !S.transparency) ui.dirty = 1;

    transition = fminf(1, transition + ui.dt * (ui.animate ? 4.0f : 100));
    float te = ease_out(transition);
    if (transition < 1) ui.dirty = 1;

    L.sticky = tools_sticky_height(page);
    if (e->pending_scroll >= 0) {
        ui_scroll_to(&e->scroll, e->pending_scroll);
        e->pending_scroll = -1;
    }
    float view_bottom = ui.h - ui.ime;
    gfx_set_opacity(te);
    ui_scroll_begin(&e->scroll, 0, 0, ui.w, view_bottom);
    ui_push_offset(0, (1 - te) * 18 * trans_dir);
    page_scroll = e->scroll.y;
    title_seen = 0;
    float end = page_draw(page, L.top);
    ui_pop_offset();
    float content = end + L.bottom + L.sticky;
    if (ui.focus) content += 120 + ui.ime;
    ui_scroll_end(&e->scroll, content);
    /* appena si apre la tastiera, la pagina scorre finché il campo attivo è visibile sopra
       la tastiera (e sopra la barra degli strumenti, se c'è) */
    if (ui.p.down && ui.p.dragging) ui.focus_reveal = 0;   /* chi scorre a mano decide da sé */
    if (ui.focus_reveal && ui.ime > 40 && ui.reveal_since < 0) ui.reveal_since = ui.time;
    if (ui.focus_reveal && ui.reveal_since >= 0 && ui.time - ui.reveal_since > 1.0f) ui.focus_reveal = 0;
    if (ui.focus && ui.focus_reveal && ui.focus_seen && ui.ime > 40 && !ui.p.down) {
        float top = S.minimal ? ios_bar_bottom() + 8 : L.top;
        float bottom = ui.h - ui.ime - (L.sticky > 0 ? 72 + 18 : 0) - 14;
        float fb = ui.focus_y + fminf(ui.focus_h, bottom - top);
        float delta = fb - bottom;
        if (delta > 0) delta = fminf(delta, ui.focus_y - top);
        if (delta > 0.5f) {
            e->scroll.y += delta * (ui.animate ? fminf(1, ui.dt * 14) : 1);
            e->scroll.vel = 0;
            ui.dirty = 1;
        }
    }
    gfx_set_opacity(1);
    if (!title_seen) snprintf(nav_title, sizeof(nav_title), "CronoTools");

    /* come sul sito: se lo scorrimento si ferma a metà titolo, aggancia alla posizione più vicina */
    if (S.minimal && title_seen && !ui.p.down && fabsf(e->scroll.vel) < 1 && ui.animate) {
        float y0 = fmaxf(0, title_y - ios_bar_bottom());
        float yy = e->scroll.y - y0;
        if (yy > 0.5f && yy < IOS_TITLE - 0.5f && e->scroll.content - e->scroll.view > y0 + IOS_TITLE) {
            float target = y0 + (yy < IOS_TITLE * 0.5f ? 0 : IOS_TITLE);
            e->scroll.y += (target - e->scroll.y) * fminf(1, ui.dt * 14);
            if (fabsf(target - e->scroll.y) < 0.6f) e->scroll.y = target;
            ui.dirty = 1;
        }
    }

    if (!P.dark) {
        /* le icone della barra di stato restano chiare: una velatura le rende leggibili */
        gfx_rrect_vgrad(0, 0, ui.w, ui.inset[0] + 12, 0, col_rgba(0, 0, 0, 0.28f), col_rgba(0, 0, 0, 0));
    }
    ui_set_layer(5);
    tools_sticky(page);
    ui_set_layer(0);
    if (S.minimal) ios_bars();
    cronobar();
    gallery_draw();
    color_sheet_draw();
    ui_overlays();
}

int app_can_go_back(void) {
    return depth > 1 || menu || menu_target || gallery_is_open() || color_sheet_is_open() || ui_overlay_open() || ui.focus;
}
