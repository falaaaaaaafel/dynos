#!/usr/bin/env bash
# The keys of dynOS's packages. An installed dynOS takes a package from us only when one of the two it knows has signed it.
#   tools/signing-key.sh make here       once. Makes both keys and keeps them on this computer; sudo asks for the password or Touch ID
#   tools/signing-key.sh make FOLDER     the other way: FOLDER is on a USB stick, and gpg asks for a password for each key
#   tools/signing-key.sh renew here      the first key is lost or stolen: the second takes its place, and a new second one is made
#   tools/signing-key.sh renew FOLDER    the same with the stick
# The public halves go into profile/, and from there with dynos-system to everybody. Then tools/sign-updates.sh.
#
# Why two: whoever has lost the only key can never again send anything that an installed dynOS would take. With the second, which
# every dynOS knows from the beginning, the next update still gets through, and it brings the new pair.
#
# here: everything lies in /home/.dynos-keys, which belongs to root and which only root can look into. So no program of the user can take
# a key or sign with it: each time sudo asks. It is in /home because `dynos-update back` puts an older copy in the place of /, never of
# /home. The reserve is a file of its own there (reserve.asc), not in the ring that signs.
#   What that does not do:
#   - The keys have no password of their own: nobody could type it into a gpg that root runs, and sudo has asked already. The disk is not
#     encrypted, so whoever puts it into another computer, or becomes root here, can read both keys.
#   - Both keys are in one place. With the laptop, or its disk, both are gone. `renew here` helps when the first is broken or got out
#     alone; whoever has seen the whole folder has the second too, and then only a new pair helps, as below.
#   - A program of the user can still change this script, or a package before it is signed, and wait until the owner lets it be signed.
#   A copy on a USB stick, at any time and again after renew. It has no password: whoever has the stick has the keys.
#     sudo tar -C /home -cf STICK/dynos-keys.tar .dynos-keys          and back:  sudo tar -C /home -xpf STICK/dynos-keys.tar
# FOLDER: what belongs in a drawer goes to the stick: both keys, still behind their passwords, and the paper that takes the first one
# back. Copy that stick to a second one. On this computer only the first key stays (~/.local/share/dynos-keys).
#   this computer is gone, the stick is there     gpg --homedir ~/.local/share/dynos-keys --import FOLDER/dynos-keys.asc
#   the first key may be in other hands           renew, and publish at once
#   both are gone                                 a new pair with `make` after removing the old files in profile/ (and /home/.dynos-keys);
#                                                 each installed dynOS then has to be told by hand, with the three files and
#                                                 `pacman-key --populate dynos`
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); ring=$root/profile/airootfs/usr/share/pacman/keyrings
export GNUPGHOME=${DYNOS_KEYS:-$HOME/.local/share/dynos-keys} LC_ALL=C GPG_TTY=$(tty || true)
stop() { echo "STOPPED: $*" >&2; exit 1; }
[[ ${1:-} == make || ${1:-} == renew ]] && [[ $# == 2 ]] || { sed -n '2,7s/^# \{0,1\}//p' "$0"; exit 2; }
here=/home/.dynos-keys owner=0 sudo=(/usr/bin/sudo)
# For the tests: another folder, and something in the place of sudo. What is started like this cannot become root, whatever it is: in a
# folder that the user can write to, gpg would take its settings, and with them programs to start, from the user.
if [[ -n ${DYNOS_ROOT_KEYS:-}${DYNOS_SUDO:-} ]]; then here=${DYNOS_ROOT_KEYS:?} owner=$EUID sudo=(setpriv --no-new-privs "${DYNOS_SUDO:?}"); fi
[[ $1 == renew || ( ! -s $ring/dynos-trusted && ! -e $here ) ]] || stop "there are keys already ($ring/dynos-trusted or $here)."
if [[ $1 == renew ]]; then
    mapfile -t was < <(cut -d: -f1 "$ring/dynos-trusted"); [[ ${#was[@]} == 2 ]] || stop "$ring/dynos-trusted does not have two keys."
    for k in "${was[@]}"; do [[ $k =~ ^[0-9A-F]{40}$ ]] || stop "$ring/dynos-trusted names something that is no key."; done    # root's gpg gets these words
fi
mkdir -p "$ring"; umask 077

if [[ $2 == here ]]; then
    (( EUID )) || [[ -n ${DYNOS_SUDO:-} ]] || stop "not as root. This asks for sudo where it is needed."
    # Root runs gpg and a few programs of the system, with these words, and no script that the user could have changed.
    g() { "${sudo[@]}" /usr/bin/gpg --homedir "$here" --batch --quiet --pinentry-mode loopback --passphrase '' "$@"; }
    finish() { trap - EXIT; "${sudo[@]}" -n /usr/bin/gpgconf --homedir "$here" --kill all >/dev/null 2>&1 || true; "${sudo[@]}" -k; }
    fetch() { g --import "$here/reserve.asc"; }
    paper() { "${sudo[@]}" /usr/bin/cat "$here/openpgp-revocs.d/$1.rev"; }
    # The second key goes out of the ring into its file, which is read again before anything is removed.
    drawer() {
        g --yes --armor --output "$here/reserve.new" --export-secret-keys "$2"
        [[ $(g --with-colons --show-keys "$here/reserve.new" | awk -F: '$1 == "sec" { s = 1 } $1 == "fpr" && s { print $10; exit }') == "$2" ]] || stop "the copy of the second key cannot be read."
        "${sudo[@]}" /usr/bin/mv "$here/reserve.new" "$here/reserve.asc"; sync -f "$(dirname "$here")"
        g --yes --delete-secret-keys "$2"
    }
    [[ $1 == make || $(stat -c '%u %a' "$here" 2>/dev/null) == "$owner 700" ]] || stop "$here is not there, or not only root's."
    "${sudo[@]}" -v || stop "nothing was changed."
    trap 'finish; [[ $1 == renew ]] || echo "Nobody knows a key from this try yet. Before the next one: sudo rm -r $here" >&2' EXIT
    [[ $1 == renew ]] || "${sudo[@]}" /usr/bin/mkdir -m 700 "$here"      # not -p: it has to be a new one
else
    stick=$2
    [[ -d $stick && -w $stick ]] || stop "$stick is no folder that can be written to."
    mkdir -p "$GNUPGHOME"
    [[ $(stat -c %d "$stick") != $(stat -c %d "$GNUPGHOME") ]] || stop "$stick is on the same disk as the keys. Take a USB stick."
    g() { gpg "$@"; }
    fetch() { gpg --import "$stick/dynos-keys.asc"; }
    paper() { cat "$stick/$1.rev"; }
    # The drawer: both keys and the papers that take them back, read again before anything is removed here.
    drawer() {
        [[ -f $GNUPGHOME/openpgp-revocs.d/$1.rev ]] || { mkdir -p "$GNUPGHOME/openpgp-revocs.d"; cp "$stick/$1.rev" "$GNUPGHOME/openpgp-revocs.d/"; }
        gpg --armor --export-secret-keys "$1" "$2" > "$stick/dynos-keys.new"
        cp "$GNUPGHOME/openpgp-revocs.d/$1.rev" "$GNUPGHOME/openpgp-revocs.d/$2.rev" "$stick/"; sync -f "$stick"
        [[ $(gpg --batch --with-colons --show-keys "$stick/dynos-keys.new" | grep -c '^sec:') == 2 ]] || stop "the copy on $stick cannot be read."
        mv "$stick/dynos-keys.new" "$stick/dynos-keys.asc"; sync -f "$stick"
        gpg --batch --yes --delete-secret-keys "$2"
    }
fi

secret() { g --batch --with-colons --list-secret-keys "$1" >/dev/null 2>&1; }
key() { g --batch --yes --status-fd 1 --quick-generate-key "$1" ed25519 sign never | sed -n 's/^\[GNUPG:\] KEY_CREATED P //p'; }
public() {
    g --batch --yes --export "$@" > "$ring/dynos.gpg"; printf '%s:4:\n' "$1" "$2" > "$ring/dynos-trusted"; chmod 644 "$ring"/dynos*
}

if [[ $1 == make ]]; then
    first=$(key "dynOS packages"); second=$(key "dynOS packages, reserve"); [[ -n $first && -n $second ]] || stop "gpg made no key."
    drawer "$first" "$second"; : > "$ring/dynos-revoked"; public "$first" "$second"
else
    secret "${was[1]}" || fetch
    secret "${was[1]}" || stop "the second key is not where it should be ($2)."
    back=$(paper "${was[0]}") || stop "the paper that takes the first key back is missing (${was[0]}.rev)."
    sed 's/^:---/---/' <<< "$back" | g --import
    second=$(key "dynOS packages, reserve"); [[ -n $second ]] || stop "gpg made no key."
    drawer "${was[1]}" "$second"; echo "${was[0]}" >> "$ring/dynos-revoked"
    mapfile -t gone < "$ring/dynos-revoked"; public "${was[1]}" "$second" "${gone[@]}"
    if secret "${was[0]}"; then g --batch --yes --delete-secret-keys "${was[0]}"; fi
fi
echo "Done. Commit $ring, publish, then sign with tools/sign-updates.sh."
if [[ $2 == here ]]; then
    finish
    echo "Both keys are on this laptop and nowhere else ($here). If it is lost or its disk breaks, both are gone, and no installed dynOS takes an update any more until it is told by hand. A copy on a USB stick, which has no password: sudo tar -C $(dirname "$here") -cf STICK/dynos-keys.tar $(basename "$here")"
else
    echo "Copy $stick to a second stick and put both away."
fi
