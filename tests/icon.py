# SPDX-License-Identifier: GPL-3.0-or-later
# Draws colleen/icon.png (960 x 540): the start screen's rainbow symbol and name, from logo.h.
import re
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent.parent / "colleen"
text = (HERE / "logo.h").read_text()


def numbers(name):
    body = text[text.index(name):]
    body = body[body.index("= {") + 2:body.index("};")]
    body = re.sub(r"/\*.*?\*/", "", body, flags=re.S)
    return body


def define(name):
    return int(re.search(r"#define %s (\d+)" % name, text).group(1))


W, H, COLS, NW, NH = (define(n) for n in ("LOGO_W", "LOGO_H", "LOGO_COLS", "NAME_W", "NAME_H"))
leg = [int(v, 0) for v in re.findall(r"0x[0-9a-fA-F]+|\d+", numbers("LOGO_LEG["))]
leg = [leg[i:i + 3] for i in range(0, len(leg), 3)]
col = numbers("LOGO_COL[")
if "RGB(" in col:
    col = [tuple(map(int, c)) for c in re.findall(r"RGB\((\d+), *(\d+), *(\d+)\)", col)]
else:
    col = [int(v, 0) for v in re.findall(r"0x[0-9a-fA-F]+|\d+", col)]
    col = [((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31) for c in col]
name = [int(v, 0) for v in re.findall(r"0x[0-9a-fA-F]+|\d+", numbers("LOGO_NAME["))]
assert len(col) == COLS and len(name) == NH * 12

S = 3
im = Image.new("RGB", (960, 540), (12, 9, 9))
top, step = 40, 0
for y in range(H * S):
    line = y / S
    while step + 1 < len(leg) and leg[step + 1][0] <= line:
        step += 1
    a, b = leg[step][1] * S, leg[step][2] * S
    c = col[int(line) % COLS]
    im.paste(c, (480 - a, top + y, 480 - b, top + y + 1))
    im.paste(c, (480 + b, top + y, 480 + a, top + y + 1))
    im.paste(c, (480 - 8 * S, top + y, 480 + 8 * S, top + y + 1))
for j in range(NH):
    for i in range(NW):
        if name[j * 12 + (i >> 3)] >> (7 - (i & 7)) & 1:
            x, y = 480 - NW * 5 // 2 + 5 * i, 400 + 5 * j
            im.paste((255, 255, 255), (x, y, x + 5, y + 5))
im.save(HERE / "icon.png", optimize=True)
