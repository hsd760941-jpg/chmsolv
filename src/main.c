#include "config.h"
#include "formulas.h"
#include "numfmt.h"
#include "render.h"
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

/* Static BSS state & buffers so every function stays well below 512B stack */
static solver_t g_solver;
static char g_hdr_ar[96];
static char g_top_ar[96];
static char g_ans_line[80];
static char g_ml_val[32];
static char g_menu_lbl[96];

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
        snprintf(s->res_msg, sizeof(s->res_msg), "اترك متغيراً واحداً فارغاً (?) للحساب");
        return;
    }
    if (empty > 1) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg), "أدخل %d قيم واترك مجهولاً واحداً فقط", f->var_count - 1);
        return;
    }

    double vals[MAX_VARS];
    for (int i = 0; i < f->var_count; i++) {
        vals[i] = 0.0;
        if (i == unknown) continue;
        if (!parse_double(s->inputs[i], &vals[i])) {
            s->state = RES_ERR;
            s->focus = i;
            snprintf(s->res_msg, sizeof(s->res_msg), "قيمة غير صالحة للمتغير %s", f->vars[i].sym);
            return;
        }
    }

    double ans = 0.0;
    int rc = formula_solve(f->id, vals, unknown, &ans);
    if (rc == SOLVE_ERR_DIV0) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg), "خطأ رياضي: القسمة على صفر");
        return;
    }
    if (rc == SOLVE_ERR_LOG) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg), "خطأ رياضي: log لعدد <= 0");
        return;
    }
    if (rc != SOLVE_OK) {
        s->state = RES_ERR;
        snprintf(s->res_msg, sizeof(s->res_msg), "خطأ رياضي");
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
        snprintf(s->res_extra, sizeof(s->res_extra), "%s", chem_ph_class(ph));
    } else if (f->id == 7) {
        /* pH + pOH = 14: classify using pH value */
        double ph = (unknown == 0) ? ans : vals[0];
        snprintf(s->res_extra, sizeof(s->res_extra), "%s", chem_ph_class(ph));
    } else if (f->id == 9 && unknown == 0) {
        /* Ecell: spontaneity */
        snprintf(s->res_extra, sizeof(s->res_extra), "%s", chem_cell_class(ans));
    }

    s->solved_var = unknown;
    s->state = RES_OK;
}

static void solver_draw(const solver_t *s, const formula_t *f)
{
    r_clear();

    char hdr_num[16];
    snprintf(g_hdr_ar, sizeof(g_hdr_ar), "[%s] %s", f->chapter_ar, f->name_ar);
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
            drect(4, y, SCREEN_W - 5, y + row_h - 2, C_RGB(4, 8, 13));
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

        /* Arabic variable label (right-aligned) */
        r_draw_text_box(252, SCREEN_W - 8, y + (is_5 ? 1 : 2),
                        vs->ar_label, strlen(vs->ar_label),
                        active ? COL_TEXT : COL_TEXT_DIM, 0, SCREEN_H, 2);

        y += row_h;
    }

    /* Result / status box */
    if (s->state == RES_OK) {
        const var_spec_t *sv = &f->vars[s->solved_var];
        r_draw_box(8, res_top, SCREEN_W - 8, RES_BOTTOM, COL_RES_BG, COL_RES_BORDER);

        if (f->id == 3 && s->res_extra[0] != '\0') {
            /* Dilution V1/V2: show mL conversion alongside L */
            snprintf(g_top_ar, sizeof(g_top_ar), "النتيجة: %s", sv->ar_label);
            r_draw_text_box(16, SCREEN_W - 16, res_top + 4,
                            g_top_ar, strlen(g_top_ar), COL_RES_TEXT, res_top, RES_BOTTOM, 2);
            snprintf(g_ans_line, sizeof(g_ans_line), "%s = %s %s %s",
                     sv->sym, s->res_val, sv->unit, s->res_extra);
        } else {
            if (s->res_extra[0] != '\0') {
                snprintf(g_top_ar, sizeof(g_top_ar), "النتيجة: %s (%s)", sv->ar_label, s->res_extra);
            } else {
                snprintf(g_top_ar, sizeof(g_top_ar), "النتيجة: %s", sv->ar_label);
            }
            r_draw_text_box(16, SCREEN_W - 16, res_top + 4,
                            g_top_ar, strlen(g_top_ar), COL_RES_TEXT, res_top, RES_BOTTOM, 2);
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
                        COL_ERR_TEXT, res_top, RES_BOTTOM, 2);
    } else {
        r_draw_box(8, res_top, SCREEN_W - 8, RES_BOTTOM, COL_BG_BAR, COL_BORDER);
        const char *hint1 = "اترك متغيراً واحداً (?) ثم اضغط F6 أو EXE";
        const char *hint2 = "EXP/F3: E   (-)/F2: -   F1: Clear All";
        r_draw_text_box(14, SCREEN_W - 14, res_top + (is_5 ? 5 : 7),
                        hint1, strlen(hint1), COL_TEXT_DIM, res_top, RES_BOTTOM, 2);
        int hw = r_measure_ascii(hint2);
        r_draw_ascii((SCREEN_W - hw) / 2, res_top + (is_5 ? 24 : 28), hint2, COL_CYAN);
    }

    r_draw_fkeybar("Clr", "(-)", "E", "", "Menu", "SOLVE");
    dupdate();
}

static void solver_run(const formula_t *f)
{
    memset(&g_solver, 0, sizeof(g_solver));
    g_solver.solved_var = -1;

    for (;;) {
        solver_draw(&g_solver, f);

        key_event_t ev = getkey_opt(GETKEY_DEFAULT | GETKEY_REP_ARROWS, NULL);
        if (ev.type != KEYEV_DOWN && ev.type != KEYEV_HOLD) continue;

        char *cur = g_solver.inputs[g_solver.focus];
        size_t len = strlen(cur);

        switch (ev.key) {
        case KEY_EXIT:
        case KEY_F5:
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

    char cnt[20];
    snprintf(cnt, sizeof(cnt), "%d/%d", sel + 1, FORMULA_COUNT);
    r_draw_header("قوانين كيمياء 3", cnt);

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

        /* Right-aligned Arabic "[فX] name" */
        snprintf(g_menu_lbl, sizeof(g_menu_lbl), "[%s] %s", f->chapter_ar, f->name_ar);
        int eq_w = r_measure_ascii(f->short_eq);
        r_draw_text_box(12 + eq_w, SCREEN_W - 8, y + 1,
                        g_menu_lbl, strlen(g_menu_lbl),
                        is_sel ? COL_RES_TEXT : COL_TEXT, MENU_TOP, MENU_BOTTOM, 2);
    }

    r_draw_fkeybar("Top", "End", "", "", "", "Open");
    dupdate();
}

int main(void)
{
    int sel = 0;

    for (;;) {
        menu_draw(sel);

        key_event_t ev = getkey_opt(GETKEY_DEFAULT | GETKEY_REP_ARROWS, NULL);
        if (ev.type != KEYEV_DOWN && ev.type != KEYEV_HOLD) continue;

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
        } else if (ev.key == KEY_EXE || ev.key == KEY_F6) {
            solver_run(&FORMULAS[sel]);
        }
    }

    return 0;
}
