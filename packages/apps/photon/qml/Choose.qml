import QtQuick
import QtQuick.Dialogs

// The dialogs for files, where the desktop has none of its own (no xdg-desktop-portal).
Item {
    id: choose
    signal given(var uris)
    function put(what) {
        const d = what.mode === "folder" ? folder : file
        d.title = what.title
        if (d === file) { file.fileMode = what.mode === "save" ? FileDialog.SaveFile : what.mode === "many" ? FileDialog.OpenFiles : FileDialog.OpenFile; file.nameFilters = what.filters }
        if (what.path) { if (what.mode === "save") { file.currentFolder = photon.url(what.path.slice(0, what.path.lastIndexOf("/"))); file.selectedFile = photon.url(what.path) } else d.currentFolder = photon.url(what.path) }
        d.open()
    }
    FileDialog { id: file; onAccepted: choose.given(selectedFiles.map(String)); onRejected: choose.given([]) }
    FolderDialog { id: folder; onAccepted: choose.given([String(selectedFolder)]); onRejected: choose.given([]) }
}
