// Tensor contractions and Kronecker product (include/oti/real/ndarray/blas.h).
// Unity-included from src/c/real_ndarray.c; file-static prefix: ndt_.

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// *******************************************************************************************************
// Computes element count of shape[0..ndim-1] with overflow check.
static int ndt_numel(int32_t ndim, const int64_t* shape, int64_t* out){

    int64_t n = 1;
    int32_t i;

    for (i = 0; i < ndim; i++){
        if (shape[i] < 0){
            return OTI_ERR_SHAPE;
        }
        if (oti_ckd_mul_i64(n, shape[i], &n)){
            return OTI_ERR_SIZE;
        }
    }

    *out = n;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Validates and normalizes tensordot axes, computes free/contracted axis lists and output shape.
typedef struct {
    int32_t perm_a[OTI_ND_MAXDIM];
    int32_t perm_b[OTI_ND_MAXDIM];
    int32_t nfree_a;
    int32_t nfree_b;
    int32_t ncont;
    int64_t m;
    int64_t k;
    int64_t n;
    int32_t out_ndim;
    int64_t out_shape[OTI_ND_MAXDIM];
} ndt_td_plan_t;

static int ndt_plan_tensordot(const ndarr_t* a, const ndarr_t* b, int32_t naxes,
                              const int32_t* axes_a, const int32_t* axes_b,
                              ndt_td_plan_t* pl){

    int8_t used_a[OTI_ND_MAXDIM];
    int8_t used_b[OTI_ND_MAXDIM];
    int32_t ca[OTI_ND_MAXDIM];
    int32_t cb[OTI_ND_MAXDIM];
    int32_t i, fa = 0, fb = 0;
    int64_t m = 1, k = 1, n = 1;

    memset(pl, 0, sizeof(*pl));
    memset(used_a, 0, sizeof(used_a));
    memset(used_b, 0, sizeof(used_b));

    if (naxes < 0 || naxes > OTI_ND_MAXDIM){
        return OTI_ERR_ARGUMENT;
    }
    if ((axes_a == NULL) != (axes_b == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    if (axes_a == NULL){
        if (naxes > a->ndim || naxes > b->ndim){
            return OTI_ERR_SHAPE;
        }
        for (i = 0; i < naxes; i++){
            ca[i] = a->ndim - naxes + i;
            cb[i] = i;
        }
    } else {
        for (i = 0; i < naxes; i++){
            int32_t ax = axes_a[i];
            int32_t bx = axes_b[i];

            if (ax < 0){
                ax += a->ndim;
            }
            if (bx < 0){
                bx += b->ndim;
            }
            if (ax < 0 || ax >= a->ndim || bx < 0 || bx >= b->ndim){
                return OTI_ERR_INDEX;
            }
            if (used_a[ax] || used_b[bx]){
                return OTI_ERR_ARGUMENT;
            }
            used_a[ax] = 1;
            used_b[bx] = 1;
            ca[i] = ax;
            cb[i] = bx;
        }
    }

    memset(used_a, 0, sizeof(used_a));
    memset(used_b, 0, sizeof(used_b));
    for (i = 0; i < naxes; i++){
        if (a->shape[ca[i]] != b->shape[cb[i]]){
            return OTI_ERR_SHAPE;
        }
        used_a[ca[i]] = 1;
        used_b[cb[i]] = 1;
        if (oti_ckd_mul_i64(k, a->shape[ca[i]], &k)){
            return OTI_ERR_SIZE;
        }
    }

    for (i = 0; i < a->ndim; i++){
        if (!used_a[i]){
            pl->perm_a[fa++] = i;
            if (oti_ckd_mul_i64(m, a->shape[i], &m)){
                return OTI_ERR_SIZE;
            }
        }
    }
    for (i = 0; i < naxes; i++){
        pl->perm_a[fa + i] = ca[i];
    }

    for (i = 0; i < naxes; i++){
        pl->perm_b[i] = cb[i];
    }
    for (i = 0; i < b->ndim; i++){
        if (!used_b[i]){
            pl->perm_b[naxes + fb++] = i;
            if (oti_ckd_mul_i64(n, b->shape[i], &n)){
                return OTI_ERR_SIZE;
            }
        }
    }

    if (fa + fb > OTI_ND_MAXDIM){
        return OTI_ERR_SHAPE;
    }

    pl->nfree_a  = fa;
    pl->nfree_b  = fb;
    pl->ncont    = naxes;
    pl->m        = m;
    pl->k        = k;
    pl->n        = n;
    pl->out_ndim = fa + fb;

    for (i = 0; i < fa; i++){
        pl->out_shape[i] = a->shape[pl->perm_a[i]];
    }
    for (i = 0; i < fb; i++){
        pl->out_shape[fa + i] = b->shape[pl->perm_b[naxes + i]];
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Makes a contiguous 2-D matrix (r0 x r1) from a permuted view of src.
static int ndt_pack_2d(oti_ctx* ctx, const ndarr_t* src, const int32_t* perm, int64_t r0,
                       int64_t r1, ndarr_t* out2d){

    ndarr_t pview, cp;
    int64_t sh[2];
    int st;

    nd_init_empty(&pview);
    nd_init_empty(&cp);
    nd_init_empty(out2d);

    sh[0] = r0;
    sh[1] = r1;

    if (src->ndim == 0){
        st = nd_alloc(ctx, OTI_F64, 2, sh, ND_LAYOUT_C, 0, out2d);
        if (st == OTI_OK && r0 > 0 && r1 > 0){
            ((double*)out2d->data)[0] = ((const double*)src->data)[0];
        }
        return st;
    }

    st = nd_view_transpose(src, src->ndim, perm, &pview);
    if (st == OTI_OK){
        st = nd_copy(ctx, &pview, ND_LAYOUT_C, &cp);
    }
    if (st == OTI_OK){
        st = nd_reshape(ctx, &cp, 2, sh, ND_LAYOUT_C, out2d, NULL);
    }

    nd_release(&cp);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ndt_tensordot_core(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b,
                              const ndt_td_plan_t* pl, ndarr_t* out){

    ndarr_t a2, b2, c2, cview;
    int64_t sh_c[2];
    int64_t out_numel = 0;
    int st = OTI_OK;

    nd_init_empty(&a2);
    nd_init_empty(&b2);
    nd_init_empty(&c2);
    nd_init_empty(&cview);

    st = ndt_numel(pl->out_ndim, pl->out_shape, &out_numel);
    if (st != OTI_OK || out_numel == 0){
        return st;
    }

    if (pl->k == 0){
        return nd_fill(ctx, out, 0.0);
    }

    sh_c[0] = pl->m;
    sh_c[1] = pl->n;

    st = ndt_pack_2d(ctx, a, pl->perm_a, pl->m, pl->k, &a2);
    if (st == OTI_OK){
        st = ndt_pack_2d(ctx, b, pl->perm_b, pl->k, pl->n, &b2);
    }
    if (st == OTI_OK){
        st = nd_alloc(ctx, OTI_F64, 2, sh_c, ND_LAYOUT_C, 0, &c2);
    }
    if (st == OTI_OK){
        st = nd_matmul_to(ctx, &a2, &b2, &c2);
    }
    if (st == OTI_OK){
        st = nd_reshape(ctx, &c2, pl->out_ndim, pl->out_shape, ND_LAYOUT_C, &cview, NULL);
    }
    if (st == OTI_OK){
        st = nd_assign(ctx, &cview, out);
    }

    nd_release(&cview);
    nd_release(&c2);
    nd_release(&b2);
    nd_release(&a2);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_tensordot(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b, int32_t naxes,
                 const int32_t* axes_a, const int32_t* axes_b, ndarr_t* res){

    ndt_td_plan_t pl;
    int st;

    ndbl_debug_res(res);

    if (res == NULL){
        st = OTI_ERR_ARGUMENT;
    } else {
        nd_init_empty(res);
        st = oti_ctx_check(ctx);
        if (st == OTI_OK){
            st = ndbl_check_in(a);
        }
        if (st == OTI_OK){
            st = ndbl_check_in(b);
        }
        if (st == OTI_OK){
            st = ndt_plan_tensordot(a, b, naxes, axes_a, axes_b, &pl);
        }
        if (st == OTI_OK){
            st = nd_alloc(ctx, OTI_F64, pl.out_ndim, pl.out_shape, ND_LAYOUT_C, 0, res);
        }
        if (st == OTI_OK){
            st = ndt_tensordot_core(ctx, a, b, &pl, res);
            if (st != OTI_OK){
                nd_release(res);
            }
        }
    }

    if (st != OTI_OK){
        oti_ctx_set_error(ctx, st, "nd_tensordot", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_tensordot_to(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b, int32_t naxes,
                    const int32_t* axes_a, const int32_t* axes_b, ndarr_t* out){

    ndt_td_plan_t pl;
    ndarr_t tmp;
    int64_t held = 0;
    int st = oti_ctx_check(ctx);

    if (st == OTI_OK){
        st = ndbl_check_in(a);
    }
    if (st == OTI_OK){
        st = ndbl_check_in(b);
    }
    if (st == OTI_OK){
        st = ndbl_check_out(out);
    }
    if (st == OTI_OK){
        st = ndt_plan_tensordot(a, b, naxes, axes_a, axes_b, &pl);
    }
    if (st == OTI_OK && !ndbl_same_shape(out, pl.out_ndim, pl.out_shape)){
        st = OTI_ERR_SHAPE;
    }

    if (st == OTI_OK){
        if (ndbl_shares(out, a, b)){
            st = ndbl_overlap_tmp(ctx, pl.out_ndim, pl.out_shape, &tmp, &held);
            if (st == OTI_OK){
                st = ndt_tensordot_core(ctx, a, b, &pl, &tmp);
            }
            if (st == OTI_OK){
                st = nd_assign(ctx, &tmp, out);
            }
            nd_release(&tmp);
        } else {
            st = ndt_tensordot_core(ctx, a, b, &pl, out);
        }
    }

    if (st != OTI_OK){
        oti_ctx_set_error(ctx, st, "nd_tensordot_to", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Kronecker product helpers.
static int ndt_kron_shape(const ndarr_t* a, const ndarr_t* b, int32_t* out_ndim,
                          int64_t* out_shape, int64_t* pa, int64_t* pb){

    int32_t r = a->ndim > b->ndim ? a->ndim : b->ndim;
    int32_t off_a = r - a->ndim;
    int32_t off_b = r - b->ndim;
    int32_t i;

    if (r > OTI_ND_MAXDIM){
        return OTI_ERR_SHAPE;
    }

    for (i = 0; i < r; i++){
        pa[i] = i < off_a ? 1 : a->shape[i - off_a];
        pb[i] = i < off_b ? 1 : b->shape[i - off_b];
        if (oti_ckd_mul_i64(pa[i], pb[i], &out_shape[i])){
            return OTI_ERR_SIZE;
        }
    }

    *out_ndim = r;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ndt_kron_core(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b,
                         int32_t r, const int64_t* out_shape, const int64_t* pa,
                         const int64_t* pb, ndarr_t* out){

    int64_t sa[OTI_ND_MAXDIM];
    int64_t sb[OTI_ND_MAXDIM];
    int64_t idx[OTI_ND_MAXDIM];
    int64_t total = 0;
    int32_t off_a = r - a->ndim;
    int32_t off_b = r - b->ndim;
    int32_t i;
    int64_t lin;
    const double* da = (const double*)a->data;
    const double* db = (const double*)b->data;
    double* dc = (double*)out->data;
    int st;

    (void)ctx;

    st = ndt_numel(r, out_shape, &total);
    if (st != OTI_OK || total == 0){
        return st;
    }

    if (r == 0){
        dc[0] = da[0] * db[0];
        return OTI_OK;
    }

    for (i = 0; i < r; i++){
        sa[i] = i < off_a ? 0 : a->strides[i - off_a];
        sb[i] = i < off_b ? 0 : b->strides[i - off_b];
        idx[i] = 0;
    }

    for (lin = 0; lin < total; lin++){
        int64_t oa = 0, ob = 0, oc = 0;
        for (i = 0; i < r; i++){
            int64_t ia = idx[i] / pb[i];
            int64_t ib = idx[i] % pb[i];
            oa += ia * sa[i];
            ob += ib * sb[i];
            oc += idx[i] * out->strides[i];
        }
        dc[oc] = da[oa] * db[ob];
        for (i = r - 1; i >= 0; i--){
            idx[i]++;
            if (idx[i] < out_shape[i]){
                break;
            }
            idx[i] = 0;
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_kron(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b, ndarr_t* res){

    int64_t sh[OTI_ND_MAXDIM], pa[OTI_ND_MAXDIM], pb[OTI_ND_MAXDIM];
    int32_t r = 0;
    int st;

    ndbl_debug_res(res);

    if (res == NULL){
        st = OTI_ERR_ARGUMENT;
    } else {
        nd_init_empty(res);
        st = oti_ctx_check(ctx);
        if (st == OTI_OK){
            st = ndbl_check_in(a);
        }
        if (st == OTI_OK){
            st = ndbl_check_in(b);
        }
        if (st == OTI_OK){
            st = ndt_kron_shape(a, b, &r, sh, pa, pb);
        }
        if (st == OTI_OK){
            st = nd_alloc(ctx, OTI_F64, r, sh, ND_LAYOUT_C, 0, res);
        }
        if (st == OTI_OK){
            st = ndt_kron_core(ctx, a, b, r, sh, pa, pb, res);
            if (st != OTI_OK){
                nd_release(res);
            }
        }
    }

    if (st != OTI_OK){
        oti_ctx_set_error(ctx, st, "nd_kron", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_kron_to(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b, ndarr_t* out){

    int64_t sh[OTI_ND_MAXDIM], pa[OTI_ND_MAXDIM], pb[OTI_ND_MAXDIM];
    int64_t held = 0;
    int32_t r = 0;
    ndarr_t tmp;
    int st = oti_ctx_check(ctx);

    if (st == OTI_OK){
        st = ndbl_check_in(a);
    }
    if (st == OTI_OK){
        st = ndbl_check_in(b);
    }
    if (st == OTI_OK){
        st = ndbl_check_out(out);
    }
    if (st == OTI_OK){
        st = ndt_kron_shape(a, b, &r, sh, pa, pb);
    }
    if (st == OTI_OK && !ndbl_same_shape(out, r, sh)){
        st = OTI_ERR_SHAPE;
    }

    if (st == OTI_OK){
        if (ndbl_shares(out, a, b)){
            st = ndbl_overlap_tmp(ctx, r, sh, &tmp, &held);
            if (st == OTI_OK){
                st = ndt_kron_core(ctx, a, b, r, sh, pa, pb, &tmp);
            }
            if (st == OTI_OK){
                st = nd_assign(ctx, &tmp, out);
            }
            nd_release(&tmp);
        } else {
            st = ndt_kron_core(ctx, a, b, r, sh, pa, pb, out);
        }
    }

    if (st != OTI_OK){
        oti_ctx_set_error(ctx, st, "nd_kron_to", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// 1- and 2-operand einsum parser and executor.
// Label IDs: 0..51 for 'a'-'z' (0..25), 'A'-'Z' (26..51); 52..52+ell_ndim-1 for ellipsis axes.
#define NDT_MAX_LABELS (52 + OTI_ND_MAXDIM)

static int ndt_char_label(char c){

    if (c >= 'A' && c <= 'Z'){
        return (int)(c - 'A');
    }
    if (c >= 'a' && c <= 'z'){
        return 26 + (int)(c - 'a');
    }

    return -1;

}
// -------------------------------------------------------------------------------------------------------


typedef struct {
    int32_t raw[OTI_ND_MAXDIM];
    int32_t nraw;
    int32_t has_ell;
    int32_t ell_pos;
    int32_t labels[OTI_ND_MAXDIM];
    int32_t ndim;
} ndt_es_spec_t;

static int ndt_parse_es_part(const char** pp, char stop1, char stop2, ndt_es_spec_t* sp){

    const char* p = *pp;

    memset(sp, 0, sizeof(*sp));

    while (*p != '\0' && *p != stop1 && *p != stop2){
        if (*p == ' ' || *p == '\t'){
            p++;
            continue;
        }
        if (*p == '.'){
            if (p[1] != '.' || p[2] != '.' || sp->has_ell){
                return OTI_ERR_ARGUMENT;
            }
            sp->has_ell = 1;
            sp->ell_pos = sp->nraw;
            p += 3;
            continue;
        }
        {
            int lbl = ndt_char_label(*p);
            if (lbl < 0 || sp->nraw >= OTI_ND_MAXDIM){
                return OTI_ERR_ARGUMENT;
            }
            sp->raw[sp->nraw++] = lbl;
            p++;
        }
    }

    *pp = p;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


static int ndt_expand_es(const ndt_es_spec_t* sp, int32_t ndim, int32_t ell_ndim,
                         int32_t* out_labels, int32_t* out_ndim){

    int32_t i, pos = 0;

    if (sp->has_ell){
        int32_t k = ndim >= 0 ? (ndim - sp->nraw) : ell_ndim;
        if (k < 0 || sp->nraw + k > OTI_ND_MAXDIM){
            return OTI_ERR_SHAPE;
        }
        for (i = 0; i < sp->ell_pos; i++){
            out_labels[pos++] = sp->raw[i];
        }
        for (i = 0; i < k; i++){
            out_labels[pos++] = 52 + (ell_ndim - k) + i;
        }
        for (i = sp->ell_pos; i < sp->nraw; i++){
            out_labels[pos++] = sp->raw[i];
        }
    } else {
        if (ndim >= 0 && sp->nraw != ndim){
            return OTI_ERR_SHAPE;
        }
        for (i = 0; i < sp->nraw; i++){
            out_labels[pos++] = sp->raw[i];
        }
    }

    *out_ndim = pos;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    int32_t nops;
    int32_t la[OTI_ND_MAXDIM];
    int32_t na;
    int32_t lb[OTI_ND_MAXDIM];
    int32_t nb;
    int32_t lo[OTI_ND_MAXDIM];
    int32_t no;
    int64_t dim[NDT_MAX_LABELS];
    int64_t out_shape[OTI_ND_MAXDIM];
} ndt_es_plan_t;

static int ndt_plan_einsum(const char* subscripts, const ndarr_t* a, const ndarr_t* b,
                           ndt_es_plan_t* pl){

    ndt_es_spec_t sa, sb, so;
    const char* p = subscripts;
    int32_t has_arrow = 0, ell_ndim = 0, i;
    int32_t count_in[NDT_MAX_LABELS];
    int32_t seen_out[NDT_MAX_LABELS];
    int st;

    memset(pl, 0, sizeof(*pl));
    memset(&sb, 0, sizeof(sb));
    memset(&so, 0, sizeof(so));
    memset(count_in, 0, sizeof(count_in));
    memset(seen_out, 0, sizeof(seen_out));
    for (i = 0; i < NDT_MAX_LABELS; i++){
        pl->dim[i] = -1;
    }

    if (subscripts == NULL){
        return OTI_ERR_ARGUMENT;
    }

    pl->nops = (b == NULL) ? 1 : 2;

    st = ndt_parse_es_part(&p, ',', '-', &sa);
    if (st != OTI_OK){
        return st;
    }

    if (pl->nops == 2){
        if (*p != ','){
            return OTI_ERR_ARGUMENT;
        }
        p++;
        st = ndt_parse_es_part(&p, '-', '\0', &sb);
        if (st != OTI_OK){
            return st;
        }
    } else if (*p == ','){
        return OTI_ERR_ARGUMENT;
    }

    if (*p == '-'){
        if (p[1] != '>'){
            return OTI_ERR_ARGUMENT;
        }
        p += 2;
        has_arrow = 1;
        st = ndt_parse_es_part(&p, '\0', '\0', &so);
        if (st != OTI_OK){
            return st;
        }
    }
    if (*p != '\0'){
        return OTI_ERR_ARGUMENT;
    }

    if (sa.has_ell){
        int32_t ea = a->ndim - sa.nraw;
        if (ea < 0){
            return OTI_ERR_SHAPE;
        }
        if (ea > ell_ndim){
            ell_ndim = ea;
        }
    }
    if (pl->nops == 2 && sb.has_ell){
        int32_t eb = b->ndim - sb.nraw;
        if (eb < 0){
            return OTI_ERR_SHAPE;
        }
        if (eb > ell_ndim){
            ell_ndim = eb;
        }
    }

    st = ndt_expand_es(&sa, a->ndim, ell_ndim, pl->la, &pl->na);
    if (st != OTI_OK){
        return st;
    }
    if (pl->nops == 2){
        st = ndt_expand_es(&sb, b->ndim, ell_ndim, pl->lb, &pl->nb);
        if (st != OTI_OK){
            return st;
        }
    }

    for (i = 0; i < pl->na; i++){
        int32_t l = pl->la[i];
        if (pl->dim[l] < 0){
            pl->dim[l] = a->shape[i];
        } else if (pl->dim[l] != a->shape[i]){
            if (l >= 52 && pl->dim[l] == 1){
                pl->dim[l] = a->shape[i];
            } else if (l >= 52 && a->shape[i] == 1){
                /* broadcast ok */
            } else {
                return OTI_ERR_SHAPE;
            }
        }
        count_in[l]++;
    }
    if (pl->nops == 2){
        for (i = 0; i < pl->nb; i++){
            int32_t l = pl->lb[i];
            if (pl->dim[l] < 0){
                pl->dim[l] = b->shape[i];
            } else if (pl->dim[l] != b->shape[i]){
                if (l >= 52 && pl->dim[l] == 1){
                    pl->dim[l] = b->shape[i];
                } else if (l >= 52 && b->shape[i] == 1){
                    /* broadcast ok */
                } else {
                    return OTI_ERR_SHAPE;
                }
            }
            count_in[l]++;
        }
    }

    if (has_arrow){
        st = ndt_expand_es(&so, -1, ell_ndim, pl->lo, &pl->no);
        if (st != OTI_OK){
            return st;
        }
        for (i = 0; i < pl->no; i++){
            int32_t l = pl->lo[i];
            if (l < 0 || l >= NDT_MAX_LABELS || count_in[l] == 0 || seen_out[l]){
                return OTI_ERR_ARGUMENT;
            }
            seen_out[l] = 1;
            pl->out_shape[i] = pl->dim[l];
        }
    } else {
        int32_t pos = 0;
        for (i = 52; i < 52 + ell_ndim; i++){
            if (count_in[i] > 0){
                pl->lo[pos] = i;
                pl->out_shape[pos] = pl->dim[i];
                pos++;
            }
        }
        for (i = 0; i < 52; i++){
            if (count_in[i] == 1){
                if (pos >= OTI_ND_MAXDIM){
                    return OTI_ERR_SHAPE;
                }
                pl->lo[pos] = i;
                pl->out_shape[pos] = pl->dim[i];
                pos++;
            }
        }
        pl->no = pos;
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Collapses repeated labels (diagonal) and sums labels not appearing in keep_mask[l] for one tensor.
static int ndt_es_reduce_op(oti_ctx* ctx, const ndarr_t* src, int32_t nin,
                            const int32_t* lin, const int8_t* keep,
                            ndarr_t* out, int32_t* nout, int32_t* lout){

    int32_t unique_l[OTI_ND_MAXDIM];
    int64_t unique_sh[OTI_ND_MAXDIM];
    int64_t unique_st[OTI_ND_MAXDIM];
    int32_t nu = 0, i, j;
    int32_t nkeep = 0, nsum = 0;
    int64_t keep_sh[OTI_ND_MAXDIM];
    int64_t sum_sh[OTI_ND_MAXDIM];
    int64_t sum_st[OTI_ND_MAXDIM];
    int64_t keep_st[OTI_ND_MAXDIM];
    int64_t ktot = 1, stot = 1;
    int64_t kidx[OTI_ND_MAXDIM], sidx[OTI_ND_MAXDIM];
    const double* ds = (const double*)src->data;
    double* dd;
    int st;

    nd_init_empty(out);

    for (i = 0; i < nin; i++){
        int32_t l = lin[i];
        int found = -1;
        for (j = 0; j < nu; j++){
            if (unique_l[j] == l){
                found = j;
                break;
            }
        }
        if (found < 0){
            unique_l[nu]  = l;
            unique_sh[nu] = src->shape[i];
            unique_st[nu] = src->strides[i];
            nu++;
        } else {
            /* Repeated label: take diagonal by adding strides. */
            unique_st[found] += src->strides[i];
        }
    }

    for (i = 0; i < nu; i++){
        if (keep[unique_l[i]]){
            lout[nkeep]    = unique_l[i];
            keep_sh[nkeep] = unique_sh[i];
            keep_st[nkeep] = unique_st[i];
            if (oti_ckd_mul_i64(ktot, keep_sh[nkeep], &ktot)){
                return OTI_ERR_SIZE;
            }
            nkeep++;
        } else {
            sum_sh[nsum] = unique_sh[i];
            sum_st[nsum] = unique_st[i];
            if (oti_ckd_mul_i64(stot, sum_sh[nsum], &stot)){
                return OTI_ERR_SIZE;
            }
            nsum++;
        }
    }

    *nout = nkeep;

    st = nd_alloc(ctx, OTI_F64, nkeep, keep_sh, ND_LAYOUT_C, 0, out);
    if (st != OTI_OK || ktot == 0){
        return st;
    }

    dd = (double*)out->data;
    memset(kidx, 0, sizeof(kidx));

    for (int64_t kl = 0; kl < ktot; kl++){
        int64_t obase = 0, dpos = 0;
        double acc = 0.0;

        for (i = 0; i < nkeep; i++){
            obase += kidx[i] * keep_st[i];
            dpos  += kidx[i] * out->strides[i];
        }

        if (stot > 0){
            memset(sidx, 0, sizeof(sidx));
            for (int64_t sl = 0; sl < stot; sl++){
                int64_t sbase = obase;
                for (i = 0; i < nsum; i++){
                    sbase += sidx[i] * sum_st[i];
                }
                acc += ds[sbase];
                for (i = nsum - 1; i >= 0; i--){
                    sidx[i]++;
                    if (sidx[i] < sum_sh[i]){
                        break;
                    }
                    sidx[i] = 0;
                }
            }
        }
        dd[dpos] = acc;

        for (i = nkeep - 1; i >= 0; i--){
            kidx[i]++;
            if (kidx[i] < keep_sh[i]){
                break;
            }
            kidx[i] = 0;
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ndt_einsum_core(oti_ctx* ctx, const ndt_es_plan_t* pl, const ndarr_t* a,
                           const ndarr_t* b, ndarr_t* out){

    int8_t keep_a[NDT_MAX_LABELS], keep_b[NDT_MAX_LABELS];
    int8_t in_a[NDT_MAX_LABELS], in_b[NDT_MAX_LABELS], in_o[NDT_MAX_LABELS];
    ndarr_t ra, rb, ta, tb, pa, pb, ctmp, cperm;
    int32_t la[OTI_ND_MAXDIM], lb[OTI_ND_MAXDIM], nla = 0, nlb = 0;
    int32_t batch_l[OTI_ND_MAXDIM], cont_l[OTI_ND_MAXDIM];
    int32_t free_a_l[OTI_ND_MAXDIM], free_b_l[OTI_ND_MAXDIM];
    int32_t nbatch = 0, ncont = 0, nfa = 0, nfb = 0;
    int32_t perm_a[OTI_ND_MAXDIM], perm_b[OTI_ND_MAXDIM], perm_o[OTI_ND_MAXDIM];
    int32_t lo_cur[OTI_ND_MAXDIM];
    int64_t bsh[OTI_ND_MAXDIM], btot = 1, m = 1, k = 1, n = 1;
    int64_t sh_a3[3], sh_b3[3], sh_c3[3], out_sh[OTI_ND_MAXDIM];
    int32_t i, j;
    int st;

    nd_init_empty(&ra);
    nd_init_empty(&rb);
    nd_init_empty(&ta);
    nd_init_empty(&tb);
    nd_init_empty(&pa);
    nd_init_empty(&pb);
    nd_init_empty(&ctmp);
    nd_init_empty(&cperm);

    memset(keep_a, 0, sizeof(keep_a));
    memset(keep_b, 0, sizeof(keep_b));
    memset(in_a, 0, sizeof(in_a));
    memset(in_b, 0, sizeof(in_b));
    memset(in_o, 0, sizeof(in_o));

    for (i = 0; i < pl->na; i++){
        in_a[pl->la[i]] = 1;
    }
    for (i = 0; i < pl->no; i++){
        in_o[pl->lo[i]] = 1;
        keep_a[pl->lo[i]] = 1;
    }

    if (pl->nops == 1){
        st = ndt_es_reduce_op(ctx, a, pl->na, pl->la, keep_a, &ra, &nla, la);
        if (st == OTI_OK){
            if (pl->no == 0){
                st = nd_assign(ctx, &ra, out);
            } else {
                for (i = 0; i < pl->no; i++){
                    for (j = 0; j < nla; j++){
                        if (la[j] == pl->lo[i]){
                            perm_o[i] = j;
                            break;
                        }
                    }
                }
                st = nd_view_transpose(&ra, pl->no, perm_o, &cperm);
                if (st == OTI_OK){
                    st = nd_assign(ctx, &cperm, out);
                }
            }
        }
        nd_release(&ra);
        return st;
    }

    for (i = 0; i < pl->nb; i++){
        in_b[pl->lb[i]] = 1;
    }
    for (i = 0; i < NDT_MAX_LABELS; i++){
        if (in_a[i] && (in_o[i] || in_b[i])){
            keep_a[i] = 1;
        }
        if (in_b[i] && (in_o[i] || in_a[i])){
            keep_b[i] = 1;
        }
    }

    st = ndt_es_reduce_op(ctx, a, pl->na, pl->la, keep_a, &ra, &nla, la);
    if (st == OTI_OK){
        st = ndt_es_reduce_op(ctx, b, pl->nb, pl->lb, keep_b, &rb, &nlb, lb);
    }
    if (st != OTI_OK){
        goto cleanup;
    }

    /* Classify labels into batch (in a, b, o), contracted (in a, b, !o), free_a, free_b. */
    for (i = 0; i < NDT_MAX_LABELS; i++){
        if (in_a[i] && in_b[i] && in_o[i]){
            batch_l[nbatch] = i;
            bsh[nbatch] = pl->dim[i];
            if (oti_ckd_mul_i64(btot, pl->dim[i], &btot)){
                st = OTI_ERR_SIZE;
                goto cleanup;
            }
            nbatch++;
        } else if (in_a[i] && in_b[i] && !in_o[i]){
            cont_l[ncont++] = i;
            if (oti_ckd_mul_i64(k, pl->dim[i], &k)){
                st = OTI_ERR_SIZE;
                goto cleanup;
            }
        } else if (in_a[i] && in_o[i]){
            free_a_l[nfa++] = i;
            if (oti_ckd_mul_i64(m, pl->dim[i], &m)){
                st = OTI_ERR_SIZE;
                goto cleanup;
            }
        } else if (in_b[i] && in_o[i]){
            free_b_l[nfb++] = i;
            if (oti_ckd_mul_i64(n, pl->dim[i], &n)){
                st = OTI_ERR_SIZE;
                goto cleanup;
            }
        }
    }

    /* Order A as (batch, free_a, cont), B as (batch, cont, free_b), broadcasting ellipsis 1s. */
    {
        int32_t pos = 0;
        for (i = 0; i < nbatch; i++){
            for (j = 0; j < nla; j++){
                if (la[j] == batch_l[i]){ perm_a[pos++] = j; break; }
            }
        }
        for (i = 0; i < nfa; i++){
            for (j = 0; j < nla; j++){
                if (la[j] == free_a_l[i]){ perm_a[pos++] = j; break; }
            }
        }
        for (i = 0; i < ncont; i++){
            for (j = 0; j < nla; j++){
                if (la[j] == cont_l[i]){ perm_a[pos++] = j; break; }
            }
        }
    }
    {
        int32_t pos = 0;
        for (i = 0; i < nbatch; i++){
            for (j = 0; j < nlb; j++){
                if (lb[j] == batch_l[i]){ perm_b[pos++] = j; break; }
            }
        }
        for (i = 0; i < ncont; i++){
            for (j = 0; j < nlb; j++){
                if (lb[j] == cont_l[i]){ perm_b[pos++] = j; break; }
            }
        }
        for (i = 0; i < nfb; i++){
            for (j = 0; j < nlb; j++){
                if (lb[j] == free_b_l[i]){ perm_b[pos++] = j; break; }
            }
        }
    }

    /* Allocate broadcast-safe packed 3-D arrays (btot, m, k) and (btot, k, n). */
    sh_a3[0] = btot; sh_a3[1] = m; sh_a3[2] = k;
    sh_b3[0] = btot; sh_b3[1] = k; sh_b3[2] = n;
    sh_c3[0] = btot; sh_c3[1] = m; sh_c3[2] = n;

    if (btot == 0 || m == 0 || n == 0){
        return OTI_OK;
    }
    if (k == 0){
        st = nd_fill(ctx, out, 0.0);
        goto cleanup;
    }

    {
        int64_t bidx[OTI_ND_MAXDIM], a_st[OTI_ND_MAXDIM], b_st[OTI_ND_MAXDIM];
        int64_t a_sh[OTI_ND_MAXDIM], b_sh[OTI_ND_MAXDIM];
        int64_t a_f[OTI_ND_MAXDIM], b_f[OTI_ND_MAXDIM];
        double *da3, *db3;
        const double *dra = (const double*)ra.data;
        const double *drb = (const double*)rb.data;

        st = nd_alloc(ctx, OTI_F64, 3, sh_a3, ND_LAYOUT_C, 0, &pa);
        if (st == OTI_OK){
            st = nd_alloc(ctx, OTI_F64, 3, sh_b3, ND_LAYOUT_C, 0, &pb);
        }
        if (st != OTI_OK){
            goto cleanup;
        }
        da3 = (double*)pa.data;
        db3 = (double*)pb.data;

        for (i = 0; i < nla; i++){
            a_sh[i] = ra.shape[perm_a[i]];
            a_st[i] = ra.strides[perm_a[i]];
        }
        for (i = 0; i < nlb; i++){
            b_sh[i] = rb.shape[perm_b[i]];
            b_st[i] = rb.strides[perm_b[i]];
        }

        memset(bidx, 0, sizeof(bidx));
        for (int64_t bi = 0; bi < btot; bi++){
            int64_t abase = 0, bbase = 0;
            int64_t mk = m * k, kn = k * n;

            for (i = 0; i < nbatch; i++){
                if (a_sh[i] > 1){ abase += bidx[i] * a_st[i]; }
                if (b_sh[i] > 1){ bbase += bidx[i] * b_st[i]; }
            }

            memset(a_f, 0, sizeof(a_f));
            for (int64_t li = 0; li < mk; li++){
                int64_t off = abase;
                for (i = 0; i < nfa + ncont; i++){
                    off += a_f[i] * a_st[nbatch + i];
                }
                da3[bi * mk + li] = dra[off];
                for (i = nfa + ncont - 1; i >= 0; i--){
                    a_f[i]++;
                    if (a_f[i] < a_sh[nbatch + i]){ break; }
                    a_f[i] = 0;
                }
            }

            memset(b_f, 0, sizeof(b_f));
            for (int64_t li = 0; li < kn; li++){
                int64_t off = bbase;
                for (i = 0; i < ncont + nfb; i++){
                    off += b_f[i] * b_st[nbatch + i];
                }
                db3[bi * kn + li] = drb[off];
                for (i = ncont + nfb - 1; i >= 0; i--){
                    b_f[i]++;
                    if (b_f[i] < b_sh[nbatch + i]){ break; }
                    b_f[i] = 0;
                }
            }

            for (i = nbatch - 1; i >= 0; i--){
                bidx[i]++;
                if (bidx[i] < bsh[i]){ break; }
                bidx[i] = 0;
            }
        }
    }

    st = nd_alloc(ctx, OTI_F64, 3, sh_c3, ND_LAYOUT_C, 0, &ctmp);
    if (st == OTI_OK){
        st = nd_matmul_to(ctx, &pa, &pb, &ctmp);
    }
    if (st != OTI_OK){
        goto cleanup;
    }

    {
        int32_t pos = 0;
        for (i = 0; i < nbatch; i++){
            lo_cur[pos] = batch_l[i];
            out_sh[pos] = pl->dim[batch_l[i]];
            pos++;
        }
        for (i = 0; i < nfa; i++){
            lo_cur[pos] = free_a_l[i];
            out_sh[pos] = pl->dim[free_a_l[i]];
            pos++;
        }
        for (i = 0; i < nfb; i++){
            lo_cur[pos] = free_b_l[i];
            out_sh[pos] = pl->dim[free_b_l[i]];
            pos++;
        }
        st = nd_reshape(ctx, &ctmp, pl->no, out_sh, ND_LAYOUT_C, &ta, NULL);
        if (st == OTI_OK){
            if (pl->no == 0){
                st = nd_assign(ctx, &ta, out);
            } else {
                for (i = 0; i < pl->no; i++){
                    for (j = 0; j < pl->no; j++){
                        if (lo_cur[j] == pl->lo[i]){
                            perm_o[i] = j;
                            break;
                        }
                    }
                }
                st = nd_view_transpose(&ta, pl->no, perm_o, &cperm);
                if (st == OTI_OK){
                    st = nd_assign(ctx, &cperm, out);
                }
            }
        }
    }

cleanup:
    nd_release(&ta);
    nd_release(&tb);
    nd_release(&ctmp);
    nd_release(&pa);
    nd_release(&pb);
    nd_release(&ra);
    nd_release(&rb);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_einsum(oti_ctx* ctx, const char* subscripts, const ndarr_t* a, const ndarr_t* b,
              ndarr_t* res){

    ndt_es_plan_t pl;
    int st;

    ndbl_debug_res(res);

    if (res == NULL){
        st = OTI_ERR_ARGUMENT;
    } else {
        nd_init_empty(res);
        st = oti_ctx_check(ctx);
        if (st == OTI_OK){
            st = ndbl_check_in(a);
        }
        if (st == OTI_OK && b != NULL){
            st = ndbl_check_in(b);
        }
        if (st == OTI_OK){
            st = ndt_plan_einsum(subscripts, a, b, &pl);
        }
        if (st == OTI_OK){
            st = nd_alloc(ctx, OTI_F64, pl.no, pl.out_shape, ND_LAYOUT_C, 0, res);
        }
        if (st == OTI_OK){
            st = ndt_einsum_core(ctx, &pl, a, b, res);
            if (st != OTI_OK){
                nd_release(res);
            }
        }
    }

    if (st != OTI_OK){
        oti_ctx_set_error(ctx, st, "nd_einsum", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_einsum_to(oti_ctx* ctx, const char* subscripts, const ndarr_t* a, const ndarr_t* b,
                 ndarr_t* out){

    ndt_es_plan_t pl;
    ndarr_t tmp;
    int64_t held = 0;
    int st = oti_ctx_check(ctx);

    if (st == OTI_OK){
        st = ndbl_check_in(a);
    }
    if (st == OTI_OK && b != NULL){
        st = ndbl_check_in(b);
    }
    if (st == OTI_OK){
        st = ndbl_check_out(out);
    }
    if (st == OTI_OK){
        st = ndt_plan_einsum(subscripts, a, b, &pl);
    }
    if (st == OTI_OK && !ndbl_same_shape(out, pl.no, pl.out_shape)){
        st = OTI_ERR_SHAPE;
    }

    if (st == OTI_OK){
        int overlap = (b != NULL) ? ndbl_shares(out, a, b) : ndbl_shares(out, a, a);
        if (overlap){
            st = ndbl_overlap_tmp(ctx, pl.no, pl.out_shape, &tmp, &held);
            if (st == OTI_OK){
                st = ndt_einsum_core(ctx, &pl, a, b, &tmp);
            }
            if (st == OTI_OK){
                st = nd_assign(ctx, &tmp, out);
            }
            nd_release(&tmp);
        } else {
            st = ndt_einsum_core(ctx, &pl, a, b, out);
        }
    }

    if (st != OTI_OK){
        oti_ctx_set_error(ctx, st, "nd_einsum_to", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------
