/**
 * @file u8validator.h
 * @brief Provides validator functions for UTF-8 encoded strings.
 */

#ifndef U8VALIDATOR_H
#define U8VALIDATOR_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Encodes the result of a validation.
 */
typedef enum {
    VALID,      //< The tested string is valid UTF-8
    INVALID,    //< The tested string is not valid
    PENDING     //< Continuation bytes are still missing
} U8ValidatorResult;

/**
 * @brief Struct to hold the current state of the validating process.
 */
typedef struct {
    int remaining;      //< Number of remaining continuation bytes
    uint8_t first_byte; //< the last first byte of an UTF-8 sequence
    bool error;         //< true if an error occured
    bool ascii;         //< true if the validated string is plain ASCII
} U8Validator;

/**
 * @brief Initialize the validator.
 * @param v Pointer to the validator.
 */
void u8validator_init(U8Validator *v);

/**
 * @brief Validate a chunk of a string.
 * @param v Pointer to the validator.
 * @param chunk Pointer to a string.
 * @param size Size of the chunk (in bytes).
 */
void u8validator_update(U8Validator *v, const char *chunk, size_t size);

/**
 * @brief Return the result of the validation.
 * @param v Pointer to the validator.
 * @returns Result of the validation.
 */
U8ValidatorResult u8validator_finalize(U8Validator *v);

#endif
