#ifndef OTI_DENSE_GAUSS_H
#define OTI_DENSE_GAUSS_H

// Dense Gauss-point types, SoA batched over integration points (PLAN-dense-update.md, WP6; the
// layout of src/c/semisparse/gauss/gauss.c).
//
// A feoarr_t is an nrows x ncols OTI matrix evaluated at nip integration points. All points share
// one nact and one truncation order. The coefficients are one oarr_t whose blocks descriptor is
// (nblocks, nip, nrows, ncols) in F order inside a block (PLAN-ndarray.md "Gauss types"): entry (i, j)
// of point ip is element ip + nip * (i + nrows * j) of every direction block, points fastest. Its
// matricized shape (oarr_nrows() x oarr_ncols()) is nip x (nrows * ncols), so the oarr_t functions
// apply to it directly; their results are 3-D and are relabelled with fearr_set_shape().
// Consequences:
//
// - Elementwise operations and elementary functions between Gauss values of the same shape are the
//   oarr_t operations applied to the embedded arrays, one batched kernel per call.
// - One matrix entry over all points is one contiguous run of nip reals per direction.
// - A Gauss matrix times a plain matrix, a Gauss matrix dot a plain vector and the integration
//   sum_ip w_ip v_ip are single oarr_t matrix products on reinterpreted shapes (no copies).
//
// A Gauss scalar (feotinum_t) is a 1 x 1 feoarr_t. Every function that can fail returns a status and
// never exits: DN_OK, info > 0 from dgetrf when the real part of a point's matrix is singular, or a
// DN_ERR_* code (< 0; DN_ERR_SIZE for incompatible shapes).
//
// The res of a `_to` function (contracts 3.4, 7.3, 11.6): a res nobody shares takes the result whatever
// it held (its buffer is replaced, as in 1.x); a read-only res (ND_WRITEABLE clear) is OTI_ERR_READONLY;
// a res with live views or exports (an nd_export() of its blocks, a Python .real) receives the values in
// place when the result has its shape and fits its layout (nact, truncation order), else OTI_ERR_BUSY.
// In every refusal res is unchanged. fearr_move() is an explicit move and replaces res in every case.

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     STRUCTURE     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Dense OTI matrix at Gauss integration points ("fearr").
 *
 * One oarr_t; its blocks descriptor is (nblocks, nip, nrows, ncols) with strides (nip*nrows*ncols, 1,
 * nip, nip*nrows). The shape is read with fearr_nrows(), fearr_ncols() and fearr_nip().
 */
typedef struct {
    oarr_t     arr; ///< Blocks (nblocks, nip, nrows, ncols), F order inside a block, points fastest.
} feoarr_t;         ///< Dense OTI matrix at Gauss integration points ("fearr").

typedef feoarr_t feotinum_t; ///< Dense OTI scalar at Gauss integration points ("fenum"): 1 x 1.


/**
 * @name Gauss shape accessors
 * @{
 */

/**
 * @brief Rows of the matrix at each point.
 *
 * @param[in] fe Gauss array.
 *
 * @return blocks.shape[2].
 */
static inline uint64_t fearr_nrows(const feoarr_t* fe){
    return (uint64_t)fe->arr.blocks.shape[2];
}

/**
 * @brief Columns of the matrix at each point.
 *
 * @param[in] fe Gauss array.
 *
 * @return blocks.shape[3].
 */
static inline uint64_t fearr_ncols(const feoarr_t* fe){
    return (uint64_t)fe->arr.blocks.shape[3];
}

/**
 * @brief Number of integration points.
 *
 * @param[in] fe Gauss array.
 *
 * @return blocks.shape[1].
 */
static inline uint64_t fearr_nip(const feoarr_t* fe){
    return (uint64_t)fe->arr.blocks.shape[1];
}

/** @} */
// -------------------------------------------------------------------------------------------------------

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Returns an empty Gauss array (0 x 0 at 0 points, no buffers).
 *
 * @return Empty feoarr_t; safe to pass to fearr_free() and to any _to function as output.
 */
feoarr_t fearr_init(void);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Initializes a Gauss array in place to the state of fearr_init() (no struct copy).
 *
 * Nothing is released: use it on storage that holds no array, or after fearr_free().
 *
 * @param[out] fe Gauss array to initialize.
 */
void fearr_init_empty(feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Moves a Gauss array into another: @p res releases what it held and takes @p src's buffers
 *        (only the descriptor fields an array reads are copied), and @p src is reset to fearr_init().
 *
 * @param[in,out] src Gauss array to move; empty afterwards.
 * @param[in,out] res Destination; its previous buffers are released (fearr_free()).
 */
void fearr_move(feoarr_t* src, feoarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Makes a Gauss array a zero nrows x ncols array at nip points over bases 1..nact.
 *
 * @param[in]     nact      Number of active bases.
 * @param[in]     nrows     Rows of the matrix at each point.
 * @param[in]     ncols     Columns of the matrix at each point.
 * @param[in]     nip       Number of integration points.
 * @param[in]     trc_order Truncation order.
 * @param[in,out] res       Gauss array; its buffer is reused when large enough. Caller releases it
 *                          with fearr_free().
 *
 * @return DN_OK, DN_ERR_INDEX (trc above _MAXORDER_OTI), or DN_ERR_MEMORY; a read-only or shared
 *         @p res follows the `res` rule of the file notes (OTI_ERR_READONLY, in place or OTI_ERR_BUSY).
 */
int fearr_zeros_to(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip, ord_t trc_order,
                   feoarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Releases the buffers of a Gauss array and resets it to fearr_init().
 *
 * @param[in,out] fe Gauss array to free.
 */
void fearr_free(feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Copies a Gauss array into another one, reusing its buffers when large enough.
 *
 * @param[in]  fe  Source.
 * @param[out] res Destination (may alias @p fe).
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_copy_to(const feoarr_t* fe, feoarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Grows the nact and truncation order of a Gauss array in place.
 *
 * nact becomes max(fe nact, @p nact) and the truncation order max(fe trc, @p trc_order). Existing
 * values are kept (zero-extended).
 *
 * @param[in]     nact      Minimum number of active bases.
 * @param[in]     trc_order Minimum truncation order.
 * @param[in,out] fe        Gauss array to grow.
 *
 * @return DN_OK, DN_ERR_INDEX (trc above _MAXORDER_OTI), DN_ERR_MEMORY, OTI_ERR_READONLY (a growth of a
 *         read-only array; a request it already satisfies is DN_OK) or OTI_ERR_BUSY (shared).
 */
int fearr_grow(bases_t nact, ord_t trc_order, feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Sets the shape bookkeeping of a Gauss array from its embedded oarr_t.
 *
 * Use after writing into fe->arr with an oarr_t function: fe->arr must be nip x (nrows * ncols).
 *
 * @param[in]     nrows Rows at each point.
 * @param[in]     ncols Columns at each point.
 * @param[in]     nip   Number of integration points.
 * @param[in,out] fe    Gauss array to label.
 *
 * @return DN_OK, or DN_ERR_SIZE when fe->arr is not nip x (nrows * ncols).
 */
int fearr_set_shape(uint64_t nrows, uint64_t ncols, uint64_t nip, feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Extracts the matrix at one integration point.
 *
 * @param[in]  ip  Integration point, < fe->nip.
 * @param[in]  fe  Gauss array.
 * @param[out] res Plain nrows x ncols SoA array with the same nact and orders. Must not be
 *                 &fe->arr (DN_ERR_ARGUMENT).
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_get_ip_to(uint64_t ip, const feoarr_t* fe, oarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Overwrites the matrix at one integration point.
 *
 * The Gauss array's nact and order grow to @p val's when larger (values at other points are kept).
 *
 * @param[in]     val Plain nrows x ncols SoA array. Must not be &fe->arr (DN_ERR_ARGUMENT).
 * @param[in]     ip  Integration point, < fe->nip.
 * @param[in,out] fe  Gauss array.
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_set_ip(const oarr_t* val, uint64_t ip, feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Extracts a (strided) block of entries at every point.
 *
 * Rows i0, i0 + istep, ... (ni of them) and columns j0, j0 + jstep, ... (nj of them), as Python
 * slices give them (steps may be negative).
 *
 * @param[in]  fe    Gauss array.
 * @param[in]  i0    First row.
 * @param[in]  ni    Number of rows.
 * @param[in]  istep Row step.
 * @param[in]  j0    First column.
 * @param[in]  nj    Number of columns.
 * @param[in]  jstep Column step.
 * @param[out] res   Gauss array ni x nj at fe->nip points (may not alias @p fe).
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_get_slice_to(const feoarr_t* fe, uint64_t i0, uint64_t ni, int64_t istep,
                       uint64_t j0, uint64_t nj, int64_t jstep, feoarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Overwrites a (strided) block of entries at every point.
 *
 * @p val is ni x nj, or 1 x 1 (broadcast to the whole block), at fe->nip points. The Gauss array's
 * nact and order grow to @p val's when larger.
 *
 * @param[in]     val   Gauss values (may not alias @p fe).
 * @param[in]     i0    First row.
 * @param[in]     ni    Number of rows.
 * @param[in]     istep Row step.
 * @param[in]     j0    First column.
 * @param[in]     nj    Number of columns.
 * @param[in]     jstep Column step.
 * @param[in,out] fe    Gauss array.
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_set_slice(const feoarr_t* val, uint64_t i0, uint64_t ni, int64_t istep, uint64_t j0,
                    uint64_t nj, int64_t jstep, feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Overwrites one entry at one point with an OTI scalar, growing nact and the order.
 *
 * @param[in]     num Value.
 * @param[in]     i   Row.
 * @param[in]     j   Column.
 * @param[in]     ip  Integration point.
 * @param[in,out] fe  Gauss array.
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_set_ijk_o(const otinum_t* num, uint64_t i, uint64_t j, uint64_t ip,
                    feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Overwrites one entry at one point with a real value (its imaginary slots become zero).
 *
 * @param[in]     val Value.
 * @param[in]     i   Row.
 * @param[in]     j   Column.
 * @param[in]     ip  Integration point.
 * @param[in,out] fe  Gauss array.
 *
 * @return DN_OK, or DN_ERR_INDEX.
 */
int fearr_set_ijk_r(coeff_t val, uint64_t i, uint64_t j, uint64_t ip, feoarr_t* fe);
// -------------------------------------------------------------------------------------------------------

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     BROADCASTS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Repeats a plain SoA array at every integration point.
 *
 * @param[in]  arr Plain nrows x ncols array.
 * @param[in]  nip Number of integration points.
 * @param[out] res Gauss array nrows x ncols at nip points.
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_from_oarr_to(const oarr_t* arr, uint64_t nip, feoarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Repeats a Gauss scalar over an nrows x ncols matrix at every point.
 *
 * @param[in]  num   Gauss scalar (1 x 1).
 * @param[in]  nrows Rows of the result.
 * @param[in]  ncols Columns of the result.
 * @param[out] res   Gauss array (may not alias @p num).
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_bcast_to(const feoarr_t* num, uint64_t nrows, uint64_t ncols, feoarr_t* res);
// -------------------------------------------------------------------------------------------------------

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     LINEAR ALGEBRA     ----------------------------------------
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Transposes the matrix at every point.
 *
 * @param[in]  fe  Gauss array nrows x ncols.
 * @param[out] res Gauss array ncols x nrows (may alias @p fe).
 *
 * @return DN_OK, or a DN_ERR_* status (the result is then unspecified but freeable).
 */
int fearr_transpose_to(const feoarr_t* fe, feoarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @name Per-point matrix products
 * res_ip = a_ip b_ip at every point; F is a Gauss array, O a plain array (the same at every point).
 * All results may alias an operand. Return DN_OK or a DN_ERR_* code.
 * @{
 */

/**
 * @brief Gauss times Gauss.
 *
 * @param[in]  a   Gauss array n x q.
 * @param[in]  b   Gauss array q x m at the same number of points.
 * @param[out] res Gauss array n x m.
 * @param[in]  dhl Direction helper.
 *
 * @return Status.
 */
int fearr_matmul_FF_to(const feoarr_t* a, const feoarr_t* b, feoarr_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Gauss times plain (one oarr_t product on the reinterpreted nip*n x q array).
 *
 * @param[in]  a   Gauss array n x q.
 * @param[in]  b   Plain array q x m.
 * @param[out] res Gauss array n x m.
 * @param[in]  dhl Direction helper.
 *
 * @return Status.
 */
int fearr_matmul_FO_to(const feoarr_t* a, const oarr_t* b, feoarr_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Plain times Gauss (through transposes: (a b_ip)^T = b_ip^T a^T).
 *
 * @param[in]  a   Plain array n x q.
 * @param[in]  b   Gauss array q x m.
 * @param[out] res Gauss array n x m.
 * @param[in]  dhl Direction helper.
 *
 * @return Status.
 */
int fearr_matmul_OF_to(const oarr_t* a, const feoarr_t* b, feoarr_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @name Per-point dot products (sum of elementwise products)
 * res_ip = sum_e a_ip[e] b[e], over the column-major entries of equally sized operands.
 * @{
 */

/**
 * @brief Gauss dot plain: one oarr_t product a.arr (nip x N) times b as an N x 1 vector.
 *
 * @param[in]  a   Gauss array with N entries per point.
 * @param[in]  b   Plain array with N entries.
 * @param[out] res Gauss scalar (may alias @p a).
 * @param[in]  dhl Direction helper.
 *
 * @return Status.
 */
int fearr_dot_product_FO_to(const feoarr_t* a, const oarr_t* b, feoarr_t* res,
                            dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Gauss dot Gauss.
 *
 * @param[in]  a   Gauss array with N entries per point.
 * @param[in]  b   Gauss array with N entries per point, same number of points.
 * @param[out] res Gauss scalar (may alias an operand).
 * @param[in]  dhl Direction helper.
 *
 * @return Status.
 */
int fearr_dot_product_FF_to(const feoarr_t* a, const feoarr_t* b, feoarr_t* res,
                            dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Gauss integration: res = sum_ip w_ip val_ip (one product w^T val.arr).
 *
 * @param[in]  val Gauss array nrows x ncols.
 * @param[in]  w   Gauss scalar (weights, possibly OTI) at the same number of points.
 * @param[out] res Plain nrows x ncols array.
 * @param[in]  dhl Direction helper.
 *
 * @return Status.
 */
int fearr_integrate_to(const feoarr_t* val, const feoarr_t* w, oarr_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @name Gauss determinant
 * @{
 */

/**
 * @brief Determinant at every point, with the singular= rule of oarr_det_ex_to().
 *
 * Closed forms for n <= 3 (batched over the points; exact whatever the real part, both modes): with
 * OARR_DET_ERROR a point whose real determinant is exactly 0 takes the LU's test, so an exactly singular
 * real part (an exactly zero pivot) gives dgetrf's info > 0 and @p res untouched, and an underflowed
 * determinant keeps its value; with OARR_DET_EXACT the value. For n >= 4 the batched determinant
 * over the points (oarr_det_nd_to(), no per-point copies): the LU path with OARR_DET_ERROR (info > 0
 * for the first point, in order, whose real part is singular), Bird's algorithm with OARR_DET_EXACT.
 * n = 0 gives 1 at every point.
 *
 * @param[in]  fe       Gauss array n x n.
 * @param[in]  singular OARR_DET_ERROR or OARR_DET_EXACT.
 * @param[out] res      Gauss scalar (may alias @p fe).
 * @param[in]  dhl      Direction helper.
 *
 * @return Status (DN_ERR_ARGUMENT for another @p singular).
 */
int fearr_det_ex_to(const feoarr_t* fe, int32_t singular, feoarr_t* res, dhelpl_t dhl);

/**
 * @brief fearr_det_ex_to() with OARR_DET_ERROR (the default).
 *
 * @param[in]  fe  Gauss array n x n.
 * @param[out] res Gauss scalar (may alias @p fe).
 * @param[in]  dhl Direction helper.
 *
 * @return Status (info > 0: an exactly singular real part at some point; or a size error).
 */
int fearr_det_to(const feoarr_t* fe, feoarr_t* res, dhelpl_t dhl);

/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Inverse at every point.
 *
 * Closed forms for n <= 3 (batched); for larger n the batched inverse over the points (oarr_inv_to()
 * on the (nip, n, n) stack, no per-point copies). The real part of every point's matrix must be
 * nonsingular (for n <= 3, a zero real determinant gives inf/nan coefficients, as the real division
 * does; for n > 3 the status reports the first such point).
 *
 * @param[in]  fe  Gauss array n x n.
 * @param[out] res Gauss array n x n (may alias @p fe).
 * @param[in]  dhl Direction helper.
 *
 * @return Status.
 */
int fearr_inv_to(const feoarr_t* fe, feoarr_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Solves K X = B at every point (7c): the batched solve over the points (oarr_solve_to() on the
 *        (nip, n, n) and (nip, n, m) stacks).
 *
 * @param[in]  K   Gauss array n x n.
 * @param[in]  b   Gauss array n x m at the same number of points.
 * @param[out] x   Gauss array n x m (may alias @p K or @p b).
 * @param[in]  dhl Direction helper.
 *
 * @return DN_OK, DN_ERR_SIZE, DN_ERR_MEMORY, or info > 0 (the first point, in order, whose real part
 *         is singular).
 */
int fearr_solve_to(const feoarr_t* K, const feoarr_t* b, feoarr_t* x, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


#endif
