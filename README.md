# CHMSOLV — Arabic Chemistry 3 Formula Solver for Casio fx-CG50

`CHMSOLV` is an Arabic Dark-Mode formula solver add-in (`.g3a`) for the **Casio fx-CG50** built with **fxSDK + gint**, reusing the stack-safe Arabic RTL font/shaping engine from `ARNOTES` and the SH-4A-safe `uint32_t` number formatter from `PHYSOLV` (`-Wstack-usage=512 -Werror`).

## Included Formulas (10 Entries, Chapters ف1–ف4)

| # | الفصل | القانون | المعادلة |
|---|---|---|---|
| 1 | ف1 | النسبة المئوية بالكتلة | `pct = (m1 / (m1 + m2)) * 100` |
| 2 | ف1 | الكسر المولي | `X = n1 / (n1 + n2)` |
| 3 | ف1 | المولارية | `M = (m / MM) / V` |
| 4 | ف1 | معادلة التخفيف | `M1 * V1 = M2 * V2` (+ `mL` للـ `V1`/`V2`) |
| 5 | ف1 | المولالية | `m_mol = (m / MM) / (mw / 1000)` |
| 6 | ف1 | قانون هنري | `S1 / P1 = S2 / P2` |
| 7 | ف2 | الرقم الهيدروجيني pH | `pH = -log10(H)` (`حمضي`/`متعادل`/`قاعدي`) |
| 8 | ف2 | العلاقة بين pH و pOH | `pH + pOH = 14` |
| 9 | ف3 | حساب عدد التأكسد | `nu * x + nk * oxk = q` |
| 10 | ف4 | جهد الخلية القياسي | `Ecell = Ecath - Eanode` (`تلقائي`/`غير تلقائي`) |

## Controls
- **Main Menu:** `UP`/`DOWN` move, `F1` Top, `F2` End, `EXE`/`F6` open, `EXIT` exit
- **Solver:** `0–9`, `.`, `(-)`/`-`/`F2` sign, `×10^x`/`F3` scientific `E`, `DEL` backspace, `AC/ON` clear field, `F1` clear all, `UP`/`DOWN` switch row, `F5`/`EXIT` menu, `F6`/`EXE` solve
