/* mfilm-kiosk-cli: the kiosk without a window.
 *
 *   mfilm-kiosk-cli                              the cards plugged in
 *   mfilm-kiosk-cli CARD                         its rolls
 *   mfilm-kiosk-cli CARD OUT [options] [ROLL ...]
 *                                                develop the rolls (all of them if none is named)
 *     --size small|medium|large   the camera's three print sizes (default medium)
 *     --type jpeg|png|tiff        (default jpeg)
 *     --quality N                 JPEG quality, the camera's is 92
 *     --stamp                     the date in the corner
 */

#include "kc.h"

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
    fprintf(stderr, "usage: mfilm-kiosk-cli [CARD [OUT [--size small|medium|large] [--type jpeg|png|tiff]\n"
                    "                        [--quality N] [--stamp] [ROLL ...]]]\n");
    return 2;
}

int main(int argc, char **argv)
{
    char err[512] = "";
    if (argc < 2)
    {
        char cards[KC_MAX_CARDS][KC_PATH];
        int n = kc_find_cards(cards, KC_MAX_CARDS);
        if (!n) printf("No M-Film card found. Plug one in, or name its folder.\n");
        for (int i = 0; i < n; i++) printf("%s\n", cards[i]);
        return 0;
    }
    if (kc_open_card(argv[1], err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
    if (err[0]) fprintf(stderr, "%s\n", err);
    static struct kc_roll rolls[KC_MAX_ROLLS];
    int nrolls = kc_scan(rolls, KC_MAX_ROLLS);
    if (argc < 3)
    {
        printf("%d roll%s on %s\n", nrolls, nrolls == 1 ? "" : "s", kc_card());
        for (int i = 0; i < nrolls; i++)
            printf("  roll %03d  %-22s %2d of %2d shot, %2d RAW  loaded %s\n", rolls[i].number, rolls[i].film,
                   rolls[i].shot, rolls[i].exposures, rolls[i].raws, rolls[i].loaded);
        return 0;
    }
    struct kc_options o = { KC_MEDIUM, KC_JPEG, 92, 0, "" };
    snprintf(o.out, sizeof(o.out), "%s", argv[2]);
    int want[KC_MAX_ROLLS], nwant = 0;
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
        else if (s[0] >= '0' && s[0] <= '9' && nwant < KC_MAX_ROLLS) want[nwant++] = atoi(s);
        else return usage();
    }
    if (!nwant)
        for (int i = 0; i < nrolls; i++) want[nwant++] = rolls[i].number;
    if (kc_job_start(want, nwant, &o, err, sizeof(err))) { fprintf(stderr, "%s\n", err); return 1; }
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
           s.made, s.failed, s.skipped, s.total, s.ms_per_frame, o.out);
    return s.failed ? 1 : 0;
}
