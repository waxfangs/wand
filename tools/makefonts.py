# Makes fonts.h: proportional letters as small pictures (the font is under the Open Font License).
import sys
from PIL import Image, ImageDraw, ImageFont
G="/usr/share/fonts/truetype/google-fonts/ofl/"
B=G+"anonymouspro/AnonymousPro-Bold.ttf"
F=[("F_HUGE",B,124),("F_BIG",B,72),("F_MID",B,36),("F_SMALL",B,25)]
out=["/* made by tools/makefonts.py from Anonymous Pro (Open Font License, see licenses/) */",
"typedef struct { unsigned short w; short ox; unsigned short adv; unsigned int at; } Glyph;",
"typedef struct { int h, base; const Glyph *g; const unsigned char *px; } Font;","enum { "+", ".join(f[0] for f in F)+", F_COUNT };"]
for n,p,s in F:
    f=ImageFont.truetype(p,s); asc,desc=f.getmetrics(); h=asc+desc; px=bytearray(); gl=[]
    for i in range(32,127):
        c=chr(i); x0,_,x1,_=f.getbbox(c); x0=min(0,x0)-1; w=max(1,x1-x0+2)
        im=Image.new("L",(w,h),0); ImageDraw.Draw(im).text((-x0,0),c,font=f,fill=255)
        gl.append((w,x0,round(f.getlength(c)),len(px))); px+=im.tobytes()
    out.append("static const Glyph %s_G[95]={%s};"%(n,",".join("{%d,%d,%d,%d}"%g for g in gl)))
    out.append("static const unsigned char %s_P[%d]={"%(n,len(px)))
    for i in range(0,len(px),48): out.append(",".join(map(str,px[i:i+48]))+",")
    out.append("};")
    globals()[n]=(h,asc)
out.append("static const Font FONTS[F_COUNT]={"+",".join("{%d,%d,%s_G,%s_P}"%(globals()[n][0],globals()[n][1],n,n) for n,_,_ in F)+"};")
open("fonts.h","w").write("\n".join(out)+"\n")
