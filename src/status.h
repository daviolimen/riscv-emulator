#ifndef STATUS_H
#define STATUS_H

typedef enum Status_t {
    SUCCESS = 0,
    INVALID_SIZE_ERR,
    OUT_OF_BOUNDS_ERR,
    ALLOCATION_ERR,
    BIG_CODE_ERR,
    INVALID_ADDR_ERR
} Status_t;

#endif