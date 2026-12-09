/* The prints' files. The darkroom writes a frame's print through fos_jpeg_begin/rows/end
 * (fos_jpeg.c), a band of rows at a time. Here those names are this file's: a JPEG goes on to
 * the camera's own encoder, built with its functions renamed fosj_* (CMakeLists.txt), so a
 * JPEG is byte for byte the camera's; a PNG or a TIFF is gathered whole and written at the end.
 * The darkroom never knows the difference. */

#include "kc.h"
#include "../filmos/fos_jpeg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the camera's encoder, renamed */
struct fos_jpeg *fosj_begin(const char *path, int width, int height, int quality, const struct fos_jpeg_meta *meta);
void fosj_rows(struct fos_jpeg *j, const uint8_t *rgb, int stride, int rows);
int  fosj_end(struct fos_jpeg *j);

static int out_type = KC_JPEG, out_quality = 92;
int (*kc_png_writer)(const char *path, const uint8_t *rgb, int w, int h) = 0;

void kc_out_set(int type, int quality)
{
    out_type = type;
    out_quality = quality < 1 ? 92 : quality > 100 ? 100 : quality;
}

struct out
{
    int type;
    struct fos_jpeg *jpeg;          /* KC_JPEG */
    char path[KC_PATH];             /* the others: gathered here, written at the end */
    int w, h, y;
    uint8_t *rgb;
};

/* ---------------------------------------------------------------- TIFF: baseline, RGB, uncompressed */

static void le16(FILE *f, unsigned v) { fputc(v & 0xFF, f); fputc(v >> 8 & 0xFF, f); }
static void le32(FILE *f, unsigned v) { le16(f, v & 0xFFFF); le16(f, v >> 16); }
static void tag(FILE *f, unsigned id, unsigned type, unsigned count, unsigned value)
{
    le16(f, id); le16(f, type); le32(f, count);
    if (type == 3 && count == 1) { le16(f, value); le16(f, 0); }
    else le32(f, value);
}

static int write_tiff(const char *path, const uint8_t *rgb, int w, int h)
{
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    const unsigned ntags = 12, ifd = 8, extra = ifd + 2 + ntags * 12 + 4;
    const unsigned bps = extra, xres = bps + 6, yres = xres + 8, data = yres + 8;
    const unsigned size = (unsigned) w * (unsigned) h * 3;
    fputs("II", f); le16(f, 42); le32(f, ifd);
    le16(f, ntags);
    tag(f, 256, 4, 1, (unsigned) w);            /* width */
    tag(f, 257, 4, 1, (unsigned) h);            /* height */
    tag(f, 258, 3, 3, bps);                     /* bits per sample: 8, 8, 8 */
    tag(f, 259, 3, 1, 1);                       /* no compression */
    tag(f, 262, 3, 1, 2);                       /* RGB */
    tag(f, 273, 4, 1, data);                    /* the one strip */
    tag(f, 277, 3, 1, 3);                       /* samples per pixel */
    tag(f, 278, 4, 1, (unsigned) h);            /* rows per strip */
    tag(f, 279, 4, 1, size);                    /* its bytes */
    tag(f, 282, 5, 1, xres);                    /* 300 dpi, as a print */
    tag(f, 283, 5, 1, yres);
    tag(f, 296, 3, 1, 2);                       /* inches */
    le32(f, 0);                                 /* no next IFD */
    le16(f, 8); le16(f, 8); le16(f, 8);
    le32(f, 300); le32(f, 1);
    le32(f, 300); le32(f, 1);
    int ok = fwrite(rgb, 1, size, f) == size;
    return fclose(f) == 0 && ok;
}

/* ---------------------------------------------------------------- PNG: the window's writer if it
 * has one (raylib's, compressed), else stored deflate blocks: a correct PNG, as big as the pixels */

static uint32_t crc_table[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n)
{
    if (!crc_table[1])
        for (uint32_t i = 0; i < 256; i++)
        {
            uint32_t k = i;
            for (int j = 0; j < 8; j++) k = k & 1 ? 0xEDB88320u ^ (k >> 1) : k >> 1;
            crc_table[i] = k;
        }
    c ^= 0xFFFFFFFFu;
    while (n--) c = crc_table[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static void be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16 & 0xFF; p[2] = v >> 8 & 0xFF; p[3] = v & 0xFF; }
static int chunk(FILE *f, const char *type, const uint8_t *data, uint32_t n)
{
    uint8_t b[8];
    be32(b, n); memcpy(b + 4, type, 4);
    if (fwrite(b, 1, 8, f) != 8 || (n && fwrite(data, 1, n, f) != n)) return 0;
    uint32_t c = crc(crc(0, (const uint8_t *) type, 4), data, n);
    be32(b, c);
    return fwrite(b, 1, 4, f) == 4;
}

static int write_png_stored(const char *path, const uint8_t *rgb, int w, int h)
{
    size_t row = (size_t) w * 3 + 1, raw = row * (size_t) h;
    size_t blocks = (raw + 65534) / 65535;
    size_t zn = 2 + raw + blocks * 5 + 4;
    uint8_t *z = malloc(zn), *line = malloc(row);
    FILE *f = fopen(path, "wb");
    int ok = z && line && f;
    if (ok)
    {
        /* the filtered rows, each with filter 0, cut into stored blocks of up to 65535 bytes */
        size_t o = 0, left = raw, pos = 0;
        uint32_t a = 1, b = 0;
        z[o++] = 0x78; z[o++] = 0x01;
        uint8_t *blk = 0; size_t in_blk = 0, blk_cap = 0;
        for (int y = 0; y < h; y++)
        {
            line[0] = 0;
            memcpy(line + 1, rgb + (size_t) y * w * 3, (size_t) w * 3);
            for (size_t i = 0; i < row; i++)
            {
                if (in_blk == blk_cap)
                {
                    blk_cap = left < 65535 ? left : 65535;
                    z[o] = left <= 65535 ? 1 : 0;
                    z[o + 1] = blk_cap & 0xFF; z[o + 2] = blk_cap >> 8;
                    z[o + 3] = ~blk_cap & 0xFF; z[o + 4] = (~blk_cap >> 8) & 0xFF;
                    o += 5; blk = z + o; in_blk = 0; o += blk_cap;
                }
                blk[in_blk++] = line[i];
                a = (a + line[i]) % 65521; b = (b + a) % 65521;
                left--; pos++;
            }
        }
        be32(z + o, b << 16 | a); o += 4;
        uint8_t ihdr[13];
        be32(ihdr, (uint32_t) w); be32(ihdr + 4, (uint32_t) h);
        ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = ihdr[11] = ihdr[12] = 0;
        ok = fwrite("\x89PNG\r\n\x1a\n", 1, 8, f) == 8 && chunk(f, "IHDR", ihdr, 13)
             && chunk(f, "IDAT", z, (uint32_t) o) && chunk(f, "IEND", 0, 0);
        (void) pos;
    }
    if (f && fclose(f)) ok = 0;
    free(z); free(line);
    return ok;
}

/* ---------------------------------------------------------------- the darkroom's writer */

struct fos_jpeg *fos_jpeg_begin(const char *path, int width, int height, int quality, const struct fos_jpeg_meta *meta)
{
    struct out *o = calloc(1, sizeof(*o));
    if (!o) return 0;
    o->type = out_type;
    if (o->type == KC_JPEG)
    {
        (void) quality;             /* the darkroom asks for the camera's 92; the kiosk's choice wins */
        o->jpeg = fosj_begin(path, width, height, out_quality, meta);
        if (!o->jpeg) { free(o); return 0; }
        return (struct fos_jpeg *) o;
    }
    snprintf(o->path, sizeof(o->path), "%s", path);
    o->w = width; o->h = height;
    o->rgb = malloc((size_t) width * height * 3);
    if (!o->rgb) { free(o); return 0; }
    return (struct fos_jpeg *) o;
}

void fos_jpeg_rows(struct fos_jpeg *j, const uint8_t *rgb, int stride, int rows)
{
    struct out *o = (struct out *) j;
    if (!o) return;
    if (o->type == KC_JPEG) { fosj_rows(o->jpeg, rgb, stride, rows); return; }
    for (int r = 0; r < rows && o->y < o->h; r++, o->y++)
        memcpy(o->rgb + (size_t) o->y * o->w * 3, rgb + (size_t) r * stride, (size_t) o->w * 3);
}

int fos_jpeg_end(struct fos_jpeg *j)
{
    struct out *o = (struct out *) j;
    if (!o) return 0;
    int ok;
    if (o->type == KC_JPEG) ok = fosj_end(o->jpeg);
    else
    {
        ok = o->y >= o->h;
        if (ok && o->type == KC_TIFF) ok = write_tiff(o->path, o->rgb, o->w, o->h);
        else if (ok) ok = kc_png_writer ? kc_png_writer(o->path, o->rgb, o->w, o->h)
                                        : write_png_stored(o->path, o->rgb, o->w, o->h);
        free(o->rgb);
    }
    free(o);
    return ok;
}

int fos_jpeg_write(const char *path, const uint8_t *rgb, int stride, int width, int height,
                   int quality, const struct fos_jpeg_meta *meta)
{
    struct fos_jpeg *j = fos_jpeg_begin(path, width, height, quality, meta);
    if (!j) return 0;
    fos_jpeg_rows(j, rgb, stride, height);
    return fos_jpeg_end(j);
}
