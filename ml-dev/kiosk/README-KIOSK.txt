M-FILM PRINT KIOSK
==================

The camera's darkroom on your computer. Put your M-Film card in the reader, choose your rolls,
the print size and the file type, and where the prints should go. A print comes out exactly
as the camera's darkroom makes it at the same size (the same RAW decoding, your camera's sensor
colours, the film tables on your card and the same grain), only in seconds instead of minutes.

Your RAWs stay on the card, and nothing is written to it.


OPENING IT THE FIRST TIME
-------------------------

It isn't signed by Apple or Microsoft, so the system asks once.

Mac: double-click "M-Film Print Kiosk". If macOS says it can't be opened, open
  System Settings > Privacy & Security, scroll down, and click "Open Anyway" next to
  M-Film Print Kiosk. Or, in Terminal, in the folder you unzipped:
      xattr -dr com.apple.quarantine "M-Film Print Kiosk.app"
  macOS may also ask once whether it can read files on a removable volume (your card): allow it.

Windows: double-click "M-Film Print Kiosk.exe". If SmartScreen says "Windows protected your PC",
  click "More info", then "Run anyway".


USING IT
--------

1  Memory Card     Put the card in. It's found by itself (a card with DCIM and ML folders).
                   A copy of a card on your computer works too: "Browse for a card folder", or
                   drag its folder onto the window.
2  Choose Rolls    Touch a roll to choose it; as many as you like.
3  Size & Type     Small (720 x 480, the camera's screen), Medium (a third of the sensor each way)
                   or Large (half of it); JPEG as the camera writes it, PNG, or TIFF. A date stamp
                   if you like.
4  Save Prints To  A folder; each roll gets one inside it, "Roll 012 - Portra 400".
5  Print           Watch the prints come up. Cancel stops after the frame in hand.

Your choices are remembered for next time.


WITHOUT THE WINDOW
------------------

mfilm-kiosk-cli does the same from a terminal:

    mfilm-kiosk-cli                                   the cards plugged in
    mfilm-kiosk-cli /Volumes/EOS_DIGITAL              its rolls
    mfilm-kiosk-cli /Volumes/EOS_DIGITAL ~/Prints --size large --type tiff 12 13
                                                      rolls 12 and 13 (all of them if none named)
    options: --size small|medium|large  --type jpeg|png|tiff  --quality N  --stamp


M-Film is GPL-2.0 (LICENSE.txt). The Barlow typefaces are SIL OFL (BARLOW-OFL.txt).
Source: ml-dev/kiosk in the M-Film repository.
