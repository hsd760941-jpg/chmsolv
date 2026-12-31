#ifndef CHMSOLV_UNITS_H
#define CHMSOLV_UNITS_H

#include <stddef.h>

#define CHEM_UNIT_COUNT 5

typedef struct {
    const char *label;
    const char *ar_desc;
    const char *en_desc;
    const char *factor_txt;
    const char *from_u;
    const char *to_u;
    double mul;
    double add;
} chem_unit_conv_t;

extern const chem_unit_conv_t CHEM_UNITS[CHEM_UNIT_COUNT];

/* Convert numeric value using conversion `conv_id` (0..CHEM_UNIT_COUNT-1).
   Returns 1 on success, 0 on invalid id or non-finite input/output. */
int chem_unit_convert(int conv_id, double in_val, double *out_val);

/* Parse `in_str`, convert with `conv_id`, and format into `out_str`
   using pure uint32_t SH-4A-safe format_double(). Returns 1 on success, 0 on error. */
int chem_unit_convert_str(int conv_id, const char *in_str, char *out_str, size_t out_sz);

#endif /* CHMSOLV_UNITS_H */
