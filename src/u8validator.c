#include "u8validator.h"

#include <immintrin.h>
#include <stdint.h>

static const uint8_t length_lut[16] = {
// 0 1 2 3 4 5 6 7 8 9 A B C D E F
   1,1,1,1,1,1,1,1,0,0,0,0,2,2,3,4
};

void u8validator_init(U8Validator *v) {
    v->remaining = 0;
    v->first_byte = 0;
    v->ascii = true;
    v->error = false;
}

void u8validator_update_scalar(U8Validator *v, const char *chunk, size_t size) {
    uint8_t remaining = v->remaining;

    uint8_t ascii_mask = 0;
    uint8_t error = v->error;
    uint8_t first_byte = v->first_byte;
    size_t i = 0;

    for (; i<size; i++) {
        uint8_t byte = chunk[i];

        uint8_t top_nibble = byte >> 4;
        uint8_t len = length_lut[top_nibble];
        ascii_mask |= len;

        uint8_t is_cont = (len == 0);
 
        // check if start/continuation bytes are correct
        error |= (is_cont && remaining == 0) || (!is_cont && remaining > 0);

        // check for invalid bytes C0, C1, which should never appear
        error |= (byte == 0xC0 || byte == 0xC1);

        // check overlong character encodings
        error |= (first_byte == 0xE0 && byte < 0xA0);
        error |= (first_byte == 0xF0 && byte < 0x90);

        // check for surrogates
        error |= (first_byte == 0xED && byte >= 0xA0);

        // check for out-of-range-codepoints
        error |= (first_byte > 0xF4);
        error |= (first_byte == 0xF4 && byte > 0x8F);
        error |= (!is_cont && byte > 0xF4);

        if (__builtin_expect(error, 0)) break;

        first_byte = is_cont ? first_byte : byte;
        remaining = is_cont ? (remaining - 1) : (len - 1);
    }
    if (error || (i != size)) {
        // the error can be analyzed further
        v->error = true;
    }
    // ascii_mask == 1 => len == 1 for all bytes
    v->ascii = (ascii_mask == 1) && v->ascii;
    v->remaining = remaining;
    v->first_byte = first_byte;
}

#if defined(__AVX2__)

// Correct 32-byte right shift with lane-crossing
static inline __m256i _mm256_shift_right_bytes_1(__m256i curr, __m256i prev) {
    __m128i curr_lo = _mm256_castsi256_si128(curr);
    __m128i curr_hi = _mm256_extracti128_si256(curr, 1);
    __m128i prev_hi = _mm256_extracti128_si256(prev, 1);

    __m128i lo = _mm_alignr_epi8(curr_lo, prev_hi, 15);
    __m128i hi = _mm_alignr_epi8(curr_hi, curr_lo, 15);

    return _mm256_inserti128_si256(_mm256_castsi128_si256(lo), hi, 1);
}


void u8validator_update_avx2_(U8Validator *v, const char *chunk, size_t size) {
    const char *s = chunk;
    const char *final = s + size;

    bool ascii = v->ascii;

    uint32_t carry_mask = (1 << v->remaining) - 1;

    uint32_t is_cont_mask=0, is_2b_mask=0, is_3b_mask=0, is_4b_mask=0;

    // masks for masking the top bits of each byte
    const __m256i top1_mask = _mm256_set1_epi8(0x80);
    const __m256i top2_mask = _mm256_set1_epi8(0xC0);
    const __m256i top3_mask = _mm256_set1_epi8(0xE0);
    const __m256i top4_mask = _mm256_set1_epi8(0xF0);
    const __m256i top5_mask = _mm256_set1_epi8(0xF8);

    // constants to compare for semantical validation
    const __m256i xc0 = _mm256_set1_epi8(0xC0);
    const __m256i xc1 = _mm256_set1_epi8(0xC1);
    const __m256i xe0 = _mm256_set1_epi8(0xE0);
    const __m256i xa0 = _mm256_set1_epi8(0xA0);
    const __m256i xf0 = _mm256_set1_epi8(0xF0);
    const __m256i x90 = _mm256_set1_epi8(0x90);
    const __m256i xed = _mm256_set1_epi8(0xED);
    const __m256i xf4 = _mm256_set1_epi8(0xF4);
    const __m256i x8f = _mm256_set1_epi8(0x8F);
    const __m256i xff = _mm256_set1_epi8(0xFF);

    __m256i prev_chunk = _mm256_setzero_si256();
    if (carry_mask & 0x01) {
        prev_chunk = _mm256_insert_epi8(prev_chunk, v->first_byte, 31);
    }

    for ( ; s + 32 <= final; s += 32) {
        __m256i bytes = _mm256_loadu_si256((const __m256i *)s);

        // 1.  ASCII Fast Path

        // mask the top bit
        __m256i is_ascii = _mm256_and_si256(bytes, top1_mask);

        // if every top bit i 0  the whole vector consists of ASCII characters
        if (carry_mask == 0 && _mm256_movemask_epi8(is_ascii) == 0) {
            prev_chunk = bytes;
            continue;
        }

        ascii = false;

        // 2.  Structural Validation

        // find all start and continuation bytes

        __m256i top2  = _mm256_and_si256(bytes, top2_mask);
        __m256i top3 = _mm256_and_si256(bytes, top3_mask);
        __m256i top4 = _mm256_and_si256(bytes, top4_mask);
        __m256i top5 = _mm256_and_si256(bytes, top5_mask);

        __m256i is_cont = _mm256_cmpeq_epi8(top2, top1_mask);
        __m256i is_2b   = _mm256_cmpeq_epi8(top3, top2_mask);
        __m256i is_3b   = _mm256_cmpeq_epi8(top4, top3_mask);
        __m256i is_4b   = _mm256_cmpeq_epi8(top5, top4_mask);

        is_cont_mask = _mm256_movemask_epi8(is_cont);
        is_2b_mask   = _mm256_movemask_epi8(is_2b);
        is_3b_mask   = _mm256_movemask_epi8(is_3b);
        is_4b_mask   = _mm256_movemask_epi8(is_4b);

        // build an expectation mask for continuation bytes

        uint32_t expect_2b = is_2b_mask << 1;
        uint32_t expect_3b = is_3b_mask << 1 | is_3b_mask << 2;
        uint32_t expect_4b = is_4b_mask << 1 | is_4b_mask << 2 | is_4b_mask << 3;

        uint32_t expect = expect_2b | expect_3b | expect_4b | carry_mask;
        
        // check if the expected continuation bytes matches the actual continuation bytes

        if (((is_cont_mask & expect) != expect || (is_cont_mask & ~expect) != 0)) {
            v->error = true;
            v->ascii = ascii;
            return;
        }

        // 3.  Semantical Validation

        // Create a vector that contains the prev bytes of bytes
        //    prev_bytes[i] == bytes[i-1]
        __m256i prev_bytes = _mm256_shift_right_bytes_1(bytes, prev_chunk);

        #define CMPGE(a, b) (_mm256_cmpeq_epi8(_mm256_max_epu8(a, b), a))
        #define CMPLE(a, b) (_mm256_cmpeq_epi8(_mm256_min_epu8(a, b), a))

        // compare the values of the bytes to constants to check if they are within
        // the UTF-8 allowed ranges

        __m256i err_c0 = _mm256_cmpeq_epi8(bytes, xc0);
        __m256i err_c1 = _mm256_cmpeq_epi8(bytes, xc1);
        
        __m256i err_oor_start = _mm256_and_si256(
            _mm256_andnot_si256(is_cont, xff),
            _mm256_andnot_si256(CMPLE(bytes, xf4), xff)
        );

        __m256i err_e0 = _mm256_andnot_si256(CMPGE(bytes, xa0), _mm256_cmpeq_epi8(prev_bytes, xe0));
        __m256i err_f0 = _mm256_andnot_si256(CMPGE(bytes, x90), _mm256_cmpeq_epi8(prev_bytes, xf0));
        __m256i err_surr = _mm256_and_si256(_mm256_cmpeq_epi8(prev_bytes, xed), CMPGE(bytes, xa0));
        __m256i err_oor_2 = _mm256_andnot_si256(CMPLE(bytes, x8f), _mm256_cmpeq_epi8(prev_bytes, xf4));

        #undef CMPLE
        #undef CMPGE

        // build an error mask

        __m256i semantic_error = _mm256_or_si256(err_c0, err_c1);
        semantic_error = _mm256_or_si256(semantic_error, err_oor_start);
        semantic_error = _mm256_or_si256(semantic_error, err_e0);
        semantic_error = _mm256_or_si256(semantic_error, err_f0);
        semantic_error = _mm256_or_si256(semantic_error, err_surr);
        semantic_error = _mm256_or_si256(semantic_error, err_oor_2);

        if (_mm256_movemask_epi8(semantic_error) != 0) {
            v->error = true;
            v->ascii = ascii;
            return;
        }

        // create a carry mask (where to expect continuation bytes in the next
        // iteration)
        carry_mask =
            is_2b_mask >> 31
            | is_3b_mask >> 31
            | is_3b_mask >> 30
            | is_4b_mask >> 31
            | is_4b_mask >> 30
            | is_4b_mask >> 29;
        
        // remember bytes to construct the prev_bytes vector in the next
        // iteration
        prev_chunk = bytes;
    }

    v->ascii = ascii;
    v->remaining = __builtin_popcount(carry_mask);
    if (v->remaining) {
        uint32_t all_starts = is_2b_mask | is_3b_mask | is_4b_mask;
        uint8_t first_byte_idx = 31 - __builtin_clz(all_starts);
        uint8_t tmp[32];
        _mm256_storeu_si256((__m256i*)tmp, prev_chunk);
        v->first_byte = tmp[first_byte_idx];
    }
    else {
        v->first_byte = 0;
    }

    if (s < final) {
        u8validator_update_scalar(v, s, final - s);
    }
}

#endif

void u8validator_update(U8Validator *v, const char *chunk, size_t size ) {
#if defined(__AVX2__)
    u8validator_update_avx2_(v, chunk, size);
#else
    u8validator_update_scalar(v, chunk, size);
#endif
}

U8ValidatorResult u8validator_finalize(U8Validator *v) {
    if (v->error) {
        return INVALID;
    }
    if (v->remaining > 0) {
        return PENDING;
    }
    return VALID;
}
