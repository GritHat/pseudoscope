# The interface

`pseudoscope` opens the current folder, `pseudoscope ui PATH` a folder, a program or a
diagram. `pseudoscope-window` does it in a new window, in the terminal it is run from or
the first one installed (`PSEUDOSCOPE_TERMINAL` chooses).

## Terminals

At least 80x24 characters; in a smaller window it says how large the window is, and
waits for it to grow. The rest it finds by itself:

| Terminal | Colours | Characters |
|---|---|---|
| kitty, Ghostty, WezTerm, Alacritty, foot, GNOME Terminal, Ptyxis, Konsole, iTerm2, Windows Terminal, VS Code | any (24 bits) | Unicode |
| xterm, tmux, GNU screen, and the others whose `TERM` says `256color` | 256 | Unicode |
| others | 16 | Unicode |
| Linux console | 16 | those of its font: code page 437 and the letters of Latin |
| a locale that is not UTF-8 | as above | ASCII |
| vt100, `dumb`, `NO_COLOR` | none: bold and reverse | as above |

**Light or dark.** The colours follow the background of the terminal. When it starts,
the interface asks the terminal its colour (`ESC ] 11 ; ?`), unless `COLORFGBG`, which
some terminals set, has already said it; a terminal that does not answer is taken to be
dark, after a fifth of a second at most. On a light background the text is dark and each
colour that means something keeps its meaning, darker.

**Text of every language.** Accents, Chinese, Japanese and emoji take the columns they
take on the screen: two for the wide ones, which never break a frame. An accent written
apart from its letter sits on it. What does not fit ends in `…`. Characters that are not
seen, such as the mark some editors put at the start of a file, are not drawn. In ASCII
`è` is `e` and what has no letter is `?`; on the Linux console an accent written apart is
joined to its letter, which the console has. The values typed for a program can be in
any language, and Backspace takes away a whole character.

**The window.** Its title says what is open, and it is given back on leaving. Ctrl-Z
stops the interface and gives the terminal back to the shell; `fg` brings it back as it
was. However it ends, with `q`, Ctrl-C, the window closed or a crash, the terminal is
left as it was found.

These variables decide instead:

| Variable | Values | |
|---|---|---|
| `PSEUDOSCOPE_COLORS` | `truecolor`, `256`, `16`, `0` | how many colours |
| `PSEUDOSCOPE_GLYPHS` | `unicode`, `console`, `ascii` | which characters |
| `PSEUDOSCOPE_THEME` | `dark`, `light` | the background, without asking the terminal |
| `PSEUDOSCOPE_LANG` | `en`, `it`, `es`, `pt` | the language |
| `NO_COLOR` | anything | no colours |

A value nobody knows changes nothing.

## Finding the way

Enter goes deeper, Esc comes back up, everywhere. The position is always in the first
line, with the levels on the right.

    files > map > code > C                         exploring (blue)
    system > program > function > statement > memory        running (yellow)

Markdown and LaTeX documents open like folders, of the programs and diagrams they
hold. Files need no extension: those that begin like a program or a diagram are listed.

<picture><source media="(prefers-color-scheme: light)" srcset="shots/files-light.png"><img src="shots/files-dark.png" alt="The files, with the preview of the one chosen"></picture>

Folders come first, then files, in the order of people: `lesson 2` before `lesson 10`,
`Beta` after `alpha`, `école` among the e's. The bottom of the list says where you are in
it, `12/40`. What is saved in the folder appears by itself; a folder with nothing to open
shows how to begin. ← goes up a folder and comes back on the one it came from; Esc from
a program comes back on its file, or on its block in a document.

`r` runs: from `main` the whole program; from another subprogram, only that one, after
asking for its values. Tab changes how arrays are filled: random, increasing, decreasing,
all equal. `t` runs the tests of the program.

Systems and the diagrams of the System level are in [systems.md](systems.md), the
diagrams that were only drawn in [diagrams.md](diagrams.md).

## Running

| Key | |
|---|---|
| → ← | one step forward, one back |
| Space | plays, pauses |
| ↑ ↓ | faster, slower |
| n | over a call |
| u | out of the subprogram |
| g | to the end, or to the next breakpoint |
| 0 | from the beginning |
| b | breakpoint on the current line |
| 1 2 3 4 5, Enter, Esc | level |
| Tab | another variable; at the System level, another view |
| f | the function as code or as an activity diagram |
| m | another component (States) |
| PgUp PgDn | scrolls the sequence |
| v | arrays as cells or as bars |
| o | what was printed |
| d | what was drawn |
| T | the translation in another language |
| c | everything that happened |
| x | back to exploring |

## Reading the screen

| Colour | Meaning |
|---|---|
| blue | being read; what goes in |
| green | just written; results, what comes out |
| yellow | where we are |
| violet | procedures, functions, calls |
| sky | types, records |
| orange | pointers |
| red | errors, false |
| · | no value yet |

Each variable used as an index has a colour of its own, the same in the code and in the
marker ▼ over the array.

Pointers to a record that points to its own kind are drawn as a chain, or as a tree if it
has two such fields.

## For the tests

`pseudoscope ui PATH --keys="<down><enter>r" --size=100x30` presses the keys without a terminal
and prints the screen; with `--color=always`, in colour. `tests/ui` holds the screens that
must not change, `tests/terminal.py` runs the interface in a pseudo-terminal, as a terminal
would, for what only a terminal shows: what is sent to it, Ctrl-Z, the colour of the
background, how it is left.
