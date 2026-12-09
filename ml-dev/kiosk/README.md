# M-Film Print Kiosk

The camera's darkroom as a desktop program for macOS and Windows, dressed as a photo-print kiosk
from a pharmacy: put the card in, choose the rolls, the size and the file type, and where the
prints go. What it says to people who download it is in [README-KIOSK.txt](README-KIOSK.txt).

**A print is the camera's.** The kiosk builds the darkroom's own sources (`../filmos/fos_dev.c`,
`fos_lab.c` and what they use) exactly as the camera's build does: no `FOS_DEV_TEST`, so it reads the
card's film tables (`ML/DARKROOM`) and spreads the grain through the camera's two plates, and the
colours come from the body named in each frame (`fos_cams.h`). [test.sh](test.sh) checks that on the
simulator's card, against `devtest` with the camera's plates, pixel for pixel at each size; CI runs
it ([kiosk.yml](../../.github/workflows/kiosk.yml)).

| File | What it is |
|---|---|
| `kc.h` | the kiosk's own interface |
| `kc_core.c` | the card, its rolls, and the job that develops them (rolls or photos) on a thread of its own |
| `kc_photos.c` | any camera's card: its RAWs (DNG, CR2) and their previews; the films that come with the kiosk |
| `kc_port.c` | the `fos_port_*` functions the darkroom reaches its camera through, for a computer |
| `kc_out.c` | the prints' files: the camera's JPEG encoder (built as `fosj_*`), PNG, TIFF |
| `kc_sys.c` | the computer: cards plugged in, the system's folder picker, showing a folder |
| `gui.c` | the kiosk's window ([raylib](https://www.raylib.com) 5.5, fetched by CMake) |
| `cli.c` | `mfilm-kiosk-cli`, the same without a window |

## Photos from any camera

A card with no M-Film rolls (or "Other films…" on one that has them): its RAWs, printed with films
chosen in the kiosk, from the film list and tables that come with it (`films/` beside the program, or
in the Mac app's Resources; CI makes them in its `films` job, as the camera's build does). The
darkroom reads DNGs here (`FOS_DNG`, the kiosk's build only: the camera's doesn't compile it): the
sensor's colours, levels, white balance and picture area from the DNG's own tags. Read: a Bayer
RAW in one strip of lossless JPEG (a Leica M10's). Refused by name: tiles, uncompressed or lossy
data, a linearisation table, other colour patterns.

## Building

```
cmake -S ml-dev/kiosk -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

macOS: Xcode's command line tools and CMake. Windows: MSYS2's UCRT64 (gcc, cmake, ninja), as CI
does. `-DKIOSK_GUI=OFF` builds the command line program alone and fetches nothing.

## What the darkroom's limits mean here

- The darkroom keeps a frame's path in 64 characters from the card's root, and a print's in 160:
  the kiosk reaches a card in a long folder through a short name of its own and writes each print to
  a short path, then moves it into the folder chosen (`kc_core.c`).
- The three sizes are the camera's (Large is half the sensor each way): the darkroom makes no
  full-resolution print. Darkrooms, the desktop program, develops at full size.
- Nothing is written to the card: the screen print the darkroom always makes goes to a folder of the
  kiosk's own and is removed.
