#!/usr/bin/env python3
"""Carlito（SIL OFL 1.1）から、FT813用のL4ビットマップ字形を作る。
使い方: python3 gen_fonts.py > ../core/font_data.cpp"""
import math
import sys
from PIL import Image, ImageDraw, ImageFont
C = "/usr/share/fonts/truetype/crosextra/Carlito-%s.ttf"
DIG = "0123456789"
UP = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
DEG = "\x7f"  # 度記号は0x7Fに置く
FONTS = [  # 名前, 太さ, px, 使う字
    ("SCALE14", "Regular", 16, DIG),
    ("LABEL16", "Regular", 18, "".join(map(chr, range(33, 127))) + DEG),
    ("LABEL18", "Regular", 18, "x10 r/min"),
    ("ICON", "", 44, "PFOBN<>WV"),             # ランプの絵。点火、給油、オイル、ハイビーム、ニュートラル、ウインカー、水温、電圧
    # ここから下は、にじみ用の字形も作る
    ("RPM45", "Bold", 51, DIG + "-:."),
    ("VAL46", "Bold", 52, DIG + ".-"),
    ("VAL36", "Bold", 41, DIG + ":-" + UP + DEG + "."),
    ("VAL28", "Bold", 32, DIG + ":-C" + DEG + UP + ".km/hs"),
    ("GEAR", "Bold", 96, DIG[1:7] + "-"),
    ("SPEED", "Bold", 144, DIG + "-"),
    ("SPORT", "Bold", 342, DIG[1:7] + "-N"),   # スポーツの大きいギア
]
# Carlitoの数字は6と8だけ背が高いので、全部7と同じ高さに揃える
def digit(px, c, wt):
    K = 8
    big = ImageFont.truetype(C % wt, px * K)
    top, box = -ImageFont.truetype(C % wt, px).getbbox("7", anchor="ls")[1], big.getbbox(c, anchor="ls")
    pad = 2 * K
    wide = math.ceil((box[2] + pad) / K) * K
    im = Image.new("L", (wide + pad, box[3] - box[1]))
    ImageDraw.Draw(im).text((pad, -box[1]), c, font=big, fill=255, anchor="ls")
    im = im.resize((im.width, top * K), Image.LANCZOS)
    return im.resize((im.width // K, top), Image.BOX), pad // K, top
def draw_char(size, at, c, f, px, wt):
    im = Image.new("L", size)
    if c in DIG:
        g, dx, top = digit(px, c, wt)
        im.paste(g, (at[0] - dx, at[1] - top))
    elif c == "N" and px > 300:                                    # 大きいNは、画像を小さくするため数字の幅まで縮める
        b, w = f.getbbox("N", anchor="ls"), round(f.getlength("4"))
        g = Image.new("L", (b[2] - b[0], -b[1])); ImageDraw.Draw(g).text((-b[0], -b[1]), "N", font=f, fill=255, anchor="ls")
        top = digit(px, "7", wt)[2]
        im.paste(g.resize((w - 16, top), Image.LANCZOS), (at[0] + 8, at[1] - top))
    else: ImageDraw.Draw(im).text(at, "°" if c == DEG else c, font=f, fill=255, anchor="ls")
    return im
def icon(c):
    K, N = 8, 44
    im = Image.new("L", (N * K, N * K)); d = ImageDraw.Draw(im)
    s = lambda pts: [(x * K, y * K) for x, y in pts]
    rect = lambda x, y, w, h, v=255: d.rectangle((x * K, y * K, (x + w) * K - 1, (y + h) * K - 1), fill=v)
    line = lambda pts, w: (d.line(s(pts), fill=255, width=round(w * K), joint="curve"), [d.ellipse(((x - w / 2) * K, (y - w / 2) * K, (x + w / 2) * K, (y + w / 2) * K), fill=255) for x, y in pts])
    if c == "P":
        for r in ((19.5, 1, 5, 4), (16.5, 6, 11, 3), (18, 9, 8, 1.5), (16.5, 10.5, 11, 3), (18, 13.5, 8, 1.5), (16.5, 15, 11, 3), (11.5, 19.5, 21, 7.5),
                  (15.5, 28.5, 13, 2.8), (15.5, 32.3, 13, 2.8), (20.5, 36, 3, 3), (26, 36, 2.5, 7), (19.5, 41, 9, 2)): rect(*r)
    elif c == "F":
        rect(8, 5, 19, 32); rect(5, 37, 25, 3); rect(11.5, 9, 12, 9, 0)
        line([(27, 22), (31.5, 22), (31.5, 32), (34, 34.5), (37, 32), (37, 15), (31, 9)], 2.4)
    elif c == "O":
        d.polygon(s([(10, 20), (27, 20), (32, 24), (41, 17), (42.5, 19), (31.5, 34), (10, 34)]), fill=255)
        rect(15, 15.5, 6, 5); rect(12, 13, 12, 3)
        line([(10, 23), (3.5, 20.5), (5, 28), (10, 30)], 2.2)
        d.polygon(s([(41, 23), (43.2, 28), (38.8, 28)]), fill=255); d.ellipse((38.7 * K, 26.4 * K, 43.3 * K, 31 * K), fill=255)
    elif c == "B":
        d.chord((8 * K, 7 * K, 42 * K, 37 * K), 270, 90, fill=255); rect(22, 7, 3.2, 30)
        for y in (8.5, 15.2, 22, 28.8, 35.5): line([(3, y), (17.5, y)], 2.4)
    elif c == "W":                                                 # 温度計と波
        line([(20, 5), (20, 25)], 5.2); d.ellipse((14 * K, 22 * K, 26 * K, 34 * K), fill=255)
        for y in (7, 13, 19): rect(23.5, y, 7, 2.6)
        for x0, x1 in ((3, 12), (28, 41)): line([(x0 + (x1 - x0) * i / 12, 30 + 1.6 * math.sin(i / 12 * 2 * math.pi)) for i in range(13)], 2.6)
        line([(3 + 38 * i / 40, 39 + 1.6 * math.sin(i / 40 * 6 * math.pi)) for i in range(41)], 2.6)
    elif c == "V":                                                 # 電池
        rect(3, 12, 38, 26); rect(6.2, 15.2, 31.6, 19.6, 0); rect(8, 7.5, 8, 4.5); rect(28, 7.5, 8, 4.5)
        rect(9.5, 23.6, 9, 2.8); rect(25.5, 23.6, 9, 2.8); rect(28.6, 20.5, 2.8, 9)
    elif c == "N":
        f = ImageFont.truetype(C % "Bold", 50 * K); b = f.getbbox("N", anchor="ls")
        d.text((22 * K - (b[0] + b[2]) / 2, 22 * K - (b[1] + b[3]) / 2), "N", font=f, fill=255, anchor="ls")
    else:
        p = [(3, 22), (21, 6), (21, 15), (41, 15), (41, 29), (21, 29), (21, 38)]
        d.polygon(s(p if c == "<" else [(44 - x, y) for x, y in p]), fill=255)
    return im.resize((N, N), Image.BOX)
blob, meta = bytearray(), []
for name, wt, px, chars in FONTS:
    f = ImageFont.truetype(C % (wt or "Bold"), px)
    chars = "".join(dict.fromkeys(c for c in chars if c != " "))
    src = lambda c: "°" if c == DEG else c
    boxes = [f.getbbox("4" if name == "SPORT" and c == "N" else src(c), anchor="ls") for c in chars]
    x0, y0 = min(b[0] for b in boxes), min(b[1] for b in boxes)
    x1, y1 = max(b[2] for b in boxes), max(b[3] for b in boxes)
    if name == "ICON": x0, y0, x1, y1 = 0, -44, 44, 0
    w, h = x1 - x0, y1 - y0
    w += w & 1
    tops = set()
    assert len(chars) <= 128 and w < 512 and h < 512
    while len(blob) % 4: blob.append(0)
    addr = len(blob)
    cmap, adv = [255] * 96, [0] * 96
    adv[0] = round(f.getlength(" ") * 16)
    for i, c in enumerate(chars):
        im = icon(c) if name == "ICON" else draw_char((w, h), (-x0, -y0), c, f, px, wt)
        if c in DIG and name != "ICON": tops.add(im.point(lambda v: 255 * (v > 100)).getbbox()[1::2])
        p = im.tobytes()
        for k in range(0, len(p), 2):
            blob.append(((p[k] + 8) // 17) << 4 | (p[k + 1] + 8) // 17)
        cmap[ord(c) - 32], adv[ord(c) - 32] = i, 44 * 16 if name == "ICON" else round(f.getlength("4" if name == "SPORT" and c == "N" else src(c)) * 16)
    assert len(tops) <= 1, (name, tops)                               # 数字の上端と下端が全部同じ
    meta.append((name, addr, w, h, x0, y0, cmap, adv))
# ここから、白い部分のにじみ。ぼかしたL8画像を1/2の大きさで持ち、実機では2倍に引き伸ばす
from PIL import ImageChops, ImageFilter
def add_half(im, gain):                                              # 1つ飛ばしに取り出して追加する
    p, W = im.tobytes(), im.width
    for y in range(0, im.height, 2): blob.extend(min(255, round(p[y * W + x] * gain)) for x in range(0, W, 2))
PAD, SIGMA = 8, 2.8
blur = []
for (name, wt, px, chars), (_, _, w, h, x0, y0, _, _) in zip(FONTS, meta):
    if px < 32 or name == "ICON": continue
    f = ImageFont.truetype(C % wt, px)
    while len(blob) % 4: blob.append(0)
    W, H = w + 2 * PAD, h + 2 * PAD + h % 2
    blur.append((name, len(blob), W // 2, H // 2))
    for c in "".join(dict.fromkeys(c for c in chars if c != " ")):
        im = draw_char((W, H), (PAD - x0, PAD - y0), c, f, px, wt)
        add_half(im.filter(ImageFilter.GaussianBlur(SIGMA)), 0.34)
# 文字盤（白い目盛りと数字、にじみ込み）は、まるごと1枚のL8画像にする。線で描くより命令がずっと少ない
# 最大13000、レッド12000に合わせてある。facesは アドレス, 幅, 高さ, 中心x, 中心y
S, faces = 4, []
MAX, KNEE, KNEE_DEG, SPREAD = 13000, 4000, 30, 1 / 6                       # 4000までを30度に詰め、上を広げる。scene.cppのrpm_angleと同じ
def angle(rpm):
    u = (rpm - KNEE) / (MAX - KNEE)
    return math.radians(225 - (KNEE_DEG * rpm / KNEE if u < 0 else KNEE_DEG + (270 - KNEE_DEG) * ((1 - SPREAD) * u + SPREAD * u * u)))
for px, rn, dy, FW, FH, ox, oy, R, MAJOR, HALF, THIN in (            # ふつうの表示、走行中用（大きく、下は画面の外へ）
        (35, 165, 11, 448, 392, 224, 224.5, 215, (191, 215, 4.9), (194, 205, 3.8), (209, 215, 1.6)),
        (47, 200, 15, 540, 463, 270, 270.0, 262, (233, 262, 5.8), (236, 249, 4.5), (254.5, 262, 1.8))):
    while len(blob) % 4: blob.append(0)
    faces.append((len(blob), FW, FH, ox, oy))
    big, im = Image.new("L", (FW * S, FH * S)), Image.new("L", (FW, FH))
    pos = lambda r, a: ((ox + 0.5 + r * math.cos(a)) * S, (oy + 0.5 - r * math.sin(a)) * S)
    for rpm in range(0, MAX + 1, 50):                                  # 細かい目盛りは4000まで500、10000まで100、その上は50回転ごと
        a, fine = angle(rpm), 500 if rpm < 4000 else 100 if rpm < 10000 else 50
        for r0, r1, wd, ok in (MAJOR + (rpm % 1000 == 0 or rpm == MAX,), HALF + (rpm % 1000 == 500 and KNEE < rpm < MAX,), THIN + (rpm % 1000 and rpm % fine == 0 and rpm <= 11500,)):
            if not ok: continue
            (xa, ya), (xb, yb), ux, uy = pos(r0, a), pos(r1, a), math.sin(a) * wd / 2 * S, math.cos(a) * wd / 2 * S
            ImageDraw.Draw(big).polygon([(xa - ux, ya - uy), (xb - ux, yb - uy), (xb + ux, yb + uy), (xa + ux, ya + uy)], fill=255)
    f = ImageFont.truetype(C % "Bold", px)
    for i in range(MAX // 1000 + 1):
        if i in (1, 3): continue                                     # 詰めた所は0、2、4だけ
        a = angle(i * 1000)
        ImageDraw.Draw(im).text((ox + rn * math.cos(a) - f.getlength(str(i)) / 2, round(oy - rn * math.sin(a) + dy)), str(i), font=f, fill=255, anchor="ls")
    im = ImageChops.lighter(im, big.resize((FW, FH), Image.BOX))
    blob.extend(ImageChops.screen(im, im.filter(ImageFilter.GaussianBlur(SIGMA)).point(lambda v: round(v * 0.37))).tobytes())
# スポーツの水平タコの、帯の上と下の線と目盛り（上、下の2枚）。幅の配分は文字盤と同じ。色は描く時に3つに塗り分ける
while len(blob) % 4: blob.append(0)
FW, FH, X0, X1 = 800, 14, 2, 798
faces.append((len(blob), FW, FH, 0, 0))
big = Image.new("L", (FW * S, FH * S))
rect = lambda x, y, w, h: ImageDraw.Draw(big).rectangle((x * S, y * S, (x + w) * S - 1, (y + h) * S - 1), fill=255)
rect(X0, 4, X1 - X0, 3)
for rpm in range(0, MAX + 1, 100):
    x = X0 + (X1 - X0) * (225 - math.degrees(angle(rpm))) / 270
    ln, wd = (6, 3.0) if rpm % 1000 == 0 else (4, 2.0) if rpm % 500 == 0 else (2, 1.0)
    if rpm >= KNEE or rpm % 500 == 0: rect(min(max(x - wd / 2, X0), X1 - wd), 7, wd, ln)
im = big.resize((FW, FH), Image.BOX)
im = ImageChops.screen(im, im.filter(ImageFilter.GaussianBlur(SIGMA)).point(lambda v: round(v * 0.37)))
for cell in (im, im.transpose(Image.FLIP_TOP_BOTTOM)): blob.extend(cell.tobytes())
o = sys.stdout.write
o("// 自動生成: tools/gen_fonts.py  字形の元: Carlito (SIL Open Font License 1.1)\n#include \"font_data.h\"\nnamespace ns1 {\n")
o("const Font kFonts[F_COUNT] = {\n")
for name, addr, w, h, x0, y0, cmap, adv in meta:
    o("  {%d, %d, %d, %d, %d,\n   {%s},\n   {%s}},  // %s\n" % (addr, w, h, x0, y0, ",".join(map(str, cmap)), ",".join(map(str, adv)), name))
o("};\nconst uint32_t kFontBlobSize = %d;\nalignas(4) const uint8_t kFontBlob[%d] = {\n" % (len(blob), len(blob)))
for i in range(0, len(blob), 32): o(",".join(map(str, blob[i:i + 32])) + ",\n")
o("};\n}\n")
open(sys.argv[1], "w").write(
    "// 自動生成: tools/gen_fonts.py\n#pragma once\n#include <stdint.h>\nnamespace ns1 {\nenum FontId : uint8_t { %s, F_COUNT };\n"
    "struct Font { uint32_t addr; uint16_t w, h; int16_t x0, y0; uint8_t cell[96]; uint16_t adv16[96]; };\n"
    "extern const Font kFonts[F_COUNT];\nextern const uint32_t kFontBlobSize;\n// 文字盤の画像: 数字一覧とCDI、標準、スポーツ（横の目盛り）。ox, oyは画像の中での文字盤の中心\nstruct Face { uint32_t addr, w, h; float ox, oy; };\nconstexpr Face kFace[3] = {%s};\nextern const uint8_t kFontBlob[];\n"
    "// にじみ用の字形。字の並びはF_RPM45以降の字形と同じで、上下左右にkBlurPadだけ広い\nstruct Blur { uint32_t addr; uint16_t w, h; };\nconstexpr int kBlurPad = %d;\nconstexpr Blur kBlur[] = {%s};\n}\n"
    % (", ".join("F_" + m[0] for m in meta), ", ".join("{%d, %d, %d, %.1ff, %.1ff}" % t for t in faces), PAD, ", ".join("{%d, %d, %d}" % b[1:] for b in blur)))
assert [b[0] for b in blur] == [m[0] for m in meta[4:]]
