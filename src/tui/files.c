#include "ui.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>


/* The way up first, then the folders, then the files: in the order of people,
 * "lesson 2" before "lesson 10". */
static int compare_entries(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    bool up_x = strcmp(x->name, "..") == 0, up_y = strcmp(y->name, "..") == 0;
    if (up_x != up_y) return up_x ? -1 : 1;
    if (x->directory != y->directory) return x->directory ? -1 : 1;
    /* the name first, then what it is: "zeta.pscope" before "zeta 2.pscope" */
    const char *dot_x = x->directory ? NULL : strrchr(x->name, '.'), *dot_y = y->directory ? NULL : strrchr(y->name, '.');
    size_t m = dot_x && dot_x != x->name ? (size_t)(dot_x - x->name) : strlen(x->name);
    size_t n = dot_y && dot_y != y->name ? (size_t)(dot_y - y->name) : strlen(y->name);
    char *stem_x = strndup(x->name, m), *stem_y = strndup(y->name, n);
    if (!stem_x || !stem_y) abort();
    int c = natural_compare(stem_x, stem_y);
    free(stem_x);
    free(stem_y);
    return c ? c : natural_compare(x->name, y->name);
}

/* The entry called name, or -1. */
static int entry_named(const Files *f, const char *name) {
    for (int i = 0; i < f->count; i++)
        if (strcmp(f->entries[i].name, name) == 0) return i;
    return -1;
}

/* "b" of "/a/b"; a slash at the end does not count, and "/" is itself. */
static const char *last_part(const char *path) {
    size_t n = strlen(path);
    while (n > 1 && path[n - 1] == '/') n--;
    size_t start = n;
    while (start > 0 && path[start - 1] != '/') start--;
    return start == n ? path : path + start;
}

/* Programs, diagrams and documents: by their name; by how they begin, when
 * the name has no extension. */
static FileKind kind_of_file(const char *path) {
    const char *slash = strrchr(path, '/');
    FileKind kind = file_kind(path, NULL);
    if (kind != FILE_OTHER || strchr(slash ? slash : path, '.')) return kind;
    char start[4096] = "";
    FILE *file = fopen(path, "rb");
    if (!file) return FILE_OTHER;
    size_t n = fread(start, 1, sizeof start - 1, file);
    fclose(file);
    start[n] = '\0';
    if (memchr(start, '\0', n)) return FILE_OTHER; /* not a text */
    return file_kind(path, start);
}

static char *join(const char *directory, const char *name) {
    size_t n = strlen(directory) + strlen(name) + 2;
    char *path = malloc(n);
    if (!path) abort();
    bool slash = directory[strlen(directory) - 1] == '/';
    snprintf(path, n, "%s%s%s", directory, slash ? "" : "/", name);
    return path;
}

static char *target_of(const Files *f, int index) {
    const Entry *e = &f->entries[index];
    return e->target ? strdup(e->target) : join(f->directory, e->name);
}

static void clear(Files *f) {
    for (int i = 0; i < f->count; i++) {
        free(f->entries[i].name);
        free(f->entries[i].target);
    }
    free(f->entries);
    f->entries = NULL;
    f->count = f->selected = f->top = 0;
}

static void forget_preview(Files *f) {
    document_free(f->preview);
    free(f->preview_path);
    f->preview = NULL;
    f->preview_path = NULL;
}

static void update_preview(App *app) {
    Files *f = &app->files;
    if (f->count == 0 || f->entries[f->selected].directory) {
        forget_preview(f);
        return;
    }
    char *path = target_of(f, f->selected);
    if (f->preview && f->preview_path && strcmp(path, f->preview_path) == 0) {
        free(path);
        return;
    }
    forget_preview(f);
    f->preview = document_load(path, &app->config);
    f->preview_path = path;
}

static void add_entry(Files *f, int *capacity, Entry entry) {
    if (f->count == *capacity) {
        *capacity = *capacity ? *capacity * 2 : 64;
        f->entries = realloc(f->entries, (size_t)*capacity * sizeof(Entry));
        if (!f->entries) abort();
    }
    f->entries[f->count++] = entry;
}

/* A document is opened like a folder: of what it holds. */
static bool open_document(App *app, char *real) {
    Files *f = &app->files;
    Document *doc = document_load(real, &app->config);
    if (!doc) return false;
    Arena arena = {0};
    Source whole = {real, doc->text.data, doc->text.length, NULL};
    Blocks *blocks = blocks_read(&whole, &arena);
    clear(f);
    free(f->directory);
    f->directory = real;
    int capacity = 0;
    char *parent = strdup(real), *slash = strrchr(parent, '/');
    if (slash) *(slash == parent ? slash + 1 : slash) = '\0';
    add_entry(f, &capacity, (Entry){strdup(".."), true, parent});
    char name[300];
    snprintf(name, sizeof name, "%s#outline", real);
    add_entry(f, &capacity, (Entry){strdup(T("≡ outline")), false, strdup(name)});
    for (int i = 0; i < blocks->count; i++) {
        const DocBlock *b = &blocks->items[i];
        char label[200], target[1100];
        snprintf(label, sizeof label, "%d  %s%s%.80s", i + 1, b->language, b->title ? "  " : "", b->title ? b->title : "");
        snprintf(target, sizeof target, "%s#%d", real, i + 1);
        add_entry(f, &capacity, (Entry){strdup(label), false, strdup(target)});
    }
    f->selected = blocks->count ? 2 : 1;
    struct stat file;
    f->seen = stat(real, &file) == 0 ? file.st_mtim : (struct timespec){0, 0};
    arena_free(&arena);
    document_free(doc);
    app->view = VIEW_FILES;
    update_preview(app);
    return true;
}

/* Back to where a document was chosen from, with the document chosen. */
void files_back(App *app, const char *path) {
    char file[1024];
    int number = block_number(path, file, sizeof file);
    size_t n = strlen(path);
    bool outline = n > 8 && strcmp(path + n - 8, "#outline") == 0;
    if (outline) snprintf(file, sizeof file, "%.*s", (int)(n - 8), path);
    Files *f = &app->files;
    if (number || outline) {
        files_open(app, file);
        if (f->count > 1 && strcmp(f->directory ? f->directory : "", file) != 0) return;
        int chosen = outline ? 1 : number + 1; /* after the way up and the outline */
        if (chosen < f->count && app->view == VIEW_FILES) {
            f->selected = chosen;
            files_key(app, K_NONE);
        }
        return;
    }
    char name[1024];
    snprintf(name, sizeof name, "%s", last_part(file));
    char *slash = strrchr(file, '/');
    if (slash) *(slash == file ? slash + 1 : slash) = '\0';
    files_open(app, slash ? file : ".");
    int chosen = entry_named(f, name);
    if (chosen >= 0 && app->view == VIEW_FILES) {
        f->selected = chosen;
        files_key(app, K_NONE);
    }
}

void files_open(App *app, const char *directory) {
    Files *f = &app->files;
    char *real = realpath(directory, NULL);
    if (!real) {
        snprintf(app->notice, sizeof app->notice, T("Cannot open %s"), directory);
        return;
    }
    if (is_document_path(real) && open_document(app, real)) return;
    DIR *dir = opendir(real);
    if (!dir) {
        snprintf(app->notice, sizeof app->notice, T("Cannot open %s"), real);
        free(real);
        return;
    }
    clear(f);
    free(f->directory);
    f->directory = real;
    int capacity = 0;
    if (strcmp(real, "/") != 0) {
        f->entries = malloc(64 * sizeof(Entry));
        if (!f->entries) abort();
        capacity = 64;
        f->entries[f->count++] = (Entry){strdup(".."), true, NULL};
    }
    struct dirent *e;
    while ((e = readdir(dir))) {
        if (e->d_name[0] == '.') continue;
        struct stat st;
        char *path = join(real, e->d_name);
        bool ok = stat(path, &st) == 0, directory_entry = ok && S_ISDIR(st.st_mode);
        free(path);
        if (ok && !directory_entry) {
            char *full = join(real, e->d_name);
            ok = S_ISREG(st.st_mode) && kind_of_file(full) != FILE_OTHER;
            free(full);
        }
        if (!ok) continue;
        add_entry(f, &capacity, (Entry){strdup(e->d_name), directory_entry, NULL});
    }
    closedir(dir);
    if (f->count) qsort(f->entries, (size_t)f->count, sizeof(Entry), compare_entries);
    struct stat folder;
    f->seen = stat(real, &folder) == 0 ? folder.st_mtim : (struct timespec){0, 0};
    for (int i = 0; i < f->count; i++) {
        if (!f->entries[i].directory) { /* start from the first program */
            f->selected = i;
            break;
        }
    }
    app->view = VIEW_FILES;
    update_preview(app);
}

static const char *kind_of(const Document *doc) {
    if (doc->uml) return uml_kind_name(doc->uml);
    if (doc->written_as) return doc->written_as;
    switch (doc->config.dialect) {
        case DIALECT_PSEINT: return "PSeInt";
        case DIALECT_VISUALG: return "VisuAlg";
        case DIALECT_PORTUGOL: return "Portugol";
        case DIALECT_CAMBRIDGE: return "Cambridge";
        default: return "P-like";
    }
}

static void draw_preview(const Document *doc, int x, int y, int w, int h) {
    print_at(x + w - 24, y + 1, 24, S(C_TYPE, C_DEFAULT, A_BOLD), "%24s", kind_of(doc));
    int functions = 0, records = 0;
    for (int i = 0; i < doc->item_count; i++) {
        functions += doc->items[i].kind == ITEM_FUNCTION;
        records += doc->items[i].kind == ITEM_RECORD;
    }
    if (doc->uml) print_at(x, y, w, S_DIM, "%s", doc->uml->title ? doc->uml->title : "");
    else {
        char subprograms[40], kept[40], lines[40];
        snprintf(subprograms, sizeof subprograms, TN("%d subprogram", "%d subprograms", functions), functions);
        snprintf(kept, sizeof kept, TN("%d record", "%d records", records), records);
        snprintf(lines, sizeof lines, TN("%d line", "%d lines", doc->line_count), doc->line_count);
        print_at(x, y, w, S_TEXT, M_CALL "ƒ" M_RESET " %s   " M_TYPE "▦" M_RESET " %s   " M_DIM "%s", subprograms, kept, lines);
    }
    int errors = 0;
    for (int i = 0; i < doc->message_count; i++) errors += !doc->messages[i].warning;
    char found[40];
    if (errors) {
        snprintf(found, sizeof found, TN("%d error", "%d errors", errors), errors);
        print_at(x, y + 1, w, S_TEXT, M_ERROR "✗ %s", found);
    } else if (doc->message_count) {
        snprintf(found, sizeof found, TN("%d warning", "%d warnings", doc->message_count), doc->message_count);
        print_at(x, y + 1, w, S_TEXT, M_FOCUS "⚠ %s", found);
    }
    else print_at(x, y + 1, w, S_TEXT, M_WRITE "✓ %s", T("no errors"));
    hline(x, y + 2, w, S_FAINT, "┄");
    CodeView view = {.doc = doc, .first = doc->top_line, .last = doc->line_count, .top = doc->top_line};
    draw_code(x - 1, y + 3, w, h - 3, &view);
}

/* What a folder without programs can become: what is opened, and a first
 * program. What says least gives way first, when the window is short. */
static void draw_welcome(int x, int y, int w, int h) {
    static const char *const FIRST[] = {
        M_KEYWORD "procedure" M_RESET " " M_CALL M_BOLD "main" M_RESET "()",
        M_KEYWORD "begin",
        "    " M_CALL M_BOLD "print" M_RESET "(" M_STRING "\"Hello!\"" M_RESET ")",
        M_KEYWORD "end" M_RESET " " M_CALL M_BOLD "main",
    };
    const int code = (int)(sizeof FIRST / sizeof FIRST[0]);
    const char *what = T("Pseudoscope opens programs in pseudocode, diagrams and the documents that hold them.");
    const char *which = T("Programs end in .pscope, or are those of PSeInt, VisuAlg, Portugol, Cambridge and Cormen's book; "
                          "diagrams are PlantUML, Mermaid and Graphviz; documents are Markdown and LaTeX.");
    const char *first = T("A first program, in hello.pscope:");
    const char *then = T("Save it here, and it appears on the left. ← goes up a folder.");
    int a = text_lines(w, what), b = text_lines(w, which), c = text_lines(w, first), d = text_lines(w, then);
    int example = c + 1 + code + 1 + d; /* the heading, the program, what to do with it */
    bool formats = a + 1 + b + 1 + example <= h;
    if (a + 1 + example > h) { /* only the program */
        a = 0;
        if (example > h) return;
    }
    int row = y;
    if (a) row += print_wrapped(x, row, w, a, S_TEXT, "%s", what) + 1;
    if (formats) row += print_wrapped(x, row, w, b, S_DIM, "%s", which) + 1;
    row += print_wrapped(x, row, w, c, S_TEXT, M_BOLD "%s", first) + 1;
    for (int i = 0; i < code; i++) print_at(x + 4, row++, w - 4, S_TEXT, "%s", FIRST[i]);
    row++;
    print_wrapped(x, row, w, d, S_DIM, "%s", then);
}

void files_draw(App *app) {
    Files *f = &app->files;
    int w = screen_width(), h = screen_height();
    const char *home = getenv("HOME"), *where = f->directory ? f->directory : "";
    size_t n = home && home[0] && home[1] ? strlen(home) : 0;
    char place[600];
    bool inside = n && strncmp(where, home, n) == 0 && (where[n] == '/' || where[n] == '\0');
    snprintf(place, sizeof place, "%s%s", inside ? "~" : "", inside ? where + n : where);
    draw_header(place, NULL, 0, 0, 0);
    int list = w / 3 < 26 ? 26 : w / 3, rows = h - 5;
    draw_box(0, 2, list, h - 4, C_READ, T("Files"));
    f->top = scroll_to(f->top, f->selected, 0, f->count - 1, rows - 1);
    if (f->count > rows - 1) { /* where we are in a long list */
        draw_scrollbar(list - 1, 3, rows - 1, f->top, rows - 1, f->count);
        char position[32];
        snprintf(position, sizeof position, " %d/%d ", f->selected + 1, f->count);
        print_at(list - 2 - text_width(position), h - 3, -1, S_DIM, "%s", position);
    }
    for (int i = 0; i < rows - 1 && f->top + i < f->count; i++) {
        const Entry *e = &f->entries[f->top + i];
        draw_table_row(1, 3 + i, list - 2, f->top + i == f->selected, "%s%s%s",
                       e->directory ? M_FOCUS "▪ " M_RESET : is_document_path(e->name) ? M_CALL "▤ " M_RESET
                       : is_uml_path(e->name) ? M_TYPE "▣ " M_RESET : M_READ "◆ " M_RESET, e->name,
                       e->directory ? "/" : "");
    }
    bool any = false;
    for (int i = 0; i < f->count; i++) any |= !f->entries[i].directory;
    if (!any)
        print_wrapped(3, 4 + f->count, list - 5, 3, S_DIM, "%s",
                      T("No programs or diagrams in this folder."));
    draw_box(list, 2, w - list, h - 4, C_BORDER, f->preview ? T("Preview") : !any ? T("Getting started") : NULL);
    if (f->preview) draw_preview(f->preview, list + 2, 3, w - list - 4, h - 6);
    else if (!any) draw_welcome(list + 3, 4, w - list - 6, h - 7);
    const Hint hints[] = {{"↑↓", T("choose")}, {T("Enter"), T("open")},
                          {"←", T("parent folder")}, {"?", T("help")},
                          {"q", T("quit")}};
    draw_footer(hints, 5);
}

void files_key(App *app, int key) {
    Files *f = &app->files;
    switch (key) {
        case K_UP: case 'k': if (f->selected > 0) f->selected--; break;
        case K_DOWN: case 'j': if (f->selected < f->count - 1) f->selected++; break;
        case K_PAGE_UP: f->selected = f->selected > 10 ? f->selected - 10 : 0; break;
        case K_PAGE_DOWN: f->selected = f->selected + 10 < f->count ? f->selected + 10 : f->count - 1; break;
        case K_HOME: f->selected = 0; break;
        case K_END: f->selected = f->count - 1; break;
        case K_LEFT: case K_BACKSPACE: case 'h': {
            if (f->directory && strcmp(f->directory, "/") == 0) return; /* nothing is above */
            char *path = f->count && f->entries[0].target ? strdup(f->entries[0].target) : join(f->directory, "..");
            char *came_from = strdup(f->directory ? last_part(f->directory) : "");
            files_open(app, path);
            int chosen = entry_named(f, came_from); /* where we were is where we are, one level up */
            if (chosen >= 0 && app->view == VIEW_FILES) {
                f->selected = chosen;
                update_preview(app);
            }
            free(came_from);
            free(path);
            return;
        }
        case K_ENTER: case K_RIGHT: case 'l': {
            if (f->count == 0) return;
            char *path = target_of(f, f->selected);
            if (f->entries[f->selected].directory || (is_document_path(path) && !strchr(path, '#'))) files_open(app, path);
            else explore_open(app, path);
            free(path);
            return;
        }
        case 'q': app->quit = true; return;
        case K_NONE: break; /* only the preview */
        default: return;
    }
    if (f->selected < 0) f->selected = 0;
    update_preview(app);
}

void files_watch(App *app) {
    Files *f = &app->files;
    struct stat st;
    if (!f->directory || stat(f->directory, &st) != 0) return;
    if (st.st_mtim.tv_sec == f->seen.tv_sec && st.st_mtim.tv_nsec == f->seen.tv_nsec) {
        if (f->preview && document_changed(f->preview)) { /* the file chosen was saved */
            forget_preview(f);
            update_preview(app);
        }
        return;
    }
    char *directory = strdup(f->directory), *name = f->count ? strdup(f->entries[f->selected].name) : NULL;
    int selected = f->selected, top = f->top;
    files_open(app, directory);
    if (app->view == VIEW_FILES && f->count) { /* what was chosen stays chosen, if it is still there */
        int chosen = name ? entry_named(f, name) : -1;
        f->selected = chosen >= 0 ? chosen : selected < f->count ? selected : f->count - 1;
        f->top = top;
        update_preview(app);
    }
    free(name);
    free(directory);
}

void files_close(App *app) {
    clear(&app->files);
    forget_preview(&app->files);
    free(app->files.directory);
    app->files.directory = NULL;
}
