/* Pagine di testo: home (completa e minimale), catalogo Strumenti, strumenti rapidi e articoli. */
#include "app.h"
#include "utilities.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *const FAQ_Q[4] = {
    "Quali formati posso usare?", "I miei file sono al sicuro?", "Serve installare qualcosa?", "Manca uno strumento?",
};
static const char *const FAQ_A[4] = {
    "Le immagini più comuni (JPG, PNG, WEBP). Converti esporta anche in PDF e Base64.",
    "Vengono elaborati sul tuo dispositivo e non sono salvati sui nostri server.",
    "No, l’app ha già tutto: gli strumenti funzionano sul dispositivo, anche senza connessione.",
    "Scrivici e valuteremo di aggiungerlo.",
};
static int faq_open[4];
static float faq_anim[4];
static int anchor_pending;
#define IOS_TITLE_H 52.0f

void pages_on_enter(PageId page, int arg) {
    anchor_pending = page == PG_INFO && arg == 1;
}

/* ---------- utilità ---------- */

static int top_tools(int out[3], int *used_count) {
    int used[T_COUNT], n = 0;
    for (int i = 0; i < T_COUNT; ++i) if (app_usage_n[i] > 0) used[n++] = i;
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j) {
            int a = used[i], b = used[j];
            if (app_usage_n[b] > app_usage_n[a] || (app_usage_n[b] == app_usage_n[a] && app_usage_t[b] > app_usage_t[a])) {
                used[i] = b;
                used[j] = a;
            }
        }
    static const int defaults[3] = {T_CONVERT, T_RESIZE, T_QR};
    int k = 0;
    for (int i = 0; i < n && k < 3; ++i) out[k++] = used[i];
    for (int d = 0; d < 3 && k < 3; ++d) {
        int dup = 0;
        for (int i = 0; i < k; ++i) if (out[i] == defaults[d]) dup = 1;
        if (!dup) out[k++] = defaults[d];
    }
    *used_count = n;
    return k;
}

static const char *top_title(int used) {
    return used >= 3 ? "I tuoi 3 strumenti più usati" : used ? "I tuoi strumenti" : "Per iniziare";
}

static void usage_note(int t, char *out, size_t size) {
    int n = app_usage_n[t];
    if (!n) snprintf(out, size, "Consigliato");
    else if (n == 1) snprintf(out, size, "Usato 1 volta");
    else snprintf(out, size, "Usato %d volte", n);
}

static float faq_list(float y, float x, float w) {
    for (int i = 0; i < 4; ++i) {
        Font qf = F(16, 650), af = F(15, 450);
        float qh = text_wrap(qf, FAQ_Q[i], 0, 0, w - 70, 22, P.text, ALIGN_LEFT, 0);
        float ah = text_wrap(af, FAQ_A[i], 0, 0, w - 40, 21, P.text2, ALIGN_LEFT, 0);
        float a = ui_approach(&faq_anim[i], faq_open[i] ? 1.0f : 0.0f, 12);
        float head = qh + 34, h = head + (ah + 16) * ease_out(a);
        ui_card(x, y, w, h, 22);
        if (ui_row_button(x, y, w, head)) faq_open[i] = !faq_open[i];
        text_wrap(qf, FAQ_Q[i], x + 20, y + 17, w - 70, 22, P.text, ALIGN_LEFT, 1);
        float cx = x + w - 34, cy = y + head * 0.5f;
        gfx_line(cx - 7, cy, cx + 7, cy, 2.2f, P.text2);
        float s = 1 - a;
        gfx_line(cx, cy - 7 * s, cx, cy + 7 * s, 2.2f, P.text2);
        if (a > 0.01f) {
            ui_push_clip(x, y + head - 6, w, h - head + 6);
            gfx_set_opacity(gfx_opacity() * a);
            text_wrap(af, FAQ_A[i], x + 20, y + head - 6, w - 40, 21, P.text2, ALIGN_LEFT, 1);
            gfx_set_opacity(1);
            ui_pop_clip();
        }
        y += h + 10;
    }
    return y;
}

/* ---------- home completa ---------- */

static float how_y;

static float hero(float y) {
    float d = fminf(L.w, 330);
    float cx = L.x + L.w * 0.5f, cy = y + d * 0.5f;
    float t = ui.animate ? ui.time : 0;
    gfx_ring(cx, cy, d * 0.5f - 30, 1, col_alpha(P.text, P.dark ? 0.12f : 0.15f));
    gfx_ring(cx, cy, d * 0.5f - 66, 1, col_alpha(P.text, P.dark ? 0.06f : 0.08f));
    float inner = d * 0.27f;
    gfx_shadow(cx - inner, cy - inner + 10, inner * 2, inner * 2, inner, 26, col_rgba(0, 0, 0, 0.35f));
    gfx_circle(cx, cy, inner, col_hex(0x0c0c10, 1));
    gfx_rrect_vgrad(cx - inner, cy - inner, inner * 2, inner, inner, col_rgba(1, 1, 1, 0.12f), col_rgba(1, 1, 1, 0));
    gfx_ring(cx, cy, inner, 1, col_rgba(1, 1, 1, 0.18f));
    float lw = inner * 1.05f;
    logo_draw(cx - lw * 0.5f, cy - lw * 130 / 120 * 0.52f, lw, t, col_hex(0xffffff, 1), P.accent, ui.animate);
    static const int orbit[6] = {T_CONVERT, T_RESIZE, T_QR, T_CROP, T_FILTERS, T_VIDEO};
    float r = d * 0.5f - 30, tile = 50;
    for (int i = 0; i < 6; ++i) {
        float a = t * 2 * (float)M_PI / 40.0f + i * (float)M_PI / 3 - (float)M_PI / 2;
        float tx = cx + cosf(a) * r - tile * 0.5f, ty = cy + sinf(a) * r - tile * 0.5f;
        const MainTool *m = &main_tools[orbit[i]];
        gfx_shadow(tx, ty + 6, tile, tile, 15, 10, col_alpha(col_hex(m->color, 1), 0.45f));
        ui_icon_tile(m->icon, col_hex(m->color, 1), tx, ty, tile, 15);
        if (ui_clicked(tx, ty, tile, tile)) app_open(m->page, 0);
    }
    y += d + 18;
    /* kicker */
    Font kf = F(13, 700);
    const char *kicker = "CronoTools 3.6";
    float kw = font_width(kf, kicker, -1) + 40;
    ui_glass(L.x, y, kw, 32, 16);
    gfx_circle(L.x + 16, y + 16, 4, P.accent);
    font_draw(kf, L.x + 26, y + (32 - font_line_height(kf)) * 0.5f, kicker, -1, P.text);
    y += 48;
    float size = fminf(46, L.w / 7.0f);
    Font tf = FT(size, 850, -0.055f);
    font_draw(tf, L.x - 2, y, "Meno passaggi.", -1, P.text);
    y += size * 1.05f;
    Color stops[4] = {P.accent, col_hex(0xaf52de, 1), col_hex(0xff375f, 1), P.accent};
    float gw = font_width(tf, "Più tempo.", -1);
    font_draw_gradient(tf, L.x - 2, y, "Più tempo.", -1, stops, 4, L.x, L.x + gw * 2, ui.animate ? -ui.time * 0.08f : 0);
    y += size * 1.2f + 12;
    y += ui_para(F(17, 450), "Converti, ritaglia, ridimensiona e crea QR senza installare nulla. Apri, fai, scarica.",
                 L.x, y, L.w, 25, P.text2) + 22;
    if (L.w > 520) {
        float bw = (L.w - 12) / 2;
        if (ui_button("Apri gli strumenti", ICON_NONE, L.x, y, bw, 54)) app_open(PG_TOOLS, 0);
        if (ui_button_ghost("Come funziona", ICON_NONE, L.x + bw + 12, y, bw, 54)) app_page_scroll_to(how_y - L.top + 10);
        y += 54;
    } else {
        if (ui_button("Apri gli strumenti", ICON_NONE, L.x, y, L.w, 54)) app_open(PG_TOOLS, 0);
        y += 66;
        if (ui_button_ghost("Come funziona", ICON_NONE, L.x, y, L.w, 54)) app_page_scroll_to(how_y - L.top + 10);
        y += 54;
    }
    return y + 36;
}

static float ticker(float y) {
    Font f = F(15, 650);
    float widths[T_COUNT], total = 0;
    for (int i = 0; i < T_COUNT; ++i) {
        widths[i] = font_width(f, main_tools[i].name, -1) + 62;
        total += widths[i] + 10;
    }
    float shift = ui.animate ? fmodf(ui.time * 28, total) : 0;
    ui_push_clip(0, y - 12, ui.w, 70);
    float x = -shift;
    for (int pass = 0; pass < 3 && x < ui.w; ++pass)
        for (int i = 0; i < T_COUNT; ++i) {
            if (x + widths[i] > 0 && x < ui.w) {
                ui_glass(x, y, widths[i], 46, 23);
                icon_draw(main_tools[i].icon, x + 16, y + 12, 22, 2.2f, col_hex(main_tools[i].color, 1));
                font_draw(f, x + 46, y + (46 - font_line_height(f)) * 0.5f, main_tools[i].name, -1, P.text);
                if (ui_clicked(x, y, widths[i], 46)) app_open(main_tools[i].page, 0);
            }
            x += widths[i] + 10;
        }
    ui_pop_clip();
    return y + 46 + 44;
}

static float top_cards(float y) {
    int top[3], used;
    top_tools(top, &used);
    y = section_title(top_title(used), y);
    y += ui_para(F(15, 450), "Si aggiorna da solo in base a quello che apri su questo dispositivo.", L.x, y - 6, L.w, 21, P.text2) + 12;
    for (int i = 0; i < 3; ++i) {
        const MainTool *m = &main_tools[top[i]];
        Color c = col_hex(m->color, 1);
        float h = 92;
        ui_card(L.x, y, L.w, h, 26);
        gfx_rrect_vgrad(L.x, y, L.w, h, 26, col_alpha(c, 0.16f), col_alpha(c, 0.02f));
        if (ui_row_button(L.x, y, L.w, h)) app_open(m->page, 0);
        char num[4];
        snprintf(num, sizeof(num), "0%d", i + 1);
        font_draw(F(14, 800), L.x + 20, y + 16, num, -1, c);
        ui_icon_tile(m->icon, c, L.x + 20, y + 38, 40, 12);
        font_draw(F(18, 750), L.x + 74, y + 30, m->name, -1, P.text);
        char note[40];
        usage_note(top[i], note, sizeof(note));
        font_draw(F(13, 500), L.x + 74, y + 54, note, -1, P.text2);
        icon_draw(ICON_ARROW_RIGHT, L.x + L.w - 46, y + h * 0.5f - 12, 24, 2.2f, P.text2);
        y += h + 12;
    }
    return y + 28;
}

static float why(float y) {
    y = section_title("Perché CronoTools", y);
    struct { IconId icon; uint32_t color; const char *title, *desc; } items[3] = {
        {ICON_LOCK, 0x34c759, "I file restano da te", "Le modifiche avvengono sul tuo dispositivo: i file non vengono caricati su un server."},
        {ICON_GIFT, 0xff9500, "Gratis", "Tutti gli strumenti si usano senza pagare."},
        {ICON_USER, 0xaf52de, "Nessun account", "Apri l’app e inizia, senza registrarti."},
    };
    for (int i = 0; i < 3; ++i) {
        float dh = text_wrap(F(15, 450), items[i].desc, 0, 0, L.w - 98, 21, P.text2, ALIGN_LEFT, 0);
        float h = fmaxf(92, dh + 56);
        ui_card(L.x, y, L.w, h, 26);
        ui_icon_tile(items[i].icon, col_hex(items[i].color, 1), L.x + 20, y + 22, 44, 13);
        font_draw(F(18, 750), L.x + 80, y + 20, items[i].title, -1, P.text);
        text_wrap(F(15, 450), items[i].desc, L.x + 80, y + 46, L.w - 98, 21, P.text2, ALIGN_LEFT, 1);
        y += h + 12;
    }
    float h = 118;
    ui_card(L.x, y, L.w, h, 26);
    gfx_rrect_vgrad(L.x, y, L.w, h, 26, col_alpha(P.accent, 0.22f), col_alpha(P.accent, 0.03f));
    Font big = FT(64, 850, -0.05f);
    Color stops[3] = {P.accent, col_hex(0xaf52de, 1), col_hex(0xff375f, 1)};
    font_draw_gradient(big, L.x + 22, y + (h - font_line_height(big)) * 0.5f, "9", -1, stops, 3, L.x + 22, L.x + 80, 0);
    text_wrap(F(19, 750), "strumenti in un posto solo", L.x + 84, y + 36, L.w - 110, 25, P.text, ALIGN_LEFT, 1);
    if (ui_row_button(L.x, y, L.w, h)) app_open(PG_TOOLS, 0);
    return y + h + 40;
}

static float how(float y) {
    how_y = y;
    y = section_title("Come funziona", y);
    const char *t[3] = {"Scegli lo strumento", "Carica il file", "Scarica il risultato"};
    const char *d[3] = {"Dalla home o dalla pagina Strumenti.", "Tocca e scegli dalla galleria, oppure incolla.", "Guarda l’anteprima e salva."};
    for (int i = 0; i < 3; ++i) {
        float h = 96;
        ui_card(L.x, y, L.w, h, 24);
        gfx_rrect(L.x + 22, y + 1, L.w - 44, 3, 1.5f, P.accent);
        char n[4];
        snprintf(n, sizeof(n), "%d", i + 1);
        gfx_circle(L.x + 42, y + h * 0.5f, 20, col_alpha(P.accent, 0.16f));
        ui_text_center(F(17, 800), L.x + 42, y + h * 0.5f - 11, n, P.accent);
        font_draw(F(18, 750), L.x + 78, y + 26, t[i], -1, P.text);
        ui_text_fit(F(14.5f, 450), L.x + 78, y + 52, L.w - 96, d[i], P.text2);
        y += h + 12;
    }
    return y + 28;
}

static float news(float y, int compact) {
    float h = compact ? 86 : 150;
    ui_card(L.x, y, L.w, h, 26);
    gfx_rrect_vgrad(L.x, y, L.w, h, 26, col_alpha(P.accent, 0.20f), col_alpha(col_hex(0xaf52de, 1), 0.06f));
    if (ui_row_button(L.x, y, L.w, h)) app_open(PG_INFO, 0);
    if (compact) {
        font_draw(FT(30, 850, -0.04f), L.x + 20, y + 22, "3.6", -1, P.accent);
        font_draw(F(17, 750), L.x + 86, y + 18, "Glass Update", -1, P.text);
        ui_text_fit(F(13.5f, 450), L.x + 86, y + 44, L.w - 104, "Arriva CronoGlass: la CronoBar diventa una goccia di vetro.", P.text2);
        return y + h + 30;
    }
    gfx_rrect(L.x + 20, y + 20, 52, 28, 14, P.accent);
    ui_text_center(F(14, 800), L.x + 46, y + 25, "3.6", P.on_accent);
    font_draw(FT(22, 800, -0.02f), L.x + 84, y + 21, "Glass Update", -1, P.text);
    text_wrap(F(15, 450), "Arriva CronoGlass: la CronoBar diventa una goccia di vetro.", L.x + 20, y + 62, L.w - 40, 21, P.text2, ALIGN_LEFT, 1);
    ui_text(F(15, 700), L.x + 20, y + h - 36, "Leggi le novità →", P.accent);
    return y + h + 40;
}

static float end_links(float y, int full) {
    if (full) {
        float h = 160;
        ui_card(L.x, y, L.w, h, 28);
        ui_text_center(FT(26, 800, -0.03f), L.x + L.w * 0.5f, y + 28, "Hai un file da sistemare?", P.text);
        float bw = fminf(L.w - 40, 280);
        if (ui_button("Tutti gli strumenti", ICON_GRID, L.x + (L.w - bw) * 0.5f, y + 82, bw, 52)) app_open(PG_TOOLS, 0);
        y += h + 18;
        const char *links[5] = {"Novità e versioni", "Chi siamo", "Guida alla motozappa", "Termini", "Cronoshop.eu"};
        float x = L.x;
        Font f = F(14, 650);
        for (int i = 0; i < 5; ++i) {
            float w = font_width(f, links[i], -1) + 28;
            if (x + w > L.x + L.w) { x = L.x; y += 46; }
            ui_glass(x, y, w, 38, 19);
            font_draw(f, x + 14, y + (38 - font_line_height(f)) * 0.5f, links[i], -1, P.text);
            if (ui_clicked(x, y, w, 38)) {
                if (i == 0) app_open(PG_INFO, 0);
                else if (i == 1) app_open(PG_INFO, 1);
                else if (i == 2) app_open(PG_GUIDE, 0);
                else if (i == 3) app_open(PG_TERMS, 0);
                else platform_open_url("https://www.cronoshop.eu");
            }
            x += w + 8;
        }
        y += 62;
    } else {
        struct { IconId icon; uint32_t color; const char *label; } links[6] = {
            {ICON_GRID, 0x007aff, "Tutti gli strumenti"}, {ICON_STAR, 0xff9500, "Novità e versioni"},
            {ICON_INFO, 0x636366, "Chi siamo"}, {ICON_SPROUT, 0x4c6a3d, "Guida alla motozappa"},
            {ICON_FILE, 0x636366, "Termini"}, {ICON_BAG, 0xaf52de, "Cronoshop.eu"},
        };
        float row = 56, h = row * 6 + 12;
        ui_card(L.x, y, L.w, h, 24);
        for (int i = 0; i < 6; ++i) {
            float ry = y + 6 + i * row;
            if (ui_row_button(L.x + 6, ry, L.w - 12, row)) {
                if (i == 0) app_open(PG_TOOLS, 0);
                else if (i == 1) app_open(PG_INFO, 0);
                else if (i == 2) app_open(PG_INFO, 1);
                else if (i == 3) app_open(PG_GUIDE, 0);
                else if (i == 4) app_open(PG_TERMS, 0);
                else platform_open_url("https://www.cronoshop.eu");
            }
            ui_icon_tile(links[i].icon, col_hex(links[i].color, 1), L.x + 18, ry + 11, 34, 10);
            font_draw(F(16, 650), L.x + 66, ry + 17, links[i].label, -1, P.text);
            icon_draw(ICON_CHEVRON, L.x + L.w - 40, ry + 18, 20, 2.2f, P.text3);
            if (i < 5) gfx_rect(L.x + 66, ry + row - 0.5f, L.w - 84, 1, P.border);
        }
        y += h + 20;
    }
    ui_text_center(F(13, 500), L.x + L.w * 0.5f, y, "© 2026 Crono Inc.", P.text3);
    return y + 30;
}

static float home_full(float y) {
    y = hero(y);
    y = ticker(y);
    y = top_cards(y);
    y = why(y);
    y = how(y);
    y = news(y, 0);
    y = section_title("Domande frequenti", y);
    y = faq_list(y, L.x, L.w) + 30;
    return end_links(y, 1);
}

/* ---------- home minimale ---------- */

static float home_minimal(float y) {
    y = large_title("CronoTools", y) + 6;
    float h = 104;
    ui_card(L.x, y, L.w, h, 26);
    logo_draw(L.x + 20, y + 18, 58, ui.time, P.text, P.accent, ui.animate);
    time_t now = time(NULL);
    struct tm tmv;
    localtime_r(&now, &tmv);
    int hr = tmv.tm_hour;
    const char *greet = hr >= 5 && hr < 13 ? "Buongiorno" : hr >= 13 && hr < 18 ? "Buon pomeriggio" : "Buonasera";
    font_draw(F(20, 800), L.x + 96, y + 20, greet, -1, P.text);
    text_wrap(F(14.5f, 450), "Piccoli strumenti per immagini e file, pronti in un attimo.", L.x + 96, y + 48, L.w - 114, 20, P.text2, ALIGN_LEFT, 1);
    y += h + 26;
    int top[3], used;
    top_tools(top, &used);
    y = section_title(top_title(used), y);
    float gap = 10, cw = (L.w - gap * 2) / 3, ch = 128;
    for (int i = 0; i < 3; ++i) {
        const MainTool *m = &main_tools[top[i]];
        float cx = L.x + i * (cw + gap);
        ui_card(cx, y, cw, ch, 22);
        if (ui_row_button(cx, y, cw, ch)) app_open(m->page, 0);
        ui_icon_tile(m->icon, col_hex(m->color, 1), cx + (cw - 50) * 0.5f, y + 16, 50, 14);
        ui_text_center(F(14.5f, 700), cx + cw * 0.5f, y + 76, m->name, P.text);
        char note[40];
        usage_note(top[i], note, sizeof(note));
        Font nf = F(11.5f, 500);
        if (font_width(nf, note, -1) > cw - 8) nf = F(10, 500);
        ui_text_center(nf, cx + cw * 0.5f, y + 98, note, P.text2);
    }
    y += ch + 30;
    y = section_title("In breve", y);
    struct { IconId icon; uint32_t color; const char *t, *d; } brief[3] = {
        {ICON_LOCK, 0x34c759, "I file restano da te", "Le modifiche avvengono sul tuo dispositivo: i file non vengono caricati su un server."},
        {ICON_GIFT, 0xff9500, "Gratis", "Tutti gli strumenti si usano senza pagare."},
        {ICON_USER, 0xaf52de, "Nessun account", "Apri l’app e inizia, senza registrarti."},
    };
    float rows[3], total = 12;
    for (int i = 0; i < 3; ++i) {
        rows[i] = text_wrap(F(13.5f, 450), brief[i].d, 0, 0, L.w - 90, 19, P.text2, ALIGN_LEFT, 0) + 44;
        total += rows[i];
    }
    ui_card(L.x, y, L.w, total, 24);
    float ry = y + 6;
    for (int i = 0; i < 3; ++i) {
        ui_icon_tile(brief[i].icon, col_hex(brief[i].color, 1), L.x + 18, ry + 12, 36, 10);
        font_draw(F(16, 700), L.x + 70, ry + 10, brief[i].t, -1, P.text);
        text_wrap(F(13.5f, 450), brief[i].d, L.x + 70, ry + 34, L.w - 90, 19, P.text2, ALIGN_LEFT, 1);
        ry += rows[i];
    }
    y += total + 30;
    y = section_title("Come funziona", y);
    const char *st[3] = {"Scegli lo strumento", "Carica il file", "Scarica il risultato"};
    const char *sd[3] = {"Dalla home o dalla pagina Strumenti.", "Tocca e scegli dalla galleria, oppure incolla.", "Guarda l’anteprima e salva."};
    h = 3 * 66 + 12;
    ui_card(L.x, y, L.w, h, 24);
    for (int i = 0; i < 3; ++i) {
        float sy = y + 6 + i * 66;
        char n[4];
        snprintf(n, sizeof(n), "%d", i + 1);
        gfx_circle(L.x + 36, sy + 33, 16, P.accent);
        ui_text_center(F(15, 800), L.x + 36, sy + 23, n, P.on_accent);
        font_draw(F(16, 700), L.x + 66, sy + 13, st[i], -1, P.text);
        ui_text_fit(F(13.5f, 450), L.x + 66, sy + 37, L.w - 84, sd[i], P.text2);
    }
    y += h + 20;
    y = news(y, 1);
    y = section_title("Domande frequenti", y);
    y = faq_list(y, L.x, L.w) + 20;
    return end_links(y, 0);
}

float page_home(float y) {
    return S.minimal ? home_minimal(y) : home_full(y);
}

/* ---------- catalogo Strumenti ---------- */

static char search[128];

static void fold(const char *in, char *out, size_t size) {
    size_t n = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && n + 1 < size; ++p) {
        unsigned char c = *p;
        if (c == 0xC3 && p[1]) {
            unsigned char d = p[1];
            p++;
            char m = 0;
            if ((d >= 0xA0 && d <= 0xA5) || (d >= 0x80 && d <= 0x85)) m = 'a';
            else if ((d >= 0xA8 && d <= 0xAB) || (d >= 0x88 && d <= 0x8B)) m = 'e';
            else if ((d >= 0xAC && d <= 0xAF) || (d >= 0x8C && d <= 0x8F)) m = 'i';
            else if ((d >= 0xB2 && d <= 0xB6) || (d >= 0x92 && d <= 0x96)) m = 'o';
            else if ((d >= 0xB9 && d <= 0xBC) || (d >= 0x99 && d <= 0x9C)) m = 'u';
            if (m) out[n++] = m;
            else if (n + 2 < size) { out[n++] = (char)c; out[n++] = (char)d; }
            continue;
        }
        if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
        out[n++] = (char)c;   /* gli altri caratteri (€, °, …) restano com'erano */
    }
    out[n] = '\0';
}

static int matches(const char *query, const char *a, const char *b) {
    if (!query[0]) return 1;
    char q[128], x[512];
    fold(query, q, sizeof(q));
    char *s = q;
    while (*s == ' ') s++;
    if (!*s) return 1;
    snprintf(x, sizeof(x), "%s %s", a, b ? b : "");
    char fx[512];
    fold(x, fx, sizeof(fx));
    return strstr(fx, s) != NULL;
}

typedef struct { const char *name, *hint; uint32_t color; IconId icon; const char *badge; int action; } HubRow;

static float hub_group(const char *title, const HubRow *rows, int count, float y) {
    int shown[32], n = 0;
    for (int i = 0; i < count && n < 32; ++i)
        if (matches(search, rows[i].name, rows[i].hint)) shown[n++] = i;
    if (!n) return y;
    y = label_caps(title, L.x + 4, y, P.text2) + 10;
    float row = 66, h = n * row + 8;
    ui_card(L.x, y, L.w, h, 24);
    for (int k = 0; k < n; ++k) {
        const HubRow *r = &rows[shown[k]];
        float ry = y + 4 + k * row;
        if (ui_row_button(L.x + 4, ry, L.w - 8, row)) {
            int a = r->action;
            if (a >= 1000) app_open(PG_KIT, a - 1000);
            else if (a == 999) app_open(PG_CONVERT, 4);
            else app_open(main_tools[a].page, 0);
        }
        if (r->badge) ui_badge_text(r->badge, col_hex(r->color, 1), L.x + 16, ry + 12, 42, 12);
        else ui_icon_tile(r->icon, col_hex(r->color, 1), L.x + 16, ry + 12, 42, 12);
        font_draw(F(16, 700), L.x + 72, ry + 13, r->name, -1, P.text);
        ui_text_fit(F(13, 450), L.x + 72, ry + 37, L.w - 120, r->hint, P.text2);
        icon_draw(ICON_CHEVRON, L.x + L.w - 38, ry + 23, 20, 2.2f, P.text3);
        if (k < n - 1) gfx_rect(L.x + 72, ry + row - 0.5f, L.w - 90, 1, P.border);
    }
    return y + h + 26;
}

float page_tools(float y) {
    y = page_header("Strumenti", "Tutti gli strumenti, divisi per categoria.", y);
    {
        /* campo di ricerca: lente a destra, che diventa la "x" per svuotarlo quando c'è testo.
           Il tocco sulla "x" si legge prima del campo, così non apre la tastiera. */
        float bx = L.x + L.w - 48, by = y + 5;
        int had_text = search[0] != 0;
        int pressing = had_text && ui_pressing(bx, by, 42, 42);
        if (had_text && ui_clicked(bx, by, 42, 42)) { search[0] = 0; ui_unfocus(); }
        ui_field(100, search, sizeof(search), "Cerca uno strumento", L.x, y, L.w, 52, 0);
        if (search[0]) {
            if (pressing) gfx_circle(bx + 21, by + 21, 21, col_alpha(P.text, 0.1f));
            icon_draw(ICON_CLOSE, bx + 11, by + 11, 20, 2.2f, P.text2);
        } else {
            icon_draw(ICON_SEARCH, L.x + L.w - 40, y + 15, 22, 2.2f, P.text3);
        }
    }
    y += 52 + 26;
    float start = y;
    HubRow img[5] = {
        {"Converti", "PNG, JPG, PDF e altri formati", 0x007aff, ICON_CONVERT, NULL, T_CONVERT},
        {"Ridimensiona", "Cambia le dimensioni", 0x34c759, ICON_RESIZE, NULL, T_RESIZE},
        {"Ritaglia", "Taglia la parte che serve", 0x0a84ff, ICON_CROP, NULL, T_CROP},
        {"Ruota", "Gira di qualsiasi angolo", 0xff3b30, ICON_ROTATE, NULL, T_ROTATE},
        {"Specchia", "Capovolgi in orizzontale o verticale", 0x5856d6, ICON_FLIP, NULL, T_FLIP},
    };
    HubRow style[2] = {
        {"Filtri", "Effetti e regolazioni", 0xaf52de, ICON_FILTERS, NULL, T_FILTERS},
        {"Colora", "Versione monocolore", 0xff2d55, ICON_COLOR, NULL, T_COLOR},
    };
    HubRow video[1] = {{"Taglia video", "Ritaglia una clip", 0xff3b30, ICON_VIDEO, NULL, T_VIDEO}};
    HubRow util[2] = {
        {"QR Code", "Crea e personalizza", 0x636366, ICON_QR, NULL, T_QR},
        {"Base64", "Si apre in Converti", 0xff9500, ICON_CODE, NULL, 999},
    };
    y = hub_group("Immagini", img, 5, y);
    y = hub_group("Colore e stile", style, 2, y);
    y = hub_group("Video", video, 1, y);
    y = hub_group("Utilità", util, 2, y);
    static char hints[CT_FAMILIES][160];
    for (int g = 0; g < CT_GROUPS; ++g) {
        HubRow rows[CT_FAMILIES];
        int n = 0;
        for (int f = 0; f < CT_FAMILIES; ++f) {
            if (ct_families[f].group != g) continue;
            if (ct_families[f].count > 1)
                snprintf(hints[f], sizeof(hints[f]), "%d varianti · %s", ct_families[f].count, ct_families[f].description);
            else snprintf(hints[f], sizeof(hints[f]), "%s", ct_families[f].description);
            rows[n++] = (HubRow){ct_families[f].name, hints[f], ct_groups[g].color, ICON_NONE, ct_groups[g].icon, 1000 + f};
        }
        y = hub_group(ct_groups[g].name, rows, n, y);
    }
    if (y == start) {
        ui_text_center(F(16, 500), L.x + L.w * 0.5f, y + 20, "Nessuno strumento trovato.", P.text2);
        y += 80;
    }
    return y;
}

/* ---------- strumento rapido (kit) ---------- */

static int kit_family = -1, kit_variant;
static char kit_input[8192], kit_output[16384];
static int kit_ok = -1;
static float kit_copied = -10;

static void kit_reset_sample(void) {
    const CtToolMeta *t = &ct_tools[ct_families[kit_family].first + kit_variant];
    snprintf(kit_input, sizeof(kit_input), "%s", t->sample);
    kit_output[0] = 0;
    kit_ok = -1;
}

float page_kit(float y) {
    int fam = app_page_arg();
    if (fam < 0 || fam >= CT_FAMILIES) fam = 0;
    if (fam != kit_family) {
        kit_family = fam;
        kit_variant = 0;
        kit_reset_sample();
    }
    const CtFamilyMeta *f = &ct_families[fam];
    const CtGroupMeta *g = &ct_groups[f->group];
    if (ui_link("← Tutti gli strumenti", L.x, y, P.accent)) app_back();
    y += 36;
    y = label_caps(g->name, L.x, y, col_hex(g->color, 1)) + 8;
    if (S.minimal) y = large_title(f->name, y) + 2;
    else y += text_wrap(TXT_TITLE, f->name, L.x, y, L.w, 40, P.text, ALIGN_LEFT, 1) + 6;
    const CtToolMeta *tool = &ct_tools[f->first + kit_variant];
    y += ui_para(F(16, 450), tool->description, L.x, y, L.w, 22, P.text2) + 20;

    float pad = 20, cw = L.w - pad * 2;
    /* misura del pannello */
    float note_h = ui_para_measure(F(13, 450), "I dati inseriti vengono elaborati sul dispositivo e non vengono caricati da CronoTools.", cw, 18);
    float h = pad + (f->count > 1 ? 30 + 52 + 18 : 0) + note_h + 18 + 26 + 190 + 16 + 54 + 12 + 50 + pad;
    ui_card(L.x, y, L.w, h, 28);
    float cy = y + pad, cx = L.x + pad;
    if (f->count > 1) {
        label_caps("Variante", cx, cy, P.text2);
        static const char *names[16];
        for (int i = 0; i < f->count && i < 16; ++i) names[i] = ct_tools[f->first + i].name;
        int before = kit_variant;
        ui_select(200, names, f->count, &kit_variant, cx, cy + 26, cw, 52);
        if (kit_variant != before) kit_reset_sample();
        cy += 30 + 52 + 18;
    }
    ui_para(F(13, 450), "I dati inseriti vengono elaborati sul dispositivo e non vengono caricati da CronoTools.", cx, cy, cw, 18, P.text2);
    cy += note_h + 18;
    label_caps("Input", cx, cy, P.text2);
    if (ui_link("Incolla", cx + cw - font_width(F(15, 650), "Incolla", -1), cy - 2, P.accent)) {
        char *clip = platform_clipboard_get();
        if (clip) {
            snprintf(kit_input, sizeof(kit_input), "%s", clip);
            free(clip);
        } else ui_toast("Gli appunti sono vuoti.");
    }
    cy += 26;
    ui_field(201, kit_input, sizeof(kit_input), "Scrivi qui…", cx, cy, cw, 190, 1);
    cy += 190 + 16;
    if (ui_button("Esegui strumento", ICON_PLAY, cx, cy, cw, 54)) {
        ui_unfocus();
        int category = f->group, local = 0;
        for (int i = 0; i < fam; ++i) if (ct_families[i].group == category) local++;
        kit_ok = ct_execute(category, local, kit_variant, kit_input, kit_output, sizeof(kit_output));
    }
    cy += 54 + 12;
    if (ui_button_ghost("Ripristina esempio", ICON_NONE, cx, cy, cw, 50)) { ui_unfocus(); kit_reset_sample(); }
    y += h + 24;

    if (kit_ok == 0) {
        float eh = ui_para_measure(F(15, 600), kit_output, L.w - 40, 21) + 32;
        gfx_rrect(L.x, y, L.w, eh, 20, col_hex(0xff3b30, 0.14f));
        gfx_rrect_border(L.x, y, L.w, eh, 20, 1, col_hex(0xff3b30, 0.5f));
        ui_para(F(15, 600), kit_output, L.x + 20, y + 16, L.w - 40, 21, col_hex(0xff453a, 1));
        y += eh + 20;
    } else if (kit_ok == 1) {
        Font mono = F(15, 450);
        float th = text_wrap(mono, kit_output[0] ? kit_output : " ", 0, 0, L.w - 80, 21, P.text, ALIGN_LEFT, 0);
        float rh = 20 + 26 + th + 24 + 30 + 50 + 20;
        ui_card(L.x, y, L.w, rh, 28);
        label_caps("Risultato", L.x + 20, y + 20, P.text2);
        if (ui.time - kit_copied < 2) font_draw(F(13, 700), L.x + L.w - 90, y + 18, "Copiato", -1, col_hex(0x34c759, 1));
        float by = y + 46;
        gfx_rrect(L.x + 20, by, L.w - 40, th + 24, 16, P.dark ? col_alpha(P.input, 0.75f) : col_alpha(P.input, 0.9f));
        text_wrap(mono, kit_output, L.x + 34, by + 12, L.w - 80, 21, P.text, ALIGN_LEFT, 1);
        by += th + 24 + 16;
        float bw = (L.w - 52) / 2;
        if (ui_button("Copia", ICON_COPY, L.x + 20, by, bw, 50)) {
            if (platform_clipboard_set(kit_output)) kit_copied = ui.time;
            else ui_toast("Accesso agli appunti negato. Seleziona e copia il risultato manualmente.");
        }
        if (ui_button_ghost("Scarica .txt", ICON_DOWNLOAD, L.x + 32 + bw, by, bw, 50)) {
            char name[96], msg[256];
            snprintf(name, sizeof(name), "%s.txt", tool->id);
            platform_save_download(name, "text/plain", kit_output, strlen(kit_output), msg, sizeof(msg));
            ui_toast(msg);
        }
        y += rh + 20;
    }
    return y;
}

/* ---------- articoli ---------- */

static int starts_card(const CtBlock *b, int i, int n) {
    if (b[i].type == CT_VERSION) return 1;
    if (b[i].type == CT_H2) return i == 0 || b[i - 1].type != CT_KICKER;
    if (b[i].type == CT_KICKER) return i + 1 < n && b[i + 1].type == CT_H2;
    return 0;
}

static float block(const CtBlock *b, float x, float y, float w, int draw) {
    Font bold;
    switch (b->type) {
    case CT_TITLE:
        if (S.minimal) return draw ? large_title(b->text, y) - y + 2 : IOS_TITLE_H + 6;
        return text_wrap(FT(34, 850, -0.035f), b->text, x, y, w, 40, P.text, ALIGN_LEFT, draw) + 10;
    case CT_LEAD:
        return text_rich(F(17, 450), F(17, 700), b->text, x, y, w, 25, P.text2, P.text, draw) + 18;
    case CT_KICKER: {
        if (draw) label_caps(b->text, x, y, P.accent);
        return 24;
    }
    case CT_H2:
        return text_wrap(FT(23, 800, -0.02f), b->text, x, y, w, 29, P.text, ALIGN_LEFT, draw) + 12;
    case CT_H3:
        return text_wrap(F(17, 750), b->text, x, y + 4, w, 24, P.text, ALIGN_LEFT, draw) + 12;
    case CT_Q:
        return text_wrap(F(17, 700), b->text, x, y, w, 24, P.text, ALIGN_LEFT, draw) + 6;
    case CT_A:
    case CT_P:
        bold = F(16, 700);
        return text_rich(F(16, 420), bold, b->text, x, y, w, 23, b->type == CT_A ? P.text2 : col_alpha(P.text, 0.88f), P.text, draw) + 12;
    case CT_LI: {
        if (draw) gfx_circle(x + 5, y + 11.5f, 3, P.accent);
        return text_rich(F(15.5f, 420), F(15.5f, 700), b->text, x + 18, y, w - 18, 22, col_alpha(P.text, 0.86f), P.text, draw) + 10;
    }
    case CT_VERSION: {
        const char *sep = strchr(b->text, '\037');
        char name[96];
        int n = sep ? (int)(sep - b->text) : (int)strlen(b->text);
        snprintf(name, sizeof(name), "%.*s", n, b->text);
        float h = text_wrap(FT(21, 800, -0.02f), name, x, y, w, 27, P.text, ALIGN_LEFT, draw);
        if (sep) {
            if (draw) font_draw(F(13.5f, 550), x, y + h + 2, sep + 1, -1, P.text2);
            h += 24;
        }
        return h + 14;
    }
    }
    return 0;
}

static float article_cards(const CtBlock *b, int i, int n, float y) {
    float pad = 22, cw = L.w - pad * 2;
    while (i < n) {
        int j = i + 1;
        while (j < n && !starts_card(b, j, n)) j++;
        float h = pad;
        for (int k = i; k < j; ++k) h += block(&b[k], 0, 0, cw, 0);
        h += pad - 10;
        if (anchor_pending && b[i].type == CT_H2 && !strcmp(b[i].text, "Chi siamo")) {
            app_page_scroll_to(y - L.top);
            anchor_pending = 0;
        }
        ui_card(L.x, y, L.w, h, 26);
        float cy = y + pad;
        for (int k = i; k < j; ++k) cy += block(&b[k], L.x + pad, cy, cw, 1);
        y += h + 14;
        i = j;
    }
    return y;
}

/* Controllo segmentato in stile iOS: la pastiglia scivola sulla voce scelta. */
static float info_tab_pos, info_tab_vel;
static int info_tab;   /* 0 Mobile, 1 Web */

static float segmented(const char *const *labels, int n, int *sel, float x, float y, float w) {
    const float h = 40;
    gfx_rrect(x, y, w, h, 12, col_alpha(P.text, P.dark ? 0.14f : 0.07f));
    float sw = (w - 4) / n;
    ui_spring(&info_tab_pos, &info_tab_vel, (float)*sel, 420, 32);
    if (fabsf(info_tab_pos - *sel) > 0.002f || fabsf(info_tab_vel) > 0.01f) ui.dirty = 1;
    float tx = x + 2 + info_tab_pos * sw;
    gfx_shadow(tx, y + 3, sw, h - 4, 10, 6, col_rgba(0, 0, 0, P.dark ? 0.3f : 0.12f));
    gfx_rrect(tx, y + 2, sw, h - 4, 10, P.dark ? col_hex(0x636366, 1) : col_hex(0xffffff, 1));
    for (int i = 0; i < n; ++i) {
        float cx = x + 2 + i * sw;
        Font f = F(14.5f, i == *sel ? 700 : 550);
        ui_text_center(f, cx + sw * 0.5f, y + (h - font_line_height(f)) * 0.5f, labels[i], P.text);
        if (ui_clicked(cx, y, sw, h)) *sel = i;
    }
    return h;
}

float page_article(float y, PageId which) {
    const CtBlock *b;
    int n;
    switch (which) {
    case PG_INFO: b = ct_info_blocks; n = ct_info_count; break;
    case PG_TERMS: b = ct_terms_blocks; n = ct_terms_count; break;
    case PG_FAQ: b = ct_faq_blocks; n = ct_faq_count; break;
    default: b = ct_guide_blocks; n = ct_guide_count; break;
    }
    int i = 0;
    while (i < n && !starts_card(b, i, n)) {
        y += block(&b[i], L.x, y, L.w, 1);
        i++;
    }
    y += 8;
    if (which == PG_INFO) {
        /* note di rilascio divise: la scheda Mobile mostra l'app, la scheda Web il sito;
           "Chi siamo" e le sezioni seguenti restano sotto, uguali per entrambe */
        static const char *const tabs[2] = {"Mobile", "Web"};
        y += segmented(tabs, 2, &info_tab, L.x, y, L.w) + 18;
        int shared = i;
        while (shared < n && !(b[shared].type == CT_H2 && !strcmp(b[shared].text, "Chi siamo"))) shared++;
        if (info_tab == 0) y = article_cards(ct_info_mobile_blocks, 0, ct_info_mobile_count, y);
        else y = article_cards(b, i, shared, y);
        y = article_cards(b, shared, n, y);
    } else y = article_cards(b, i, n, y);
    if (which == PG_FAQ || which == PG_TERMS || which == PG_GUIDE || which == PG_INFO) {
        y += 10;
        if (ui_button_ghost("Torna alla home", ICON_HOME, L.x, y, L.w, 50)) app_open(PG_HOME, 0);
        y += 50;
    }
    return y;
}
