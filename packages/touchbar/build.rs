//! The line icons are those of the desktop, taken from its own file, so that they are always the same.
fn main() {
    let own = concat!(env!("CARGO_MANIFEST_DIR"), "/../../profile/airootfs/usr/share/dynos/shell/look/glyphs.js");
    let file = std::env::var("DYNOS_GLYPHS").unwrap_or_else(|_| own.to_string());
    println!("cargo:rustc-env=DYNOS_GLYPHS={file}");
    println!("cargo:rerun-if-changed={file}");
    println!("cargo:rerun-if-env-changed=DYNOS_GLYPHS");
}
