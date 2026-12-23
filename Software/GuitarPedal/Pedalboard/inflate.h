#pragma once
#include <stdint.h>

namespace bkshepherd {

/** Unpack raw deflate data (RFC 1951; what Python's zlib writes with wbits=-15). True only if it was
    sound and filled `out` exactly. */
bool Inflate(const uint8_t *in, uint32_t inBytes, uint8_t *out, uint32_t outBytes);

} // namespace bkshepherd
