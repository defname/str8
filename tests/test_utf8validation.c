#include "tst.h"
#include "src/str8_utf8.h"

#include <string.h>
#include <stdbool.h>

void check_result(const char *s, bool expected_result) {
    bool result = validate(s, strlen(s), NULL);

    tstcheck(result == expected_result, "Got %d", result);
}

tstsuite("Test u8validator") {

    tstcase("Simple") {
        const char *s = "Just a simple plain ASCII string.";
        bool ascii = false;
        bool r = validate(s, strlen(s), &ascii);

        tstcheck(r);
        tstcheck(ascii == true, "Expected %d == 1", ascii);
    }

    tstcase("Non-ASCII") {
        const char *s = "Just a simpl€ string that's not plain ASCII äö";
        bool ascii = false;
        bool r = validate(s, strlen(s), &ascii);

        tstcheck(r);
        tstcheck(ascii == false);
    }

    tstcase("Edgecase: Carrybytes") {
        // The 3 byte € symbol starts at byte 31, so it crosses the 32 byte
        // boundary.
        const char *s = "0123456789ABCDEFGHIJ0123456789A€foooobar";
        bool ascii = false;
        bool r = validate(s, strlen(s), &ascii);
        
        tstcheck(r);
        tstcheck(ascii == false);
    }


    tstcase("Invalid strings") {
        // € == \xE2\x82\xAC
        check_result("foo\x80 bar", false);  // misplaced continuation byte
        check_result("foo\xE2\x82 test", false);  // missing continuation byte
        check_result("foo \xE2€", false);  // new start byte where a continuation byte is expected
        check_result("foo\xFE bar", false); // not UTF-8 at all
    }

    tstcase("Longer invalid strings (to invoke SIMD functions)") {
        check_result("foo\x80 bar AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", false);  // misplaced continuation byte
        check_result("foo\xE2\x82 test AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", false);  // missing continuation byte
        check_result("foo \xE2€ AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", false);  // new start byte where a continuation byte is expected
        check_result("foo\xFE bar AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", false); // not UTF-8 at all
    }

    // A structure to organize the test cases for invalid UTF-8 strings
    typedef struct {
        const char* str;
        size_t len;
        const char* description;
    } InvalidUTF8TestCase;

    // Array with all invalid test cases
    InvalidUTF8TestCase invalid_tests[] = {
        // --- Category: Overlong Encodings (Overlong Encodings) ---
        { "\xC0\x80", 2, "Overlong NULL character" },
        { "\xC1\xBF", 2, "Overlong character (U+007F)" },
        { "\xE0\x80\x80", 3, "Overlong NULL character (3-byte)" },
        { "\xE0\x9F\xBF", 3, "Overlong character (U+07FF)" },
        { "\xF0\x80\x80\x80", 4, "Overlong NULL character (4-byte)" },
        { "\xF0\x8F\xBF\xBF", 4, "Overlong character (U+FFFF)" },

        // --- Category: Invalid Codepoints (Surrogates & Out of Range) ---
        { "\xED\xA0\x80", 3, "Surrogate (U+D800, high surrogate start)" },
        { "\xED\xAF\xBF", 3, "Surrogate (U+DBFF, high surrogate end)" },
        { "\xED\xB0\x80", 3, "Surrogate (U+DC00, low surrogate start)" },
        { "\xED\xBF\xBF", 3, "Surrogate (U+DFFF, low surrogate end)" },
        { "\xF4\x90\x80\x80", 4, "Out of range (> U+10FFFF)" },
        { "\xF8\x80\x80\x80\x80", 5, "Obsolete 5-byte sequence" },
        { "\xFC\x80\x80\x80\x80\x80", 6, "Obsolete 6-byte sequence" },

        // --- Category: Structural Errors (for completeness, some might be caught by semantic checks now) ---
        { "\x80", 1, "Lone continuation byte 0x80" },
        { "\xBF", 1, "Lone continuation byte 0xBF" },
        { "\xC2", 1, "Incomplete 2-byte sequence" },
        { "\xE0\xA0", 2, "Incomplete 3-byte sequence" },
        { "\xF0\x90\x80", 3, "Incomplete 4-byte sequence" },
        { "\x41\x80", 2, "ASCII followed by lone continuation byte" },
        { "\xE2\x82\xAC\x80", 4, "Valid char followed by lone continuation byte" },
        { "\xC2\xC2", 2, "Start byte after start byte" },
        { "\xFE", 1, "Invalid byte 0xFE" },
        { "\xFF", 1, "Invalid byte 0xFF" },
    };

    tstcase("Invalid UTF-8 semantic checks") {
        size_t num_tests = sizeof(invalid_tests) / sizeof(invalid_tests[0]);

        for (size_t i = 0; i < num_tests; i++) {
            bool r = validate(invalid_tests[i].str, invalid_tests[i].len, NULL);

            tstcheck(!r, "Test case [%zu]: %s", i, invalid_tests[i].description);
        }
    }

    tstcase("Invalid UTF-8 semantic checks at the beginning of longer strings (invoke SIMD function)") {
        size_t num_tests = sizeof(invalid_tests) / sizeof(invalid_tests[0]);

        for (size_t i = 0; i < num_tests; i++) {
            char s[501] = { 0 };
            memset(s, 'A', 499);
            memcpy(s + 5, invalid_tests[i].str, invalid_tests[i].len);
            bool r = validate(invalid_tests[i].str, invalid_tests[i].len, NULL);

            tstcheck(!r, "Test case [%zu]: %s", i, invalid_tests[i].description);
        }

    }


    tstcase("Invalid UTF-8 semantic checks in the middle of longer strings (invoke SIMD function)") {
        size_t num_tests = sizeof(invalid_tests) / sizeof(invalid_tests[0]);

        for (size_t i = 0; i < num_tests; i++) {
            char s[501] = { 0 };
            memset(s, 'A', 499);
            memcpy(s + 200, invalid_tests[i].str, invalid_tests[i].len);
            bool r = validate(invalid_tests[i].str, invalid_tests[i].len, NULL);

            tstcheck(!r, "Test case [%zu]: %s", i, invalid_tests[i].description);
        }

    }

    tstcase("Invalid UTF-8 semantic checks across multiple updates") {
        size_t num_tests = sizeof(invalid_tests) / sizeof(invalid_tests[0]);

        for (size_t i = 0; i < num_tests; i++) {
            char s[501] = { 0 };
            memset(s, 'A', 499);
            memcpy(s + 200, invalid_tests[i].str, invalid_tests[i].len);
            bool r = validate(invalid_tests[i].str, invalid_tests[i].len, NULL);

            tstcheck(!r, "Test case [%zu]: %s", i, invalid_tests[i].description);
        }

    }

    tstcase("Little benchmark") {
        tstassert(__AVX2__);
        size_t len = 1024LU * 1024 * 1024 * 2;  // 2 GB
        char *s = malloc(len + 1);
        tstassert(s);
        s[len] = '\0';
        memset(s, 'A', len);
        for (size_t i=0; i<len/100; i++) {
            memcpy(s+i*100, "€", 3);
        }
        bool r = false;
        tstclock("Update") {
            r = validate(s, len, NULL);
        }

        tstcheck(r);
        tstnote("Speed: %.2f GB/s (Tested on 2GB data)",(float)len * 1000.0 * 1000.0 / 1024.0 / 1024.0 / 1024.0 / ((float)tstelapsed()));
        free(s);
    }
}
