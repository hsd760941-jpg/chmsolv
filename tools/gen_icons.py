#!/usr/bin/env python3
"""
Generate 92x64 24-bit RGB PNG menu icons for CHMSOLV (fx-CG50)
with a chemistry Erlenmeyer flask, bubbles, and "CHMSOLV" label
using Python 3 stdlib + Windows GDI (zero third-party dependencies).
"""

import ctypes
from ctypes import wintypes
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parent.parent
ICON_UNS_PATH = ROOT / "assets-cg" / "icon-uns.png"
ICON_SEL_PATH = ROOT / "assets-cg" / "icon-sel.png"


def write_png_rgb(path: Path, width: int, height: int, pixels_rgb: bytearray) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    raw = bytearray()
    stride = width * 3
    for y in range(height):
        raw.append(0)
        raw.extend(pixels_rgb[y * stride : (y + 1) * stride])

    def chunk(ctype: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=9)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b""))


gdi32 = ctypes.WinDLL("gdi32", use_last_error=True)

DIB_RGB_COLORS = 0
BI_RGB = 0
OUT_TT_ONLY_PRECIS = 7
CLIP_DEFAULT_PRECIS = 0
NONANTIALIASED_QUALITY = 3
DEFAULT_CHARSET = 1
DEFAULT_PITCH = 0
FF_DONTCARE = 0
FW_BOLD = 700
TRANSPARENT = 1
TA_LEFT = 0
TA_TOP = 0
ETO_IGNORELANGUAGE = 0x1000


class BITMAPINFOHEADER(ctypes.Structure):
    _fields_ = [
        ("biSize", wintypes.DWORD),
        ("biWidth", ctypes.c_long),
        ("biHeight", ctypes.c_long),
        ("biPlanes", wintypes.WORD),
        ("biBitCount", wintypes.WORD),
        ("biCompression", wintypes.DWORD),
        ("biSizeImage", wintypes.DWORD),
        ("biXPelsPerMeter", ctypes.c_long),
        ("biYPelsPerMeter", ctypes.c_long),
        ("biClrUsed", wintypes.DWORD),
        ("biClrImportant", wintypes.DWORD),
    ]


class BITMAPINFO(ctypes.Structure):
    _fields_ = [
        ("bmiHeader", BITMAPINFOHEADER),
        ("bmiColors", wintypes.DWORD * 3),
    ]


class SIZE(ctypes.Structure):
    _fields_ = [("cx", ctypes.c_long), ("cy", ctypes.c_long)]


class RECT(ctypes.Structure):
    _fields_ = [
        ("left", ctypes.c_long),
        ("top", ctypes.c_long),
        ("right", ctypes.c_long),
        ("bottom", ctypes.c_long),
    ]


gdi32.CreateCompatibleDC.argtypes = [wintypes.HDC]
gdi32.CreateCompatibleDC.restype = wintypes.HDC
gdi32.DeleteDC.argtypes = [wintypes.HDC]
gdi32.DeleteDC.restype = wintypes.BOOL
gdi32.SelectObject.argtypes = [wintypes.HDC, wintypes.HGDIOBJ]
gdi32.SelectObject.restype = wintypes.HGDIOBJ
gdi32.DeleteObject.argtypes = [wintypes.HGDIOBJ]
gdi32.DeleteObject.restype = wintypes.BOOL
gdi32.CreateDIBSection.argtypes = [
    wintypes.HDC, ctypes.POINTER(BITMAPINFO), wintypes.UINT,
    ctypes.POINTER(ctypes.c_void_p), wintypes.HANDLE, wintypes.DWORD,
]
gdi32.CreateDIBSection.restype = wintypes.HBITMAP
gdi32.CreateFontW.argtypes = [
    ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int,
    wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.DWORD,
    wintypes.DWORD, wintypes.DWORD, wintypes.DWORD, wintypes.DWORD,
    wintypes.LPCWSTR,
]
gdi32.CreateFontW.restype = wintypes.HFONT
gdi32.SetTextColor.argtypes = [wintypes.HDC, wintypes.COLORREF]
gdi32.SetTextColor.restype = wintypes.COLORREF
gdi32.SetBkMode.argtypes = [wintypes.HDC, ctypes.c_int]
gdi32.SetBkMode.restype = ctypes.c_int
gdi32.SetTextAlign.argtypes = [wintypes.HDC, wintypes.UINT]
gdi32.SetTextAlign.restype = wintypes.UINT
gdi32.ExtTextOutW.argtypes = [
    wintypes.HDC, ctypes.c_int, ctypes.c_int, wintypes.UINT,
    ctypes.POINTER(RECT), wintypes.LPCWSTR, wintypes.UINT,
    ctypes.POINTER(ctypes.c_int),
]
gdi32.ExtTextOutW.restype = wintypes.BOOL
gdi32.GetTextExtentPoint32W.argtypes = [
    wintypes.HDC, wintypes.LPCWSTR, ctypes.c_int, ctypes.POINTER(SIZE)
]
gdi32.GetTextExtentPoint32W.restype = wintypes.BOOL
gdi32.GdiFlush.argtypes = []
gdi32.GdiFlush.restype = wintypes.BOOL


class GdiCanvas:
    def __init__(self, w: int, h: int):
        self.w = w
        self.h = h
        self.hdc = gdi32.CreateCompatibleDC(None)
        bmi = BITMAPINFO()
        bmi.bmiHeader.biSize = ctypes.sizeof(BITMAPINFOHEADER)
        bmi.bmiHeader.biWidth = w
        bmi.bmiHeader.biHeight = -h
        bmi.bmiHeader.biPlanes = 1
        bmi.bmiHeader.biBitCount = 32
        bmi.bmiHeader.biCompression = BI_RGB
        self.bits_ptr = ctypes.c_void_p()
        self.hbmp = gdi32.CreateDIBSection(
            self.hdc, ctypes.byref(bmi), DIB_RGB_COLORS,
            ctypes.byref(self.bits_ptr), None, 0
        )
        self.old_bmp = gdi32.SelectObject(self.hdc, self.hbmp)
        self.old_font = None
        gdi32.SetBkMode(self.hdc, TRANSPARENT)
        gdi32.SetTextAlign(self.hdc, TA_LEFT | TA_TOP)
        gdi32.SetTextColor(self.hdc, 0x00FFFFFF)
        self.pixels = (ctypes.c_uint32 * (w * h)).from_address(self.bits_ptr.value)

    def select_font(self, face: str, height: int, weight: int = FW_BOLD) -> None:
        hfont = gdi32.CreateFontW(
            height, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
            OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS, NONANTIALIASED_QUALITY,
            DEFAULT_PITCH | FF_DONTCARE, face,
        )
        prev = gdi32.SelectObject(self.hdc, hfont)
        if self.old_font is None:
            self.old_font = prev
        else:
            gdi32.DeleteObject(prev)

    def clear(self) -> None:
        ctypes.memset(self.bits_ptr, 0, self.w * self.h * 4)

    def draw_text(self, x: int, y: int, text: str) -> None:
        gdi32.ExtTextOutW(self.hdc, x, y, ETO_IGNORELANGUAGE, None, text, len(text), None)
        gdi32.GdiFlush()

    def get_ink(self, x: int, y: int) -> bool:
        return (self.pixels[y * self.w + x] & 0x00FFFFFF) != 0

    def close(self) -> None:
        if self.old_font is not None:
            cur = gdi32.SelectObject(self.hdc, self.old_font)
            gdi32.DeleteObject(cur)
        gdi32.SelectObject(self.hdc, self.old_bmp)
        gdi32.DeleteObject(self.hbmp)
        gdi32.DeleteDC(self.hdc)


def render_icon(selected: bool) -> bytearray:
    w, h = 92, 64
    buf = bytearray(w * h * 3)

    if selected:
        bg_top = (10, 56, 68)
        bg_bot = (8, 36, 40)
        border = (72, 240, 212)
        glass = (224, 250, 255)
        glass_fill = (16, 68, 80)
        liq_top = (92, 248, 200)
        liq_bot = (24, 184, 148)
        bubble = (220, 255, 248)
        badge_bg = (22, 168, 152)
        badge_fg = (255, 255, 255)
        label_col = (146, 255, 232)
        sub_col = (255, 224, 112)
        shadow = (4, 18, 22)
    else:
        bg_top = (16, 36, 46)
        bg_bot = (10, 20, 28)
        border = (56, 152, 166)
        glass = (182, 228, 236)
        glass_fill = (14, 34, 44)
        liq_top = (56, 214, 178)
        liq_bot = (22, 132, 116)
        bubble = (188, 248, 236)
        badge_bg = (24, 96, 112)
        badge_fg = (198, 246, 255)
        label_col = (118, 238, 224)
        sub_col = (242, 204, 92)
        shadow = (6, 12, 16)

    def put_px(x: int, y: int, c: tuple[int, int, int]) -> None:
        if 0 <= x < w and 0 <= y < h:
            i = (y * w + x) * 3
            buf[i], buf[i + 1], buf[i + 2] = c

    def fill_rect(x0: int, y0: int, x1: int, y1: int, c: tuple[int, int, int]) -> None:
        for yy in range(max(0, y0), min(h, y1 + 1)):
            for xx in range(max(0, x0), min(w, x1 + 1)):
                put_px(xx, yy, c)

    def fill_circle(cx: int, cy: int, r: int, c: tuple[int, int, int]) -> None:
        r2 = r * r
        for yy in range(cy - r, cy + r + 1):
            for xx in range(cx - r, cx + r + 1):
                if (xx - cx) ** 2 + (yy - cy) ** 2 <= r2:
                    put_px(xx, yy, c)

    # Background vertical gradient
    for y in range(h):
        t = y / (h - 1)
        c = (
            int(bg_top[0] + (bg_bot[0] - bg_top[0]) * t),
            int(bg_top[1] + (bg_bot[1] - bg_top[1]) * t),
            int(bg_top[2] + (bg_bot[2] - bg_top[2]) * t),
        )
        for x in range(w):
            put_px(x, y, c)

    # Border
    for x in range(2, w - 2):
        put_px(x, 0, border)
        put_px(x, h - 1, border)
        if selected:
            put_px(x, 1, border)
            put_px(x, h - 2, border)
    for y in range(2, h - 2):
        put_px(0, y, border)
        put_px(w - 1, y, border)
        if selected:
            put_px(1, y, border)
            put_px(w - 2, y, border)
    for cx, cy in [(1, 1), (w - 2, 1), (1, h - 2), (w - 2, h - 2)]:
        put_px(cx, cy, border)

    # Erlenmeyer flask centered around x=31, y=8..42
    cx = 31
    # Rim
    fill_rect(cx - 8, 8, cx + 8, 10, glass)
    # Neck
    for y in range(11, 20):
        fill_rect(cx - 5, y, cx + 5, y, glass_fill)
        put_px(cx - 6, y, glass)
        put_px(cx + 6, y, glass)
    # Conical body
    for y in range(20, 42):
        frac = (y - 20) / 21.0
        half = int(6 + frac * 14)
        if y == 41:
            fill_rect(cx - half + 1, y, cx + half - 1, y, glass)
        else:
            if y >= 27:
                lt = (y - 27) / 13.0
                lc = (
                    int(liq_top[0] + (liq_bot[0] - liq_top[0]) * lt),
                    int(liq_top[1] + (liq_bot[1] - liq_top[1]) * lt),
                    int(liq_top[2] + (liq_bot[2] - liq_top[2]) * lt),
                )
                fill_rect(cx - half + 1, y, cx + half - 1, y, lc)
                if y == 27:
                    fill_rect(cx - half + 2, y, cx + half - 2, y, bubble)
            else:
                fill_rect(cx - half + 1, y, cx + half - 1, y, glass_fill)
            put_px(cx - half, y, glass)
            put_px(cx - half + 1, y, glass)
            put_px(cx + half, y, glass)
            put_px(cx + half - 1, y, glass)

    # Glass reflection & bubbles
    for y in range(22, 34):
        put_px(cx - 3 - (y - 22) // 3, y, bubble)
    fill_circle(cx + 4, 34, 2, bubble)
    fill_circle(cx - 1, 31, 1, bubble)
    fill_circle(cx + 2, 23, 2, bubble)
    fill_circle(cx - 2, 16, 1, bubble)
    fill_circle(cx + 1, 5, 1, liq_top)

    # Right side badge "3" and "pH"
    fill_rect(59, 10, 82, 25, shadow)
    fill_rect(58, 9, 81, 24, badge_bg)

    canvas = GdiCanvas(w, h)
    try:
        canvas.select_font("Consolas", -13, FW_BOLD)
        canvas.clear()
        sz = SIZE()
        gdi32.GetTextExtentPoint32W(canvas.hdc, "CH3", 3, ctypes.byref(sz))
        canvas.draw_text(58 + (24 - sz.cx) // 2, 10, "CH3")
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px, py, badge_fg)

        canvas.select_font("Consolas", -10, FW_BOLD)
        canvas.clear()
        canvas.draw_text(63, 29, "pH")
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px, py, sub_col)

        canvas.select_font("Tahoma", -12, FW_BOLD)
        canvas.clear()
        gdi32.GetTextExtentPoint32W(canvas.hdc, "CHMSOLV", 7, ctypes.byref(sz))
        tx = (w - sz.cx) // 2
        canvas.draw_text(tx, 46, "CHMSOLV")
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px + 1, py + 1, shadow)
        for py in range(h):
            for px in range(w):
                if canvas.get_ink(px, py):
                    put_px(px, py, label_col)
    finally:
        canvas.close()

    return buf


def main() -> None:
    write_png_rgb(ICON_UNS_PATH, 92, 64, render_icon(selected=False))
    write_png_rgb(ICON_SEL_PATH, 92, 64, render_icon(selected=True))
    print(f"Generated {ICON_UNS_PATH} and {ICON_SEL_PATH} (92x64 RGB PNG)")


if __name__ == "__main__":
    main()
