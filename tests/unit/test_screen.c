#include "unit.h"

#include "../../src/tui/screen.h"

#include <stdlib.h>

/* ---- keys ---- */

typedef struct {
    const char *bytes;
    size_t at, length;
} Feed;

/* The bytes that follow, as the terminal would send them; -1 when none is left
 * (as when none comes in time). */
static int feed(void *context, int timeout_ms) {
    Feed *f = context;
    (void)timeout_ms;
    return f->at < f->length ? (unsigned char)f->bytes[f->at++] : -1;
}

static int decode(const char *bytes, size_t length, size_t *left) {
    Feed f = {bytes, 1, length};
    int key = key_decode(length ? (unsigned char)bytes[0] : -1, feed, &f);
    if (left) *left = length - f.at;
    return key;
}

#define KEY(s) decode(s, sizeof s - 1, NULL)
/* read whole, and nothing after it: the key, and what is left */
#define KEY_LEFT(s, key, rest)                                                                     \
    do {                                                                                           \
        size_t left_;                                                                              \
        CHECK(decode(s, sizeof s - 1, &left_) == (key));                                           \
        CHECK(left_ == (rest));                                                                    \
    } while (0)

static void test_keys(void) {
    CHECK(KEY("a") == 'a');
    CHECK(KEY("Q") == 'Q');
    CHECK(KEY("\r") == K_ENTER);
    CHECK(KEY("\n") == K_ENTER);
    CHECK(KEY("\x7f") == K_BACKSPACE);
    CHECK(KEY("\b") == K_BACKSPACE);
    CHECK(KEY("\t") == K_TAB);
    CHECK(KEY("\x04") == 4); /* Ctrl-D: the end of what is typed */
    CHECK(KEY("\xc3") == 0xC3); /* a byte of UTF-8 comes as itself, for the fields */
    CHECK(decode("", 0, NULL) == K_NONE);

    CHECK(KEY("\033") == K_ESC); /* nothing follows in time */
    CHECK(KEY("\033\033") == K_ESC);
    CHECK(KEY("\033[A") == K_UP);
    CHECK(KEY("\033[B") == K_DOWN);
    CHECK(KEY("\033[C") == K_RIGHT);
    CHECK(KEY("\033[D") == K_LEFT);
    CHECK(KEY("\033[H") == K_HOME);
    CHECK(KEY("\033[F") == K_END);
    CHECK(KEY("\033[Z") == K_SHIFT_TAB);
    /* the keypad in its other mode */
    CHECK(KEY("\033OA") == K_UP);
    CHECK(KEY("\033OD") == K_LEFT);
    CHECK(KEY("\033OH") == K_HOME);
    CHECK(KEY("\033OF") == K_END);
    CHECK(KEY("\033OM") == K_ENTER);
    CHECK(KEY("\033OP") == K_NONE); /* F1 */
    CHECK(KEY("\033O") == K_NONE);
    /* with Shift, Alt, Ctrl */
    CHECK(KEY("\033[1;5C") == K_RIGHT);
    CHECK(KEY("\033[1;2A") == K_UP);
    CHECK(KEY("\033[1;3D") == K_LEFT);
    CHECK(KEY("\033[1;5H") == K_HOME);
    /* the keys with a number: the first one says which, what follows how */
    CHECK(KEY("\033[1~") == K_HOME);
    CHECK(KEY("\033[7~") == K_HOME);
    CHECK(KEY("\033[4~") == K_END);
    CHECK(KEY("\033[8~") == K_END);
    CHECK(KEY("\033[3~") == K_DELETE);
    CHECK(KEY("\033[3;5~") == K_DELETE); /* Ctrl-Delete is not Page Up */
    CHECK(KEY("\033[5~") == K_PAGE_UP);
    CHECK(KEY("\033[6~") == K_PAGE_DOWN);
    CHECK(KEY("\033[6;2~") == K_PAGE_DOWN);
    CHECK(KEY("\033[2~") == K_NONE);  /* Insert */
    CHECK(KEY("\033[15~") == K_NONE); /* F5 */
    CHECK(KEY("\033[99999999999999~") == K_NONE);
    CHECK(KEY("\033x") == K_NONE);    /* Alt-x */
    CHECK(KEY("\033[") == K_NONE);    /* cut short */
    CHECK(KEY("\033[1;") == K_NONE);
    CHECK(KEY("\033[\x01") == K_NONE);

    /* what the terminal says, which is not typed, is read whole and is no key */
    KEY_LEFT("\033[?62;22cq", K_NONE, 1);                  /* the answer to ESC [ c */
    KEY_LEFT("\033]11;rgb:ffff/ffff/ffff\007q", K_NONE, 1); /* the colour of the background, to BEL */
    KEY_LEFT("\033]11;rgb:0000/0000/0000\033\\q", K_NONE, 1); /* or to ESC \ */
    KEY_LEFT("\033P1$r0m\033\\q", K_NONE, 1);
    KEY_LEFT("\033[<0;12;5Mq", K_NONE, 1);                  /* the mouse */
    KEY_LEFT("\033[M !!q", K_NONE, 1);                      /* the old mouse: three bytes more */
    KEY_LEFT("\033[200~q", K_NONE, 1);                      /* pasting */
    KEY_LEFT("\033[Iq", K_NONE, 1);                         /* the window gets the keyboard */
    KEY_LEFT("\033[97;5uq", K_NONE, 1);                     /* a key, as some terminals write all of them */
    KEY_LEFT("\033[1;5Aq", K_UP, 1);
    /* too long to be anything: given up, and not read beyond */
    char longer[64] = "\033[";
    memset(longer + 2, '1', 40);
    longer[42] = 'A';
    Feed f = {longer, 1, 43};
    CHECK(key_decode(27, feed, &f) == K_NONE);
    CHECK(f.at < 43);
}

/* ---- cells ---- */

static void test_cells(void) {
    setenv("PSEUDOSCOPE_GLYPHS", "unicode", 1);
    setenv("PSEUDOSCOPE_COLORS", "256", 1);
    unsetenv("PSEUDOSCOPE_THEME");
    screen_open_headless(10, 3);
    CHECK(screen_width() == 10 && screen_height() == 3);
    frame_begin();
    /* a wide character takes two cells: its right half is empty */
    CHECK(put_text(0, 0, S_TEXT, "a日b") == 4);
    CHECK_STR(frame_cell(0, 0, NULL), "a");
    CHECK_STR(frame_cell(1, 0, NULL), "日");
    CHECK_STR(frame_cell(2, 0, NULL), "");
    CHECK_STR(frame_cell(3, 0, NULL), "b");
    /* writing over its right half leaves the left one blank, and the other way round */
    put_text(2, 0, S_TEXT, "x");
    CHECK_STR(frame_cell(1, 0, NULL), " ");
    CHECK_STR(frame_cell(2, 0, NULL), "x");
    put_text(5, 0, S_TEXT, "日");
    put_text(5, 0, S_TEXT, "y");
    CHECK_STR(frame_cell(5, 0, NULL), "y");
    CHECK_STR(frame_cell(6, 0, NULL), " ");
    /* one wide over another, half a cell along */
    put_text(4, 1, S_TEXT, "日");
    put_text(5, 1, S_TEXT, "本");
    CHECK_STR(frame_cell(4, 1, NULL), " ");
    CHECK_STR(frame_cell(5, 1, NULL), "本");
    CHECK_STR(frame_cell(6, 1, NULL), "");
    /* no room for its right half at the edge: a space */
    CHECK(put_text(9, 2, S_TEXT, "日") == 2);
    CHECK_STR(frame_cell(9, 2, NULL), " ");
    /* only its right half on the screen */
    CHECK(put_text(-1, 2, S_TEXT, "日") == 2);
    CHECK_STR(frame_cell(0, 2, NULL), " ");
    CHECK(frame_cell(10, 0, NULL) == NULL && frame_cell(0, -1, NULL) == NULL);

    /* a mark goes on the character before it */
    frame_begin();
    CHECK(put_text(0, 0, S_TEXT, "e\xcc\x81z") == 2);
    CHECK_STR(frame_cell(0, 0, NULL), "e\xcc\x81");
    CHECK_STR(frame_cell(1, 0, NULL), "z");
    CHECK(put_text(1, 0, S_TEXT, "\xcc\x80") == 0); /* put alone, it still goes on what is there */
    CHECK_STR(frame_cell(0, 0, NULL), "e\xcc\x81\xcc\x80");
    /* and on the left half of a wide one */
    CHECK(put_text(3, 0, S_TEXT, "日\xef\xb8\x8f") == 2);
    CHECK_STR(frame_cell(3, 0, NULL), "日\xef\xb8\x8f");
    /* more marks than a cell keeps are dropped, not written over its neighbour */
    put_text(0, 1, S_TEXT, "a");
    for (int i = 0; i < 20; i++) put_text(1, 1, S_TEXT, "\xcc\x81");
    CHECK(strlen(frame_cell(0, 1, NULL)) < 16);
    CHECK_STR(frame_cell(1, 1, NULL), " ");
    /* a text that begins with a mark has nothing of its own to put it on */
    frame_begin();
    put_text(0, 0, S_TEXT, "|");
    CHECK(print_at(1, 0, -1, S_TEXT, "\xcc\x81" "a") == 1);
    CHECK_STR(frame_cell(0, 0, NULL), "|");
    CHECK_STR(frame_cell(1, 0, NULL), "a");
    /* what is not seen is not drawn: the mark at the start of files, the directions of writing */
    frame_begin();
    CHECK(put_text(0, 0, S_TEXT, "\xef\xbb\xbf" "a\xe2\x80\xae" "b\xe2\x80\x8b" "c") == 3);
    CHECK_STR(frame_cell(0, 0, NULL), "a");
    CHECK_STR(frame_cell(1, 0, NULL), "b");
    CHECK_STR(frame_cell(2, 0, NULL), "c");
    /* but the joiner of emoji and the selector of their look stay with them */
    CHECK(put_text(4, 0, S_TEXT, "👩\xe2\x80\x8d💻") == 4);
    CHECK_STR(frame_cell(4, 0, NULL), "👩\xe2\x80\x8d");
    CHECK(put_text(0, 1, S_TEXT, "❤\xef\xb8\x8f") == 1);
    CHECK_STR(frame_cell(0, 1, NULL), "❤\xef\xb8\x8f");
    /* control characters and what is not UTF-8 take a column each, seen */
    frame_begin();
    CHECK(put_text(0, 0, S_TEXT, "\t\x01\xff\xc3") == 4);
    CHECK_STR(frame_cell(0, 0, NULL), " ");
    CHECK_STR(frame_cell(1, 0, NULL), "?");
    CHECK_STR(frame_cell(2, 0, NULL), "?");
    CHECK_STR(frame_cell(3, 0, NULL), "?");
    screen_close();
}

static void test_text_layout(void) {
    screen_open_headless(10, 4);
    frame_begin();
    CHECK(text_width("") == 0);
    CHECK(text_width("日本" M_BOLD "語") == 6);
    CHECK(text_width("e\xcc\x81") == 1);
    CHECK(text_width("\xff") == 1);
    CHECK(text_width("a\001") == 1); /* a code cut short at the end */
    /* cut by columns, with room for the ellipsis */
    CHECK(print_at(0, 0, 5, S_TEXT, "日本語") == 5);
    CHECK_STR(frame_cell(0, 0, NULL), "日");
    CHECK_STR(frame_cell(2, 0, NULL), "本");
    CHECK_STR(frame_cell(4, 0, NULL), "…");
    CHECK(print_at(0, 1, 4, S_TEXT, "日本語") == 3); /* the second would end where the ellipsis goes */
    CHECK_STR(frame_cell(2, 1, NULL), "…");
    CHECK(print_at(0, 2, 6, S_TEXT, "日本語") == 6); /* exactly its room */
    CHECK(print_at(0, 3, 1, S_TEXT, "abc") == 1);
    CHECK_STR(frame_cell(0, 3, NULL), "…");
    CHECK(print_at(0, 3, 0, S_TEXT, "abc") == 0);
    /* lines, by columns */
    CHECK(text_lines(4, "aa bb cc") == 3);
    CHECK(text_lines(10, "aa bb cc") == 1);
    CHECK(text_lines(10, "日本語日本語") == 2);
    CHECK(text_lines(3, "日本語") == 3);
    CHECK(text_lines(5, "a\nb") == 2);
    CHECK(text_lines(0, "abc") == 0);
    frame_begin();
    CHECK(print_wrapped(0, 0, 3, 2, S_TEXT, "%s", "日本語") == 2); /* the third line has no room */
    CHECK_STR(frame_cell(0, 0, NULL), "日");
    CHECK_STR(frame_cell(0, 1, NULL), "本");
    CHECK_STR(frame_cell(0, 2, NULL), " ");
    CHECK(print_centered(0, 3, 10, S_TEXT, "%s", "日本") == 4);
    CHECK_STR(frame_cell(3, 3, NULL), "日");
    screen_close();
}

/* ---- colours ---- */

static const char *code_of(Style s) {
    static char code[96];
    style_code(s, code, sizeof code);
    return code;
}

static void open_with(const char *colors, const char *theme) {
    setenv("PSEUDOSCOPE_COLORS", colors, 1);
    if (theme) setenv("PSEUDOSCOPE_THEME", theme, 1);
    else unsetenv("PSEUDOSCOPE_THEME");
    screen_open_headless(4, 1);
}

static void test_colors(void) {
    open_with("256", NULL);
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, A_BOLD)), "\033[0;1;38;5;252m");
    CHECK_STR(code_of(S(C_DEFAULT, C_DEFAULT, 0)), "\033[0m");
    CHECK_STR(code_of(S(16, C_FOCUS_BG, A_BOLD | A_UNDER)), "\033[0;1;4;38;5;16;48;5;178m");
    CHECK_STR(code_of(S(C_FAINT, C_DEFAULT, A_ITALIC | A_DIM)), "\033[0;2;3;38;5;240m");
    screen_close();

    /* on a light background the text is dark, and a colour that means something keeps its hue */
    open_with("256", "light");
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0;38;5;236m");
    CHECK_STR(code_of(S(C_READ, C_DEFAULT, 0)), "\033[0;38;5;26m");
    CHECK_STR(code_of(S(C_TEXT, C_SELECT, 0)), "\033[0;38;5;236;48;5;254m");
    CHECK_STR(code_of(S(16, C_READ, 0)), "\033[0;38;5;16;48;5;75m");     /* a background with black on it stays */
    CHECK_STR(code_of(S(C_READ, C_DEFAULT, A_SURFACE)), "\033[0;38;5;75m"); /* the end of a pill, as its background */
    CHECK_STR(code_of(S(C_HERE_BG, C_DEFAULT, A_SURFACE)), "\033[0;38;5;230m");
    CHECK_STR(code_of(S(C_TEXT, C_HERE_BG, 0)), "\033[0;38;5;236;48;5;230m");
    CHECK_STR(code_of(S(75, 75, A_RAW)), "\033[0;38;5;75;48;5;75m");      /* a drawing is as it was drawn */
    CHECK_STR(code_of(S(100, C_DEFAULT, 0)), "\033[0;38;5;100m");          /* a colour of nobody's */
    screen_close();
    open_with("256", "dark"); /* said, it is not changed by anything */
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0;38;5;252m");
    screen_close();
    open_with("256", "pink"); /* not a theme: the dark one */
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0;38;5;252m");
    screen_close();

    open_with("truecolor", NULL);
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0;38;2;211;215;223m");
    CHECK_STR(code_of(S(C_TEXT, C_HERE_BG, 0)), "\033[0;38;2;211;215;223;48;2;58;52;33m");
    CHECK_STR(code_of(S(196, C_DEFAULT, A_RAW)), "\033[0;38;2;255;0;0m");   /* the cube of xterm */
    CHECK_STR(code_of(S(232, 255, A_RAW)), "\033[0;38;2;8;8;8;48;2;238;238;238m"); /* its greys */
    CHECK_STR(code_of(S(1, C_DEFAULT, A_RAW)), "\033[0;38;2;205;0;0m");
    screen_close();
    open_with("24bit", "light");
    CHECK_STR(code_of(S(C_TEXT, C_PANEL, 0)), "\033[0;38;2;45;49;57;48;2;238;240;243m");
    screen_close();

    open_with("16", NULL);
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0;37m");
    CHECK_STR(code_of(S(C_READ, C_DEFAULT, A_BOLD)), "\033[0;1;94m");
    CHECK_STR(code_of(S(16, C_READ, 0)), "\033[0;97;44m");  /* black does not read on blue */
    CHECK_STR(code_of(S(16, C_FOCUS_BG, 0)), "\033[0;30;43m");
    CHECK_STR(code_of(S(231, C_FOCUS_BG, 0)), "\033[0;30;43m"); /* nor white on yellow */
    screen_close();
    open_with("16", "light");
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0;30m");
    CHECK_STR(code_of(S(C_DIM, C_DEFAULT, 0)), "\033[0;90m");
    CHECK_STR(code_of(S(C_TEXT, C_SELECT, 0)), "\033[0;30;46m");
    screen_close();

    open_with("0", NULL); /* no colours: bold, and reverse for what stands out */
    CHECK_STR(code_of(S(C_TEXT, C_SELECT, A_BOLD)), "\033[0;1;7m");
    CHECK_STR(code_of(S(C_TEXT, C_PANEL, A_UNDER)), "\033[0;4m");
    CHECK_STR(code_of(S(C_ERROR, C_DEFAULT, A_ITALIC)), "\033[0m");
    screen_close();
    open_with("none", NULL);
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0m");
    screen_close();
    open_with("lots", NULL); /* a value nobody knows changes nothing */
    CHECK_STR(code_of(S(C_TEXT, C_DEFAULT, 0)), "\033[0;38;5;252m");
    screen_close();

    /* a buffer too small is never written beyond */
    open_with("truecolor", NULL);
    char small[8];
    memset(small, 'x', sizeof small);
    style_code(S(C_TEXT, C_SELECT, A_BOLD), small, 6);
    CHECK(small[5] == '\0' && small[6] == 'x');
    screen_close();
    unsetenv("PSEUDOSCOPE_COLORS");
    unsetenv("PSEUDOSCOPE_THEME");
}

static void test_background(void) {
    CHECK(background_of("rgb:ffff/ffff/ffff") == 1);
    CHECK(background_of("11;rgb:0000/0000/0000") == 0);
    CHECK(background_of("rgb:1e1e/1e1e/2e2e") == 0);   /* a dark theme */
    CHECK(background_of("rgb:fdfd/f6f6/e3e3") == 1);   /* a light one */
    CHECK(background_of("rgb:fd/f6/e3") == 1);         /* two digits */
    CHECK(background_of("rgb:f/f/f") == 1);            /* one */
    CHECK(background_of("rgb:FFF/FFF/FFF") == 1);      /* three, in capitals */
    CHECK(background_of("rgb:8080/8080/8080") == 1);   /* just above the middle */
    CHECK(background_of("rgb:7f7f/7f7f/7f7f") == 0);
    CHECK(background_of("rgb:0000/ffff/0000") == 1);   /* green is bright, */
    CHECK(background_of("rgb:0000/0000/ffff") == 0);   /* blue is not */
    CHECK(background_of("rgba:ffff/ffff/ffff/ffff") == 1);
    CHECK(background_of("") == -1);
    CHECK(background_of("rgb:") == -1);
    CHECK(background_of("rgb:ff/ff") == -1);
    CHECK(background_of("rgb:12345/0/0") == -1);
    CHECK(background_of("rgb:zz/00/00") == -1);
    CHECK(background_of("rgb:ff-ff-ff") == -1);
    CHECK(background_of("hsl:0/0/100") == -1);
}

void test_screen(void) {
    test_keys();
    test_cells();
    test_text_layout();
    test_colors();
    test_background();
}
