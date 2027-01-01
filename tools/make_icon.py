#!/usr/bin/env python3
"""Programmsymbol des Passwort-Tresors in den 16 GEOS-Farben: Tresor mit
runder Tuer und Handrad, wie unter FreeGEOS. Zeichnet icon/icon_tresor.pcx
(64 x 40) und icon_tresor48.pcx (48 x 30), 8-Bit-PCX; Index 0 = durchsichtig,
1..16 = GEOS-Farbe + 1. Gebraucht wird pillow.
Copyright 2026-2027 Johannes Moeller, Syhra - Apache License 2.0"""
from pathlib import Path
import math, struct
from PIL import Image, ImageDraw

EGA = [(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),
       (85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
BLACK, LGRAY, DGRAY, LGREEN, YELLOW, WHITE = (i+1 for i in (0, 7, 8, 10, 14, 15))

def icon(W, H):
    im = Image.new('P', (W, H), 0); d = ImageDraw.Draw(im); big = H == 40
    cx, h, foot = W//2, H-1, 3 if big else 2; half = (h-foot)//2; cy = half; wide = half+(4 if big else 3); r = half-(3 if big else 2)
    for s in (-1, 1):                           # Fuesse
        x = cx+s*(wide-foot*2); d.rectangle([x-foot, cy+half, x+foot, h], fill=BLACK)
    d.rounded_rectangle([cx-wide, cy-half, cx+wide, cy+half], max(1, half//5), fill=DGRAY, outline=BLACK)
    for y in (cy-r//2, cy+r//2): d.rectangle([cx-r-2, y-foot//2, cx-r+1, y+foot//2], fill=BLACK)      # Scharniere
    x, y = cx+wide-4, cy-half+3; d.rectangle([x-1, y-1, x+1, y+1], fill=LGREEN)                       # Lampe
    d.ellipse([cx-r, cy-r, cx+r, cy+r], fill=LGRAY, outline=BLACK)
    d.arc([cx-r+2, cy-r+2, cx+r-2, cy+r-2], 160, 290, fill=WHITE)
    w = r*2//3; k = w*2//3; d.ellipse([cx-k, cy-k, cx+k, cy+k], outline=BLACK)
    for i in range(5):
        a = math.radians(i*72); x, y = round(cx+w*math.sin(a)), round(cy-w*math.cos(a)); g = 1 if big else 0
        d.line([(cx, cy), (x, y)], fill=BLACK, width=2 if big else 1); d.rectangle([x-g, y-g, x+g, y+g], fill=YELLOW)
    g = 2 if big else 1; d.ellipse([cx-g, cy-g, cx+g, cy+g], fill=YELLOW, outline=BLACK if big else YELLOW)
    return [[im.getpixel((x, y)) for x in range(W)] for y in range(H)]

def rle(row):
    out, i = bytearray(), 0
    while i < len(row):
        n = 1
        while i+n < len(row) and row[i+n] == row[i] and n < 63: n += 1
        out += bytes((0xC0|n, row[i])) if n > 1 or row[i] >= 0xC0 else bytes((row[i],)); i += n
    return out

root = Path(__file__).resolve().parent.parent; (root/'icon').mkdir(exist_ok=True)
pal = bytearray(768)
for i, rgb in enumerate(EGA): pal[3*i+3:3*i+6] = bytes(rgb)
for W, H, name in ((64, 40, 'icon_tresor'), (48, 30, 'icon_tresor48')):
    hdr = struct.pack('<BBBBHHHHHH', 10, 5, 1, 8, 0, 0, W-1, H-1, 72, 72)+b'\0'*48+bytes((0, 1))+struct.pack('<HH', W, 1)+b'\0'*58
    (root/'icon'/(name+'.pcx')).write_bytes(hdr+b''.join(rle(x) for x in icon(W, H))+b'\x0c'+pal)
