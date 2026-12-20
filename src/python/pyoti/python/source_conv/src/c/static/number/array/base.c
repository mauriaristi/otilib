// Static array base functions on the fixed-(k, p) dense SoA layout (array/kernels.c). Elementwise
// operations walk the elements in storage order (all operands of one call have the same shape, so the
// same order); matrix indices go through {arr_func}_at() and the 1.x row-major linear index through
// {arr_func}_at_rm().

// ****************************************************************************************************
void {arr_func}_taylor_integrate_to( coeff_t* deltas, {arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr,res,res);

    for (i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_taylor_integrate_to( deltas, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_taylor_integrate( coeff_t* deltas, {arr_type}* arr){{

    {arr_type} res;

    res = {arr_func}_zeros( oarr_nrows(arr), oarr_ncols(arr));

    {arr_func}_taylor_integrate_to( deltas, arr, &res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_get_order_im_to( ord_t order, {arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr,res,res);

    for (i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_get_order_im_to( order, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_get_order_im( ord_t order, {arr_type}* arr){{

    {arr_type} res;

    res = {arr_func}_zeros( oarr_nrows(arr), oarr_ncols(arr));

    {arr_func}_get_order_im_to( order, arr, &res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_truncate_im_to( imdir_t idx, ord_t order, {arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr,res,res);

    for (i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_truncate_im_to( idx, order, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_truncate_im( imdir_t idx, ord_t order, {arr_type}* arr){{

    {arr_type} res;

    res = {arr_func}_zeros( oarr_nrows(arr), oarr_ncols(arr));

    {arr_func}_truncate_im_to( idx, order, arr, &res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// Copy operations.
// ****************************************************************************************************
void {arr_func}_copy_to({arr_type}* arr, {arr_type}* res){{

    uint64_t n = oarr_size(arr), d;

    if (oarr_nrows(res) != oarr_nrows(arr) || oarr_ncols(res) != oarr_ncols(arr)){{
        printf("ERROR: Assignment mismatch in dimensions. Check destination.\n");
        exit(OTI_undetErr);
    }}

    if (n == 0 || {arr_func}_alias(arr, res)){{
        return;
    }}

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        memcpy(oarr_data(res) + d * oarr_bstride(res), oarr_data(arr) + d * oarr_bstride(arr),
               n * sizeof(coeff_t));

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_copy({arr_type}* arr){{

    {arr_type} res = {arr_func}_empty_like(arr);

    {arr_func}_copy_to(arr,&res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// Setters.
// Setter by one index.

// ****************************************************************************************************
void {arr_func}_set_all_r( coeff_t num, {arr_type}* arr){{

    uint64_t i;

    for (i = 0; i < oarr_size(arr); i++){{
        {arr_func}_scatter_r(num, i, arr);
    }}

    {arr_func}_pin(arr);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_r( coeff_t num, {arr_type}* arr){{

    {arr_func}_set_all_r(num, arr);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_item_i_r( coeff_t num, uint64_t i, {arr_type}* arr){{

    if (i < oarr_size(arr)){{

        {arr_func}_scatter_r(num, {arr_func}_at_rm(arr, i), arr);
        {arr_func}_pin(arr);

    }} else {{

        printf("ERROR: Index out of bounds in {arr_func}_get_item_i(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_item_ij_r( coeff_t num, uint64_t i, uint64_t j, {arr_type}* arr){{

    {arr_func}_set_item_i_r( num, j + i * oarr_ncols(arr), arr);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_all_o( {num_type}* num, {arr_type}* arr){{

    uint64_t i;
    {num_type} x = *num;

    for (i = 0; i < oarr_size(arr); i++){{
        {arr_func}_scatter(&x, i, arr);
    }}

    {arr_func}_pin(arr);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_o( {num_type}* num, {arr_type}* arr){{

    {arr_func}_set_all_o(num, arr);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_item_i_o( {num_type}* src, uint64_t i, {arr_type}* arr){{

    if (i < oarr_size(arr)){{

        {arr_func}_scatter(src, {arr_func}_at_rm(arr, i), arr);
        {arr_func}_pin(arr);

    }} else {{

        printf("ERROR: Index out of bounds in {arr_func}_get_item_i(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_item_ij_o( {num_type}* num, uint64_t i, uint64_t j, {arr_type}* arr){{

    if ( i < oarr_nrows(arr) && j < oarr_ncols(arr) ){{

        {arr_func}_scatter(num, {arr_func}_at(arr, i, j), arr);
        {arr_func}_pin(arr);

    }} else {{

        printf("ERROR: Index out of bounds in {arr_func}_get_item_ij(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_slice_O( {arr_type}* arr,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         {arr_type}* res){{

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;
    {arr_type} src = {arr_func}_init();
    {num_type} x;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(arr) != ncols) || ((int64_t)oarr_nrows(arr) != nrows) ){{

        printf("ERROR: Wrong dimensions for input array.\n");
        exit(OTI_BadIndx);

    }}

    // A value that is the target itself is read from a copy (1.x read and wrote element by element).
    if ({arr_func}_alias(arr, res)){{
        src = {arr_func}_copy(arr);
        arr = &src;
    }}

    ii = starti;

    for ( i = 0; i < nrows; i++){{

        jj = startj;

        for ( j = 0; j < ncols; j++){{

            {arr_func}_gather(arr, {arr_func}_at(arr, (uint64_t)i, (uint64_t)j), &x);
            {arr_func}_scatter(&x, {arr_func}_at(res, (uint64_t)ii, (uint64_t)jj), res);

            jj += stepj;

        }}

        ii += stepi;

    }}

    {arr_func}_free(&src);
    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_slice_o( {num_type}* num,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         {arr_type}* res){{

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;
    {num_type} x = *num;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(res) < ncols) || ((int64_t)oarr_nrows(res) < nrows) ){{

        printf("ERROR: Wrong dimensions resulting slicing array.\n");
        exit(OTI_BadIndx);

    }}

    ii = starti;

    for ( i = 0; i < nrows; i++){{

        jj = startj;

        for ( j = 0; j < ncols; j++){{

            {arr_func}_scatter(&x, {arr_func}_at(res, (uint64_t)ii, (uint64_t)jj), res);

            jj += stepj;

        }}

        ii += stepi;

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_slice_r( coeff_t val,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         {arr_type}* res){{

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(res) < ncols) || ((int64_t)oarr_nrows(res) < nrows) ){{

        printf("ERROR: Wrong dimensions resulting slicing array.\n");
        exit(OTI_BadIndx);

    }}

    ii = starti;

    for ( i = 0; i < nrows; i++){{

        jj = startj;

        for ( j = 0; j < ncols; j++){{

            {arr_func}_scatter_r(val, {arr_func}_at(res, (uint64_t)ii, (uint64_t)jj), res);

            jj += stepj;

        }}

        ii += stepi;

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_set_O( {arr_type}* arrin, {arr_type}* arr){{

    {arr_func}_copy_to( arrin, arr);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
darr_t {arr_func}_get_im(imdir_t idx, ord_t order, {arr_type}* arr){{

    darr_t res = darr_zeros( oarr_nrows(arr), oarr_ncols(arr));
    uint64_t i;
    {num_type} x;

    // darr_t is row-major: element i of res is the 1.x linear index i.
    for( i = 0; i < oarr_size(arr) ; i++ ){{

        {arr_func}_gather(arr, {arr_func}_at_rm(arr, i), &x);
        darr_set_item_i( {num_func}_get_item( idx, order, &x), i, &res);

    }}

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_extract_im(imdir_t idx, ord_t order, {arr_type}* arr){{

    {arr_type} res = {arr_func}_zeros( oarr_nrows(arr), oarr_ncols(arr));

    {arr_func}_extract_im_to( idx, order, arr, &res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_extract_im_to(imdir_t idx, ord_t order, {arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check first dimensions.
    {arr_func}_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_extract_im_to( idx, order, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
darr_t {arr_func}_get_deriv(imdir_t idx, ord_t order, {arr_type}* arr){{

    darr_t res = darr_zeros( oarr_nrows(arr), oarr_ncols(arr));
    uint64_t i;
    {num_type} x;

    for( i = 0; i < oarr_size(arr) ; i++ ){{

        {arr_func}_gather(arr, {arr_func}_at_rm(arr, i), &x);
        darr_set_item_i( {num_func}_get_deriv( idx, order, &x), i, &res);

    }}

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_get_im_o(imdir_t idx, ord_t order, {arr_type}* arr){{

    {arr_type} res = {arr_func}_zeros( oarr_nrows(arr), oarr_ncols(arr));

    {arr_func}_get_im_to( idx, order, arr, &res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_get_im_to(imdir_t idx, ord_t order, {arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check first dimensions.
    {arr_func}_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_get_im_to_o( idx, order, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_get_deriv_o(imdir_t idx, ord_t order, {arr_type}* arr){{

    {arr_type} res = {arr_func}_zeros( oarr_nrows(arr), oarr_ncols(arr));

    {arr_func}_get_deriv_to( idx, order, arr, &res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_get_deriv_to(imdir_t idx, ord_t order, {arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check first dimensions.
    {arr_func}_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_get_deriv_to( idx, order, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_extract_deriv(imdir_t idx, ord_t order, {arr_type}* arr){{

    {arr_type} res = {arr_func}_zeros( oarr_nrows(arr), oarr_ncols(arr));

    {arr_func}_extract_deriv_to( idx, order, arr, &res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_extract_deriv_to(imdir_t idx, ord_t order, {arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check first dimensions.
    {arr_func}_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_extract_deriv_to( idx, order, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// Getters.
// ****************************************************************************************************
{num_type} {arr_func}_get_item_i({arr_type}* arr, uint64_t i){{

    {num_type} res;

    // Check boundness
    if (i < oarr_size(arr)){{

        {arr_func}_gather(arr, {arr_func}_at_rm(arr, i), &res);

    }} else {{

        printf("ERROR: Index out of bounds in {arr_func}_get_item_i(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }}

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{num_type} {arr_func}_get_item_ij({arr_type}* arr, uint64_t i, uint64_t j){{

    {num_type} res = {arr_func}_get_item_i(arr, j + i * oarr_ncols(arr) );

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_get_item_i_to({arr_type}* arr, uint64_t i, {num_type}* res){{

    // Check boundness
    if (i < oarr_size(arr)){{

        {arr_func}_gather(arr, {arr_func}_at_rm(arr, i), res);

    }} else {{

        printf("ERROR: Index out of bounds in {arr_func}_get_item_i_to(...)\n");
        exit(OTI_BadIndx);

    }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_get_item_ij_to({arr_type}* arr, uint64_t i, uint64_t j, {num_type}* res){{

    {arr_func}_get_item_i_to(arr, j + i * oarr_ncols(arr), res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_get_slice( {arr_type}* arr,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj){{

    uint64_t ncols, nrows; // Resulting number of rows and columns
    {arr_type} res;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    res = {arr_func}_zeros( nrows, ncols);

    {arr_func}_get_slice_to( arr, starti, stopi, stepi, startj, stopj, stepj, &res);

    return res;
}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_get_slice_to( {arr_type}* arr,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         {arr_type}* res){{

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;
    {arr_type} src = {arr_func}_init();
    {num_type} x;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(res) != ncols) || ((int64_t)oarr_nrows(res) != nrows) ){{

        printf("ERROR: Wrong dimensions resulting slicing array.\n");
        exit(OTI_BadIndx);

    }}

    if ({arr_func}_alias(arr, res)){{
        src = {arr_func}_copy(arr);
        arr = &src;
    }}

    ii = starti;

    for ( i = 0; i < nrows; i++){{

        jj = startj;

        for ( j = 0; j < ncols; j++){{

            {arr_func}_gather(arr, {arr_func}_at(arr, (uint64_t)ii, (uint64_t)jj), &x);
            {arr_func}_scatter(&x, {arr_func}_at(res, (uint64_t)i, (uint64_t)j), res);

            jj += stepj;

        }}

        ii += stepi;

    }}

    {arr_func}_free(&src);
    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// Memory management.
// ****************************************************************************************************
{arr_type} {arr_func}_eye(uint64_t nrows){{

    {arr_type}  res;
    uint64_t i;

    res = {arr_func}_zeros( nrows, nrows);

    for (i = 0; i < nrows; i++){{
        oarr_data(&res)[{arr_func}_at(&res, i, i)] = 1.0;
    }}

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_ones(uint64_t nrows, uint64_t ncols){{

    {arr_type}  res;
    uint64_t i;

    res = {arr_func}_zeros(nrows, ncols);

    for (i = 0; i < oarr_size(&res); i++){{
        oarr_data(&res)[i] = 1.0;
    }}

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_zeros(uint64_t nrows, uint64_t ncols){{

    return {arr_func}_createEmpty(nrows, ncols);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_empty_like({arr_type}* arr){{

    return {arr_func}_createEmpty(oarr_nrows(arr), oarr_ncols(arr));

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
{arr_type} {arr_func}_createEmpty(uint64_t nrows, uint64_t ncols){{

    {arr_type} res;
    oarr_init_empty(&res);

    // nact = {nbases}, trc_order = {oti_order}, zero-filled; act_order = trc_order (every block live).
    if (oarr_zeros_to({nbases}, nrows, ncols, {oti_order}, &res) != DN_OK){{
        printf("ERROR: Not enough memory to handle {arr_func}.\n Exiting...\n");
        exit(OTI_OutOfMemory);
    }}

    {arr_func}_pin(&res);

    return res;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_free({arr_type}* arr){{

    oarr_free(arr);

}}
// ----------------------------------------------------------------------------------------------------

// Initialization
// ****************************************************************************************************
{arr_type} {arr_func}_init(void){{

    return oarr_init();

}}
// ----------------------------------------------------------------------------------------------------
