# zsh is sent here by Quantum. It gives the user's own folder back at once, so all files of the user are read as ever.
if [[ -n ${QUANTUM_ZDOTDIR-} ]]; then ZDOTDIR=$QUANTUM_ZDOTDIR; else unset ZDOTDIR; fi
unset QUANTUM_ZDOTDIR
[[ -r ${ZDOTDIR:-$HOME}/.zshenv ]] && source "${ZDOTDIR:-$HOME}/.zshenv"
[[ -o interactive && -r ${QUANTUM_SHELL-} ]] && source "$QUANTUM_SHELL"
unset QUANTUM_SHELL
