#!/usr/bin/env bash
# Signs the packages that GitHub has built, here, with the key that never leaves this computer, and puts them where an installed dynOS
# looks for them. Usage: tools/sign-updates.sh     after .github/workflows/publish-updates.yml; asks before it signs
#   release "updates"   what Actions made, without a signature. A dynOS that does not know the key yet still takes its updates there
#   release "signed"    the same packages, each with its signature, and the list signed too. Everybody else looks only there
# A package that was signed once stays as it is as long as its version does, also when Actions has built it again.
# The key is root's (signing-key.sh make here): sudo asks once, after the question. Root runs only gpg itself, never this script or repo-add,
# which a program of the user could change: the file goes in, its signature comes out. To look at a signature the public half is enough.
# Or it is the user's own, behind its password (signing-key.sh make FOLDER): then gpg asks, and sudo is not needed.
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); ring=$root/profile/airootfs/usr/share/pacman/keyrings
export GNUPGHOME=${DYNOS_KEYS:-$HOME/.local/share/dynos-keys} LC_ALL=C GPG_TTY=$(tty || true)
repo=falaaaaaaafel/dynos; from=${DYNOS_RELEASES:-https://github.com/$repo/releases/download}
work=${XDG_CACHE_HOME:-$HOME/.cache}/dynos-sign; mkdir -p "$work/packages"; cd "$work"
stop() { echo "STOPPED: $*" >&2; exit 1; }
[[ -s $ring/dynos-trusted ]] || stop "there is no key yet: tools/signing-key.sh make here"
key=$(head -1 "$ring/dynos-trusted" | cut -d: -f1); [[ $key =~ ^[0-9A-F]{40}$ ]] || stop "$ring/dynos-trusted names something that is no key."
here=/home/.dynos-keys owner=0 sudo=(/usr/bin/sudo) roots=
# For the tests: another folder, and something in the place of sudo. What is started like this cannot become root, whatever it is: in a
# folder that the user can write to, gpg would take its settings, and with them programs to start, from the user.
if [[ -n ${DYNOS_ROOT_KEYS:-}${DYNOS_SUDO:-} ]]; then here=${DYNOS_ROOT_KEYS:?} owner=$EUID sudo=(setpriv --no-new-privs "${DYNOS_SUDO:?}"); fi
if ! gpg --batch --list-secret-keys "$key" >/dev/null 2>&1; then
    [[ -d $here ]] || stop "the key is not on this computer (tools/signing-key.sh says what to do)."
    [[ $(stat -c '%u %a' "$here") == "$owner 700" ]] || stop "$here is not only root's."
    (( EUID )) || [[ -n ${DYNOS_SUDO:-} ]] || stop "not as root. This asks for sudo where it is needed."
    roots=yes
fi

get() { curl -fL --retry 3 --no-progress-meter -o "$2.part" "$from/$1" && mv "$2.part" "$2"; }
ours() { local said; said=$(gpgv --keyring "$ring/dynos.gpg" --status-fd 1 "$1" "$2" 2>/dev/null) && [[ $'\n'$said == *$'\n'"[GNUPG:] VALIDSIG $key "* ]]; }
sign() {
    if [[ -n $roots ]]; then "${sudo[@]}" /usr/bin/gpg --homedir "$here" --batch --quiet --local-user "$key" --no-armor --detach-sign -o - < "$1" > "$1.sig"
    else gpg --yes --local-user "$key" --no-armor --detach-sign --output "$1.sig" "$1"; fi
    ours "$1.sig" "$1" || stop "$1 was not signed."
}
# What sudo was asked for ends with the last signature: nothing else in this terminal can use it afterwards.
finish() { trap - EXIT; "${sudo[@]}" -n /usr/bin/gpgconf --homedir "$here" --kill all >/dev/null 2>&1 || true; "${sudo[@]}" -k; }
listed() { bsdtar -xOf "$1" '*/desc' | awk '/^%/ { k = $0; next } k == "%FILENAME%" && NF { f = $0 } k == "%SHA256SUM%" && NF { print f, $0 }' | sort; }

get updates/dynos.db new.db || stop "there is nothing in the release \"updates\"."
rm -f old.db old.db.sig; get signed/dynos.db old.db 2>/dev/null && get signed/dynos.db.sig old.db.sig 2>/dev/null || true
declare -A was=() want=() at=()
if [[ -f old.db.sig ]] && ours old.db.sig old.db; then
    while read -r f sum; do was[$f]=$sum; done < <(listed old.db)
else
    echo "Nothing is there yet that this key has signed: all packages are new."
fi
fresh=(); again=0
while read -r f sum; do
    [[ $f =~ ^[A-Za-z0-9][A-Za-z0-9._+-]*\.pkg\.tar\.zst$ && $sum =~ ^[0-9a-f]{64}$ ]] || stop "the list names something that is no package: $f"
    want[$f]=${was[$f]:-$sum}; at[$f]=updates
    if [[ -n ${was[$f]:-} ]]; then at[$f]=signed; [[ ${was[$f]} == "$sum" ]] || again=$((again + 1)); else fresh+=("$f"); fi
done < <(listed new.db)
(( ${#want[@]} )) || stop "the list is empty."
gone=(); for f in "${!was[@]}"; do [[ -n ${want[$f]:-} ]] || gone+=("$f"); done
(( ! again )) || echo "  $again built again under the same version: they stay as they were signed. Raise pkgrel where that is not meant."
if (( ! ${#fresh[@]} && ! ${#gone[@]} )); then echo "Nothing to do."; exit 0; fi

# Everything is here before the question, so that the list below is exact, and the signatures follow each other without a wait.
for f in "${!want[@]}"; do
    p=packages/$f
    [[ -f $p && $(sha256sum < "$p") == "${want[$f]}  -" ]] || { echo "Downloading $f"; get "${at[$f]}/$f" "$p" || stop "$f could not be downloaded."; rm -f "$p.sig"; }
    [[ $(sha256sum < "$p") == "${want[$f]}  -" ]] || stop "$f is not what the list says."
    # One that was signed before has its signature there. If not, it gets a new one, and is in the list like the others.
    [[ ${at[$f]} == updates ]] || ours "$p.sig" "$p" || { get "signed/$f.sig" "$p.sig" 2>/dev/null && ours "$p.sig" "$p"; } || fresh+=("$f")
done
echo "To be signed with $key:"
printf '  new   %s\n' "${fresh[@]:-nothing}"; (( ! ${#gone[@]} )) || printf '  gone  %s\n' "${gone[@]}"
echo "  and the list that names all ${#want[@]} packages"
read -rp "Sign this and give it to everybody? [y/N] " yes; [[ $yes == [yY]* ]] || stop "nothing was signed."

if [[ -n $roots ]]; then
    "${sudo[@]}" -v || stop "nothing was signed."
    trap finish EXIT
    "${sudo[@]}" /usr/bin/gpg --homedir "$here" --batch --list-secret-keys "$key" >/dev/null 2>&1 || stop "the key is not in $here (tools/signing-key.sh says what to do)."
fi
rm -rf repo; mkdir repo
for f in "${!want[@]}"; do p=packages/$f; ours "$p.sig" "$p" || sign "$p"; ln "$p" "$p.sig" repo/; done
repo-add -q repo/dynos.db.tar.gz repo/*.pkg.tar.zst
for x in db files; do rm -f "repo/dynos.$x"; mv "repo/dynos.$x.tar.gz" "repo/dynos.$x"; sign "repo/dynos.$x"; done
[[ -z $roots ]] || finish

# The packages first and the list last: at no moment does the list name a package that is not there.
cd repo
gh release view signed --repo "$repo" >/dev/null 2>&1 || gh release create signed --repo "$repo" --prerelease --title "Signed updates of dynOS" \
    --notes "The parts of dynOS that an installed system gets with Settings > General > Software Update. Nothing to download by hand."
(( ! ${#fresh[@]} )) || gh release upload signed --repo "$repo" --clobber "${fresh[@]}" "${fresh[@]/%/.sig}"
gh release upload signed --repo "$repo" --clobber dynos.files dynos.files.sig dynos.db.sig dynos.db
# What no list names any more goes, but not before a day has passed: somebody may be downloading it now.
gh release view signed --repo "$repo" --json assets -q '.assets[] | select((now - (.createdAt | fromdateiso8601)) > 86400) | .name' | while read -r f; do
    [[ -e $f ]] || gh release delete-asset signed "$f" --repo "$repo" --yes; done
cd ..; get signed/dynos.db there.db && get signed/dynos.db.sig there.db.sig && ours there.db.sig there.db || stop "what is there now is not what was signed. Run this again."
for p in packages/*.zst; do [[ -n ${want[${p#packages/}]:-} ]] || rm -f "$p" "$p.sig"; done
echo "Done: ${#want[@]} packages, ${#fresh[@]} of them new."
