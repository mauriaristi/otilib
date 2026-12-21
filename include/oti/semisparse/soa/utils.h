#ifndef OTI_SEMISPARSE_SOA_UTILS_H
#define OTI_SEMISPARSE_SOA_UTILS_H

// Semi-sparse SoA arrays: order and derivative plumbing, trunc_dot / trunc_sub / dot_product,
// rom_eval, interp1d, moving_average, inv_block (PLAN-semisparse-sparse-leveling.md, Phase 2).
//
// inv_block needs no kernel of its own: its block recurrence is oarrss_inv_to() (one LU of the real
// part, then one multi-RHS solve per order). Global-layout conventions are those of
// include/oti/semisparse/scalar/utils.h. Results over two operands use the union of their active
// sets and the larger truncation order, like every other semi-sparse binary operation.


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     EXTRACTION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Extracts, in every element, the coefficients that contain a direction.
 *
 * Elementwise ssoti_extract_im_to() (same result as arrso_extract_im()): the result keeps the
 * active set, its truncation order is trc_order - order, and its real block is the direction's
 * block. Order 0 copies the array; a direction of order above act_order gives a real zero array.
 *
 * @param[in]     idx   Global direction index.
 * @param[in]     order Direction order.
 * @param[in]     arr   Array.
 * @param[in,out] res   Result; may alias @p arr.
 */
int oarrss_extract_im_to(imdir_t idx, ord_t order, const oarrss_t* arr, oarrss_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Extracts, in every element, the derivatives that contain a direction.
 *
 * Elementwise ssoti_extract_deriv_to() (same result as arrso_extract_deriv()).
 *
 * @param[in]     idx   Global direction index.
 * @param[in]     order Direction order.
 * @param[in]     arr   Array.
 * @param[in,out] res   Result; may alias @p arr.
 */
int oarrss_extract_deriv_to(imdir_t idx, ord_t order, const oarrss_t* arr, oarrss_t* res);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TRUNCATED ALGEBRA     -------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Truncated matrix product: the order (orda + ordb) part of A_orda B_ordb.
 *
 * res = sum over order-@p orda directions i of A and order-@p ordb directions j of B of
 * A_i B_j e(i * j), where A_0 / B_0 are the real blocks (the sparse csrmatrix_trunc_matmul(),
 * soti_trunc_gem_oo_to() per entry). Every other order of the result is zero; the result is over
 * the union of the active sets with the larger truncation order, and is zero when
 * orda + ordb exceeds it. One dgemm per order-@p orda direction of A, against all the order-@p ordb
 * blocks of B at once (they are contiguous), scattered through the local product table.
 *
 * @param[in]     orda Order taken from @p A.
 * @param[in]     A    Left matrix, nrows x ninner.
 * @param[in]     ordb Order taken from @p B.
 * @param[in]     B    Right matrix, ninner x ncols.
 * @param[in,out] res  Result, nrows x ncols; may alias @p A or @p B.
 * @param[in]     dhl  Direction helper list.
 *
 * @return 0, or OTI_LINALG_ERR_SIZE for incompatible shapes or a LAPACK dimension overflow.
 */
int oarrss_trunc_matmul_OO_to(ord_t orda, const oarrss_t* A, ord_t ordb, const oarrss_t* B,
                              oarrss_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Truncated subtraction: keeps only the order-@p order part of A - B.
 *
 * Elementwise ssoti_trunc_sub_to() (same result as arrso_trunc_sub_OO_to()).
 *
 * @param[in]     order Order to keep.
 * @param[in]     A     First operand.
 * @param[in]     B     Second operand, same shape.
 * @param[in,out] res   Result; may alias either operand.
 *
 * @return 0, or OTI_LINALG_ERR_SIZE when the shapes differ.
 */
int oarrss_trunc_sub_OO_to(ord_t order, const oarrss_t* A, const oarrss_t* B, oarrss_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Sum of elementwise products of two arrays with the same number of elements.
 *
 * res = sum_e A[e] B[e] over the column-major element index e (the vector dot product; for arrays
 * of equal shape, or vectors, this is the pairing arrso_dotproduct_OO() makes). Table-driven over
 * the union set: coefficient pair (i, j) contributes <A_i, B_j> to direction i * j.
 *
 * @param[in]     A   First operand.
 * @param[in]     B   Second operand, A->size == B->size.
 * @param[in,out] res Result scalar.
 * @param[in]     dhl Direction helper list.
 *
 * @return 0, or OTI_LINALG_ERR_SIZE when the sizes differ.
 */
int oarrss_dot_product_OO_to(const oarrss_t* A, const oarrss_t* B, ssotinum_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ROM EVALUATION     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Evaluates the Taylor polynomial of every element at a perturbation of the active bases.
 *
 * Elementwise ssoti_rom_eval() (the values of arrso_taylor_integrate()). The result is real
 * (no bases, truncation order 0).
 *
 * @param[in]     arr    Array.
 * @param[in]     deltas Perturbation of each active base (local order), length arr->nbases.
 * @param[in,out] res    Real result, same shape; may alias @p arr.
 */
int oarrss_rom_eval_to(const oarrss_t* arr, const coeff_t* deltas, oarrss_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Evaluates a scalar at broadcast n-D OTI SoA array deltas into an oarrss_t.
 *
 * @param[in]     num     Scalar to evaluate.
 * @param[in]     bases   Supplied base labels, length @p nb.
 * @param[in]     nb      Number of supplied bases.
 * @param[in]     deltas  Array of @p nb oarrss_t pointers.
 * @param[in]     trc_out Output truncation order (<= _MAXORDER_OTI).
 * @param[in,out] res     Result array of broadcast delta shape; may alias any delta.
 * @param[in]     dhl     Direction helper list.
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT, OTI_ERR_INDEX, OTI_ERR_SHAPE, OTI_ERR_READONLY, or OTI_ERR_MEMORY.
 */
int ssoti_rom_eval_oti_to(const ssotinum_t* num, const bases_t* bases, bases_t nb,
                          const oarrss_t* const* deltas, ord_t trc_out, oarrss_t* res,
                          dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Evaluates an n-D oarrss_t at one real point into a new retained ndarr_t.
 *
 * @param[in]  arr    Array (any rank or view).
 * @param[in]  bases  Supplied base labels, length @p nb.
 * @param[in]  nb     Number of supplied bases.
 * @param[in]  deltas Real perturbation per supplied base, length @p nb.
 * @param[out] res    New retained real ndarr_t matching @p arr shape (release via nd_release()).
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT, OTI_ERR_SIZE, or OTI_ERR_MEMORY.
 */
int oarrss_rom_eval_real_1pt_to(const oarrss_t* arr, const bases_t* bases, bases_t nb,
                                const coeff_t* deltas, ndarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Evaluates an n-D oarrss_t at broadcast real ndarr_t deltas into a new retained ndarr_t.
 *
 * @param[in]  arr    Array (any rank or view).
 * @param[in]  bases  Supplied base labels, length @p nb.
 * @param[in]  nb     Number of supplied bases.
 * @param[in]  deltas Array of @p nb real OTI_F64 descriptor pointers.
 * @param[in]  mode   OTI_ROM_OUTER (S_pts + S_F) or OTI_ROM_ELEMENTWISE (broadcast(S_F, S_pts)).
 * @param[out] res    New retained real ndarr_t (release via nd_release()).
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT, OTI_ERR_DTYPE, OTI_ERR_SHAPE, OTI_ERR_SIZE, or OTI_ERR_MEMORY.
 */
int oarrss_rom_eval_real_to(const oarrss_t* arr, const bases_t* bases, bases_t nb,
                            const ndarr_t* const* deltas, int32_t mode, ndarr_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Evaluates an n-D oarrss_t at broadcast OTI SoA array deltas into an oarrss_t.
 *
 * @param[in]     arr     Array (any rank or view).
 * @param[in]     bases   Supplied base labels, length @p nb.
 * @param[in]     nb      Number of supplied bases.
 * @param[in]     deltas  Array of @p nb oarrss_t pointers.
 * @param[in]     trc_out Output truncation order (<= _MAXORDER_OTI).
 * @param[in]     mode    OTI_ROM_OUTER (S_pts + S_F) or OTI_ROM_ELEMENTWISE (broadcast(S_F, S_pts)).
 * @param[in,out] res     Result array; may alias @p arr or any delta.
 * @param[in]     dhl     Direction helper list.
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT, OTI_ERR_INDEX, OTI_ERR_SHAPE, OTI_ERR_SIZE, OTI_ERR_BUSY,
 *         OTI_ERR_READONLY, or OTI_ERR_MEMORY.
 */
int oarrss_rom_eval_oti_to(const oarrss_t* arr, const bases_t* bases, bases_t nb,
                           const oarrss_t* const* deltas, ord_t trc_out, int32_t mode,
                           oarrss_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     GLOBAL LAYOUTS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Writes every coefficient (or derivative) of an array in the layout of matso.get_all_ims().
 *
 * @p out is a C-ordered (C(nbasis+order, order), nrows, ncols) array: out[d, r, c] holds the
 * coefficient of global position d (see ssoti_get_all_ims_to()) of element (r, c). For a rank above
 * 2 it is the C-ordered (C(nbasis+order, order), *shape) array. The function zeroes @p out first.
 * Directions of order above @p order or with a base above @p nbasis are skipped.
 *
 * @param[in]  arr    Array (any rank, layout or view).
 * @param[in]  nbasis Number of global bases of the layout.
 * @param[in]  order  Highest order of the layout.
 * @param[in]  derivs Nonzero to write derivatives.
 * @param[out] out    Layout, C(nbasis+order, order) * oarrss_size(arr) reals.
 *
 * @return OTI_OK, or a negative OTI_ERR_* status.
 */
int oarrss_get_all_ims_to(const oarrss_t* arr, bases_t nbasis, ord_t order, int derivs,
                          coeff_t* out);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Largest global base used by a nonzero order-@p p coefficient of any element.
 *
 * @param[in] p   Order, p >= 1.
 * @param[in] arr Array.
 *
 * @return The base label, or 0 when every order-@p p block is zero.
 */
bases_t oarrss_order_max_base(ord_t p, const oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Writes the order-@p p blocks of an array side by side in global index order.
 *
 * @p out is a row-major nrows x (ncols * width) matrix: out[r, c + ncols * g] is the coefficient
 * of element (r, c) along the order-p direction with global index g (the layout of the sparse
 * get_order_im_array()). The function zeroes @p out first; directions with g >= @p width are
 * skipped. Order 0 writes the real block (width 1). Ranks 0 and 1 use their n x 1 matricization;
 * rank > 2 is refused with OTI_ERR_SHAPE.
 *
 * @param[in]  p     Order.
 * @param[in]  arr   Array, rank <= 2.
 * @param[in]  width Number of global directions in @p out.
 * @param[out] out   Matrix, nrows * ncols * width reals.
 *
 * @return OTI_OK, OTI_ERR_SHAPE (rank > 2), or a negative OTI_ERR_* status.
 */
int oarrss_get_order_im_array_to(ord_t p, const oarrss_t* arr, ndir_t width, coeff_t* out);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Adds order-@p p coefficients given side by side in global index order to an array.
 *
 * The inverse layout of oarrss_get_order_im_array_to(): element (r, c) gets
 * in[r, c + ncols * g] added along the global direction (g, p). The active set grows by the bases
 * of every direction with a nonzero value, and the truncation order is raised to @p p when lower
 * (the sparse set_order_im_from_array()). Order 0 adds to the real block. Rank > 2 is refused with
 * OTI_ERR_SHAPE (array unchanged).
 *
 * @param[in]     p     Order.
 * @param[in]     in    Row-major nrows x (ncols * width) matrix.
 * @param[in]     width Number of global directions in @p in.
 * @param[in,out] arr   Array, rank <= 2 (root, or view that already holds the required layout).
 *
 * @return OTI_OK, OTI_ERR_SHAPE (rank > 2), OTI_ERR_BUSY, OTI_ERR_READONLY, or OTI_ERR_*.
 */
int oarrss_add_order_im_array(ord_t p, const coeff_t* in, ndir_t width, oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FILTERS AND INTERPOLATION     -----------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Moving-average filter over the flattened array, as the sparse moving_average().
 *
 * With n = arr->size and the window [k - l, k + r) (l = size - size/2 - 1, r = size - l), output
 * element k is (1/size) times the window sum, where the window positions outside [0, n) repeat the
 * first or last element. The filter is linear with real weights, so it is applied to every
 * direction block alike. The result is an n x 1 column over the same active set.
 *
 * @param[in]     arr  Array (flattened column-major).
 * @param[in]     size Window size, >= 1.
 * @param[in,out] res  Result, n x 1; must not alias @p arr.
 *
 * @return 0, or OTI_LINALG_ERR_SIZE when size is 0.
 */
int oarrss_moving_average_to(const oarrss_t* arr, uint64_t size, oarrss_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Linear 1-D interpolation of an OTI scalar, as the sparse interp1d().
 *
 * xvals and yvals are columns (element (i, 0)); the real parts of xvals must be strictly
 * increasing. Below the first or above the last real abscissa the result is the first or last
 * ordinate; otherwise it is m (x - x_i) + y_i with m = (y_{i+1} - y_i) / (x_{i+1} - x_i), in OTI
 * arithmetic, on the interval that brackets x.re.
 *
 * @param[in]     xvals Abscissas, n x 1 (n >= 1).
 * @param[in]     yvals Ordinates, at least n rows.
 * @param[in]     x     Point.
 * @param[in,out] res   Result; may alias @p x.
 * @param[in]     dhl   Direction helper list.
 *
 * @return 0, or OTI_LINALG_ERR_SIZE when xvals is empty or yvals has fewer rows.
 */
int oarrss_interp1d_o_to(const oarrss_t* xvals, const oarrss_t* yvals, const ssotinum_t* x,
                         ssotinum_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Elementwise linear 1-D interpolation of an array (oarrss_interp1d_o_to() per element).
 *
 * @param[in]     xvals Abscissas, n x 1.
 * @param[in]     yvals Ordinates, at least n rows.
 * @param[in]     X     Points.
 * @param[in,out] res   Result, same shape as @p X; must not alias @p X.
 * @param[in]     dhl   Direction helper list.
 *
 * @return 0, or OTI_LINALG_ERR_SIZE as oarrss_interp1d_o_to().
 */
int oarrss_interp1d_O_to(const oarrss_t* xvals, const oarrss_t* yvals, const oarrss_t* X,
                         oarrss_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     SPARSE ROM HELPERS     ------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Evaluates every element of a sparse arrso_t at one real point into row-major @p out.
 *
 * Validates @p bases once and builds a shared delta LUT across all elements of @p arr.
 *
 * @param[in]  arr    Sparse array.
 * @param[in]  bases  1-based global base labels, length @p nb (must be unique and nonzero).
 * @param[in]  nb     Number of supplied bases.
 * @param[in]  deltas Real perturbation per supplied base, length @p nb.
 * @param[out] out    Row-major output array, length arr->size.
 * @param[in]  dhl    Direction helper list.
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT, OTI_ERR_INDEX, or OTI_ERR_MEMORY.
 */
int arrso_rom_eval_real_1pt_to(const arrso_t* arr, const bases_t* bases, bases_t nb,
                               const coeff_t* deltas, coeff_t* out, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Converts a sparse arrso_t to an F-order oarrss_t, optionally pruned to @p keep_bases.
 *
 * Logical shape kind @p lk matches matso._lk: 0 -> 2-D (nrows, ncols), 1 -> 1-D (nrows,),
 * 2 -> 0-D (). When @p keep_bases is non-NULL, only terms whose factors are all in
 * @p keep_bases[0..nb-1] survive and trc_order is the highest surviving active order. When
 * @p keep_bases is NULL, all terms are kept and trc_order is the maximum across elements.
 *
 * @param[in]     arr        Sparse array.
 * @param[in]     lk         Logical shape kind (0, 1, or 2).
 * @param[in]     keep_bases Optional base labels to retain, length @p nb (or NULL for unpruned).
 * @param[in]     nb         Number of labels in @p keep_bases (ignored when NULL).
 * @param[in,out] res        Destination semi-sparse SoA array.
 * @param[in]     dhl        Direction helper list.
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT, OTI_ERR_INDEX, OTI_ERR_SIZE, or OTI_ERR_MEMORY.
 */
int oarrss_from_arrso_pruned(const arrso_t* arr, int32_t lk, const bases_t* keep_bases, bases_t nb,
                             oarrss_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Converts a semi-sparse oarrss_t (rank <= 2) to a sparse arrso_t with error checking.
 *
 * Precomputes the local-to-global direction map once across all elements for canonical arrays.
 *
 * @param[in]     arr Semi-sparse SoA array (ndim <= 2).
 * @param[in,out] res Destination sparse array.
 * @param[in]     dhl Direction helper list.
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT, OTI_ERR_SIZE (ndim > 2 or global rank overflow), or OTI_ERR_MEMORY.
 */
int oarrss_to_arrso_to(const oarrss_t* arr, arrso_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------

#endif
