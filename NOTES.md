# WAND + GARDEN, notes for whoever works on this next

WAND (here): Brick Pro app, collects barcodes on walks. GARDEN (to come, in norns/): grows them into loops.

| File | What it does |
|---|---|
| scan.c | reads the scanner from /dev/input in its own thread and grabs it, so its Enter can't press anything elsewhere. Never touches devices that aren't USB or Bluetooth |
| keep.c | scans.txt, one line a scan, new lines inside a QR code escaped, fsync before the screen says saved. Format in keep.h: two clocks, because the Brick's date may be wrong without internet |
| about.c | what a code is, its sigil (a mirrored walk seeded by the code), real EAN-13 / Code 128 stripes |
| ports.c | what's plugged in, from /sys |
| view.c | the screen, no SDL in it |
| input.c, gfx.c, log.c | from waxfangs/specimen; input.c no longer takes letters as buttons |

Tests: `make try` then `./try` with WAND_INPUT and WAND_ROOT folders (see the workflow), `./try real` with /dev/uinput.

Proven on the real Brick Pro (0.1): the NetumScan NSL3 is read at once, and scans survive a power-off.
0.2 is the Barcode Vault look. A 2D scanner (Eyoyo EYH2) is coming: an Enter only ends a code if nothing follows within 120 ms.
The app folder stays Apps/WAND, so scans.txt carries over.

Still to come: step 2 GARDEN, step 3 walks, taste of the sound, sending over Wi-Fi (specimen's net.c; its link works on
the real Brick and norns). Leave room for: a recording with each scan, FOSSIL sculptures' own codes (0001, 0002...).
