---
name: pkgbuild
description: Writes a PKGBUILD for Arch Linux.
words: write/make/create/generate/give pkgbuild, pkgbuild for/untuk, write/make/create arch package for, tulis/tuliskan/buat/buatkan/buatin/bikin/bikinkan pkgbuild, buat/buatkan/bikin paket arch untuk
input: selection, clipboard, nothing
gives: code
most: 600
---
Write a PKGBUILD for Arch Linux for the program that is named.

Rules:
- What you do not know stays visible: url='https://example.org/FILL-IN', sha256sums=('SKIP') with the comment "run updpkgsums".
- "$srcdir" and "$pkgdir" always in double quotes. Install only into "$pkgdir".
- depends: what it needs to run. makedepends: what it needs to be built (cmake, go, rust, python-build).
- arch=(any) for scripts, arch=(x86_64) for what is compiled.
- No sudo, no pacman inside.

Example:
```bash
pkgname=hello
pkgver=1.0
pkgrel=1
pkgdesc='Says hello'
arch=(x86_64)
url='https://example.org/FILL-IN'
license=(MIT)
source=("$url/$pkgname-$pkgver.tar.gz")
sha256sums=('SKIP')  # run updpkgsums
build() {
    cd "$pkgname-$pkgver"
    make
}
package() {
    cd "$pkgname-$pkgver"
    make DESTDIR="$pkgdir" PREFIX=/usr install
}
```
