import QtQuick
import org.dynos.quantum

// The page alone, with a bit of everything that it can show.
Rectangle {
    id: scene
    implicitWidth: 860
    implicitHeight: 420
    color: desk.dark ? "#1e1e20" : "#ffffff"
    function at(t) {}
    Term {
        anchors.fill: parent
        focus: true
        size: 13
        theme: desk.dark ? ({ text: "#e8e8ea", ground: "#1e1e20", cursor: "#e8e8ea" }) : ({ text: "#1d1d1f", ground: "#ffffff", cursor: "#1d1d1f" })
        session: host.open(["/usr/bin/python3", "-u", Qt.resolvedUrl("shapes.py").toString().replace("file://", "")], "/")
    }
}
