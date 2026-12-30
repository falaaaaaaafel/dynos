#!/usr/bin/env bash
# Runs the projects' own tests for every package that our patches touch, and the tests of our crate. Must run as root on Arch
# Linux with the network; about half an hour to an hour per app on four cores.
# Usage: tests/crafts/own_tests.sh RESULTS APP...      PLAIN=1 runs them without our patches, to tell our mistakes from theirs.
# The texts are not changed here (prepare.py --finish): their tests compare with the English texts of upstream.
set -Eeuo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd); crafts=$(realpath "$here/../../packages/crafts")
mkdir -p "$1"; results=$(realpath "$1"); shift
id builder >/dev/null 2>&1 || useradd -m builder
needs=$(CRAFT=theorem startdir="$crafts" bash -c 'source "$startdir/PKGBUILD"; echo "${depends[@]}" "${makedepends[@]}"')
# shellcheck disable=SC2086
pacman -S --noconfirm --needed base-devel git dbus mesa vulkan-swrast ttf-liberation $needs
# Read here, so that the version is written once.
toolchain=$(sed -n 's/^export RUSTUP_TOOLCHAIN=//p' "$crafts/PKGBUILD")
failed=()
for app in "$@"; do
    work=$(mktemp -d "/home/builder/$app.XXXX"); cp -r "$crafts" "$work/crafts"
    cat > "$work/run.sh" <<'RUN'
set -Eeuo pipefail
app=$1; work=$2; crafts=$work/crafts
rustup toolchain install "$RUSTUP_TOOLCHAIN" --profile minimal --no-self-update
python -B "$crafts/prepare.py" "$app" "$work" --patched
python -B "$crafts/prepare.py" "$app" "$work" --changed > "$work/changed"
export CARGO_NET_GIT_FETCH_WITH_CLI=true RUSTFLAGS=--cap-lints=warn CARGO_INCREMENTAL=0 CARGO_PROFILE_DEV_DEBUG=0 CARGO_PROFILE_TEST_DEBUG=0
if [[ -d $work/i18n ]]; then export CRAFT_I18N_DIR="$work/i18n" CRAFT_I18N_REQUIRED=1; fi
if [[ -n ${PLAIN:-} ]]; then
    git -C "$work/app" reset -q --hard; git -C "$work/libs" reset -q --hard; git -C "$work/libs" clean -qfdx
    sed -i '/craft-dynos/d' "$work/changed"
else export GIT_CONFIG_GLOBAL="$work/gitconfig"; fi
bad=0
for part in app libs; do
    mapfile -t names < <(sed -n "s/^$part /-p\n/p" "$work/changed")
    (( ${#names[@]} )) || continue
    cd "$work/$part"
    cargo metadata --format-version 1 > /dev/null
    if [[ -z ${PLAIN:-} && $part == app ]]; then python -B "$crafts/prepare.py" "$app" "$work" --lock; fi
    echo "== $part: ${names[*]}"
    dbus-run-session -- cargo test --locked --no-fail-fast "${names[@]}" || bad=1
    # The next part needs the disk.
    cargo clean
done
exit $bad
RUN
    chown -R builder: "$work"
    if sudo -u builder env RUSTUP_TOOLCHAIN="$toolchain" PLAIN="${PLAIN:-}" bash "$work/run.sh" "$app" "$work" > "$results/$app-own-tests.log" 2>&1; then
        echo "OK      $app: the tests of $(wc -l < "$work/changed") packages"
    else
        failed+=("$app"); echo "FAILED  $app"; grep -E '^(error|test .* FAILED|    [a-z_:0-9]+$)' "$results/$app-own-tests.log" | sort -u | head -60 || true; tail -n 30 "$results/$app-own-tests.log"
    fi
    grep -E '^test result' "$results/$app-own-tests.log" | awk '{ passed += $4; failed += $6; ignored += $8 } END { print "        passed " passed+0 ", failed " failed+0 ", ignored " ignored+0 }' || true
    rm -rf "${work:?}"
done
(( ${#failed[@]} == 0 ))
