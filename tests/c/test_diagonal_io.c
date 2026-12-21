/* Tests for diagonal 'OTG' v1 binary I/O (include/oti/diagonal/io/io.h). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <oti/oti.h>
#include <oti/diagonal.h>

static int n_failed = 0;
static uint64_t g_rng = 0xD1A6105512345678ULL;

static const char* PATH = "test_dgio_tmp.otg";
static const char* PATH_UTF8 = "test_dgio_utf8_\xce\xb1\xce\xb2\xcf\x80.otg";

static void check(int cond, const char* name){
    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }
}

static coeff_t rng_val(void){
    g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    return ((double)(g_rng >> 11) / 9007199254740992.0) * 4.0 - 2.0 + 1e-3;
}

static dssotinum_t make_scalar(const bases_t* bases, bases_t k, ord_t trc, ord_t act){
    dssotinum_t num = dssoti_create_empty(bases, k, trc);
    ord_t p;
    bases_t u;
    num.re = rng_val();
    for (p = 1; p <= act && p <= trc; p++){
        for (u = 0; u < k; u++){
            num.p_im[dssoti_im_index(k, p, u)] = rng_val();
        }
    }
    num.act_order = (act < trc) ? act : trc;
    return num;
}

static dssotinum_t make_dense_scalar(bases_t k, ord_t trc, ord_t act){
    dssotinum_t num = dssoti_init();
    size_t nimag = (size_t)k * (size_t)trc;
    ord_t p;
    bases_t u;
    num.re = rng_val();
    num.p_bases = NULL;
    num.nbases = k;
    num.cap_bases = k;
    num.trc_order = trc;
    num.act_order = (act < trc) ? act : trc;
    num.flag = 1;
    num.p_im = (nimag > 0) ? (coeff_t*)calloc(nimag, sizeof(coeff_t)) : NULL;
    for (p = 1; p <= num.act_order; p++){
        for (u = 0; u < k; u++){
            num.p_im[dssoti_im_index(k, p, u)] = rng_val();
        }
    }
    return num;
}

static oarrdss_t make_soa(const bases_t* bases, bases_t k, int32_t ndim, const int64_t* sh,
                          int32_t layout, ord_t trc, ord_t act){
    oarrdss_t a = oarrdss_init();
    uint64_t sz, nb = 1, p, u, i;
    coeff_t* d;

    oarrdss_zeros_nd_to(bases, k, ndim, sh, layout, trc, &a);
    sz = oarrdss_size(&a);
    (void)oarrdss_nblocks_checked(k, trc, &nb);
    d = oarrdss_data(&a);
    if (sz > 0){
        for (i = 0; i < sz; i++){ d[i] = rng_val(); }
        for (p = 1; p <= act && p <= trc; p++){
            for (u = 0; u < k; u++){
                uint64_t blk = oarrdss_block_index(k, (ord_t)p, (bases_t)u);
                for (i = 0; i < sz; i++){ d[blk * sz + i] = rng_val(); }
            }
        }
    }
    oarrdss_set_act_order(&a, (act < trc) ? act : trc);
    return a;
}

static int same_scalar(const dssotinum_t* a, const dssotinum_t* b){
    size_t nimag = (size_t)a->nbases * (size_t)a->trc_order;
    if (a->nbases != b->nbases || a->trc_order != b->trc_order || a->act_order != b->act_order
        || memcmp(&a->re, &b->re, sizeof(coeff_t)) != 0){
        return 0;
    }
    if ((a->p_bases == NULL) != (b->p_bases == NULL)){
        return 0;
    }
    if (a->nbases > 0 && a->p_bases != NULL
        && memcmp(a->p_bases, b->p_bases, (size_t)a->nbases * sizeof(bases_t)) != 0){
        return 0;
    }
    if (nimag > 0 && memcmp(a->p_im, b->p_im, nimag * sizeof(coeff_t)) != 0){
        return 0;
    }
    return 1;
}

static int same_soa(const oarrdss_t* a, const oarrdss_t* b){
    uint64_t nb = 1, sz;
    int32_t d;
    if (oarrdss_is_dense(a) != oarrdss_is_dense(b)
        || oarrdss_nbases(a) != oarrdss_nbases(b)
        || oarrdss_trc_order(a) != oarrdss_trc_order(b)
        || oarrdss_act_order(a) != oarrdss_act_order(b)
        || oarrdss_ndim(a) != oarrdss_ndim(b)){
        return 0;
    }
    for (d = 0; d < oarrdss_ndim(a); d++){
        if (oarrdss_shape(a, d) != oarrdss_shape(b, d)){
            return 0;
        }
    }
    if (oarrdss_nbases(a) > 0 && !oarrdss_is_dense(a)
        && memcmp(oarrdss_bases(a), oarrdss_bases(b),
                  (size_t)oarrdss_nbases(a) * sizeof(bases_t)) != 0){
        return 0;
    }
    (void)oarrdss_nblocks_checked(oarrdss_nbases(a), oarrdss_trc_order(a), &nb);
    sz = oarrdss_size(a);
    return sz == 0 || memcmp(oarrdss_data(a), oarrdss_data(b),
                             (size_t)(nb * sz) * sizeof(coeff_t)) == 0;
}

static int same_aos(const arrdss_t* a, const arrdss_t* b){
    uint64_t i;
    int32_t d;
    if (arrdss_ndim(a) != arrdss_ndim(b)){
        return 0;
    }
    for (d = 0; d < arrdss_ndim(a); d++){
        if (arrdss_shape(a, d) != arrdss_shape(b, d)){
            return 0;
        }
    }
    for (i = 0; i < arrdss_size(a); i++){
        if (!same_scalar(&arrdss_data(a)[i], &arrdss_data(b)[i])){
            return 0;
        }
    }
    return 1;
}

static uint8_t* slurp(const char* path, size_t* p_n){
    FILE* f = oti_fopen(path, "rb");
    uint8_t* buf;
    fseek(f, 0, SEEK_END);
    *p_n = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (uint8_t*)malloc(*p_n + 1);
    if (fread(buf, 1, *p_n, f) != *p_n){
        fprintf(stderr, "test harness: cannot read %s\n", path);
    }
    fclose(f);
    return buf;
}

static void spit(const char* path, const uint8_t* buf, size_t n){
    FILE* f = oti_fopen(path, "wb");
    if (n > 0 && fwrite(buf, 1, n, f) != n){
        fprintf(stderr, "test harness: cannot write %s\n", path);
    }
    fclose(f);
}

static void test_roundtrips(void){
    static const bases_t B3[3] = {1, 42, 65535};
    dgio_info_t info;
    dssotinum_t s, s_in;
    oarrdss_t o, o_in;
    arrdss_t a, a_in;
    int64_t sh2[2] = {3, 4}, sh3[3] = {2, 3, 2}, sh1[1] = {5}, sh0[1] = {0}, she[2] = {0, 3};
    uint64_t i;

    // Scalar: k=0, k=3 (act<trc), and DIAG_DENSE
    s = make_scalar(NULL, 0, 4, 0);
    check(dssoti_save(PATH, &s) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.type == DGIO_TYPE_SCALAR && info.version == DGIO_VERSION
          && info.subtype == DGIO_SUB_BASES && info.nbases == 0 && info.ndim == 0
          && dssoti_read(PATH, &s_in) == DGIO_OK && same_scalar(&s, &s_in),
          "io_scalar_k0_roundtrip");
    dssoti_free(&s); dssoti_free(&s_in);

    s = make_scalar(B3, 3, 5, 2);
    check(dssoti_save(PATH, &s) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.nbases == 3 && info.trc_order == 5 && info.act_order == 2
          && dssoti_read(PATH, &s_in) == DGIO_OK && same_scalar(&s, &s_in),
          "io_scalar_bases_roundtrip");
    dssoti_free(&s); dssoti_free(&s_in);

    s = make_dense_scalar(4, 3, 2);
    check(dssoti_save(PATH, &s) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.subtype == DGIO_SUB_DENSE && info.nbases == 4
          && dssoti_read(PATH, &s_in) == DGIO_OK && same_scalar(&s, &s_in),
          "io_scalar_dense_roundtrip");
    dssoti_free(&s); dssoti_free(&s_in);

    // UTF-8 path round-trip
    s = make_scalar(B3, 3, 3, 3);
    check(dssoti_save(PATH_UTF8, &s) == DGIO_OK && dssoti_read(PATH_UTF8, &s_in) == DGIO_OK
          && same_scalar(&s, &s_in), "io_utf8_filename_roundtrip");
    oti_remove(PATH_UTF8);
    dssoti_free(&s); dssoti_free(&s_in);

    // SoA: F-order 2-D, C-order 3-D, 1-D, 0-D, empty 0x3, k=0, DIAG_DENSE
    o = make_soa(B3, 3, 2, sh2, ND_LAYOUT_F, 4, 2);
    check(oarrdss_save(PATH, &o) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.type == DGIO_TYPE_SOA && info.layout == DGIO_LAYOUT_F && info.ndim == 2
          && oarrdss_read(PATH, &o_in) == DGIO_OK && same_soa(&o, &o_in),
          "io_soa_2d_f_roundtrip");
    oarrdss_free(&o); oarrdss_free(&o_in);

    o = make_soa(B3, 3, 3, sh3, ND_LAYOUT_C, 3, 3);
    check(oarrdss_save(PATH, &o) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.layout == DGIO_LAYOUT_C && info.ndim == 3
          && oarrdss_read(PATH, &o_in) == DGIO_OK && same_soa(&o, &o_in)
          && (o_in.blocks.flags & ND_C_CONTIG), "io_soa_3d_c_preserves_layout");
    oarrdss_free(&o); oarrdss_free(&o_in);

    o = make_soa(B3, 3, 1, sh1, ND_LAYOUT_F, 2, 2);
    check(oarrdss_save(PATH, &o) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.ndim == 1 && info.nrows == 5 && info.ncols == 1
          && oarrdss_read(PATH, &o_in) == DGIO_OK && same_soa(&o, &o_in),
          "io_soa_1d_roundtrip");
    oarrdss_free(&o); oarrdss_free(&o_in);

    o = make_soa(B3, 3, 0, sh0, ND_LAYOUT_F, 2, 1);
    check(oarrdss_save(PATH, &o) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.ndim == 0 && info.nrows == 1 && info.ncols == 1
          && oarrdss_read(PATH, &o_in) == DGIO_OK && same_soa(&o, &o_in),
          "io_soa_0d_roundtrip");
    oarrdss_free(&o); oarrdss_free(&o_in);

    o = make_soa(B3, 3, 2, she, ND_LAYOUT_F, 2, 0);
    check(oarrdss_save(PATH, &o) == DGIO_OK && oarrdss_read(PATH, &o_in) == DGIO_OK
          && same_soa(&o, &o_in), "io_soa_empty_roundtrip");
    oarrdss_free(&o); oarrdss_free(&o_in);

    // Non-compact strided SoA view packs to F on save
    {
        oarrdss_t full = make_soa(B3, 3, 2, (int64_t[]){4, 4}, ND_LAYOUT_F, 2, 2);
        oarrdss_t view = oarrdss_init();
        nd_index_t idx[2];
        int match = 1;
        uint64_t r, c;
        dssotinum_t ev = dssoti_init(), eo = dssoti_init();

        idx[0].kind = ND_IDX_SLICE; idx[0].has = ND_HAS_START | ND_HAS_STOP | ND_HAS_STEP; idx[0].start = 0; idx[0].stop = 4; idx[0].step = 2; idx[0].arr = NULL;
        idx[1].kind = ND_IDX_SLICE; idx[1].has = ND_HAS_START | ND_HAS_STOP | ND_HAS_STEP; idx[1].start = 0; idx[1].stop = 4; idx[1].step = 2; idx[1].arr = NULL;
        check(oarrdss_view_index(&full, 2, idx, &view) == OTI_OK
              && oarrdss_save(PATH, &view) == DGIO_OK
              && dgio_peek(PATH, &info) == DGIO_OK && info.layout == DGIO_LAYOUT_F
              && oarrdss_read(PATH, &o_in) == DGIO_OK,
              "io_soa_strided_view_packs_to_f");
        for (r = 0; r < 2 && match; r++){
            for (c = 0; c < 2 && match; c++){
                oarrdss_get_item_to(r, c, &view, &ev);
                oarrdss_get_item_to(r, c, &o_in, &eo);
                if (!same_scalar(&ev, &eo)){ match = 0; }
            }
        }
        check(match, "io_soa_strided_view_values_exact");
        dssoti_free(&ev); dssoti_free(&eo);
        oarrdss_free(&o_in); oarrdss_free(&view); oarrdss_free(&full);
    }

    // DIAG_DENSE SoA: rewrite a saved DGIO_SUB_BASES file into DGIO_SUB_DENSE, read, re-save, read.
    {
        oarrdss_t bsoa = make_soa(B3, 3, 2, (int64_t[]){2, 3}, ND_LAYOUT_F, 2, 2);
        oarrdss_t dsoa = oarrdss_init();
        uint8_t *buf = NULL, *dense_buf = NULL;
        size_t n = 0, head_bytes = 64 + 16, lbl_bytes = 8, data_bytes;
        uint64_t new_payload;

        oarrdss_save(PATH, &bsoa);
        buf = slurp(PATH, &n);
        data_bytes  = n - head_bytes - lbl_bytes;
        new_payload = (uint64_t)data_bytes;
        dense_buf   = (uint8_t*)malloc(head_bytes + data_bytes);
        memcpy(dense_buf, buf, head_bytes);
        dense_buf[8] = DGIO_SUB_DENSE;
        dense_buf[9] = 0;
        memcpy(dense_buf + 32, &new_payload, sizeof(new_payload));
        memcpy(dense_buf + head_bytes, buf + head_bytes + lbl_bytes, data_bytes);
        spit(PATH, dense_buf, head_bytes + data_bytes);

        check(dgio_peek(PATH, &info) == DGIO_OK
              && info.subtype == DGIO_SUB_DENSE && info.nbases == 3
              && oarrdss_read(PATH, &dsoa) == DGIO_OK && oarrdss_is_dense(&dsoa),
              "io_soa_dense_read");
        check(oarrdss_save(PATH, &dsoa) == DGIO_OK
              && dgio_peek(PATH, &info) == DGIO_OK && info.subtype == DGIO_SUB_DENSE
              && oarrdss_read(PATH, &o_in) == DGIO_OK && same_soa(&dsoa, &o_in),
              "io_soa_dense_roundtrip");

        free(buf); free(dense_buf);
        oarrdss_free(&bsoa); oarrdss_free(&dsoa); oarrdss_free(&o_in);
    }

    // AoS: heterogeneous bases/orders/dense elements, 2-D and 3-D and empty
    a = arrdss_zeros(2, 3, 0);
    for (i = 0; i < 6; i++){
        dssotinum_t elem;
        if (i == 0){ elem = make_scalar(NULL, 0, 1, 0); }
        else if (i == 1){ elem = make_dense_scalar(3, 2, 1); }
        else { elem = make_scalar(B3, (bases_t)(1 + i % 3), (ord_t)(1 + i % 4), 1); }
        dssoti_free(&arrdss_data(&a)[i]);
        arrdss_data(&a)[i] = elem;
    }
    check(arrdss_save(PATH, &a) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.type == DGIO_TYPE_AOS && info.subtype == DGIO_SUB_AOS
          && info.layout == DGIO_LAYOUT_C && info.nbases == 0
          && arrdss_read(PATH, &a_in) == DGIO_OK && same_aos(&a, &a_in),
          "io_aos_heterogeneous_roundtrip");
    check(arrdss_reshape(3, (int64_t[]){1, 2, 3}, &a) == OTI_OK
          && arrdss_save(PATH, &a) == DGIO_OK && dgio_peek(PATH, &info) == DGIO_OK
          && info.ndim == 3 && arrdss_read(PATH, &a_in) == DGIO_OK && same_aos(&a, &a_in),
          "io_aos_3d_roundtrip");
    arrdss_free(&a); arrdss_free(&a_in);

    a = arrdss_zeros(0, 4, 0);
    check(arrdss_save(PATH, &a) == DGIO_OK && arrdss_read(PATH, &a_in) == DGIO_OK
          && arrdss_nrows(&a_in) == 0 && arrdss_ncols(&a_in) == 4,
          "io_aos_empty_roundtrip");
    arrdss_free(&a); arrdss_free(&a_in);
}

static void test_corrupt_and_errors(void){
    static const bases_t B2[2] = {2, 5};
    dssotinum_t s = make_scalar(B2, 2, 4, 1);
    oarrdss_t o = make_soa(B2, 2, 2, (int64_t[]){2, 3}, ND_LAYOUT_F, 3, 1);
    arrdss_t a = arrdss_zeros(2, 2, 1);
    dssotinum_t sr;
    oarrdss_t orr;
    arrdss_t ar;
    dgio_info_t info;
    uint8_t *buf, *mut;
    size_t n;
    uint16_t v2 = 2;
    uint64_t huge = (uint64_t)1 << 40;
    double nonzero = 1.0;

    // Missing / NULL
    check(dgio_peek("nonexistent_dgio_file.otg", &info) == DGIO_ERR_OPEN, "io_err_missing");
    check(dssoti_read(NULL, &sr) == DGIO_ERR_ARGUMENT, "io_err_null_path");
    check(dgio_strerror(DGIO_ERR_FORMAT) != NULL, "io_strerror_nonnull");

    // Empty file
    spit(PATH, (const uint8_t*)"", 0);
    check(dgio_peek(PATH, &info) == DGIO_ERR_MAGIC, "io_err_empty_magic");

    // Save valid scalar to mutate
    dssoti_save(PATH, &s);
    buf = slurp(PATH, &n);
    mut = (uint8_t*)malloc(n + 16);

    // Wrong reader types
    check(oarrdss_read(PATH, &orr) == DGIO_ERR_TYPE, "io_err_type_soa_on_scalar");
    check(arrdss_read(PATH, &ar) == DGIO_ERR_TYPE, "io_err_type_aos_on_scalar");

    // Bad magic
    memcpy(mut, buf, n); mut[3] = 'S'; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_MAGIC, "io_err_bad_magic");

    // Bad version
    memcpy(mut, buf, n); memcpy(mut + 4, &v2, 2); spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_VERSION, "io_err_bad_version");

    // Bad byte order
    memcpy(mut, buf, n); mut[7] = (uint8_t)(mut[7] ^ 3); spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_bad_endian");

    // Bad subtype: 0 on scalar, reserved 3, invalid 99
    memcpy(mut, buf, n); mut[8] = 0; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_subtype_0_scalar");
    memcpy(mut, buf, n); mut[8] = DGIO_SUB_SPARSE; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_subtype_reserved_3");
    memcpy(mut, buf, n); mut[8] = 99; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_subtype_99");

    // Wrong label width
    memcpy(mut, buf, n); mut[9] = 4; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_bad_label_width");

    // act > trc and trc > _MAXORDER_OTI
    memcpy(mut, buf, n); mut[11] = 5; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_act_gt_trc");
    memcpy(mut, buf, n); mut[10] = 255; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_trc_too_big");

    // Nonzero reserved header byte
    memcpy(mut, buf, n); mut[50] = 1; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_nonzero_reserved");

    // Nonzero label padding byte
    memcpy(mut, buf, n); mut[64 + 4] = 1; spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_nonzero_label_pad");

    // Unsorted labels and zero label
    {
        bases_t bad_lbl[2] = {5, 2};
        memcpy(mut, buf, n); memcpy(mut + 64, bad_lbl, sizeof(bad_lbl)); spit(PATH, mut, n);
        check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_unsorted_labels");
        bad_lbl[0] = 0; bad_lbl[1] = 2;
        memcpy(mut, buf, n); memcpy(mut + 64, bad_lbl, sizeof(bad_lbl)); spit(PATH, mut, n);
        check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_zero_label");
    }

    // Nonzero coefficient above act_order
    memcpy(mut, buf, n);
    memcpy(mut + 64 + 8 + 8 + 2 * sizeof(coeff_t), &nonzero, sizeof(nonzero));
    spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_nonzero_above_act");

    // Truncated at several offsets & trailing bytes
    spit(PATH, buf, 16);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_TRUNCATED, "io_err_truncated_header");
    spit(PATH, buf, n - 8);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_TRUNCATED, "io_err_truncated_payload");
    memcpy(mut, buf, n); mut[n] = 0; spit(PATH, mut, n + 1);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_SIZE, "io_err_trailing_byte");

    free(buf); free(mut);

    // Huge claimed shape in SoA header (must reject before allocating!)
    oarrdss_save(PATH, &o);
    buf = slurp(PATH, &n);
    mut = (uint8_t*)malloc(n + 16);
    memcpy(mut, buf, n);
    memcpy(mut + 16, &huge, sizeof(huge));
    memcpy(mut + 64, &huge, sizeof(huge));
    spit(PATH, mut, n);
    check(oarrdss_read(PATH, &orr) == DGIO_ERR_FORMAT, "io_err_soa_huge_shape");
    check(dssoti_read(PATH, &sr) == DGIO_ERR_TYPE, "io_err_scalar_on_soa_huge");
    free(buf); free(mut);
    // Huge claimed shape in scalar header
    dssoti_save(PATH, &s);
    buf = slurp(PATH, &n);
    mut = (uint8_t*)malloc(n + 16);
    memcpy(mut, buf, n);
    memcpy(mut + 16, &huge, sizeof(huge));
    spit(PATH, mut, n);
    check(dssoti_read(PATH, &sr) == DGIO_ERR_FORMAT, "io_err_scalar_huge_shape");
    free(buf); free(mut);

    // AoS record header corruption (nonzero reserved byte [5] and invalid subtype [4]=3)
    arrdss_save(PATH, &a);
    buf = slurp(PATH, &n);
    mut = (uint8_t*)malloc(n + 16);
    memcpy(mut, buf, n);
    mut[64 + 16 + 5] = 1;
    spit(PATH, mut, n);
    check(arrdss_read(PATH, &ar) == DGIO_ERR_FORMAT, "io_err_aos_nonzero_rec_reserved");
    memcpy(mut, buf, n);
    mut[64 + 16 + 4] = DGIO_SUB_SPARSE;
    spit(PATH, mut, n);
    check(arrdss_read(PATH, &ar) == DGIO_ERR_FORMAT, "io_err_aos_bad_rec_subtype");
    // Huge claimed AoS rows
    memcpy(mut, buf, n);
    memcpy(mut + 16, &huge, sizeof(huge));
    memcpy(mut + 64, &huge, sizeof(huge));
    spit(PATH, mut, n);
    check(arrdss_read(PATH, &ar) == DGIO_ERR_FORMAT, "io_err_aos_huge_shape");

    free(buf); free(mut);
    dssoti_free(&s); oarrdss_free(&o); arrdss_free(&a);
    oti_remove(PATH);
}

int main(void){
    test_roundtrips();
    test_corrupt_and_errors();
    printf("test_diagonal_io: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;
}
