#include "pseudoscope/text.h"

#include <stdbool.h>
#include <string.h>

typedef struct {
    uint32_t first, last;
} Range;

typedef struct {
    uint32_t code;
    char letter;
} Fold;

typedef struct {
    char letter;
    uint32_t mark, whole;
} Compose;

#include "widths.inc"

int utf8_length(const char *s) {
    int bytes;
    utf8_decode(s, &bytes);
    return bytes;
}

uint32_t utf8_decode(const char *s, int *bytes) {
    const unsigned char *u = (const unsigned char *)s;
    *bytes = 1;
    if (u[0] < 0x80) return u[0];
    int n = (u[0] >> 5) == 6 ? 2 : (u[0] >> 4) == 14 ? 3 : (u[0] >> 3) == 30 ? 4 : 0;
    if (n == 0) return TEXT_BROKEN;
    uint32_t c = u[0] & (0x7F >> n);
    for (int i = 1; i < n; i++) {
        if ((u[i] & 0xC0) != 0x80) return TEXT_BROKEN; /* also the end of the text */
        c = c << 6 | (u[i] & 0x3F);
    }
    /* the longer spelling of a shorter character, halves of UTF-16, beyond Unicode */
    static const uint32_t LEAST[] = {0, 0, 0x80, 0x800, 0x10000};
    if (c < LEAST[n] || (c >= 0xD800 && c <= 0xDFFF) || c > 0x10FFFF) return TEXT_BROKEN;
    *bytes = n;
    return c;
}

static bool in(const Range *table, size_t count, uint32_t c) {
    if (c < table[0].first || c > table[count - 1].last) return false;
    size_t low = 0, high = count;
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (c > table[middle].last) low = middle + 1;
        else if (c < table[middle].first) high = middle;
        else return true;
    }
    return false;
}

int char_columns(uint32_t c) {
    if (c < 0x300) return 1; /* most of what is written, quickly */
    if (in(ZERO, sizeof ZERO / sizeof ZERO[0], c)) return 0;
    if (in(WIDE, sizeof WIDE / sizeof WIDE[0], c)) return 2;
    return 1;
}

int text_columns(const char *s) {
    int columns = 0;
    while (*s) {
        int bytes;
        columns += char_columns(utf8_decode(s, &bytes));
        s += bytes;
    }
    return columns;
}

int utf8_last(const char *s, size_t n) {
    if (n == 0) return 0;
    size_t start = n - 1;
    while (start > 0 && n - start < 4 && ((unsigned char)s[start] & 0xC0) == 0x80) start--;
    int bytes;
    utf8_decode(s + start, &bytes);
    /* a broken tail is taken away a byte at a time */
    return start + (size_t)bytes == n ? (int)(n - start) : 1;
}

bool text_type(char *field, size_t size, int key) {
    size_t n = strlen(field);
    if (key < 32 || key == 127 || key > 0xF4 || (key >= 0xC0 && key < 0xC2)) return false;
    if (key >= 0x80 && key < 0xC0) { /* the rest of a character already begun */
        size_t start = n;
        while (start > 0 && n - start < 3 && ((unsigned char)field[start - 1] & 0xC0) == 0x80) start--;
        if (start == 0) return false;
        unsigned char lead = (unsigned char)field[start - 1];
        size_t length = (lead >> 5) == 6 ? 2 : (lead >> 4) == 14 ? 3 : (lead >> 3) == 30 ? 4 : 1;
        if (length == 1 || n - (start - 1) >= length) return false; /* nothing waits for it */
    } else {
        size_t length = key < 0x80 ? 1 : (key >> 5) == 6 ? 2 : (key >> 4) == 14 ? 3 : 4;
        if (n + length + 1 > size) return false;
    }
    if (n + 2 > size) return false;
    field[n] = (char)key;
    field[n + 1] = '\0';
    return true;
}

bool text_erase(char *field) {
    size_t n = strlen(field);
    if (n == 0) return false;
    field[n - (size_t)utf8_last(field, n)] = '\0';
    return true;
}

char ascii_fold(uint32_t c) {
    if (c < 0x80) return (char)c;
    size_t low = 0, high = sizeof FOLD / sizeof FOLD[0];
    while (low < high) {
        size_t middle = (low + high) / 2;
        if (FOLD[middle].code < c) low = middle + 1;
        else if (FOLD[middle].code > c) high = middle;
        else return FOLD[middle].letter;
    }
    return 0;
}

uint32_t text_compose(uint32_t letter, uint32_t mark) {
    for (size_t i = 0; i < sizeof COMPOSE / sizeof COMPOSE[0]; i++)
        if ((uint32_t)(unsigned char)COMPOSE[i].letter == letter && COMPOSE[i].mark == mark) return COMPOSE[i].whole;
    return 0;
}

int utf8_encode(uint32_t c, char *out) {
    if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) c = TEXT_BROKEN;
    if (c < 0x80) {
        out[0] = (char)c;
        return 1;
    }
    if (c < 0x800) {
        out[0] = (char)(0xC0 | c >> 6);
        out[1] = (char)(0x80 | (c & 0x3F));
        return 2;
    }
    if (c < 0x10000) {
        out[0] = (char)(0xE0 | c >> 12);
        out[1] = (char)(0x80 | (c >> 6 & 0x3F));
        out[2] = (char)(0x80 | (c & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | c >> 18);
    out[1] = (char)(0x80 | (c >> 12 & 0x3F));
    out[2] = (char)(0x80 | (c >> 6 & 0x3F));
    out[3] = (char)(0x80 | (c & 0x3F));
    return 4;
}

static uint32_t order_of(uint32_t c) {
    char letter = ascii_fold(c);
    if (letter >= 'A' && letter <= 'Z') letter = (char)(letter - 'A' + 'a');
    return letter >= 'a' && letter <= 'z' ? (uint32_t)letter : c;
}

static bool digit(char c) { return c >= '0' && c <= '9'; }

int natural_compare(const char *a, const char *b) {
    const char *x = a, *y = b;
    while (*x && *y) {
        if (digit(*x) && digit(*y)) { /* numbers by their value, however long */
            while (*x == '0' && digit(x[1])) x++;
            while (*y == '0' && digit(y[1])) y++;
            size_t m = 0, n = 0;
            while (digit(x[m])) m++;
            while (digit(y[n])) n++;
            if (m != n) return m < n ? -1 : 1;
            int c = strncmp(x, y, m);
            if (c) return c < 0 ? -1 : 1;
            x += m;
            y += n;
            continue;
        }
        int m, n;
        uint32_t p = order_of(utf8_decode(x, &m)), q = order_of(utf8_decode(y, &n));
        if (p != q) return p < q ? -1 : 1;
        x += m;
        y += n;
    }
    if (*x || *y) return *x ? 1 : -1;
    int c = strcmp(a, b);
    return c < 0 ? -1 : c > 0;
}
