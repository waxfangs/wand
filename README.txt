BARCODE VAULT 0.5 (the WAND app)
Scan barcodes and QR codes with a USB scanner, keep them, and hear them.

  Copy the Apps folder onto the Brick's SD card, over the old one. What you've scanned stays.
  Scan any time, on any screen.

SCAN          the first page. Scan something and it's saved.
              A play or stop     X shape the sound, save a WAV     Y star     B the vault
              SELECT what is it? (needs Wi-Fi)
THE VAULT     up/down choose     left/right tabs     L1/R1 a page
              A open     Y star     X twice wipe     SELECT bring back the last one wiped     B back to SCAN
              START menu     MENU twice leave
ONE CODE      A play or stop     X save a WAV     Y star     L1/R1 next one
              up/down pick a knob     left/right turn it
              SELECT what is it? (needs Wi-Fi)     START show the code big, to scan off the screen     B back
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

NAMES         SELECT on a code asks about that one. START, "Find names" asks about all of them. At home, on Wi-Fi. It asks Open Food Facts (and its sister lists for cosmetics,
              pet food and other things) and Open Library what a number is called, one every few seconds, and keeps
              the answer. Only product and book numbers are sent, and only when you ask. Many things won't be known.
              Thanks to the people who fill those lists. Open Food Facts data is under the Open Database License.

WHAT IT KEEPS The day of each scan, not the time. Never where you are. Links are only kept, never opened.
              scans.txt, names.txt and settings.txt are plain text. Wiped ones are in wiped.txt.
              The country is where the number was given out, not always where a thing was made.

If something's wrong, send wand-log.txt and launch-log.txt from Apps/WAND.
