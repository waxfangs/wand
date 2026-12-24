BARCODE VAULT 0.6 (the WAND app)
Scan barcodes and QR codes with a USB scanner, keep them, and hear them.

  Copy the Apps folder onto the Brick's SD card, over the old one. What you've scanned stays.
  Scan any time, on any screen.

The buttons mean the same everywhere. START, "Buttons" shows them on the Brick.

EVERYWHERE    L2/R2 volume     START menu     B back, and between SCAN and the vault     MENU twice leave
WITH A CODE   A play or stop     X save a WAV     Y star     SELECT what is it? (Wi-Fi)
              D-pad: up/down pick a knob, left/right turn it     L1/R1 next one
SCAN          the first page. Scan something and it's saved.
              While it waits: A the last one again     X surprise me, any one from the vault
THE VAULT     up/down choose     left/right tabs     L1/R1 a page     A open
              X twice wipe, and SELECT right after brings it back (or later: START, "Bring back the last one wiped")
START         with a code on screen you also get: show it big (to scan it off the Brick),
              roll the knobs (chance picks them), knobs back to plain
              Scans are silent until you press A. "Play each scan by itself" changes that.
              When the screen has dimmed, the first press only wakes it.
THUMBSTICKS   while a sound plays. Let go and it's the plain sound again.
              left:  sideways slower and faster, like tape. Down dark, up thin
              right: sideways stutter, shorter the further you push (to the left it's backwards). Up echo, down crush
              Played with the sticks? Then X saves that, the last minute of it at most, just as you heard it.
ANYWHERE      L2/R2 volume
              Scans are silent until you press A. START, "Play each scan by itself" changes that.

THE SOUND IS THE CODE. Black bars push the speaker out, white bars pull it in.
  TONE        goes round the bars fast enough to be a note. Turn the pitch far down and you hear them one by one.
  GRAINS      every black bar is a grain as long as the bar is wide, every white bar is the silence after it.
              Wider bars are lower. The left of the barcode is in your left ear.
  Up to 27 letters it's the stripes. Longer than that it's the letters themselves, eight ons and offs each.
  (A scanner only sends the text, so a short QR code is heard as stripes too.)
  Nothing is random: the same code with the same knobs is always the same sound.
  Pitch, warmth, blur, echo and crush are yours. At "raw", "dry" and "off" they add nothing.

WAVS          are in Apps/WAND/sounds. 48 kHz, 24 bit, stereo, and they loop without a gap (30 seconds at most).
              The ones called -live are what you played with the sticks, and don't loop.

NO SOUND?     START, "Sound goes to": pick the speaker, the bottom jack or the dongle, and press A to try it.
              Brick still silent? Change "Brick sound route" and try again.
              If you pull out headphones or a dongle while it plays, it goes quiet on purpose.

NAMES         SELECT on a code asks about that one. START, "Find all the names" asks about the rest, slowly.
              It asks these free lists, one after another, until one knows:
                Open Food Facts and its sisters   food, cosmetics, pet food, other things
                MusicBrainz                       records, CDs, tapes
                Open Library                      books
                openFDA                           US medicine
                UPCitemdb                         shop goods in general, 100 questions a day
              Details come along: the year and label of a record, the publisher of a book, how big a chocolate bar is.
              Only product and book numbers are sent, and only when you ask. Many things won't be known.
              Thanks to the people who fill those lists. Open Food Facts data is under the Open Database License.
              What the lists say can be wrong. Never go by it for medicine.

WHAT IT KEEPS The day of each scan, not the time. Never where you are. Links are only kept, never opened.
              scans.txt, names.txt and settings.txt are plain text. Wiped ones are in wiped.txt.
              The country is where the number was given out, not always where a thing was made.

If something's wrong, send wand-log.txt and launch-log.txt from Apps/WAND.
