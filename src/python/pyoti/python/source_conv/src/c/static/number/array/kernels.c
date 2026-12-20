// Static array kernels and element helpers, k = {nbases}, p = {oti_order} (PLAN-ndarray.md Phase 10 item 3).
//
// {arr_type} is a dense SoA array (oarr_t) with nact = {nbases} and trc_order = {oti_order} fixed: {nblocks}
// blocks of nrows x ncols elements (F order inside a block), block 0 the real part, then the
// directions in dense colex order, which is also the field order of {num_type} (the layout asserts
// of scalar/structures.h). The helpers below gather one element into a {num_type} and scatter it
// back; the generated block kernels (block_kernel_writer.py) run the products. Every function of the
// static array API keeps act_order = trc_order on the arrays it creates or writes, so all {nblocks}
// blocks are live, as the fields of a static scalar are.

_Static_assert(sizeof({num_type}) == {nblocks} * sizeof(coeff_t),
               "{num_type}: one field per dense block");

/// Number of blocks of a {arr_type} (1 + the directions of orders 1..{oti_order} over {nbases} bases).
#define {module_name_upper}_NBLOCKS {nblocks}


// ****************************************************************************************************
// Gathers element e (storage index, F order) of arr into x.
static inline void {arr_func}_gather(const {arr_type}* arr, uint64_t e, {num_type}* x){{

    const coeff_t* src = oarr_data(arr) + e;
    coeff_t* dst = (coeff_t*)x;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{
        dst[d] = src[d * bs];
    }}

}}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Scatters x into element e (storage index) of arr.
static inline void {arr_func}_scatter(const {num_type}* x, uint64_t e, {arr_type}* arr){{

    const coeff_t* src = (const coeff_t*)x;
    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{
        dst[d * bs] = src[d];
    }}

}}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Sets element e (storage index) of arr to the real value val (directions zero).
static inline void {arr_func}_scatter_r(coeff_t val, uint64_t e, {arr_type}* arr){{

    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    dst[0] = val;

    for (d = 1; d < {module_name_upper}_NBLOCKS; d++){{
        dst[d * bs] = 0.0;
    }}

}}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of matrix element (i, j): F order inside a block.
static inline uint64_t {arr_func}_at(const {arr_type}* arr, uint64_t i, uint64_t j){{

    return i + j * oarr_nrows(arr);

}}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of the 1.x linear index k (row-major: k = j + i * ncols); k < size.
static inline uint64_t {arr_func}_at_rm(const {arr_type}* arr, uint64_t k){{

    uint64_t ncols = oarr_ncols(arr);

    return {arr_func}_at(arr, k / ncols, k % ncols);

}}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Index into a darr_t (row-major) of storage index e of an array with nrows rows.
static inline uint64_t {arr_func}_darr_at(const {arr_type}* arr, const darr_t* real, uint64_t e){{

    uint64_t nrows = oarr_nrows(arr);

    return (e / nrows) + (e % nrows) * real->ncols;

}}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Keeps every block live after a write (act_order = trc_order; see the file comment).
static inline void {arr_func}_pin({arr_type}* arr){{

    if (arr->meta != NULL){{
        oarr_set_act_order(arr, {oti_order});
    }}

}}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Tells whether two arrays share their buffer (static arrays are compact and never partial views).
static inline int {arr_func}_alias(const {arr_type}* a, const {arr_type}* b){{

    return oarr_data(a) != NULL && oarr_data(a) == oarr_data(b);

}}
// ----------------------------------------------------------------------------------------------------


// Generated block kernels (src/python/pyoti/python/block_kernel_writer.py, library_source()).
{block_kernels_src}
