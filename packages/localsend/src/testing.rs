//! For the tests: a folder that goes with them.

use std::path::{Path, PathBuf};

pub struct Folder(PathBuf);

impl Folder {
    pub fn new() -> Folder {
        // Not in memory: some files are large.
        let root = Some(std::path::PathBuf::from("/var/tmp")).filter(|at| at.is_dir()).unwrap_or_else(std::env::temp_dir);
        let at = root.join(format!("localsend-test-{}", crate::wire::secret()));
        std::fs::create_dir_all(&at).expect("a folder for the test");
        Folder(at)
    }
    pub fn path(&self) -> &Path {
        &self.0
    }
}

impl Drop for Folder {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}
