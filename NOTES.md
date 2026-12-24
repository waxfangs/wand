# WAND + GARDEN, notes for whoever works on this next

WAND (here) is the Barcode Vault on the Brick Pro. GARDEN (to come, in norns/) grows codes into loops.

| File | What it does |
|---|---|
| main.c | the buttons, and what leads where; settings.txt; makes sounds in a thread of its own |
| scan.c | reads the scanner from /dev/input and grabs it. Never touches devices that aren't USB or Bluetooth. An Enter only ends a code if nothing follows within 120 ms (QR codes can have lines) |
| keep.c | scans.txt and wiped.txt, on the card before the screen says saved. Format in keep.h. No times of day: the owner doesn't want to be tracked |
| about.c | what a code is, real EAN-13 / Code 128 stripes |
| sound.c | code to sound, no SDL, nothing random. GARDEN should follow sound_bars() |
| play.c, trimui/sound.sh | the loop player and the three outputs. The Brick's chip volume is 0 until raised; the speaker needs the system's output |
| live.c | the thumbsticks: tape speed, filter, stutter, echo, crush, inside the sound callback. play.c keeps the last minute as a take |
| names.c, net.c | five free lists over https with Mbed TLS built in; each has its own waiting time in names.c. Google Books needs a personal key, so it's left out |
| view.c | all screens and skins, no SDL |
| qr.c, volkeys.c, linemix.c, light.c, input.c, gfx.c, log.c | from stitch, solfeggio and specimen |

Tests: `./try` (scanner and files), `./trysound`, `test/rehearsal/go.sh` (the whole app, everything pretended; script.txt is the plot), `./ask` (the real lists).

Proven on the real Brick Pro (0.1): the NetumScan NSL3 is read at once, scans survive a power-off. Specimen's Wi-Fi link to the norns works on real gear.
Buttons mean one thing everywhere: A play/open, X save (in the vault: wipe, twice), Y star, SELECT name, START menu, B back.
Pages: V_SCAN (first) and V_LIST are two homes, B goes between them; X or A leads to V_CARD, B back to the one it came from.

Not proven: the sticks (axes as in Raster), the three outputs, dimming, names over the Brick's Wi-Fi, the Eyoyo EYH2 QR scanner.

Decisions: no sigils (too otherworldly), no walks or timing. GARDEN plants in order, without the gaps between scans.
