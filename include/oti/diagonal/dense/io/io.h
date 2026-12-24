/**
 * @file io.h
 * @brief Binary I/O (`'OTG'` v1, subtype `DGIO_SUB_DENSE`, zero label bytes) for diagonal dense
 *        scalars and arrays.
 */

#ifndef OTI_DIAGONAL_DENSE_IO_H
#define OTI_DIAGONAL_DENSE_IO_H

/**
 * @name Diagonal dense 'OTG' save / read
 * Returns `DGIO_OK` (0) or a negative `DGIO_ERR_*` code. File paths are UTF-8.
 * @{
 */

/** @brief Saves a diagonal dense scalar to @p filename. */
int doti_save(const char* filename, const dotinum_t* num);
/** @brief Reads a diagonal dense scalar saved by doti_save(). */
int doti_read(const char* filename, dotinum_t* res);

/** @brief Saves a diagonal dense SoA array to @p filename. */
int oarrd_save(const char* filename, const oarrd_t* src);
/** @brief Reads a diagonal dense SoA array saved by oarrd_save(). */
int oarrd_read(const char* filename, oarrd_t* res);

/** @brief Saves a diagonal dense AoS array to @p filename. */
int arrdo_save(const char* filename, const arrdo_t* src);
/** @brief Reads a diagonal dense AoS array saved by arrdo_save(). */
int arrdo_read(const char* filename, arrdo_t* res);

/** @} */

#endif
