#ifndef OTI_DIAGONAL_DENSE_IO_H
#define OTI_DIAGONAL_DENSE_IO_H

// Binary I/O ('OTG' v1, DGIO_SUB_DENSE, 0 label bytes) for diagonal dense scalars and arrays.

int doti_save(const char* filename, const dotinum_t* num);
int doti_read(const char* filename, dotinum_t* res);

int oarrd_save(const char* filename, const oarrd_t* src);
int oarrd_read(const char* filename, oarrd_t* res);

int arrdo_save(const char* filename, const arrdo_t* src);
int arrdo_read(const char* filename, arrdo_t* res);

#endif
