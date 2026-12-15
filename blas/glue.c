/*
 * The one call glowworm_blas makes into OpenBLAS. Lugha passes each array as
 * a pointer to its first value, so the shapes travel as parameters of their
 * own; the caller has checked that each is between 1 and INT_MAX.
 */
#include <cblas.h>

/* c = a · b, all row-major: a is m × k, b is k × n, c is m × n. */
void glowworm_dgemm(const double *a, const double *b, double *c, long m, long n, long k) {
    cblas_dgemm(CblasRowMajor, CblasNoTrans, CblasNoTrans, (int)m, (int)n, (int)k,
                1.0, a, (int)k, b, (int)n, 0.0, c, (int)n);
}
