#ifndef OTI_DIAGONAL_DENSE_CSR_H
#define OTI_DIAGONAL_DENSE_CSR_H

// Diagonal dense sparse matrices (LIL triplet builder of dotinum_t + OTI_META_DIAG_DENSE CSR view).

typedef struct {
    dotinum_t* p_val;
    uint64_t*  p_row;
    uint64_t*  p_col;
    uint64_t*  p_slot;
    uint64_t   nnz;
    uint64_t   cap;
    uint64_t   nslot;
    uint64_t   nrows;
    uint64_t   ncols;
} lild_t;

typedef csrdss_t csrd_t;

lild_t           lild_init(uint64_t nrows, uint64_t ncols);
void             lild_free(lild_t* lil);
const dotinum_t* lild_get(const lild_t* lil, uint64_t i, uint64_t j);
int              lild_set(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val);
int              lild_set_r(lild_t* lil, uint64_t i, uint64_t j, coeff_t val);
int              lild_add(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val);
int              lild_add_block(lild_t* lil, const uint64_t* rows, uint64_t nr,
                                const uint64_t* cols, uint64_t nc, const oarrd_t* blk);
int              lild_copy_to(const lild_t* src, lild_t* dst);
ord_t            lild_trc_order(const lild_t* lil);
int              lild_sorted(const lild_t* lil, uint64_t* perm, int64_t* indptr);
int              lild_to_csr(const lild_t* lil, oarrd_t* val, int64_t* indices, int64_t* indptr);

#endif
