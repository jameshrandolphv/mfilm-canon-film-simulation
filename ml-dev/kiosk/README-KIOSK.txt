M-FILM PRINT KIOSK
==================

The camera's darkroom on your computer. Put your M-Film card in the reader, choose your rolls,
the print size and the file type, and where the prints should go. A print comes out exactly
as the camera's darkroom makes it at the same size (the same RAW decoding, your camera's sensor
colours, the film tables on your card and the same grain), only in seconds instead of minutes.

It prints the photos from any other camera's card too: choose the photos, then one or more of the
camera's films, and each film's prints come out in a folder of their own.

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

1  Memory Card     Put the card in. It's found by itself (any card with a DCIM folder).
                   A copy of a card on your computer works too: "Browse for a card folder", or
                   drag its folder onto the window.
2  Choose Rolls    An M-Film card: touch a roll to choose it; as many as you like. "Other films..."
                   prints the same card's frames with any film instead.
   Choose Photos   Any other card: touch the photos to print (RAWs: DNG or CR2).
   Choose Film       ... then the films to print them on, as many as you like.
3  Size & Type     Small (720 x 480, the camera's screen), Medium (a third of the sensor each way)
                   or Large (half of it); JPEG as the camera writes it, PNG, or TIFF. A date stamp
                   if you like.
4  Save Prints To  A folder; each roll gets one inside it, "Roll 012 - Portra 400".
5  Print           Watch the prints come up. Cancel stops after the frame in hand.

An M-Film roll comes out exactly as the camera's darkroom makes it. Another camera's photo goes
through the same darkroom with that camera's own colours, which a DNG carries in it (a Leica's),
and the white balance it was shot with. DNGs as cameras write them are read: one strip of lossless
JPEG, as a Leica M10's. Not yet: Adobe DNG Converter's tiled DNGs, uncompressed or lossy ones, or
other makers' own RAWs (NEF, ARW, RAF, CR3).

Your choices are remembered for next time.


WITHOUT THE WINDOW
------------------

mfilm-kiosk-cli does the same from a terminal:

    mfilm-kiosk-cli                                   the cards plugged in
    mfilm-kiosk-cli /Volumes/EOS_DIGITAL              its rolls
    mfilm-kiosk-cli /Volumes/EOS_DIGITAL ~/Prints --size large --type tiff 12 13
                                                      rolls 12 and 13 (all of them if none named)
    mfilm-kiosk-cli --films                           the films, for --film
    mfilm-kiosk-cli /Volumes/LEICA ~/Prints --film "Portra 400" --film HP5 L1000971.DNG
                                                      photos with films (all photos if none named)
    options: --size small|medium|large  --type jpeg|png|tiff  --quality N  --stamp  --film NAME


M-Film is GPL-2.0 (LICENSE.txt). The Barlow typefaces are SIL OFL (BARLOW-OFL.txt).
Source: ml-dev/kiosk in the M-Film repository.
