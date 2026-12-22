/**
 * @file gauss.h
 * @brief Diagonal semi-sparse Gauss-point array (`feoarrdss_t`) with blocks layout
 *        `(nblocks, nip, nrows, ncols)` in F order (points fastest). Zero `dhelpl_t`.
 */

#ifndef OTI_DIAGONAL_GAUSS_H
#define OTI_DIAGONAL_GAUSS_H

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     STRUCTURE     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

typedef struct {
    oarrdss_t arr; ///< Blocks (nblocks, nip, nrows, ncols), F order inside a block, points fastest.
} feoarrdss_t;     ///< Diagonal semi-sparse OTI matrix at Gauss integration points.


/**
 * @name Gauss shape accessors
 * @{
 */

static inline uint64_t feoarrdss_nrows(const feoarrdss_t* fe){
    return (uint64_t)fe->arr.blocks.shape[2];
}

static inline uint64_t feoarrdss_ncols(const feoarrdss_t* fe){
    return (uint64_t)fe->arr.blocks.shape[3];
}

static inline uint64_t feoarrdss_nip(const feoarrdss_t* fe){
    return (uint64_t)fe->arr.blocks.shape[1];
}

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Gauss-point memory management
 * @{
 */

feoarrdss_t feoarrdss_init(void);
void feoarrdss_init_empty(feoarrdss_t* fe);
void feoarrdss_move(feoarrdss_t* src, feoarrdss_t* res);

int feoarrdss_zeros_kind_to(int32_t kind, const bases_t* bases, bases_t k, uint64_t nrows,
                            uint64_t ncols, uint64_t nip, ord_t trc_order, feoarrdss_t* res);
int feoarrdss_zeros_to(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                       uint64_t nip, ord_t trc_order, feoarrdss_t* res);
feoarrdss_t feoarrdss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                            uint64_t nip, ord_t trc_order);
void feoarrdss_free(feoarrdss_t* fe);
int feoarrdss_copy_to(const feoarrdss_t* fe, feoarrdss_t* res);
int feoarrdss_grow(const bases_t* bases, bases_t k, ord_t trc_order, feoarrdss_t* fe);
int feoarrdss_set_shape(uint64_t nrows, uint64_t ncols, uint64_t nip, feoarrdss_t* fe);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Point, slice, and entry access
 * @{
 */

int feoarrdss_get_ip_to(uint64_t ip, const feoarrdss_t* fe, oarrdss_t* res);
int feoarrdss_set_ip(const oarrdss_t* val, uint64_t ip, feoarrdss_t* fe);
int feoarrdss_get_slice_to(const feoarrdss_t* fe, uint64_t i0, uint64_t ni, int64_t istep,
                           uint64_t j0, uint64_t nj, int64_t jstep, feoarrdss_t* res);
int feoarrdss_set_slice(const feoarrdss_t* val, uint64_t i0, uint64_t ni, int64_t istep,
                        uint64_t j0, uint64_t nj, int64_t jstep, feoarrdss_t* fe);
int feoarrdss_set_ijk_o(const dssotinum_t* num, uint64_t i, uint64_t j, uint64_t ip,
                        feoarrdss_t* fe);
int feoarrdss_set_ijk_r(coeff_t val, uint64_t i, uint64_t j, uint64_t ip, feoarrdss_t* fe);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     BROADCASTS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Broadcasts
 * @{
 */

int feoarrdss_from_oarrdss_to(const oarrdss_t* arr, uint64_t nip, feoarrdss_t* res);
int feoarrdss_bcast_to(const feoarrdss_t* num, uint64_t nrows, uint64_t ncols, feoarrdss_t* res);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     LINEAR ALGEBRA     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Batched Gauss-point linear algebra and integration
 * @{
 */

int feoarrdss_transpose_to(const feoarrdss_t* fe, feoarrdss_t* res);
int feoarrdss_matmul_FF_to(const feoarrdss_t* a, const feoarrdss_t* b, feoarrdss_t* res);
int feoarrdss_matmul_FO_to(const feoarrdss_t* a, const oarrdss_t* b, feoarrdss_t* res);
int feoarrdss_matmul_OF_to(const oarrdss_t* a, const feoarrdss_t* b, feoarrdss_t* res);
int feoarrdss_dot_product_FO_to(const feoarrdss_t* a, const oarrdss_t* b, feoarrdss_t* res);
int feoarrdss_dot_product_FF_to(const feoarrdss_t* a, const feoarrdss_t* b, feoarrdss_t* res);
int feoarrdss_integrate_to(const feoarrdss_t* val, const feoarrdss_t* w, oarrdss_t* res);
int feoarrdss_det_ex_to(const feoarrdss_t* fe, int32_t singular, feoarrdss_t* res);
int feoarrdss_det_to(const feoarrdss_t* fe, feoarrdss_t* res);
int feoarrdss_inv_to(const feoarrdss_t* fe, feoarrdss_t* res);
int feoarrdss_solve_to(const feoarrdss_t* K, const feoarrdss_t* b, feoarrdss_t* x);

/** @} */

#endif
