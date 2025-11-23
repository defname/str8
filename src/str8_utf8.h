/**
 * @file str8_simd.h
 * @brief Public interface for SIMD-accelerated string analysis functions.
 */

#ifndef STR8_UTF8_H
#define STR8_UTF8_H

#include <stddef.h>
#include <stdbool.h>

/**
 * @brief Validate UTF-8 string.
 *
 * Check for correct structure and semantic.
 *
 * @param str Pointer to the string to check.
 * @param size Size in bytes of str (strlen(str)).
 * @param is_ascii Will set to true if str consists only of ASCII characters.
 *
 * @returns true if there str is valid, false otherwise.
 */
bool validate(const char *str, size_t size, bool *is_ascii);

/**
 * @brief Count the number of characters in str.
 *
 * @param str pointer to the str.
 * @param size Length of str in bytes.
 * 
 * @returns Number of characters in str.
 */
size_t count_chars(const char *str, size_t size);

/**
 * @brief Return a pointer to the idx' character.
 * 
 * The function assumes that str is valid UTF-8 and idx is in bound.
 * All non continuation bytes are counted until idx is reached.
 * 
 * @param str The string buffer to count.
 * @param size The size of the string buffer in bytes.
 * @param target_idx The character index to look for.
 * @return A pointer to the position in str, or NULL if not found.
 */
const char *lookup_idx(const char *str, size_t size, size_t target_idx);

#endif // STR8_SIMD_H
