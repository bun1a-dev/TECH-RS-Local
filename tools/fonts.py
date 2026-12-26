#!/usr/bin/env python3
# Tworzy firmware/app/font.h: litery 8x8 z polskimi znakami i duze cyfry zegara
import gzip,struct,os
from PIL import Image,ImageDraw,ImageFont
d=gzip.open('/usr/share/kbd/consolefonts/lat2-08.psfu.gz').read()
if d[:2]==b'\x36\x04': n=512 if d[2]&1 else 256; h=d[3]; g=d[4:4+n*h]; u=d[4+n*h:]; psf1=1
else: _,_,hs,_,n,cs,h,w=struct.unpack('<8I',d[:32]); g=d[hs:hs+n*cs]; u=d[hs+n*cs:]; psf1=0
assert h==8
m={}; i=0
if psf1:
    k=0
    while k<n:
        c=struct.unpack('<H',u[i:i+2])[0]; i+=2
        if c==0xFFFF: k+=1
        elif c<0xFFFE: m.setdefault(c,k)
else:
    for k in range(n):
        e=u.index(b'\xff',i)
        for ch in u[i:e].split(b'\xfe')[0].decode('utf8'): m.setdefault(ord(ch),k)
        i=e+1
PL='ąćęłńóśźżĄĆĘŁŃÓŚŹŻ°'
def col(k): r=g[k*8:k*8+8]; return [sum(((r[y]>>(7-x))&1)<<y for y in range(8)) for x in range(8)]
miss=[c for c in PL if ord(c) not in m]; assert not miss,miss
o='/* wygenerowane przez tools/fonts.py */\nstatic const uint8_t font8[%d][8]={\n'%(95+len(PL))
o+=',\n'.join('{'+','.join(map(str,col(m.get(c,c))))+'}' for c in list(range(32,127))+[ord(c) for c in PL])+'};\n'
o+='static const uint16_t font_pl[%d]={%s};\n'%(len(PL),','.join(hex(ord(c)) for c in PL))
W,H=26,40; f=ImageFont.truetype('/usr/share/fonts/liberation/LiberationSans-Bold.ttf',50)
def big(c,w):
    im=Image.new('L',(200,200)); dr=ImageDraw.Draw(im); dr.text((60,60),c,font=f,fill=255); b=im.getbbox(); ref=Image.new('L',(200,200)); ImageDraw.Draw(ref).text((60,60),'0',font=f,fill=255); rb=ref.getbbox()
    cx=(b[0]+b[2])//2; top=rb[1]-(H-(rb[3]-rb[1]))//2; im=im.crop((cx-w//2,top,cx-w//2+w,top+H)); px=im.load()
    return [sum((px[x,y+p*8]>110)<<y for y in range(8)) for p in range(H//8) for x in range(w)]
o+='#define BIG_W %d\n#define COL_W 10\n#define BIG_P %d\n'%(W,H//8)
o+='static const uint8_t bigd[10][%d]={\n'%(W*H//8)+',\n'.join('{'+','.join(map(str,big(str(c),W)))+'}' for c in range(10))+'};\n'
o+='static const uint8_t bigc[%d]={%s};\n'%(10*H//8,','.join(map(str,big(':',10))))
open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../firmware/app/font.h'),'w').write(o); print('font ok')
