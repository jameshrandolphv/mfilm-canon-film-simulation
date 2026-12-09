/* mfilm-kiosk-cli: the kiosk without a window.
 *
 *   mfilm-kiosk-cli                              the cards plugged in
 *   mfilm-kiosk-cli CARD                         its M-Film rolls, or its photos on any other card
 *   mfilm-kiosk-cli --films                      the films the kiosk has, for --film
 *   mfilm-kiosk-cli CARD OUT [options] [ROLL ...]
 *                                                develop M-Film rolls (all of them if none is named)
 *   mfilm-kiosk-cli CARD OUT --film NAME [--film NAME ...] [options] [PHOTO ...]
 *                                                develop photos (all of them if none is named) with
 *                                                each film, a folder a film
 *     --size small|medium|large   the camera's three print sizes (default medium)
 *     --type jpeg|png|tiff        (default jpeg)
 *     --quality N                 JPEG quality, the camera's is 92
 *     --stamp                     the date in the corner
 *     --films-dir DIR             the kiosk's films, if they aren't beside it
 */

#include "kc.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define sleep_ms(ms) Sleep(ms)
#else
#include <unistd.h>
#define sleep_ms(ms) usleep((ms) * 1000)
#endif

static int usage(void)
{
    fprintf(stderr, "usage: mfilm-kiosk-cli [CARD [OUT [--film NAME ...] [--size small|medium|large]\n"
                    "                        [--type jpeg|png|tiff] [--quality N] [--stamp] [--films-dir DIR]\n"
                    "                        [ROLL or PHOTO ...]]]\n"
                    "       mfilm-kiosk-cli --films\n");
    return 2;
}

/* "Portra 400", "portra400", "Portra400" all the same film */
static int same_name(const char *a, const char *b)
{
    while (*a || *b)
    {
        while (*a && !isalnum((unsigned char) *a)) a++;
        while (*b && !isalnum((unsigned char) *b)) b++;
        if (tolower((unsigned char) *a) != tolower((unsigned char) *b)) return 0;
        if (*a) a++;
        if (*b) b++;
    }
    return 1;
}

static int find_film(const char *name)
{
    for (int i = 0; i < kc_nfilms(); i++)
    {
        struct kc_film f;
        kc_film(i, &f);
        if ((f.key && same_name(f.key, name)) || same_name(f.name, name) || (f.shortname && same_name(f.shortname, name)))
            return i;
    }
    return -1;
}

static int run(int photos_mode, const int *list, int n, const int *films, int nfilms, const struct kc_options *o)
{
    char err[512] = "";
    int r = photos_mode ? kc_job_start_photos(list, n, films, nfilms, o, err, sizeof(err))
                        : kc_job_start(list, n, o, err, sizeof(err));
    if (r) { fprintf(stderr, "%s\n", err); return 1; }
    static struct kc_status s;
    char said[256] = "";
    for (;;)
    {
        kc_job_status(&s);
        if (strcmp(said, s.message)) { printf("%s\n", s.message); fflush(stdout); snprintf(said, sizeof(said), "%s", s.message); }
        if (s.finished) break;
        sleep_ms(100);
    }
    kc_job_wait();
    printf("%d made, %d failed, %d skipped, of %d; %d ms a frame. Prints in %s\n",
           s.made, s.failed, s.skipped, s.total, s.ms_per_frame, o->out);
    return s.failed ? 1 : 0;
}

int main(int argc, char **argv)
{
    char err[512] = "";
    if (argc < 2)
    {
        char cards[KC_MAX_CARDS][KC_PATH];
        int n = kc_find_cards(cards, KC_MAX_CARDS);
        if (!n) printf("No camera card found. Plug one in, or name its folder.\n");
        for (int i = 0; i < n; i++) printf("%s%s\n", cards[i], kc_card_kind(cards[i]) == 2 ? "  (M-Film)" : "");
        return 0;
    }
    /* --films-dir taken out first, wherever it is: it is needed for listing films, and for photos */
    const char *films_dir = 0;
    {
        int k = 1;
        for (int a = 1; a < argc; a++)
        {
            if (!strcmp(argv[a], "--films-dir") && a + 1 < argc) { films_dir = argv[++a]; continue; }
            argv[k++] = argv[a];
        }
        argc = k;
        if (argc < 2) return usage();
    }
    if (!strcmp(argv[1], "--films"))
    {
        if (kc_use_films(films_dir, err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
        for (int i = 0; i < kc_nfilms(); i++)
        {
            struct kc_film f;
            kc_film(i, &f);
            printf("%-14s %-24s ISO %-5d %s\n", f.key ? f.key : "", f.name, f.iso, f.process ? f.process : "");
        }
        return 0;
    }

    /* which kind of job: --film asks for photos, and a card with no M-Film rolls has nothing else */
    int nfilm_args = 0;
    for (int a = 2; a < argc; a++) if (!strcmp(argv[a], "--film")) nfilm_args++;
    static struct kc_roll rolls[KC_MAX_ROLLS];
    int nrolls = 0, photos_mode = nfilm_args > 0 || kc_card_kind(argv[1]) != 2;
    if (!photos_mode)
    {
        if (kc_open_card(argv[1], err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
        if (err[0]) fprintf(stderr, "%s\n", err);
        nrolls = kc_scan(rolls, KC_MAX_ROLLS);
        if (!nrolls && argc < 3) photos_mode = 1;
    }
    if (photos_mode)
    {
        err[0] = 0;
        if (kc_open_photos(argv[1], err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
        if (err[0]) fprintf(stderr, "%s\n", err);      /* why there are none, or some left out */
        char ferr[512] = "";
        if (kc_use_films(films_dir, ferr, sizeof(ferr))) { fprintf(stderr, "%s\n", ferr); return 1; }
    }
    if (argc < 3)
    {
        if (photos_mode)
        {
            printf("%d photo%s on %s\n", kc_nphotos(), kc_nphotos() == 1 ? "" : "s", kc_card());
            for (int i = 0; i < kc_nphotos(); i++)
            {
                const struct kc_photo *p = kc_photo(i);
                printf("  %-16s %-16s f/%-4s %s  (preview %d x %d)\n", p->name, p->when, p->fstop[0] ? p->fstop : "?",
                       p->model, p->prev_w, p->prev_h);
            }
            return 0;
        }
        printf("%d roll%s on %s\n", nrolls, nrolls == 1 ? "" : "s", kc_card());
        for (int i = 0; i < nrolls; i++)
            printf("  roll %03d  %-22s %2d of %2d shot, %2d RAW  loaded %s\n", rolls[i].number, rolls[i].film,
                   rolls[i].shot, rolls[i].exposures, rolls[i].raws, rolls[i].loaded);
        return 0;
    }

    struct kc_options o = { KC_MEDIUM, KC_JPEG, 92, 0, "" };
    snprintf(o.out, sizeof(o.out), "%s", argv[2]);
    static int want[KC_MAX_PHOTOS];
    int nwant = 0, films[KC_MAX_ROLLS], nfilms = 0;
    for (int a = 3; a < argc; a++)
    {
        const char *s = argv[a], *v = a + 1 < argc ? argv[a + 1] : "";
        if (!strcmp(s, "--size"))
        {
            o.size = !strcmp(v, "small") ? KC_SMALL : !strcmp(v, "large") ? KC_LARGE : !strcmp(v, "medium") ? KC_MEDIUM : -1;
            if (o.size < 0) return usage();
            a++;
        }
        else if (!strcmp(s, "--type"))
        {
            o.type = !strcmp(v, "png") ? KC_PNG : !strcmp(v, "tiff") ? KC_TIFF : !strcmp(v, "jpeg") ? KC_JPEG : -1;
            if (o.type < 0) return usage();
            a++;
        }
        else if (!strcmp(s, "--quality")) { o.quality = atoi(v); a++; }
        else if (!strcmp(s, "--stamp")) o.stamp = 1;
        else if (!strcmp(s, "--film"))
        {
            int f = find_film(v);
            if (f < 0) { fprintf(stderr, "No film called %s: mfilm-kiosk-cli --films lists them.\n", v); return 1; }
            if (nfilms < KC_MAX_ROLLS) films[nfilms++] = f;
            a++;
        }
        else if (photos_mode && nwant < KC_MAX_PHOTOS)
        {
            int found = -1;
            for (int i = 0; i < kc_nphotos(); i++) if (same_name(kc_photo(i)->name, s)) found = i;
            if (found < 0) { fprintf(stderr, "No photo called %s on the card.\n", s); return 1; }
            want[nwant++] = found;
        }
        else if (!photos_mode && s[0] >= '0' && s[0] <= '9' && nwant < KC_MAX_ROLLS) want[nwant++] = atoi(s);
        else return usage();
    }
    if (photos_mode)
    {
        if (!nfilms) { fprintf(stderr, "Which film? --film NAME (mfilm-kiosk-cli --films lists them).\n"); return 2; }
        if (!nwant) for (int i = 0; i < kc_nphotos(); i++) want[nwant++] = i;
        return run(1, want, nwant, films, nfilms, &o);
    }
    if (!nwant) for (int i = 0; i < nrolls; i++) want[nwant++] = rolls[i].number;
    return run(0, want, nwant, 0, 0, &o);
}
