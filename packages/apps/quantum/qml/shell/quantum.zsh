# Tells Quantum where a prompt, a command and its output begin (OSC 133), and which folder it is in (OSC 7).
__quantum_safe() {                 # what would end or break the message, as in a link
    REPLY=${1//\%/%25} REPLY=${REPLY//$'\n'/%0A} REPLY=${REPLY//\;/%3B} REPLY=${REPLY//\#/%23} REPLY=${REPLY//\?/%3F}
    REPLY=${REPLY//[[:cntrl:]]/ }
}
__quantum_precmd() {
    local code=$? REPLY
    if [[ -n ${QUANTUM_GREETS-} ]]; then
        unset QUANTUM_GREETS
        (( ! $+commands[spectrum] )) || spectrum
    fi
    print -n "\e]133;D;$code\a"
    __quantum_safe "$PWD"
    print -rn $'\e]7;file://'"$HOST$REPLY"$'\a'
    # The theme may set a new prompt at any time.
    [[ $PS1 == *'133;A'* ]] || PS1=$'%{\e]133;A\a%}'$PS1$'%{\e]133;B\a%}'
}
__quantum_preexec() {
    local REPLY
    __quantum_safe "$1"
    print -rn $'\e]133;C;cmdline_url='"$REPLY"$'\a'
}
(( $+commands[fastfetch] )) || alias fastfetch=spectrum
precmd_functions=(__quantum_precmd $precmd_functions)
preexec_functions+=(__quantum_preexec)
