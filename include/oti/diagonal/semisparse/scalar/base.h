#ifndef OTI_DIAGONAL_SCALAR_BASE_H
#define OTI_DIAGONAL_SCALAR_BASE_H

// Diagonal semi-sparse scalar: workspace, memory, access, truncation, and full <-> diagonal
// conversions. Every C entry point returns an oti_status (zero exit() calls).

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     WORKSPACE     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Returns the calling thread's reusable scratch workspace (freed on thread exit).
 */
sshelp_ws_t* dssoti_ws(void);

/**
 * @brief Frees the calling thread's scratch workspace buffers immediately.
 */
void dssoti_ws_release(void);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

dssotinum_t dssoti_init(void);
int         dssoti_create_empty_to(const bases_t* bases, bases_t k, ord_t trc_order,
                                   dssotinum_t* res);
dssotinum_t dssoti_create_empty(const bases_t* bases, bases_t k, ord_t trc_order);
dssotinum_t dssoti_create_r(coeff_t re, ord_t trc_order);

/**
 * @brief Creates pure imaginary unit e_base^order (1 <= base <= 65535, order <= _MAXORDER_OTI).
 */
int         dssoti_e_base_to(bases_t base, ord_t order, ord_t trc_order, dssotinum_t* res);
dssotinum_t dssoti_e_base(bases_t base, ord_t order, ord_t trc_order);

/**
 * @brief Creates imaginary unit along global (idx, order). Rejects mixed cross-terms (OTI_ERR_INDEX).
 */
int         dssoti_e_to(imdir_t idx, ord_t order, ord_t trc_order, dssotinum_t* res);
dssotinum_t dssoti_e(imdir_t idx, ord_t order, ord_t trc_order);

int         dssoti_reserve(dssotinum_t* num, bases_t cap, ord_t trc_order);
void        dssoti_free(dssotinum_t* num);
int         dssoti_copy_to(const dssotinum_t* num, dssotinum_t* res);
dssotinum_t dssoti_copy(const dssotinum_t* num);

int         dssoti_add_bases(const bases_t* bases, bases_t k, dssotinum_t* num);
void        dssoti_set_r(coeff_t val, dssotinum_t* num);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

coeff_t dssoti_get_item_base(bases_t base, ord_t order, const dssotinum_t* num);
int     dssoti_set_item_base(coeff_t val, bases_t base, ord_t order, dssotinum_t* num);
coeff_t dssoti_get_deriv_base(bases_t base, ord_t order, const dssotinum_t* num);

coeff_t dssoti_get_item(imdir_t idx, ord_t order, const dssotinum_t* num);
int     dssoti_set_item(coeff_t val, imdir_t idx, ord_t order, dssotinum_t* num);
coeff_t dssoti_get_deriv(imdir_t idx, ord_t order, const dssotinum_t* num);

// -------------------------------------------------------------------------------------------------------
// -----------------------------------     TRUNCATION & COMPACTION     -----------------------------------
// -------------------------------------------------------------------------------------------------------

int dssoti_truncate_order(ord_t new_trc, dssotinum_t* num);
int dssoti_compact(dssotinum_t* num);
int dssoti_is_equal(const dssotinum_t* a, const dssotinum_t* b, coeff_t tol);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     FULL <-> DIAGONAL CONVERSIONS     -------------------------------
// -------------------------------------------------------------------------------------------------------

/** @brief Projects a semi-sparse scalar onto its pure diagonal terms (drops cross-terms). */
int         dssoti_from_ssoti_to(const ssotinum_t* src, dssotinum_t* res);
dssotinum_t dssoti_from_ssoti(const ssotinum_t* src);

/** @brief Losslessly embeds a diagonal scalar into a semi-sparse scalar (zero cross-terms). */
int        dssoti_to_ssoti_to(const dssotinum_t* src, ssotinum_t* res);
ssotinum_t dssoti_to_ssoti(const dssotinum_t* src);

/** @brief Projects a dense scalar onto its pure diagonal terms (drops cross-terms). */
int         dssoti_from_oti_to(const otinum_t* src, dssotinum_t* res);
dssotinum_t dssoti_from_oti(const otinum_t* src);

/** @brief Losslessly embeds a diagonal scalar into a dense scalar (zero cross-terms). */
int      dssoti_to_oti_to(const dssotinum_t* src, otinum_t* res);
otinum_t dssoti_to_oti(const dssotinum_t* src);

/** @brief Projects a sparse scalar onto its pure diagonal terms (monotone scan, drops cross-terms). */
int         dssoti_from_soti_to(const sotinum_t* src, dssotinum_t* res);
dssotinum_t dssoti_from_soti(const sotinum_t* src);

/** @brief Losslessly embeds a diagonal scalar into a sparse scalar (closed-form hockey-stick). */
int       dssoti_to_soti_to(const dssotinum_t* src, sotinum_t* res, dhelpl_t dhl);
sotinum_t dssoti_to_soti(const dssotinum_t* src, dhelpl_t dhl);

#endif
