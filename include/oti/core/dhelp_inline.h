#ifndef OTI_CORE_DHELP_INLINE_H
#define OTI_CORE_DHELP_INLINE_H

/**************************************************************************************************//**
@brief Get a multiplication table, building it on first use.

The table maps (direction of order `ord_small`, direction of order `ord_res-ord_small`) to the
resulting direction of order `ord_res`. Tables start with `p_arr = NULL` (see
dhelp_init_multtabls); the first call delegates to dhelp_ensure_multtabl(), which fills the table
under a pthread mutex and publishes it only once complete, so concurrent first calls from OpenMP,
pthreads, or arbitrary host threads are safe. Later calls are a single acquire load.

@param ord_res: Order of the resulting directions.
@param ord_small: Order of the row directions, with 1 <= ord_small <= ord_res/2.
@param dhl: Direction helper list.
@return Pointer to the (built) table.
******************************************************************************************************/
static inline const imdir2d_t* dhelp_get_multtabl(ord_t ord_res, ord_t ord_small, dhelpl_t dhl){

    imdir2d_t* p_tabl = &dhl.p_dh[ord_res-1].p_multtabls[ord_small-1];

    if (__atomic_load_n(&p_tabl->p_arr, __ATOMIC_ACQUIRE) == NULL){
        dhelp_ensure_multtabl(ord_res, ord_small, dhl);
    }

    return p_tabl;

}
// ----------------------------------------------------------------------------------------------------

#endif
