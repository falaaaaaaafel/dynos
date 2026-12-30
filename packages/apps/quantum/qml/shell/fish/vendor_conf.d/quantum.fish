# Tells Quantum where a prompt, a command and its output begin (OSC 133), and which folder it is in (OSC 7).
# fish finds this file because Quantum puts its folder into XDG_DATA_DIRS, and gets the old value back here.
if set -q QUANTUM_DATA_DIRS
    if test -n "$QUANTUM_DATA_DIRS"
        set -gx XDG_DATA_DIRS $QUANTUM_DATA_DIRS
    else
        set -e XDG_DATA_DIRS
    end
    set -e QUANTUM_DATA_DIRS
    if status is-interactive; and type -q spectrum
        type -q fastfetch; or alias fastfetch spectrum
        # In place of the words that fish says itself. A greeting of the user stays.
        if set -q QUANTUM_GREETS; and not test -e $__fish_config_dir/functions/fish_greeting.fish
            function fish_greeting
                spectrum
            end
        end
    end
    set -e QUANTUM_GREETS
    # From version 4 on fish does the rest itself.
    if status is-interactive; and test (string split . -- $version)[1] -lt 4
        function __quantum_prompt --on-event fish_prompt
            printf '\e]7;file://%s%s\a\e]133;A\a' $hostname (string escape --style=url -- $PWD)
        end
        function __quantum_start --on-event fish_preexec
            printf '\e]133;C;cmdline_url=%s\a' (string escape --style=url -- $argv[1])
        end
        function __quantum_end --on-event fish_postexec
            printf '\e]133;D;%s\a' $status
        end
    end
end
