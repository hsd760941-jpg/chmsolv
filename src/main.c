#include "calc_launcher.h"
#include "config.h"
#include "formulas.h"
#include "numfmt.h"
#include "render.h"
#include "units.h"
#include <gint/display.h>
#include <gint/keyboard.h>
#include <stdio.h>
#include <string.h>

typedef enum {
    RES_NONE = 0,
    RES_OK   = 1,
    RES_ERR  = 2,
} res_state_t;

typedef struct {
    char inputs[MAX_VARS][MAX_INPUT_LEN];
    int focus;
    res_state_t state;
    int solved_var;
    double raw_ans;
    char res_val[32];
    char res_extra[32];
    char res_msg[96];
} solver_t;

#define FID_OXIDATION     8
#define OX_VAR_OXK        3
#define ELEM_PRESET_COUNT 7

typedef struct {
    const char *sym_ltr;
    const char *ar_desc;
    const char *en_desc;
    const char *disp_val;
    const char *fill_val;
} elem_preset_t;

static const elem_preset_t ELEM_PRESETS[ELEM_PRESET_COUNT] = {
    { "1) O",        "الأكسجين",    "Oxygen",        "-2", "-2" },
    { "2) H",        "الهيدروجين",  "Hydrogen",      "+1", "1"  },
    { "3) F",        "الفلور",      "Fluorine",      "-1", "-1" },
    { "4) Na / K",   "قلويات",      "Alkali Metals", "+1", "1"  },
    { "5) Mg / Ca",  "قلوية أرضية", "Alkaline Earth","+2", "2"  },
    { "6) Al",       "الألومنيوم",  "Aluminum",      "+3", "3"  },
    { "7) O (H2O2)", "فوق الأكسيد", "Peroxide",      "-1", "-1" },
};

/* English lookup tables keeping formulas.h/.c and unit tests untouched */
typedef struct {
    const char *chapter_en;
    const char *name_en;
    const char *vars_en[MAX_VARS];
} formula_en_t;

static const formula_en_t FORMULAS_EN[FORMULA_COUNT] = {
    { "Ch1", "Mass Percent",  { "Mass %",   "Solute m1", "Solvent m2", "",         "" } },
    { "Ch1", "Mole Fraction", { "Mole Frac","Solute n1", "Solvent n2", "",         "" } },
    { "Ch1", "Molarity",      { "Molarity", "Mass m",    "Molar MM",   "Vol. V",   "" } },
    { "Ch1", "Dilution Law",  { "Conc. M1", "Vol. V1",   "Conc. M2",   "Vol. V2",  "" } },
    { "Ch1", "Molality",      { "Molality", "Solute m",  "Molar MM",   "Solvent",  "" } },
    { "Ch1", "Henry's Law",   { "Solub. S1","Press. P1", "Solub. S2",  "Press. P2","" } },
    { "Ch2", "pH Value",      { "pH",       "[H+] Conc.","",           "",         "" } },
    { "Ch2", "pH + pOH = 14", { "pH",       "pOH",       "",           "",         "" } },
    { "Ch3", "Oxidation No.", { "Unk. ox",  "Unk. cnt",  "Known cnt",  "Known ox", "Total q" } },
    { "Ch4", "Cell Voltage",  { "Ecell",    "Ecathode",  "Eanode",     "",         "" } },
};

static const char *f_chap(const formula_t *f)
{
    return app_is_arabic() ? f->chapter_ar : FORMULAS_EN[f->id].chapter_en;
}

static const char *f_name(const formula_t *f)
{
    return app_is_arabic() ? f->name_ar : FORMULAS_EN[f->id].name_en;
}

static const char *f_var(const formula_t *f, int idx)
{
    return app_is_arabic() ? f->vars[idx].ar_label : FORMULAS_EN[f->id].vars_en[idx];
}

static const char *ph_label(double ph)
{
    if (!app_is_arabic()) {
        if (ph < 7.0 - 1e-9) return "Acidic";
        if (ph > 7.0 + 1e-9) return "Basic";
        return "Neutral";
    }
    return chem_ph_class(ph);
}

static const char *cell_label(double ecell)
{
    if (!app_is_arabic()) {
        if (ecell > 1e-12) return "Spontaneous";
        if (ecell < -1e-12) return "Non-spont.";
        return "Equilibrium";
    }
    return chem_cell_class(ecell);
}

/* Static BSS state & buffers so every function stays well below 512B stack */
static solver_t g_solver;
static char g_hdr_ar[96];
static char g_top_ar[96];
static char g_ans_line[80];
static char g_ml_val[32];
static char g_menu_lbl[96];
static char g_uc_in[MAX_INPUT_LEN];
static char g_uc_out[32];
static char g_uc_line[80];

static void set_cstr(char *dst, size_t dst_sz, const char *src)
{
    if (!dst || dst_sz == 0) return;
    if (!src) { dst[0] = '\0'; return; }
    size_t i = 0;
    while (src[i] != '\0' && i + 1 < dst_sz) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void cat_cstr(char *dst, size_t dst_sz, const char *src)
{
    if (!dst || dst_sz == 0 || !src) return;
    size_t n = strlen(dst);
    size_t i = 0;
    while (src[i] != '\0' && n + 1 < dst_sz) {
        dst[n++] = src[i++];
    }
    dst[n] = '\0';
}

static void field_toggle_sign(char *buf)
{
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == 'E') {
        if (len + 1 < MAX_INPUT_LEN) {
            buf[len] = '-';
            buf[len + 1] = '\0';
        }
        return;
    }
    if (len > 0 && buf[0] == '-') {
        memmove(buf, buf + 1, len);
    } else if (len + 1 < MAX_INPUT_LEN) {
        memmove(buf + 1, buf, len + 1);
        buf[0] = '-';
    }
}

static void field_append_char(char *buf, char ch)
{
    size_t len = strlen(buf);
    if (len + 1 >= MAX_INPUT_LEN) return;

    if (ch == '.') {
        if (strchr(buf, '.') != NULL || strchr(buf, 'E') != NULL) return;
        if (len == 0 || (len == 1 && buf[0] == '-')) {
            if (len + 2 >= MAX_INPUT_LEN) return;
            buf[len++] = '0';
        }
    } else if (ch == 'E') {
        if (strchr(buf, 'E') != NULL) return;
        if (len == 0 || (len == 1 && buf[0] == '-')) {
            if (len + 2 >= MAX_INPUT_LEN) return;
            buf[len++] = '1';
        }
    }

    buf[len++] = ch;
    buf[len] = '\0';
}

static int count_empty_fields(const solver_t *s, int var_count, int *last_empty)
{
    int empty = 0;
    *last_empty = -1;
    for (int i = 0; i < var_count; i++) {
        if (s->inputs[i][0] == '\0') {
            empty++;
            *last_empty = i;
        }
    }
    return empty;
}

static void solver_compute(solver_t *s, const formula_t *f)
{
    int unknown = -1;
    int empty = count_empty_fields(s, f->var_count, &unknown);

    if (empty == 0) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg),
                 app_is_arabic() ? "اترك متغيراً واحداً فارغاً (?) للحساب" : "Leave 1 field blank (?) to solve");
        return;
    }
    if (empty > 1) {
        s->state = RES_ERR;
        if (app_is_arabic()) {
            snprintf(s->res_msg, sizeof(s->res_msg), "أدخل %d قيم واترك مجهولاً واحداً فقط", f->var_count - 1);
        } else {
            snprintf(s->res_msg, sizeof(s->res_msg), "Enter %d values, leave 1 blank", f->var_count - 1);
        }
        return;
    }

    double vals[MAX_VARS];
    for (int i = 0; i < f->var_count; i++) {
        vals[i] = 0.0;
        if (i == unknown) continue;
        if (!parse_double(s->inputs[i], &vals[i])) {
            s->state = RES_ERR;
            s->focus = i;
            if (app_is_arabic()) {
                snprintf(s->res_msg, sizeof(s->res_msg), "قيمة غير صالحة للمتغير %s", f->vars[i].sym);
            } else {
                snprintf(s->res_msg, sizeof(s->res_msg), "Invalid number for %s", f->vars[i].sym);
            }
            return;
        }
    }

    double ans = 0.0;
    int rc = formula_solve(f->id, vals, unknown, &ans);
    if (rc == SOLVE_ERR_DIV0) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg),
                 app_is_arabic() ? "خطأ رياضي: القسمة على صفر" : "Math error: division by zero");
        return;
    }
    if (rc == SOLVE_ERR_LOG) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg),
                 app_is_arabic() ? "خطأ رياضي: log لعدد سالب أو صفر" : "Math error: log of <= 0");
        return;
    }
    if (rc != SOLVE_OK) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg),
                 app_is_arabic() ? "خطأ رياضي" : "Math error");
        return;
    }

    format_double(ans, s->res_val, sizeof(s->res_val));
    s->raw_ans = ans;
    s->res_extra[0] = '\0';

    /* Special result annotations */
    if (f->id == 3 && (unknown == 1 || unknown == 3)) {
        /* Dilution V1 or V2: also show mL value */
        format_double(ans * 1000.0, g_ml_val, sizeof(g_ml_val));
        snprintf(s->res_extra, sizeof(s->res_extra), "(%s mL)", g_ml_val);
    } else if (f->id == 6) {
        /* pH formula: classify using pH value */
        double ph = (unknown == 0) ? ans : vals[0];
        snprintf(s->res_extra, sizeof(s->res_extra), "%s", ph_label(ph));
    } else if (f->id == 7) {
        /* pH + pOH = 14: classify using pH value */
        double ph = (unknown == 0) ? ans : vals[0];
        snprintf(s->res_extra, sizeof(s->res_extra), "%s", ph_label(ph));
    } else if (f->id == 9 && unknown == 0) {
        /* Ecell: spontaneity */
        snprintf(s->res_extra, sizeof(s->res_extra), "%s", cell_label(ans));
    }

    s->solved_var = unknown;
    s->state = RES_OK;
}

static int key_to_unit_idx(int key)
{
    switch (key) {
    case KEY_1: return 0;
    case KEY_2: return 1;
    case KEY_3: return 2;
    case KEY_4: return 3;
    case KEY_5: return 4;
    default:    return -1;
    }
}

/* Inline dark-mode Chemistry unit converter popup triggered by F5 on a populated field.
   Returns 1 if field_buf was updated, 0 if cancelled or invalid. */
static int unit_popup_run(char *field_buf)
{
    double cur_val = 0.0;
    if (!parse_double(field_buf, &cur_val)) return 0;

    int sel = 0;
    int dir = app_is_arabic() ? 2 : 1;

    for (;;) {
        const int px0 = 18, py0 = 22, px1 = 378, py1 = 194;
        r_draw_box(px0, py0, px1, py1, COL_BG_BAR, COL_CYAN);

        /* Teal header bar with live preview */
        drect(px0 + 1, py0 + 1, px1 - 1, py0 + 23, COL_HDR_TEAL);
        drect(px0 + 1, py0 + 23, px1 - 1, py0 + 23, COL_HDR_BORDER);

        double prev = 0.0;
        if (chem_unit_convert(sel, cur_val, &prev)) {
            format_double(prev, g_uc_out, sizeof(g_uc_out));
        } else {
            set_cstr(g_uc_out, sizeof(g_uc_out), "ERR");
        }
        set_cstr(g_uc_line, sizeof(g_uc_line), field_buf);
        cat_cstr(g_uc_line, sizeof(g_uc_line), " -> ");
        cat_cstr(g_uc_line, sizeof(g_uc_line), g_uc_out);
        r_draw_ascii(px0 + 8, py0 + 4, g_uc_line, COL_RES_TEXT);

        const char *ptitle = app_is_arabic() ? "محوّل الوحدات" : "Unit Converter";
        r_draw_text_box(px0 + 195, px1 - 8, py0 + 3,
                        ptitle, strlen(ptitle), COL_TEXT, py0, py0 + 23, dir);

        /* All 5 chemistry conversions visible cleanly */
        for (int i = 0; i < CHEM_UNIT_COUNT; i++) {
            int ry = py0 + 28 + i * 26;
            int active = (i == sel);
            if (active) {
                drect(px0 + 4, ry, px1 - 4, ry + 22, COL_SEL_GREEN);
                drect(px0 + 4, ry, px0 + 6, ry + 22, COL_SEL_BORDER);
            }
            r_draw_ascii(px0 + 12, ry + 3, CHEM_UNITS[i].label,
                         active ? COL_TEXT : COL_CYAN);

            int fw = r_measure_ascii(CHEM_UNITS[i].factor_txt);
            r_draw_ascii(px1 - 12 - fw, ry + 3, CHEM_UNITS[i].factor_txt,
                         active ? COL_GOLD : COL_RES_TEXT);

            const char *desc = app_is_arabic() ? CHEM_UNITS[i].ar_desc : CHEM_UNITS[i].en_desc;
            r_draw_text_box(px0 + 114, px1 - 68, ry + 2,
                            desc, strlen(desc),
                            active ? COL_TEXT : COL_TEXT_DIM, ry, ry + 22, dir);
        }

        r_draw_fkeybar("", "", "", "", "Cancel", "Apply");
        dupdate();

        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return 0;
        if (grc == 0) continue;

        if (ev.key == KEY_EXIT || ev.key == KEY_F5) {
            return 0;
        }
        if (ev.key == KEY_UP) {
            sel = (sel + CHEM_UNIT_COUNT - 1) % CHEM_UNIT_COUNT;
            continue;
        }
        if (ev.key == KEY_DOWN) {
            sel = (sel + 1) % CHEM_UNIT_COUNT;
            continue;
        }

        int d_idx = key_to_unit_idx(ev.key);
        if (d_idx >= 0) {
            sel = d_idx;
            if (chem_unit_convert_str(sel, field_buf, g_uc_out, sizeof(g_uc_out))) {
                set_cstr(field_buf, MAX_INPUT_LEN, g_uc_out);
                return 1;
            }
            return 0;
        }
        if (ev.key == KEY_EXE || ev.key == KEY_F6) {
            if (chem_unit_convert_str(sel, field_buf, g_uc_out, sizeof(g_uc_out))) {
                set_cstr(field_buf, MAX_INPUT_LEN, g_uc_out);
                return 1;
            }
            return 0;
        }
    }
}

/* Standalone Chemistry Unit Converter (triggered by F5 from menu or empty field). */
static void unit_standalone_run(void)
{
    g_uc_in[0] = '\0';
    int sel = 0;

    for (;;) {
        int dir = app_is_arabic() ? 2 : 1;
        r_clear();
        r_draw_header(app_is_arabic() ? "محوّل الوحدات السريع" : "Chem Unit Converter", "UNITS");

        /* Input bar */
        r_draw_box(8, 26, 232, 47, COL_INPUT_ACT, COL_INPUT_FOCUS);
        if (g_uc_in[0] == '\0') {
            r_draw_ascii(14, 29, "?", COL_GOLD);
        } else {
            int cx = r_draw_ascii(14, 29, g_uc_in, COL_TEXT);
            if (cx < 224) drect(cx + 1, 30, cx + 2, 43, COL_CYAN);
        }
        const char *in_lbl = app_is_arabic() ? "القيمة المدخلة" : "Input Value";
        r_draw_text_box(240, SCREEN_W - 8, 29,
                        in_lbl, strlen(in_lbl), COL_TEXT, 24, 49, dir);

        /* All 5 conversions visible cleanly */
        const int list_top = 52;
        const int row_h = 21;
        for (int i = 0; i < CHEM_UNIT_COUNT; i++) {
            int y = list_top + i * row_h;
            int active = (i == sel);
            if (active) {
                drect(6, y, SCREEN_W - 6, y + row_h - 2, COL_SEL_GREEN);
                drect(6, y, 8, y + row_h - 2, COL_SEL_BORDER);
            }
            r_draw_ascii(14, y + 2, CHEM_UNITS[i].label,
                         active ? COL_TEXT : COL_CYAN);

            int fw = r_measure_ascii(CHEM_UNITS[i].factor_txt);
            r_draw_ascii(SCREEN_W - 14 - fw, y + 2, CHEM_UNITS[i].factor_txt,
                         active ? COL_GOLD : COL_RES_TEXT);

            const char *desc = app_is_arabic() ? CHEM_UNITS[i].ar_desc : CHEM_UNITS[i].en_desc;
            r_draw_text_box(122, SCREEN_W - 72, y + 1,
                            desc, strlen(desc),
                            active ? COL_TEXT : COL_TEXT_DIM, y, y + row_h, dir);
        }

        /* Live green result box */
        if (chem_unit_convert_str(sel, g_uc_in, g_uc_out, sizeof(g_uc_out))) {
            r_draw_box(8, 162, SCREEN_W - 8, 201, COL_RES_BG, COL_RES_BORDER);
            set_cstr(g_uc_line, sizeof(g_uc_line), g_uc_in);
            cat_cstr(g_uc_line, sizeof(g_uc_line), " ");
            cat_cstr(g_uc_line, sizeof(g_uc_line), CHEM_UNITS[sel].from_u);
            cat_cstr(g_uc_line, sizeof(g_uc_line), " = ");
            cat_cstr(g_uc_line, sizeof(g_uc_line), g_uc_out);
            cat_cstr(g_uc_line, sizeof(g_uc_line), " ");
            cat_cstr(g_uc_line, sizeof(g_uc_line), CHEM_UNITS[sel].to_u);
            int lw = r_measure_ascii(g_uc_line);
            int lx = (SCREEN_W - lw) / 2;
            if (lx < 14) lx = 14;
            r_draw_ascii(lx, 174, g_uc_line, COL_RES_TEXT);
        } else {
            r_draw_box(8, 162, SCREEN_W - 8, 201, COL_BG_BAR, COL_BORDER);
            const char *hint = app_is_arabic()
                ? "أدخل رقماً للتحويل الفوري — UP/DOWN للاختيار"
                : "Type value to convert - Up/Down to select";
            r_draw_text_box(14, SCREEN_W - 14, 173,
                            hint, strlen(hint), COL_TEXT_DIM, 162, 201, dir);
        }

        r_draw_fkeybar("Clr", "(-)", "E", "", "Back", "Copy");
        dupdate();

        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return;
        if (grc == 0) continue;

        size_t len = strlen(g_uc_in);
        switch (ev.key) {
        case KEY_EXIT:
        case KEY_F5:
            return;
        case KEY_UP:
            sel = (sel + CHEM_UNIT_COUNT - 1) % CHEM_UNIT_COUNT;
            break;
        case KEY_DOWN:
            sel = (sel + 1) % CHEM_UNIT_COUNT;
            break;
        case KEY_F1:
        case KEY_ACON:
            g_uc_in[0] = '\0';
            break;
        case KEY_DEL:
            if (len > 0) g_uc_in[len - 1] = '\0';
            break;
        case KEY_0: field_append_char(g_uc_in, '0'); break;
        case KEY_1: field_append_char(g_uc_in, '1'); break;
        case KEY_2: field_append_char(g_uc_in, '2'); break;
        case KEY_3: field_append_char(g_uc_in, '3'); break;
        case KEY_4: field_append_char(g_uc_in, '4'); break;
        case KEY_5: field_append_char(g_uc_in, '5'); break;
        case KEY_6: field_append_char(g_uc_in, '6'); break;
        case KEY_7: field_append_char(g_uc_in, '7'); break;
        case KEY_8: field_append_char(g_uc_in, '8'); break;
        case KEY_9: field_append_char(g_uc_in, '9'); break;
        case KEY_DOT: field_append_char(g_uc_in, '.'); break;
        case KEY_NEG:
        case KEY_SUB:
        case KEY_F2:
            field_toggle_sign(g_uc_in);
            break;
        case KEY_EXP:
        case KEY_F3:
            field_append_char(g_uc_in, 'E');
            break;
        case KEY_F6:
        case KEY_EXE:
            if (chem_unit_convert_str(sel, g_uc_in, g_uc_out, sizeof(g_uc_out))) {
                set_cstr(g_uc_in, sizeof(g_uc_in), g_uc_out);
            }
            break;
        default:
            break;
        }
    }
}

static int key_to_elem_idx(int key)
{
    switch (key) {
    case KEY_1: return 0;
    case KEY_2: return 1;
    case KEY_3: return 2;
    case KEY_4: return 3;
    case KEY_5: return 4;
    case KEY_6: return 5;
    case KEY_7: return 6;
    default:    return -1;
    }
}

/* Dark-mode preset picker popup for oxk in Formula #9/10 (oxidation number).
   Returns 1 if oxk_buf was updated, 0 if cancelled. */
static int elem_popup_run(char *oxk_buf)
{
    int sel = 0;

    for (;;) {
        const int px0 = 18, py0 = 18, px1 = 378, py1 = 196;
        r_draw_box(px0, py0, px1, py1, COL_BG_BAR, COL_CYAN);

        int dir = app_is_arabic() ? 2 : 1;
        /* Teal header bar */
        drect(px0 + 1, py0 + 1, px1 - 1, py0 + 22, COL_HDR_TEAL);
        drect(px0 + 1, py0 + 22, px1 - 1, py0 + 22, COL_HDR_BORDER);
        r_draw_ascii(px0 + 8, py0 + 3, "oxk", COL_GOLD);
        const char *ptitle = app_is_arabic() ? "عناصر شائعة (أعداد التأكسد)" : "Common Oxidation States";
        r_draw_text_box(px0 + 44, px1 - 8, py0 + 2,
                        ptitle, strlen(ptitle), COL_TEXT, py0, py0 + 22, dir);

        /* All 7 element presets visible cleanly */
        for (int i = 0; i < ELEM_PRESET_COUNT; i++) {
            int ry = py0 + 26 + i * 21;
            int active = (i == sel);
            if (active) {
                drect(px0 + 4, ry, px1 - 4, ry + 18, COL_SEL_GREEN);
                drect(px0 + 4, ry, px0 + 6, ry + 18, COL_SEL_BORDER);
            }

            r_draw_ascii(px0 + 12, ry + 1, ELEM_PRESETS[i].sym_ltr,
                         active ? COL_TEXT : COL_CYAN);

            int vw = r_measure_ascii(ELEM_PRESETS[i].disp_val);
            r_draw_ascii(px1 - 12 - vw, ry + 1, ELEM_PRESETS[i].disp_val,
                         active ? COL_GOLD : COL_RES_TEXT);

            const char *edesc = app_is_arabic() ? ELEM_PRESETS[i].ar_desc : ELEM_PRESETS[i].en_desc;
            r_draw_text_box(px0 + 118, px1 - 48, ry + 1,
                            edesc, strlen(edesc),
                            active ? COL_TEXT : COL_TEXT_DIM, ry, ry + 19, dir);
        }

        r_draw_fkeybar("", "", "", "", "Cancel", "Select");
        dupdate();

        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return 0;
        if (grc == 0) continue;

        if (ev.key == KEY_EXIT || ev.key == KEY_F4 || ev.key == KEY_F5) {
            return 0;
        }
        if (ev.key == KEY_UP) {
            sel = (sel + ELEM_PRESET_COUNT - 1) % ELEM_PRESET_COUNT;
            continue;
        }
        if (ev.key == KEY_DOWN) {
            sel = (sel + 1) % ELEM_PRESET_COUNT;
            continue;
        }

        int d_idx = key_to_elem_idx(ev.key);
        if (d_idx >= 0) {
            sel = d_idx;
            strncpy(oxk_buf, ELEM_PRESETS[sel].fill_val, MAX_INPUT_LEN - 1);
            oxk_buf[MAX_INPUT_LEN - 1] = '\0';
            return 1;
        }
        if (ev.key == KEY_EXE || ev.key == KEY_F6) {
            strncpy(oxk_buf, ELEM_PRESETS[sel].fill_val, MAX_INPUT_LEN - 1);
            oxk_buf[MAX_INPUT_LEN - 1] = '\0';
            return 1;
        }
    }
}

static void solver_draw(const solver_t *s, const formula_t *f)
{
    r_clear();

    int dir = app_is_arabic() ? 2 : 1;
    char hdr_num[16];
    snprintf(g_hdr_ar, sizeof(g_hdr_ar), "[%s] %s", f_chap(f), f_name(f));
    snprintf(hdr_num, sizeof(hdr_num), "#%d/%d", f->id + 1, FORMULA_COUNT);
    r_draw_header(g_hdr_ar, hdr_num);

    /* Teal/cyan LTR formula display box */
    r_draw_box(8, EQ_TOP, SCREEN_W - 8, EQ_BOTTOM, COL_EQ_BG, COL_EQ_BORDER);
    int eq_w = r_measure_ascii(f->eq_ltr);
    int eq_x = (SCREEN_W - eq_w) / 2;
    if (eq_x < 12) eq_x = 12;
    r_draw_ascii(eq_x, EQ_TOP + 2, f->eq_ltr, COL_EQ_TEXT);

    /* Compact geometry when formula has 5 variables (#9 oxidation number) */
    int is_5 = (f->var_count >= 5);
    int start_y = is_5 ? 46 : 47;
    int row_h   = is_5 ? 21 : 24;
    int res_top = is_5 ? 154 : 148;
    int box_h   = is_5 ? 18 : 20;

    int y = start_y;
    for (int i = 0; i < f->var_count; i++) {
        const var_spec_t *vs = &f->vars[i];
        int active = (i == s->focus);
        int is_empty = (s->inputs[i][0] == '\0');
        int is_solved = (s->state == RES_OK && s->solved_var == i);

        if (active) {
            drect(4, y, SCREEN_W - 5, y + row_h - 2, COL_ROW_ACT);
        }

        /* Unit on left */
        r_draw_ascii(7, y + (is_5 ? 2 : 3), vs->unit, COL_TEXT_DIM);

        /* Input box */
        uint16_t box_fill = active ? COL_INPUT_ACT : COL_INPUT_BG;
        uint16_t box_bdr = is_solved ? COL_SEL_BORDER : (active ? COL_INPUT_FOCUS : COL_INPUT_BORDER);
        r_draw_box(58, y + 1, 200, y + box_h, box_fill, box_bdr);

        if (is_solved) {
            r_draw_ascii(64, y + (is_5 ? 2 : 3), s->res_val, COL_RES_TEXT);
        } else if (is_empty) {
            r_draw_ascii(64, y + (is_5 ? 2 : 3), "?", active ? COL_GOLD : COL_TEXT_DIM);
        } else {
            int cx = r_draw_ascii(64, y + (is_5 ? 2 : 3), s->inputs[i], COL_TEXT);
            if (active && cx < 194) {
                drect(cx + 1, y + 3, cx + 2, y + box_h - 3, COL_CYAN);
            }
        }

        /* Symbol badge */
        r_draw_ascii(205, y + (is_5 ? 2 : 3), vs->sym, active ? COL_GOLD : COL_CYAN);

        /* Variable label (EN or AR) */
        const char *vlbl = f_var(f, i);
        r_draw_text_box(252, SCREEN_W - 8, y + (is_5 ? 1 : 2),
                        vlbl, strlen(vlbl),
                        active ? COL_TEXT : COL_TEXT_DIM, 0, SCREEN_H, dir);

        y += row_h;
    }

    /* Result / status box */
    if (s->state == RES_OK) {
        const var_spec_t *sv = &f->vars[s->solved_var];
        r_draw_box(8, res_top, SCREEN_W - 8, RES_BOTTOM, COL_RES_BG, COL_RES_BORDER);

        if (f->id == 3 && s->res_extra[0] != '\0') {
            /* Dilution V1/V2: show mL conversion alongside L */
            if (app_is_arabic()) {
                snprintf(g_top_ar, sizeof(g_top_ar), "النتيجة: %s", f_var(f, s->solved_var));
            } else {
                snprintf(g_top_ar, sizeof(g_top_ar), "Result: %s", f_var(f, s->solved_var));
            }
            r_draw_text_box(16, SCREEN_W - 16, res_top + 4,
                            g_top_ar, strlen(g_top_ar), COL_RES_TEXT, res_top, RES_BOTTOM, dir);
            snprintf(g_ans_line, sizeof(g_ans_line), "%s = %s %s %s",
                     sv->sym, s->res_val, sv->unit, s->res_extra);
        } else {
            if (s->res_extra[0] != '\0') {
                if (app_is_arabic()) {
                    snprintf(g_top_ar, sizeof(g_top_ar), "النتيجة: %s (%s)", f_var(f, s->solved_var), s->res_extra);
                } else {
                    snprintf(g_top_ar, sizeof(g_top_ar), "Result: %s (%s)", f_var(f, s->solved_var), s->res_extra);
                }
            } else {
                if (app_is_arabic()) {
                    snprintf(g_top_ar, sizeof(g_top_ar), "النتيجة: %s", f_var(f, s->solved_var));
                } else {
                    snprintf(g_top_ar, sizeof(g_top_ar), "Result: %s", f_var(f, s->solved_var));
                }
            }
            r_draw_text_box(16, SCREEN_W - 16, res_top + 4,
                            g_top_ar, strlen(g_top_ar), COL_RES_TEXT, res_top, RES_BOTTOM, dir);
            int show_unit = (strcmp(sv->unit, "-") != 0 && strcmp(sv->unit, "#") != 0);
            if (show_unit) {
                snprintf(g_ans_line, sizeof(g_ans_line), "%s = %s %s",
                         sv->sym, s->res_val, sv->unit);
            } else {
                snprintf(g_ans_line, sizeof(g_ans_line), "%s = %s",
                         sv->sym, s->res_val);
            }
        }
        int aw = r_measure_ascii(g_ans_line);
        int ax = (SCREEN_W - aw) / 2;
        if (ax < 14) ax = 14;
        r_draw_ascii(ax, res_top + (is_5 ? 24 : 27), g_ans_line, COL_TEXT);
    } else if (s->state == RES_ERR) {
        r_draw_box(8, res_top, SCREEN_W - 8, RES_BOTTOM, COL_ERR_BG, COL_ERR_BORDER);
        r_draw_text_box(16, SCREEN_W - 16, res_top + (is_5 ? 14 : 17),
                        s->res_msg, strlen(s->res_msg),
                        COL_ERR_TEXT, res_top, RES_BOTTOM, dir);
    } else {
        r_draw_box(8, res_top, SCREEN_W - 8, RES_BOTTOM, COL_BG_BAR, COL_BORDER);
        const char *hint1;
        const char *hint2;
        if (f->id == 5) {
            hint1 = app_is_arabic()
                ? "تناسب طردي مباشر: اضرب الذائبية في مضاعف الضغط"
                : "Direct proportion: multiply S by same P factor";
            hint2 = "F5: Units   F6/EXE: SOLVE   F1: Clear";
        } else {
            hint1 = app_is_arabic()
                ? "اترك متغيراً واحداً (?) ثم اضغط F6 أو EXE"
                : "Leave 1 field (?) blank, then press F6 or EXE";
            hint2 = "F5:Units  EXP/F3:E  (-)/F2:-  F1:Clr";
        }
        r_draw_text_box(14, SCREEN_W - 14, res_top + (is_5 ? 5 : 7),
                        hint1, strlen(hint1), COL_TEXT_DIM, res_top, RES_BOTTOM, dir);
        int hw = r_measure_ascii(hint2);
        r_draw_ascii((SCREEN_W - hw) / 2, res_top + (is_5 ? 24 : 28), hint2, COL_CYAN);
    }

    r_draw_fkeybar("Clr", "(-)", "E", (f->id == FID_OXIDATION) ? "Elem" : "Menu", "Units", "SOLVE");
    dupdate();
}

static void solver_run(const formula_t *f)
{
    memset(&g_solver, 0, sizeof(g_solver));
    g_solver.solved_var = -1;

    for (;;) {
        solver_draw(&g_solver, f);

        key_event_t ev;
        int grc = app_getkey(&ev);
        if (grc < 0) return;
        if (grc == 0) continue;

        char *cur = g_solver.inputs[g_solver.focus];
        size_t len = strlen(cur);

        switch (ev.key) {
        case KEY_EXIT:
            return;

        case KEY_UP:
            g_solver.focus = (g_solver.focus + f->var_count - 1) % f->var_count;
            break;

        case KEY_DOWN:
            g_solver.focus = (g_solver.focus + 1) % f->var_count;
            break;

        case KEY_F1:
            memset(g_solver.inputs, 0, sizeof(g_solver.inputs));
            g_solver.state = RES_NONE;
            g_solver.solved_var = -1;
            g_solver.focus = 0;
            break;

        case KEY_ACON:
            cur[0] = '\0';
            g_solver.state = RES_NONE;
            break;

        case KEY_DEL:
            if (len > 0) {
                cur[len - 1] = '\0';
                g_solver.state = RES_NONE;
            }
            break;

        case KEY_0: field_append_char(cur, '0'); g_solver.state = RES_NONE; break;
        case KEY_1: field_append_char(cur, '1'); g_solver.state = RES_NONE; break;
        case KEY_2: field_append_char(cur, '2'); g_solver.state = RES_NONE; break;
        case KEY_3: field_append_char(cur, '3'); g_solver.state = RES_NONE; break;
        case KEY_4: field_append_char(cur, '4'); g_solver.state = RES_NONE; break;
        case KEY_5: field_append_char(cur, '5'); g_solver.state = RES_NONE; break;
        case KEY_6: field_append_char(cur, '6'); g_solver.state = RES_NONE; break;
        case KEY_7: field_append_char(cur, '7'); g_solver.state = RES_NONE; break;
        case KEY_8: field_append_char(cur, '8'); g_solver.state = RES_NONE; break;
        case KEY_9: field_append_char(cur, '9'); g_solver.state = RES_NONE; break;
        case KEY_DOT: field_append_char(cur, '.'); g_solver.state = RES_NONE; break;

        case KEY_NEG:
        case KEY_SUB:
        case KEY_F2:
            field_toggle_sign(cur);
            g_solver.state = RES_NONE;
            break;

        case KEY_EXP:
        case KEY_F3:
            field_append_char(cur, 'E');
            g_solver.state = RES_NONE;
            break;

        case KEY_F4:
            if (f->id == FID_OXIDATION) {
                if (elem_popup_run(g_solver.inputs[OX_VAR_OXK])) {
                    g_solver.state = RES_NONE;
                }
                if (app_reset_requested()) return;
            } else {
                return;
            }
            break;

        case KEY_F5:
            if (cur[0] != '\0') {
                if (unit_popup_run(cur)) {
                    g_solver.state = RES_NONE;
                }
            } else {
                unit_standalone_run();
            }
            if (app_reset_requested()) return;
            break;

        case KEY_F6:
            solver_compute(&g_solver, f);
            break;

        case KEY_EXE: {
            int last_empty = -1;
            int empty = count_empty_fields(&g_solver, f->var_count, &last_empty);
            if (empty > 1) {
                g_solver.focus = (g_solver.focus + 1) % f->var_count;
            } else {
                solver_compute(&g_solver, f);
            }
            break;
        }

        default:
            break;
        }
    }
}

static void menu_draw(int sel)
{
    r_clear();

    int dir = app_is_arabic() ? 2 : 1;
    char cnt[20];
    snprintf(cnt, sizeof(cnt), "%d/%d", sel + 1, FORMULA_COUNT);
    r_draw_header(app_is_arabic() ? "قوانين كيمياء 3" : "Chemistry 3 Formulas", cnt);

    for (int r = 0; r < FORMULA_COUNT && r < MENU_ROWS_VIS; r++) {
        const formula_t *f = &FORMULAS[r];
        int y = MENU_TOP + r * MENU_ROW_H;
        int is_sel = (r == sel);

        if (is_sel) {
            drect(0, y, SCREEN_W - 1, y + MENU_ROW_H - 1, COL_SEL_GREEN);
            drect(SCREEN_W - 3, y + 1, SCREEN_W - 1, y + MENU_ROW_H - 2, COL_SEL_BORDER);
        }

        /* Compact LTR equation preview on the left */
        r_draw_ascii(6, y + 1, f->short_eq, is_sel ? COL_RES_TEXT : COL_TEXT_DIM);

        /* Chapter & name (EN or AR) */
        snprintf(g_menu_lbl, sizeof(g_menu_lbl), "[%s] %s", f_chap(f), f_name(f));
        int eq_w = r_measure_ascii(f->short_eq);
        r_draw_text_box(12 + eq_w, SCREEN_W - 8, y + 1,
                        g_menu_lbl, strlen(g_menu_lbl),
                        is_sel ? COL_RES_TEXT : COL_TEXT, MENU_TOP, MENU_BOTTOM, dir);
    }

    r_draw_fkeybar("Top", "End", "", "", "Units", "Open");
    dupdate();
}

int main(void)
{
    for (;;) {
        if (!calc_launcher_run()) return 0;
        app_clear_reset();

        int sel = 0;

        for (;;) {
            menu_draw(sel);

            key_event_t ev;
            int grc = app_getkey(&ev);
            if (grc < 0) break;
            if (grc == 0) continue;

            if (ev.key == KEY_EXIT) {
                break;
            } else if (ev.key == KEY_UP) {
                if (sel > 0) sel--;
            } else if (ev.key == KEY_DOWN) {
                if (sel < FORMULA_COUNT - 1) sel++;
            } else if (ev.key == KEY_F1) {
                sel = 0;
            } else if (ev.key == KEY_F2) {
                sel = FORMULA_COUNT - 1;
            } else if (ev.key == KEY_F5) {
                unit_standalone_run();
                if (app_reset_requested()) break;
            } else if (ev.key == KEY_EXE || ev.key == KEY_F6) {
                solver_run(&FORMULAS[sel]);
                if (app_reset_requested()) break;
            }
        }
    }
}
