#ifndef CHMSOLV_FORMULAS_H
#define CHMSOLV_FORMULAS_H

#ifndef MAX_VARS
#define MAX_VARS 5
#endif

#define FORMULA_COUNT 10

#define SOLVE_OK         0
#define SOLVE_ERR_DIV0  -1
#define SOLVE_ERR_LOG   -2
#define SOLVE_ERR_NAN   -3
#define SOLVE_ERR_ID    -4

typedef struct {
    const char *ar_label;
    const char *sym;
    const char *unit;
} var_spec_t;

typedef struct {
    int id;                 /* 0..9 */
    const char *chapter_ar; /* e.g. "ف1" */
    const char *name_ar;    /* Arabic formula name */
    const char *eq_ltr;     /* Full LTR equation for solver box */
    const char *short_eq;   /* Compact LTR equation for menu row */
    int var_count;          /* 2..5 */
    var_spec_t vars[MAX_VARS];
} formula_t;

extern const formula_t FORMULAS[FORMULA_COUNT];

/*
 * Analytically solve formula `fid` (0..FORMULA_COUNT-1) for `unknown_idx`.
 * Known values must be populated in `vals[]` for all i != unknown_idx.
 * Returns SOLVE_OK (0) on success, or negative SOLVE_ERR_* code.
 */
int formula_solve(int fid, const double vals[MAX_VARS], int unknown_idx, double *out);

/* Return Arabic classification label for pH ("حمضي", "متعادل", "قاعدي"). */
const char *chem_ph_class(double ph);

/* Return Arabic spontaneity label for Ecell ("تلقائي", "غير تلقائي", "متزن"). */
const char *chem_cell_class(double ecell);

#endif /* CHMSOLV_FORMULAS_H */
