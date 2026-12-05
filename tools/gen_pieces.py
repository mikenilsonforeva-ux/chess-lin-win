#!/usr/bin/env python3
"""Генератор SVG-наборов фигур (оригинальные силуэты, лицензия проекта).

Создаёт resources/pieces/<set>/<w|b><K|Q|R|B|N|P>.svg для наборов classic, minimalist, merida
и перезаписывает resources/pieces.qrc. Запуск: python3 tools/gen_pieces.py
"""
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "resources")

# Силуэты в системе координат 45x45. Каждый элемент: (тег, атрибуты, часть) — часть "body"|"detail".
BASE = '<rect x="11" y="36" width="23" height="4" rx="1.5"/>'
SHAPES = {
    "P": [BASE, '<circle cx="22.5" cy="12.5" r="5.5"/>',
          '<path d="M15.5 36 C15.5 28 19 25 20 19.5 h5 c1 5.5 4.5 8.5 4.5 16.5 z"/>'],
    "R": [BASE, '<path d="M12.5 9 h5 v3 h3 v-3 h4 v3 h3 v-3 h5 v9 l-3.5 3 v11 l3.5 3.5 v1.5 h-21 v-1.5 l3.5 -3.5 v-11 l-3.5 -3 z"/>'],
    "N": [BASE, '<path d="M13 36 C13 28 16 24.5 20.5 21 C17 21 14.5 23.5 11 25.5 L9.5 21.5 C12 17.5 15 14 17 10.5 L19.5 7 L21.5 10.5 C29 10.5 34.5 16.5 34.5 27 L34.5 36 z"/>',
          '<circle cx="19" cy="15" r="1.4" fill="@D@" stroke="none"/>'],
    "B": [BASE, '<circle cx="22.5" cy="7" r="2.6"/>',
          '<path d="M22.5 9.5 C29 14 30 20 25.5 24.5 C28.5 27 29.5 31 29 36 h-13 c-.5 -5 .5 -9 3.5 -11.5 C15 20 16 14 22.5 9.5 z"/>',
          '<path d="M22.5 14 v6 M19.5 17 h6" fill="none" stroke="@D@" stroke-width="1.4" stroke-linecap="round"/>'],
    "Q": [BASE, '<path d="M11.5 35.5 L8.5 14 L16.5 24 L19 10.5 L22.5 23 L26 10.5 L28.5 24 L36.5 14 L33.5 35.5 z"/>',
          '<circle cx="8.5" cy="12.5" r="2.4"/><circle cx="19" cy="9" r="2.4"/><circle cx="26" cy="9" r="2.4"/><circle cx="36.5" cy="12.5" r="2.4"/>'],
    "K": [BASE, '<path d="M13.5 35.5 C13.5 27 17.5 23 22.5 23 C27.5 23 31.5 27 31.5 35.5 z"/>',
          '<rect x="21" y="3.5" width="3" height="10" rx=".6"/><rect x="17.5" y="6.5" width="10" height="3" rx=".6"/>',
          '<ellipse cx="22.5" cy="19.5" rx="7" ry="4.5"/>'],
}

MINIMAL = {  # плоские геометрические фигуры
    "P": '<circle cx="22.5" cy="15" r="6"/><path d="M14 37 L22.5 22 L31 37 z"/>',
    "R": '<rect x="13" y="9" width="19" height="6"/><rect x="16" y="15" width="13" height="16"/><rect x="11" y="31" width="23" height="6"/>',
    "N": '<path d="M12 37 L16 20 L11 22 L22 8 C31 9 35 18 34 37 z"/>',
    "B": '<path d="M22.5 6 L31 24 L22.5 37 L14 24 z"/><rect x="11" y="37" width="23" height="3"/>',
    "Q": '<path d="M10 37 L10 13 L17 24 L22.5 9 L28 24 L35 13 L35 37 z"/>',
    "K": '<rect x="20.5" y="4" width="4" height="12"/><rect x="16.5" y="8" width="12" height="4"/><path d="M12 37 L14 18 H31 L33 37 z"/>',
}

STYLES = {
    "classic":    {"w": ("#f7f3e8", "#222222"), "b": ("#3a3a3a", "#111111"), "sw": 1.5},
    "merida":     {"w": ("#fbe9b7", "#5a3a12"), "b": ("#6b4a2b", "#2a1606"), "sw": 2.0},
    "minimalist": {"w": ("#ffffff", "#444444"), "b": ("#2b2f36", "#2b2f36"), "sw": 1.2},
}

def svg(set_name, color, letter):
    fill, stroke = STYLES[set_name][color]
    sw = STYLES[set_name]["sw"]
    detail = "#222222" if color == "w" else "#f0f0f0"
    if set_name == "minimalist":
        body = MINIMAL[letter]
        extra = ""
    else:
        body = "".join(SHAPES[letter]).replace("@D@", detail)
        extra = ""

    deco = ""
    if set_name == "merida":
        deco = f'<g fill="none" stroke="{stroke}" stroke-width="0.6" opacity="0.5"><path d="M13 37.5 h19"/></g>'
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 45 45" width="45" height="45">'
            f'<g fill="{fill}" stroke="{stroke}" stroke-width="{sw}" stroke-linejoin="round">{body}</g>{deco}</svg>\n')

def main():
    qrc_only = "--qrc-only" in sys.argv
    files = []
    for s in STYLES:
        d = os.path.join(ROOT, "pieces", s)
        os.makedirs(d, exist_ok=True)
        if qrc_only:
            continue
        for c in "wb":
            for l in "KQRBNP":
                name = f"{c}{l}.svg"
                with open(os.path.join(d, name), "w", encoding="utf-8") as f:
                    f.write(svg(s, c, l))
    # В qrc попадают все наборы из resources/pieces (в т.ч. растровые, нарезанные slice_pieces.py).
    pdir = os.path.join(ROOT, "pieces")
    for set_name in sorted(os.listdir(pdir)):
        for fn in sorted(os.listdir(os.path.join(pdir, set_name))):
            if fn.endswith(".svg"):
                files.append(f"pieces/{set_name}/{fn}")
    # Дополнительный qrc, подключаемый из app.qrc нельзя; поэтому пишем список для app.qrc.
    qrc = ['<RCC>', '    <qresource prefix="/">']
    qrc += [f"        <file>{f}</file>" for f in files]
    qrc += ["        <file>icons/app.svg</file>", "    </qresource>",
            "    <!-- Локализация (:/i18n/chess_*.qm) добавляется автоматически",
            "         командой qt_add_translations() в CMakeLists.txt. -->", "</RCC>", ""]
    with open(os.path.join(ROOT, "app.qrc"), "w", encoding="utf-8") as f:
        f.write("\n".join(qrc))
    print(len(files), "pieces written")

main()
