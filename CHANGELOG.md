# What changed

## Not yet released

### The interface, in every terminal

- **Any colour** where the terminal takes them: kitty, Ghostty, WezTerm, Alacritty, foot,
  GNOME Terminal, Ptyxis, Konsole, iTerm2, Windows Terminal, VS Code. 256 or 16 elsewhere,
  as before.
- **Light terminals.** The interface asks the terminal the colour of its background, or
  reads `COLORFGBG`, and on a light one draws dark text; every colour keeps its meaning.
  `PSEUDOSCOPE_THEME=light` or `dark` decides instead. On 16 colours, numbers are dark red
  on white, not yellow.
- **Text of every language.** Chinese, Japanese and emoji take their two columns and never
  break a frame; an accent written apart sits on its letter; what does not fit ends in `…`;
  what is not seen, such as the mark at the start of some files, is not drawn.
- **ASCII and the Linux console.** `è` is `e` rather than `?`; on the console an accent
  written apart is joined to its letter.
- **Typing.** The values a program reads can be typed in any language; Backspace takes
  away a whole character.
- **Files.** In the order of people: `lesson 2` before `lesson 10`, `Beta` after `alpha`,
  `école` among the e's. Where you are in the list, `12/40`, and a scroll bar. ← comes back
  on the folder it left, Esc on the file. What is saved in the folder appears by itself. A
  folder with nothing to open shows how to begin.
- **The window.** Its title says what is open, and is given back. Ctrl-Z stops the
  interface and `fg` brings it back. However it ends, the terminal is left as it was found.
  What the terminal answers is never taken for keys.
- **A window too small** says how large it is, in a card, and waits.
- **Drawings** keep their colours on light terminals; the chosen slice of a pie stands out
  on any background.
- Fixed: a key pressed while the interface was starting could make it wait forever.

### The command line

- A command nearly written is said: `'chek' is neither a command nor a file: did you mean
  'check'?`, in the language chosen.
- Errors and warnings are counted at the end: `pseudoscope: 2 errors`.
- A folder given to a command says how to open it.
- `--help` is in colour on a terminal, and follows `--color` and `--lang` wherever they are.
- `pseudoscope ui` says why a file cannot be opened, before the screen changes.
- A value of `PSEUDOSCOPE_COLORS` nobody knows changes nothing.

### Around it

- `man pseudoscope`, and the completion of commands, options and their values in bash,
  zsh and fish: `make install` puts them in place.
- Pictures of the interface in the README, light or dark as the page:
  `tools/demo/make.py --shots` makes them.

### Tests

- `tests/terminal.py` runs the interface in a pseudo-terminal, as a terminal would: what is
  sent to it, the colour of the background asked and followed, answers that come late,
  keys typed meanwhile, Ctrl-Z and `fg`, a new size, a folder that changes, and the
  terminal given back after `q`, Ctrl-C, SIGTERM and SIGHUP.
- Unit tests of text and drawing: UTF-8, columns, natural order, fields, keys, wide cells,
  colours on every kind of terminal.
- Screens of wide text, ASCII, the console, light and dark themes, folders, files saved
  by other systems; the command line on empty, unreadable and odd files; the manual and the
  completions checked against `--help`; `tests/fit.py` measures text in columns.

## 1.0.0

The first release: P-like and the pseudocodes of PSeInt, VisuAlg, Portugol, Cambridge and
Cormen's book, run step by step at five levels; classes, components and tests of
distributed systems; diagrams in PlantUML, Mermaid and Graphviz; Markdown and LaTeX
documents; translation to C, C++, Java, Rust, TypeScript, JavaScript and Python; the
interface in English, Italian, Spanish and Portuguese.
