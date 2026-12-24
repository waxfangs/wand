# WAND + GARDEN, notes for whoever works on this next

WAND (here): Brick Pro app, collects barcodes on walks. GARDEN (to come, in norns/): grows them into loops.

| File | What it does |
|---|---|
| scan.c | reads the scanner from /dev/input in its own thread and grabs it, so its Enter can't press anything elsewhere. Never touches devices that aren't USB or Bluetooth |
| keep.c | scans.txt, one line a scan, fsync before the screen says saved. Format in keep.h: two clocks, because the Brick's date may be wrong without internet |
| ports.c | what's plugged in, from /sys |
| view.c | the screen, no SDL in it |
| input.c, gfx.c, log.c | from waxfangs/specimen; input.c no longer takes letters as buttons |

Tests: `make try` then `./try` with WAND_INPUT and WAND_ROOT folders (see the workflow), `./try real` with /dev/uinput.

Still to come: step 2 GARDEN, step 3 walks, taste of the sound, sending over Wi-Fi (specimen's net.c; its link works on
the real Brick and norns). Leave room for: a recording with each scan, FOSSIL sculptures' own codes (0001, 0002...).
