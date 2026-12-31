#!/usr/bin/env bash
# build.sh TO: the two libraries for Mac apps, in the format of macOS, with the compiler and linker of LLVM.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd); to=$1; tcl=$to/Frameworks/Tcl.framework/Versions/8.5; mkdir -p "$tcl"
system=$(mktemp -d); trap 'rm -rf "$system"' EXIT      # the functions that they use of the C library, by name: enough for the linker
cat > "$system/libSystem.tbd" <<'TBD'
--- !tapi-tbd
tbd-version: 4
targets: [ x86_64-macos ]
install-name: '/usr/lib/libSystem.B.dylib'
exports:
  - targets: [ x86_64-macos ]
    symbols: [ _dlsym, _strcmp, _unsetenv, _malloc, _realloc, _free, dyld_stub_binder ]
...
TBD
library() {  # file, output, its own name, more
    clang -target x86_64-apple-macos10.13 -dynamiclib -nostdlib ${LD-"-fuse-ld=lld"} -Os -Wall -Wextra -fno-builtin -L"$system" -lSystem -install_name "$3" "${@:4}" "$here/$1" -o "$2"; }
library more.c "$to/more.dylib" /usr/share/dynos/mac/more.dylib
library tcl.c "$tcl/Tcl" /System/Library/Frameworks/Tcl.framework/Versions/8.5/Tcl -compatibility_version 8.5 -current_version 8.5.9
