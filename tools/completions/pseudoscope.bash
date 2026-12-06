# Completion of pseudoscope for bash: the commands, the options and their values.
# Installed by make install in share/bash-completion/completions.

_pseudoscope() {
    local cur prev words cword
    _init_completion -s 2>/dev/null || {
        cur=${COMP_WORDS[COMP_CWORD]}
        prev=${COMP_WORDS[COMP_CWORD - 1]}
        cword=$COMP_CWORD
    }
    local commands="ui translate check build run exec test tokens ast"
    local options="--dialect= --assignment= --indexing= --params= --operators= --mixed-arrays= --to= --output=
        --bounds-check --cc= --steps= --canvas= --dot --lang= --color= --quiet --werror --verbose --help --version"

    # a value, after --name= or after the short option
    local name=$prev value=$cur
    if [[ $cur == --*=* ]]; then
        name=${cur%%=*}
        value=${cur#*=}
    fi
    local values=""
    case $name in
        --dialect) values="plike pseint visualg portugol cambridge cormen" ;;
        -a | --assignment) values="colon-equals equals" ;;
        -i | --indexing) values="one zero" ;;
        -p | --params) values="decl body mixed" ;;
        --operators) values="standard dotted mixed" ;;
        -m | --mixed-arrays) values="true false" ;;
        -t | --to) values="c cpp java rust ts js python" ;;
        --lang) values="en es it pt" ;;
        --color) values="auto always never" ;;
        -o | --output | --canvas)
            COMPREPLY=($(compgen -f -- "$value"))
            return ;;
        --cc | --steps) return ;;
    esac
    if [[ -n $values ]]; then
        COMPREPLY=($(compgen -W "$values" -- "$value"))
        return
    fi
    if [[ $cur == -* ]]; then
        COMPREPLY=($(compgen -W "$options" -- "$cur"))
        [[ ${COMPREPLY[0]} == *= ]] && compopt -o nospace 2>/dev/null
        return
    fi
    # the command, first; then the files and folders
    if ((cword == 1)); then
        COMPREPLY=($(compgen -W "$commands" -- "$cur"))
    fi
    COMPREPLY+=($(compgen -f -- "$cur"))
    compopt -o filenames 2>/dev/null
}
complete -F _pseudoscope pseudoscope
