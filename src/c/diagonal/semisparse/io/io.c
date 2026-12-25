// Diagonal save / read binary format ('OTG' version 1, PLAN-diagonal.md Section 3.6).
// Unity-included from src/c/diagonal.c; static prefix: dgis_.
// Declarations and format specification in include/oti/diagonal/io/io.h.
// UTF-8 paths only via oti_fopen() / oti_remove(). Zero exit(); zero dhelpl_t.

#include <sys/types.h>

const char* dgio_strerror(int status){
    switch (status){
        case DGIO_OK:            return "success";
        case DGIO_ERR_OPEN:      return "cannot open the file";
        case DGIO_ERR_IO:        return "read or write error";
        case DGIO_ERR_MAGIC:     return "not a diagonal OTI file (bad magic number)";
        case DGIO_ERR_VERSION:   return "unsupported diagonal file format version";
        case DGIO_ERR_TYPE:      return "the file holds another diagonal type";
        case DGIO_ERR_FORMAT:    return "corrupt diagonal file (inconsistent header or data)";
        case DGIO_ERR_TRUNCATED: return "truncated diagonal file";
        case DGIO_ERR_SIZE:      return "diagonal file is longer than its header says";
        case DGIO_ERR_ARGUMENT:  return "invalid argument (NULL pointer or unrepresentable object)";
        default:                 return "unknown diagonal I/O status";
    }
}

static int dgis_host_order(void){
    const uint16_t one = 1;
    return (*(const uint8_t*)&one == 1) ? DGIO_LITTLE_ENDIAN : DGIO_BIG_ENDIAN;
}

static uint64_t dgis_labels_bytes(bases_t k, int subtype){
    if (subtype == DGIO_SUB_DENSE || k == 0){
        return 0;
    }
    return (((uint64_t)k * sizeof(bases_t) + 7u) / 8u) * 8u;
}

static int dgis_labels_valid(const bases_t* p_bases, bases_t k){
    bases_t i;
    if (k == 0){
        return 1;
    }
    if (p_bases == NULL || p_bases[0] == 0){
        return 0;
    }
    for (i = 1; i < k; i++){
        if (p_bases[i] <= p_bases[i - 1]){
            return 0;
        }
    }
    return 1;
}

static int dgis_scalar_bytes(bases_t k, ord_t trc, int subtype, uint64_t* p_bytes){
    uint64_t nblocks = 1;
    uint64_t labels = dgis_labels_bytes(k, subtype);

    if (oarrdss_nblocks_checked(k, trc, &nblocks) != OTI_OK){
        return DGIO_ERR_FORMAT;
    }
    if (nblocks > (UINT64_MAX - labels) / sizeof(coeff_t)){
        return DGIO_ERR_FORMAT;
    }
    *p_bytes = labels + nblocks * sizeof(coeff_t);
    return DGIO_OK;
}

static int dgis_soa_bytes(bases_t k, ord_t trc, int subtype, uint64_t nrows, uint64_t ncols,
                          uint64_t* p_bytes){
    uint64_t nblocks = 1, size, labels = dgis_labels_bytes(k, subtype);

    if (nrows != 0 && ncols > UINT64_MAX / nrows){
        return DGIO_ERR_FORMAT;
    }
    size = nrows * ncols;
    if (oarrdss_nblocks_checked(k, trc, &nblocks) != OTI_OK){
        return DGIO_ERR_FORMAT;
    }
    if (size != 0 && nblocks > (UINT64_MAX - labels) / sizeof(coeff_t) / size){
        return DGIO_ERR_FORMAT;
    }
    *p_bytes = labels + nblocks * size * sizeof(coeff_t);
    return DGIO_OK;
}

static int dgis_shape_ok(int ndim, const uint64_t* shape, uint64_t nrows, uint64_t ncols){
    uint64_t cols = 1;
    int i;

    if (ndim == 0){
        return nrows == 1 && ncols == 1;
    }
    for (i = 1; i < ndim; i++){
        if (shape[i] != 0 && cols > UINT64_MAX / shape[i]){
            return 0;
        }
        cols *= shape[i];
    }
    return shape[0] == nrows && cols == ncols;
}

static int dgis_write(FILE* file, const void* p_src, size_t n){
    return (n == 0 || fwrite(p_src, 1, n, file) == n) ? DGIO_OK : DGIO_ERR_IO;
}

static int dgis_read(FILE* file, void* p_dst, size_t n){
    if (n == 0 || fread(p_dst, 1, n, file) == n){
        return DGIO_OK;
    }
    return feof(file) ? DGIO_ERR_TRUNCATED : DGIO_ERR_IO;
}

static int dgis_header_write(FILE* file, int type, int subtype, ord_t trc, ord_t act,
                             uint32_t nbases, uint64_t nrows, uint64_t ncols, uint64_t payload,
                             int ndim, const uint64_t* shape, int layout){
    uint8_t head[DGIO_HEADER_BYTES];
    const char magic[4] = {(char)0x93, 'O', 'T', 'G'};
    const uint16_t version = DGIO_VERSION;
    const uint32_t nd = (uint32_t)ndim;

    memset(head, 0, sizeof(head));
    memcpy(head, magic, 4);
    memcpy(head + 4, &version, sizeof(version));

    head[6]  = (uint8_t)type;
    head[7]  = (uint8_t)dgis_host_order();
    head[8]  = (uint8_t)subtype;
    head[9]  = (subtype == DGIO_SUB_DENSE) ? (uint8_t)0 : (uint8_t)sizeof(bases_t);
    head[10] = trc;
    head[11] = act;

    memcpy(head + 12, &nbases, sizeof(nbases));
    memcpy(head + 16, &nrows, sizeof(nrows));
    memcpy(head + 24, &ncols, sizeof(ncols));
    memcpy(head + 32, &payload, sizeof(payload));
    memcpy(head + 40, &nd, sizeof(nd));
    head[44] = (uint8_t)layout;

    if (fwrite(head, 1, sizeof(head), file) != sizeof(head)){
        return DGIO_ERR_IO;
    }
    if (ndim > 0 && fwrite(shape, sizeof(uint64_t), (size_t)ndim, file) != (size_t)ndim){
        return DGIO_ERR_IO;
    }
    return DGIO_OK;
}

static int dgis_file_bytes(FILE* file, uint64_t* p_bytes){
    off_t n;

    if (fseeko(file, 0, SEEK_END) != 0){
        return DGIO_ERR_IO;
    }
    n = ftello(file);
    if (n < 0 || fseeko(file, 0, SEEK_SET) != 0){
        return DGIO_ERR_IO;
    }
    *p_bytes = (uint64_t)n;
    return DGIO_OK;
}

static int dgis_header_read(FILE* file, dgio_info_t* p_info){
    uint8_t head[DGIO_HEADER_BYTES];
    uint16_t version;
    uint32_t nd;
    uint64_t file_bytes;
    size_t got;
    int status, i;
    dgio_info_t info;

    status = dgis_file_bytes(file, &file_bytes);
    if (status != DGIO_OK){
        return status;
    }

    got = fread(head, 1, sizeof(head), file);
    if (got < 4 || head[0] != 0x93 || head[1] != 'O' || head[2] != 'T' || head[3] != 'G'){
        return DGIO_ERR_MAGIC;
    }
    if (got < sizeof(head)){
        return DGIO_ERR_TRUNCATED;
    }

    memcpy(&version, head + 4, sizeof(version));
    if (version != DGIO_VERSION){
        return DGIO_ERR_VERSION;
    }

    memset(&info, 0, sizeof(info));
    info.version   = version;
    info.type      = head[6];
    info.subtype   = head[8];
    info.trc_order = head[10];
    info.act_order = head[11];

    memcpy(&info.nbases, head + 12, sizeof(info.nbases));
    memcpy(&info.nrows, head + 16, sizeof(info.nrows));
    memcpy(&info.ncols, head + 24, sizeof(info.ncols));
    memcpy(&info.payload, head + 32, sizeof(info.payload));
    memcpy(&nd, head + 40, sizeof(nd));
    info.layout = head[44];

    if (head[7] != dgis_host_order()){
        return DGIO_ERR_FORMAT;
    }
    if (info.type != DGIO_TYPE_SCALAR && info.type != DGIO_TYPE_AOS && info.type != DGIO_TYPE_SOA){
        return DGIO_ERR_FORMAT;
    }
    if (info.type == DGIO_TYPE_AOS){
        if (info.subtype != DGIO_SUB_AOS || head[9] != sizeof(bases_t)
            || info.nbases != 0 || info.layout != DGIO_LAYOUT_C){
            return DGIO_ERR_FORMAT;
        }
    } else {
        if (info.subtype == DGIO_SUB_BASES){
            if (head[9] != sizeof(bases_t)){
                return DGIO_ERR_FORMAT;
            }
        } else if (info.subtype == DGIO_SUB_DENSE){
            if (head[9] != 0){
                return DGIO_ERR_FORMAT;
            }
        } else {
            return DGIO_ERR_FORMAT;
        }
    }

    if (info.act_order > info.trc_order || info.trc_order > _MAXORDER_OTI
        || info.nbases > (uint32_t)((bases_t)~(bases_t)0)){
        return DGIO_ERR_FORMAT;
    }
    if (info.type == DGIO_TYPE_SCALAR && (info.nrows != 1 || info.ncols != 1 || nd != 0)){
        return DGIO_ERR_FORMAT;
    }
    if (nd > DGIO_MAX_NDIM
        || (info.layout != DGIO_LAYOUT_F && info.layout != DGIO_LAYOUT_C)){
        return DGIO_ERR_FORMAT;
    }
    for (i = 45; i < DGIO_HEADER_BYTES; i++){
        if (head[i] != 0){
            return DGIO_ERR_FORMAT;
        }
    }

    info.ndim       = (int)nd;
    info.head_bytes = DGIO_HEADER_BYTES + 8u * (uint64_t)nd;

    if (file_bytes < info.head_bytes){
        return DGIO_ERR_TRUNCATED;
    }
    if (nd > 0 && fread(info.shape, sizeof(uint64_t), nd, file) != nd){
        return DGIO_ERR_TRUNCATED;
    }
    for (i = 0; i < (int)nd; i++){
        if (info.shape[i] > (uint64_t)INT64_MAX){
            return DGIO_ERR_FORMAT;
        }
    }
    if (!dgis_shape_ok(info.ndim, info.shape, info.nrows, info.ncols)){
        return DGIO_ERR_FORMAT;
    }

    if (info.type == DGIO_TYPE_SOA){
        uint64_t nz = 1, nblocks = 1;
        if (oarrdss_nblocks_checked((bases_t)info.nbases, info.trc_order, &nblocks) != OTI_OK){
            return DGIO_ERR_FORMAT;
        }
        nz = nblocks;
        for (i = 0; i < info.ndim; i++){
            if (info.shape[i] > 0){
                if (nz > (uint64_t)(INT64_MAX / (int64_t)sizeof(coeff_t)) / info.shape[i]){
                    return DGIO_ERR_FORMAT;
                }
                nz *= info.shape[i];
            }
        }
    } else if (info.type == DGIO_TYPE_AOS){
        uint64_t lim = (uint64_t)INT64_MAX / sizeof(dssotinum_t);
        uint64_t nz = 1;
        for (i = 0; i < info.ndim; i++){
            if (info.shape[i] > 0){
                if (info.shape[i] > lim || nz > lim / info.shape[i]){
                    return DGIO_ERR_FORMAT;
                }
                nz *= info.shape[i];
            }
        }
    }

    if (info.payload > UINT64_MAX - info.head_bytes){
        return DGIO_ERR_FORMAT;
    }
    if (file_bytes < info.head_bytes + info.payload){
        return DGIO_ERR_TRUNCATED;
    }
    if (file_bytes > info.head_bytes + info.payload){
        return DGIO_ERR_SIZE;
    }

    *p_info = info;
    return DGIO_OK;
}

int dgio_peek(const char* filename, dgio_info_t* p_info){
    FILE* file;
    int status;

    if (filename == NULL || p_info == NULL){
        return DGIO_ERR_ARGUMENT;
    }
    file = oti_fopen(filename, "rb");
    if (file == NULL){
        return DGIO_ERR_OPEN;
    }
    status = dgis_header_read(file, p_info);
    fclose(file);
    return status;
}

static int dgis_labels_write(FILE* file, const bases_t* p_bases, bases_t k, int subtype){
    static const uint8_t zeros[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    uint64_t pad;
    int status;

    if (subtype == DGIO_SUB_DENSE || k == 0){
        return DGIO_OK;
    }
    pad    = dgis_labels_bytes(k, subtype) - (uint64_t)k * sizeof(bases_t);
    status = dgis_write(file, p_bases, (size_t)k * sizeof(bases_t));
    return (status != DGIO_OK) ? status : dgis_write(file, zeros, (size_t)pad);
}

static int dgis_labels_read(FILE* file, bases_t* p_bases, bases_t k, int subtype){
    uint8_t pad[8];
    uint64_t npad, i;
    int status;

    if (subtype == DGIO_SUB_DENSE || k == 0){
        return DGIO_OK;
    }
    npad   = dgis_labels_bytes(k, subtype) - (uint64_t)k * sizeof(bases_t);
    status = dgis_read(file, p_bases, (size_t)k * sizeof(bases_t));
    if (status == DGIO_OK){
        status = dgis_read(file, pad, (size_t)npad);
    }
    if (status != DGIO_OK){
        return status;
    }
    for (i = 0; i < npad; i++){
        if (pad[i] != 0){
            return DGIO_ERR_FORMAT;
        }
    }
    return dgis_labels_valid(p_bases, k) ? DGIO_OK : DGIO_ERR_FORMAT;
}

static int dgis_all_zero(const coeff_t* p, uint64_t lo, uint64_t hi){
    uint64_t i;
    for (i = lo; i < hi; i++){
        if (p[i] != 0.0){
            return 0;
        }
    }
    return 1;
}

static int dgis_scalar_read(FILE* file, bases_t k, ord_t trc, ord_t act, int subtype,
                            dssotinum_t* res){
    bases_t* p_bases = NULL;
    dssotinum_t num = dssoti_init();
    size_t nimag = 0;
    int status;

    if (dssoti_nimag_checked(k, trc, &nimag) != OTI_OK){
        return DGIO_ERR_FORMAT;
    }

    if (subtype == DGIO_SUB_BASES){
        if (k > 0){
            p_bases = (bases_t*)malloc((size_t)k * sizeof(bases_t));
            if (p_bases == NULL){
                return DGIO_ERR_IO;
            }
        }
        status = dgis_labels_read(file, p_bases, k, subtype);
        if (status != DGIO_OK){
            free(p_bases);
            return status;
        }
        status = dssoti_create_empty_to(p_bases, k, trc, &num);
        free(p_bases);
        if (status != OTI_OK){
            dssoti_free(&num);
            return DGIO_ERR_IO;
        }
    } else {
        num.re        = 0.0;
        num.p_bases   = NULL;
        num.nbases    = k;
        num.cap_bases = k;
        num.act_order = 0;
        num.trc_order = trc;
        num.flag      = 1;
        num.p_im      = (nimag > 0) ? (coeff_t*)calloc(nimag, sizeof(coeff_t)) : NULL;
        if (nimag > 0 && num.p_im == NULL){
            return DGIO_ERR_IO;
        }
    }

    status = dgis_read(file, &num.re, sizeof(coeff_t));
    if (status == DGIO_OK && nimag > 0){
        status = dgis_read(file, num.p_im, nimag * sizeof(coeff_t));
    }
    if (status == DGIO_OK && act < trc && nimag > 0
        && !dgis_all_zero(num.p_im, (uint64_t)act * (uint64_t)k, (uint64_t)nimag)){
        status = DGIO_ERR_FORMAT;
    }
    if (status != DGIO_OK){
        dssoti_free(&num);
        return status;
    }

    num.act_order = act;
    *res = num;
    return DGIO_OK;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     SCALAR I/O     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

int dssoti_save(const char* filename, const dssotinum_t* num){
    FILE* file;
    uint64_t payload = 0;
    size_t nimag = 0;
    int subtype, status;

    if (filename == NULL || num == NULL
        || num->act_order > num->trc_order
        || num->trc_order > _MAXORDER_OTI
        || (num->nbases > 0 && num->trc_order > 0 && num->p_im == NULL)){
        return DGIO_ERR_ARGUMENT;
    }
    subtype = (num->nbases > 0 && num->p_bases == NULL) ? DGIO_SUB_DENSE : DGIO_SUB_BASES;
    if (subtype == DGIO_SUB_BASES && !dgis_labels_valid(num->p_bases, num->nbases)){
        return DGIO_ERR_ARGUMENT;
    }
    if (dgis_scalar_bytes(num->nbases, num->trc_order, subtype, &payload) != DGIO_OK
        || dssoti_nimag_checked(num->nbases, num->trc_order, &nimag) != OTI_OK){
        return DGIO_ERR_ARGUMENT;
    }

    file = oti_fopen(filename, "wb");
    if (file == NULL){
        return DGIO_ERR_OPEN;
    }
    status = dgis_header_write(file, DGIO_TYPE_SCALAR, subtype, num->trc_order, num->act_order,
                               num->nbases, 1, 1, payload, 0, NULL, DGIO_LAYOUT_F);
    if (status == DGIO_OK){
        status = dgis_labels_write(file, num->p_bases, num->nbases, subtype);
    }
    if (status == DGIO_OK){
        status = dgis_write(file, &num->re, sizeof(coeff_t));
    }
    if (status == DGIO_OK && nimag > 0){
        status = dgis_write(file, num->p_im, nimag * sizeof(coeff_t));
    }
    if (fclose(file) != 0 && status == DGIO_OK){
        status = DGIO_ERR_IO;
    }
    if (status != DGIO_OK){
        oti_remove(filename);
    }
    return status;
}

int dssoti_read(const char* filename, dssotinum_t* res){
    FILE* file;
    dgio_info_t info;
    uint64_t expected = 0;
    int status;

    if (filename == NULL || res == NULL){
        return DGIO_ERR_ARGUMENT;
    }
    memset(&info, 0, sizeof(info));
    *res = dssoti_init();
    file = oti_fopen(filename, "rb");
    if (file == NULL){
        return DGIO_ERR_OPEN;
    }

    status = dgis_header_read(file, &info);
    if (status == DGIO_OK && info.type != DGIO_TYPE_SCALAR){
        status = DGIO_ERR_TYPE;
    }
    if (status == DGIO_OK){
        status = dgis_scalar_bytes((bases_t)info.nbases, info.trc_order, info.subtype, &expected);
    }
    if (status == DGIO_OK && expected != info.payload){
        status = DGIO_ERR_FORMAT;
    }
    if (status == DGIO_OK){
        status = dgis_scalar_read(file, (bases_t)info.nbases, info.trc_order, info.act_order,
                                  info.subtype, res);
    }
    fclose(file);
    return status;
}

// -------------------------------------------------------------------------------------------------------
// ----------------------------------------     SOA I/O     ----------------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_save(const char* filename, const oarrdss_t* arr){
    uint64_t shape[DGIO_MAX_NDIM];
    int32_t d, ndim;

    if (arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return DGIO_ERR_ARGUMENT;
    }
    ndim = oarrdss_ndim(arr);
    if (ndim < 0 || ndim > DGIO_MAX_NDIM){
        return DGIO_ERR_ARGUMENT;
    }
    for (d = 0; d < ndim; d++){
        shape[d] = (uint64_t)oarrdss_shape(arr, d);
    }
    return oarrdss_save_shape(filename, arr, (int)ndim, (ndim > 0) ? shape : NULL);
}

int oarrdss_save_shape(const char* filename, const oarrdss_t* arr, int ndim, const uint64_t* shape){
    FILE* file;
    uint64_t payload = 0, nrows, ncols, size;
    size_t nreal = 0;
    int status, io_layout, subtype;
    int32_t c_layout;
    oarrdss_t packed;
    const oarrdss_t* src = arr;
    bases_t k;
    const bases_t* abases;
    ord_t trc, act;
    const coeff_t* ad;

    if (filename == NULL || arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return DGIO_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&packed);
    c_layout = dgob_compact_layout(arr);
    if (c_layout == DGOB_LAYOUT_NONE){
        dgob_shape_t S = dgob_shape_f(arr);
        if (dgob_pack(arr, &S, &packed) != OTI_OK){
            return DGIO_ERR_IO;
        }
        src      = &packed;
        c_layout = DGOB_LAYOUT_F;
    }

    io_layout = (c_layout == DGOB_LAYOUT_C) ? DGIO_LAYOUT_C : DGIO_LAYOUT_F;
    subtype   = oarrdss_is_dense(src) ? DGIO_SUB_DENSE : DGIO_SUB_BASES;
    k         = oarrdss_nbases(src);
    abases    = oarrdss_bases(src);
    trc       = oarrdss_trc_order(src);
    act       = oarrdss_act_order(src);
    nrows     = oarrdss_nrows(src);
    ncols     = oarrdss_ncols(src);
    size      = oarrdss_size(src);
    ad        = oarrdss_data(src);

    if ((subtype == DGIO_SUB_BASES && !dgis_labels_valid(abases, k))
        || act > trc || trc > _MAXORDER_OTI || size != nrows * ncols
        || ndim < 0 || ndim > DGIO_MAX_NDIM || (ndim > 0 && shape == NULL)
        || !dgis_shape_ok(ndim, shape, nrows, ncols)){
        oarrdss_free(&packed);
        return DGIO_ERR_ARGUMENT;
    }

    status = dgis_soa_bytes(k, trc, subtype, nrows, ncols, &payload);
    if (status != DGIO_OK){
        oarrdss_free(&packed);
        return DGIO_ERR_ARGUMENT;
    }

    nreal = (size_t)((payload - dgis_labels_bytes(k, subtype)) / sizeof(coeff_t));
    if (nreal > 0 && ad == NULL){
        oarrdss_free(&packed);
        return DGIO_ERR_ARGUMENT;
    }

    file = oti_fopen(filename, "wb");
    if (file == NULL){
        oarrdss_free(&packed);
        return DGIO_ERR_OPEN;
    }

    status = dgis_header_write(file, DGIO_TYPE_SOA, subtype, trc, act, k, nrows, ncols, payload,
                               ndim, shape, io_layout);
    if (status == DGIO_OK){
        status = dgis_labels_write(file, abases, k, subtype);
    }
    if (status == DGIO_OK && nreal > 0){
        status = dgis_write(file, ad, nreal * sizeof(coeff_t));
    }
    if (fclose(file) != 0 && status == DGIO_OK){
        status = DGIO_ERR_IO;
    }
    if (status != DGIO_OK){
        oti_remove(filename);
    }
    oarrdss_free(&packed);
    return status;
}

int oarrdss_read(const char* filename, oarrdss_t* res){
    FILE* file;
    dgio_info_t info;
    uint64_t expected = 0, nblocks = 1;
    bases_t* p_bases = NULL;
    bases_t k;
    oarrdss_t arr;
    dgob_shape_t S;
    int32_t d, kind;
    int status, st_alloc;

    if (filename == NULL || res == NULL){
        return DGIO_ERR_ARGUMENT;
    }
    memset(&info, 0, sizeof(info));
    *res = oarrdss_init();
    file = oti_fopen(filename, "rb");
    if (file == NULL){
        return DGIO_ERR_OPEN;
    }

    status = dgis_header_read(file, &info);
    k      = (bases_t)info.nbases;
    if (status == DGIO_OK && info.type != DGIO_TYPE_SOA){
        status = DGIO_ERR_TYPE;
    }
    if (status == DGIO_OK){
        status = dgis_soa_bytes(k, info.trc_order, info.subtype, info.nrows, info.ncols, &expected);
    }
    if (status == DGIO_OK && expected != info.payload){
        status = DGIO_ERR_FORMAT;
    }
    if (status != DGIO_OK){
        fclose(file);
        return status;
    }

    if (info.subtype == DGIO_SUB_BASES && k > 0){
        p_bases = (bases_t*)malloc((size_t)k * sizeof(bases_t));
        if (p_bases == NULL){
            fclose(file);
            return DGIO_ERR_IO;
        }
    }
    status = dgis_labels_read(file, p_bases, k, info.subtype);
    if (status != DGIO_OK){
        free(p_bases);
        fclose(file);
        return status;
    }

    S.sdim   = info.ndim;
    S.layout = (info.layout == DGIO_LAYOUT_C) ? ND_LAYOUT_C : ND_LAYOUT_F;
    for (d = 0; d < info.ndim; d++){
        S.ext[d] = info.shape[d];
    }
    kind = (info.subtype == DGIO_SUB_DENSE) ? OTI_META_DIAG_DENSE : OTI_META_DIAG_BASES;
    oarrdss_init_empty(&arr);
    st_alloc = dgob_result_shape_kind(&arr, kind, p_bases, k, &S, info.trc_order, NULL);
    free(p_bases);
    if (st_alloc != OTI_OK){
        fclose(file);
        return (st_alloc == OTI_ERR_MEMORY) ? DGIO_ERR_IO : DGIO_ERR_FORMAT;
    }

    (void)oarrdss_nblocks_checked(k, info.trc_order, &nblocks);
    if (oarrdss_size(&arr) > 0){
        size_t nreal = (size_t)nblocks * (size_t)oarrdss_size(&arr);
        if (oarrdss_data(&arr) == NULL){
            oarrdss_free(&arr);
            fclose(file);
            return DGIO_ERR_IO;
        }
        status = dgis_read(file, oarrdss_data(&arr), nreal * sizeof(coeff_t));
        if (status == DGIO_OK && info.act_order < info.trc_order && k > 0){
            uint64_t lo = (1u + (uint64_t)info.act_order * (uint64_t)k) * oarrdss_size(&arr);
            uint64_t hi = nblocks * oarrdss_size(&arr);
            if (!dgis_all_zero(oarrdss_data(&arr), lo, hi)){
                status = DGIO_ERR_FORMAT;
            }
        }
    }

    fclose(file);
    if (status != DGIO_OK){
        oarrdss_free(&arr);
        return status;
    }
    oarrdss_set_act_order(&arr, info.act_order);
    *res = arr;
    return DGIO_OK;
}

// -------------------------------------------------------------------------------------------------------
// ----------------------------------------     AOS I/O     ----------------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgis_aos_record_bytes(bases_t k, ord_t trc, int subtype, uint64_t* p_bytes){
    int status = dgis_scalar_bytes(k, trc, subtype, p_bytes);
    if (status != DGIO_OK){
        return status;
    }
    if (*p_bytes > UINT64_MAX - 8u){
        return DGIO_ERR_FORMAT;
    }
    *p_bytes += 8u;
    return DGIO_OK;
}

int arrdss_save(const char* filename, const arrdss_t* arr){
    uint64_t shape[DGIO_MAX_NDIM];
    int nd, d;

    if (arr == NULL){
        return DGIO_ERR_ARGUMENT;
    }
    nd = (int)arrdss_ndim(arr);
    if (nd < 0 || nd > DGIO_MAX_NDIM){
        return DGIO_ERR_ARGUMENT;
    }
    for (d = 0; d < nd; d++){
        shape[d] = (uint64_t)arrdss_shape(arr, d);
    }
    return arrdss_save_shape(filename, arr, nd, (nd > 0) ? shape : NULL);
}

int arrdss_save_shape(const char* filename, const arrdss_t* arr, int ndim, const uint64_t* shape){
    FILE* file;
    uint64_t payload = 0, i, bytes = 0, sz, nr, nc;
    const dssotinum_t* p_data;
    ord_t trc = 0, act = 0;
    int status = DGIO_OK;

    if (filename == NULL || arr == NULL){
        return DGIO_ERR_ARGUMENT;
    }
    sz     = arrdss_size(arr);
    nr     = arrdss_nrows(arr);
    nc     = arrdss_ncols(arr);
    p_data = arrdss_data(arr);

    if (sz != nr * nc || (sz > 0 && p_data == NULL)
        || ndim < 0 || ndim > DGIO_MAX_NDIM || (ndim > 0 && shape == NULL)
        || !dgis_shape_ok(ndim, shape, nr, nc)){
        return DGIO_ERR_ARGUMENT;
    }

    for (i = 0; i < sz; i++){
        const dssotinum_t* num = &p_data[i];
        int sub = (num->nbases > 0 && num->p_bases == NULL) ? DGIO_SUB_DENSE : DGIO_SUB_BASES;

        if ((num->nbases > 0 && num->trc_order > 0 && num->p_im == NULL)
            || num->act_order > num->trc_order || num->trc_order > _MAXORDER_OTI
            || (sub == DGIO_SUB_BASES && !dgis_labels_valid(num->p_bases, num->nbases))
            || dgis_aos_record_bytes(num->nbases, num->trc_order, sub, &bytes) != DGIO_OK
            || bytes > UINT64_MAX - payload){
            return DGIO_ERR_ARGUMENT;
        }
        payload += bytes;
        if (num->trc_order > trc){ trc = num->trc_order; }
        if (num->act_order > act){ act = num->act_order; }
    }

    file = oti_fopen(filename, "wb");
    if (file == NULL){
        return DGIO_ERR_OPEN;
    }
    status = dgis_header_write(file, DGIO_TYPE_AOS, DGIO_SUB_AOS, trc, act, 0, nr, nc, payload,
                               ndim, shape, DGIO_LAYOUT_C);

    for (i = 0; i < sz && status == DGIO_OK; i++){
        const dssotinum_t* num = &p_data[i];
        int sub = (num->nbases > 0 && num->p_bases == NULL) ? DGIO_SUB_DENSE : DGIO_SUB_BASES;
        uint8_t head[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        uint16_t k = (uint16_t)num->nbases;
        size_t nimag = 0;

        head[0] = num->trc_order;
        head[1] = num->act_order;
        memcpy(head + 2, &k, sizeof(k));
        head[4] = (uint8_t)sub;

        (void)dssoti_nimag_checked(num->nbases, num->trc_order, &nimag);

        status = dgis_write(file, head, sizeof(head));
        if (status == DGIO_OK){
            status = dgis_labels_write(file, num->p_bases, num->nbases, sub);
        }
        if (status == DGIO_OK){
            status = dgis_write(file, &num->re, sizeof(coeff_t));
        }
        if (status == DGIO_OK && nimag > 0){
            status = dgis_write(file, num->p_im, nimag * sizeof(coeff_t));
        }
    }

    if (fclose(file) != 0 && status == DGIO_OK){
        status = DGIO_ERR_IO;
    }
    if (status != DGIO_OK){
        oti_remove(filename);
    }
    return status;
}

int arrdss_read(const char* filename, arrdss_t* res){
    FILE* file;
    dgio_info_t info;
    arrdss_t arr;
    uint64_t i, size, consumed = 0, bytes = 0;
    int status;

    if (filename == NULL || res == NULL){
        return DGIO_ERR_ARGUMENT;
    }
    memset(&info, 0, sizeof(info));
    *res = arrdss_init();
    file = oti_fopen(filename, "rb");
    if (file == NULL){
        return DGIO_ERR_OPEN;
    }

    status = dgis_header_read(file, &info);
    if (status == DGIO_OK && info.type != DGIO_TYPE_AOS){
        status = DGIO_ERR_TYPE;
    }
    if (status == DGIO_OK && info.nrows != 0 && info.ncols > UINT64_MAX / info.nrows){
        status = DGIO_ERR_FORMAT;
    }
    size = info.nrows * info.ncols;
    // Each record is at least 16 bytes (8B header + 8B real), bounding allocation by file size.
    if (status == DGIO_OK && (size > info.payload / 16u || (size == 0 && info.payload != 0))){
        status = DGIO_ERR_FORMAT;
    }
    if (status != DGIO_OK){
        fclose(file);
        return status;
    }

    arrdss_init_empty(&arr);
    status = arrdss_zeros_to(info.nrows, info.ncols, 0, &arr);
    if (status == OTI_OK && info.ndim != 2){
        int64_t sh[DGIO_MAX_NDIM];
        int d;
        for (d = 0; d < info.ndim; d++){
            sh[d] = (int64_t)info.shape[d];
        }
        status = arrdss_reshape(info.ndim, (info.ndim > 0) ? sh : NULL, &arr);
    }
    if (status != OTI_OK){
        arrdss_free(&arr);
        fclose(file);
        return (status == OTI_ERR_MEMORY) ? DGIO_ERR_IO : DGIO_ERR_FORMAT;
    }

    for (i = 0; i < size && status == DGIO_OK; i++){
        uint8_t head[8];
        uint16_t k16;
        ord_t trc, act;
        bases_t k;
        int sub;
        dssotinum_t num;

        status = dgis_read(file, head, sizeof(head));
        if (status != DGIO_OK){
            break;
        }
        trc = head[0];
        act = head[1];
        memcpy(&k16, head + 2, sizeof(k16));
        k   = (bases_t)k16;
        sub = head[4];

        if (head[5] != 0 || head[6] != 0 || head[7] != 0
            || (sub != DGIO_SUB_BASES && sub != DGIO_SUB_DENSE)
            || act > trc || trc > _MAXORDER_OTI
            || dgis_aos_record_bytes(k, trc, sub, &bytes) != DGIO_OK
            || bytes > info.payload - consumed){
            status = DGIO_ERR_FORMAT;
            break;
        }
        status = dgis_scalar_read(file, k, trc, act, sub, &num);
        if (status != DGIO_OK){
            break;
        }
        dssoti_free(&arrdss_data(&arr)[i]);
        arrdss_data(&arr)[i] = num;
        consumed += bytes;
    }

    if (status == DGIO_OK && consumed != info.payload){
        status = DGIO_ERR_FORMAT;
    }
    fclose(file);
    if (status != DGIO_OK){
        arrdss_free(&arr);
        return status;
    }
    *res = arr;
    return DGIO_OK;
}
