/* Photos: any camera's card. The RAWs under DCIM (DNG, CR2) with what the kiosk shows of each
 * (its date, aperture and body, and a JPEG preview the file carries for the thumbnail), and the
 * films that come with the kiosk. The developing is kc_core.c's, the darkroom's own. */

#include "kc.h"
#include "../filmos/fos.h"
#include "../filmos/fos_dev.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

int kc_set_card_root(const char *root, char *err, int errsize);    /* kc_core.c */
int kc_short_path(const char *path, const char *tag, char *out, int size);

static int is_dir(const char *p) { struct stat st; return !stat(p, &st) && S_ISDIR(st.st_mode); }

int kc_card_kind(const char *root)
{
    char p[KC_PATH];
    size_t n = strlen(root);
    const char *sep = n && (root[n - 1] == '/' || root[n - 1] == '\\') ? "" : "/";
    snprintf(p, sizeof(p), "%s%sDCIM", root, sep);
    if (!is_dir(p)) return 0;
    snprintf(p, sizeof(p), "%s%sML", root, sep);
    return is_dir(p) ? 2 : 1;
}

/* ---------------------------------------------------------------- a RAW's TIFF tags (little-endian) */

struct tif { FILE *f; long size; };

static unsigned rd16(const uint8_t *p) { return p[0] | p[1] << 8; }
static unsigned rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned) p[3] << 24; }

static int at(struct tif *t, unsigned off, void *buf, int n)
{
    if ((long) off + n > t->size || fseek(t->f, (long) off, SEEK_SET)) return 0;
    return fread(buf, 1, (size_t) n, t->f) == (size_t) n;
}

/* a tag: its type, count and the value (or where it is, for more than 4 bytes) */
static int tag(struct tif *t, unsigned ifd, int id, int *type, unsigned *count, unsigned *val)
{
    uint8_t n2[2], e[12];
    if (!at(t, ifd, n2, 2)) return 0;
    for (unsigned i = 0, n = rd16(n2); i < n && i < 400; i++)
    {
        if (!at(t, ifd + 2 + 12 * i, e, 12)) return 0;
        if ((int) rd16(e) != id) continue;
        *type = (int) rd16(e + 2);
        *count = rd32(e + 4);
        *val = *type == 3 && *count <= 2 ? rd16(e + 8) : rd32(e + 8);
        return 1;
    }
    return 0;
}
static unsigned num(struct tif *t, unsigned ifd, int id, unsigned def)
{
    int ty; unsigned c, v;
    return tag(t, ifd, id, &ty, &c, &v) ? v : def;
}
static void text(struct tif *t, unsigned ifd, int id, char *out, int size)
{
    int ty; unsigned c, v;
    out[0] = 0;
    if (!tag(t, ifd, id, &ty, &c, &v) || ty != 2 || !c) return;
    int n = (int) c < size ? (int) c : size - 1;
    if (c <= 4)
    {
        uint8_t e[4] = { (uint8_t) v, (uint8_t) (v >> 8), (uint8_t) (v >> 16), (uint8_t) (v >> 24) };
        memcpy(out, e, (size_t) (n < 4 ? n : 4));
    }
    else if (!at(t, v, out, n)) n = 0;
    out[n] = 0;
    while (n && (out[n - 1] == ' ' || out[n - 1] == 0)) out[--n] = 0;
}

/* a JPEG preview in an IFD: its offset, length and size, if it is one */
static int jpeg_in(struct tif *t, unsigned ifd, unsigned *off, unsigned *len, int *w, int *h)
{
    unsigned o = num(t, ifd, 273, 0), l = num(t, ifd, 279, 0);
    int comp = (int) num(t, ifd, 259, 0);
    if (!o || !l) { o = num(t, ifd, 513, 0); l = num(t, ifd, 514, 0); comp = 6; }   /* a thumbnail's own tags */
    if (!o || !l || (comp != 6 && comp != 7) || (long) o + l > t->size) return 0;
    uint8_t m[2];
    if (!at(t, o, m, 2) || m[0] != 0xFF || m[1] != 0xD8) return 0;
    if (comp == 7 && num(t, ifd, 262, 0) == 32803) return 0;     /* the RAW itself, lossless JPEG */
    *off = o; *len = l;
    *w = (int) num(t, ifd, 256, 0); *h = (int) num(t, ifd, 257, 0);
    return 1;
}

/* the preview kept for the thumbnail: the smallest at least 320 wide, else the biggest */
static void consider(struct kc_photo *p, unsigned off, unsigned len, int w, int h)
{
    int good = w >= 320 || !w, had = p->prev_w >= 320;
    if (!p->prev_off || (good && (!had || w < p->prev_w)) || (!good && !had && w > p->prev_w))
    {
        p->prev_off = off; p->prev_len = len; p->prev_w = w; p->prev_h = h;
    }
}

static int read_photo(const char *path, struct kc_photo *p)
{
    struct tif t = { fopen(path, "rb"), 0 };
    if (!t.f) return 0;
    fseek(t.f, 0, SEEK_END);
    t.size = ftell(t.f);
    uint8_t h[8];
    int ok = at(&t, 0, h, 8) && h[0] == 'I' && h[1] == 'I' && rd16(h + 2) == 42;
    if (ok)
    {
        unsigned ifd0 = rd32(h + 4);
        p->orient = (int) num(&t, ifd0, 274, 1);
        if (p->orient < 1 || p->orient > 8) p->orient = 1;
        text(&t, ifd0, 272, p->model, sizeof(p->model));
        unsigned exif = num(&t, ifd0, 34665, 0);
        char dt[24] = "";
        if (exif) text(&t, exif, 36867, dt, sizeof(dt));
        if (!dt[0]) text(&t, ifd0, 306, dt, sizeof(dt));
        /* "2026:09:29 06:13:15" -> "2026-09-29 06:13" */
        if (strlen(dt) >= 16)
        {
            memcpy(p->when, dt, 16);
            p->when[4] = p->when[7] = '-';
            p->when[16] = 0;
        }
        int ty; unsigned c, v;
        /* the f-number; where the lens doesn't say it (a Leica M's), the camera's own estimate,
         * ApertureValue, which is APEX: f = sqrt(2) ^ Av */
        double fs = 0;
        uint8_t r[8];
        if (exif && tag(&t, exif, 33437, &ty, &c, &v) && ty == 5 && at(&t, v, r, 8) && rd32(r + 4))
            fs = (double) rd32(r) / rd32(r + 4);
        else if (exif && tag(&t, exif, 37378, &ty, &c, &v) && ty == 5 && at(&t, v, r, 8) && rd32(r + 4))
            fs = pow(2.0, (double) rd32(r) / rd32(r + 4) / 2);
        if (fs >= 10) snprintf(p->fstop, sizeof(p->fstop), "%.0f", fs);
        else if (fs > 0.5) snprintf(p->fstop, sizeof(p->fstop), "%.1f", fs);
        /* previews: IFD0 and the IFDs after it (a CR2's), IFD0's SubIFDs (a DNG's) */
        unsigned off, len;
        int w, hh;
        unsigned ifd = ifd0;
        for (int k = 0; k < 4 && ifd && (long) ifd < t.size; k++)
        {
            if (jpeg_in(&t, ifd, &off, &len, &w, &hh)) consider(p, off, len, w, hh);
            uint8_t n2[2], nx[4];
            if (!at(&t, ifd, n2, 2) || !at(&t, ifd + 2 + 12 * rd16(n2), nx, 4)) break;
            ifd = rd32(nx);
        }
        if (tag(&t, ifd0, 330, &ty, &c, &v))
            for (unsigned i = 0; i < c && i < 8; i++)
            {
                uint8_t s[4];
                unsigned sub = c == 1 ? v : (at(&t, v + 4 * i, s, 4) ? rd32(s) : 0);
                if (sub && jpeg_in(&t, sub, &off, &len, &w, &hh)) consider(p, off, len, w, hh);
            }
    }
    fclose(t.f);
    return ok;
}

/* ---------------------------------------------------------------- the card's photos */

static struct kc_photo *photos = 0;
static int nphotos = 0;

int kc_nphotos(void) { return nphotos; }
const struct kc_photo *kc_photo(int i) { return i >= 0 && i < nphotos ? &photos[i] : 0; }

static int is_raw(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (!dot || name[0] == '.') return 0;
    char e[8];
    int i = 0;
    for (; dot[i + 1] && i < 7; i++) e[i] = (char) (dot[i + 1] >= 'a' && dot[i + 1] <= 'z' ? dot[i + 1] - 32 : dot[i + 1]);
    e[i] = 0;
    return !strcmp(e, "DNG") || !strcmp(e, "CR2");
}

/* what a look through the folders found, for saying why there were no photos */
static int dirs_refused, raws_bad, files_seen;

static void scan_dir(const char *dir, int depth)
{
#ifdef _WIN32
    char pattern[KC_PATH];
    snprintf(pattern, sizeof(pattern), "%s/*", dir);
    WIN32_FIND_DATAA e;
    HANDLE hf = FindFirstFileA(pattern, &e);
    if (hf == INVALID_HANDLE_VALUE) { dirs_refused++; return; }
    do
    {
        const char *name = e.cFileName;
        int sub = (e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
    DIR *dd = opendir(dir);
    if (!dd) { dirs_refused++; return; }
    struct dirent *e;
    /* macOS's privacy protection can let a folder be opened and refuse its listing: readdir then
     * ends at once with errno set (EPERM), where an empty folder ends with errno 0 */
    for (;;)
    {
        errno = 0;
        e = readdir(dd);
        if (!e)
        {
            if (errno) dirs_refused++;
            break;
        }
        const char *name = e->d_name;
        char full[KC_PATH];
        snprintf(full, sizeof(full), "%s/%s", dir, name);
        int sub = name[0] != '.' && is_dir(full);
#endif
        /* dot files (a Mac's ._ files among them), and nothing but the photos */
        if (name[0] == '.' || nphotos >= KC_MAX_PHOTOS) continue;
        char path[KC_PATH];
        snprintf(path, sizeof(path), "%s/%s", dir, name);
        if (sub)
        {
            if (depth > 0) scan_dir(path, depth - 1);
            continue;
        }
        files_seen++;
        if (!is_raw(name)) continue;
        struct kc_photo *p = &photos[nphotos];
        memset(p, 0, sizeof(*p));
        snprintf(p->path, sizeof(p->path), "%s", path);
        snprintf(p->name, sizeof(p->name), "%s", name);
        if (read_photo(p->path, p)) nphotos++;
        else raws_bad++;
#ifdef _WIN32
    } while (FindNextFileA(hf, &e));
    FindClose(hf);
#else
    }
    closedir(dd);
#endif
}

int kc_photos_refused(void) { return dirs_refused > 0; }

static int by_time(const void *a, const void *b)
{
    const struct kc_photo *x = a, *y = b;
    int c = strcmp(x->when, y->when);
    return c ? c : strcmp(x->name, y->name);
}

/* Any folder: a card (its DCIM is looked through), DCIM itself, one of a camera's folders in it
 * (100LEICA), or any folder of RAWs on the computer, a few folders deep. A note in err when there
 * are none, saying why if it can. */
int kc_open_photos(const char *root, char *err, int errsize)
{
    err[0] = 0;
    if (!is_dir(root)) { snprintf(err, errsize, "%s isn't a folder.", root); return -1; }
    /* the folder as it was chosen, not through a short name of ours: macOS lets the kiosk into what
     * was chosen, and a link elsewhere might not be let in. A photo's path too long for the darkroom
     * is shortened when it is developed (kc_core.c, develop_one). */
    extern char kc_card_root[KC_PATH];
    snprintf(kc_card_root, sizeof(kc_card_root), "%s", root);
    for (char *c = kc_card_root; *c; c++) if (*c == '\\') *c = '/';
    size_t rn = strlen(kc_card_root);
    while (rn > 1 && kc_card_root[rn - 1] == '/') kc_card_root[--rn] = 0;
    if (rn + 2 < sizeof(kc_card_root)) { kc_card_root[rn] = '/'; kc_card_root[rn + 1] = 0; }
    if (!photos) photos = malloc(sizeof(struct kc_photo) * KC_MAX_PHOTOS);
    if (!photos) { snprintf(err, errsize, "Out of memory."); return -1; }
    nphotos = dirs_refused = raws_bad = files_seen = 0;
    char start[KC_PATH];
    snprintf(start, sizeof(start), "%s", kc_card());
    size_t n = strlen(start);
    if (n > 1 && start[n - 1] == '/') start[--n] = 0;
    if (kc_card_kind(root))
    {
        snprintf(start + n, sizeof(start) - n, "/DCIM");
        scan_dir(start, 2);
    }
    else scan_dir(start, 3);
    qsort(photos, (size_t) nphotos, sizeof(*photos), by_time);
    if (!nphotos)
    {
        if (dirs_refused)
#ifdef __APPLE__
            snprintf(err, errsize, "macOS didn't let the kiosk look in this folder. Give it access: choose the "
                     "card (or folder) in the window that opens with the button below.");
#else
            snprintf(err, errsize, "The kiosk couldn't look in this folder (it may not be allowed to read it).");
#endif
        else if (raws_bad)
            snprintf(err, errsize, "%d RAW file%s here couldn't be read.", raws_bad, raws_bad == 1 ? "" : "s");
        else if (files_seen)
            snprintf(err, errsize, "No RAWs here (DNG or CR2), among %d file%s: the kiosk prints from RAWs.",
                     files_seen, files_seen == 1 ? "" : "s");
        else
            snprintf(err, errsize, "This folder is empty.");
    }
    else if (raws_bad)
        snprintf(err, errsize, "%d RAW file%s couldn't be read and %s left out.", raws_bad, raws_bad == 1 ? "" : "s",
                 raws_bad == 1 ? "is" : "are");
    return 0;
}

/* ---------------------------------------------------------------- the films that come with the kiosk */

static void exe_dir(char *out, int size)
{
    char p[KC_PATH] = "";
#if defined(_WIN32)
    GetModuleFileNameA(NULL, p, sizeof(p));
#elif defined(__APPLE__)
    uint32_t n = sizeof(p);
    if (_NSGetExecutablePath(p, &n)) p[0] = 0;
#else
    ssize_t n = readlink("/proc/self/exe", p, sizeof(p) - 1);
    p[n > 0 ? n : 0] = 0;
#endif
    char *s = strrchr(p, '/'), *b = strrchr(p, '\\');
    if (b > s) s = b;
    if (s) *s = 0;
    snprintf(out, size, "%s", p);
}

static int films_ready = 0;

int kc_use_films(const char *dir, char *err, int errsize)
{
    char where[KC_PATH];
    if (dir) snprintf(where, sizeof(where), "%s", dir);
    else
    {
        char e[KC_PATH];
        exe_dir(e, sizeof(e));
        const char *env = getenv("KC_FILMS");
        if (env) snprintf(where, sizeof(where), "%s", env);
        else
        {
            snprintf(where, sizeof(where), "%s/../Resources/films", e);  /* the Mac app's */
            if (!is_dir(where)) snprintf(where, sizeof(where), "%s/films", e);
        }
    }
    char bin[KC_PATH + 32];
    snprintf(bin, sizeof(bin), "%s/" FOS_FILM_FILE, where);
    FILE *f = fopen(bin, "rb");
    if (!f) { snprintf(err, errsize, "The kiosk's films aren't beside it (%s).", where); return -1; }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    static uint8_t *blob = 0;       /* kept: the films point into it */
    uint8_t *b = n > 0 ? malloc((size_t) n) : 0;
    int ok = b && fread(b, 1, (size_t) n, f) == (size_t) n && fos_films_load(b, (int) n);
    fclose(f);
    if (!ok) { free(b); snprintf(err, errsize, "The kiosk's film list can't be read."); return -1; }
    blob = b;
    /* the darkroom keeps its tables' folder in 128 characters: a long one through a short name */
    char shortp[KC_PATH];
    if (kc_short_path(where, "f", shortp, sizeof(shortp)) || strlen(shortp) > 100)
    {
        snprintf(err, errsize, "The kiosk's folder has too long a path: move it somewhere shorter.");
        return -1;
    }
    fos_dev_release();
    fos_dev_cache(shortp);
    films_ready = 1;
    return 0;
}

int kc_nfilms(void) { return fos_nfilms; }

void kc_film(int i, struct kc_film *f)
{
    memset(f, 0, sizeof(*f));
    if (i < 0 || i >= fos_nfilms) return;
    const struct fos_film *s = &fos_films[i];
    f->key = s->key; f->name = s->name; f->brand = s->brand; f->process = s->process; f->desc = s->desc;
    f->shortname = s->shortname ? s->shortname : s->name;
    f->iso = s->box_iso;
    f->grain = s->grain; f->punch = s->punch; f->colour = s->colour; f->warmth = s->warmth;
}
