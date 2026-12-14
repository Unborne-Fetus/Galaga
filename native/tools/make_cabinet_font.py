#!/usr/bin/env python3
"""Generate the inline WOFF for the browser pause menu from decoded cabinet tiles.
Run from repository root with fontTools installed; prints base64 to stdout.
Normal builds do not need fontTools, an external font, or a network request.
"""
import base64
from io import BytesIO
from pathlib import Path
import re
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

s = Path('native/assets/data.c').read_text()
raw = s.split("galaga_characters[4096] = {",1)[1].split("};",1)[0]
rom = bytes(int(q,16) for q in re.findall(r"0x([0-9a-fA-F]+)",raw))
assert len(rom) == 4096

def row(code, y):
    def bit(addr):
        return (rom[addr>>3]>>(7-(addr&7)))&1
    bits=0
    for x in range(8):
        a=(code*16+(1-(y>>2))*8+7-x)*8+(y&3)
        bits = (bits<<1)|(bit(a)|bit(a+4))
    return bits

def make_bitmap(bits):
    p=TTGlyphPen(None)
    for y,b in enumerate(bits):
        for x in range(8):
            if (b>>(7-x))&1:
                x0,y0=x*64,(7-y)*64
                p.moveTo((x0,y0)); p.lineTo((x0,y0+64)); p.lineTo((x0+64,y0+64)); p.lineTo((x0+64,y0))
                p.closePath()
    return p.glyph()

bitmaps={".notdef":[0]*8}
cmap={}
for ch,code in [(c,i) for i,c in enumerate("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")]+[(" ",0x24),(".",0x2a),("!",0x2c),("%",0x29)]:
    name=f"g{ord(ch)}"
    cmap[ord(ch)]=name
    if ch.isalpha(): cmap[ord(ch.lower())]=name
    bitmaps[name]=[row(code,y) for y in range(8)]
for ch,bits in {"-":[0,0,0,0x3c,0,0,0,0],":":[0,0x18,0x18,0,0,0x18,0x18,0],
                "’":[0,0x18,0x18,0x08,0x10,0,0,0], "…":[0,0,0,0,0,0x54,0x54,0]}.items():
    name=f"g{ord(ch)}";cmap[ord(ch)]=name;bitmaps[name]=bits
cmap[ord("'")]=cmap[ord("’")]
fb=FontBuilder(512,isTTF=True)
fb.setupGlyphOrder(list(bitmaps))
fb.setupCharacterMap(cmap)
fb.setupGlyf({n:make_bitmap(b) for n,b in bitmaps.items()})
fb.setupHorizontalMetrics({n:(512,(min((x for row in bits for x in range(8) if (row>>(7-x))&1),default=0))*64) for n,bits in bitmaps.items()})
fb.setupHorizontalHeader(ascent=512,descent=0)
fb.setupNameTable({"familyName":"Galaga Cabinet","styleName":"Regular","uniqueFontIdentifier":"Galaga Cabinet Regular","fullName":"Galaga Cabinet Regular","psName":"GalagaCabinet-Regular"})
fb.setupOS2(sTypoAscender=512,sTypoDescender=0,sTypoLineGap=0,usWinAscent=512,usWinDescent=0)
fb.setupPost()
fb.font.flavor="woff"
fb.font.recalcTimestamp=False
fb.font["head"].created=fb.font["head"].modified=2082844800
out=BytesIO()
fb.save(out)
font_b64=base64.b64encode(out.getvalue()).decode("ascii")
print(font_b64)
