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
| `kc_core.c` | the card, its rolls, and the job that develops them on a thread of its own |
| `kc_port.c` | the `fos_port_*` functions the darkroom reaches its camera through, for a computer |
| `kc_out.c` | the prints' files: the camera's JPEG encoder (built as `fosj_*`), PNG, TIFF |
| `kc_sys.c` | the computer: cards plugged in, the system's folder picker, showing a folder |
| `gui.c` | the kiosk's window ([raylib](https://www.raylib.com) 5.5, fetched by CMake) |
| `cli.c` | `mfilm-kiosk-cli`, the same without a window |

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
