/* M-Film Print Kiosk: the window.
 *
 * A photo-print kiosk of the early 2000s, the kind that stood in a pharmacy: a yellow bezel,
 * a grey touch screen with a title bar, a column of big orange buttons down the left, and a
 * card reader underneath with a light that comes on when a card goes in. Five steps down the
 * left: the card, the rolls, the print, where the prints go, and printing.
 *
 * Drawn with raylib; everything that develops is kc_core.c, the camera's own darkroom.
 */

#include "kc.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the Barlow typefaces (SIL OFL), the film OS's own, built in (CMakeLists.txt: embed.cmake) */
extern const unsigned char kc_font_semibold[], kc_font_condensed[];
extern const unsigned int kc_font_semibold_size, kc_font_condensed_size;

#define WIN_W 1120
#define WIN_H 780

/* ---------------------------------------------------------------- colours */

static const Color ROOM_TOP   = { 58, 60, 66, 255 };
static const Color ROOM_BOT   = { 30, 31, 35, 255 };
static const Color BEZEL      = { 255, 184, 28, 255 };
static const Color BEZEL_DARK = { 222, 150, 0, 255 };
static const Color BEZEL_LITE = { 255, 214, 110, 255 };
static const Color PLAQUE     = { 178, 34, 40, 255 };
static const Color SCREEN_RIM = { 46, 46, 48, 255 };
static const Color SCREEN_BG  = { 236, 236, 234, 255 };
static const Color BAR_TOP    = { 250, 250, 248, 255 };
static const Color BAR_BOT    = { 214, 214, 210, 255 };
static const Color INK        = { 52, 52, 56, 255 };
static const Color INK_SOFT   = { 110, 110, 116, 255 };
static const Color ORANGE_TOP = { 255, 214, 128, 255 };
static const Color ORANGE_BOT = { 244, 160, 30, 255 };
static const Color ORANGE_RIM = { 196, 120, 0, 255 };
static const Color TEAL       = { 88, 160, 156, 255 };
static const Color TEAL_DARK  = { 58, 120, 117, 255 };
static const Color WHITE_CARD = { 252, 252, 250, 255 };
static const Color GREY_BTN   = { 200, 200, 196, 255 };
static const Color BASE_TOP   = { 214, 214, 210, 255 };
static const Color BASE_BOT   = { 178, 178, 174, 255 };
static const Color SLOT       = { 40, 40, 42, 255 };
static const Color LED_ON     = { 90, 230, 110, 255 };
static const Color LED_OFF    = { 60, 80, 62, 255 };
static const Color RED_TEXT   = { 190, 40, 40, 255 };

/* ---------------------------------------------------------------- text */

static Font f_body, f_head;     /* Barlow SemiBold, Barlow Condensed Bold: loaded big, drawn at any size */

static void load_fonts(void)
{
    static int cps[128];
    int n = 0;
    for (int c = 32; c < 127; c++) cps[n++] = c;
    cps[n++] = 0xB7;    /* · */
    cps[n++] = 0xD7;    /* × */
    cps[n++] = 0x2014;  /* — */
    cps[n++] = 0x2026;  /* … */
    cps[n++] = 0x2019;  /* ’ */
    f_body = LoadFontFromMemory(".ttf", kc_font_semibold, (int) kc_font_semibold_size, 64, cps, n);
    f_head = LoadFontFromMemory(".ttf", kc_font_condensed, (int) kc_font_condensed_size, 96, cps, n);
    SetTextureFilter(f_body.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(f_head.texture, TEXTURE_FILTER_BILINEAR);
}

static float text_w(Font f, const char *s, float size) { return MeasureTextEx(f, s, size, 0).x; }

static void text(Font f, const char *s, float x, float y, float size, Color c)
{
    DrawTextEx(f, s, (Vector2) { roundf(x), roundf(y) }, size, 0, c);
}
static void text_c(Font f, const char *s, float cx, float y, float size, Color c)
{
    text(f, s, cx - text_w(f, s, size) / 2, y, size, c);
}
static void text_r(Font f, const char *s, float rx, float y, float size, Color c)
{
    text(f, s, rx - text_w(f, s, size), y, size, c);
}

/* centred both ways on (cx, cy), by where the capitals' ink actually is in this font: the
 * glyph's own offset and height, not the line's, which has room for accents above and
 * descenders below and so sits a centred line low */
static void text_cc(Font f, const char *s, float cx, float cy, float size, Color c)
{
    int g = GetGlyphIndex(f, 'M');
    float k = size / (float) f.baseSize;
    float top = f.glyphs[g].offsetY * k, h = f.recs[g].height * k;
    text(f, s, cx - text_w(f, s, size) / 2, cy - top - h / 2, size, c);
}

/* words wrapped to width w; the height used */
static float text_wrap(Font f, const char *s, float x, float y, float w, float size, Color c)
{
    char line[512] = "", word[128];
    float yy = y;
    const char *p = s;
    while (*p)
    {
        int n = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && *p != '\n' && n < (int) sizeof(word) - 1) word[n++] = *p++;
        word[n] = 0;
        char trial[640];
        snprintf(trial, sizeof(trial), "%s%s%s", line, line[0] ? " " : "", word);
        if (line[0] && text_w(f, trial, size) > w)
        {
            text(f, line, x, yy, size, c);
            yy += size * 1.25f;
            snprintf(line, sizeof(line), "%s", word);
        }
        else snprintf(line, sizeof(line), "%s", trial);
        if (*p == '\n')
        {
            text(f, line, x, yy, size, c);
            yy += size * 1.25f;
            line[0] = 0;
            p++;
        }
    }
    if (line[0]) { text(f, line, x, yy, size, c); yy += size * 1.25f; }
    return yy - y;
}

/* a path cut from the left to fit */
static const char *fit_left(Font f, const char *s, float size, float w)
{
    static char buf[KC_PATH + 8];
    if (text_w(f, s, size) <= w) return s;
    const char *p = s;
    while (*p)
    {
        snprintf(buf, sizeof(buf), "\xE2\x80\xA6%s", p);
        if (text_w(f, buf, size) <= w) return buf;
        p++;
    }
    return "";
}

/* ---------------------------------------------------------------- input */

static Vector2 mouse;
static int clicked, hand;

static int over(Rectangle r) { return CheckCollisionPointRec(mouse, r); }

/* ---------------------------------------------------------------- widgets */

enum { B_ORANGE, B_GREY, B_TEAL };

static void bevel(Rectangle r, Color top, Color bot, Color rim, float round)
{
    DrawRectangleRounded((Rectangle) { r.x, r.y + 2, r.width, r.height }, round, 8, (Color) { 0, 0, 0, 40 });
    /* a gradient in a rounded box: the rounded box in the bottom colour, the gradient inside it */
    DrawRectangleRounded(r, round, 8, bot);
    float inset = r.height * round * 0.5f;
    DrawRectangleGradientV((int) (r.x + 1), (int) (r.y + inset), (int) (r.width - 2), (int) (r.height / 2 - inset + 1),
                           top, (Color) { (unsigned char) ((top.r + bot.r) / 2), (unsigned char) ((top.g + bot.g) / 2),
                                          (unsigned char) ((top.b + bot.b) / 2), 255 });
    DrawRectangleRounded((Rectangle) { r.x + 1, r.y + 1, r.width - 2, inset * 2 + 1 }, 1.0f, 8, top);
    DrawRectangleRoundedLinesEx(r, round, 8, 1.5f, rim);
}

static int button(Rectangle r, const char *label, int style, int enabled, float size)
{
    int hot = enabled && over(r);
    if (hot) hand = 1;
    int down = hot && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    Rectangle d = r;
    if (down) d.y += 1;
    Color top, bot, rim, ink;
    if (style == B_ORANGE) { top = ORANGE_TOP; bot = ORANGE_BOT; rim = ORANGE_RIM; ink = INK; }
    else if (style == B_TEAL) { top = (Color) { 120, 190, 186, 255 }; bot = TEAL_DARK; rim = (Color) { 40, 90, 88, 255 }; ink = WHITE; }
    else { top = (Color) { 236, 236, 232, 255 }; bot = GREY_BTN; rim = (Color) { 150, 150, 146, 255 }; ink = INK; }
    if (hot && !down) { top = ColorBrightness(top, 0.08f); bot = ColorBrightness(bot, 0.08f); }
    if (!enabled) { top = Fade(top, 0.45f); bot = Fade(bot, 0.45f); rim = Fade(rim, 0.4f); ink = Fade(ink, 0.4f); }
    bevel(d, top, bot, rim, 0.3f);
    text_c(f_body, label, d.x + d.width / 2, d.y + (d.height - size) / 2 - 1, size, ink);
    return hot && clicked;
}

/* ---------------------------------------------------------------- icons, for the steps */

static void icon_card(float x, float y, Color c)
{
    DrawRectangleRounded((Rectangle) { x + 8, y + 4, 26, 34 }, 0.15f, 4, c);
    DrawTriangle((Vector2) { x + 26, y + 4 }, (Vector2) { x + 34, y + 4 }, (Vector2) { x + 34, y + 12 }, ORANGE_TOP);
    for (int i = 0; i < 4; i++) DrawRectangle((int) x + 12 + i * 5, (int) y + 8, 3, 7, ORANGE_TOP);
}
static void icon_roll(float x, float y, Color c)
{
    DrawRectangleRounded((Rectangle) { x + 6, y + 8, 24, 28 }, 0.2f, 4, c);
    DrawRectangle((int) x + 10, (int) y + 4, 16, 5, c);
    DrawRectangle((int) x + 29, (int) y + 14, 10, 16, c);
    DrawRectangle((int) x + 10, (int) y + 16, 16, 12, ORANGE_TOP);
}
static void icon_size(float x, float y, Color c)
{
    DrawRectangleLinesEx((Rectangle) { x + 4, y + 6, 34, 28 }, 3, c);
    DrawRectangle((int) x + 10, (int) y + 12, 14, 10, c);
}
static void icon_folder(float x, float y, Color c)
{
    DrawRectangleRounded((Rectangle) { x + 4, y + 8, 16, 8 }, 0.3f, 4, c);
    DrawRectangleRounded((Rectangle) { x + 4, y + 12, 34, 24 }, 0.15f, 4, c);
}
static void icon_photo(float x, float y, Color c)
{
    DrawRectangleRounded((Rectangle) { x + 4, y + 7, 34, 28 }, 0.15f, 4, c);
    DrawRectangle((int) x + 8, (int) y + 11, 26, 20, ORANGE_TOP);
    DrawTriangle((Vector2) { x + 8, y + 31 }, (Vector2) { x + 26, y + 31 }, (Vector2) { x + 17, y + 18 }, c);
    DrawTriangle((Vector2) { x + 20, y + 31 }, (Vector2) { x + 34, y + 31 }, (Vector2) { x + 27, y + 22 }, c);
    DrawCircle((int) x + 29, (int) y + 16, 3, c);
}

static void icon_print(float x, float y, Color c)
{
    DrawRectangle((int) x + 11, (int) y + 4, 20, 12, c);
    DrawRectangleRounded((Rectangle) { x + 4, y + 14, 34, 16 }, 0.2f, 4, c);
    DrawRectangle((int) x + 11, (int) y + 24, 20, 14, WHITE_CARD);
    DrawRectangleLinesEx((Rectangle) { x + 11, y + 24, 20, 14 }, 2, c);
}

/* ---------------------------------------------------------------- the kiosk's state */

enum { S_CARD, S_ROLLS, S_PHOTOS, S_FILMS, S_PRINT, S_SAVE, S_PRINTING, S_DONE, S_COUNT };
static int screen = S_CARD;

/* M-Film rolls developed as the camera does, or photos from any camera's card with films chosen
 * here: the steps down the left for each */
static int photo_mode = 0;
static const int steps_rolls[] = { S_CARD, S_ROLLS, S_PRINT, S_SAVE, S_PRINTING };
static const int steps_photos[] = { S_CARD, S_PHOTOS, S_FILMS, S_PRINT, S_SAVE, S_PRINTING };
static int nsteps(void) { return photo_mode ? 6 : 5; }
static int step_at(int i) { return photo_mode ? steps_photos[i] : steps_rolls[i]; }
static int step_index(int s)
{
    if (s == S_DONE) s = S_PRINTING;
    for (int i = 0; i < nsteps(); i++) if (step_at(i) == s) return i;
    return 0;
}

static char cards[KC_MAX_CARDS][KC_PATH];
static int ncards = 0;
static char card_open[KC_PATH] = "";        /* the card in use, as found or chosen */
static char card_note[512] = "";            /* something to say about it (a missing film list ...) */
static struct kc_roll rolls[KC_MAX_ROLLS];
static int nrolls = 0;
static int chosen[KC_MAX_ROLLS];
static float rolls_scroll = 0;

static struct kc_options opt = { KC_MEDIUM, KC_JPEG, 92, 0, "" };
static char job_error[512] = "";
static struct kc_status js;
static double printing_since = 0;

static Texture2D preview_tex, thumb_tex[KC_THUMBS];
static int thumbs_seen = -1;

/* the settings kept between runs: the folder, the size, the type */
static void settings_path(char *out, int size)
{
#ifdef _WIN32
    const char *d = getenv("APPDATA");
    snprintf(out, size, "%s/M-Film-Kiosk.cfg", d ? d : ".");
#else
    const char *h = getenv("HOME");
    snprintf(out, size, "%s/.mfilm-kiosk.cfg", h ? h : ".");
#endif
}
static void settings_load(void)
{
    kc_default_out(opt.out, sizeof(opt.out));
    char p[KC_PATH];
    settings_path(p, sizeof(p));
    FILE *f = fopen(p, "r");
    if (!f) return;
    char line[KC_PATH + 16];
    while (fgets(line, sizeof(line), f))
    {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (!strncmp(line, "out=", 4) && line[4]) snprintf(opt.out, sizeof(opt.out), "%s", line + 4);
        else if (!strncmp(line, "size=", 5)) opt.size = atoi(line + 5) % 3;
        else if (!strncmp(line, "type=", 5)) opt.type = atoi(line + 5) % 3;
        else if (!strncmp(line, "quality=", 8)) opt.quality = atoi(line + 8);
        else if (!strncmp(line, "stamp=", 6)) opt.stamp = atoi(line + 6) != 0;
    }
    fclose(f);
    if (opt.quality != 92 && opt.quality != 97) opt.quality = 92;
}
static void settings_save(void)
{
    char p[KC_PATH];
    settings_path(p, sizeof(p));
    FILE *f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "out=%s\nsize=%d\ntype=%d\nquality=%d\nstamp=%d\n", opt.out, opt.size, opt.type, opt.quality, opt.stamp);
    fclose(f);
}

/* photos and films chosen, in photo mode */
static unsigned char ph_chosen[KC_MAX_PHOTOS];
static unsigned char film_chosen[512];
static float photos_scroll = 0, films_scroll = 0;
static int nphotos_chosen(void) { int n = 0; for (int i = 0; i < kc_nphotos(); i++) n += ph_chosen[i]; return n; }
static int nfilms_chosen(void) { int n = 0; for (int i = 0; i < kc_nfilms() && i < 512; i++) n += film_chosen[i]; return n; }

static int nchosen_rolls(void) { int n = 0; for (int i = 0; i < nrolls; i++) n += chosen[i]; return n; }
/* what can be printed: rolls, or photos with at least one film */
static int nchosen(void) { return photo_mode ? (nphotos_chosen() && nfilms_chosen()) : nchosen_rolls(); }
static int frames_chosen(void)
{
    if (photo_mode) return nphotos_chosen() * nfilms_chosen();
    int n = 0;
    for (int i = 0; i < nrolls; i++) if (chosen[i]) n += rolls[i].raws;
    return n;
}

/* the furthest step that can be gone to now */
static int reachable(void)
{
    if (!card_open[0]) return 0;
    if (!photo_mode) return nchosen_rolls() ? 4 : 1;
    if (!nphotos_chosen()) return 1;
    return nfilms_chosen() ? 5 : 2;
}

static void thumbs_forget(void);

/* the card's photos, with the films that come with the kiosk */
static void open_photos(const char *root)
{
    char err[512] = "";
    thumbs_forget();
    if (kc_open_photos(root, err, sizeof(err)) || kc_use_films(NULL, err, sizeof(err)))
    {
        snprintf(card_note, sizeof(card_note), "%s", err);
        card_open[0] = 0;
        photo_mode = 0;
        screen = S_CARD;
        return;
    }
    snprintf(card_open, sizeof(card_open), "%s", root);
    snprintf(card_note, sizeof(card_note), "%s", err);      /* why there are none, or some left out */
    photo_mode = 1;
    memset(ph_chosen, 0, sizeof(ph_chosen));
    photos_scroll = 0;
    films_scroll = 0;
    if (!nfilms_chosen() && kc_nfilms()) film_chosen[0] = 1;   /* a film to start with: the shelf's first */
    screen = S_PHOTOS;
}

/* an M-Film card: its rolls, as the camera develops them; any other card (or one with no roll to
 * develop): its photos */
static void open_card(const char *root)
{
    char err[512] = "";
    card_note[0] = 0;
    nrolls = 0;
    if (kc_card_kind(root) == 2)
    {
        if (kc_open_card(root, err, sizeof(err)))
            snprintf(card_note, sizeof(card_note), "%s", err);
        else
        {
            snprintf(card_note, sizeof(card_note), "%s", err);      /* a warning, if any */
            nrolls = kc_scan(rolls, KC_MAX_ROLLS);
            memset(chosen, 0, sizeof(chosen));
            /* the newest roll that can be developed, chosen to start with */
            int any = 0;
            for (int i = 0; i < nrolls; i++) if (rolls[i].raws) { chosen[i] = 1; any = 1; break; }
            if (any)
            {
                snprintf(card_open, sizeof(card_open), "%s", root);
                photo_mode = 0;
                rolls_scroll = 0;
                screen = S_ROLLS;
                return;
            }
        }
    }
    open_photos(root);
}

/* the cards plugged in, looked for every second and a half; a new one is opened */
static void poll_cards(void)
{
    static double last = -10;
    if (GetTime() - last < 1.5) return;
    last = GetTime();
    char now[KC_MAX_CARDS][KC_PATH];
    int n = kc_find_cards(now, KC_MAX_CARDS);
    int fresh = -1;
    for (int i = 0; i < n; i++)
    {
        int seen = 0;
        for (int k = 0; k < ncards; k++) if (!strcmp(now[i], cards[k])) seen = 1;
        if (!seen && fresh < 0) fresh = i;
    }
    /* the card in use taken out: back to the start, unless prints are being made */
    if (card_open[0] && screen != S_PRINTING)
    {
        int still = 0;
        for (int i = 0; i < n; i++) if (!strcmp(now[i], card_open)) still = 1;
        int was_found = 0;
        for (int k = 0; k < ncards; k++) if (!strcmp(cards[k], card_open)) was_found = 1;
        if (was_found && !still)
        {
            card_open[0] = 0; nrolls = 0; photo_mode = 0; screen = S_CARD;
            thumbs_forget();
            snprintf(card_note, sizeof(card_note), "The card was taken out.");
        }
    }
    memcpy(cards, now, sizeof(now[0]) * n);
    ncards = n;
    if (fresh >= 0 && screen == S_CARD) open_card(cards[fresh]);
}

static void start_printing(void)
{
    job_error[0] = 0;
    settings_save();
    memset(&js, 0, sizeof(js));
    thumbs_seen = -1;
    if (photo_mode)
    {
        static int list[KC_MAX_PHOTOS];
        int films[512], n = 0, nf = 0;
        for (int i = 0; i < kc_nphotos(); i++) if (ph_chosen[i]) list[n++] = i;
        for (int i = 0; i < kc_nfilms() && i < 512; i++) if (film_chosen[i]) films[nf++] = i;
        if (kc_job_start_photos(list, n, films, nf, &opt, job_error, sizeof(job_error))) return;
    }
    else
    {
        int list[KC_MAX_ROLLS], n = 0;
        for (int i = 0; i < nrolls; i++) if (chosen[i]) list[n++] = rolls[i].number;
        if (kc_job_start(list, n, &opt, job_error, sizeof(job_error))) return;
    }
    printing_since = GetTime();
    screen = S_PRINTING;
}

/* ---------------------------------------------------------------- the frame of the kiosk */

static Rectangle scr, content, leftcol, bottombar;

static void draw_cabinet(void)
{
    DrawRectangleGradientV(0, 0, WIN_W, WIN_H, ROOM_TOP, ROOM_BOT);
    /* the base: a card reader and a print slot, under the screen */
    Rectangle base = { 150, 600, WIN_W - 300, 168 };
    DrawRectangleRounded((Rectangle) { base.x + 6, base.y + 8, base.width, base.height }, 0.08f, 8, (Color) { 0, 0, 0, 70 });
    DrawRectangleRounded(base, 0.08f, 8, BASE_BOT);
    DrawRectangleGradientV((int) base.x + 4, (int) base.y + 4, (int) base.width - 8, 70, BASE_TOP, BASE_BOT);
    /* slots */
    struct { const char *label; float x, w; } slots[] = {
        { "SD \xC2\xB7 SDHC \xC2\xB7 SDXC", base.x + 40, 170 }, { "COMPACTFLASH", base.x + 240, 150 },
        { "USB", base.x + 420, 60 }, { "MEMORY STICK", base.x + 510, 120 } };
    for (int i = 0; i < 4; i++)
    {
        DrawRectangleRounded((Rectangle) { slots[i].x, base.y + 30, slots[i].w, 12 }, 0.5f, 4, SLOT);
        text_c(f_body, slots[i].label, slots[i].x + slots[i].w / 2, base.y + 46, 11, INK_SOFT);
    }
    /* the card light: on while a card is in */
    int lit = card_open[0] != 0;
    float pulse = screen == S_PRINTING ? 0.6f + 0.4f * sinf((float) GetTime() * 8) : 1.0f;
    Color led = lit ? Fade(LED_ON, pulse) : LED_OFF;
    if (lit) DrawCircle((int) (base.x + base.width - 60), (int) base.y + 36, 11, Fade(LED_ON, 0.25f * pulse));
    DrawCircle((int) (base.x + base.width - 60), (int) base.y + 36, 6, led);
    text_c(f_body, lit ? "CARD IN" : "NO CARD", base.x + base.width - 60, base.y + 46, 11, INK_SOFT);
    /* the orange front panel and the print slot */
    Rectangle front = { base.x + 4, base.y + 76, base.width - 8, base.height - 84 };
    DrawRectangleRounded(front, 0.1f, 8, BEZEL);
    DrawRectangleGradientV((int) front.x + 6, (int) front.y + 4, (int) front.width - 12, 24, BEZEL_LITE, BEZEL);
    Rectangle slot = { front.x + front.width / 2 - 150, front.y + 34, 300, 14 };
    DrawRectangleRounded(slot, 0.5f, 6, SLOT);
    text_c(f_head, "PRINTS", slot.x + slot.width / 2, slot.y + 20, 16, (Color) { 120, 70, 0, 255 });
    /* a print coming out of the slot while printing */
    if (screen == S_PRINTING && js.progress > 0)
    {
        float out = 6 + 30 * js.progress / 1000.0f;
        DrawRectangle((int) slot.x + 60, (int) (slot.y + 7), 180, (int) out, WHITE_CARD);
        DrawRectangleLines((int) slot.x + 60, (int) (slot.y + 7), 180, (int) out, (Color) { 200, 200, 196, 255 });
    }

    /* the bezel round the screen */
    Rectangle bez = { 40, 20, WIN_W - 80, 590 };
    DrawRectangleRounded((Rectangle) { bez.x + 6, bez.y + 10, bez.width, bez.height }, 0.05f, 12, (Color) { 0, 0, 0, 90 });
    DrawRectangleRounded(bez, 0.05f, 12, BEZEL_DARK);
    DrawRectangleRounded((Rectangle) { bez.x + 4, bez.y + 3, bez.width - 8, bez.height - 8 }, 0.05f, 12, BEZEL);
    DrawRectangleGradientV((int) bez.x + 30, (int) bez.y + 4, (int) bez.width - 60, 18, BEZEL_LITE, BEZEL);
    scr = (Rectangle) { 70, 62, WIN_W - 140, 520 };
    float strip_top = bez.y + 3, strip_bot = scr.y - 8;        /* the bezel's face above the screen's rim */
    text_cc(f_head, "M-FILM", WIN_W / 2.0f, (strip_top + strip_bot) / 2, 24, PLAQUE);

    DrawRectangleRounded((Rectangle) { scr.x - 8, scr.y - 8, scr.width + 16, scr.height + 16 }, 0.02f, 8, SCREEN_RIM);
    DrawRectangleRec(scr, SCREEN_BG);
    /* the title bar */
    DrawRectangleGradientV((int) scr.x, (int) scr.y, (int) scr.width, 38, BAR_TOP, BAR_BOT);
    DrawLine((int) scr.x, (int) scr.y + 38, (int) (scr.x + scr.width), (int) scr.y + 38, (Color) { 170, 170, 166, 255 });
    DrawRectangle((int) scr.x + 8, (int) scr.y + 7, 74, 24, PLAQUE);
    text_cc(f_head, "M-Film", scr.x + 45, scr.y + 19, 20, WHITE);
    static const char *ask[S_COUNT] = {
        "Insert your memory card. Touch an option below.",
        "Which rolls would you like to print? Touch a roll to choose it.",
        "Which photos would you like to print? Touch a photo to choose it.",
        "Which film should your photos be printed on? Choose one or more.",
        "What kind of prints would you like?",
        "Where should your prints go?",
        "Your prints are being made. Please keep the card in.",
        "Your prints are ready. Thank you!" };
    text(f_body, ask[screen], scr.x + 96, scr.y + 10, 17, INK);

    leftcol = (Rectangle) { scr.x + 10, scr.y + 50, 240, scr.height - 50 - 60 };
    content = (Rectangle) { scr.x + 262, scr.y + 50, scr.width - 272, scr.height - 50 - 60 };
    bottombar = (Rectangle) { scr.x, scr.y + scr.height - 52, scr.width, 52 };
    DrawRectangleGradientV((int) bottombar.x, (int) bottombar.y, (int) bottombar.width, (int) bottombar.height,
                           (Color) { 222, 222, 218, 255 }, (Color) { 196, 196, 192, 255 });
    char ver[64];
    snprintf(ver, sizeof(ver), "v%s", kc_version());
    text(f_body, ver, scr.x + 10, bottombar.y + 30, 11, INK_SOFT);
}

/* the steps down the left: where you are, and a way back to the ones done */
static void draw_steps(void)
{
    int n = nsteps(), printing = screen == S_PRINTING, at = step_index(screen), reach = reachable();
    float gap = 8, h = (leftcol.height - gap * (n - 1)) / n;
    if (h > 64) h = 64;
    for (int i = 0; i < n; i++)
    {
        int s = step_at(i);
        const char *name = s == S_CARD ? "Memory Card" : s == S_ROLLS ? "Choose Rolls" : s == S_PHOTOS ? "Choose Photos"
                         : s == S_FILMS ? "Choose Film" : s == S_PRINT ? "Print Size & Type" : s == S_SAVE ? "Save Prints To" : "Print";
        void (*icon)(float, float, Color) = s == S_CARD ? icon_card : s == S_ROLLS || s == S_FILMS ? icon_roll : s == S_PHOTOS ? icon_photo
                                          : s == S_PRINT ? icon_size : s == S_SAVE ? icon_folder : icon_print;
        Rectangle r = { leftcol.x, leftcol.y + i * (h + gap), leftcol.width, h };
        int can = !printing && i <= reach;
        int hot = can && over(r);
        if (hot) hand = 1;
        Color top = ORANGE_TOP, bot = ORANGE_BOT;
        if (i == at) { top = (Color) { 255, 236, 190, 255 }; bot = (Color) { 255, 196, 80, 255 }; }
        else if (hot) { top = ColorBrightness(top, 0.08f); bot = ColorBrightness(bot, 0.08f); }
        if (!can && i != at) { top = Fade(top, 0.5f); bot = Fade(bot, 0.5f); }
        bevel(r, top, bot, i == at ? PLAQUE : ORANGE_RIM, 0.18f);
        /* the picture on the left of each, as the kiosk's buttons had */
        float ts = h - 16;
        DrawRectangleRounded((Rectangle) { r.x + 8, r.y + 8, ts, ts }, 0.2f, 4, Fade(WHITE_CARD, 0.75f));
        icon(r.x + 8 + (ts - 42) / 2, r.y + 8 + (ts - 42) / 2, i == at ? PLAQUE : (Color) { 120, 80, 20, 255 });
        char label[48];
        snprintf(label, sizeof(label), "%d  %s", i + 1, name);
        text(f_body, label, r.x + ts + 18, r.y + (h - 19) / 2, 19, i == at || can ? INK : Fade(INK, 0.5f));
        if (hot && clicked)
        {
            if (s == S_PRINTING) { if (screen == S_DONE) screen = S_SAVE; else start_printing(); }
            else screen = s;
        }
    }
}

/* ---------------------------------------------------------------- the steps */

static void hero(Rectangle r, const char *title, const char *sub)
{
    DrawRectangleRounded(r, 0.06f, 8, TEAL);
    DrawRectangleGradientV((int) r.x + 6, (int) r.y + 4, (int) r.width - 12, 30, (Color) { 120, 186, 182, 255 }, TEAL);
    text(f_head, title, r.x + 24, r.y + 18, 38, WHITE);
    if (sub) text_wrap(f_body, sub, r.x + 26, r.y + 64, r.width - 220, 17, (Color) { 230, 248, 246, 255 });
}

static void step_card(void)
{
    Rectangle h = { content.x, content.y, content.width, 170 };
    hero(h, "Insert your memory card", "Put the card from your camera in the reader below: your M-Film rolls, "
         "or the RAW photos from any camera (DNG or CR2), are found as soon as it's in. A copy of a card on this "
         "computer works too: drop its folder here.");
    /* a card sliding into its slot, over and over */
    float t = fmodf((float) GetTime(), 2.4f) / 2.4f;
    float y = h.y + 30 + (t < 0.6f ? t / 0.6f * 60 : 60);
    float a = t < 0.75f ? 1.0f : 1.0f - (t - 0.75f) / 0.25f;
    Rectangle slot = { h.x + h.width - 160, h.y + 128, 120, 10 };
    DrawRectangleRounded((Rectangle) { slot.x + 26, y, 68, 84 > slot.y - y ? slot.y - y : 84 }, 0.12f, 4, Fade(WHITE_CARD, a));
    DrawRectangle((int) slot.x + 32, (int) y + 6, 30, 3, Fade(TEAL_DARK, a));
    DrawRectangleRounded(slot, 0.5f, 4, SLOT);

    float yy = h.y + h.height + 16;
    if (card_note[0])
        yy += text_wrap(f_body, card_note, content.x + 4, yy, content.width - 8, 16, RED_TEXT) + 6;
    text(f_body, ncards ? "Cards found:" : "Looking for a card\xE2\x80\xA6", content.x + 4, yy, 18, INK);
    yy += 30;
    for (int i = 0; i < ncards && i < 3; i++)
    {
        Rectangle r = { content.x, yy, content.width, 56 };
        int hot = over(r);
        if (hot) hand = 1;
        DrawRectangleRounded(r, 0.15f, 6, hot ? (Color) { 255, 246, 224, 255 } : WHITE_CARD);
        DrawRectangleRoundedLinesEx(r, 0.15f, 6, 1.5f, hot ? ORANGE_RIM : (Color) { 200, 200, 196, 255 });
        icon_card(r.x + 10, r.y + 7, TEAL_DARK);
        text(f_body, kc_basename(cards[i]), r.x + 60, r.y + 8, 20, INK);
        if (kc_card_kind(cards[i]) == 2) text_r(f_body, "M-FILM", r.x + r.width - 110, r.y + 10, 12, PLAQUE);
        text(f_body, fit_left(f_body, cards[i], 14, r.width - 200), r.x + 60, r.y + 32, 14, INK_SOFT);
        text_r(f_body, "Open \xE2\x80\x94", r.x + r.width - 16, r.y + 18, 18, ORANGE_RIM);
        if (hot && clicked) open_card(cards[i]);
        yy += 64;
    }
    if (button((Rectangle) { content.x, content.y + content.height - 48, 260, 46 }, "Browse for a folder\xE2\x80\xA6", B_GREY, 1, 18))
    {
        char p[KC_PATH];
        if (kc_pick_folder("Choose your memory card, or a folder of photos", p, sizeof(p))) open_card(p);
    }
}

static void step_rolls(void)
{
    char head[128];
    snprintf(head, sizeof(head), "%d roll%s on %s", nrolls, nrolls == 1 ? "" : "s", kc_basename(card_open));
    text(f_head, head, content.x + 4, content.y + 2, 28, INK);
    if (card_note[0]) text(f_body, card_note, content.x + 4, content.y + 34, 13, RED_TEXT);
    Rectangle area = { content.x, content.y + 52, content.width, content.height - 52 };
    if (!nrolls)
    {
        text_wrap(f_body, "No M-Film rolls on this card yet. Load a roll in the camera, shoot it, and bring the card back.",
                  area.x + 4, area.y + 10, area.width - 8, 18, INK_SOFT);
        return;
    }
    const int cols = 3;
    const float gap = 12, tw = (area.width - gap * (cols - 1)) / cols, th = 118;
    int rows = (nrolls + cols - 1) / cols;
    float full = rows * (th + gap) - gap, maxs = full > area.height ? full - area.height : 0;
    if (over(area)) rolls_scroll -= GetMouseWheelMove() * 40;
    rolls_scroll = rolls_scroll < 0 ? 0 : rolls_scroll > maxs ? maxs : rolls_scroll;
    BeginScissorMode((int) area.x, (int) area.y, (int) area.width, (int) area.height);
    for (int i = 0; i < nrolls; i++)
    {
        const struct kc_roll *r = &rolls[i];
        Rectangle t = { area.x + (i % cols) * (tw + gap), area.y + (i / cols) * (th + gap) - rolls_scroll, tw, th };
        int can = r->raws > 0 && r->film_index >= 0;
        int hot = can && over(t) && over(area);
        if (hot) hand = 1;
        if (hot && clicked) chosen[i] = !chosen[i];
        Color bg = chosen[i] ? (Color) { 255, 241, 208, 255 } : WHITE_CARD;
        DrawRectangleRounded(t, 0.1f, 6, can ? bg : (Color) { 228, 228, 224, 255 });
        DrawRectangleRoundedLinesEx(t, 0.1f, 6, chosen[i] ? 3.0f : 1.5f, chosen[i] ? ORANGE_RIM : (Color) { 196, 196, 192, 255 });
        /* the canister's band in the film's colour, from its name: steady, not meaningful */
        unsigned hsh = 5381;
        for (const char *c = r->film; *c; c++) hsh = hsh * 33 + (unsigned char) *c;
        Color band = ColorFromHSV((float) (hsh % 360), 0.55f, 0.85f);
        DrawRectangleRounded((Rectangle) { t.x + 10, t.y + 10, 30, t.height - 20 }, 0.3f, 4, can ? band : GREY_BTN);
        DrawRectangle((int) t.x + 16, (int) t.y + 6, 18, 6, INK_SOFT);
        char line[64];
        snprintf(line, sizeof(line), "ROLL %03d", r->number);
        text(f_body, line, t.x + 52, t.y + 12, 14, INK_SOFT);
        text(f_head, r->film, t.x + 52, t.y + 28, 26, can ? INK : INK_SOFT);
        if (!can) snprintf(line, sizeof(line), r->film_index < 0 ? "Film not on the shelf" : r->shot ? "No RAWs on the card" : "Nothing shot yet");
        else snprintf(line, sizeof(line), "%d frame%s to print", r->raws, r->raws == 1 ? "" : "s");
        text(f_body, line, t.x + 52, t.y + 62, 16, can ? INK : RED_TEXT);
        snprintf(line, sizeof(line), "%.10s", r->last[0] ? r->last : r->loaded);
        text(f_body, line, t.x + 52, t.y + 86, 14, INK_SOFT);
        if (chosen[i])
        {
            DrawCircle((int) (t.x + t.width - 22), (int) t.y + 22, 13, ORANGE_BOT);
            DrawLineEx((Vector2) { t.x + t.width - 29, t.y + 22 }, (Vector2) { t.x + t.width - 24, t.y + 28 }, 3, WHITE);
            DrawLineEx((Vector2) { t.x + t.width - 24, t.y + 28 }, (Vector2) { t.x + t.width - 14, t.y + 15 }, 3, WHITE);
        }
    }
    EndScissorMode();
    if (maxs > 0)
    {
        float bar = area.height * area.height / full;
        DrawRectangleRounded((Rectangle) { area.x + area.width - 4, area.y + rolls_scroll / maxs * (area.height - bar), 4, bar }, 1, 4, Fade(INK, 0.3f));
    }
}

/* ---------------------------------------------------------------- photos: thumbnails */

/* a thumbnail a photo, from the JPEG preview its RAW carries, made a few a frame and kept for
 * the ones near the screen */
#define THUMB_KEEP 360
static Texture2D *ph_tex = 0;
static signed char *ph_state = 0;       /* 0 not made, 1 made, -1 none to be had */
static int ph_made = 0;

static void thumbs_forget(void)
{
    if (!ph_tex) return;
    for (int i = 0; i < KC_MAX_PHOTOS; i++) if (ph_state[i] == 1) UnloadTexture(ph_tex[i]);
    memset(ph_state, 0, KC_MAX_PHOTOS);
    ph_made = 0;
}

static void thumb_make(int i)
{
    const struct kc_photo *p = kc_photo(i);
    ph_state[i] = -1;
    if (!p || !p->prev_off || !p->prev_len || p->prev_len > 64u << 20) return;
    FILE *f = fopen(p->path, "rb");
    if (!f) return;
    unsigned char *buf = malloc(p->prev_len);
    int ok = buf && !fseek(f, (long) p->prev_off, SEEK_SET) && fread(buf, 1, p->prev_len, f) == p->prev_len;
    fclose(f);
    if (!ok) { free(buf); return; }
    Image im = LoadImageFromMemory(".jpg", buf, (int) p->prev_len);
    free(buf);
    if (!im.data) return;
    /* about the tile's size, upright */
    float k = 240.0f / (float) (im.width > im.height ? im.width : im.height);
    if (k < 1) ImageResize(&im, (int) (im.width * k), (int) (im.height * k));
    if (p->orient == 6) ImageRotateCW(&im);
    else if (p->orient == 8) ImageRotateCCW(&im);
    else if (p->orient == 3) { ImageRotateCW(&im); ImageRotateCW(&im); }
    ph_tex[i] = LoadTextureFromImage(im);
    SetTextureFilter(ph_tex[i], TEXTURE_FILTER_BILINEAR);
    UnloadImage(im);
    ph_state[i] = 1;
    ph_made++;
}

static void step_photos(void)
{
    if (!ph_tex)
    {
        ph_tex = calloc(KC_MAX_PHOTOS, sizeof(Texture2D));
        ph_state = calloc(KC_MAX_PHOTOS, 1);
        if (!ph_tex || !ph_state) return;
    }
    int n = kc_nphotos();
    char head[160];
    snprintf(head, sizeof(head), "%d photo%s on %s", n, n == 1 ? "" : "s", kc_basename(card_open));
    text(f_head, head, content.x + 4, content.y + 2, 28, INK);
    Rectangle area = { content.x, content.y + 52, content.width, content.height - 52 };
    if (!n)
    {
        float y = area.y + 10;
        if (card_note[0]) y += text_wrap(f_body, card_note, area.x + 4, y, area.width - 8, 18, RED_TEXT) + 10;
        if (kc_photos_refused())
        {
            /* macOS lets the kiosk into what is chosen in its own chooser: opened on this card, one click */
            if (button((Rectangle) { area.x, y, 330, 50 }, "Give the kiosk access\xE2\x80\xA6", B_ORANGE, 1, 20))
            {
                char p[KC_PATH], was[KC_PATH];
                snprintf(was, sizeof(was), "%s", card_open);
                if (kc_pick_folder_from("Click Choose to let the kiosk read this card's photos", was, p, sizeof(p)))
                    open_card(p);
            }
            y += 66;
        }
        text_wrap(f_body, "The kiosk prints from RAWs (DNG or CR2): the camera's card, its DCIM folder, or any folder "
                  "of RAWs on this computer. Choose another with Memory Card, or drop a folder on the window.",
                  area.x + 4, y, area.width - 8, 16, INK_SOFT);
        return;
    }
    if (card_note[0]) text(f_body, card_note, content.x + 4, content.y + 34, 13, RED_TEXT);
    const int cols = 5;
    const float gap = 10, tw = (area.width - gap * (cols - 1)) / cols, th = tw * 0.78f;
    int rows = (n + cols - 1) / cols;
    float full = rows * (th + gap) - gap, maxs = full > area.height ? full - area.height : 0;
    if (over(area)) photos_scroll -= GetMouseWheelMove() * 60;
    photos_scroll = photos_scroll < 0 ? 0 : photos_scroll > maxs ? maxs : photos_scroll;
    int first = (int) (photos_scroll / (th + gap)) * cols, last = first + (int) (area.height / (th + gap) + 2) * cols;
    if (last > n) last = n;
    /* two new thumbnails a frame, from the top of what's showing; far ones let go when many are kept */
    int budget = 2;
    for (int i = first; i < last && budget; i++) if (!ph_state[i]) { thumb_make(i); budget--; }
    if (ph_made > THUMB_KEEP)
        for (int i = 0; i < n && ph_made > THUMB_KEEP; i++)
            if (ph_state[i] == 1 && (i < first - 3 * cols || i > last + 3 * cols)) { UnloadTexture(ph_tex[i]); ph_state[i] = 0; ph_made--; }
    BeginScissorMode((int) area.x, (int) area.y, (int) area.width, (int) area.height);
    for (int i = first; i < last; i++)
    {
        const struct kc_photo *p = kc_photo(i);
        Rectangle r = { area.x + (i % cols) * (tw + gap), area.y + (i / cols) * (th + gap) - photos_scroll, tw, th };
        int hot = over(r) && over(area);
        if (hot) { hand = 1; if (clicked) ph_chosen[i] = !ph_chosen[i]; }
        DrawRectangleRounded(r, 0.06f, 4, ph_chosen[i] ? (Color) { 255, 241, 208, 255 } : WHITE_CARD);
        Rectangle pic = { r.x + 6, r.y + 6, r.width - 12, r.height - 30 };
        DrawRectangleRec(pic, (Color) { 40, 40, 42, 255 });
        if (ph_state[i] == 1)
        {
            Texture2D tx = ph_tex[i];
            float k = fminf(pic.width / tx.width, pic.height / tx.height), w = tx.width * k, h = tx.height * k;
            DrawTexturePro(tx, (Rectangle) { 0, 0, (float) tx.width, (float) tx.height },
                           (Rectangle) { pic.x + (pic.width - w) / 2, pic.y + (pic.height - h) / 2, w, h }, (Vector2) { 0, 0 }, 0, WHITE);
        }
        else text_c(f_body, ph_state[i] < 0 ? "no preview" : "\xE2\x80\xA6", pic.x + pic.width / 2, pic.y + pic.height / 2 - 7, 13, GREY_BTN);
        text(f_body, p->name, r.x + 7, r.y + r.height - 21, 13, INK);
        if (p->when[0]) text_r(f_body, p->when + 5, r.x + r.width - 7, r.y + r.height - 21, 11, INK_SOFT);
        DrawRectangleRoundedLinesEx(r, 0.06f, 4, ph_chosen[i] ? 3.0f : 1.0f, ph_chosen[i] ? ORANGE_RIM : hot ? ORANGE_BOT : (Color) { 196, 196, 192, 255 });
        if (ph_chosen[i])
        {
            DrawCircle((int) (r.x + r.width - 18), (int) r.y + 18, 11, ORANGE_BOT);
            DrawLineEx((Vector2) { r.x + r.width - 24, r.y + 18 }, (Vector2) { r.x + r.width - 20, r.y + 23 }, 3, WHITE);
            DrawLineEx((Vector2) { r.x + r.width - 20, r.y + 23 }, (Vector2) { r.x + r.width - 12, r.y + 12 }, 3, WHITE);
        }
    }
    EndScissorMode();
    if (maxs > 0)
    {
        float bar = area.height * area.height / full;
        DrawRectangleRounded((Rectangle) { area.x + area.width - 4, area.y + photos_scroll / maxs * (area.height - bar), 4, bar }, 1, 4, Fade(INK, 0.3f));
    }
}

/* ---------------------------------------------------------------- photos: the films */

/* the camera shelf's five marks for a film's grain, punch, colour and warmth */
static void dots(float x, float y, int v, Color on)
{
    for (int k = 0; k < 5; k++) DrawCircle((int) (x + k * 9), (int) y, 3, k < v ? on : (Color) { 214, 214, 210, 255 });
}

static void step_films(void)
{
    int n = kc_nfilms();
    char head[96];
    snprintf(head, sizeof(head), "%d film%s chosen for %d photo%s", nfilms_chosen(), nfilms_chosen() == 1 ? "" : "s",
             nphotos_chosen(), nphotos_chosen() == 1 ? "" : "s");
    text(f_head, head, content.x + 4, content.y + 2, 28, INK);
    text(f_body, "Each film's prints go in a folder of their own.", content.x + 4, content.y + 34, 13, INK_SOFT);
    Rectangle area = { content.x, content.y + 52, content.width, content.height - 52 };
    const int cols = 3;
    const float gap = 10, tw = (area.width - gap * (cols - 1)) / cols, th = 96;
    int rows = (n + cols - 1) / cols;
    float full = rows * (th + gap) - gap, maxs = full > area.height ? full - area.height : 0;
    if (over(area)) films_scroll -= GetMouseWheelMove() * 60;
    films_scroll = films_scroll < 0 ? 0 : films_scroll > maxs ? maxs : films_scroll;
    BeginScissorMode((int) area.x, (int) area.y, (int) area.width, (int) area.height);
    for (int i = 0; i < n && i < 512; i++)
    {
        Rectangle r = { area.x + (i % cols) * (tw + gap), area.y + (i / cols) * (th + gap) - films_scroll, tw, th };
        if (r.y > area.y + area.height || r.y + r.height < area.y) continue;
        struct kc_film f;
        kc_film(i, &f);
        int hot = over(r) && over(area);
        if (hot) { hand = 1; if (clicked) film_chosen[i] = !film_chosen[i]; }
        DrawRectangleRounded(r, 0.1f, 6, film_chosen[i] ? (Color) { 255, 241, 208, 255 } : WHITE_CARD);
        DrawRectangleRoundedLinesEx(r, 0.1f, 6, film_chosen[i] ? 3.0f : 1.5f, film_chosen[i] ? ORANGE_RIM : hot ? ORANGE_BOT : (Color) { 196, 196, 192, 255 });
        unsigned hsh = 5381;
        for (const char *c = f.name; c && *c; c++) hsh = hsh * 33 + (unsigned char) *c;
        DrawRectangleRounded((Rectangle) { r.x + 8, r.y + 10, 22, r.height - 20 }, 0.3f, 4, ColorFromHSV((float) (hsh % 360), 0.55f, 0.85f));
        char l[64];
        snprintf(l, sizeof(l), "%s \xC2\xB7 ISO %d \xC2\xB7 %s", f.brand ? f.brand : "", f.iso, f.process ? f.process : "");
        text(f_body, l, r.x + 40, r.y + 8, 12, INK_SOFT);
        text(f_head, f.name ? f.name : "?", r.x + 40, r.y + 22, 24, INK);
        static const char *k[] = { "GRAIN", "PUNCH", "COLOUR", "WARMTH" };
        int v[] = { f.grain, f.punch, f.colour, f.warmth };
        for (int j = 0; j < 4; j++)
        {
            float x = r.x + 40 + (j % 2) * ((r.width - 48) / 2), y = r.y + 56 + (j / 2) * 18;
            text(f_body, k[j], x, y - 6, 10, INK_SOFT);
            dots(x + 52, y, v[j], ORANGE_BOT);
        }
        if (film_chosen[i])
        {
            DrawCircle((int) (r.x + r.width - 18), (int) r.y + 18, 11, ORANGE_BOT);
            DrawLineEx((Vector2) { r.x + r.width - 24, r.y + 18 }, (Vector2) { r.x + r.width - 20, r.y + 23 }, 3, WHITE);
            DrawLineEx((Vector2) { r.x + r.width - 20, r.y + 23 }, (Vector2) { r.x + r.width - 12, r.y + 12 }, 3, WHITE);
        }
    }
    EndScissorMode();
    if (maxs > 0)
    {
        float bar = area.height * area.height / full;
        DrawRectangleRounded((Rectangle) { area.x + area.width - 4, area.y + films_scroll / maxs * (area.height - bar), 4, bar }, 1, 4, Fade(INK, 0.3f));
    }
}

/* a row of big choices; the one picked */
static int choices(float x, float y, float w, float h, const char *const *title, const char *const *sub, int n, int cur)
{
    float gap = 12, tw = (w - gap * (n - 1)) / n;
    for (int i = 0; i < n; i++)
    {
        Rectangle r = { x + i * (tw + gap), y, tw, h };
        int hot = over(r);
        if (hot) hand = 1;
        if (hot && clicked) cur = i;
        DrawRectangleRounded(r, 0.12f, 6, i == cur ? (Color) { 255, 241, 208, 255 } : WHITE_CARD);
        DrawRectangleRoundedLinesEx(r, 0.12f, 6, i == cur ? 3.0f : 1.5f, i == cur ? ORANGE_RIM : hot ? ORANGE_BOT : (Color) { 196, 196, 192, 255 });
        text(f_head, title[i], r.x + 14, r.y + 10, 26, INK);
        text_wrap(f_body, sub[i], r.x + 14, r.y + 42, r.width - 24, 14, INK_SOFT);
    }
    return cur;
}

static void step_print(void)
{
    float x = content.x, w = content.width;
    text(f_head, "Print size", x + 4, content.y, 26, INK);
    static const char *st[] = { "Small", "Medium", "Large" };
    static const char *ss[] = { "720 \xC3\x97 480, the camera's screen. The quickest.",
                                "A third of the sensor each way: 2000 \xC3\x97 1333 from a T6i.",
                                "Half the sensor each way: 3000 \xC3\x97 2000 from a T6i." };
    opt.size = choices(x, content.y + 34, w, 92, st, ss, 3, opt.size);
    text(f_head, "File type", x + 4, content.y + 142, 26, INK);
    static const char *tt[] = { "JPEG", "PNG", "TIFF" };
    static const char *ts[] = { "What the camera writes: small files, for sharing.",
                                "Lossless, every pixel as developed.",
                                "Lossless and uncompressed, for a print lab or editing." };
    opt.type = choices(x, content.y + 176, w, 92, tt, ts, 3, opt.type);
    float y = content.y + 286;
    if (opt.type == KC_JPEG)
    {
        static const char *qt[] = { "Standard", "Fine" };
        static const char *qs[] = { "Quality 92, as the camera.", "Quality 97: bigger files." };
        int q = choices(x, y, w * 0.62f, 70, qt, qs, 2, opt.quality >= 97);
        opt.quality = q ? 97 : 92;
    }
    Rectangle stamp = { x + w * 0.62f + 12, y, w * 0.38f - 12, 70 };
    int hot = over(stamp);
    if (hot) { hand = 1; if (clicked) opt.stamp = !opt.stamp; }
    DrawRectangleRounded(stamp, 0.15f, 6, opt.stamp ? (Color) { 255, 241, 208, 255 } : WHITE_CARD);
    DrawRectangleRoundedLinesEx(stamp, 0.15f, 6, opt.stamp ? 3.0f : 1.5f, opt.stamp ? ORANGE_RIM : (Color) { 196, 196, 192, 255 });
    DrawRectangleRounded((Rectangle) { stamp.x + 14, stamp.y + 22, 26, 26 }, 0.25f, 4, opt.stamp ? ORANGE_BOT : GREY_BTN);
    if (opt.stamp)
    {
        DrawLineEx((Vector2) { stamp.x + 20, stamp.y + 35 }, (Vector2) { stamp.x + 25, stamp.y + 41 }, 3, WHITE);
        DrawLineEx((Vector2) { stamp.x + 25, stamp.y + 41 }, (Vector2) { stamp.x + 35, stamp.y + 28 }, 3, WHITE);
    }
    text(f_head, "Date stamp", stamp.x + 52, stamp.y + 10, 24, INK);
    text(f_body, "'26 12 08 in the corner", stamp.x + 52, stamp.y + 40, 14, (Color) { 230, 120, 40, 255 });
}

static void step_save(void)
{
    float x = content.x, w = content.width;
    text(f_head, "Save prints to", x + 4, content.y, 26, INK);
    Rectangle box = { x, content.y + 36, w, 54 };
    DrawRectangleRounded(box, 0.15f, 6, WHITE_CARD);
    DrawRectangleRoundedLinesEx(box, 0.15f, 6, 1.5f, (Color) { 196, 196, 192, 255 });
    icon_folder(box.x + 8, box.y + 6, TEAL_DARK);
    text(f_body, fit_left(f_body, opt.out, 18, box.width - 80), box.x + 60, box.y + 16, 18, INK);
    if (button((Rectangle) { x, content.y + 102, 220, 44 }, "Choose a folder\xE2\x80\xA6", B_GREY, 1, 18))
    {
        char p[KC_PATH];
        if (kc_pick_folder("Where should your prints go?", p, sizeof(p))) snprintf(opt.out, sizeof(opt.out), "%s", p);
    }
    if (button((Rectangle) { x + 232, content.y + 102, 220, 44 }, "Pictures / M-Film", B_GREY, 1, 18))
        kc_default_out(opt.out, sizeof(opt.out));
    text_wrap(f_body, "Each roll gets a folder of its own, \"Roll 012 - Portra 400\", with the frames named as on the card.",
              x + 4, content.y + 160, w - 8, 15, INK_SOFT);

    /* the order, as a receipt */
    Rectangle rc = { x + w - 300, content.y + 196, 300, content.height - 196 };
    DrawRectangle((int) rc.x + 4, (int) rc.y + 4, (int) rc.width, (int) rc.height, (Color) { 0, 0, 0, 30 });
    DrawRectangleRec(rc, WHITE_CARD);
    for (int i = 0; i < (int) rc.width; i += 10) DrawTriangle((Vector2) { rc.x + i, rc.y + rc.height }, (Vector2) { rc.x + i + 10, rc.y + rc.height },
                                                             (Vector2) { rc.x + i + 5, rc.y + rc.height + 6 }, WHITE_CARD);
    text_c(f_head, "YOUR ORDER", rc.x + rc.width / 2, rc.y + 12, 22, INK);
    float yy = rc.y + 44;
    static const char *sizes[] = { "Small", "Medium", "Large" }, *types[] = { "JPEG", "PNG", "TIFF" };
    if (photo_mode)
    {
        char l[64];
        snprintf(l, sizeof(l), "%d photo%s from %s", nphotos_chosen(), nphotos_chosen() == 1 ? "" : "s", kc_basename(card_open));
        text(f_body, l, rc.x + 16, yy, 15, INK);
        yy += 26;
        for (int i = 0; i < kc_nfilms() && i < 512 && yy < rc.y + rc.height - 80; i++)
        {
            if (!film_chosen[i]) continue;
            struct kc_film f;
            kc_film(i, &f);
            text(f_body, f.name ? f.name : "?", rc.x + 16, yy, 15, INK);
            snprintf(l, sizeof(l), "%d", nphotos_chosen());
            text_r(f_body, l, rc.x + rc.width - 16, yy, 15, INK);
            yy += 22;
        }
    }
    for (int i = 0; !photo_mode && i < nrolls && yy < rc.y + rc.height - 80; i++)
    {
        if (!chosen[i]) continue;
        char l[64];
        snprintf(l, sizeof(l), "Roll %03d  %s", rolls[i].number, rolls[i].film);
        text(f_body, l, rc.x + 16, yy, 15, INK);
        snprintf(l, sizeof(l), "%d", rolls[i].raws);
        text_r(f_body, l, rc.x + rc.width - 16, yy, 15, INK);
        yy += 22;
    }
    DrawLine((int) rc.x + 16, (int) (rc.y + rc.height - 70), (int) (rc.x + rc.width - 16), (int) (rc.y + rc.height - 70), INK_SOFT);
    char l[96];
    snprintf(l, sizeof(l), "%s %s%s", sizes[opt.size], types[opt.type], opt.stamp ? ", dated" : "");
    text(f_body, l, rc.x + 16, rc.y + rc.height - 60, 15, INK_SOFT);
    snprintf(l, sizeof(l), "%d print%s", frames_chosen(), frames_chosen() == 1 ? "" : "s");
    text(f_head, l, rc.x + 16, rc.y + rc.height - 38, 24, INK);
    text_r(f_body, "$0.00", rc.x + rc.width - 16, rc.y + rc.height - 34, 18, INK_SOFT);

    if (job_error[0]) text_wrap(f_body, job_error, x + 4, content.y + 200, w - 320, 15, RED_TEXT);
}

static const char *doing_name(int d)
{
    /* the camera's darkroom's own words (fos_dark.c) */
    switch (d)
    {
        case 0: return "Mixing the chemistry";
        case 1: return "Exposing the paper";
        case 2: return "Developer";
        case 3: return "Fixer \xC2\xB7 wash";
        case 6: return "Enlarging";
        default: return "Drying";
    }
}

static void step_printing(void)
{
    kc_job_status(&js);
    /* the print coming up in the tray: the latent image while it develops */
    Rectangle tray = { content.x, content.y, 420, 300 };
    DrawRectangleRounded(tray, 0.04f, 6, (Color) { 70, 30, 28, 255 });
    DrawRectangleRounded((Rectangle) { tray.x + 6, tray.y + 6, tray.width - 12, tray.height - 12 }, 0.04f, 6, (Color) { 120, 28, 24, 255 });
    Rectangle paper = { tray.x + 30, tray.y + 30, 360, 240 };
    if (js.preview_ok)
    {
        static Color px[KC_PREVIEW_W * KC_PREVIEW_H];
        for (int i = 0; i < KC_PREVIEW_W * KC_PREVIEW_H; i++)
        {
            int l = js.preview[i];
            px[i] = (Color) { (unsigned char) l, (unsigned char) (l * 245 / 255), (unsigned char) (l * 232 / 255), 255 };
        }
        UpdateTexture(preview_tex, px);
        DrawTexturePro(preview_tex, (Rectangle) { 0, 0, KC_PREVIEW_W, KC_PREVIEW_H }, paper, (Vector2) { 0, 0 }, 0, WHITE);
    }
    else DrawRectangleRec(paper, (Color) { 245, 240, 230, 255 });
    DrawRectangleRec(paper, (Color) { 255, 60, 40, 28 });     /* the safelight */

    float x = tray.x + tray.width + 20, w = content.x + content.width - x;
    char l[160];
    if (photo_mode) snprintf(l, sizeof(l), "FILM");
    else snprintf(l, sizeof(l), "ROLL %03d", js.roll);
    text(f_body, l, x, content.y + 4, 15, INK_SOFT);
    text(f_head, js.film[0] ? js.film : "\xE2\x80\xA6", x, content.y + 22, 34, INK);
    const struct kc_photo *ph = photo_mode ? kc_photo(js.frame - 1) : 0;
    if (ph) snprintf(l, sizeof(l), "%s", ph->name);
    else snprintf(l, sizeof(l), "Frame %d", js.frame);
    text(f_body, l, x, content.y + 62, 20, RED_TEXT);
    text(f_body, doing_name(js.doing), x, content.y + 100, 22, INK);
    /* this frame, then all of them */
    Rectangle b1 = { x, content.y + 132, w, 14 }, b2 = { x, content.y + 196, w, 14 };
    DrawRectangleRounded(b1, 1, 6, GREY_BTN);
    DrawRectangleRounded((Rectangle) { b1.x, b1.y, b1.width * js.progress / 1000.0f, b1.height }, 1, 6, ORANGE_BOT);
    int all = js.total ? (js.done * 1000 + js.progress) / js.total : 0;
    DrawRectangleRounded(b2, 1, 6, GREY_BTN);
    DrawRectangleRounded((Rectangle) { b2.x, b2.y, b2.width * all / 1000.0f, b2.height }, 1, 6, TEAL);
    snprintf(l, sizeof(l), "%d of %d prints", js.done, js.total);
    text(f_body, l, x, content.y + 168, 17, INK);
    if (js.ms_per_frame && js.total > js.done)
    {
        int left = (js.total - js.done) * js.ms_per_frame / 1000;
        if (left < 60) snprintf(l, sizeof(l), "about %d s to go", left < 1 ? 1 : left);
        else snprintf(l, sizeof(l), "about %d min to go", (left + 30) / 60);
        text_r(f_body, l, x + w, content.y + 168, 17, INK_SOFT);
    }
    text_wrap(f_body, js.message, x, content.y + 226, w, 14, INK_SOFT);

    /* the prints so far, newest on the right */
    if (thumbs_seen != js.thumb_serial)
    {
        static Color px[KC_THUMB_W * KC_THUMB_H];
        for (int t = 0; t < js.nthumbs; t++)
        {
            for (int i = 0; i < KC_THUMB_W * KC_THUMB_H; i++)
                px[i] = (Color) { js.thumbs[t][i * 3], js.thumbs[t][i * 3 + 1], js.thumbs[t][i * 3 + 2], 255 };
            UpdateTexture(thumb_tex[t], px);
        }
        thumbs_seen = js.thumb_serial;
    }
    float ty = content.y + 316, tw = 105, thh = 70;
    int fit = (int) (content.width / (tw + 8));
    int first = js.nthumbs > fit ? js.nthumbs - fit : 0;
    for (int t = first; t < js.nthumbs; t++)
    {
        float tx = content.x + (t - first) * (tw + 8);
        DrawRectangle((int) tx + 3, (int) ty + 3, (int) tw, (int) thh, (Color) { 0, 0, 0, 40 });
        DrawRectangle((int) tx - 3, (int) ty - 3, (int) tw + 6, (int) thh + 6, WHITE_CARD);
        DrawTexturePro(thumb_tex[t], (Rectangle) { 0, 0, KC_THUMB_W, KC_THUMB_H }, (Rectangle) { tx, ty, tw, thh }, (Vector2) { 0, 0 }, 0, WHITE);
    }
    if (!js.nthumbs) text(f_body, "Your prints appear here as they're made.", content.x + 4, ty + 26, 15, INK_SOFT);
    if (js.finished) { kc_job_wait(); screen = S_DONE; }
}

static void step_done(void)
{
    Rectangle h = { content.x, content.y, content.width, 170 };
    char t[96], s[640];
    snprintf(t, sizeof(t), js.cancelled ? "Printing stopped" : "Thank you!");
    snprintf(s, sizeof(s), "%d print%s made%s%s. %s", js.made, js.made == 1 ? "" : "s",
             js.failed ? ", some couldn't be: see below" : "", js.skipped ? ", some frames had no RAW" : "",
             js.made ? "They're in the folder below, a folder to each roll." : "");
    hero(h, t, s);
    float y = h.y + h.height + 16;
    text(f_body, fit_left(f_body, opt.out, 17, content.width), content.x + 4, y, 17, INK);
    if (js.message[0] && (js.failed || js.skipped))
        text_wrap(f_body, js.message, content.x + 4, y + 26, content.width - 8, 14, RED_TEXT);
    if (button((Rectangle) { content.x, y + 70, 240, 50 }, "Show my prints", B_ORANGE, js.made > 0, 20))
        kc_open_folder(js.made && js.folder[0] && (photo_mode ? nfilms_chosen() == 1 : nchosen_rolls() == 1) ? js.folder : opt.out);
    if (button((Rectangle) { content.x + 252, y + 70, 240, 50 }, photo_mode ? "Print more photos" : "Print another roll", B_GREY, 1, 20))
    {
        if (!card_open[0]) screen = S_CARD;
        else if (photo_mode) screen = S_PHOTOS;
        else { nrolls = kc_scan(rolls, KC_MAX_ROLLS); screen = S_ROLLS; }
    }
    /* the prints, as on the last screen */
    float ty = content.y + content.height - 80, tw = 105, thh = 70;
    int fit = (int) (content.width / (tw + 8));
    int first = js.nthumbs > fit ? js.nthumbs - fit : 0;
    for (int i = first; i < js.nthumbs; i++)
    {
        float tx = content.x + (i - first) * (tw + 8);
        DrawRectangle((int) tx - 3, (int) ty - 3, (int) tw + 6, (int) thh + 6, WHITE_CARD);
        DrawTexturePro(thumb_tex[i], (Rectangle) { 0, 0, KC_THUMB_W, KC_THUMB_H }, (Rectangle) { tx, ty, tw, thh }, (Vector2) { 0, 0 }, 0, WHITE);
    }
}

/* Back and Next along the bottom */
static void draw_bottom(void)
{
    Rectangle back = { content.x, bottombar.y + 8, 150, 36 }, next = { content.x + content.width - 190, bottombar.y + 8, 190, 36 };
    if (screen == S_PRINTING)
    {
        if (button(next, js.cancelled || !js.running ? "Stopping\xE2\x80\xA6" : "Cancel", B_GREY, js.running, 18)) kc_job_cancel();
        return;
    }
    if (screen == S_DONE) return;
    int i = step_index(screen);
    if (i > 0 && button(back, "Back", B_GREY, 1, 18)) { screen = step_at(i - 1); return; }
    char l[64];
    if (screen == S_ROLLS)
    {
        if (button((Rectangle) { content.x + 162, bottombar.y + 8, 130, 36 }, "Choose all", B_GREY, nrolls > 0, 16))
            for (int k = 0; k < nrolls; k++) chosen[k] = rolls[k].raws > 0 && rolls[k].film_index >= 0;
        if (button((Rectangle) { content.x + 302, bottombar.y + 8, 100, 36 }, "Clear", B_GREY, nchosen_rolls() > 0, 16))
            memset(chosen, 0, sizeof(chosen));
        /* the same card's frames with any of the kiosk's films, not only the film each roll was */
        if (button((Rectangle) { content.x + 412, bottombar.y + 8, 150, 36 }, "Other films\xE2\x80\xA6", B_TEAL, 1, 16))
        {
            open_photos(card_open);
            return;
        }
    }
    else if (screen == S_PHOTOS)
    {
        int n = kc_nphotos();
        if (button((Rectangle) { content.x + 162, bottombar.y + 8, 130, 36 }, "Choose all", B_GREY, n > 0, 16))
            for (int k = 0; k < n; k++) ph_chosen[k] = 1;
        if (button((Rectangle) { content.x + 302, bottombar.y + 8, 100, 36 }, "Clear", B_GREY, nphotos_chosen() > 0, 16))
            memset(ph_chosen, 0, sizeof(ph_chosen));
        /* an M-Film card's rolls, as the camera develops them */
        if (kc_card_kind(card_open) == 2 && button((Rectangle) { content.x + 412, bottombar.y + 8, 150, 36 }, "M-Film rolls", B_TEAL, 1, 16))
        {
            char root[KC_PATH];
            snprintf(root, sizeof(root), "%s", card_open);
            thumbs_forget();
            photo_mode = 0;
            open_card(root);
            return;
        }
    }
    else if (screen == S_FILMS)
    {
        if (button((Rectangle) { content.x + 162, bottombar.y + 8, 100, 36 }, "Clear", B_GREY, nfilms_chosen() > 0, 16))
            memset(film_chosen, 0, sizeof(film_chosen));
    }
    if (screen == S_ROLLS || screen == S_PHOTOS || screen == S_FILMS)
    {
        snprintf(l, sizeof(l), "%d print%s", frames_chosen(), frames_chosen() == 1 ? "" : "s");
        text_r(f_body, l, next.x - 16, bottombar.y + 16, 18, INK);
    }
    if (screen == S_SAVE)
    {
        if (button(next, "Print", B_ORANGE, nchosen() > 0 && opt.out[0], 22)) start_printing();
    }
    else if (i + 1 < nsteps() && button(next, "Next", B_ORANGE, i + 1 <= reachable(), 20)) screen = step_at(i + 1);
}

/* ---------------------------------------------------------------- PNGs through raylib: compressed */

static int png_writer(const char *path, const uint8_t *rgb, int w, int h)
{
    Image im = { (void *) rgb, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8 };
    return ExportImage(im, path) ? 1 : 0;
}

int main(int argc, char **argv)
{
    /* no FLAG_WINDOW_HIGHDPI: on a Retina Mac raylib 5.5 can place the drawing or the mouse wrong with it */
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(WIN_W, WIN_H, "M-Film Print Kiosk");
    SetTargetFPS(60);
    load_fonts();
    kc_png_writer = png_writer;
    settings_load();
    Image blank = GenImageColor(KC_PREVIEW_W, KC_PREVIEW_H, WHITE);
    preview_tex = LoadTextureFromImage(blank);
    UnloadImage(blank);
    SetTextureFilter(preview_tex, TEXTURE_FILTER_BILINEAR);
    blank = GenImageColor(KC_THUMB_W, KC_THUMB_H, WHITE);
    for (int i = 0; i < KC_THUMBS; i++)
    {
        thumb_tex[i] = LoadTextureFromImage(blank);
        SetTextureFilter(thumb_tex[i], TEXTURE_FILTER_BILINEAR);
    }
    UnloadImage(blank);
    if (argc > 1) open_card(argv[1]);       /* a card's folder named on the command line */

    while (!WindowShouldClose())
    {
        mouse = GetMousePosition();
        clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        hand = 0;
        poll_cards();
        if (IsFileDropped() && screen != S_PRINTING)
        {
            FilePathList dropped = LoadDroppedFiles();
            if (dropped.count) open_card(dropped.paths[0]);
            UnloadDroppedFiles(dropped);
        }
        BeginDrawing();
        draw_cabinet();
        draw_steps();
        switch (screen)
        {
            case S_CARD: step_card(); break;
            case S_ROLLS: step_rolls(); break;
            case S_PHOTOS: step_photos(); break;
            case S_FILMS: step_films(); break;
            case S_PRINT: step_print(); break;
            case S_SAVE: step_save(); break;
            case S_PRINTING: step_printing(); break;
            case S_DONE: step_done(); break;
        }
        draw_bottom();
        EndDrawing();
        SetMouseCursor(hand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);
    }
    if (js.running) { kc_job_cancel(); kc_job_wait(); }
    settings_save();
    CloseWindow();
    return 0;
}
