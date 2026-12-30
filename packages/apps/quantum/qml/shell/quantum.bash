# Quantum starts bash with this file: first what a login shell reads, then the marks for Quantum (OSC 133 and OSC 7).
[[ -r /etc/profile ]] && . /etc/profile
for __quantum_file in ~/.bash_profile ~/.bash_login ~/.profile ~/.bashrc; do
    [[ -r $__quantum_file ]] && { . "$__quantum_file"; break; }
done
unset __quantum_file

__quantum_safe() {                 # what would end or break the message, as in a link
    REPLY=${1//%/%25} REPLY=${REPLY//$'\n'/%0A} REPLY=${REPLY//;/%3B} REPLY=${REPLY//\#/%23} REPLY=${REPLY//\?/%3F}
    REPLY=${REPLY//[[:cntrl:]]/ }
}
__quantum_prompt() {
    local code=$? REPLY
    if [[ -n ${QUANTUM_GREETS-} ]]; then
        unset QUANTUM_GREETS
        ! type -P spectrum > /dev/null || spectrum
    fi
    printf '\e]133;D;%s\a' "$code"
    __quantum_safe "$PWD"
    printf '\e]7;file://%s%s\a' "$HOSTNAME" "$REPLY"
    [[ $PS1 == *'133;A'* ]] || PS1='\[\e]133;A\a\]'$PS1'\[\e]133;B\a\]'
    return "$code"
}
__quantum_start() {
    local REPLY line
    line=$(HISTTIMEFORMAT='' builtin history 1)
    [[ $line =~ ^\ *[0-9]+\*?\ *(.*) ]] && line=${BASH_REMATCH[1]}
    __quantum_safe "$line"
    printf '\e]133;C;cmdline_url=%s\a' "$REPLY"
}
type -P fastfetch > /dev/null || alias fastfetch=spectrum
PROMPT_COMMAND="__quantum_prompt${PROMPT_COMMAND:+;$PROMPT_COMMAND}"
PS0='$(__quantum_start)'$PS0       # bash 4.4 and later
