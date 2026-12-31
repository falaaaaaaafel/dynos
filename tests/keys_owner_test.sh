#!/usr/bin/env bash
# sign-keys runs as root over the fonts that people keep in their home folders. Somebody there must not be able to lead it to other files.
# usage: keys_owner_test.sh     Everything happens in a namespace of its own, with a made-up /home; no password, and nothing outside changes.
[[ ${1:-} == inside ]] || exec unshare --map-auto --map-root-user --mount bash "$(realpath "$0")" inside "$(realpath "$(dirname "$0")/..")"
set -u; failed=0
ok() { if eval "$2"; then echo "OK     $1"; else echo "FAILED $1"; failed=1; fi; }
mount -t tmpfs none /mnt && mkdir /mnt/repo && mount --bind "$2" /mnt/repo && mount -t tmpfs none /home || exit 1
font=$(fc-match -f '%{file}' monospace); fonts=/home/eve/.fonts; name=$(basename "$font")
mkdir -p "$fonts"; python3 -c 'import sys; from fontTools.ttLib import TTFont; f = TTFont(sys.argv[1]); "dyOS" in f and f.__delitem__("dyOS"); [f.save(p) for p in sys.argv[2:]]' "$font" "$fonts/$name" "$fonts/other.ttf"     # as new
was=$(stat -c %s "$fonts/$name")
echo "root only" > /home/victim; chmod 600 /home/victim
ln -s /home/victim "$fonts/.$name.dynos"                      # the name that sign-keys writes to first
chown -R 1000:1000 /home/eve; chmod 640 "$fonts/$name"
cd /mnt/repo; python3 -B /mnt/repo/profile/airootfs/usr/local/lib/dynos/sign-keys --all
ok "a file of root is not written to" '[[ $(cat /home/victim) == "root only" ]]'
ok "and still belongs to root" '[[ $(stat -c "%u %a" /home/victim) == "0 600" ]]'
ok "the other font draws the keys of a Mac all the same" '[[ $(stat -c %s "$fonts/other.ttf") != "$was" ]]'
ok "and the fonts still belong to their owner" '[[ $(stat -c "%u:%g %a" "$fonts/$name") == "1000:1000 640" && $(stat -c %u:%g "$fonts/other.ttf") == 1000:1000 ]]'
ok "nothing is left behind" '[[ -z $(find "$fonts" -name "*.dynos") ]]'
exit $failed
