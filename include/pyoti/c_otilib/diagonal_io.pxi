# Diagonal C declarations: save / read ('OTG' v1).
# GENERATED from include/oti/diagonal/semisparse/**/*.h (PLAN-diagonal.md) by
# tools/gen_diagonal_pxi.py; re-run it when a diagonal header changes.
# Do not edit by hand.
cdef extern from "oti/diagonal/semisparse.h" nogil:

    # io/io.h
    cdef enum:
        DGIO_HEADER_BYTES
        DGIO_VERSION
        DGIO_MAX_NDIM
        DGIO_LAYOUT_F
        DGIO_LAYOUT_C
        DGIO_TYPE_SCALAR
        DGIO_TYPE_AOS
        DGIO_TYPE_SOA
        DGIO_SUB_AOS
        DGIO_SUB_BASES
        DGIO_SUB_DENSE
        DGIO_SUB_SPARSE
        DGIO_LITTLE_ENDIAN
        DGIO_BIG_ENDIAN
        DGIO_OK
        DGIO_ERR_OPEN
        DGIO_ERR_IO
        DGIO_ERR_MAGIC
        DGIO_ERR_VERSION
        DGIO_ERR_TYPE
        DGIO_ERR_FORMAT
        DGIO_ERR_TRUNCATED
        DGIO_ERR_SIZE
        DGIO_ERR_ARGUMENT

    ctypedef struct dgio_info_t:
        int type
        int version
        int subtype
        ord_t trc_order
        ord_t act_order
        uint32_t nbases
        uint64_t nrows
        uint64_t ncols
        uint64_t payload
        int ndim
        int layout
        uint64_t head_bytes
        uint64_t shape[DGIO_MAX_NDIM]

    const char* dgio_strerror(int status)
    int dgio_peek(const char* filename, dgio_info_t* p_info)
    int dssoti_save(const char* filename, const dssotinum_t* num)
    int dssoti_read(const char* filename, dssotinum_t* res)
    int arrdss_save(const char* filename, const arrdss_t* arr)
    int arrdss_save_shape(const char* filename, const arrdss_t* arr, int ndim, const uint64_t* shape)
    int arrdss_read(const char* filename, arrdss_t* res)
    int oarrdss_save(const char* filename, const oarrdss_t* arr)
    int oarrdss_save_shape(const char* filename, const oarrdss_t* arr, int ndim, const uint64_t* shape)
    int oarrdss_read(const char* filename, oarrdss_t* res)
