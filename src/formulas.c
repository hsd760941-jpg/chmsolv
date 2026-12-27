#include "formulas.h"
#include <math.h>

const formula_t FORMULAS[FORMULA_COUNT] = {
    {
        0, "ف1", "النسبة المئوية بالكتلة", "pct = (m1 / (m1 + m2)) * 100", "pct=m1/(m1+m2)*100", 3,
        {
            { "النسبة المئوية", "pct", "%" },
            { "كتلة المذاب", "m1", "g" },
            { "كتلة المذيب", "m2", "g" },
        }
    },
    {
        1, "ف1", "الكسر المولي", "X = n1 / (n1 + n2)", "X=n1/(n1+n2)", 3,
        {
            { "الكسر المولي", "X", "-" },
            { "مولات المذاب", "n1", "mol" },
            { "مولات المذيب", "n2", "mol" },
        }
    },
    {
        2, "ف1", "المولارية", "M = (m / MM) / V", "M=(m/MM)/V", 4,
        {
            { "المولارية", "M", "mol/L" },
            { "الكتلة", "m", "g" },
            { "الكتلة المولية", "MM", "g/mol" },
            { "الحجم", "V", "L" },
        }
    },
    {
        3, "ف1", "معادلة التخفيف", "M1 * V1 = M2 * V2", "M1V1=M2V2", 4,
        {
            { "التركيز الأول", "M1", "M" },
            { "الحجم الأول", "V1", "L" },
            { "التركيز الثاني", "M2", "M" },
            { "الحجم الثاني", "V2", "L" },
        }
    },
    {
        4, "ف1", "المولالية", "m_mol = (m / MM) / (mw / 1000)", "m=(m/MM)/(mw/1000)", 4,
        {
            { "المولالية", "m_mol", "mol/kg" },
            { "كتلة المذاب", "m", "g" },
            { "الكتلة المولية", "MM", "g/mol" },
            { "كتلة المذيب", "mw", "g" },
        }
    },
    {
        5, "ف1", "قانون هنري", "S1 / P1 = S2 / P2", "S1/P1=S2/P2", 4,
        {
            { "الذائبية الأولى", "S1", "g/L" },
            { "الضغط الأول", "P1", "atm" },
            { "الذائبية الثانية", "S2", "g/L" },
            { "الضغط الثاني", "P2", "atm" },
        }
    },
    {
        6, "ف2", "الرقم الهيدروجيني pH", "pH = -log10(H)", "pH=-log10(H)", 2,
        {
            { "الرقم الهيدروجيني", "pH", "-" },
            { "تركيز [H+]", "H", "M" },
        }
    },
    {
        7, "ف2", "العلاقة بين pH و pOH", "pH + pOH = 14", "pH+pOH=14", 2,
        {
            { "الرقم الهيدروجيني", "pH", "-" },
            { "الرقم الهيدروكسيلي", "pOH", "-" },
        }
    },
    {
        8, "ف3", "حساب عدد التأكسد", "nu * x + nk * oxk = q", "nu*x+nk*oxk=q", 5,
        {
            { "عدد تأكسد المجهول", "x", "#" },
            { "عدد ذرات المجهول", "nu", "#" },
            { "عدد ذرات المعروف", "nk", "#" },
            { "تأكسد المعروف", "oxk", "#" },
            { "الشحنة الكلية", "q", "#" },
        }
    },
    {
        9, "ف4", "جهد الخلية القياسي", "Ecell = Ecath - Eanode", "Ecell=Ec-Ea", 3,
        {
            { "جهد الخلية", "Ecell", "V" },
            { "جهد الكاثود", "Ecath", "V" },
            { "جهد الأنود", "Eanode", "V" },
        }
    },
};

static int finish(double res, double *out)
{
    if (!isfinite(res)) return SOLVE_ERR_NAN;
    *out = res;
    return SOLVE_OK;
}

const char *chem_ph_class(double ph)
{
    if (ph < 7.0 - 1e-9) return "حمضي";
    if (ph > 7.0 + 1e-9) return "قاعدي";
    return "متعادل";
}

const char *chem_cell_class(double ecell)
{
    if (ecell > 1e-12) return "تلقائي";
    if (ecell < -1e-12) return "غير تلقائي";
    return "متزن";
}

int formula_solve(int fid, const double v[MAX_VARS], int u, double *out)
{
    if (fid < 0 || fid >= FORMULA_COUNT || !v || !out) return SOLVE_ERR_ID;
    if (u < 0 || u >= FORMULAS[fid].var_count) return SOLVE_ERR_ID;

    switch (fid) {
    case 0: /* pct = (m1 / (m1 + m2)) * 100 */
        if (u == 0) {
            double denom = v[1] + v[2];
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish((v[1] / denom) * 100.0, out);
        }
        if (u == 1) {
            double denom = 100.0 - v[0];
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish((v[0] * v[2]) / denom, out);
        }
        {
            if (v[0] == 0.0) return SOLVE_ERR_DIV0;
            return finish((v[1] * (100.0 - v[0])) / v[0], out);
        }

    case 1: /* X = n1 / (n1 + n2) */
        if (u == 0) {
            double denom = v[1] + v[2];
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish(v[1] / denom, out);
        }
        if (u == 1) {
            double denom = 1.0 - v[0];
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish((v[0] * v[2]) / denom, out);
        }
        {
            if (v[0] == 0.0) return SOLVE_ERR_DIV0;
            return finish((v[1] * (1.0 - v[0])) / v[0], out);
        }

    case 2: /* M = (m / MM) / V */
        if (u == 0) {
            if (v[2] == 0.0 || v[3] == 0.0) return SOLVE_ERR_DIV0;
            return finish((v[1] / v[2]) / v[3], out);
        }
        if (u == 1) return finish(v[0] * v[2] * v[3], out);
        if (u == 2) {
            double denom = v[0] * v[3];
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish(v[1] / denom, out);
        }
        {
            double denom = v[0] * v[2];
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish(v[1] / denom, out);
        }

    case 3: /* M1 * V1 = M2 * V2 */
        if (u == 0) return (v[1] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[2] * v[3]) / v[1], out);
        if (u == 1) return (v[0] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[2] * v[3]) / v[0], out);
        if (u == 2) return (v[3] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[0] * v[1]) / v[3], out);
        return (v[2] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[0] * v[1]) / v[2], out);

    case 4: /* m_mol = (m / MM) / (mw / 1000) */
        if (u == 0) {
            if (v[2] == 0.0 || v[3] == 0.0) return SOLVE_ERR_DIV0;
            return finish((v[1] / v[2]) / (v[3] / 1000.0), out);
        }
        if (u == 1) return finish(v[0] * v[2] * (v[3] / 1000.0), out);
        if (u == 2) {
            double denom = v[0] * (v[3] / 1000.0);
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish(v[1] / denom, out);
        }
        {
            double denom = v[0] * v[2];
            return (denom == 0.0) ? SOLVE_ERR_DIV0 : finish((v[1] / denom) * 1000.0, out);
        }

    case 5: /* S1 / P1 = S2 / P2 */
        if (u == 0) return (v[3] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[2] * v[1]) / v[3], out);
        if (u == 1) return (v[2] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[0] * v[3]) / v[2], out);
        if (u == 2) return (v[1] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[0] * v[3]) / v[1], out);
        return (v[0] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[2] * v[1]) / v[0], out);

    case 6: /* pH = -log10(H)  <=>  H = 10^(-pH) */
        if (u == 0) {
            if (v[1] <= 0.0) return SOLVE_ERR_LOG;
            return finish(-log10(v[1]), out);
        }
        return finish(pow(10.0, -v[0]), out);

    case 7: /* pH + pOH = 14 */
        if (u == 0) return finish(14.0 - v[1], out);
        return finish(14.0 - v[0], out);

    case 8: /* nu * x + nk * oxk = q */
        if (u == 0) return (v[1] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[4] - v[2] * v[3]) / v[1], out);
        if (u == 1) return (v[0] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[4] - v[2] * v[3]) / v[0], out);
        if (u == 2) return (v[3] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[4] - v[1] * v[0]) / v[3], out);
        if (u == 3) return (v[2] == 0.0) ? SOLVE_ERR_DIV0 : finish((v[4] - v[1] * v[0]) / v[2], out);
        return finish(v[1] * v[0] + v[2] * v[3], out);

    case 9: /* Ecell = Ecath - Eanode */
        if (u == 0) return finish(v[1] - v[2], out);
        if (u == 1) return finish(v[0] + v[2], out);
        return finish(v[1] - v[0], out);

    default:
        return SOLVE_ERR_ID;
    }
}
