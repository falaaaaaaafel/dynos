#!/usr/bin/env bash
# The keys of dynOS's packages. An installed dynOS takes a package from us only when one of the two it knows has signed it.
#   tools/signing-key.sh make FOLDER     once. Makes both keys; gpg asks for a password for each
#   tools/signing-key.sh renew FOLDER    the first key is lost or stolen: the second takes its place, and a new second one is made
# FOLDER is on a USB stick. What belongs in a drawer goes there: both keys, still behind their passwords, and the paper that takes the
# first one back. Copy that stick to a second one. On this computer only the first key stays (~/.local/share/dynos-keys).
# The public halves go into profile/, and from there with dynos-system to everybody. Then tools/sign-updates.sh.
#
# Why two: whoever has lost the only key can never again send anything that an installed dynOS would take. With the second, which
# every dynOS knows from the beginning, the next update still gets through, and it brings the new pair.
#   this computer is gone, the stick is there     gpg --homedir ~/.local/share/dynos-keys --import FOLDER/dynos-keys.asc
#   the first key may be in other hands           renew, and publish at once
#   both are gone                                 a new pair with `make` after removing the old files in profile/; each installed dynOS
#                                                 then has to be told by hand, with the three files and `pacman-key --populate dynos`
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); ring=$root/profile/airootfs/usr/share/pacman/keyrings
export GNUPGHOME=${DYNOS_KEYS:-$HOME/.local/share/dynos-keys} LC_ALL=C GPG_TTY=$(tty || true)
stop() { echo "STOPPED: $*" >&2; exit 1; }
[[ ${1:-} == make || ${1:-} == renew ]] && [[ $# == 2 ]] || { sed -n '2,7s/^# \{0,1\}//p' "$0"; exit 2; }
stick=$2
[[ -d $stick && -w $stick ]] || stop "$stick is no folder that can be written to."
mkdir -p "$ring"; umask 077; mkdir -p "$GNUPGHOME"
[[ $(stat -c %d "$stick") != $(stat -c %d "$GNUPGHOME") ]] || stop "$stick is on the same disk as the keys. Take a USB stick."

secret() { gpg --batch --with-colons --list-secret-keys "$1" >/dev/null 2>&1; }
key() {
    gpg --batch --yes --status-fd 3 --quick-generate-key "$1" ed25519 sign never 3>"$GNUPGHOME/said" >&2
    sed -n 's/^\[GNUPG:\] KEY_CREATED P //p' "$GNUPGHOME/said"; rm "$GNUPGHOME/said"
}
# The drawer: both keys and the papers that take them back, read again before anything is removed here.
drawer() {
    gpg --armor --export-secret-keys "$1" "$2" > "$stick/dynos-keys.new"
    cp "$GNUPGHOME/openpgp-revocs.d/$1.rev" "$GNUPGHOME/openpgp-revocs.d/$2.rev" "$stick/"; sync -f "$stick"
    [[ $(gpg --batch --with-colons --show-keys "$stick/dynos-keys.new" | grep -c '^sec:') == 2 ]] || stop "the copy on $stick cannot be read."
    mv "$stick/dynos-keys.new" "$stick/dynos-keys.asc"; sync -f "$stick"
    gpg --batch --yes --delete-secret-keys "$2"
}
public() {
    gpg --batch --yes --export "$@" > "$ring/dynos.gpg"; printf '%s:4:\n' "$1" "$2" > "$ring/dynos-trusted"; chmod 644 "$ring"/dynos*
}

if [[ $1 == make ]]; then
    [[ ! -s $ring/dynos-trusted ]] || stop "there are keys already ($ring/dynos-trusted)."
    first=$(key "dynOS packages"); second=$(key "dynOS packages, reserve"); [[ -n $first && -n $second ]] || stop "gpg made no key."
    drawer "$first" "$second"; : > "$ring/dynos-revoked"; public "$first" "$second"
else
    mapfile -t was < <(cut -d: -f1 "$ring/dynos-trusted"); [[ ${#was[@]} == 2 ]] || stop "$ring/dynos-trusted does not have two keys."
    secret "${was[1]}" || gpg --import "$stick/dynos-keys.asc"
    secret "${was[1]}" || stop "the second key is not on $stick."
    [[ -f $stick/${was[0]}.rev ]] || stop "$stick/${was[0]}.rev is missing."
    sed 's/^:---/---/' "$stick/${was[0]}.rev" | gpg --import
    second=$(key "dynOS packages, reserve"); [[ -n $second ]] || stop "gpg made no key."
    [[ -f $GNUPGHOME/openpgp-revocs.d/${was[1]}.rev ]] || { mkdir -p "$GNUPGHOME/openpgp-revocs.d"; cp "$stick/${was[1]}.rev" "$GNUPGHOME/openpgp-revocs.d/"; }
    drawer "${was[1]}" "$second"; echo "${was[0]}" >> "$ring/dynos-revoked"
    mapfile -t gone < "$ring/dynos-revoked"; public "${was[1]}" "$second" "${gone[@]}"
    if secret "${was[0]}"; then gpg --batch --yes --delete-secret-keys "${was[0]}"; fi
fi
echo "Done. Commit $ring, publish, then sign with tools/sign-updates.sh. Copy $stick to a second stick and put both away."
