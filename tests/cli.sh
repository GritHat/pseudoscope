# Command line tests, sourced by run.sh.
cd "$tmp" || exit 1
printf 'procedure main()\nbegin\nprint("hi")\nend main\n' > hi.plike
printf 'procedure main()\nbegin\nx := 1\nend main\n' > bad.plike
printf 'procedure main()\nbegin\nfoo()\nend main\n' > warn.plike
printf 'procedure p()\nbegin\nend p\n' > nomain.plike

cli() { # description, wanted status, command...
    what=$1 want=$2; shift 2
    "$@" > "$tmp/out" 2> "$tmp/err" < /dev/null
    got=$?
    if [ "$got" = "$want" ]; then pass; else
        echo "exit status $got, expected $want" >> "$tmp/err"; fail "cli: $what" "$tmp/err"; fi
}
has() { # description, file, text
    if grep -qF -- "$3" "$2"; then pass; else fail "cli: $1" "$2"; fi
}

cli "help" 0 "$pseudoscope" --help;                 has "help text" out "Usage: pseudoscope"
cli "version" 0 "$pseudoscope" --version;           has "version text" out "pseudoscope 1."
cli "no input" 2 "$pseudoscope";                    has "no input text" err "no input file"
cli "unknown option" 2 "$pseudoscope" --nope hi.plike
cli "bad value" 2 "$pseudoscope" --indexing=two hi.plike; has "bad value text" err "use zero or one"
cli "too many files" 2 "$pseudoscope" a b c
cli "missing file" 3 "$pseudoscope" missing.plike;  has "missing file text" err "cannot open"
cli "a directory" 3 "$pseudoscope" .;               has "a directory: how to open it" err "pseudoscope ui ."
cli "to stdout" 0 "$pseudoscope" hi.plike;          has "stdout text" out "int main(void)"
cli "old style output" 0 "$pseudoscope" hi.plike old.c; has "old style file" old.c "int main(void)"
cli "output option" 0 "$pseudoscope" translate hi.plike -o new.c; has "output file" new.c "int main(void)"
cli "unwritable output" 3 "$pseudoscope" hi.plike -o no/such/dir.c
cli "never overwrite the input" 2 "$pseudoscope" hi.plike -o ./hi.plike; has "input kept" hi.plike "procedure main"
cli "check" 0 "$pseudoscope" check hi.plike
cli "check errors" 1 "$pseudoscope" check bad.plike; has "error text" err "bad.plike:3:1: error: 'x' is not declared"
cli "errors leave no output" 1 "$pseudoscope" bad.plike -o none.c
[ ! -e none.c ] && pass || fail "cli: output written despite errors"
cli "warning" 0 "$pseudoscope" check warn.plike;    has "warning text" err "warning:"
cli "quiet" 0 "$pseudoscope" check -q warn.plike;   [ ! -s err ] && pass || fail "cli: quiet" err
cli "werror" 1 "$pseudoscope" check -W warn.plike
cli "color" 1 "$pseudoscope" check --color=always bad.plike; has "color text" err "$(printf '\033[1;31m')"
cli "build" 0 "$pseudoscope" build hi.plike;        [ "$(./hi)" = hi ] && pass || fail "cli: built program"
cli "build to" 0 "$pseudoscope" build hi.plike -o there; [ "$(./there)" = hi ] && pass || fail "cli: built program 2"
cli "build without main" 1 "$pseudoscope" build nomain.plike; has "no main text" err "procedure 'main'"
cli "run" 0 "$pseudoscope" run hi.plike;            has "run text" out "hi"
cli "missing compiler" 3 "$pseudoscope" run --cc=/no/such/cc hi.plike
cli "tokens" 0 "$pseudoscope" tokens hi.plike;      has "tokens text" out "string	hi"
cli "ast" 0 "$pseudoscope" ast hi.plike;            has "ast text" out "procedure main"
cli "italian" 1 "$pseudoscope" check --lang=it bad.plike; has "italian text" err "errore: 'x' non è stato dichiarato"
cli "spanish" 1 "$pseudoscope" check --lang=es bad.plike; has "spanish text" err "error: 'x' no está declarado"
cli "language of the system" 1 env PSEUDOSCOPE_LANG= LC_ALL=es_ES.UTF-8 "$pseudoscope" check bad.plike; has "spanish from the system" err "no está declarado"
cli "language asked for" 1 env PSEUDOSCOPE_LANG=it LC_ALL=es_ES.UTF-8 "$pseudoscope" check bad.plike; has "italian from the variable" err "non è stato dichiarato"
cli "a language nobody translated" 1 env PSEUDOSCOPE_LANG= LC_ALL=fr_FR.UTF-8 "$pseudoscope" check bad.plike; has "english otherwise" err "error: 'x' is not declared"
printf '\\begin{algorithmic}\n\\State $x \\gets 1$\n\\While{$x < 3$}\n\\State $x \\gets x + $\n\\EndWhile\n\\end{algorithmic}\n' > bad.tex
cli "an algorithm in LaTeX" 1 "$pseudoscope" check bad.tex; has "its line as it was written" err "EndWhile"
printf 'INSIDE(A, B)\n    if A ⊆ B\n        print 1\n' > graph.clrs
cli "what is not read of Cormen" 1 "$pseudoscope" check graph.clrs; has "said, with the line as written" err "if A ⊆ B"
cli "Cormen typeset with codebox" 0 "$pseudoscope" check "$here/dialects/codebox.tex"; has "the three procedures" err "3 programs and diagrams checked"
printf 'S = {1, 2}\nprint S, "has", |S|\n' > set.clrs
cli "a collection printed whole" 0 "$pseudoscope" exec set.clrs; has "as mathematics writes it" out "{1, 2} has 2"
printf 'x = 1\ncompute the answer to everything\nprint x\n' > words.clrs
cli "a line in words nobody reads" 0 "$pseudoscope" exec words.clrs; has "said that it is not run" err "this line is in words"; has "and the rest runs" out "1"
cli "a line in words, with warnings as errors" 1 "$pseudoscope" check -W words.clrs
printf 'Q = ∅\nfor i = 1 to 5000\n    ENQUEUE(Q, i)\n' > full.clrs
cli "more elements than there is room for" 1 "$pseudoscope" exec full.clrs; has "said where it was asked" err "line 3: no room is left"
printf 'BUMP(S)\n    S.top = S.top + 1\n\nlet S[1:5] be a new array\nS.top = 0\nBUMP(S)\nBUMP(S)\nprint S.top\n' > top.clrs
cli "a number beside an array" 0 "$pseudoscope" exec top.clrs; has "goes where the array goes" out "2"
printf 'let A[1:2] be a new array\nif 2 ∈ A\n    print 1\n' > member.clrs
cli "membership in an array" 1 "$pseudoscope" check member.clrs; has "said in words of the writer" err "this is not a collection"
cli "portuguese" 1 "$pseudoscope" check --lang=pt_BR.UTF-8 bad.plike; has "portuguese text" err "erro: 'x' não está declarado"
cli "unknown language" 2 "$pseudoscope" check --lang=tlh bad.plike; has "the languages there are" err "(I speak en es it pt)"
cli "help in spanish" 0 "$pseudoscope" --lang=es --help; has "spanish help" out "Uso: pseudoscope"
cli "exec" 0 "$pseudoscope" exec hi.plike;          has "exec text" out "hi"
cli "exec steps" 1 "$pseudoscope" exec --steps=2 hi.plike; has "steps text" err "too many steps"
cli "bad steps" 2 "$pseudoscope" exec --steps=x hi.plike
cli "ui needs a terminal" 2 "$pseudoscope" ui hi.plike
cli "ui missing file" 3 "$pseudoscope" ui missing.plike
cli "ui files" 0 "$pseudoscope" ui . --keys= ;      has "ui files text" out "hi.plike"
cli "ui open file" 0 "$pseudoscope" ui . --keys="<down><down><down><up><home><enter>"
cli "dot" 0 "$pseudoscope" ast --dot hi.plike;      has "dot text" out "digraph"

# a command nearly written: said, and nothing done with it
cli "a command misspelt" 2 "$pseudoscope" chek hi.plike; has "the command meant" err "did you mean 'check'?"
cli "another misspelt" 2 "$pseudoscope" exce hi.plike;  has "the other command meant" err "did you mean 'exec'?"
cli "misspelt, in Italian" 2 "$pseudoscope" --lang=it chek hi.plike; has "in Italian" err "forse intendevi 'check'?"
cli "a word like no command" 3 "$pseudoscope" zzzz hi.plike; has "taken for a file" err "cannot open 'zzzz'"
cp hi.plike chek
cli "a file named like a misspelt command" 0 "$pseudoscope" exec chek; has "is the file" out "hi"
rm chek
# how many errors and warnings, said at the end
printf 'procedure main()\nbegin\nx := 1\ny := 2\nend main\n' > two.plike
cli "errors counted" 1 "$pseudoscope" check two.plike; has "two errors" err "pseudoscope: 2 errors"
cli "an error counted" 1 "$pseudoscope" check bad.plike; has "one error" err "pseudoscope: 1 error"
cli "a warning counted" 0 "$pseudoscope" check warn.plike; has "one warning" err "pseudoscope: 1 warning"
cli "nothing to count" 0 "$pseudoscope" check hi.plike; [ ! -s err ] && pass || fail "cli: nothing said when all is well" err
cli "counted in Spanish" 1 "$pseudoscope" check --lang=es two.plike; has "in Spanish" err "2 errores"
cli "warnings silenced are not counted" 0 "$pseudoscope" check -q warn.plike; [ ! -s err ] && pass || fail "cli: silenced warnings counted" err
# colours: when asked, and never into a file otherwise
cli "help in colour" 0 "$pseudoscope" --help --color=always; grep -q "$(printf '\033')\[" out && pass || fail "cli: help without colour" out
cli "help, colour asked first" 0 "$pseudoscope" --color=always --help; grep -q "$(printf '\033')\[" out && pass || fail "cli: help without colour, asked first" out
cli "help in a file" 0 "$pseudoscope" --help;      grep -q "$(printf '\033')" out && fail "cli: colour in a file" out || pass
cli "help with no colour" 0 env NO_COLOR=1 "$pseudoscope" --help; grep -q "$(printf '\033')" out && fail "cli: colour despite NO_COLOR" out || pass
cli "language after help" 0 "$pseudoscope" --help --lang=pt; has "portuguese help, said after" out "Uso: pseudoscope"
cli "errors in colour" 1 "$pseudoscope" check --color=always bad.plike; grep -q "$(printf '\033')\[1;31merror" err && pass || fail "cli: errors without colour" err
cli "errors in a file" 1 "$pseudoscope" check bad.plike; grep -q "$(printf '\033')" err && fail "cli: colour in a file of errors" err || pass
# files as editors and other systems save them
printf '\357\273\277procedure main()\r\nbegin\r\nprint("crlf")\r\nend main\r\n' > saved.plike
cli "a mark at the start and CR LF" 0 "$pseudoscope" exec saved.plike; has "read as it is meant" out "crlf"
: > empty.plike
cli "an empty file" 1 "$pseudoscope" exec empty.plike; has "says what is missing" err "procedure 'main'"
cli "an empty file, checked" 0 "$pseudoscope" check empty.plike
printf 'procedure main()\nbegin\nprint("\377 broken")\nend main\n' > broken.plike
cli "bytes that are not UTF-8" 0 "$pseudoscope" exec broken.plike; has "printed as they are" out " broken"
awk 'BEGIN { printf "procedure main()\nbegin\nprint(\""; for (i = 0; i < 100000; i++) printf "x"; printf "\")\nend main\n" }' > long.plike
cli "a line of 100000 characters" 0 "$pseudoscope" exec long.plike
cli "the interface on it" 0 "$pseudoscope" ui long.plike --keys="<home><enter>rg"
cli "the interface on an empty file" 0 "$pseudoscope" ui empty.plike --keys="<home><enter>"
cli "the interface on broken bytes" 0 "$pseudoscope" ui broken.plike --keys="<home><enter>rg"
# the interface: what it cannot open, it says before anything
cli "ui missing file, said why" 3 "$pseudoscope" ui missing.plike; has "the reason" err "No such file"
if [ "$(id -u)" != 0 ]; then
    printf 'procedure main()\nbegin\nend main\n' > locked.plike; chmod 000 locked.plike
    cli "ui unreadable file" 3 "$pseudoscope" ui locked.plike; has "why it cannot" err "Permission denied"
    cli "check unreadable file" 3 "$pseudoscope" check locked.plike
    mkdir -p locked.d; chmod 000 locked.d
    cli "ui unreadable folder" 3 "$pseudoscope" ui locked.d; has "why it cannot open it" err "Permission denied"
    chmod 755 locked.d; rmdir locked.d; rm -f locked.plike
fi
cli "ui bad size" 2 "$pseudoscope" ui . --size=0x0 --keys=
cli "ui size not a size" 2 "$pseudoscope" ui . --size=wide --keys=
cli "ui size too large" 2 "$pseudoscope" ui . --size=99999x99999 --keys=
cli "ui key nobody knows" 0 "$pseudoscope" ui . --keys="<nope>q"
cli "ui small window" 0 "$pseudoscope" ui . --size=20x5 --keys=; has "said too small" out "too small"
cli "ui smallest window" 0 "$pseudoscope" ui . --size=1x1 --keys=
"$pseudoscope" run - < hi.plike > out 2> err && [ "$(cat out)" = hi ] && pass || fail "cli: standard input" err
[ -z "$(find "${TMPDIR:-/tmp}" -maxdepth 1 -name 'pseudoscope-*' -newer hi.plike 2>/dev/null)" ] && pass || fail "cli: temporary files left"

# the manual and the completions know every option of --help
root=$(cd "$here/.." && pwd)
for option in $("$pseudoscope" --help | grep -o -- '--[a-z][a-z-]*' | sort -u); do
    escaped=$(printf '%s' "$option" | sed 's/-/\\\\-/g')
    grep -q -- "$escaped" "$root/docs/pseudoscope.1" && pass || { echo "$option" > err; fail "cli: the manual misses $option" err; }
    grep -q -- "$option" "$root/tools/completions/pseudoscope.bash" && pass || { echo "$option" > err; fail "cli: bash misses $option" err; }
    grep -q -- "${option#--}" "$root/tools/completions/_pseudoscope" && pass || { echo "$option" > err; fail "cli: zsh misses $option" err; }
    grep -q -- "-l ${option#--}" "$root/tools/completions/pseudoscope.fish" && pass || { echo "$option" > err; fail "cli: fish misses $option" err; }
done
for command in ui translate check build run exec test tokens ast; do
    grep -q "^\.B $command\$" "$root/docs/pseudoscope.1" && pass || { echo "$command" > err; fail "cli: the manual misses $command" err; }
done
complete_bash() { bash -c 'source "$1"; shift; COMP_WORDS=("$@"); COMP_CWORD=$(($# - 1)); _pseudoscope; echo "${COMPREPLY[*]}"' _ "$root/tools/completions/pseudoscope.bash" "$@" 2>/dev/null; }
[ "$(complete_bash pseudoscope --to=j)" = "java js" ] && pass || { complete_bash pseudoscope --to=j > err; fail "cli: bash completes --to=" err; }
[ "$(complete_bash pseudoscope --lang p)" = "pt" ] && pass || { complete_bash pseudoscope --lang p > err; fail "cli: bash completes --lang" err; }
[ "$(complete_bash pseudoscope che)" = "check" ] && pass || { complete_bash pseudoscope che > err; fail "cli: bash completes a command" err; }
case " $(complete_bash pseudoscope check h) " in *" hi.plike "*) pass ;; *) complete_bash pseudoscope check h > err; fail "cli: bash completes files" err ;; esac
if command -v groff > /dev/null; then
    groff -man -Tutf8 -ww -z "$root/docs/pseudoscope.1" > err 2>&1 && [ ! -s err ] && pass || fail "cli: the manual has mistakes" err
fi
