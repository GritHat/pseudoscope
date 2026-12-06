#include "screen.h"

#include "pseudoscope/i18n.h"
#include "pseudoscope/text.h"

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

/* PSEUDOSCOPE_FIT=FILE: every text that did not fit where it was put is written
 * there, a line each: what happened, the frame, where, the room, the room it
 * needed, the text. tests/fit.py reads it, language by language. */
static FILE *fit_log;
static int fit_frame;
static bool fit_silent;

/* A character and the marks that go on it; "" for the right half of a wide one. */
typedef struct {
    char ch[16];
    Style st;
} Cell;

#define TRUE_COLOR 24 /* bits: what `colors` is when the terminal takes any colour */

static bool active, headless, full_redraw, term_saved;
static bool ascii, poor, linux_console, alternate = true, light, titled;
static int colors = 256;
static int width, height;
static Cell *cur, *prev;
static struct termios original, raw_mode;
static volatile sig_atomic_t resized, quit, stopped, continued;
static char title_now[256];

static char *out;
static size_t out_length, out_capacity;

static void out_add(const char *s, size_t n) {
    if (out_length + n > out_capacity) {
        size_t capacity = out_capacity ? out_capacity : 65536;
        while (capacity < out_length + n) capacity *= 2;
        char *p = realloc(out, capacity);
        if (!p) return;
        out = p;
        out_capacity = capacity;
    }
    memcpy(out + out_length, s, n);
    out_length += n;
}

static void out_str(const char *s) { out_add(s, strlen(s)); }

static void out_flush(void) {
    size_t sent = 0;
    while (sent < out_length) {
        ssize_t n = write(STDOUT_FILENO, out + sent, out_length - sent);
        if (n < 0) {
            if (errno == EINTR) continue;
            break;
        }
        sent += (size_t)n;
    }
    out_length = 0;
}

static void on_resize(int sig) { (void)sig; resized = 1; }
static void on_quit(int sig) { (void)sig; quit = 1; }
static void on_stop(int sig) { (void)sig; stopped = 1; }
static void on_continue(int sig) { (void)sig; continued = 1; }

/* What gives the terminal back as it was, ready before anything can go wrong. */
static char restore[64];

/* A crash must not leave the terminal without echo, in the other screen. */
static void on_crash(int sig) {
    ssize_t ignored = write(STDOUT_FILENO, restore, strlen(restore));
    (void)ignored;
    if (term_saved) tcsetattr(STDIN_FILENO, TCSANOW, &original);
    signal(sig, SIG_DFL);
    raise(sig);
}

static void allocate(int w, int h) {
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    free(cur);
    free(prev);
    cur = calloc((size_t)w * (size_t)h, sizeof(Cell));
    prev = calloc((size_t)w * (size_t)h, sizeof(Cell));
    if (!cur || !prev) {
        screen_close();
        fputs(T("pseudoscope: out of memory\n"), stderr);
        exit(3);
    }
    width = w;
    height = h;
    full_redraw = true;
}

static void detect(void);
static void ask_background(void);

static void measure(void) {
    struct winsize ws;
    int w = 80, h = 24;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0 && ws.ws_row > 0) {
        w = ws.ws_col;
        h = ws.ws_row;
    }
    allocate(w > 1000 ? 1000 : w, h > 500 ? 500 : h);
}

static void enter_screen(void) {
    if (tcgetattr(STDIN_FILENO, &original) == 0) {
        struct termios t = original;
        t.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
        t.c_iflag &= ~(tcflag_t)(ICRNL | IXON);
        t.c_cc[VMIN] = 0;
        t.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
        raw_mode = t;
        term_saved = true;
    }
    if (alternate) out_str("\033[?1049h");
    if (titled) out_str("\033[22;0t"); /* the title it had is kept, and given back */
    title_now[0] = '\0';
    out_str("\033[?25l\033[?7l\033[0m\033[2J\033[H");
    out_flush();
}

static void leave_screen(void) {
    out_str("\033[0m\033[?7h\033[?25h");
    if (titled) out_str("\033[23;0t");
    if (alternate) out_str("\033[?1049l");
    else out_str("\033[2J\033[H");
    out_flush();
    if (term_saved) tcsetattr(STDIN_FILENO, TCSANOW, &original);
    term_saved = false;
}

static void catch_stop(bool on) {
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = on ? on_stop : SIG_DFL;
    sigaction(SIGTSTP, &sa, NULL);
}

bool screen_open(void) {
    if (!isatty(STDOUT_FILENO) || !isatty(STDIN_FILENO)) return false;
    detect();
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sigemptyset(&sa.sa_mask);
    sa.sa_handler = on_quit;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    sa.sa_handler = on_resize;
    sigaction(SIGWINCH, &sa, NULL);
    sa.sa_handler = on_continue;
    sigaction(SIGCONT, &sa, NULL);
    catch_stop(true);
    snprintf(restore, sizeof restore, "\033[0m\033[?7h\033[?25h%s", alternate ? "\033[?1049l" : "");
    static const int CRASHES[] = {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};
    for (size_t i = 0; i < sizeof CRASHES / sizeof CRASHES[0]; i++) {
        struct sigaction old;
        /* whoever handles them already (a sanitizer) keeps them */
        if (sigaction(CRASHES[i], NULL, &old) == 0 && old.sa_handler == SIG_DFL) {
            sa.sa_handler = on_crash;
            sigaction(CRASHES[i], &sa, NULL);
        }
    }
    active = true;
    atexit(screen_close);
    enter_screen();
    ask_background();
    measure();
    return true;
}

static const char *variable(const char *name) {
    const char *value = getenv(name);
    return value && *value ? value : NULL;
}

static int depth_named(const char *name, int otherwise) {
    if (!name) return otherwise;
    if (strcmp(name, "truecolor") == 0 || strcmp(name, "24bit") == 0 || strcmp(name, "24") == 0) return TRUE_COLOR;
    if (strcmp(name, "256") == 0) return 256;
    if (strcmp(name, "16") == 0 || strcmp(name, "8") == 0) return 16;
    if (strcmp(name, "0") == 0 || strcmp(name, "none") == 0 || strcmp(name, "mono") == 0) return 0;
    return otherwise; /* a value nobody knows: what was found stays */
}

/* What the variables of Pseudoscope decide, over what was found. */
static void wishes(void) {
    colors = depth_named(variable("PSEUDOSCOPE_COLORS"), colors);
    const char *glyphs = variable("PSEUDOSCOPE_GLYPHS");
    if (glyphs) {
        ascii = strcmp(glyphs, "ascii") == 0;
        poor = ascii || strcmp(glyphs, "console") == 0;
    }
    const char *theme = variable("PSEUDOSCOPE_THEME");
    if (theme && (strcmp(theme, "light") == 0 || strcmp(theme, "dark") == 0)) light = strcmp(theme, "light") == 0;
}

void screen_open_headless(int w, int h) {
    if (getenv("PSEUDOSCOPE_FIT")) fit_log = fopen(getenv("PSEUDOSCOPE_FIT"), "a");
    headless = active = true;
    colors = 256;
    ascii = poor = light = false;
    wishes();
    allocate(w, h);
}

void screen_close(void) {
    if (!active) return;
    active = false;
    if (!headless) leave_screen();
    free(cur);
    free(prev);
    free(out);
    cur = prev = NULL;
    out = NULL;
    out_length = out_capacity = 0;
}

void screen_suspend(void) {
    if (headless) return;
    leave_screen();
    catch_stop(false); /* what runs now stops with us, as it would without us */
}

void screen_resume(void) {
    if (headless) return;
    catch_stop(true);
    enter_screen();
    measure();
    continued = 0;
}

bool screen_should_quit(void) { return quit; }
int screen_width(void) { return width; }
int screen_height(void) { return height; }

void screen_title(const char *title) {
    if (!titled || headless || !active || strncmp(title, title_now, sizeof title_now - 1) == 0) return;
    snprintf(title_now, sizeof title_now, "%s", title);
    out_str("\033]2;");
    for (const char *s = title_now; *s; s++)
        if ((unsigned char)*s >= 32 && *s != 127) out_add(s, 1);
    out_str("\007");
    out_flush();
}

/* Ctrl-Z: the shell gets its terminal back; fg brings us back where we were. */
static void stop_here(void) {
    stopped = 0;
    leave_screen();
    catch_stop(false);
    raise(SIGTSTP);
    catch_stop(true);
    enter_screen();
    measure();
    continued = 0;
}

/* Stopped and continued by someone else: the shell may have changed the
 * terminal meanwhile. */
static void continue_here(void) {
    continued = 0;
    if (term_saved) tcsetattr(STDIN_FILENO, TCSANOW, &raw_mode);
    if (alternate) out_str("\033[?1049h");
    out_str("\033[?25l\033[?7l");
    resized = 1;
}

/* ---- keyboard ---- */

/* Bytes read while waiting for an answer of the terminal: they were typed. */
static unsigned char pending[64];
static size_t pending_count;

/* A byte from the terminal itself, or -1 when none comes in time. */
static int read_terminal(int timeout_ms) {
    struct pollfd p = {STDIN_FILENO, POLLIN, 0};
    unsigned char c;
    if (poll(&p, 1, timeout_ms) <= 0) return -1;
    ssize_t n = read(STDIN_FILENO, &c, 1);
    if (n == 0 || (n < 0 && errno != EINTR)) quit = 1; /* the terminal is gone */
    return n == 1 ? c : -1;
}

/* What was typed meanwhile first, then the terminal. */
static int read_byte(int timeout_ms) {
    if (pending_count) {
        int c = pending[0];
        memmove(pending, pending + 1, --pending_count);
        return c;
    }
    return read_terminal(timeout_ms);
}

static int next_byte(void *context, int timeout_ms) {
    (void)context;
    return read_byte(timeout_ms);
}

/* The rest of a string the terminal sends (ESC ] ... and the like), to BEL or ESC \. */
static void skip_string(int (*next)(void *, int), void *context) {
    for (int i = 0; i < 4096; i++) {
        int c = next(context, 25);
        if (c < 0 || c == 7) return;
        if (c == 27) {
            next(context, 25);
            return;
        }
    }
}

int key_decode(int c, int (*next)(void *, int), void *context) {
    if (c < 0) return K_NONE;
    if (c == '\r' || c == '\n') return K_ENTER;
    if (c == 8 || c == 127) return K_BACKSPACE;
    if (c != K_ESC) return c;
    int kind = next(context, 25);
    if (kind < 0 || kind == K_ESC) return K_ESC;
    if (kind == ']' || kind == 'P' || kind == '_' || kind == '^' || kind == 'X') {
        skip_string(next, context);
        return K_NONE;
    }
    if (kind == 'O') { /* the arrows of the keypad, in its other mode */
        switch (next(context, 25)) {
            case 'A': return K_UP;
            case 'B': return K_DOWN;
            case 'C': return K_RIGHT;
            case 'D': return K_LEFT;
            case 'H': return K_HOME;
            case 'F': return K_END;
            case 'M': return K_ENTER;
            default: return K_NONE;
        }
    }
    if (kind != '[') return K_NONE; /* Alt and a key */
    /* ESC [, numbers and signs, and a letter that says what it was */
    int first = -1, number = 0, count = 0;
    bool private = false;
    for (;;) {
        c = next(context, 25);
        if (c < 0 || ++count > 32) return K_NONE;
        if (c >= '0' && c <= '9') {
            number = number * 10 + c - '0';
            if (number > 100000) number = 100000;
        } else if (c == ';' || c == ':') {
            if (first < 0) first = number;
            number = 0;
        } else if (c >= 0x3C && c <= 0x3F) {
            private = true; /* <, =, >, ?: the mouse, answers */
        } else if (c >= 0x20 && c <= 0x2F) {
            continue;
        } else {
            break;
        }
    }
    if (first < 0) first = number;
    if (c < 0x40 || c > 0x7E || private) return K_NONE;
    switch (c) {
        case 'A': return K_UP;
        case 'B': return K_DOWN;
        case 'C': return K_RIGHT;
        case 'D': return K_LEFT;
        case 'H': return K_HOME;
        case 'F': return K_END;
        case 'Z': return K_SHIFT_TAB;
        case 'M': /* the old mouse: three bytes more */
            if (count == 1)
                for (int i = 0; i < 3; i++) next(context, 25);
            return K_NONE;
        case '~':
            switch (first) {
                case 1: case 7: return K_HOME;
                case 3: return K_DELETE;
                case 4: case 8: return K_END;
                case 5: return K_PAGE_UP;
                case 6: return K_PAGE_DOWN;
                default: return K_NONE;
            }
        default: return K_NONE;
    }
}

int screen_key(int timeout_ms) {
    if (stopped && !headless) stop_here();
    if (continued && !headless) {
        continue_here();
        return K_NONE;
    }
    int c = read_byte(timeout_ms);
    if (stopped && !headless) {
        stop_here();
        return K_NONE;
    }
    return key_decode(c, next_byte, NULL);
}

/* ---- cells ---- */

int char_bytes(const char *s) { return utf8_length(s); }

static bool inside(int x, int y) { return x >= 0 && y >= 0 && x < width && y < height; }
static Cell *at(int x, int y) { return &cur[y * width + x]; }

/* Writing over half of a wide character leaves the other half blank. */
static void split(int x, int y) {
    Cell *c = at(x, y);
    if (c->ch[0] == '\0' && x > 0) strcpy(at(x - 1, y)->ch, " ");
    if (c->ch[0] != '\0' && x + 1 < width && at(x + 1, y)->ch[0] == '\0') strcpy(at(x + 1, y)->ch, " ");
}

/* Puts the character s, of n bytes, at x, y, and gives the columns it takes.
 * A mark goes on the character before it, when there is one (after); a wide
 * character takes the cell on its right too. */
/* What says how text goes and is not seen: the mark at the start of some files,
 * the spaces of no width, the directions of writing. Terminals show some of
 * them as boxes; none is drawn. (The joiner of emoji and the variation
 * selectors are kept: they belong to the character before.) */
static bool unseen(uint32_t c) {
    return c == 0xFEFF || (c >= 0x200B && c <= 0x200F && c != 0x200D) || (c >= 0x202A && c <= 0x202E) ||
           (c >= 0x2060 && c <= 0x206F) || c == 0x061C || c == 0x180E || c == 0xE0001;
}

static int set_cell(int x, int y, const char *s, int n, Style st, bool after) {
    if (n <= 0 || n > 4) return 1;
    unsigned char first = (unsigned char)s[0];
    int columns;
    uint32_t code = first;
    if (n == 1 && (first < 32 || first == 127)) { /* control characters */
        s = first == '\t' ? " " : "?";
        columns = 1;
    } else {
        int bytes;
        code = utf8_decode(s, &bytes);
        columns = char_columns(code);
        if (bytes != n || (code == TEXT_BROKEN && first >= 0x80 && n == 1)) { /* broken UTF-8 */
            s = "?";
            n = columns = 1;
        }
    }
    if (columns == 0) {
        if (unseen(code) || !after || !inside(x - 1, y)) return 0;
        Cell *base = at(x - 1, y);
        if (base->ch[0] == '\0' && x > 1) base = at(x - 2, y);
        size_t used = strlen(base->ch);
        if (base->ch[0] != '\0' && used + (size_t)n < sizeof base->ch) {
            memcpy(base->ch + used, s, (size_t)n);
            base->ch[used + (size_t)n] = '\0';
        }
        return 0;
    }
    if (!inside(x, y)) {
        if (columns == 2 && inside(x + 1, y)) { /* only its right half would be seen */
            split(x + 1, y);
            strcpy(at(x + 1, y)->ch, " ");
            at(x + 1, y)->st = st;
        }
        return columns;
    }
    split(x, y);
    Cell *c = at(x, y);
    c->st = st;
    if (columns == 2 && x + 1 >= width) { /* no room for its right half */
        strcpy(c->ch, " ");
        return columns;
    }
    memcpy(c->ch, s, (size_t)n);
    c->ch[n] = '\0';
    if (columns == 2) {
        split(x + 1, y);
        Cell *right = at(x + 1, y);
        right->ch[0] = '\0';
        right->st = st;
    }
    return columns;
}

void frame_begin(void) {
    fit_frame++;
    if (resized) {
        resized = 0;
        measure();
        out_str("\033[0m\033[2J");
    }
    for (int i = 0; i < width * height; i++) {
        cur[i].ch[0] = ' ';
        cur[i].ch[1] = '\0';
        cur[i].st = S(C_DEFAULT, C_DEFAULT, 0);
    }
}

const char *frame_cell(int x, int y, Style *style) {
    if (!cur || !inside(x, y)) return NULL;
    if (style) *style = at(x, y)->st;
    return at(x, y)->ch;
}

/* ---- poorer terminals ---- */

/* Glyphs for the Linux console (code page 437) and, last, for terminals that
 * only know ASCII. */
static const char *poor_glyph(const char *ch) {
    static const char *const TABLE[][3] = {
        {"╭", "┌", "+"}, {"╮", "┐", "+"}, {"╰", "└", "+"}, {"╯", "┘", "+"}, {"─", "─", "-"}, {"│", "│", "|"},
        {"├", "├", "+"}, {"└", "└", "`"}, {"┄", "·", "."}, {"╷", "│", "|"}, {"━", "═", "="}, {"┃", "║", "#"},
        {"▶", "►", ">"}, {"◀", "◄", "<"}, {"▸", "►", ">"}, {"▷", "►", ">"}, {"‹", "<", "<"}, {"›", ">", ">"},
        {"▼", "▼", "v"}, {"▲", "▲", "^"}, {"→", "→", ">"}, {"←", "←", "<"}, {"↑", "↑", "^"}, {"↓", "↓", "v"},
        {"⇒", "→", ">"}, {"↻", "»", "@"}, {"↺", "«", "@"}, {"✓", "√", "v"}, {"✗", "x", "x"}, {"✎", "=", "="},
        {"…", "~", "~"}, {"●", "•", "*"}, {"◉", "◙", "@"}, {"◆", "♦", "*"}, {"◇", "♦", "?"}, {"◷", "○", "o"},
        {"■", "■", "#"}, {"▪", "■", "*"}, {"▣", "■", "#"}, {"▦", "▒", "#"}, {"ƒ", "f", "f"}, {"∅", "0", "0"},
        {"⊘", "ø", "/"}, {"≡", "≡", "="}, {"»", "»", ">"}, {"«", "«", "<"}, {"‖", "║", "="}, {"▮", "■", "#"},
        {"▁", "_", "_"}, {"▂", "_", "_"}, {"▃", "▄", "."}, {"▄", "▄", "o"}, {"▅", "▄", "o"}, {"▆", "█", "O"},
        {"▇", "█", "O"}, {"█", "█", "#"}, {"▐", " ", " "}, {"▌", " ", " "}, {"·", "·", "."}, {"⚠", "!", "!"},
        {"≤", "≤", "<"}, {"≥", "≥", ">"}, {"▤", "≡", "="}, {"▀", "▀", "#"}, {"à", "à", "a"}, {"è", "è", "e"}, {"é", "é", "e"}, {"ì", "ì", "i"},
        {"ò", "ò", "o"}, {"ù", "ù", "u"}, {"È", "E", "E"}, {"À", "A", "A"}, {"•", "•", "*"}, {"◄", "◄", "<"},
        {"►", "►", ">"}, {"∈", "∈", "e"}, {"⊆", "⊆", "c"}, {"⊂", "⊂", "c"}, {"∪", "∪", "U"}, {"√", "√", "v"},
    };
    static char base[5];
    int bytes, more;
    uint32_t c = utf8_decode(ch, &bytes);
    if (ch[bytes] && !ascii) { /* a mark on a letter: as one character, which the console has */
        uint32_t whole = text_compose(c, utf8_decode(ch + bytes, &more));
        if (whole) c = whole;
    }
    if (c < 0x80 && !ch[bytes]) return ch;
    bytes = utf8_encode(c, base); /* the marks on it go: neither knows them */
    base[bytes] = '\0';
    if (c < 0x80) return base;
    for (size_t i = 0; i < sizeof TABLE / sizeof TABLE[0]; i++)
        if (strcmp(base, TABLE[i][0]) == 0) return TABLE[i][ascii ? 2 : 1];
    if (!ascii) return base;
    base[0] = ascii_fold(c); /* è is e, rather than nothing */
    base[1] = '\0';
    return base[0] ? base : "?";
}

/* What is sent for a cell; lead: it is the left half of a wide character. */
static const char *shown(const Cell *c, bool lead) {
    if (!poor) return c->ch;
    if (c->ch[0] == '\0') return " "; /* the right half of what became one column */
    if (lead) return "?";            /* neither the console nor ASCII has them */
    return poor_glyph(c->ch);
}

/* ---- colours ---- */

/* Every colour of the interface, as it is shown: in 24 bits, and its nearest
 * among 16 as text and as a background; on a light background the same, as
 * ink (text) and as paper (a background), of the 256 and in 24 bits. A colour
 * that means something keeps its hue: on white it only becomes darker as text,
 * while a background with black or white text on it stays as it is. */
typedef struct {
    short index;
    unsigned rgb;
    signed char fg16, bg16;
    short ink;
    unsigned ink_rgb;
    short paper;
    unsigned paper_rgb;
    signed char ink16, paper16;
} Shade;

static const Shade SHADES[] = {
    /*           dark                 light: ink             paper                 */
    {255, 0xF4F6FA, 15, 7, /**/ 232, 0x121418, /**/ 231, 0xFFFFFF, /**/ 0, 7},  /* bright text */
    {252, 0xD3D7DF, 7, 7, /**/ 236, 0x2D3139, /**/ 254, 0xE9ECF0, /**/ 0, 7},   /* text */
    {250, 0xC3C8D2, 7, 7, /**/ 240, 0x5A606B, /**/ 250, 0xC9CED6, /**/ 0, 7},   /* keys */
    {246, 0x939AA8, 7, 0, /**/ 243, 0x68707D, /**/ 248, 0xB0B5BE, /**/ 8, 7},   /* dim */
    {240, 0x5F6676, 8, 0, /**/ 248, 0xA2A8B3, /**/ 248, 0xA2A8B3, /**/ 8, 7},   /* faint, borders */
    {238, 0x3A404D, 7, 0, /**/ 253, 0xDCE0E6, /**/ 253, 0xDCE0E6, /**/ 8, 7},   /* cells */
    {237, 0x313744, 8, 4, /**/ 254, 0xE2E7EF, /**/ 254, 0xE2E7EF, /**/ 0, 6},   /* selected */
    {235, 0x252A34, 8, 0, /**/ 255, 0xEEF0F3, /**/ 255, 0xEEF0F3, /**/ 7, 7},   /* panels */
    {231, 0xFFFFFF, 15, 7, /**/ 231, 0xFFFFFF, /**/ 231, 0xFFFFFF, /**/ 15, 7}, /* white */
    {16, 0x14161B, 0, 0, /**/ 16, 0x14161B, /**/ 16, 0x14161B, /**/ 0, 0},     /* black */
    {75, 0x6CB4FF, 12, 4, /**/ 26, 0x0A64D8, /**/ 75, 0x7DBDFF, /**/ 4, 4},     /* read */
    {25, 0x2160C4, 12, 4, /**/ 25, 0x1F5FC2, /**/ 25, 0x2160C4, /**/ 4, 4},
    {114, 0x86D79A, 10, 2, /**/ 28, 0x18803A, /**/ 114, 0x8ED9A2, /**/ 2, 2},   /* written */
    {28, 0x2A8A44, 10, 2, /**/ 28, 0x2A8A44, /**/ 28, 0x2A8A44, /**/ 2, 2},
    {221, 0xFFD166, 11, 3, /**/ 136, 0x946200, /**/ 221, 0xFFD166, /**/ 3, 3},  /* here */
    {178, 0xE8B53E, 11, 3, /**/ 136, 0x946200, /**/ 178, 0xE8B53E, /**/ 3, 3},
    {177, 0xC79DFF, 13, 5, /**/ 97, 0x7A3FD1, /**/ 177, 0xC79DFF, /**/ 5, 5},   /* calls */
    {97, 0x7A55C8, 13, 5, /**/ 97, 0x7A55C8, /**/ 97, 0x7A55C8, /**/ 5, 5},
    {117, 0x7DD3F2, 14, 6, /**/ 31, 0x0B78A0, /**/ 117, 0x7DD3F2, /**/ 6, 6},   /* types */
    {31, 0x177EA6, 14, 6, /**/ 31, 0x177EA6, /**/ 31, 0x177EA6, /**/ 6, 6},
    {209, 0xFF9B5E, 9, 1, /**/ 166, 0xC2480E, /**/ 209, 0xFF9B5E, /**/ 1, 1},   /* pointers */
    {203, 0xFF6B72, 9, 1, /**/ 160, 0xCC2431, /**/ 203, 0xFF6B72, /**/ 1, 1},   /* errors */
    {160, 0xD7373F, 9, 1, /**/ 160, 0xD7373F, /**/ 160, 0xD7373F, /**/ 1, 1},
    {150, 0xB4D98A, 10, 2, /**/ 64, 0x4F7A12, /**/ 150, 0xB4D98A, /**/ 2, 2},   /* strings */
    {180, 0xE6B07C, 3, 3, /**/ 130, 0xA2570F, /**/ 180, 0xE6B07C, /**/ 1, 3},   /* numbers: yellow does not read on white */
    {111, 0x86A8FF, 12, 4, /**/ 25, 0x2457CC, /**/ 111, 0x86A8FF, /**/ 4, 4},   /* keywords */
    {58, 0x3A3421, 11, 3, /**/ 136, 0x946200, /**/ 230, 0xFFF1C2, /**/ 3, 3},   /* the line being run */
    {52, 0x4D1F27, 9, 1, /**/ 160, 0xCC2431, /**/ 224, 0xFFDCDC, /**/ 1, 1},    /* the line that went wrong */
    {213, 0xF48FD0, 13, 5, /**/ 162, 0xB52A7E, /**/ 213, 0xF48FD0, /**/ 5, 5},  /* indices */
    {183, 0xD2B5FF, 13, 5, /**/ 98, 0x7A4FD0, /**/ 183, 0xD2B5FF, /**/ 5, 5},
    {130, 0xB2652B, 3, 3, /**/ 130, 0xB2652B, /**/ 130, 0xB2652B, /**/ 3, 3},   /* states, tasks */
    {125, 0xA83372, 5, 5, /**/ 125, 0xA83372, /**/ 125, 0xA83372, /**/ 5, 5},
    {64, 0x5B8A2F, 2, 2, /**/ 64, 0x5B8A2F, /**/ 64, 0x5B8A2F, /**/ 2, 2},
    {60, 0x5A5E9E, 4, 4, /**/ 60, 0x5A5E9E, /**/ 60, 0x5A5E9E, /**/ 4, 4},
};

static const Shade *shade_of(short index) {
    for (size_t i = 0; i < sizeof SHADES / sizeof SHADES[0]; i++)
        if (SHADES[i].index == index) return &SHADES[i];
    return NULL;
}

/* A colour of the 256 as xterm shows it. */
static unsigned xterm_rgb(int c) {
    static const unsigned BASE[16] = {0x000000, 0xCD0000, 0x00CD00, 0xCDCD00, 0x0000EE, 0xCD00CD, 0x00CDCD, 0xE5E5E5,
                                      0x7F7F7F, 0xFF0000, 0x00FF00, 0xFFFF00, 0x5C5CFF, 0xFF00FF, 0x00FFFF, 0xFFFFFF};
    static const unsigned STEP[6] = {0, 95, 135, 175, 215, 255};
    if (c < 16) return BASE[c < 0 ? 0 : c];
    if (c < 232) {
        c -= 16;
        return STEP[c / 36] << 16 | STEP[c / 6 % 6] << 8 | STEP[c % 6];
    }
    unsigned gray = 8 + 10 * (unsigned)(c - 232);
    return gray << 16 | gray << 8 | gray;
}

/* The nearest of 16 colours; those of the interface are chosen by hand, to
 * remain distinguishable. */
static int color16(short c, bool background, bool raw) {
    const Shade *s = raw ? NULL : shade_of(c);
    if (s) return light ? (background ? s->paper16 : s->ink16) : (background ? s->bg16 : s->fg16);
    if (raw && c >= 0 && c < 16) return c;
    return background ? (light ? 7 : 0) : (light ? 0 : 7);
}

static int append(char *b, int n, size_t size, const char *format, ...) __attribute__((format(printf, 4, 5)));
static int append(char *b, int n, size_t size, const char *format, ...) {
    if (n < 0 || (size_t)n >= size) return n;
    va_list args;
    va_start(args, format);
    int added = vsnprintf(b + n, size - (size_t)n, format, args);
    va_end(args);
    return added < 0 ? n : n + added > (int)size - 1 ? (int)size - 1 : n + added;
}

/* paper: the colour is a background, or the character paints one */
static int append_color(char *b, int n, size_t size, int which, short c, bool paper, bool raw) {
    const Shade *s = raw ? NULL : shade_of(c);
    if (colors == TRUE_COLOR) {
        unsigned rgb = !s ? xterm_rgb(c) : !light ? s->rgb : paper ? s->paper_rgb : s->ink_rgb;
        return append(b, n, size, ";%d;2;%u;%u;%u", which, rgb >> 16, rgb >> 8 & 0xFF, rgb & 0xFF);
    }
    return append(b, n, size, ";%d;5;%d", which, s && light ? (paper ? s->paper : s->ink) : c);
}

int style_code(Style s, char *b, size_t size) {
    int n = append(b, 0, size, "\033[0");
    bool raw = (s.attr & A_RAW) != 0;
    if (colors == 0) { /* bold, and reverse for what stands out */
        bool strong = s.bg >= 0 && s.bg != C_PANEL && s.bg != C_CELL;
        if (s.attr & A_BOLD) n = append(b, n, size, ";1");
        if (s.attr & A_UNDER) n = append(b, n, size, ";4");
        if (strong) n = append(b, n, size, ";7");
        return append(b, n, size, "m");
    }
    if (s.attr & A_BOLD) n = append(b, n, size, ";1");
    if (colors == 16) {
        int bg = s.bg >= 0 ? color16(s.bg, true, raw) : -1;
        int fg = s.fg >= 0 ? color16(s.fg, (s.attr & A_SURFACE) != 0, raw) : -1;
        if (bg >= 0 && (fg == bg || fg == 8 || (bg != 0 && fg > 8))) fg = bg == 3 || bg == 6 || bg == 7 || bg == 2 ? 0 : 15;
        if (fg == 0 && (bg == 1 || bg == 4 || bg == 5)) fg = 15; /* black does not read on a dark colour */
        if (fg >= 0) n = append(b, n, size, ";%d", fg < 8 ? 30 + fg : 82 + fg);
        if (bg >= 0) n = append(b, n, size, ";%d", 40 + bg);
        return append(b, n, size, "m");
    }
    if (s.attr & A_DIM) n = append(b, n, size, ";2");
    if (s.attr & A_ITALIC) n = append(b, n, size, ";3");
    if (s.attr & A_UNDER) n = append(b, n, size, ";4");
    if (s.fg >= 0) n = append_color(b, n, size, 38, s.fg, (s.attr & A_SURFACE) != 0, raw);
    if (s.bg >= 0) n = append_color(b, n, size, 48, s.bg, true, raw);
    return append(b, n, size, "m");
}

static void emit_style(Style s) {
    char b[96];
    out_add(b, (size_t)style_code(s, b, sizeof b));
}

static bool has(const char *text, const char *part) { return text && strstr(text, part) != NULL; }
static bool starts(const char *text, const char *part) { return text && strncmp(text, part, strlen(part)) == 0; }

/* What the terminal can do, from the environment; PSEUDOSCOPE_COLORS
 * (truecolor, 256, 16, 0), PSEUDOSCOPE_GLYPHS (unicode, console, ascii) and
 * PSEUDOSCOPE_THEME (dark, light) decide instead. */
static void detect(void) {
    const char *term = getenv("TERM"), *color = variable("COLORTERM"), *program = variable("TERM_PROGRAM");
    const char *locale = variable("LC_ALL");
    if (!locale) locale = variable("LC_CTYPE");
    if (!locale) locale = variable("LANG");
    bool utf8 = has(locale, "UTF-8") || has(locale, "utf8") || has(locale, "utf-8") || has(locale, "UTF8");
    linux_console = starts(term, "linux");
    bool plain = !term || !*term || starts(term, "vt") || strcmp(term, "dumb") == 0 || starts(term, "ansi");
    alternate = !linux_console && !plain;
    titled = alternate && !starts(term, "eterm");

    colors = 16;
    if (has(term, "256color") || color || has(term, "kitty") || has(term, "alacritty") || has(term, "foot") ||
        has(term, "ghostty") || has(term, "wezterm"))
        colors = 256;
    /* the terminals that take any colour say so, or are known to */
    bool any = (color && (strcmp(color, "truecolor") == 0 || strcmp(color, "24bit") == 0)) || has(term, "-direct") ||
               has(term, "kitty") || has(term, "alacritty") || has(term, "foot") || has(term, "ghostty") ||
               has(term, "wezterm") || variable("WT_SESSION") || variable("KONSOLE_VERSION") ||
               (variable("VTE_VERSION") && atoi(variable("VTE_VERSION")) >= 3600) ||
               (program && (strcmp(program, "iTerm.app") == 0 || strcmp(program, "WezTerm") == 0 ||
                            strcmp(program, "vscode") == 0 || strcmp(program, "ghostty") == 0));
    /* GNU screen, before its version 5, does not pass them on */
    if (any && !(starts(term, "screen") && !variable("TMUX"))) colors = TRUE_COLOR;
    if (linux_console) colors = 16;
    if (plain && !starts(term, "ansi")) colors = 0;
    if (term && strcmp(term, "ansi-m") == 0) colors = 0;
    if (variable("NO_COLOR")) colors = 0;
    ascii = !utf8;
    poor = ascii || linux_console;

    /* COLORFGBG ("15;0", "0;default;15"): the last number is the background */
    const char *fgbg = variable("COLORFGBG");
    if (fgbg) {
        const char *last = strrchr(fgbg, ';');
        last = last ? last + 1 : fgbg;
        if (*last >= '0' && *last <= '9') {
            int bg = atoi(last);
            light = bg == 7 || (bg >= 9 && bg <= 15);
        }
    }
    wishes();
}

/* 1 when the colour of the background, as the terminal says it in answer to
 * ESC ] 11 ; ? ("rgb:ffff/ffff/ffff"), is light; 0 when dark; -1 when the
 * answer cannot be read. */
int background_of(const char *answer) {
    const char *rgb = strstr(answer, "rgb:");
    if (!rgb) {
        rgb = strstr(answer, "rgba:");
        if (!rgb) return -1;
        rgb++;
    }
    rgb += 4;
    double value[3];
    for (int i = 0; i < 3; i++) {
        unsigned v = 0, digits = 0;
        while (digits < 8) {
            char c = rgb[0];
            int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (d < 0) break;
            v = v * 16 + (unsigned)d;
            digits++;
            rgb++;
        }
        if (digits == 0 || digits > 4) return -1;
        value[i] = v / (double)((1u << (4 * digits)) - 1);
        if (i < 2 && *rgb++ != '/') return -1;
    }
    return 0.2126 * value[0] + 0.7152 * value[1] + 0.0722 * value[2] > 0.5;
}

/* Asks the terminal the colour of its background, unless it was said: the
 * answer, and the one to ESC [ c that every terminal gives, come back as
 * input. What else is typed meanwhile is kept for the keys. */
static void keep(int c) {
    if (c >= 0 && pending_count < sizeof pending) pending[pending_count++] = (unsigned char)c;
}

static void ask_background(void) {
    if (variable("PSEUDOSCOPE_THEME") || variable("COLORFGBG") || colors == 0 || !alternate) return;
    out_str("\033]11;?\033\\\033[c");
    out_flush();
    char answer[256];
    for (int waited = 0; waited < 8;) {
        int c = read_terminal(25);
        if (c < 0) {
            waited++;
            continue;
        }
        if (c != 27) {
            keep(c);
            continue;
        }
        int kind = read_terminal(25);
        if (kind != ']' && kind != '[') { /* Esc, or a key that begins with it: typed */
            keep(27);
            keep(kind);
            continue;
        }
        size_t length = 0;
        for (int i = 0; i < 200; i++) { /* the answer, whole */
            c = read_terminal(25);
            if (c < 0 || c == 7 || (c == 27 && kind == ']')) break;
            if (length < sizeof answer - 1) answer[length++] = (char)c;
            if (kind == '[' && c >= 0x40 && c <= 0x7E) break;
        }
        answer[length] = '\0';
        if (kind == ']') {
            if (c == 27) read_terminal(25);
            int found = background_of(answer);
            if (found >= 0) light = found == 1;
        } else if (answer[0] == '?' && length && answer[length - 1] == 'c') {
            return; /* the last answer */
        } else { /* an arrow, or another key of ESC [ */
            keep(27);
            keep('[');
            for (size_t k = 0; k < length; k++) keep((unsigned char)answer[k]);
        }
    }
}

static bool same_style(Style a, Style b) { return a.fg == b.fg && a.bg == b.bg && a.attr == b.attr; }

static bool is_lead(int x, int y) { return x + 1 < width && at(x + 1, y)->ch[0] == '\0' && at(x, y)->ch[0] != '\0'; }

void frame_end(void) {
    if (headless) return;
    Style now = S(-2, -2, 255);
    int cx = -1, cy = -1;
    bool any = false, synchronized = colors >= 256 || colors == TRUE_COLOR;
    char b[32];
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            Cell *c = at(x, y), *p = &prev[y * width + x];
            if (!full_redraw && same_style(c->st, p->st) && strcmp(c->ch, p->ch) == 0) continue;
            if (c->ch[0] == '\0' && !poor) { /* sent with its left half */
                *p = *c;
                continue;
            }
            if (!any) {
                if (synchronized && !poor) out_str("\033[?2026h"); /* one update, where supported */
                any = true;
            }
            if (cx != x || cy != y) {
                snprintf(b, sizeof b, "\033[%d;%dH", y + 1, x + 1);
                out_str(b);
            }
            if (!same_style(c->st, now)) {
                emit_style(c->st);
                now = c->st;
            }
            bool lead = is_lead(x, y);
            out_str(shown(c, lead));
            *p = *c;
            cx = x + (lead && !poor ? 2 : 1);
            cy = y;
        }
    }
    if (any) {
        out_str("\033[0m");
        if (synchronized && !poor) out_str("\033[?2026l");
        out_flush();
    }
    full_redraw = false;
}

void frame_dump(bool styled) {
    for (int y = 0; y < height; y++) {
        Style now = S(-2, -2, 255);
        int last = width;
        if (!styled)
            while (last > 0 && strcmp(at(last - 1, y)->ch, " ") == 0) last--;
        for (int x = 0; x < last; x++) {
            Cell *c = at(x, y);
            if (c->ch[0] == '\0' && !poor) continue;
            if (styled && !same_style(c->st, now)) {
                emit_style(c->st);
                now = c->st;
            }
            out_str(shown(c, is_lead(x, y)));
        }
        out_str(styled ? "\033[0m\n" : "\n");
    }
    out_flush();
}

/* ---- text ---- */

static Style markup_style(char code, Style now, Style base) {
    switch (code) {
        case '0': return base;
        case 'b': now.attr |= A_BOLD; break;
        case 'm': now.fg = C_DIM; break;
        case 'n': now.fg = C_FAINT; break;
        case 'w': now.fg = C_TEXT; break;
        case 'r': now.fg = C_READ; break;
        case 'g': now.fg = C_WRITE; break;
        case 'y': now.fg = C_FOCUS; break;
        case 'c': now.fg = C_CALL; break;
        case 't': now.fg = C_TYPE; break;
        case 'p': now.fg = C_POINTER; break;
        case 'e': now.fg = C_ERROR; break;
        case 'k': now.fg = C_KEYWORD; now.attr |= A_BOLD; break;
        case 's': now.fg = C_STRING; break;
        case 'R': now = S(231, C_READ_BG, A_BOLD); break;
        case 'G': now = S(231, C_WRITE_BG, A_BOLD); break;
        case 'Y': now = S(16, C_FOCUS_BG, A_BOLD); break;
        case 'C': now = S(231, C_CALL_BG, A_BOLD); break;
        case 'T': now = S(231, C_TYPE_BG, A_BOLD); break;
        case 'E': now = S(231, C_ERROR_BG, A_BOLD); break;
        case 'O': now = S(C_DIM, C_SELECT, 0); break;
        case 'K': now = S(16, 250, A_BOLD); break;
        default: break;
    }
    return now;
}

/* The columns of the character at s, and in *bytes its length. */
static int glyph(const char *s, int *bytes) {
    uint32_t c = utf8_decode(s, bytes);
    unsigned char first = (unsigned char)*s;
    if (*bytes == 1 && (first < 32 || first == 127 || first >= 0x80)) return 1; /* shown as one sign */
    return char_columns(c);
}

int text_width(const char *s) {
    int w = 0;
    while (*s) {
        if (*s == '\001') {
            if (!s[1]) break;
            s += 2;
            continue;
        }
        int bytes;
        w += glyph(s, &bytes);
        s += bytes;
    }
    return w;
}

void fit_quiet(bool quiet) { fit_silent = quiet; }

void fit_note(const char *what, int x, int y, int room, int needed, const char *text) {
    if (!fit_log || fit_silent) return;
    fprintf(fit_log, "%s\t%d\t%d\t%d\t%d\t%d\t", what, fit_frame, x, y, room, needed);
    for (const char *s = text; *s; s++) {
        if (*s == '\001') {
            if (s[1]) s++;
            continue;
        }
        fputc(*s == '\n' || *s == '\t' ? ' ' : *s, fit_log);
    }
    fputc('\n', fit_log);
    fflush(fit_log);
}

static int draw_markup(int x, int y, int max, Style base, const char *s) {
    int total = text_width(s);
    bool cut = max >= 0 && total > max;
    if (cut) fit_note("cut", x, y, max, total, s);
    else if (y >= 0 && y < height && total > 0 && x + total > width) fit_note("off", x, y, width - x, total, s);
    int limit = cut ? max - 1 : total, col = 0;
    Style now = base;
    while (*s) {
        if (*s == '\001') {
            if (!s[1]) break;
            now = markup_style(s[1], now, base);
            s += 2;
            continue;
        }
        int n, columns = glyph(s, &n);
        if (col + columns > limit) break;
        col += set_cell(x + col, y, s, n, now, col > 0);
        s += n;
    }
    if (cut && max > 0) col += set_cell(x + col, y, "…", 3, now, false);
    return col;
}

static int word_width(const char *s) {
    int w = 0;
    while (*s && *s != ' ' && *s != '\n') {
        if (*s == '\001') {
            if (!s[1]) break;
            s += 2;
            continue;
        }
        int bytes;
        w += glyph(s, &bytes);
        s += bytes;
    }
    return w;
}

/* A mark at the beginning goes on what is already on the left: the views put
 * the characters of a line one at a time. */
int put_text(int x, int y, Style st, const char *s) {
    int start = x;
    while (*s) {
        int n = char_bytes(s);
        x += set_cell(x, y, s, n, st, true);
        s += n;
    }
    return x - start;
}

#define FORMAT(buffer)                                                                             \
    char buffer[4096];                                                                             \
    va_list args;                                                                                  \
    va_start(args, format);                                                                        \
    vsnprintf(buffer, sizeof buffer, format, args);                                                \
    va_end(args)

int print_at(int x, int y, int max, Style base, const char *format, ...) {
    FORMAT(text);
    return draw_markup(x, y, max, base, text);
}

int print_centered(int x, int y, int w, Style base, const char *format, ...) {
    FORMAT(text);
    int used = text_width(text);
    if (used < w) x += (w - used) / 2;
    return draw_markup(x, y, w, base, text);
}

/* Lays text out in lines of w columns, breaking between words; draws the
 * first max_lines of them when draw, and gives how many it needs. */
static int wrap(int x, int y, int w, int max_lines, Style base, const char *text, bool draw) {
    Style now = base;
    int line = 0, col = 0;
    bool lost = false;
    if (w <= 0) return 0;
    for (const char *s = text; *s;) {
        if (*s == '\001') {
            if (!s[1]) break;
            now = markup_style(s[1], now, base);
            s += 2;
            continue;
        }
        if (*s == '\n') {
            line++;
            col = 0;
            s++;
            continue;
        }
        if (*s == ' ' && col > 0) {
            int next = word_width(s + 1);
            if (col + 1 + next > w && next <= w) {
                line++;
                col = 0;
                s++;
                continue;
            }
        }
        int n, columns = glyph(s, &n);
        if (col + columns > w && col > 0) {
            line++;
            col = 0;
            if (*s == ' ') {
                s++;
                continue;
            }
        }
        if (line < max_lines && draw) col += set_cell(x + col, y + line, s, n, now, col > 0);
        else {
            lost |= draw;
            col += columns;
        }
        s += n;
    }
    if (lost) fit_note("lost", x, y, w * max_lines, text_width(text), text);
    return line + 1;
}

int print_wrapped(int x, int y, int w, int max_lines, Style base, const char *format, ...) {
    FORMAT(text);
    if (w <= 0) return 0;
    int lines = wrap(x, y, w, max_lines, base, text, true);
    return lines < max_lines ? lines : max_lines;
}

int text_lines(int w, const char *markup) { return wrap(0, 0, w, 0, S_TEXT, markup, false); }

/* ---- shapes ---- */

void fill(int x, int y, int w, int h, Style st) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) set_cell(x + i, y + j, " ", 1, st, false);
}

void hline(int x, int y, int w, Style st, const char *glyph_text) {
    for (int i = 0; i < w; i++) set_cell(x + i, y, glyph_text, char_bytes(glyph_text), st, false);
}

void vline(int x, int y, int h, Style st, const char *glyph_text) {
    for (int i = 0; i < h; i++) set_cell(x, y + i, glyph_text, char_bytes(glyph_text), st, false);
}

void draw_box(int x, int y, int w, int h, short color, const char *title) {
    if (w < 2 || h < 2) return;
    Style st = S(color, C_DEFAULT, 0);
    put_text(x, y, st, "╭");
    hline(x + 1, y, w - 2, st, "─");
    put_text(x + w - 1, y, st, "╮");
    vline(x, y + 1, h - 2, st, "│");
    vline(x + w - 1, y + 1, h - 2, st, "│");
    put_text(x, y + h - 1, st, "╰");
    hline(x + 1, y + h - 1, w - 2, st, "─");
    put_text(x + w - 1, y + h - 1, st, "╯");
    if (title && *title) print_at(x + 2, y, w - 4, S(C_TEXT, C_DEFAULT, A_BOLD), " %s ", title);
}

void draw_pill(int x, int y, int w, const char *text, bool on, short background) {
    short bg = on ? background : C_PANEL;
    Style inner = on ? S(16, bg, A_BOLD) : S(C_DIM, bg, 0);
    if (w < 3) return;
    put_text(x, y, S(bg, C_DEFAULT, A_SURFACE), "▐");
    fill(x + 1, y, w - 2, 1, inner);
    print_centered(x + 1, y, w - 2, inner, "%s", text);
    put_text(x + w - 1, y, S(bg, C_DEFAULT, A_SURFACE), "▌");
}

void draw_scrollbar(int x, int y, int h, int first, int shown_count, int total) {
    if (total <= shown_count || h < 2) return;
    int size = h * shown_count / total;
    if (size < 1) size = 1;
    int at_row = (h - size) * first / (total - shown_count);
    for (int i = 0; i < h; i++)
        if (i >= at_row && i < at_row + size) put_text(x, y + i, S(C_DIM, C_DEFAULT, 0), "┃");
}
