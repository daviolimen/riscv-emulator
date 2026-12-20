#ifndef STATUS_H
#define STATUS_H

typedef enum Status_t {
    SUCCESS = 0,
    INVALID_SIZE_ERR,
    ALLOCATION_ERR,
    BIG_CODE_ERR,
    INVALID_ADDR_ERR,
    NOT_IMPLEMENTED_ERR,
    INVALID_INSTRUCTION_ERR,
} Status_t;

#endif