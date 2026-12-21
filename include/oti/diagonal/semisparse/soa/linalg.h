#ifndef OTI_DIAGONAL_SOA_LINALG_H
#define OTI_DIAGONAL_SOA_LINALG_H

// Diagonal semi-sparse SoA linear algebra (Tier 1 batched dgetrs + Tier 2 residual lifting).
// No dhelpl_t parameter; zero precomputed tables.

#ifndef OARR_DET_ERROR
#define OARR_DET_ERROR 0 ///< Exactly singular real part returns info > 0.
#define OARR_DET_EXACT 1 ///< Bird's division-free algorithm at every n.
#endif

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TIER 1     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

int  oarrdss_lu_factor(const oarrdss_t* A, oarrdss_lu_t* lu);
void oarrdss_lu_free(oarrdss_lu_t* lu);
int  oarrdss_lu_solve(const oarrdss_lu_t* lu, const oarrdss_t* b, oarrdss_t* x);

int  oarrdss_solve_to(const oarrdss_t* K, const oarrdss_t* b, oarrdss_t* x);
int  oarrdss_inv_to(const oarrdss_t* A, oarrdss_t* res);

int  oarrdss_det_ex_to(const oarrdss_t* A, int32_t singular, dssotinum_t* res);
int  oarrdss_det_to(const oarrdss_t* A, dssotinum_t* res);
int  oarrdss_det_nd_to(const oarrdss_t* A, int32_t singular, oarrdss_t* res);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TIER 2     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_eigh_to(const oarrdss_t* A, int32_t lower, int32_t eigvals_only, double tol,
                    oarrdss_t* w, oarrdss_t* V);

int oarrdss_geigh_to(const oarrdss_t* K, const oarrdss_t* M, int32_t lower,
                     const int64_t* subset_idx, int64_t n_subset, int32_t eigvals_only, double tol,
                     oarrdss_t* w, oarrdss_t* V);

int oarrdss_qr_to(const oarrdss_t* A, double tol, oarrdss_t* Q, oarrdss_t* R);

int oarrdss_lstsq_to(const oarrdss_t* A, const oarrdss_t* b, double tol, oarrdss_t* x);

int oarrdss_svd_to(const oarrdss_t* A, int32_t compute_uv, double tol,
                   oarrdss_t* U, oarrdss_t* s, oarrdss_t* Vt);

#endif
