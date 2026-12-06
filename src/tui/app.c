#include "ui.h"

#include "pseudoscope/ui.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>


long long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

/* ---- help ---- */

typedef struct {
    const char *key, *text; /* in English: said in the language chosen when shown */
} Help;

static int help_column(const Help *rows, int count, int x, int y, int w) {
    for (int i = 0; i < count; i++) {
        if (!rows[i].key) {
            print_at(x, y + i, w, S_BOLD, "%s", tr(rows[i].text));
            continue;
        }
        print_at(x, y + i, 8, S(C_FOCUS, C_DEFAULT, A_BOLD), "%s", tr(rows[i].key));
        print_at(x + 9, y + i, w - 9, S_TEXT, "%s", tr(rows[i].text));
    }
    return y + count;
}

static void draw_help(const App *app) {
    int w = screen_width(), h = screen_height(), half = w / 2;
    draw_header(T("Help"), NULL, 0, 0, 0);
    draw_box(0, 2, half, h - 4, C_BORDER, T("Keys"));
    static const Help RUN[] = {
        {"→ ←", N_("one step forward, one back")},
        {N_("Space"), N_("plays / pauses")},
        {"↑ ↓", N_("faster, slower")},
        {"n", N_("steps over the call")},
        {"u", N_("out of the subprogram")},
        {"g", N_("to the end (or to ●)")},
        {"0", N_("starts again")},
        {"b", N_("breakpoint ● on the line")},
        {N_("Enter"), N_("more detail")},
        {"Esc", N_("less detail")},
        {"1 … 5", N_("straight to a level")},
        {"Tab", N_("other view or variable")},
        {"m", N_("other component (States)")},
        {"f", N_("code or activity diagram")},
        {"v", N_("arrays as cells or bars")},
        {"o", N_("what was printed")},
        {"d", N_("what was drawn")},
        {"c", N_("the whole story")},
        {"x", N_("back to exploring")},
        {"q", N_("quit")},
    };
    static const Help EXPLORE[] = {
        {"↑ ↓", N_("move")},
        {N_("Enter"), N_("more detail")},
        {"Esc", N_("less detail")},
        {"r", N_("run, or try")},
        {"t", N_("all the tests")},
        {"E", N_("open in the editor")},
        {"q", N_("quit")},
        {NULL, ""},
        {NULL, N_("Levels: the deeper, the more")},
        {N_("Map"), N_("what the program contains")},
        {N_("Code"), N_("how it is written")},
        {"C", N_("how it becomes C, in memory")},
        {"T", N_("in another language")},
    };
    if (app->view == VIEW_RUN) help_column(RUN, sizeof RUN / sizeof RUN[0], 2, 3, half - 4);
    else help_column(EXPLORE, sizeof EXPLORE / sizeof EXPLORE[0], 2, 3, half - 4);

    draw_box(half, 2, w - half, h - 4, C_BORDER, T("Colours"));
    static const struct {
        const char *chip, *text;
    } COLORS[] = {
        {M_CHIP_READ " 5 ", N_("being read")},
        {M_CHIP_WRITE " 5 ", N_("just written, result")},
        {M_CHIP_FOCUS " 5 ", N_("where we are")},
        {M_CALL M_BOLD "sort", N_("procedures and functions")},
        {M_TYPE M_BOLD "Node", N_("types and records")},
        {M_POINTER M_BOLD "─▶ ", N_("pointers")},
        {M_CHIP_ERROR " ✗ ", N_("error, false")},
        {M_FAINT " · ", N_("no value yet")},
    };
    for (size_t i = 0; i < sizeof COLORS / sizeof COLORS[0]; i++) {
        print_at(half + 3, 4 + (int)i, 8, S_TEXT, "%s", COLORS[i].chip);
        print_at(half + 12, 4 + (int)i, w - half - 14, S_TEXT, "%s", tr(COLORS[i].text));
    }
    if (app->view == VIEW_RUN && h > 22) {
        static const Help LEVELS[] = {
            {NULL, N_("Level: what you see, and the step")},
            {"1", N_("System: a message")},
            {"2", N_("Program: a call")},
            {"3", N_("Function: a statement")},
            {"4", N_("Statement: a piece of it")},
            {"5", N_("Memory: a read or a write")},
        };
        help_column(LEVELS, 6, half + 3, 14, w - half - 5);
    }
    const Hint hints[] = {{T("any key"), T("close")}};
    draw_footer(hints, 1);
}

/* ---- main loop ---- */

/* What is missing, and how much: the side that is too short in red. */
static void draw_too_small(int w, int h) {
    char needed[120];
    snprintf(needed, sizeof needed, T("at least %dx%d characters are needed (now %dx%d)"), MIN_WIDTH, MIN_HEIGHT, w, h);
    const char *wide = w < MIN_WIDTH ? M_ERROR M_BOLD : M_WRITE M_BOLD, *tall = h < MIN_HEIGHT ? M_ERROR M_BOLD : M_WRITE M_BOLD;
    int card = text_width(needed) + 6;
    if (card <= w && h >= 7) { /* a card, in the middle */
        int top = (h - 7) / 2;
        draw_box((w - card) / 2, top, card, 7, C_FOCUS, NULL);
        print_centered(0, top + 1, w, S(C_FOCUS, C_DEFAULT, A_BOLD), "%s", T("Window too small"));
        print_centered(0, top + 3, w, S_DIM, "%s", needed);
        print_centered(0, top + 5, w, S_TEXT, "%s%d" M_RESET M_DIM " × " M_RESET "%s%d", wide, w, tall, h);
        return;
    }
    /* as much as there is room for, the size first */
    int top = h > 4 ? (h - 4) / 2 : 0;
    print_centered(0, top, w, S_TEXT, "%s%d" M_RESET M_DIM " × " M_RESET "%s%d", wide, w, tall, h);
    if (h > 1) print_centered(0, top + 1, w, S(C_FOCUS, C_DEFAULT, A_BOLD), "%s", T("Window too small"));
    if (h > 2) print_wrapped(0, top + 2, w, h - top - 2 < 2 ? h - top - 2 : 2, S_DIM, "%s", needed);
}

/* "Pseudoscope · fib.pscope": the window says what is open in it. */
static void name_window(const App *app) {
    const char *path = app->doc && app->view != VIEW_FILES ? app->doc->path : app->files.directory;
    if (!path) path = "";
    size_t n = strlen(path);
    while (n > 1 && path[n - 1] == '/') n--;
    size_t start = n;
    while (start > 0 && path[start - 1] != '/') start--;
    char title[300];
    if (n - start == 0) snprintf(title, sizeof title, "Pseudoscope");
    else snprintf(title, sizeof title, "Pseudoscope · %.*s", (int)(n - start), path + start);
    screen_title(title);
}

static void draw(App *app) {
    frame_begin();
    int w = screen_width(), h = screen_height();
    if (w < MIN_WIDTH || h < MIN_HEIGHT) {
        draw_too_small(w, h);
    } else if (app->overlay == OVERLAY_HELP) {
        draw_help(app);
    } else {
        switch (app->view) {
            case VIEW_FILES: files_draw(app); break;
            case VIEW_EXPLORE: explore_draw(app); break;
            case VIEW_TRIAL: trial_draw(app); break;
            case VIEW_RUN: run_draw(app); break;
            case VIEW_TESTS: tests_draw(app); break;
            case VIEW_UML: uml_draw(app); break;
        }
        if (app->notice[0])
            print_centered(0, 1, w, S(C_FOCUS, C_DEFAULT, A_BOLD), " %s ", app->notice);
    }
    frame_end();
    name_window(app);
}

static void edit(App *app) {
    const char *editor = getenv("VISUAL");
    if (!editor || !*editor) editor = getenv("EDITOR");
    if (!editor || !*editor) editor = "vi";
    if (app->headless || !app->doc) return;
    screen_suspend();
    pid_t pid = fork();
    if (pid == 0) { /* EDITOR may hold arguments: let the shell split it */
        char command[512];
        snprintf(command, sizeof command, "%s \"$1\"", editor);
        execl("/bin/sh", "sh", "-c", command, "sh", app->doc->path, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) waitpid(pid, NULL, 0);
    screen_resume();
    explore_reload(app);
}

static void handle(App *app, int key) {
    if (key == K_NONE) return;
    app->notice[0] = '\0';
    if (key == 3) {
        app->quit = true;
    } else if (app->overlay == OVERLAY_HELP) {
        app->overlay = OVERLAY_NONE;
    } else if (key == '?' && app->view != VIEW_TRIAL && !(app->view == VIEW_RUN && vm_status(app->run.vm) == VM_NEEDS_INPUT)) {
        app->overlay = OVERLAY_HELP;
    } else if (key == 'E' && (app->view == VIEW_EXPLORE || app->view == VIEW_UML)) {
        edit(app);
    } else if (key == 'T' && (app->view == VIEW_EXPLORE || (app->view == VIEW_RUN && vm_status(app->run.vm) != VM_NEEDS_INPUT))) {
        app->target = (Lang)((app->target + 1) % LANG_COUNT); /* another language */
        app->run.c_function = NULL;
        snprintf(app->notice, sizeof app->notice, "%s %s", T("Translation to"), lang_name(app->target));
    } else {
        switch (app->view) {
            case VIEW_FILES: files_key(app, key); break;
            case VIEW_EXPLORE: explore_key(app, key); break;
            case VIEW_TRIAL: trial_key(app, key); break;
            case VIEW_RUN: run_key(app, key); break;
            case VIEW_TESTS: tests_key(app, key); break;
            case VIEW_UML: uml_key(app, key); break;
        }
    }
}

/* "<down><enter>r": keys for a run without a terminal. */
static int next_key(const char **text) {
    static const struct {
        const char *name;
        int key;
    } NAMES[] = {{"up", K_UP}, {"down", K_DOWN}, {"left", K_LEFT}, {"right", K_RIGHT}, {"enter", K_ENTER},
                 {"esc", K_ESC}, {"tab", K_TAB}, {"space", ' '}, {"back", K_BACKSPACE}, {"home", K_HOME},
                 {"end", K_END}, {"pgup", K_PAGE_UP}, {"pgdn", K_PAGE_DOWN}, {"eof", 4}};
    if (**text == '<') {
        const char *close = strchr(*text, '>');
        for (size_t i = 0; close && i < sizeof NAMES / sizeof NAMES[0]; i++) {
            size_t n = strlen(NAMES[i].name);
            if ((size_t)(close - *text - 1) == n && strncmp(*text + 1, NAMES[i].name, n) == 0) {
                *text = close + 1;
                return NAMES[i].key;
            }
        }
    }
    return (unsigned char)*(*text)++;
}

static void open_path(App *app, const char *path) {
    struct stat st;
    if (stat(path, &st) == 0 && (S_ISDIR(st.st_mode) || is_document_path(path))) files_open(app, path);
    else explore_open(app, path);
}

int run_ui(const UiOptions *options) {
    App app = {.config = options->config, .headless = options->keys != NULL, .target = (Lang)options->target};
    struct stat st;
    char file[1024];
    block_number(options->path, file, sizeof file); /* "notes.md#2": the second program in the notes */
    /* what cannot be read is said here, before the screen changes */
    if (stat(file, &st) != 0 || access(file, S_ISDIR(st.st_mode) ? R_OK | X_OK : R_OK) != 0) {
        fprintf(stderr, T("pseudoscope: cannot open '%s': %s\n"), options->path, strerror(errno));
        return 3;
    }
    srand(app.headless ? 1u : (unsigned)time(NULL));
    if (app.headless) {
        screen_open_headless(options->width, options->height);
    } else if (!screen_open()) {
        fputs(T("pseudoscope: the interface needs a terminal\n"), stderr);
        return 2;
    }
    open_path(&app, options->path);
    if (!app.doc && !app.files.directory) { /* read, and still not understood: a folder that went, a device */
        screen_close();
        fprintf(stderr, T("pseudoscope: cannot open '%s': %s\n"), options->path, app.notice[0] ? app.notice : strerror(EIO));
        return 3;
    }

    if (app.headless) {
        const char *keys = options->keys;
        draw(&app);
        while (*keys && !app.quit) {
            handle(&app, next_key(&keys));
            run_tick(&app);
            draw(&app);
        }
        frame_dump(options->colors);
    } else {
        while (!app.quit && !screen_should_quit()) {
            int wait = run_tick(&app);
            draw(&app);
            handle(&app, screen_key(wait));
            if (app.doc && (app.view == VIEW_EXPLORE || app.view == VIEW_UML) && document_changed(app.doc)) explore_reload(&app);
            if (app.view == VIEW_FILES) files_watch(&app);
        }
    }
    run_close(&app);
    trial_close(&app);
    tests_close(&app);
    files_close(&app);
    document_free(app.doc);
    screen_close();
    return 0;
}
