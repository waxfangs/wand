# compares our stripes with reportlab's. gcc -o stripes test/stripes.c about.c; python3 test/stripes.py ./stripes
import random, subprocess, sys
from reportlab.graphics.barcode.code128 import _patterns
from reportlab.graphics.barcode.eanbc import Ean13BarcodeWidget as B
def mine(s): return subprocess.run([sys.argv[1], s], capture_output=True, text=True).stdout.strip()
n = m = 0
for i in range(300):
    s = "".join(chr(random.randint(32, 126)) for _ in range(random.randint(1, 27)))
    if s.isdigit(): continue
    v = [104] + [ord(c) - 32 for c in s]; v.append((104 + sum(k * x for k, x in enumerate(v) if k)) % 103)
    assert mine(s) == "".join(str(ord(c.lower()) - 96) for x in v for c in _patterns[x]) + "2331112", s; n += 1
for i in range(300):
    s = "".join(random.choice("0123456789") for _ in range(12))
    s += str((10 - sum(int(c) * (3 if k % 2 else 1) for k, c in enumerate(s)) % 10) % 10)
    left = B._lhconvert.get(s[0], (0,) * 6)
    ref = "101" + "".join(B._left[left[k]][int(s[k + 1])] for k in range(6)) + "01010" + "".join(B._right[int(c)] for c in s[7:]) + "101"
    assert "".join("10"[k % 2] * int(c) for k, c in enumerate(mine(s))) == ref, s; m += 1
print("same as reportlab: %d in letters, %d products" % (n, m))
