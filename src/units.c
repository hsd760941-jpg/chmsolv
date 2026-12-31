#include "units.h"
#include "numfmt.h"
#include <math.h>

const chem_unit_conv_t CHEM_UNITS[CHEM_UNIT_COUNT] = {
    { "1) mL -> L", "مللتر إلى لتر",  "mL to L", "/ 1000", "mL", "L",  1e-3, 0.0   },
    { "2) L -> mL", "لتر إلى مللتر",  "L to mL", "x 1000", "L",  "mL", 1e3,  0.0   },
    { "3) g -> kg", "جرام إلى كجم",   "g to kg", "/ 1000", "g",  "kg", 1e-3, 0.0   },
    { "4) kg -> g", "كجم إلى جرام",   "kg to g", "x 1000", "kg", "g",  1e3,  0.0   },
    { "5) C -> K",  "مئوية إلى كلفن", "C to K",  "+ 273",  "C",  "K",  1.0,  273.0 },
};

int chem_unit_convert(int conv_id, double in_val, double *out_val)
{
    if (!out_val || conv_id < 0 || conv_id >= CHEM_UNIT_COUNT) return 0;
    if (!isfinite(in_val)) return 0;

    double res = in_val * CHEM_UNITS[conv_id].mul + CHEM_UNITS[conv_id].add;
    if (!isfinite(res)) return 0;

    *out_val = res;
    return 1;
}

int chem_unit_convert_str(int conv_id, const char *in_str, char *out_str, size_t out_sz)
{
    if (!in_str || !out_str || out_sz < 8) return 0;

    double v = 0.0;
    if (!parse_double(in_str, &v)) return 0;

    double res = 0.0;
    if (!chem_unit_convert(conv_id, v, &res)) return 0;

    format_double(res, out_str, out_sz);
    return 1;
}
