import QtQuick
import "../../shell/kit"

// A button of the kit whose picture may be one of Prism's own.
GlassButton {
    id: button
    property string mark: ""
    property bool folds: false            // more is behind it: a small arrow says so
    implicitWidth: folds ? 40 : 32
    Mark { anchors { centerIn: parent; horizontalCenterOffset: button.folds ? -4 : 0 } name: button.mark; color: button.on ? "#ffffff" : button.look.text }
    Mark { visible: button.folds; anchors { right: parent.right; rightMargin: 5; verticalCenter: parent.verticalCenter } name: "chevron-down"; size: 9; line: 3; color: button.on ? "#ffffff" : button.look.quiet }
}
