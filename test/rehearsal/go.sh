#!/bin/sh
# sets a stage in a folder and runs it: go.sh /tmp/stage
D="$1"; H="$(cd "$(dirname "$0")/../.." && pwd)"
rm -rf "$D"; mkdir -p "$D/in" "$D/root/proc/asound/card0/pcm0p" "$D/root/proc/asound/card1/pcm0p" "$D/root/sys/bus/usb/devices" "$D/root/sys/class/input"
cd "$D" || exit 1
cp "$H/test/rehearsal/script.txt" "$H/trimui/sound.sh" .
printf '1\t1798118874\t318.58\t2026-12-24 08:27:54\t012345678905\n2\t1798118875\t319.58\t2026-12-24 08:27:55\t9780306406157\n3\t1798118876\t320\t2026-12-24 08:28:01\tHELLO MOSS\n4\t1798118877\t321\t2026-12-24 08:28:05\t4006381333931\n' > scans.txt
printf '4006381333931\tStabilo Boss Highlighter\n' > names.txt
WAND_INPUT="$D/in" WAND_ROOT="$D/root" "$H/rehearse"
