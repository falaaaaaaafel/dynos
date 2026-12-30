import QtQuick
import "../../shell/kit"

AppWindow {
    id: window
    width: 680
    height: 520
    minimumWidth: 620
    minimumHeight: 500
    title: "Install dynOS"
    heading: ""
    frame.sideShown: false
    onClosing: close => { if (setup.working) close.accepted = false }   // half a system is none
    Component.onCompleted: desk.offer(window, () => JSON.stringify([{ title: "File", items: [{ id: "close", label: "Close Window", key: "⌘W", off: setup.working || undefined }] }]), () => window.close())
    Shortcut { sequence: "Ctrl+W"; onActivated: window.close() }
    Connections { target: setup; function onOver(good) { desk.sound(good ? "complete" : "dialog-error"); desk.tell(-1) } function onChanged() { if (setup.working) desk.tell(setup.done) } }

    InstallerView {
        anchors { fill: parent; topMargin: window.frame.barHeight }
        look: window.look
        setup: window.work
        focus: true
        onLeave: window.close()
    }
    readonly property var work: setup
}
