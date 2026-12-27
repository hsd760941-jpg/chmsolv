#!/usr/bin/env python3
"""
Visual preview generator & layout width auditor for CHMSOLV (fx-CG50, 396x224).
Reuses src/font_ar.h parser and Arabic shaping/BiDi renderer from arnotes tests.
"""

from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent
ARNOTES_TESTS = Path(r"C:\Users\AG\.gemini\antigravity\scratch\arnotes\tests")
sys.path.insert(0, str(ARNOTES_TESTS))

import test_logic as tl

FONT_H = ROOT / "src" / "font_ar.h"
FORMULAS_C = ROOT / "src" / "formulas.c"
OUT_MENU = ROOT / "tests" / "preview_menu.png"
OUT_PH = ROOT / "tests" / "preview_solver_ph.png"
OUT_5V = ROOT / "tests" / "preview_solver_5vars.png"

c_rgb = tl.c_rgb
COL_BG           = c_rgb(2, 3, 5)
COL_BG_BAR       = c_rgb(4, 6, 10)
COL_HDR_TEAL     = c_rgb(2, 13, 19)
COL_HDR_BORDER   = c_rgb(6, 22, 27)
COL_SEL_GREEN    = c_rgb(3, 13, 8)
COL_SEL_BORDER   = c_rgb(6, 28, 16)
COL_EQ_BG        = c_rgb(2, 7, 13)
COL_EQ_BORDER    = c_rgb(6, 22, 28)
COL_EQ_TEXT      = c_rgb(10, 29, 31)
COL_RES_BG       = c_rgb(2, 11, 6)
COL_RES_BORDER   = c_rgb(6, 28, 15)
COL_RES_TEXT     = c_rgb(14, 31, 22)
COL_INPUT_BG     = c_rgb(3, 5, 9)
COL_INPUT_ACT    = c_rgb(4, 10, 16)
COL_INPUT_BORDER = c_rgb(9, 13, 19)
COL_INPUT_FOCUS  = c_rgb(10, 26, 30)
COL_BORDER       = c_rgb(9, 12, 17)
COL_TEXT         = c_rgb(30, 30, 31)
COL_TEXT_DIM     = c_rgb(17, 19, 23)
COL_GOLD         = c_rgb(31, 25, 8)
COL_CYAN         = c_rgb(10, 28, 30)


def draw_box(cv, x0, y0, x1, y1, fill, bdr):
    cv.rect(x0, y0, x1, y1, fill)
    cv.rect(x0, y0, x1, y0, bdr)
    cv.rect(x0, y1, x1, y1, bdr)
    cv.rect(x0, y0, x0, y1, bdr)
    cv.rect(x1, y0, x1, y1, bdr)


def draw_header(cv, ar_title, left_ascii, glyphs, fb):
    cv.rect(0, 0, 395, 20, COL_HDR_TEAL)
    cv.rect(0, 20, 395, 20, COL_HDR_BORDER)
    lw = cv.draw_ascii(8, 2, left_ascii, COL_CYAN, glyphs, fb) + 6
    cv.draw_text_box(lw, 388, 2, ar_title, COL_TEXT, glyphs, fb, 0, 20, 2)


def draw_fkeybar(cv, labels, glyphs, fb):
    y0 = 206
    cw = 396 // 6
    cv.rect(0, y0, 395, 223, COL_BG_BAR)
    cv.rect(0, y0, 395, y0, COL_BORDER)
    for i, lbl in enumerate(labels):
        x0 = i * cw
        x1 = 395 if i == 5 else (x0 + cw - 1)
        if i > 0:
            cv.rect(x0, y0 + 2, x0, 222, COL_BORDER)
        if lbl:
            lw = cv.measure_ascii(lbl, glyphs, fb)
            cv.draw_ascii(x0 + (x1 - x0 + 1 - lw) // 2, y0 + 1, lbl, COL_RES_TEXT if i == 5 else COL_TEXT, glyphs, fb)


def parse_formulas():
    txt = FORMULAS_C.read_text(encoding="utf-8")
    pat = re.compile(
        r'\{\s*(\d+),\s*"([^"]+)",\s*"([^"]+)",\s*"([^"]+)",\s*"([^"]+)",\s*(\d+),\s*\{(.*?)\}\s*\}',
        re.S,
    )
    items = []
    for m in pat.finditer(txt):
        fid, chap, name, eq, seq, vcnt, vblk = m.groups()
        vlist = re.findall(r'\{\s*"([^"]+)",\s*"([^"]+)",\s*"([^"]+)"\s*\}', vblk)
        assert len(vlist) == int(vcnt)
        items.append((int(fid), chap, name, eq, seq, vlist))
    return items


def render_solver(formula, vals, solved_idx, extra, out_path, glyphs, fb):
    fid, chap, name, eq, seq, vlist = formula
    is_5 = len(vlist) >= 5
    start_y = 46 if is_5 else 47
    row_h = 21 if is_5 else 24
    res_top = 154 if is_5 else 148
    box_h = 18 if is_5 else 20

    cv = tl.Canvas(396, 224, COL_BG)
    draw_header(cv, f"[{chap}] {name}", f"#{fid+1}/10", glyphs, fb)
    draw_box(cv, 8, 24, 388, 43, COL_EQ_BG, COL_EQ_BORDER)
    eq_w = cv.measure_ascii(eq, glyphs, fb)
    cv.draw_ascii((396 - eq_w) // 2, 26, eq, COL_EQ_TEXT, glyphs, fb)

    y = start_y
    for i, (ar_lbl, sym, unit) in enumerate(vlist):
        active = (i == solved_idx)
        solved = (i == solved_idx)
        if active:
            cv.rect(4, y, 391, y + row_h - 2, c_rgb(4, 8, 13))
        cv.draw_ascii(7, y + (2 if is_5 else 3), unit, COL_TEXT_DIM, glyphs, fb)
        draw_box(cv, 58, y + 1, 200, y + box_h,
                 COL_INPUT_ACT if active else COL_INPUT_BG,
                 COL_SEL_BORDER if solved else COL_INPUT_BORDER)
        cv.draw_ascii(64, y + (2 if is_5 else 3), vals[i], COL_RES_TEXT if solved else COL_TEXT, glyphs, fb)
        cv.draw_ascii(205, y + (2 if is_5 else 3), sym, COL_GOLD if active else COL_CYAN, glyphs, fb)
        cv.draw_text_box(252, 388, y + (1 if is_5 else 2), ar_lbl,
                         COL_TEXT if active else COL_TEXT_DIM, glyphs, fb, 0, 224, 2)
        y += row_h

    draw_box(cv, 8, res_top, 388, 201, COL_RES_BG, COL_RES_BORDER)
    sv_ar, sv_sym, sv_unit = vlist[solved_idx]
    top_ar = f"النتيجة: {sv_ar} ({extra})" if extra else f"النتيجة: {sv_ar}"
    cv.draw_text_box(16, 380, res_top + 4, top_ar, COL_RES_TEXT, glyphs, fb, res_top, 201, 2)
    ans = f"{sv_sym} = {vals[solved_idx]} {sv_unit}"
    aw = cv.measure_ascii(ans, glyphs, fb)
    cv.draw_ascii((396 - aw) // 2, res_top + (24 if is_5 else 27), ans, COL_TEXT, glyphs, fb)
    draw_fkeybar(cv, ["Clr", "(-)", "E", "", "Menu", "SOLVE"], glyphs, fb)
    cv.save_png(out_path)


def main() -> int:
    glyphs, fb = tl.parse_font_header(FONT_H)
    formulas = parse_formulas()
    assert len(formulas) == 10

    # Layout width audit across all 10 formulas
    for fid, chap, name, eq, seq, vlist in formulas:
        eq_w = sum(glyphs.get(ord(c), fb)[0] for c in seq)
        ar_w = sum(glyphs.get(c, fb)[0] for c in tl.shape_line(f"[{chap}] {name}"))
        avail = (396 - 8) - (12 + eq_w)
        if ar_w > avail:
            print(f"WARN menu overflow F{fid+1}: ar={ar_w} > avail={avail} ({seq} | {name})")
        for ar_lbl, sym, unit in vlist:
            uw = sum(glyphs.get(ord(c), fb)[0] for c in unit)
            sw = sum(glyphs.get(ord(c), fb)[0] for c in sym)
            aw = sum(glyphs.get(c, fb)[0] for c in tl.shape_line(ar_lbl))
            if uw > 50: print(f"WARN wide unit F{fid+1}: {unit} ({uw}px)")
            if sw > 44: print(f"WARN wide sym F{fid+1}: {sym} ({sw}px)")
            if aw > (396 - 8) - 252: print(f"WARN wide label F{fid+1}: {ar_lbl} ({aw}px)")

    # Menu preview
    cv = tl.Canvas(396, 224, COL_BG)
    sel = 6
    draw_header(cv, "قوانين كيمياء 3", f"{sel+1}/10", glyphs, fb)
    for r, (fid, chap, name, eq, seq, _) in enumerate(formulas):
        y = 23 + r * 18
        is_sel = (r == sel)
        if is_sel:
            cv.rect(0, y, 395, y + 17, COL_SEL_GREEN)
            cv.rect(393, y + 1, 395, y + 16, COL_SEL_BORDER)
        cv.draw_ascii(6, y + 1, seq, COL_RES_TEXT if is_sel else COL_TEXT_DIM, glyphs, fb)
        eq_w = cv.measure_ascii(seq, glyphs, fb)
        cv.draw_text_box(12 + eq_w, 388, y + 1, f"[{chap}] {name}",
                         COL_RES_TEXT if is_sel else COL_TEXT, glyphs, fb, 23, 203, 2)
    draw_fkeybar(cv, ["Top", "End", "", "", "", "Open"], glyphs, fb)
    cv.save_png(OUT_MENU)

    render_solver(formulas[6], ["9", "1E-9"], 0, "قاعدي", OUT_PH, glyphs, fb)
    render_solver(formulas[8], ["4", "1", "3", "-2", "-2"], 0, "", OUT_5V, glyphs, fb)
    print(f"Saved {OUT_MENU}, {OUT_PH}, and {OUT_5V}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
