/* The computer the kiosk runs on: the memory cards plugged into it, a folder picker, and
 * showing a folder. macOS and Windows, with Linux for building and trying it out. */

#include "kc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <direct.h>
#else
#include <dirent.h>
#endif

#ifndef MFILM_VERSION
#define MFILM_VERSION "dev"
#endif
const char *kc_version(void) { return MFILM_VERSION; }

const char *kc_basename(const char *path)
{
    const char *b = path;
    for (const char *p = path; *p; p++)
        if ((*p == '/' || *p == '\\') && p[1]) b = p + 1;
    return b;
}

int kc_mkdirs(const char *path)
{
    char buf[KC_PATH];
    snprintf(buf, sizeof(buf), "%s", path);
    size_t n = strlen(buf);
    for (size_t i = 1; i <= n; i++)
    {
        if (buf[i] != '/' && buf[i] != '\\' && buf[i] != 0) continue;
        char c = buf[i];
        buf[i] = 0;
#ifdef _WIN32
        if (!(i == 2 && buf[1] == ':'))     /* not "C:" */
            _mkdir(buf);
#else
        mkdir(buf, 0777);
#endif
        buf[i] = c;
    }
    struct stat st;
    return !stat(path, &st) && S_ISDIR(st.st_mode) ? 0 : -1;
}

void kc_default_out(char *out, int size)
{
#ifdef _WIN32
    const char *home = getenv("USERPROFILE");
    snprintf(out, size, "%s\\Pictures\\M-Film", home ? home : "C:");
#else
    const char *home = getenv("HOME");
    snprintf(out, size, "%s/Pictures/M-Film", home ? home : ".");
#endif
}

/* ---------------------------------------------------------------- memory cards */

static int add_if_card(char paths[][KC_PATH], int n, int max, const char *root)
{
    if (n < max && kc_card_kind(root))       /* any camera's card: M-Film rolls, or photos */
        snprintf(paths[n++], KC_PATH, "%s", root);
    return n;
}

#ifndef _WIN32
static int scan_mounts(char paths[][KC_PATH], int n, int max, const char *dir)
{
    DIR *d = opendir(dir);
    if (!d) return n;
    struct dirent *e;
    while ((e = readdir(d)) && n < max)
    {
        if (e->d_name[0] == '.') continue;
        char root[KC_PATH];
        snprintf(root, sizeof(root), "%s/%s", dir, e->d_name);
        n = add_if_card(paths, n, max, root);
    }
    closedir(d);
    return n;
}
#endif

int kc_find_cards(char paths[][KC_PATH], int max)
{
    int n = 0;
#if defined(_WIN32)
    DWORD drives = GetLogicalDrives();
    for (int i = 2; i < 26 && n < max; i++)     /* from C:, so no floppy drive is asked */
    {
        if (!(drives & (1u << i))) continue;
        char root[4] = { (char) ('A' + i), ':', '/', 0 };
        UINT type = GetDriveTypeA(root);
        if (type != DRIVE_REMOVABLE && type != DRIVE_FIXED) continue;
        UINT old = SetErrorMode(SEM_FAILCRITICALERRORS);     /* an empty card reader: no dialog */
        n = add_if_card(paths, n, max, root);
        SetErrorMode(old);
    }
#elif defined(__APPLE__)
    n = scan_mounts(paths, n, max, "/Volumes");
#else
    const char *user = getenv("USER");
    char dir[KC_PATH];
    if (user)
    {
        snprintf(dir, sizeof(dir), "/media/%s", user); n = scan_mounts(paths, n, max, dir);
        snprintf(dir, sizeof(dir), "/run/media/%s", user); n = scan_mounts(paths, n, max, dir);
    }
    n = scan_mounts(paths, n, max, "/media");
    n = scan_mounts(paths, n, max, "/mnt");
#endif
    return n;
}

/* ---------------------------------------------------------------- the system's folder picker */

static void chomp(char *s)
{
    size_t n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
}

#ifndef _WIN32
/* text in single quotes for the shell */
static void shell_quote(char *out, int size, const char *s)
{
    int o = 0;
    if (o < size - 1) out[o++] = '\'';
    for (; *s && o < size - 6; s++)
    {
        if (*s == '\'') { memcpy(out + o, "'\\''", 4); o += 4; }
        else out[o++] = *s;
    }
    if (o < size - 1) out[o++] = '\'';
    out[o] = 0;
}

#ifndef __APPLE__
static int run_for_line(const char *cmd, char *out, int size)
{
    FILE *p = popen(cmd, "r");
    if (!p) return 0;
    char line[KC_PATH] = "";
    int got = fgets(line, sizeof(line), p) != 0;
    int rc = pclose(p);
    chomp(line);
    if (!got || rc != 0 || !line[0]) return 0;
    snprintf(out, size, "%s", line);
    return 1;
}
#endif
#endif

#ifdef __APPLE__
int kc_pick_folder_mac(const char *title, const char *start, char *out, int size);   /* kc_mac.m */
#endif

int kc_pick_folder_from(const char *title, const char *start, char *out, int size)
{
#if defined(_WIN32)
    (void) start;
    CoInitialize(NULL);
    BROWSEINFOA bi;
    memset(&bi, 0, sizeof(bi));
    bi.lpszTitle = title;
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    LPITEMIDLIST id = SHBrowseForFolderA(&bi);
    int ok = 0;
    if (id)
    {
        char path[MAX_PATH];
        if (SHGetPathFromIDListA(id, path)) { snprintf(out, size, "%s", path); ok = 1; }
        CoTaskMemFree(id);
    }
    return ok;
#elif defined(__APPLE__)
    /* macOS's own chooser in the kiosk's process: what is chosen there, the kiosk may read */
    return kc_pick_folder_mac(title, start, out, size);
#else
    char q[300], s[KC_PATH + 8], cmd[KC_PATH + 400];
    shell_quote(q, sizeof(q), title);
    s[0] = 0;
    if (start && start[0])
    {
        char d[KC_PATH + 2];
        snprintf(d, sizeof(d), "%s/", start);
        shell_quote(s, sizeof(s), d);
    }
    snprintf(cmd, sizeof(cmd), "zenity --file-selection --directory --title=%s %s%s 2>/dev/null", q,
             s[0] ? "--filename=" : "", s);
    return run_for_line(cmd, out, size);
#endif
}

int kc_pick_folder(const char *title, char *out, int size) { return kc_pick_folder_from(title, NULL, out, size); }

void kc_open_folder(const char *path)
{
#if defined(_WIN32)
    ShellExecuteA(NULL, "open", path, NULL, NULL, SW_SHOWNORMAL);
#else
    char q[KC_PATH + 64], cmd[KC_PATH + 96];
    shell_quote(q, sizeof(q), path);
#ifdef __APPLE__
    snprintf(cmd, sizeof(cmd), "open %s", q);
#else
    snprintf(cmd, sizeof(cmd), "xdg-open %s >/dev/null 2>&1 &", q);
#endif
    if (system(cmd)) { /* nothing to do: the path is on the screen */ }
#endif
}
