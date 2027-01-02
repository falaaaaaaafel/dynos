import QtQuick

// Lies between something that has to be answered first and all that is below it: no press, drag or scroll gets through. A MouseArea alone
// does not hold: when a handler above it, the button of a sheet, takes a press passively, Qt passes the MouseArea over and asks the
// handlers below it, so that one click presses two buttons. For that case there is a handler right below it that keeps the press.
// They lie in an Item because `enabled` of a MouseArea is its own and does not reach what is in it.
Item {
    id: shield
    property alias hoverEnabled: area.hoverEnabled
    property int but: 0                   // buttons that do get through
    signal touched()                      // pressed where nothing lies on it
    TapHandler {
        acceptedButtons: Qt.AllButtons & ~shield.but
        gesturePolicy: TapHandler.WithinBounds
        grabPermissions: PointerHandler.ApprovesTakeOverByAnything // a slider above it still slides, a text still holds
    }
    MouseArea {
        id: area
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons & ~shield.but
        preventStealing: true             // nor does something below it that drags take what began here
        onWheel: w => w.accepted = true
        onPressed: shield.touched()
    }
}
