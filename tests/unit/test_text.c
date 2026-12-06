#include "unit.h"

#include "pseudoscope/text.h"

#include <stdlib.h>

static void decodes(const char *s, uint32_t code, int bytes) {
    int n;
    unit_checks++;
    uint32_t c = utf8_decode(s, &n);
    if (c != code || n != bytes) {
        unit_failures++;
        fprintf(stderr, "test_text.c: \"%s\": expected U+%04X in %d bytes, got U+%04X in %d\n", s, code, bytes, c, n);
    }
}

static void test_decode(void) {
    decodes("a", 'a', 1);
    decodes("", 0, 1);
    decodes("é", 0xE9, 2);
    decodes("日", 0x65E5, 3);
    decodes("🎉", 0x1F389, 4);
    decodes("\x7f", 0x7F, 1);
    /* what is not UTF-8 is one byte at a time */
    decodes("\xff", TEXT_BROKEN, 1);
    decodes("\x80", TEXT_BROKEN, 1);         /* a byte that only continues */
    decodes("\xc3", TEXT_BROKEN, 1);         /* the text ends in the middle */
    decodes("\xe6\x97", TEXT_BROKEN, 1);
    decodes("\xc3(", TEXT_BROKEN, 1);        /* what follows is not its continuation */
    decodes("\xc0\x80", TEXT_BROKEN, 1);     /* a longer spelling of NUL */
    decodes("\xe0\x80\xaf", TEXT_BROKEN, 1); /* of '/' */
    decodes("\xed\xa0\x80", TEXT_BROKEN, 1); /* half of UTF-16 */
    decodes("\xf4\x90\x80\x80", TEXT_BROKEN, 1); /* beyond Unicode */
    decodes("\xf8\x88\x80\x80\x80", TEXT_BROKEN, 1);
    decodes("\xf4\x8f\xbf\xbf", 0x10FFFF, 4); /* the last there is */
    CHECK(utf8_length("日本") == 3);
    CHECK(utf8_length("\xff") == 1);
}

static void test_columns(void) {
    CHECK(char_columns('a') == 1);
    CHECK(char_columns(0xE9) == 1);   /* é */
    CHECK(char_columns(0xAD) == 1);   /* the soft hyphen is seen */
    CHECK(char_columns(0x300) == 0);  /* a grave accent on the letter before */
    CHECK(char_columns(0x36F) == 0);
    CHECK(char_columns(0x370) == 1);
    CHECK(char_columns(0x200B) == 0); /* the space that is not seen */
    CHECK(char_columns(0x200D) == 0); /* the joiner of emoji */
    CHECK(char_columns(0xFE0F) == 0); /* "as an emoji" */
    CHECK(char_columns(0xFEFF) == 0); /* the mark at the start of some files */
    CHECK(char_columns(0x1160) == 0); /* the parts of a Korean syllable */
    CHECK(char_columns(0x1100) == 2);
    CHECK(char_columns(0xAC00) == 2);
    CHECK(char_columns(0x4E00) == 2);
    CHECK(char_columns(0x9FFF) == 2);
    CHECK(char_columns(0x3000) == 2); /* the ideographic space */
    CHECK(char_columns(0xFF01) == 2); /* fullwidth ! */
    CHECK(char_columns(0xFF61) == 1); /* halfwidth katakana */
    CHECK(char_columns(0x1F389) == 2);
    CHECK(char_columns(0x1F600) == 2);
    CHECK(char_columns(0x20000) == 2);
    CHECK(char_columns(0xE0001) == 0);
    CHECK(char_columns(0x10FFFF) == 1);
    CHECK(char_columns(TEXT_BROKEN) == 1);
    /* the signs of the interface take one column each */
    static const char *const OURS[] = {"─", "│", "╭", "▶", "▸", "◆", "●", "✓", "✗", "⚠", "…", "←", "↻", "▐", "▌", "█", "ƒ", "∅", "≡", "◷"};
    for (size_t i = 0; i < sizeof OURS / sizeof OURS[0]; i++) CHECK(text_columns(OURS[i]) == 1);
    CHECK(char_columns(0x26A1) == 2); /* but this emoji is wide */

    CHECK(text_columns("") == 0);
    CHECK(text_columns("abc") == 3);
    CHECK(text_columns("日本") == 4);
    CHECK(text_columns("e\xcc\x81") == 1);
    CHECK(text_columns("🎉x") == 3);
    CHECK(text_columns("\xff\xfe") == 2);
}

static void test_last(void) {
    CHECK(utf8_last("", 0) == 0);
    CHECK(utf8_last("abc", 3) == 1);
    CHECK(utf8_last("aé", 3) == 2);
    CHECK(utf8_last("a日", 4) == 3);
    CHECK(utf8_last("a🎉", 5) == 4);
    CHECK(utf8_last("é", 2) == 2);
    CHECK(utf8_last("a\xa9", 2) == 1);     /* a continuation with nothing before it */
    CHECK(utf8_last("\xe6\x97", 2) == 1);  /* a character cut short */
    CHECK(utf8_last("\x80\x80\x80\x80\x80", 5) == 1);
}

static void test_fields(void) {
    char field[8] = "";
    CHECK(text_type(field, sizeof field, 'a'));
    CHECK(text_type(field, sizeof field, 0xC3) && text_type(field, sizeof field, 0xA9));
    CHECK_STR(field, "aé");
    CHECK(!text_type(field, sizeof field, 0xA9)); /* é is whole: nothing waits for more */
    CHECK(!text_type(field, sizeof field, 10));
    CHECK(!text_type(field, sizeof field, 127));
    CHECK(!text_type(field, sizeof field, 0xC0)); /* bytes that never begin UTF-8 */
    CHECK(!text_type(field, sizeof field, 0xF5));
    CHECK(!text_type(field, sizeof field, 1000)); /* an arrow, say */
    CHECK_STR(field, "aé");
    /* "aé" takes 3 bytes of 8: a character of 4 has room, then nothing does */
    CHECK(text_type(field, sizeof field, 0xF0));
    CHECK(text_type(field, sizeof field, 0x9F) && text_type(field, sizeof field, 0x8E) && text_type(field, sizeof field, 0x89));
    CHECK_STR(field, "aé🎉");
    CHECK(!text_type(field, sizeof field, 'b'));
    CHECK(!text_type(field, sizeof field, 0xC3));
    CHECK(text_erase(field));
    CHECK_STR(field, "aé");
    CHECK(text_erase(field));
    CHECK_STR(field, "a");
    CHECK(text_erase(field));
    CHECK_STR(field, "");
    CHECK(!text_erase(field));
    /* a character begun where there is no room for all of it is not begun */
    char small[4] = "ab";
    CHECK(!text_type(small, sizeof small, 0xE6));
    CHECK(text_type(small, sizeof small, 'c'));
    CHECK(!text_type(small, sizeof small, 'd'));
    CHECK_STR(small, "abc");
    char broken[4] = "a\xa9";
    CHECK(text_erase(broken));
    CHECK_STR(broken, "a");
}

static void test_fold(void) {
    CHECK(ascii_fold('a') == 'a');
    CHECK(ascii_fold(0xE9) == 'e');   /* é */
    CHECK(ascii_fold(0xC0) == 'A');   /* À */
    CHECK(ascii_fold(0xF1) == 'n');   /* ñ */
    CHECK(ascii_fold(0xE7) == 'c');   /* ç */
    CHECK(ascii_fold(0xE3) == 'a');   /* ã */
    CHECK(ascii_fold(0xDF) == 's');   /* ß: one column, one letter */
    CHECK(ascii_fold(0x141) == 'L');  /* Ł */
    CHECK(ascii_fold(0xA0) == ' ');
    CHECK(ascii_fold(0xBF) == '?');   /* ¿ */
    CHECK(ascii_fold(0x2014) == '-');
    CHECK(ascii_fold(0x201C) == '"');
    CHECK(ascii_fold(0x20AC) == 'E');
    CHECK(ascii_fold(0x65E5) == 0);   /* 日 has no letter */
    CHECK(ascii_fold(0x1FB) == 'a');  /* ǻ: two accents on it */
    CHECK(ascii_fold(0x250) == 0);
}

static void encodes(uint32_t c, const char *bytes) {
    char out[5] = "";
    int n = utf8_encode(c, out);
    out[n] = '\0';
    CHECK_STR(out, bytes);
    int back;
    CHECK(utf8_decode(out, &back) == (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF) ? TEXT_BROKEN : c) && back == n);
}

static void test_compose(void) {
    encodes('a', "a");
    encodes(0x7F, "\x7f");
    encodes(0x80, "\xc2\x80");
    encodes(0xE9, "é");
    encodes(0x7FF, "\xdf\xbf");
    encodes(0x800, "\xe0\xa0\x80");
    encodes(0x65E5, "日");
    encodes(0xFFFF, "\xef\xbf\xbf");
    encodes(0x10000, "\xf0\x90\x80\x80");
    encodes(0x1F389, "🎉");
    encodes(0x10FFFF, "\xf4\x8f\xbf\xbf");
    encodes(0xD800, "\xef\xbf\xbd");   /* half of UTF-16 is not a character */
    encodes(0x110000, "\xef\xbf\xbd");

    CHECK(text_compose('e', 0x301) == 0xE9);  /* é */
    CHECK(text_compose('E', 0x300) == 0xC8);  /* È */
    CHECK(text_compose('A', 0x30A) == 0xC5);  /* Å */
    CHECK(text_compose('n', 0x303) == 0xF1);  /* ñ */
    CHECK(text_compose('c', 0x327) == 0xE7);  /* ç */
    CHECK(text_compose('u', 0x308) == 0xFC);  /* ü */
    CHECK(text_compose('s', 0x30C) == 0x161); /* š */
    CHECK(text_compose('z', 0x301) == 0x17A); /* ź */
    CHECK(text_compose('q', 0x301) == 0);     /* no such letter */
    CHECK(text_compose('e', 0x20D7) == 0);    /* nor such a mark */
    CHECK(text_compose(0xE9, 0x301) == 0);    /* one mark at a time, on ASCII */
    CHECK(text_compose(0, 0) == 0);
}

static int sign(int x) { return (x > 0) - (x < 0); }

static int by_nature(const void *a, const void *b) { return natural_compare(*(const char *const *)a, *(const char *const *)b); }

static void test_natural(void) {
    CHECK(natural_compare("a", "b") < 0);
    CHECK(natural_compare("b", "a") > 0);
    CHECK(natural_compare("x", "x") == 0);
    CHECK(natural_compare("", "") == 0);
    CHECK(natural_compare("", "a") < 0);
    CHECK(natural_compare("a", "") > 0);
    CHECK(natural_compare("f2", "f10") < 0);
    CHECK(natural_compare("f10", "f2") > 0);
    CHECK(natural_compare("a1b2", "a1b10") < 0);
    CHECK(natural_compare("2", "10") < 0);
    CHECK(natural_compare("Alpha", "beta") < 0);
    CHECK(natural_compare("beta", "Alpha") > 0);
    CHECK(natural_compare("école", "eden") < 0); /* é is with e */
    CHECK(natural_compare("école", "fable") < 0);
    /* numbers longer than any integer */
    CHECK(natural_compare("n99999999999999999999", "n100000000000000000000") < 0);
    CHECK(natural_compare("n100000000000000000001", "n100000000000000000000") > 0);
    /* equal for people, but never in doubt */
    CHECK(natural_compare("A", "a") != 0);
    CHECK(sign(natural_compare("A", "a")) == -sign(natural_compare("a", "A")));
    CHECK(natural_compare("f007", "f7") != 0);
    CHECK(sign(natural_compare("f007", "f7")) == -sign(natural_compare("f7", "f007")));
    CHECK(natural_compare("f0", "f00") != 0);
    CHECK(natural_compare("\xff", "\xfe") != 0); /* not UTF-8, and still ordered */

    const char *names[] = {"lesson 10", "Lesson 3", "lesson 1", "zeta", "lesson 2", "école", "alpha", "日本", "Beta", "lesson 007", "lesson 9"};
    const char *const ORDER[] = {"alpha", "Beta", "école", "lesson 1", "lesson 2", "Lesson 3", "lesson 007", "lesson 9", "lesson 10", "zeta", "日本"};
    qsort(names, sizeof names / sizeof names[0], sizeof names[0], by_nature);
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) CHECK_STR(names[i], ORDER[i]);
}

void test_text(void) {
    test_decode();
    test_columns();
    test_last();
    test_fields();
    test_fold();
    test_compose();
    test_natural();
}
