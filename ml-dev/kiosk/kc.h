/* M-Film Print Kiosk: the camera's darkroom on a computer.
 *
 * The same code that develops a roll in the camera (ml-dev/filmos/fos_dev.c, fos_lab.c ...)
 * built for a computer, reading the rolls off an M-Film card and writing prints into a folder.
 * A frame comes out as it does in the camera at the same size: the same RAW decoder, the
 * same body's colours (fos_cams.h, looked up by the name in the frame), the same film tables
 * (the card's ML/DARKROOM) and the same grain.
 *
 *   kc_core.c   the card, its rolls, and the job that develops them (on a thread of its own)
 *   kc_port.c   the fos_port_* functions the darkroom reaches the "camera" through: files here
 *   kc_out.c    the prints' files: JPEG as the camera writes it, or PNG or TIFF
 *   kc_sys.c    the computer: memory cards plugged in, a folder picker, opening a folder
 *   cli.c       mfilm-kiosk-cli, the same without a window
 *   gui.c       the kiosk itself (raylib)
 */
#ifndef KC_H
#define KC_H

#include <stdint.h>

#define KC_PATH 1024
#define KC_MAX_ROLLS 128
#define KC_MAX_CARDS 16

/* ---------------------------------------------------------------- the card */

/* a folder that looks like an M-Film card: DCIM and ML in it */
int kc_is_card(const char *root);
/* use this card: its films (ML/DATA/FOSFILMS.BIN) and its film tables (ML/DARKROOM).
 * 0 on success, otherwise a message in err */
int kc_open_card(const char *root, char *err, int errsize);
const char *kc_card(void);          /* the open card's root, ending in '/' ("" if none) */

struct kc_roll
{
    int number;
    char film[32];                  /* the film's name, as the shelf shows it */
    int film_index;                 /* into fos_films; -1: a film no longer on the shelf */
    int shot, exposures;
    int raws;                       /* frames that can be developed (a RAW is there) */
    char loaded[17], last[17];      /* "2026-12-08 21:40" */
};
/* the card's rolls, newest first; how many */
int kc_scan(struct kc_roll *rolls, int max);

/* ---------------------------------------------------------------- developing */

enum { KC_SMALL, KC_MEDIUM, KC_LARGE };     /* FOS_SIZE_S, _M, _L: the camera's three print sizes */
enum { KC_JPEG, KC_PNG, KC_TIFF };

struct kc_options
{
    int size;                       /* KC_SMALL ... */
    int type;                       /* KC_JPEG ... */
    int quality;                    /* JPEG only; the camera's is 92 */
    int stamp;                      /* the date in the corner, as the camera's option */
    char out[KC_PATH];              /* the folder the prints go to (made if need be) */
};

#define KC_PREVIEW_W 360            /* the latent image while a frame develops */
#define KC_PREVIEW_H 240
#define KC_THUMB_W 120              /* FOS_THUMB_W x FOS_THUMB_H */
#define KC_THUMB_H 80
#define KC_THUMBS 40

struct kc_status
{
    int running;                    /* the job is going */
    int finished;                   /* ... and has ended (done, cancelled or stopped by an error) */
    int cancelled;
    int total;                      /* frames to develop */
    int done;                       /* frames finished, made or not */
    int made, failed, skipped;      /* skipped: no RAW for the frame (shot as JPEG, deleted) */
    int progress;                   /* the current frame, 0..1000 */
    int doing;                      /* FOS_DEV_*: what the darkroom is doing to it */
    int roll, frame;                /* which */
    char film[32];
    char message[256];              /* the last thing worth saying (an error, where a print went) */
    char folder[KC_PATH];           /* the last roll's folder of prints */
    int preview_ok;
    uint8_t preview[KC_PREVIEW_W * KC_PREVIEW_H];   /* luminance, 255 = paper */
    int nthumbs;                    /* the frames made so far, newest last (the last KC_THUMBS) */
    uint8_t thumbs[KC_THUMBS][KC_THUMB_W * KC_THUMB_H * 3];
    int thumb_serial;               /* goes up with each thumbnail, so a window knows to redraw */
    int ms_per_frame;               /* measured so far, 0 before the first frame */
};

/* start developing the rolls (their numbers) into o->out; 0 if it started */
int  kc_job_start(const int *rolls, int nrolls, const struct kc_options *o, char *err, int errsize);
void kc_job_status(struct kc_status *s);    /* a copy, safe from any thread */
void kc_job_cancel(void);                   /* stops after the frame in hand */
void kc_job_wait(void);                     /* until the job's thread has ended */

/* ---------------------------------------------------------------- the prints' files (kc_out.c) */

void kc_out_set(int type, int quality);
/* the writer of a lossless PNG a window may have (raylib's): 1 if written */
extern int (*kc_png_writer)(const char *path, const uint8_t *rgb, int w, int h);

/* ---------------------------------------------------------------- the computer (kc_sys.c) */

/* memory cards plugged in that look like M-Film cards; how many */
int  kc_find_cards(char paths[][KC_PATH], int max);
/* a folder chosen in the system's own dialog; 1 if one was */
int  kc_pick_folder(const char *title, char *out, int size);
void kc_open_folder(const char *path);
int  kc_mkdirs(const char *path);           /* 0 on success or if it is there */
void kc_default_out(char *out, int size);   /* ~/Pictures/M-Film */
const char *kc_basename(const char *path);
const char *kc_version(void);

#endif
