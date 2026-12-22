/**
 * @file io.h
 * @brief Diagonal `'OTG'` v1 binary save/read API for both `DGIO_SUB_BASES` and `DGIO_SUB_DENSE`.
 */

#ifndef OTI_DIAGONAL_IO_H
#define OTI_DIAGONAL_IO_H

// Diagonal save / read binary format ('OTG' version 1, PLAN-diagonal.md Section 3.6).
//
// One file holds one diagonal scalar (dssotinum_t), one AoS array (arrdss_t) or one SoA array
// (oarrdss_t), supporting both DGIO_SUB_BASES (semi-sparse) and DGIO_SUB_DENSE (diagonal dense).
// Nothing here calls exit(): every function returns a status (DGIO_OK or a negative DGIO_ERR_*).
// Every size is validated against the actual file size before allocating, so a corrupt header
// cannot trigger a huge allocation. File paths are UTF-8 via oti_fopen() / oti_remove().

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FILE FORMAT     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Diagonal 'OTG' file format, version 1
 *
 * Header (64 bytes fixed + 8 * ndim bytes for logical shape extents):
 *
 * | offset | size | field |
 * |---|---|---|
 * | 0  | 4 | magic: 0x93 'O' 'T' 'G' |
 * | 4  | 2 | format version (uint16): 1 (DGIO_VERSION) |
 * | 6  | 1 | type tag: DGIO_TYPE_SCALAR = 1, DGIO_TYPE_AOS = 2, DGIO_TYPE_SOA = 3 |
 * | 7  | 1 | byte order: DGIO_LITTLE_ENDIAN = 1, DGIO_BIG_ENDIAN = 2 |
 * | 8  | 1 | subtype: DGIO_SUB_BASES = 1, DGIO_SUB_DENSE = 2 (0 for top-level AoS; 3 reserved) |
 * | 9  | 1 | bytes per base label: 2 for DGIO_SUB_BASES / top-level AoS, 0 for DGIO_SUB_DENSE |
 * | 10 | 1 | truncation order (AoS: largest over elements) |
 * | 11 | 1 | active order (AoS: largest over elements) |
 * | 12 | 4 | active bases k (uint32; 0 for AoS) |
 * | 16 | 8 | matricized rows S[0] (uint64; 1 for scalar / 0-D) |
 * | 24 | 8 | matricized cols prod(S[1..]) (uint64; 1 for scalar / 0-D / 1-D) |
 * | 32 | 8 | payload size in bytes (uint64; exact file size = 64 + 8 * ndim + payload) |
 * | 40 | 4 | ndim (uint32, 0 .. DGIO_MAX_NDIM; 0 for scalar) |
 * | 44 | 1 | layout flag: DGIO_LAYOUT_F = 1 (SoA, scalar), DGIO_LAYOUT_C = 2 (SoA, scalar, AoS) |
 * | 45 | 19 | reserved, zero |
 * | 64 | 8 * ndim | logical shape extents S[0 .. ndim-1] (uint64 each) |
 *
 * Payload (order-major, idx(k, p, u) = (p - 1) * k + u):
 * - Labels (omitted for DGIO_SUB_DENSE): k sorted uint16 labels (> 0, strictly increasing),
 *   zero-padded to an 8-byte boundary.
 * - Scalar: labels, real part (1 double), then k * trc doubles (order 1 first).
 * - SoA: labels, then (1 + k * trc) blocks of nrows * ncols doubles in F or C order.
 * - AoS: nrows * ncols records in C order, each with an 8-byte record header
 *   (uint8 trc, uint8 act, uint16 k, uint8 subtype, 3 zero bytes), labels, and scalar payload.
 *
 * Orders above act must be zero; a file saying otherwise is rejected with DGIO_ERR_FORMAT.
 * @{
 */

#define DGIO_HEADER_BYTES   64  ///< Size of the fixed file header.
#define DGIO_VERSION         1  ///< Format version written and read by this library.
#define DGIO_MAX_NDIM       31  ///< Largest ndim supported in an 'OTG' file.

#define DGIO_LAYOUT_F        1  ///< Layout flag: column-major payload elements (SoA, scalar).
#define DGIO_LAYOUT_C        2  ///< Layout flag: row-major payload elements (SoA, scalar, AoS).

#define DGIO_TYPE_SCALAR     1  ///< File holds a dssotinum_t.
#define DGIO_TYPE_AOS        2  ///< File holds an arrdss_t.
#define DGIO_TYPE_SOA        3  ///< File holds an oarrdss_t.

#define DGIO_SUB_AOS         0  ///< Top-level subtype byte for AoS files (elements carry subtype).
#define DGIO_SUB_BASES       1  ///< Diagonal semi-sparse (explicit sorted base labels).
#define DGIO_SUB_DENSE       2  ///< Diagonal dense (implicit bases 1..k, no labels).
#define DGIO_SUB_SPARSE      3  ///< Reserved for future diagonal sparse (rejected on read).

#define DGIO_LITTLE_ENDIAN   1  ///< Byte order flag: little-endian host.
#define DGIO_BIG_ENDIAN      2  ///< Byte order flag: big-endian host.

/** @} */


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     STATUS CODES     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

#define DGIO_OK               0  ///< Success.
#define DGIO_ERR_OPEN       (-1) ///< The file cannot be opened (missing, unreadable, not writable).
#define DGIO_ERR_IO         (-2) ///< A read or write failed.
#define DGIO_ERR_MAGIC      (-3) ///< Not a diagonal OTI file (magic mismatch or short file).
#define DGIO_ERR_VERSION    (-4) ///< Format version not supported by this library.
#define DGIO_ERR_TYPE       (-5) ///< The file holds another type than the one requested.
#define DGIO_ERR_FORMAT     (-6) ///< Inconsistent header or payload (orders, sizes, labels, subtype).
#define DGIO_ERR_TRUNCATED  (-7) ///< The file is shorter than its header says.
#define DGIO_ERR_SIZE       (-8) ///< The file is longer than its header says.
#define DGIO_ERR_ARGUMENT   (-9) ///< A NULL pointer, or an object the format cannot represent.


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     DECLARATIONS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Header fields of a diagonal 'OTG' file, as returned by dgio_peek().
 */
typedef struct {
    int         type; ///< DGIO_TYPE_SCALAR, DGIO_TYPE_AOS or DGIO_TYPE_SOA.
    int      version; ///< Format version of the file (1).
    int      subtype; ///< DGIO_SUB_BASES, DGIO_SUB_DENSE, or DGIO_SUB_AOS (top-level AoS).
    ord_t  trc_order; ///< Truncation order (AoS: largest over elements).
    ord_t  act_order; ///< Active order (AoS: largest over elements).
    uint32_t  nbases; ///< Number of active bases (0 for AoS).
    uint64_t   nrows; ///< Matricized rows (1 for scalar / 0-D).
    uint64_t   ncols; ///< Matricized cols (1 for scalar / 0-D / 1-D).
    uint64_t payload; ///< Payload size in bytes.
    int         ndim; ///< Logical ndim (0 for scalar).
    int       layout; ///< DGIO_LAYOUT_F or DGIO_LAYOUT_C.
    uint64_t head_bytes; ///< Header size: 64 + 8 * ndim.
    uint64_t shape[DGIO_MAX_NDIM]; ///< Logical shape; entries past ndim are zero.
} dgio_info_t;        ///< Header of a diagonal 'OTG' file.

/**
 * @brief Short description of a status code (static string, never NULL).
 */
const char* dgio_strerror(int status);

/**
 * @brief Reads and validates the header of a diagonal 'OTG' file without reading the payload.
 */
int dgio_peek(const char* filename, dgio_info_t* p_info);

/**
 * @brief Saves a diagonal scalar (version 1, ndim 0).
 */
int dssoti_save(const char* filename, const dssotinum_t* num);

/**
 * @brief Reads a diagonal scalar saved with dssoti_save().
 *
 * Previous contents of @p res are overwritten, not freed. On error @p res is set to dssoti_init().
 */
int dssoti_read(const char* filename, dssotinum_t* res);

/**
 * @brief Saves a diagonal AoS array using its logical shape.
 */
int arrdss_save(const char* filename, const arrdss_t* arr);

/**
 * @brief Saves a diagonal AoS array with an explicit logical shape matching (nrows, ncols).
 */
int arrdss_save_shape(const char* filename, const arrdss_t* arr, int ndim, const uint64_t* shape);

/**
 * @brief Reads a diagonal AoS array saved with arrdss_save() or arrdss_save_shape().
 */
int arrdss_read(const char* filename, arrdss_t* res);

/**
 * @brief Saves a diagonal SoA array using its logical shape (preserves F or C compact layout).
 */
int oarrdss_save(const char* filename, const oarrdss_t* arr);

/**
 * @brief Saves a diagonal SoA array with an explicit logical shape matching (nrows, ncols).
 */
int oarrdss_save_shape(const char* filename, const oarrdss_t* arr, int ndim, const uint64_t* shape);

/**
 * @brief Reads a diagonal SoA array saved with oarrdss_save() or oarrdss_save_shape().
 */
int oarrdss_read(const char* filename, oarrdss_t* res);

#endif
