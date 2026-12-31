/* Standalone C unit tests for CHMSOLV Chemistry 3 formulas & SH-4A-safe formatter.
 * Compile & run:
 *   gcc -std=c11 -Wall -Wextra -Werror -Wstack-usage=512 -Isrc tests/test_chmsolv.c src/formulas.c src/units.c src/numfmt.c -lm -o /tmp/test_chmsolv && /tmp/test_chmsolv
 */
#include "formulas.h"
#include "units.h"
#include "numfmt.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;

static void check_near(const char *label, double got, double expected, double rel_tol)
{
    double diff = fabs(got - expected);
    double scale = fabs(expected) > 1.0 ? fabs(expected) : 1.0;
    if (!isfinite(got) || diff > rel_tol * scale) {
        printf("FAIL [%s]: got %.12g, expected %.12g (diff=%.3g)\n", label, got, expected, diff);
        failures++;
    }
}

static void check_err(const char *label, int got, int expected)
{
    if (got != expected) {
        printf("FAIL [%s]: got err %d, expected %d\n", label, got, expected);
        failures++;
    }
}

static void check_str(const char *label, const char *got, const char *expected)
{
    if (strcmp(got, expected) != 0) {
        printf("FAIL [%s]: got '%s', expected '%s'\n", label, got, expected);
        failures++;
    }
}

static double solve_exam(const char *label, int fid, int u,
                         const char *s0, const char *s1, const char *s2,
                         const char *s3, const char *s4,
                         const char *expect_str, double expect_num, double tol)
{
    const char *raw[MAX_VARS] = { s0, s1, s2, s3, s4 };
    double v[MAX_VARS] = { 0.0, 0.0, 0.0, 0.0, 0.0 };
    for (int i = 0; i < FORMULAS[fid].var_count; i++) {
        if (i == u) continue;
        if (!parse_double(raw[i], &v[i])) {
            printf("FAIL [%s]: failed to parse '%s'\n", label, raw[i]);
            failures++;
            return 0.0;
        }
    }
    double ans = 0.0;
    int rc = formula_solve(fid, v, u, &ans);
    if (rc != SOLVE_OK) {
        printf("FAIL [%s]: unexpected error %d\n", label, rc);
        failures++;
        return 0.0;
    }
    check_near(label, ans, expect_num, tol);
    if (expect_str) {
        char buf[32];
        format_double(ans, buf, sizeof(buf));
        check_str(label, buf, expect_str);
    }
    return ans;
}

int main(void)
{
    /* 1. Round-trip tests across ALL 10 formulas x ALL unknowns */
    static const double refs[FORMULA_COUNT][MAX_VARS] = {
        { 10.0, 10.0, 90.0, 0.0, 0.0 },                     /* 0: pct = m1/(m1+m2)*100 */
        { 0.1, 0.1, 0.9, 0.0, 0.0 },                        /* 1: X = n1/(n1+n2) */
        { 0.5, 29.22, 58.44, 1.0, 0.0 },                    /* 2: M = (m/MM)/V */
        { 2.0, 0.075, 0.3, 0.5, 0.0 },                      /* 3: M1*V1 = M2*V2 */
        { 2.0, 116.88, 58.44, 1000.0, 0.0 },                /* 4: m_mol = (m/MM)/(mw/1000) */
        { 0.85, 4.0, 0.2125, 1.0, 0.0 },                    /* 5: S1/P1 = S2/P2 */
        { 9.0, 1.0e-9, 0.0, 0.0, 0.0 },                     /* 6: pH = -log10(H) */
        { 10.5, 3.5, 0.0, 0.0, 0.0 },                       /* 7: pH + pOH = 14 */
        { 4.0, 1.0, 3.0, -2.0, -2.0 },                      /* 8: nu*x + nk*oxk = q */
        { 1.1, 0.34, -0.76, 0.0, 0.0 },                     /* 9: Ecell = Ecath - Eanode */
    };

    int total_cases = 0;
    for (int fid = 0; fid < FORMULA_COUNT; fid++) {
        for (int u = 0; u < FORMULAS[fid].var_count; u++) {
            double out = 0.0;
            int rc = formula_solve(fid, refs[fid], u, &out);
            char lbl[32];
            snprintf(lbl, sizeof(lbl), "F%d_u%d", fid + 1, u);
            if (rc != SOLVE_OK) {
                printf("FAIL [%s]: err %d\n", lbl, rc);
                failures++;
            } else {
                check_near(lbl, out, refs[fid][u], 1e-9);
            }
            total_cases++;
        }
    }

    /* 2. All 10 exact exam test cases from spec */
    solve_exam("ex1a_pct",   0, 0, NULL,  "10",   "90",     NULL,  NULL, "10",      10.0,         1e-9);
    solve_exam("ex1b_pct",   0, 0, NULL,  "20",   "600",    NULL,  NULL, "3.22581", 20.0/620.0*100.0, 1e-6);
    solve_exam("ex2_X",      1, 0, NULL,  "0.1",  "0.9",    NULL,  NULL, "0.1",     0.1,          1e-9);
    solve_exam("ex3_M",      2, 0, NULL,  "40",   "180.16", "1.5", NULL, "0.148017",40.0/180.16/1.5, 1e-6);
    double v1 = solve_exam("ex4_V1", 3, 1, "2", NULL, "0.3", "0.5", NULL, "0.075",  0.075,        1e-9);
    {
        char ml[32];
        format_double(v1 * 1000.0, ml, sizeof(ml));
        check_str("ex4_V1_mL", ml, "75");
    }
    solve_exam("ex5_mmol",   4, 0, NULL,  "4.5",  "58.44",  "100", NULL, "0.770021",4.5/58.44/0.1, 1e-6);
    solve_exam("ex6_henry",  5, 2, "0.85","4",    NULL,     "1",   NULL, "0.2125",  0.2125,       1e-9);
    double ph = solve_exam("ex7_pH", 6, 0, NULL, "1E-9", NULL, NULL, NULL, "9",     9.0,          1e-9);
    check_str("ex7_class_base", chem_ph_class(ph), "قاعدي");
    check_str("ex7_class_neut", chem_ph_class(7.0), "متعادل");
    check_str("ex7_class_acid", chem_ph_class(3.2), "حمضي");
    solve_exam("ex8_pH",     7, 0, NULL,  "3.5",  NULL,     NULL,  NULL, "10.5",    10.5,         1e-9);
    solve_exam("ex9_ox",     8, 0, NULL,  "1",    "3",      "-2",  "-2", "4",       4.0,          1e-9);
    double ec = solve_exam("ex10_Ecell", 9, 0, NULL, "0.34", "-0.76", NULL, NULL, "1.1", 1.1,     1e-9);
    check_str("ex10_spont", chem_cell_class(ec), "تلقائي");
    check_str("ex10_nonspont", chem_cell_class(-0.5), "غير تلقائي");

    /* 3. Division-by-zero & log10(<=0) guards */
    {
        double ans = 0.0;
        static const double pct0[MAX_VARS]    = { 0.0, 0.0, 0.0, 0.0, 0.0 };
        check_err("div0_pct_sum",  formula_solve(0, pct0, 0, &ans), SOLVE_ERR_DIV0);
        static const double pct100[MAX_VARS]  = { 100.0, 0.0, 10.0, 0.0, 0.0 };
        check_err("div0_pct_100",  formula_solve(0, pct100, 1, &ans), SOLVE_ERR_DIV0);
        static const double x1[MAX_VARS]      = { 1.0, 0.0, 0.5, 0.0, 0.0 };
        check_err("div0_X_1",      formula_solve(1, x1, 1, &ans), SOLVE_ERR_DIV0);
        static const double m_mm0[MAX_VARS]   = { 0.0, 10.0, 0.0, 1.0, 0.0 };
        check_err("div0_M_MM0",    formula_solve(2, m_mm0, 0, &ans), SOLVE_ERR_DIV0);
        static const double m_v0[MAX_VARS]    = { 0.0, 10.0, 58.44, 0.0, 0.0 };
        check_err("div0_M_V0",     formula_solve(2, m_v0, 0, &ans), SOLVE_ERR_DIV0);
        static const double mol_mw0[MAX_VARS] = { 0.0, 4.5, 58.44, 0.0, 0.0 };
        check_err("div0_mmol_mw0", formula_solve(4, mol_mw0, 0, &ans), SOLVE_ERR_DIV0);
        static const double hen_p0[MAX_VARS]  = { 0.85, 0.0, 0.0, 1.0, 0.0 };
        check_err("div0_henry_P1", formula_solve(5, hen_p0, 2, &ans), SOLVE_ERR_DIV0);
        static const double ox_nu0[MAX_VARS]  = { 0.0, 0.0, 3.0, -2.0, -2.0 };
        check_err("div0_ox_nu0",   formula_solve(8, ox_nu0, 0, &ans), SOLVE_ERR_DIV0);
        static const double h0[MAX_VARS]      = { 0.0, 0.0, 0.0, 0.0, 0.0 };
        check_err("log_H_zero",    formula_solve(6, h0, 0, &ans), SOLVE_ERR_LOG);
        static const double hneg[MAX_VARS]    = { 0.0, -1.0e-5, 0.0, 0.0, 0.0 };
        check_err("log_H_neg",     formula_solve(6, hneg, 0, &ans), SOLVE_ERR_LOG);
    }

    /* 4. Chemistry unit converter tests (all 5 conversions + guards + e2e) */
    {
        char out[32];
        double num = 0.0;

        if (!chem_unit_convert_str(0, "250", out, sizeof(out))) { printf("FAIL [u_mL_L]\n"); failures++; }
        else check_str("u_mL_L", out, "0.25");

        if (!chem_unit_convert_str(1, "1.5", out, sizeof(out))) { printf("FAIL [u_L_mL]\n"); failures++; }
        else check_str("u_L_mL", out, "1500");

        if (!chem_unit_convert_str(2, "500", out, sizeof(out))) { printf("FAIL [u_g_kg]\n"); failures++; }
        else check_str("u_g_kg", out, "0.5");

        if (!chem_unit_convert_str(3, "2.5", out, sizeof(out))) { printf("FAIL [u_kg_g]\n"); failures++; }
        else check_str("u_kg_g", out, "2500");

        if (!chem_unit_convert_str(4, "25", out, sizeof(out))) { printf("FAIL [u_C_K_25]\n"); failures++; }
        else check_str("u_C_K_25", out, "298");

        if (!chem_unit_convert_str(4, "0", out, sizeof(out))) { printf("FAIL [u_C_K_0]\n"); failures++; }
        else check_str("u_C_K_0", out, "273");

        if (!chem_unit_convert_str(4, "-10", out, sizeof(out))) { printf("FAIL [u_C_K_neg]\n"); failures++; }
        else check_str("u_C_K_neg", out, "263");

        /* Invalid id / input guards */
        if (chem_unit_convert(-1, 1.0, &num) != 0) { printf("FAIL [u_bad_id_neg]\n"); failures++; }
        if (chem_unit_convert(CHEM_UNIT_COUNT, 1.0, &num) != 0) { printf("FAIL [u_bad_id_hi]\n"); failures++; }
        if (chem_unit_convert_str(0, "", out, sizeof(out)) != 0) { printf("FAIL [u_empty]\n"); failures++; }
        if (chem_unit_convert_str(0, "abc", out, sizeof(out)) != 0) { printf("FAIL [u_abc]\n"); failures++; }

        /* End-to-end: 500 mL -> 0.5 L fed into Dilution Law M1=2, M2=0.3, V2=0.5 -> V1=0.075 L -> 75 mL */
        char v2_buf[32];
        if (!chem_unit_convert_str(0, "500", v2_buf, sizeof(v2_buf))) { printf("FAIL [u_e2e_v2]\n"); failures++; }
        else {
            double v1_e2e = solve_exam("u_e2e_dil", 3, 1, "2", NULL, "0.3", v2_buf, NULL, "0.075", 0.075, 1e-9);
            format_double(v1_e2e, out, sizeof(out));
            if (!chem_unit_convert_str(1, out, out, sizeof(out))) { printf("FAIL [u_e2e_ml]\n"); failures++; }
            else check_str("u_e2e_ml", out, "75");
        }
    }

    if (failures == 0) {
        printf("ALL CHMSOLV TESTS PASSED (%d round-trips + 10 exam cases + 5 unit convs + classifications + guards)\n",
               total_cases);
        return 0;
    }
    printf("FAILED: %d errors\n", failures);
    return 1;
}
