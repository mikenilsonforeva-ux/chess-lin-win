#!/usr/bin/env python3
"""Проверка полноты переводов: каждая строка tr("...") / translate("ctx", "...") из src/
должна быть в chess_ru.ts и chess_en.ts (контекст = chess::<ИмяФайла>), а в русском —
переведена (не пусто, не unfinished). Выход 0 — всё в порядке. Запуск: tools/check_translations.py"""
import re
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STR = r'"((?:[^"\\]|\\.)*)"'

def unescape(s):
    return s.replace('\\"', '"').replace("\\n", "\n").replace("\\t", "\t").replace("\\\\", "\\")

def collect_sources():
    found = {}  # (ctx, text) -> файл
    for f in sorted((ROOT / "src").rglob("*.cpp")):
        text = f.read_text(encoding="utf-8")
        ctx = "chess::" + f.stem
        for m in re.finditer(r'(?<![\w:])tr\(\s*' + STR, text):
            found.setdefault((ctx, unescape(m.group(1))), f.name)
        for m in re.finditer(r'translate\(\s*"([^"]+)"\s*,\s*' + STR, text):
            found.setdefault((m.group(1), unescape(m.group(2))), f.name)
    return found

def load_ts(path):
    out = {}
    for c in ET.parse(path).getroot().findall("context"):
        name = c.findtext("name")
        for m in c.findall("message"):
            tr = m.find("translation")
            out[(name, m.findtext("source"))] = (tr.text or "", tr.get("type") if tr is not None else None)
    return out

def main():
    src = collect_sources()
    bad = 0
    for lang in ("ru", "en"):
        ts = load_ts(ROOT / "src" / "i18n" / f"chess_{lang}.ts")
        for key, fname in sorted(src.items()):
            if key not in ts:
                print(f"[{lang}] нет в .ts: {key[0]} | {key[1]!r}  ({fname})")
                bad += 1
            elif lang == "ru" and (not ts[key][0].strip() or ts[key][1] == "unfinished"):
                print(f"[ru] не переведено: {key[0]} | {key[1]!r}")
                bad += 1
    print(f"Проверено строк: {len(src)}; проблем: {bad}")
    return 1 if bad else 0

sys.exit(main())
