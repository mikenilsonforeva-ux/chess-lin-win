#!/usr/bin/env python3
"""Нарезает растровый лист фигур (2 ряда × 6: белые K Q R B N P, чёрные K Q R B N P, прозрачный фон)
в набор SVG resources/pieces/<имя>/<wK..bP>.svg. Каждый PNG (256×256) встраивается в SVG как
data-URI, поэтому остальной код работает с набором так же, как с векторными.

Единый масштаб для всех фигур (сохраняется их относительная высота), общая «земля» внизу.
Запуск: python3 tools/slice_pieces.py [лист.png] [имя_набора]
После запуска выполните python3 tools/gen_pieces.py --qrc-only (обновит resources/app.qrc)."""
import base64
import io
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.abspath(__file__))
SRC = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "assets", "glossy_sheet.png")
NAME = sys.argv[2] if len(sys.argv) > 2 else "glossy"
OUT = os.path.join(ROOT, "..", "resources", "pieces", NAME)
CELL = 256          # размер PNG фигуры
FILL = 0.94         # высота самой высокой фигуры относительно клетки
LETTERS = "KQRBNP"

def runs(mask, gap=5):
    idx = np.where(mask)[0]
    out, s, p = [], idx[0], idx[0]
    for i in idx[1:]:
        if i - p > gap:
            out.append((s, p)); s = i
        p = i
    out.append((s, p))
    return out

img = Image.open(SRC).convert("RGBA")
alpha = np.array(img)[:, :, 3]
rows = runs((alpha > 40).any(axis=1))
assert len(rows) == 2, f"ожидалось 2 ряда фигур, найдено {len(rows)}"
crops = []
for color, (y0, y1) in zip("wb", rows):
    cols = runs((alpha[y0:y1 + 1] > 40).any(axis=0))
    assert len(cols) == 6, f"ожидалось 6 фигур в ряду {color}, найдено {len(cols)}"
    for letter, (x0, x1) in zip(LETTERS, cols):
        # Берём чуть шире рамки, чтобы не срезать мягкую обводку/тень.
        box = (max(0, x0 - 6), max(0, y0 - 6), min(img.width, x1 + 7), min(img.height, y1 + 7))
        crops.append((color + letter, img.crop(box)))

tallest = max(c.height for _, c in crops)
scale = CELL * FILL / tallest
os.makedirs(OUT, exist_ok=True)
for name, c in crops:
    w, h = max(1, round(c.width * scale)), max(1, round(c.height * scale))
    if w > CELL:  # на случай очень широкой фигуры
        h = round(h * CELL / w); w = CELL
    c = c.resize((w, h), Image.LANCZOS)
    canvas = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    canvas.paste(c, ((CELL - w) // 2, CELL - h - round(CELL * 0.03)), c)
    buf = io.BytesIO()
    canvas.save(buf, "PNG", optimize=True)
    b64 = base64.b64encode(buf.getvalue()).decode("ascii")
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
           'viewBox="0 0 45 45" width="45" height="45">'
           f'<image x="0" y="0" width="45" height="45" xlink:href="data:image/png;base64,{b64}" '
           f'href="data:image/png;base64,{b64}"/></svg>\n')
    with open(os.path.join(OUT, name + ".svg"), "w", encoding="utf-8") as f:
        f.write(svg)
print(f"{len(crops)} фигур -> {os.path.normpath(OUT)}")
