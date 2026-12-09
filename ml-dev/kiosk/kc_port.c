/* The fos_port_* functions the darkroom reaches its camera through (ml-dev/filmos/fos.h),
 * for a computer: the "card" is the folder kc_open_card was given, files are stdio, memory is
 * malloc, and there is no roll in a camera. Only what fos_dev.c, fos_lab.c and the code they
 * use call is here: the film OS's screens aren't built. */

#include "kc.h"
#include "../filmos/fos.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <dirent.h>
#include <time.h>
#endif

/* the card's root, '/' at the end: set by kc_open_card */
char kc_card_root[KC_PATH] = "";

const char *fos_port_card(void) { return kc_card_root; }

void *fos_port_open(const char *path, int write) { return fopen(path, write ? "wb" : "rb"); }
int  fos_port_read(void *f, void *buf, int size) { return (int) fread(buf, 1, (size_t) size, (FILE *) f); }
int  fos_port_write(void *f, const void *buf, int size) { return (int) fwrite(buf, 1, (size_t) size, (FILE *) f); }
int  fos_port_seek(void *f, int offset) { return fseek((FILE *) f, offset, SEEK_SET); }
void fos_port_close(void *f) { if (f) fclose((FILE *) f); }

int fos_port_list(const char *dir, int (*fn)(void *ctx, const char *name, int is_dir), void *ctx)
{
    int n = 0;
#ifdef _WIN32
    char pattern[KC_PATH];
    snprintf(pattern, sizeof(pattern), "%s/*", dir);
    WIN32_FIND_DATAA e;
    HANDLE h = FindFirstFileA(pattern, &e);
    if (h == INVALID_HANDLE_VALUE) return -1;
    do
    {
        if (e.cFileName[0] == '.') continue;
        n++;
        if (!fn(ctx, e.cFileName, (e.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)) break;
    } while (FindNextFileA(h, &e));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    if (!d) return -1;
    struct dirent *e;
    while ((e = readdir(d)))
    {
        /* dot files: macOS's ._ files beside every file a Mac wrote to the card among them */
        if (e->d_name[0] == '.') continue;
        char path[KC_PATH];
        struct stat st;
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        int is_dir = !stat(path, &st) && S_ISDIR(st.st_mode);
        n++;
        if (!fn(ctx, e->d_name, is_dir)) break;
    }
    closedir(d);
#endif
    return n;
}

int fos_port_mkdir(const char *path)
{
    struct stat st;
    if (!stat(path, &st)) return S_ISDIR(st.st_mode) ? 0 : -1;
#ifdef _WIN32
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

int fos_port_remove(const char *path)
{
    struct stat st;
    if (stat(path, &st)) return 0;
#ifdef _WIN32
    if (S_ISDIR(st.st_mode)) return _rmdir(path) ? -1 : 0;
#endif
    return remove(path) ? -1 : 0;
}

/* no camera here, so no roll in one: every roll on the card can be developed */
void fos_port_roll(struct fos_roll *r) { memset(r, 0, sizeof(*r)); }

/* the camera the darkroom runs on: here none. The colours a frame is developed with come
 * from the body named in the frame itself (fos_cams.h, BODIES), as in the camera. */
const char *fos_port_model(void) { return "M-Film Print Kiosk"; }

int fos_port_ms(void)
{
#ifdef _WIN32
    return (int) GetTickCount64();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int) (t.tv_sec * 1000 + t.tv_nsec / 1000000);
#endif
}

/* all the memory the darkroom asks for: a computer has it, so every print is the size asked */
void *fos_port_alloc(int size) { return malloc((size_t) size); }
void fos_port_free(void *p) { free(p); }
int fos_port_dev_cap(void) { return 0; }

/* the darkroom's log: kept for the job's messages (kc_core.c), and on stderr with KC_VERBOSE */
void kc_log_line(const char *msg);
void fos_port_log(const char *msg)
{
    if (getenv("KC_VERBOSE")) fprintf(stderr, "%s\n", msg);
    kc_log_line(msg);
}
