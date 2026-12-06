#ifndef PSEUDOSCOPE_DIAG_H
#define PSEUDOSCOPE_DIAG_H

#include "pseudoscope/i18n.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

typedef struct {
    int line;   /* 1-based; 0 means "no position" */
    int column; /* 1-based, in bytes */
} Loc;

typedef struct {
    const char *name;
    const char *text; /* NUL-terminated */
    size_t length;
    const char *shown; /* what the writer wrote, line for line, when the text is our rewriting of it; else NULL */
} Source;

typedef struct {
    const Source *source;
    FILE *out;
    bool color;
    bool silent_warnings;
    int errors;
    int warnings;
    bool too_many;
    Loc last_error;
    /* when set, gets the messages instead of `out` */
    void (*sink)(void *context, Loc loc, bool warning, const char *message);
    void *sink_context;
} Diag;

#define DIAG_MAX_ERRORS 20

void diag_error(Diag *diag, Loc loc, const char *format, ...)
    __attribute__((format(printf, 3, 4)));
void diag_warning(Diag *diag, Loc loc, const char *format, ...)
    __attribute__((format(printf, 3, 4)));

/* How many errors and warnings were written, by every Diag, since the start. */
void diag_said(int *errors, int *warnings);

#endif
