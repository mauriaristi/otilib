# Diagonal C declarations: CSR builder and view.
# GENERATED from include/oti/diagonal/semisparse/**/*.h (PLAN-diagonal.md) by
# tools/gen_diagonal_pxi.py; re-run it when a diagonal header changes.
# Do not edit by hand.
cdef extern from "oti/diagonal/semisparse.h" nogil:

    # csr/csr.h
    cdef enum:
        CSRDSS_OK
        CSRDSS_ERR_SIZE
        CSRDSS_ERR_INDEX
        CSRDSS_ERR_SET
        CSRDSS_ERR_ORDER

    ctypedef struct lildss_t:
        dssotinum_t* p_val
        uint64_t* p_row
        uint64_t* p_col
        uint64_t* p_slot
        uint64_t nnz
        uint64_t cap
        uint64_t nslot
        uint64_t nrows
        uint64_t ncols

    ctypedef struct csrdss_t:
        const oarrdss_t* p_val
        const int64_t* p_indices
        const int64_t* p_indptr
        uint64_t nrows
        uint64_t ncols

    lildss_t lildss_init(uint64_t nrows, uint64_t ncols)
    void lildss_free(lildss_t* lil)
    const dssotinum_t* lildss_get(const lildss_t* lil, uint64_t i, uint64_t j)
    int lildss_set(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val)
    int lildss_set_r(lildss_t* lil, uint64_t i, uint64_t j, coeff_t val)
    int lildss_add(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val)
    int lildss_add_block(lildss_t* lil, const uint64_t* rows, uint64_t nr, const uint64_t* cols,
                         uint64_t nc, const oarrdss_t* blk)
    int lildss_copy_to(const lildss_t* src, lildss_t* dst)
    ord_t lildss_trc_order(const lildss_t* lil)
    int lildss_sorted(const lildss_t* lil, uint64_t* perm, int64_t* indptr)
    int lildss_to_csr(const lildss_t* lil, oarrdss_t* val, int64_t* indices, int64_t* indptr)
    int csrdss_check(const csrdss_t* K)
    int csrdss_to_dense(const csrdss_t* K, oarrdss_t* res)
    int csrdss_matmul_to(const csrdss_t* K, const oarrdss_t* x, oarrdss_t* res)
    int csrdss_solve_init(const csrdss_t* K, const oarrdss_t* b, oarrdss_t* u)
    int csrdss_solve_rhs(const csrdss_t* K, oarrdss_t* u, ord_t n)
