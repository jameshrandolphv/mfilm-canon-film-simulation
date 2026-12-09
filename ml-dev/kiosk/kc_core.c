/* The card, its rolls, and the job that develops them.
 *
 * The darkroom (fos_dev.c) is the camera's, unchanged: a frame is started, stepped until its
 * print is written, and freed, exactly as the film OS does it on the camera, only on a thread of
 * the kiosk's own. Its paths are short fixed buffers (a frame's RAW 64 characters, from the card's
 * root; its JPEG 160), sized for a camera's card: a card in a long folder is reached here through a
 * short name, and each print is written to a short path in a folder of the kiosk's own, then moved
 * to the folder chosen. */

#include "kc.h"
#include "../filmos/fos.h"
#include "../filmos/fos_dev.h"

#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

extern char kc_card_root[KC_PATH];      /* kc_port.c */
void kc_out_set(int type, int quality);

const char *kc_card(void) { return kc_card_root; }

static int is_dir(const char *path)
{
    struct stat st;
    return !stat(path, &st) && S_ISDIR(st.st_mode);
}

static void join(char *out, int size, const char *a, const char *b)
{
    size_t n = strlen(a);
    snprintf(out, size, "%s%s%s", a, n && (a[n - 1] == '/' || a[n - 1] == '\\') ? "" : "/", b);
}

int kc_is_card(const char *root)
{
    char p[KC_PATH];
    join(p, sizeof(p), root, "DCIM");
    if (!is_dir(p)) return 0;
    join(p, sizeof(p), root, "ML");
    return is_dir(p);
}

/* a folder of the kiosk's own for short paths: the prints on their way, the card's short name */
static char work_dir[KC_PATH] = "";
static const char *work(void)
{
    if (work_dir[0]) return work_dir;
#ifdef _WIN32
    char tmp[MAX_PATH];
    DWORD n = GetTempPathA(sizeof(tmp), tmp);
    if (!n || n > 120) snprintf(tmp, sizeof(tmp), "C:\\");
    char sh[MAX_PATH];
    if (GetShortPathNameA(tmp, sh, sizeof(sh))) snprintf(tmp, sizeof(tmp), "%s", sh);
    snprintf(work_dir, sizeof(work_dir), "%smfk%d", tmp, (int) getpid());
    for (char *c = work_dir; *c; c++) if (*c == '\\') *c = '/';
#else
    snprintf(work_dir, sizeof(work_dir), "/tmp/mfk%d", (int) getpid());
#endif
    kc_mkdirs(work_dir);
    return work_dir;
}

/* ---------------------------------------------------------------- the card */

static uint8_t *films_blob = 0;

static int load_films(const char *root)
{
    /* the zip has ML/data (build_fork.sh), the camera writes either: a card is FAT and doesn't mind,
     * a copy of one on a computer may */
    static const char *names[] = { "ML/DATA/" FOS_FILM_FILE, "ML/data/" FOS_FILM_FILE };
    for (int i = 0; i < 2; i++)
    {
        char p[KC_PATH];
        join(p, sizeof(p), root, names[i]);
        FILE *f = fopen(p, "rb");
        if (!f) continue;
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        fseek(f, 0, SEEK_SET);
        uint8_t *blob = n > 0 ? malloc((size_t) n) : 0;     /* kept: the films point into it */
        int ok = blob && fread(blob, 1, (size_t) n, f) == (size_t) n && fos_films_load(blob, (int) n);
        fclose(f);
        if (ok) { films_blob = blob; return 1; }
        free(blob);
    }
    return 0;
}

/* a path the darkroom's short buffers take: through a short name of the kiosk's own (tag: one
 * letter, one name a thing) where it is long. 0 on success. */
int kc_short_path(const char *path, const char *tag, char *out, int size)
{
    char r[KC_PATH];
    snprintf(r, sizeof(r), "%s", path);
    for (char *c = r; *c; c++) if (*c == '\\') *c = '/';
    size_t n = strlen(r);
    while (n > 1 && r[n - 1] == '/') r[--n] = 0;
    if (n > 28)
    {
#ifdef _WIN32
        (void) tag;
        char sh[KC_PATH];
        if (GetShortPathNameA(r, sh, sizeof(sh)) && strlen(sh) < n)
        {
            snprintf(r, sizeof(r), "%s", sh);
            for (char *c = r; *c; c++) if (*c == '\\') *c = '/';
        }
#else
        char link[KC_PATH];
        snprintf(link, sizeof(link), "%s/%s", work(), tag);
        remove(link);
        if (!symlink(r, link)) snprintf(r, sizeof(r), "%s", link);
#endif
    }
    snprintf(out, size, "%s", r);
    return 0;
}

/* the card's root as the darkroom reaches it: a frame's path is kept in 64 characters from it
 * (fos_lab.h), so a card in a long folder (a copy of one on the computer) through a short name */
int kc_set_card_root(const char *root, char *err, int errsize)
{
    char r[KC_PATH];
    kc_short_path(root, "c", r, sizeof(r));
    size_t n = strlen(r);
    if (n > 28)
    {
        snprintf(err, errsize, "The card's folder name is too long (%d characters; 28 at most). "
                 "Copy the card to a folder with a shorter path.", (int) n);
        return -1;
    }
    snprintf(kc_card_root, sizeof(kc_card_root), "%s/", r);
    return 0;
}

int kc_open_card(const char *root, char *err, int errsize)
{
    if (!kc_is_card(root))
    {
        snprintf(err, errsize, "%s isn't an M-Film card: it needs DCIM and ML folders.", root);
        return -1;
    }
    if (kc_set_card_root(root, err, errsize)) return -1;
    /* its films beyond the built-in ones, and the films' colour tables: what the camera has */
    if (!load_films(kc_card_root))
    {
        snprintf(err, errsize, "No film list on the card (ML/DATA/" FOS_FILM_FILE "): only the "
                 "built-in films can be developed. Copy M-Film's files onto the card again.");
        /* not fatal: the built-in films still develop */
    }
    char tables[KC_PATH];
    fos_lab_cache_dir(tables, sizeof(tables));
    if (!is_dir(tables))
    {
        snprintf(err, errsize, "No film tables on the card (ML/DARKROOM): copy M-Film's files onto the card again.");
        kc_card_root[0] = 0;
        return -1;
    }
    fos_dev_release();
    fos_dev_cache(tables);
    return 0;
}

int kc_scan(struct kc_roll *rolls, int max)
{
    static struct fos_lab_roll lab[KC_MAX_ROLLS];
    static struct fos_lab_frame frames[FOS_MAX_FRAMES];
    if (!kc_card_root[0]) return 0;
    int n = fos_lab_scan(lab, max < KC_MAX_ROLLS ? max : KC_MAX_ROLLS);
    for (int i = 0; i < n; i++)
    {
        struct kc_roll *r = &rolls[i];
        memset(r, 0, sizeof(*r));
        r->number = lab[i].number;
        r->film_index = lab[i].gone[0] ? -1 : lab[i].film;
        snprintf(r->film, sizeof(r->film), "%s", lab[i].gone[0] ? lab[i].gone
                 : fos_films[fos_clamp(lab[i].film, 0, fos_nfilms - 1)].name);
        r->shot = lab[i].shot;
        r->exposures = lab[i].exposures;
        memcpy(r->loaded, lab[i].loaded, sizeof(r->loaded));
        memcpy(r->last, lab[i].last, sizeof(r->last));
        int nf = fos_lab_frames(r->number, frames, FOS_MAX_FRAMES);
        for (int k = 0; k < nf; k++)
            if (!frames[k].missing && frames[k].cr2[0]) r->raws++;
    }
    return n;
}

/* ---------------------------------------------------------------- the job */

static pthread_t job_thread;
static int job_started = 0;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct kc_status st;             /* under lock */
static volatile int cancel_asked = 0;
static struct kc_options opts;
static int job_rolls[KC_MAX_ROLLS], job_nrolls = 0;

void kc_log_line(const char *msg)
{
    /* the darkroom says why a frame couldn't be developed this way, among other things */
    if (!msg || strncmp(msg, "dev:", 4)) return;
    pthread_mutex_lock(&lock);
    snprintf(st.message, sizeof(st.message), "%s", msg);
    pthread_mutex_unlock(&lock);
}

static void say(const char *fmt, const char *a)
{
    pthread_mutex_lock(&lock);
    snprintf(st.message, sizeof(st.message), fmt, a);
    pthread_mutex_unlock(&lock);
}

/* a name a file system takes: the film's own, without what Windows or a Mac refuses */
static void safe_name(char *out, int size, const char *s)
{
    int o = 0;
    for (; *s && o < size - 1; s++)
        out[o++] = strchr("/\\:*?\"<>|", *s) ? '-' : *s;
    out[o] = 0;
}

static const char *ext_of(int type) { return type == KC_PNG ? ".png" : type == KC_TIFF ? ".tif" : ".jpg"; }

static int move_file(const char *from, const char *to)
{
    remove(to);                     /* Windows' rename won't replace a file */
    if (!rename(from, to)) return 1;
    /* another disk: copy, then remove */
    FILE *a = fopen(from, "rb"), *b = a ? fopen(to, "wb") : 0;
    int ok = a && b;
    char buf[1 << 16];
    size_t n;
    while (ok && (n = fread(buf, 1, sizeof(buf), a)) > 0) ok = fwrite(buf, 1, n, b) == n;
    if (a) fclose(a);
    if (b && fclose(b)) ok = 0;
    if (ok) remove(from);
    return ok;
}

static int count_frames(void)
{
    static struct fos_lab_frame frames[FOS_MAX_FRAMES];
    int total = 0;
    for (int i = 0; i < job_nrolls; i++)
    {
        int nf = fos_lab_frames(job_rolls[i], frames, FOS_MAX_FRAMES);
        total += nf;
    }
    return total;
}

static int t_frames = 0, n_timed = 0;

/* one frame, as the camera's darkroom develops it: raw (the darkroom's own path to it) with the
 * film, into folder as base + the type's extension. 1 made, 0 not, -1 cancelled. */
static int develop_one(const char *raw, int film, int no, const char *when, const char *fstop,
                       const char *folder, const char *label)
{
    static uint8_t preview[KC_PREVIEW_W * KC_PREVIEW_H];
    pthread_mutex_lock(&lock);
    st.frame = no;
    st.progress = 0;
    st.preview_ok = 0;
    st.doing = FOS_DEV_MIXING;
    pthread_mutex_unlock(&lock);
    /* the print the darkroom always writes (the camera's screen print) and the picture: both on
     * short paths of ours, the picture moved into the folder when it's done */
    char tmp_print[KC_PATH], tmp_out[KC_PATH], name[80], out[KC_PATH];
    snprintf(tmp_print, sizeof(tmp_print), "%s/P.BMP", work());
    snprintf(tmp_out, sizeof(tmp_out), "%s/O%s", work(), ext_of(opts.type));
    snprintf(name, sizeof(name), "%s", kc_basename(raw));
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    size_t used = strlen(name);
    snprintf(name + used, sizeof(name) - used, "%s", ext_of(opts.type));
    join(out, sizeof(out), folder, name);

    /* the darkroom keeps a RAW's path in 128 characters: a longer one (a photo deep in a folder on
     * the computer) through a short name of ours for its folder */
    char shortraw[KC_PATH];
    if (strlen(raw) >= 120)
    {
        char dir[KC_PATH], sdir[KC_PATH];
        snprintf(dir, sizeof(dir), "%s", raw);
        char *slash = strrchr(dir, '/');
        if (slash) *slash = 0;
        kc_short_path(dir, "p", sdir, sizeof(sdir));
        snprintf(shortraw, sizeof(shortraw), "%s/%s", sdir, kc_basename(raw));
        raw = shortraw;
    }
    int t0 = fos_port_ms();
    struct fos_dev *d = fos_dev_start(raw, tmp_print, film, no, when, fstop);
    if (!d)
    {
        pthread_mutex_lock(&lock);
        st.failed++; st.done++;
        snprintf(st.message, sizeof(st.message), "%s: not enough memory to develop it.", label);
        pthread_mutex_unlock(&lock);
        return 0;
    }
    fos_dev_jpeg(d, tmp_out);
    if (opts.size > KC_SMALL) fos_dev_big(d, opts.size == KC_LARGE ? FOS_SIZE_L : FOS_SIZE_M, NULL);
    fos_dev_stamp(d, opts.stamp);
    int p = 0;
    while (!cancel_asked && (p = fos_dev_step(d, 50)) >= 0 && p < 1000)
    {
        int ok = fos_dev_preview(d, preview, KC_PREVIEW_W, KC_PREVIEW_H);
        pthread_mutex_lock(&lock);
        st.progress = p;
        st.doing = fos_dev_doing(d);
        if (ok) memcpy(st.preview, preview, sizeof(preview));
        st.preview_ok = ok;
        pthread_mutex_unlock(&lock);
    }
    if (cancel_asked) { fos_dev_free(d); remove(tmp_out); remove(tmp_print); return -1; }
    pthread_mutex_lock(&lock);
    st.done++;
    if (p >= 1000)
    {
        const uint8_t *th = fos_dev_thumb(d);
        if (st.nthumbs == KC_THUMBS)
        {
            memmove(st.thumbs[0], st.thumbs[1], sizeof(st.thumbs[0]) * (KC_THUMBS - 1));
            st.nthumbs--;
        }
        if (th) memcpy(st.thumbs[st.nthumbs++], th, sizeof(st.thumbs[0]));
        st.thumb_serial++;
    }
    pthread_mutex_unlock(&lock);
    int made = 0;
    if (p >= 1000 && move_file(tmp_out, out))
    {
        int w = 0, h = 0;
        fos_dev_made(d, &w, &h);
        t_frames += fos_port_ms() - t0;
        n_timed++;
        pthread_mutex_lock(&lock);
        st.made++;
        if (w && h) snprintf(st.message, sizeof(st.message), "%s: %s, %d x %d", label, name, w, h);
        else snprintf(st.message, sizeof(st.message), "%s: %s", label, name);
        st.ms_per_frame = t_frames / n_timed;
        pthread_mutex_unlock(&lock);
        made = 1;
    }
    else
    {
        pthread_mutex_lock(&lock);
        st.failed++;
        snprintf(st.message, sizeof(st.message), "%s: %s", label,
                 p < 0 ? fos_dev_error(d) : "the print couldn't be written to the folder.");
        pthread_mutex_unlock(&lock);
    }
    fos_dev_free(d);
    remove(tmp_print);
    return made;
}

static void job_end(void)
{
    fos_dev_release();
    pthread_mutex_lock(&lock);
    st.running = 0;
    st.finished = 1;
    st.cancelled = cancel_asked;
    pthread_mutex_unlock(&lock);
}

static void *job_main(void *unused)
{
    (void) unused;
    static struct fos_lab_roll lab[KC_MAX_ROLLS];
    static struct fos_lab_frame frames[FOS_MAX_FRAMES];
    int nlab = fos_lab_scan(lab, KC_MAX_ROLLS);
    kc_out_set(opts.type, opts.quality);
    t_frames = n_timed = 0;

    for (int r = 0; r < job_nrolls && !cancel_asked; r++)
    {
        const struct fos_lab_roll *roll = 0;
        for (int i = 0; i < nlab; i++) if (lab[i].number == job_rolls[r]) roll = &lab[i];
        int nf = fos_lab_frames(job_rolls[r], frames, FOS_MAX_FRAMES);
        if (!roll || roll->gone[0])
        {
            say("Roll %s: its film isn't on this card's shelf any more, so it can't be developed here.",
                roll ? roll->gone : "?");
            pthread_mutex_lock(&lock);
            st.skipped += nf; st.done += nf;
            pthread_mutex_unlock(&lock);
            continue;
        }
        const char *film = fos_films[roll->film].name;
        char fname[40], folder[KC_PATH], sub[80];
        safe_name(fname, sizeof(fname), film);
        snprintf(sub, sizeof(sub), "Roll %03d - %s", roll->number, fname);
        join(folder, sizeof(folder), opts.out, sub);
        if (kc_mkdirs(folder))
        {
            say("Can't make the folder %s.", folder);
            break;
        }
        pthread_mutex_lock(&lock);
        snprintf(st.folder, sizeof(st.folder), "%s", folder);
        snprintf(st.film, sizeof(st.film), "%s", film);
        st.roll = roll->number;
        pthread_mutex_unlock(&lock);

        for (int k = 0; k < nf && !cancel_asked; k++)
        {
            const struct fos_lab_frame *fr = &frames[k];
            char label[32];
            snprintf(label, sizeof(label), "Frame %d", fr->no);
            if (fr->missing || !fr->cr2[0])
            {
                pthread_mutex_lock(&lock);
                st.frame = fr->no;
                st.skipped++; st.done++;
                snprintf(st.message, sizeof(st.message), "%s: %s", label,
                         fr->jpeg ? "shot as a JPEG, so there's no RAW to develop." : "its RAW isn't on the card.");
                pthread_mutex_unlock(&lock);
                continue;
            }
            if (develop_one(fr->cr2, roll->film, fr->no, fr->when, fr->fstop, folder, label) < 0) break;
        }
    }
    job_end();
    return 0;
}

/* ---------------------------------------------------------------- photos, with films of the kiosk's */

static int *job_photos = 0, job_nphotos = 0, job_films[KC_MAX_ROLLS], job_nfilms = 0;

static void *job_photos_main(void *unused)
{
    (void) unused;
    kc_out_set(opts.type, opts.quality);
    t_frames = n_timed = 0;
    for (int f = 0; f < job_nfilms && !cancel_asked; f++)
    {
        int film = job_films[f];
        const char *name = fos_films[film].name;
        char fname[40], folder[KC_PATH];
        safe_name(fname, sizeof(fname), name);
        join(folder, sizeof(folder), opts.out, fname);
        if (kc_mkdirs(folder))
        {
            say("Can't make the folder %s.", folder);
            break;
        }
        pthread_mutex_lock(&lock);
        snprintf(st.folder, sizeof(st.folder), "%s", folder);
        snprintf(st.film, sizeof(st.film), "%s", name);
        st.roll = 0;
        pthread_mutex_unlock(&lock);
        for (int k = 0; k < job_nphotos && !cancel_asked; k++)
        {
            const struct kc_photo *ph = kc_photo(job_photos[k]);
            if (!ph) continue;
            /* the frame number seeds the grain: each photo its own, the same one a film */
            if (develop_one(ph->path, film, job_photos[k] + 1, ph->when, ph->fstop, folder, ph->name) < 0) break;
        }
    }
    job_end();
    return 0;
}

int kc_job_start(const int *rolls, int nrolls, const struct kc_options *o, char *err, int errsize)
{
    if (st.running) { snprintf(err, errsize, "Already developing."); return -1; }
    if (!kc_card_root[0]) { snprintf(err, errsize, "No card."); return -1; }
    if (nrolls <= 0) { snprintf(err, errsize, "No roll chosen."); return -1; }
    if (kc_mkdirs(o->out)) { snprintf(err, errsize, "Can't make or write to %s.", o->out); return -1; }
    kc_job_wait();
    opts = *o;
    job_nrolls = nrolls < KC_MAX_ROLLS ? nrolls : KC_MAX_ROLLS;
    memcpy(job_rolls, rolls, sizeof(int) * job_nrolls);
    cancel_asked = 0;
    pthread_mutex_lock(&lock);
    memset(&st, 0, sizeof(st));
    st.running = 1;
    st.total = count_frames();
    pthread_mutex_unlock(&lock);
    if (pthread_create(&job_thread, 0, job_main, 0))
    {
        st.running = 0;
        snprintf(err, errsize, "Couldn't start developing.");
        return -1;
    }
    job_started = 1;
    return 0;
}

int kc_job_start_photos(const int *photos, int nphotos, const int *films, int nfilms,
                        const struct kc_options *o, char *err, int errsize)
{
    if (st.running) { snprintf(err, errsize, "Already developing."); return -1; }
    if (nphotos <= 0) { snprintf(err, errsize, "No photo chosen."); return -1; }
    if (nfilms <= 0) { snprintf(err, errsize, "No film chosen."); return -1; }
    if (kc_mkdirs(o->out)) { snprintf(err, errsize, "Can't make or write to %s.", o->out); return -1; }
    kc_job_wait();
    opts = *o;
    free(job_photos);
    job_photos = malloc(sizeof(int) * (size_t) nphotos);
    if (!job_photos) { snprintf(err, errsize, "Out of memory."); return -1; }
    memcpy(job_photos, photos, sizeof(int) * (size_t) nphotos);
    job_nphotos = nphotos;
    job_nfilms = nfilms < KC_MAX_ROLLS ? nfilms : KC_MAX_ROLLS;
    memcpy(job_films, films, sizeof(int) * (size_t) job_nfilms);
    cancel_asked = 0;
    pthread_mutex_lock(&lock);
    memset(&st, 0, sizeof(st));
    st.running = 1;
    st.total = job_nphotos * job_nfilms;
    pthread_mutex_unlock(&lock);
    if (pthread_create(&job_thread, 0, job_photos_main, 0))
    {
        st.running = 0;
        snprintf(err, errsize, "Couldn't start developing.");
        return -1;
    }
    job_started = 1;
    return 0;
}

void kc_job_status(struct kc_status *s)
{
    pthread_mutex_lock(&lock);
    int serial = s->thumb_serial;
    /* everything but the thumbnails, which are copied only when there's a new one */
    size_t head = offsetof(struct kc_status, thumbs);
    memcpy(s, &st, head);
    if (serial != st.thumb_serial || !serial) memcpy(s->thumbs, st.thumbs, sizeof(st.thumbs));
    s->thumb_serial = st.thumb_serial;
    s->ms_per_frame = st.ms_per_frame;
    pthread_mutex_unlock(&lock);
}

void kc_job_cancel(void) { cancel_asked = 1; }

void kc_job_wait(void)
{
    if (job_started)
    {
        pthread_join(job_thread, 0);
        job_started = 0;
    }
}
