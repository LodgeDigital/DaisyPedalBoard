#include "inflate.h"

namespace bkshepherd {
namespace {

constexpr int kMaxBits = 15;

struct Reader {
    const uint8_t *in;
    uint32_t bytes, at = 0;
    uint32_t held = 0;
    int bits = 0;
    bool bad = false;

    uint32_t Take(int n) { // n bits, lowest first
        while (bits < n) {
            if (at >= bytes) {
                bad = true;
                return 0;
            }
            held |= (uint32_t)in[at++] << bits;
            bits += 8;
        }
        const uint32_t v = held & ((1u << n) - 1);
        held >>= n;
        bits -= n;
        return v;
    }
};

// A set of codes, given only by how long each symbol's code is.
struct Codes {
    uint16_t count[kMaxBits + 1]; // codes of each length
    uint16_t symbol[288];         // symbols in code order

    void Build(const uint8_t *length, int symbols) {
        for (uint16_t &c : count) {
            c = 0;
        }
        for (int s = 0; s < symbols; s++) {
            count[length[s]]++;
        }
        count[0] = 0;
        uint16_t next[kMaxBits + 2];
        next[1] = 0;
        for (int b = 1; b <= kMaxBits; b++) {
            next[b + 1] = next[b] + count[b];
        }
        for (int s = 0; s < symbols; s++) {
            if (length[s] != 0) {
                symbol[next[length[s]]++] = (uint16_t)s;
            }
        }
    }

    int Read(Reader &r) const {
        int code = 0, first = 0, index = 0;
        for (int b = 1; b <= kMaxBits; b++) {
            code |= (int)r.Take(1);
            if (r.bad) {
                return -1;
            }
            if (code - first < count[b]) {
                return symbol[index + code - first];
            }
            index += count[b];
            first = (first + count[b]) << 1;
            code <<= 1;
        }
        r.bad = true;
        return -1;
    }
};

// Not on the stack: about 1.3 KB together.
Codes s_letters, s_distances;

bool ReadCodes(Reader &r) {
    static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    const int letters = (int)r.Take(5) + 257, distances = (int)r.Take(5) + 1, lengths = (int)r.Take(4) + 4;
    if (r.bad || letters > 286 || distances > 30) {
        return false;
    }
    uint8_t length[320] = {};
    for (int i = 0; i < lengths; i++) {
        length[kOrder[i]] = (uint8_t)r.Take(3);
    }
    s_letters.Build(length, 19);
    int n = 0;
    while (n < letters + distances) {
        const int s = s_letters.Read(r);
        if (s < 0) {
            return false;
        }
        if (s < 16) {
            length[n++] = (uint8_t)s;
            continue;
        }
        if (s == 16 && n == 0) {
            return false;
        }
        const uint8_t value = s == 16 ? length[n - 1] : 0;
        int times = s == 16 ? 3 + (int)r.Take(2) : (s == 17 ? 3 + (int)r.Take(3) : 11 + (int)r.Take(7));
        if (n + times > letters + distances) {
            return false;
        }
        while (times-- > 0) {
            length[n++] = value;
        }
    }
    s_distances.Build(length + letters, distances);
    s_letters.Build(length, letters);
    return !r.bad;
}

void FixedCodes() {
    uint8_t length[288];
    for (int s = 0; s < 288; s++) {
        length[s] = s < 144 ? 8 : (s < 256 ? 9 : (s < 280 ? 7 : 8));
    }
    s_letters.Build(length, 288);
    for (int s = 0; s < 30; s++) {
        length[s] = 5;
    }
    s_distances.Build(length, 30);
}

} // namespace

bool Inflate(const uint8_t *in, uint32_t inBytes, uint8_t *out, uint32_t outBytes) {
    static const uint16_t kLengthBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                             31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t kLengthBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t kDistanceBase[30] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
                                               193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    Reader r = {in, inBytes};
    uint32_t n = 0;
    bool last = false;
    while (!last) {
        last = r.Take(1) != 0;
        const uint32_t kind = r.Take(2);
        if (kind == 0) { // stored as it is
            r.held = 0;
            r.bits = 0;
            const uint32_t size = r.Take(16), check = r.Take(16);
            if (r.bad || (size ^ check) != 0xFFFF || size > inBytes - r.at || size > outBytes - n) {
                return false;
            }
            for (uint32_t i = 0; i < size; i++) {
                out[n++] = in[r.at++];
            }
            continue;
        }
        if (kind == 1) {
            FixedCodes();
        } else if (kind != 2 || !ReadCodes(r)) {
            return false;
        }
        while (true) {
            int s = s_letters.Read(r);
            if (s < 0) {
                return false;
            }
            if (s == 256) {
                break;
            }
            if (s < 256) {
                if (n >= outBytes) {
                    return false;
                }
                out[n++] = (uint8_t)s;
                continue;
            }
            s -= 257;
            if (s >= 29) {
                return false;
            }
            const uint32_t length = kLengthBase[s] + r.Take(kLengthBits[s]);
            const int d = s_distances.Read(r);
            if (d < 0 || d >= 30) {
                return false;
            }
            const uint32_t back = kDistanceBase[d] + r.Take(d < 4 ? 0 : d / 2 - 1);
            if (r.bad || back > n || length > outBytes - n) {
                return false;
            }
            for (uint32_t i = 0; i < length; i++, n++) {
                out[n] = out[n - back];
            }
        }
    }
    return n == outBytes;
}

} // namespace bkshepherd
