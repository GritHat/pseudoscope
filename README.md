<div align="center">

<img src="docs/logo.svg" alt="" width="120">

# Pseudoscope

*[Italiano](README.it.md) · [Español](README.es.md) · [Português](README.pt.md)*

[![CI](https://github.com/GritHat/pseudoscope/actions/workflows/ci.yml/badge.svg)](https://github.com/GritHat/pseudoscope/actions/workflows/ci.yml)
[![License: Apache 2.0](https://img.shields.io/badge/license-Apache%202.0-blue.svg)](LICENSE)
![C11](https://img.shields.io/badge/C11-no%20dependencies-informational.svg)

</div>

Pseudocode and designs, brought to life in the terminal. Write an algorithm, a set of
classes, a distributed system or a diagram; watch it run step by step, forwards and
backwards, from the outside or in every detail; test it; translate it to C, C++, Java,
Rust, TypeScript, JavaScript or Python.

![Pseudoscope in forty-five seconds](docs/demo/preview.gif)

**[The whole tour, on YouTube](https://youtu.be/h44POh3ymnc)** (9:50, in English), chapter by chapter:
[0:00 The first algorithm](https://youtu.be/h44POh3ymnc?t=0) ·
[1:55 Recursion and data structures](https://youtu.be/h44POh3ymnc?t=115) ·
[2:34 Your own pseudocode](https://youtu.be/h44POh3ymnc?t=154) ·
[3:13 Classes and inheritance](https://youtu.be/h44POh3ymnc?t=193) ·
[4:05 Designing](https://youtu.be/h44POh3ymnc?t=245) ·
[5:18 Lecture notes and papers](https://youtu.be/h44POh3ymnc?t=318) ·
[5:53 A whole system](https://youtu.be/h44POh3ymnc?t=353) ·
[6:52 When things go wrong](https://youtu.be/h44POh3ymnc?t=412) ·
[7:36 Advanced algorithms](https://youtu.be/h44POh3ymnc?t=456) ·
[7:57 Distributed systems](https://youtu.be/h44POh3ymnc?t=477) ·
[8:34 What if it were wrong?](https://youtu.be/h44POh3ymnc?t=514) ·
[9:08 Seven languages](https://youtu.be/h44POh3ymnc?t=548) ·
[9:39 Getting started](https://youtu.be/h44POh3ymnc?t=579)

The pictures follow the theme of this page, light or dark: the interface does the same with the terminal.

<table>
<tr>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/function-light.png"><img src="docs/shots/function-dark.png" alt="Function level: the code, and the data changing"></picture><br><sub>Function level: the code, and the data changing</sub></td>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/tree-light.png"><img src="docs/shots/tree-dark.png" alt="Pointers, drawn as a tree"></picture><br><sub>Pointers, drawn as a tree</sub></td>
</tr>
<tr>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/program-light.png"><img src="docs/shots/program-dark.png" alt="Program level: the calls, and who waits for whom"></picture><br><sub>Program level: the calls, and who waits for whom</sub></td>
<td width="50%"><picture><source media="(prefers-color-scheme: light)" srcset="docs/shots/system-light.png"><img src="docs/shots/system-dark.png" alt="System level: a test, message by message"></picture><br><sub>System level: a test, message by message</sub></td>
</tr>
</table>

## What it does

- **Runs pseudocode step by step**, forwards and backwards, at five levels: from the
  sequence diagram of a whole system down to the bytes in memory.
- **Reads the pseudocode you already have**: P-like in all its spellings, PSeInt,
  VisuAlg, Portugol Studio, Cambridge and Cormen's book, with their libraries for texts, numbers,
  files and drawings.
- **Classes and inheritance**: abstract classes, interfaces, several base classes; the
  object chooses its method.
- **Systems**: components that exchange messages over links that delay and lose them,
  and tests that say what must happen from one end to the other.
- **Diagrams to walk through**: UML (sequence, state, activity, classes, timing), Gantt
  charts, entities and relationships, mind maps, WBS, timelines, in PlantUML, Mermaid
  and Graphviz.
- **Documents**: the programs and diagrams inside Markdown notes and LaTeX papers open
  where they are.
- **Seven languages**: C, C++, Java, Rust, TypeScript, JavaScript and Python, tests and
  simulation included; what a language cannot say is refused with the reason.
- **In your language**: interface, errors and help in English, Italian, Spanish and
  Portuguese.

It started as a first-year project to run P-like, the pseudocode used in our lectures.
That pseudocode never had a fixed syntax, so all the spellings are accepted:
`A[i,j]`, `A[i][j]` or `A(i,j)`, `and`, `.AND.` or `&&`, `end f` or `endfunction`, and so
on.

## Build

Needs a C11 compiler, make and a POSIX system. The tests also need Python 3.

```sh
git clone https://github.com/GritHat/pseudoscope
cd pseudoscope
make                 # bin/pseudoscope
make install         # optional, PREFIX=/usr/local: also man pseudoscope,
                     # and the completion of options in bash, zsh and fish
```

## Start

```sh
bin/pseudoscope                           # the current folder
bin/pseudoscope ui examples/sorting.pscope
tools/pseudoscope-window examples         # in a new window, whatever the terminal
```

Programs end in `.pscope` (`.plike` still works), or in nothing: a file is what its
first lines say it is.

Enter goes deeper, Esc comes back up, `r` runs, `t` tests, `?` lists the keys. It finds out
what the terminal can do, and makes the most of it: any colour in kitty, Ghostty, WezTerm,
GNOME Terminal, Konsole, iTerm2 or Windows Terminal, 256 in xterm, tmux and screen, 16 on
the Linux console, none with `NO_COLOR`; Unicode, or ASCII where there is none. On a light
background it draws dark text by itself; Chinese, Japanese and emoji keep their columns;
Ctrl-Z and `fg` work as with any program. See [docs/interface.md](docs/interface.md).

It speaks English, Italian, Spanish and Portuguese: the language of the system, or
`--lang=it`, or `PSEUDOSCOPE_LANG=es`. Adding another is a matter of one file: see
[docs/localization.md](docs/localization.md).

## One program, five levels

The level decides what you see and how long a step is.

| Level | You see | A step is |
|---|---|---|
| System | sequence, state, timing and other diagrams, live | a message |
| Program | the calls, and who waits for whom | a call or a return |
| Function | the code, or its activity diagram, and its data: arrays, lists, trees | a statement |
| Statement | an expression turning into its value | one operation |
| Memory | the C code, addresses, bytes | a read or a write |

Any step can be undone. Any subprogram can be tried by itself, with values you type or
have generated. Every access is checked, and errors say what happened.

## From the first program to distributed systems

| | Try | Look at |
|---|---|---|
| Sorting | `examples/sorting.pscope` | Function level, `v` for bars, ← to go back |
| Recursion | `examples/fib.pscope` | Program level |
| Lists and trees | `examples/list.pscope`, `tree.pscope` | pointers as arrows |
| Graphs | `examples/advanced/dijkstra.pscope` | the tests (`t`), which also check a property |
| Classes | `examples/advanced/stack_class.pscope` | Objects |
| Inheritance | `examples/advanced/shapes.pscope` | `T`: the same classes in each language |
| A design without code | `examples/design/shop.pscope` | Sequence |
| A protocol | `examples/systems/stop_and_wait.pscope` | what happens when packets get lost |
| End to end | `examples/systems/login.pscope` | a test, while it runs |
| Consensus | `examples/systems/election.pscope` | Timing: who leads, and when |
| Find the mistake | `examples/exercises/two_leaders.pscope` | which rule is missing? The tests show it |
| UML | `examples/uml` | diagrams, walked through |
| Plans, entities, mind maps | `examples/diagrams` | a Gantt chart day by day |
| Lecture notes and papers | `examples/documents` | Markdown and LaTeX, opened like folders |
| Files and drawings | `examples/libraries` | `d`: what a Portugol program draws |
| As in Cormen's book | `examples/cormen` | `r` on a procedure: nothing is declared; `graphs.clrs` for sets, `G.V` and `G.Adj[u]`, `btree.clrs` for arrays inside objects, `heap.clrs` for `A.heap-size` and `S.top`, `kruskal.clrs` for the lines the book writes in words |

Components exchange messages over links that delay and lose them; tests say what must
happen from one end to the other:

```pascal
test "the right password logs in"
begin
    step "the user types the password"
    send Click(2, 2222) to client
    run
    expect client -> server: Login
    expect server -> client: Welcome
    check client.state = LoggedIn
end test
```

## Seven languages

```sh
pseudoscope translate --to=java program.pscope     # or -o Program.java
pseudoscope run --to=python program.pscope
pseudoscope test --to=rust system.pscope           # the tests, translated
```

| | Classes extend | |
|---|---|---|
| C | nothing | `float`, pointers, bounds checks with `-b` |
| C++ | several classes | references, `std::vector` |
| Java | one class, and interfaces | what a subprogram changes comes back in a `record` |
| Rust | interfaces (traits) | tuples; `unsafe` only with globals and pointers |
| TypeScript, JavaScript | one class, and interfaces | passes `tsc --strict` |
| Python | several classes | type hints, `abc` |

What a language cannot say is refused with the reason, not written wrong. Components
and tests are translated too, simulation included: a test gives the same result in
all seven. `make targets` checks it, program by program. See
[docs/translation.md](docs/translation.md).

## Command line

```sh
pseudoscope exec program.pscope            # execute, without a C compiler
pseudoscope test program.pscope            # run its tests
pseudoscope program.pscope -o program.c    # translate to C (or .cpp .java .rs .ts .js .py)
pseudoscope run program.pscope             # compile and execute
pseudoscope build program.pscope -o program
pseudoscope check program.psc             # only report errors
pseudoscope ast diagram.puml              # what was understood (--dot for Graphviz)
```

`exec`, `run` and `build` start from a procedure called `main`, without parameters. `-`
reads the standard input. `pseudoscope --help` lists the options; these choose the
spelling of P-like:

| Option | Values | Default |
|---|---|---|
| `-a`, `--assignment` | `colon-equals`, `equals` | `colon-equals` |
| `-i`, `--indexing` | `one`, `zero` | `one` |
| `-p`, `--params` | `decl`, `body`, `mixed` | `mixed` |
| `--operators` | `standard`, `dotted`, `mixed` | `mixed` |
| `-m`, `--mixed-arrays` | `true`, `false` | `true` |

`-b` adds bounds checks to the generated program.

## Limits

Files, drawings and the other library functions of the pseudocodes run here and are not
translated. Pointers to plain values exist only in C, C++ and Rust. `algorithm2e` and
the keyboard, mouse and network of Portugol Studio are not read. Each document says
what else is missing.

## Documentation

- [The interface](docs/interface.md)
- [The language](docs/language.md)
- [Systems: classes, components, tests](docs/systems.md)
- [Translating: seven languages](docs/translation.md)
- [Other pseudocodes](docs/dialects.md)
- [Diagrams and documents](docs/diagrams.md)
- [Languages: English, Italian, Spanish, Portuguese, and adding one](docs/localization.md)
- [How it works](docs/design.md)
- [The manual](docs/pseudoscope.1): `man pseudoscope`, once installed
- [What changed](CHANGELOG.md)

## Tests

```sh
make test       # unit, end to end, screens, a real terminal, catalogs, fit, syntax
make sanitize   # the same, with the program under ASan and UBSan
make targets    # every program in every language whose tools are installed
make fuzz       # mutated programs and diagrams, random keys
```

## The video

`tools/demo/make.py` films the real interface, driven by the keys in
`tools/demo/story.py`, and the real commands: `--preview` makes the short one above.
The music is written note by note by `tools/demo/music.py`, so it is nobody else's, and
`tools/demo/logo.py` draws the mark. The full tour is not kept in the repository: it is
[on YouTube](https://youtu.be/h44POh3ymnc). `--card` makes `docs/social-card.png`, the picture that stands for the
repository where its link is shared.
`--shots` makes the pictures above, in `docs/shots`, on a dark terminal and on a light one.

## License

[Apache License 2.0](LICENSE). Copyright 2024-2026 GritHat.
