#ifndef PSEUDOSCOPE_TEXT_H
#define PSEUDOSCOPE_TEXT_H

/* Text as a terminal shows it: the characters of UTF-8, the columns each one
 * takes, and the order in which people expect to find names. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TEXT_BROKEN 0xFFFDu /* what a byte that begins no character stands for */

/* The character that begins at s, and in *bytes how many bytes it takes (at
 * least 1, even at the end of the text). A sequence that is not UTF-8 is one
 * byte, TEXT_BROKEN. */
uint32_t utf8_decode(const char *s, int *bytes);

/* How many bytes the character beginning at s takes: 1 to 4. */
int utf8_length(const char *s);

/* Columns of a terminal: 0 for the marks that go on the character before and
 * for invisible ones, 2 for Chinese, Japanese, Korean and most emoji, else 1. */
int char_columns(uint32_t c);

/* The columns of a whole text. */
int text_columns(const char *s);

/* The bytes of the last character of s[0..n), so that it can be taken away
 * whole; 0 when n is 0. */
int utf8_last(const char *s, size_t n);

/* A key typed into a field of size bytes: a printable character, or a byte of
 * one in UTF-8, which is taken only when the whole character has room. Gives
 * whether it was taken. */
bool text_type(char *field, size_t size, int key);

/* Takes away the last character of a field, whole; false when it was empty. */
bool text_erase(char *field);

/* The letter of ASCII that a character of Latin is written with when there are
 * no others: 'e' for è, 'n' for ñ, '-' for a dash; 0 when there is none. */
char ascii_fold(uint32_t c);

/* A letter of ASCII with one mark on it as one character, as fonts without
 * marks have it: 'e' and U+0301 are U+00E9 (é); 0 when there is none. */
uint32_t text_compose(uint32_t letter, uint32_t mark);

/* c in UTF-8, in out (room for 4 bytes): gives how many bytes. What is not a
 * character is written as TEXT_BROKEN. */
int utf8_encode(uint32_t c, char *out);

/* Names in the order of people, not of codes: "f2" before "f10", "Zeta" after
 * "alpha", "è" with "e". Equal names in that sense are ordered by their bytes,
 * so that the order is always the same. */
int natural_compare(const char *a, const char *b);

#endif
