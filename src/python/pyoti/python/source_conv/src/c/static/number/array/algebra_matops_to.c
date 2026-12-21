
// Matrix operations. Products run the dense SoA product (oarr_matmul_OO_to(), src/c/dense/soa/) on
// the fixed-(k, p) arrays: a real operand (darr_t) becomes a real dense array (nact 0) first. The
// dense kernels take an empty direction helper list here: they rank products through the
// process-wide table cache (sshelp_get_pair()). det and invert keep the 1.x closed forms for n <= 3
// (same scalar operations, same results) and use the dense LU (oarr_det_to(), oarr_inv_to()) for
// n >= 4, where the 1.x code returned a wrong determinant and left the inverse unset.

// ****************************************************************************************************
// The empty direction helper list the dense calls take.
static dhelpl_t {arr_func}_dhl(void){{

    dhelpl_t dhl;

    dhl.p_dh  = NULL;
    dhl.ndh   = 0;
    dhl.order = NULL;

    return dhl;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// Exits on a failed dense call, as the static library does on every error.
static void {arr_func}_check(int status, const char* what){{

    if (status != DN_OK){{
        printf("ERROR: %s failed in {arr_func} (status %d).\n Exiting...\n", what, status);
        exit(OTI_undetErr);
    }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// A darr_t (row-major) as a real dense array (nact 0, trc_order {oti_order}, column-major).
static oarr_t {arr_func}_real_dense(darr_t* arr){{

    oarr_t res;
    oarr_init_empty(&res);
    coeff_t* col;
    uint64_t i, j;

    col = (coeff_t*)malloc((arr->size > 0 ? arr->size : 1) * sizeof(coeff_t));

    if (col == NULL){{
        printf("ERROR: Not enough memory to handle {arr_func}.\n Exiting...\n");
        exit(OTI_OutOfMemory);
    }}

    for (i = 0; i < arr->nrows; i++){{
        for (j = 0; j < arr->ncols; j++){{
            col[i + j * arr->nrows] = arr->p_data[j + i * arr->ncols];
        }}
    }}

    {arr_func}_check(oarr_from_real_to(col, arr->nrows, arr->ncols, {oti_order}, &res),
                     "oarr_from_real_to");
    free(col);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// Gathers the n x n matrix arr row-major into a (the 1.x linear order of the closed forms).
static void {arr_func}_gather_rm({arr_type}* arr, uint64_t n, {num_type}* a){{

    uint64_t k;

    for (k = 0; k < n * n; k++){{
        {arr_func}_gather(arr, {arr_func}_at_rm(arr, k), &a[k]);
    }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// res = m0 * m3 - m1 * m2 (the 1.x 2 x 2 determinant).
static void {arr_func}_det2({num_type}* m0, {num_type}* m1, {num_type}* m2, {num_type}* m3,
                            {num_type}* res){{

    {num_type} tmp1, tmp2;

    {num_func}_mul_oo_to(m0, m3, &tmp1);
    {num_func}_mul_oo_to(m1, m2, &tmp2);
    {num_func}_sub_oo_to(&tmp1, &tmp2, res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// The 1.x n x n determinant formula (rule of Sarrus) on the row-major elements a; exact for n == 3.
static void {arr_func}_det_sarrus({num_type}* a, uint64_t n, {num_type}* res){{

    uint64_t i, j;
    {num_type} tmp1, tmp2, tmp3;

    {num_func}_set_r( 0.0, &tmp3);

    for (j = 0; j < n; j++){{

        {num_func}_set_o(&a[j], &tmp1);

        for (i = 1; i < n; i++){{
            {num_func}_mul_oo_to(&tmp1, &a[ ((i + j) % n) + i * n], &tmp2);
            {num_func}_set_o( &tmp2, &tmp1);
        }}

        {num_func}_sum_oo_to(&tmp1, &tmp3, &tmp2);
        {num_func}_set_o( &tmp2, &tmp3);

    }}

    for (j = 0; j < n; j++){{

        {num_func}_set_o(&a[n - 1 - j], &tmp1);

        for (i = 1; i < n; i++){{
            {num_func}_mul_oo_to(&tmp1, &a[ (n - 1 - (i + j) % n) + i * n], &tmp2);
            {num_func}_set_o( &tmp2, &tmp1);
        }}

        {num_func}_sub_oo_to(&tmp3, &tmp1, &tmp2);
        {num_func}_set_o( &tmp2, &tmp3);

    }}

    {num_func}_set_o(&tmp3, res);

}}
// ----------------------------------------------------------------------------------------------------

// 1. Vector operations.
// 1.1.  Dot product.
// 1.1.1  dotproduct(O,O)
// ****************************************************************************************************
void {arr_func}_dotproduct_OO_to({arr_type}* arr1, {arr_type}* arr2, {num_type}* res){{

    uint64_t i;
    {num_type} tmp, x, y;

    // check for dimensions.
    {arr_func}_dimCheck_OO_samesize( arr1, arr2 );

    {num_func}_set_r( 0.0, &tmp);

    // Elements paired by their 1.x linear (row-major) index.
    for ( i = 0; i < oarr_size(arr1); i++){{

        {arr_func}_gather(arr1, {arr_func}_at_rm(arr1, i), &x);
        {arr_func}_gather(arr2, {arr_func}_at_rm(arr2, i), &y);
        {num_func}_gem_oo_to( &x, &y, &tmp, &tmp);

    }}

    {num_func}_set_o(&tmp, res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dotproduct_RO_to(darr_t* arr1, {arr_type}* arr2, {num_type}* res){{

    uint64_t i;
    {num_type} tmp, y;

    // check for dimensions.
    {arr_func}_dimCheck_RO_samesize( arr1, arr2 );

    {num_func}_set_r( 0.0, &tmp);

    for ( i = 0; i < arr1->size; i++){{

        {arr_func}_gather(arr2, {arr_func}_at_rm(arr2, i), &y);
        {num_func}_gem_ro_to( arr1->p_data[ i ], &y, &tmp, &tmp);

    }}

    {num_func}_set_o(&tmp, res);

}}
// ----------------------------------------------------------------------------------------------------

// 2. Array operations.
// 2.1. Inner product.
// 2.1.1. OTI Array   - OTI Array.
// ****************************************************************************************************
void {arr_func}_matmul_OO_to({arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

    // check for dimensions.
    {arr_func}_dimCheck_OO_matmul(arr1, arr2, res);

    {arr_func}_check(oarr_matmul_OO_to(arr1, arr2, res, {arr_func}_dhl()), "oarr_matmul_OO_to");
    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 2.1.2. OTI Array   - Real Array.
// ****************************************************************************************************
void {arr_func}_matmul_OR_to({arr_type}* arr1, darr_t* arr2, {arr_type}* res){{

    oarr_t real;

    // check for dimensions.
    {arr_func}_dimCheck_OR_matmul(arr1, arr2, res);

    real = {arr_func}_real_dense(arr2);
    {arr_func}_check(oarr_matmul_OO_to(arr1, &real, res, {arr_func}_dhl()), "oarr_matmul_OO_to");
    oarr_free(&real);
    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 2.1.3. Real Array   - OTI Array.
// ****************************************************************************************************
void {arr_func}_matmul_RO_to(darr_t* arr1, {arr_type}* arr2, {arr_type}* res){{

    oarr_t real;

    // check for dimensions.
    {arr_func}_dimCheck_RO_matmul(arr1, arr2, res);

    real = {arr_func}_real_dense(arr1);
    {arr_func}_check(oarr_matmul_OO_to(&real, arr2, res, {arr_func}_dhl()), "oarr_matmul_OO_to");
    oarr_free(&real);
    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 2.2. Transpose.
// ****************************************************************************************************
void {arr_func}_transpose_to({arr_type}* arr1, {arr_type}* res){{

    uint64_t i, j;
    {arr_type} src = {arr_func}_init();
    {num_type} x;

    if ({arr_func}_alias(arr1, res)){{
        src = {arr_func}_copy(arr1);
        arr1 = &src;
    }}

    for ( i = 0; i < oarr_nrows(arr1); i++){{

        for ( j = 0; j < oarr_ncols(arr1); j++){{

            {arr_func}_gather(arr1, {arr_func}_at(arr1, i, j), &x);
            {arr_func}_set_item_ij_o( &x, j, i, res);

        }}

    }}

    {arr_func}_free(&src);

}}
// ----------------------------------------------------------------------------------------------------

// 2.3. Inversion.
// ****************************************************************************************************
void {arr_func}_invert_to({arr_type}* arr1, {arr_type}* res){{

    uint64_t n, k;
    {num_type} a[9], r[9], tmp1, det;

    // Check dimensions.
    {arr_func}_dimCheck_O_squareness( arr1, res);

    n = oarr_ncols(arr1);

    if (n >= 4){{

        {arr_func}_check(oarr_inv_to(arr1, res, {arr_func}_dhl()), "oarr_inv_to");
        {arr_func}_pin(res);
        return;

    }}

    if (n == 0){{
        return;
    }}

    {arr_func}_gather_rm(arr1, n, a);

    if (n == 1){{

        {num_func}_pow_to(&a[0], -1.0, &r[0]);

    }} else if (n == 2){{

        {arr_func}_det2(&a[0], &a[1], &a[2], &a[3], &det);

        {num_func}_div_oo_to(&a[3], &det, &r[0]);
        {num_func}_div_oo_to(&a[1], &det, &tmp1);
        {num_func}_neg_to(&tmp1, &r[1]);
        {num_func}_div_oo_to(&a[2], &det, &tmp1);
        {num_func}_neg_to(&tmp1, &r[2]);
        {num_func}_div_oo_to(&a[0], &det, &r[3]);

    }} else {{

        {arr_func}_det_sarrus(a, 3, &det);

        // Cofactors (1.x order of the 2 x 2 minors), each divided by det.
        {arr_func}_det2(&a[4], &a[5], &a[7], &a[8], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[0]);
        {arr_func}_det2(&a[2], &a[1], &a[8], &a[7], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[1]);
        {arr_func}_det2(&a[1], &a[2], &a[4], &a[5], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[2]);
        {arr_func}_det2(&a[5], &a[3], &a[8], &a[6], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[3]);
        {arr_func}_det2(&a[0], &a[2], &a[6], &a[8], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[4]);
        {arr_func}_det2(&a[2], &a[0], &a[5], &a[3], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[5]);
        {arr_func}_det2(&a[3], &a[4], &a[6], &a[7], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[6]);
        {arr_func}_det2(&a[1], &a[0], &a[7], &a[6], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[7]);
        {arr_func}_det2(&a[0], &a[1], &a[3], &a[4], &tmp1);
        {num_func}_div_oo_to(&tmp1, &det, &r[8]);

    }}

    for (k = 0; k < n * n; k++){{
        {arr_func}_scatter(&r[k], {arr_func}_at_rm(res, k), res);
    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 2.4. Determinant.
// ****************************************************************************************************
void {arr_func}_det_to({arr_type}* arr1, {num_type}* res){{

    uint64_t n;
    {num_type} a[9];

    // Check dimensions.
    {arr_func}_dimCheck_O_squareness( arr1, arr1);

    n = oarr_ncols(arr1);

    if (n >= 4){{

        otinum_t det = oti_init();
        coeff_t* x = (coeff_t*)res;
        bases_t k;
        ord_t p, ptop;
        ndir_t i, nd;

        {arr_func}_check(oarr_det_to(arr1, &det, {arr_func}_dhl()), "oarr_det_to");

        // Dense colex order: direction (i, p) over k <= {nbases} bases is block 1 + offset({nbases}, p) + i.
        {num_func}_set_r(det.re, res);
        k = (det.nact < {nbases}) ? det.nact : {nbases};
        ptop = (det.trc_order < {oti_order}) ? det.trc_order : {oti_order};

        for (p = 1; p <= ptop && k > 0; p++){{

            nd = sshelp_ndir_order(k, p);

            for (i = 0; i < nd; i++){{
                x[1 + sshelp_order_offset({nbases}, p) + i] =
                    det.p_im[sshelp_order_offset(det.nact, p) + i];
            }}

        }}

        oti_free(&det);
        return;

    }}

    if (n == 0){{
        return;
    }}

    {arr_func}_gather_rm(arr1, n, a);

    if ( n == 1 ){{

        {num_func}_copy_to(&a[0], res);

    }} else if (n == 2){{

        {arr_func}_det2(&a[0], &a[1], &a[2], &a[3], res);

    }} else {{

        {arr_func}_det_sarrus(a, 3, res);

    }}

}}
// ----------------------------------------------------------------------------------------------------

// 2.5. Norm
// ****************************************************************************************************
void {arr_func}_norm_to({arr_type}* arr1, {num_type}* res){{

    uint64_t i;
    {num_type} tmp1, tmp2, tmp3, x;

    {num_func}_set_r( 0.0, &tmp3);

    for( i = 0; i < oarr_size(arr1); i++){{

        {arr_func}_gather(arr1, {arr_func}_at_rm(arr1, i), &x);
        {num_func}_pow_to( &x, 2.0, &tmp1);
        {num_func}_sum_oo_to( &tmp1, &tmp3, &tmp2);
        {num_func}_set_o( &tmp2, &tmp3);

    }}

    {num_func}_sqrt_to(&tmp3, res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_pnorm_to({arr_type}* arr1, coeff_t p, {num_type}* res){{

    uint64_t i;
    {num_type} tmp1, tmp2, tmp3, x;

    {num_func}_set_r( 0.0, &tmp3);

    for( i = 0; i < oarr_size(arr1); i++){{

        {arr_func}_gather(arr1, {arr_func}_at_rm(arr1, i), &x);
        {num_func}_abs_to( &x, &tmp2);
        {num_func}_pow_to( &tmp2, p, &tmp1);
        {num_func}_sum_oo_to( &tmp1, &tmp3, &tmp2);
        {num_func}_set_o( &tmp2, &tmp3);

    }}

    {num_func}_pow_to(&tmp3, 1.0/p, res);

}}
// ----------------------------------------------------------------------------------------------------
