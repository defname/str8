#ifndef Z_VALIDATE_H
#define Z_VALIDATE_H

#include <stddef.h>
#include <stdint.h>

int z_validate_utf8(const char *data, size_t len, uint8_t *is_ascii);

#endif