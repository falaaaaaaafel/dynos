// DynOS login screen. Sizes, colors, and motion follow DynoShell's lock screen
// (components/lock): padlock pill, date, clock, account picture, password field, power buttons.
import QtQuick
import QtQuick.Effects

Rectangle {
    id: root
    width: 1280; height: 800
    color: "#12151C"

    readonly property string fontFamily: "Inter"
    readonly property bool isPrimary: primaryScreen
    property int account: userModel.lastIndex >= 0 ? userModel.lastIndex : 0
    property string accountName: ""
    property bool checking: false
    property bool succeeded: false
    property string message: ""
    property string pendingAction: ""
    property int battery: -1
    property bool charging: false

    readonly property var power: ({
        sleep: { label: "Sleep", title: "Sleep now?" },
        restart: { label: "Restart", title: "Restart this Mac?" },
        shutdown: { label: "Shut Down", title: "Shut down this Mac?" }
    })

    function login() {
        if (checking || accountName === "" || password.length === 0) return
        checking = true; message = ""
        sddm.login(accountName, password.text, sessionModel.lastIndex >= 0 ? sessionModel.lastIndex : 0)
        password.clear()
    }
    function runAction(action) {
        pendingAction = ""; password.forceActiveFocus()
        if (action === "sleep") sddm.suspend(); else if (action === "restart") sddm.reboot(); else if (action === "shutdown") sddm.powerOff()
    }
    function initials(name) {
        var words = name.trim().split(/\s+/).filter(function (w) { return w !== "" })
        return words.length === 0 ? "?" : (words[0].charAt(0) + (words.length > 1 ? words[words.length - 1].charAt(0) : "")).toUpperCase()
    }
    function readFile(file, done) {
        var x = new XMLHttpRequest()
        x.onreadystatechange = function () { if (x.readyState === XMLHttpRequest.DONE) done(String(x.responseText || "").trim()) }
        try { x.open("GET", "file://" + config.battery + "/" + file); x.send() } catch (e) { }
    }

    Connections {
        target: sddm
        function onLoginFailed() { root.checking = false; root.message = "Wrong password. Try again."; password.forceActiveFocus(); shake.restart() }
        function onLoginSucceeded() { root.succeeded = true }
    }

    // Background: the picture, blurred and darkened as much as on the lock screen
    Item {
        anchors.fill: parent; clip: true
        Image {
            id: picture
            anchors { fill: parent; margins: -96 }
            source: "file://" + config.background
            fillMode: Image.PreserveAspectCrop; sourceSize.width: 1280; visible: false
        }
        MultiEffect { anchors.fill: picture; source: picture; autoPaddingEnabled: false; blurEnabled: true; blur: 1; blurMax: 64; saturation: 0.15 }
        Rectangle { anchors.fill: parent; color: "black"; opacity: 0.24 }
    }

    Item {
        id: content
        anchors.fill: parent; visible: root.isPrimary
        opacity: 0
        NumberAnimation on opacity { from: 0; to: 1; duration: 420; easing.type: Easing.OutCubic }

        // Padlock pill, in the place of the Island
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 15; width: 57; height: 35; radius: 17.5
            color: "black"; border { width: 1; color: Qt.rgba(1, 1, 1, 0.09) }
            Item {
                id: padlock
                readonly property real u: 16
                property real opened: root.succeeded ? 1 : 0
                Behavior on opened { NumberAnimation { duration: 260; easing.type: Easing.OutBack } }
                width: u; height: u; anchors.centerIn: parent
                Item {
                    x: (padlock.u - width) / 2; y: padlock.u * 0.06 - padlock.opened * padlock.u * 0.3
                    width: padlock.u * 0.52; height: padlock.u * 0.62; clip: true
                    Rectangle { width: parent.width; height: parent.width; radius: width / 2; color: "transparent"; border { width: 2.1; color: "white" } }
                    Rectangle { y: parent.width / 2; width: 2.1; height: parent.height - y; color: "white" }
                    Rectangle { x: parent.width - width; y: parent.width / 2; width: 2.1; height: parent.height - y; color: "white" }
                }
                Rectangle {
                    x: (padlock.u - width) / 2; y: padlock.u - height; width: padlock.u * 0.78; height: padlock.u * 0.56; radius: padlock.u * 0.14; color: "white"
                    Rectangle { width: 2; height: 2; radius: 1; anchors.centerIn: parent; color: "black" }
                }
            }
        }

        // Battery
        Row {
            anchors { top: parent.top; right: parent.right; topMargin: 14; rightMargin: 20 }
            spacing: 12; visible: root.battery >= 0
            Text { anchors.verticalCenter: parent.verticalCenter; text: root.battery + "%"; color: "white"; font { family: root.fontFamily; pixelSize: 13; weight: Font.Medium } }
            Item {
                anchors.verticalCenter: parent.verticalCenter; width: 25; height: 13
                Rectangle { width: 22.6; height: 13; radius: 4.2; color: root.charging ? "#9DBFA6" : root.battery <= 20 ? "#BCA3A1" : "#9A9AA2" }
                Item {
                    width: 22.6 * root.battery / 100; height: 13; clip: true
                    Rectangle { width: 22.6; height: 13; radius: 4.2; color: root.charging ? "#32D65F" : root.battery <= 20 ? "#FF6B61" : "white" }
                }
                Rectangle { x: 23.4; y: 4.2; width: 1.6; height: 4.6; radius: 0.8; color: root.battery >= 100 ? "white" : "#9A9AA2" }
            }
        }

        // Date and clock
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.height * 0.085 - (root.succeeded ? 90 : 0)
            opacity: root.succeeded ? 0 : 1
            Behavior on y { NumberAnimation { duration: 420; easing.type: Easing.InCubic } }
            Behavior on opacity { NumberAnimation { duration: 320 } }
            Text { id: date; anchors.horizontalCenter: parent.horizontalCenter; color: Qt.rgba(1, 1, 1, 0.9); font { family: root.fontFamily; pixelSize: Math.round(Math.max(18, Math.min(28, root.height * 0.024))); weight: Font.DemiBold } }
            Text { id: clock; anchors.horizontalCenter: parent.horizontalCenter; color: Qt.rgba(1, 1, 1, 0.94); font { family: root.fontFamily; pixelSize: Math.round(Math.max(78, Math.min(160, root.height * 0.14))); weight: Font.Bold; letterSpacing: -2 } }
        }

        // Account and password
        Column {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: powerButtons.top; bottomMargin: Math.max(40, root.height * 0.07) }
            spacing: 10
            opacity: root.succeeded ? 0 : root.pendingAction !== "" ? 0.35 : 1
            Behavior on opacity { NumberAnimation { duration: 240 } }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter; spacing: 30
                Repeater {
                    model: userModel
                    delegate: Column {
                        id: card
                        required property int index
                        required property string name
                        required property string realName
                        readonly property bool selected: index === root.account
                        readonly property string shownName: realName !== "" ? realName : name
                        onSelectedChanged: if (selected) root.accountName = name
                        Component.onCompleted: if (selected) root.accountName = name
                        spacing: 10; opacity: selected ? 1 : 0.45
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 72; height: 72; radius: 36
                            gradient: Gradient { GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.42) } GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0.22) } }
                            border { width: 1; color: Qt.rgba(1, 1, 1, 0.25) }
                            Text { anchors.centerIn: parent; text: root.initials(card.shownName); color: "white"; font { family: root.fontFamily; pixelSize: 27; weight: Font.DemiBold } }
                            MouseArea { anchors.fill: parent; onClicked: { root.account = card.index; root.message = ""; password.clear(); password.forceActiveFocus() } }
                        }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: card.shownName; color: "white"; font { family: root.fontFamily; pixelSize: 17; weight: Font.DemiBold } }
                    }
                }
            }

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 220; height: 34; radius: 17
                color: Qt.rgba(1, 1, 1, password.activeFocus ? 0.26 : 0.2); border { width: 1; color: Qt.rgba(1, 1, 1, password.activeFocus ? 0.32 : 0.18) }
                transform: Translate { id: offset }
                SequentialAnimation {
                    id: shake
                    NumberAnimation { target: offset; property: "x"; to: -10; duration: 55 }
                    NumberAnimation { target: offset; property: "x"; to: 9; duration: 75 }
                    NumberAnimation { target: offset; property: "x"; to: -6; duration: 75 }
                    NumberAnimation { target: offset; property: "x"; to: 3; duration: 65 }
                    NumberAnimation { target: offset; property: "x"; to: 0; duration: 55 }
                }
                Text { anchors.centerIn: parent; visible: password.length === 0 && !root.checking; text: "Enter Password"; color: Qt.rgba(1, 1, 1, 0.62); font { family: root.fontFamily; pixelSize: 13 } }
                TextInput {
                    id: password
                    anchors { left: parent.left; right: submit.left; leftMargin: 16; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    echoMode: TextInput.Password; passwordCharacter: "\u2022"; passwordMaskDelay: 0; selectByMouse: false
                    horizontalAlignment: TextInput.AlignHCenter; clip: true; focus: true; readOnly: root.checking
                    color: "white"; selectionColor: Qt.rgba(1, 1, 1, 0.3); font { family: root.fontFamily; pixelSize: 15; letterSpacing: 1.5 }
                    onTextEdited: root.message = ""
                    Keys.onReturnPressed: root.pendingAction !== "" ? root.runAction(root.pendingAction) : root.login()
                    Keys.onEnterPressed: root.pendingAction !== "" ? root.runAction(root.pendingAction) : root.login()
                    Keys.onEscapePressed: { clear(); root.pendingAction = "" }
                }
                Item {
                    id: submit
                    width: 24; height: 24; anchors { right: parent.right; rightMargin: 5; verticalCenter: parent.verticalCenter }
                    Rectangle {
                        anchors.fill: parent; radius: 12; color: Qt.rgba(1, 1, 1, arrow.containsMouse ? 0.42 : 0.3)
                        opacity: password.length > 0 ? 1 : 0; scale: password.length > 0 ? 1 : 0.6
                        Behavior on opacity { NumberAnimation { duration: 140 } }
                        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
                        Image { anchors.centerIn: parent; width: 14; height: 14; sourceSize: Qt.size(28, 28); source: "arrow.svg" }
                        MouseArea { id: arrow; anchors.fill: parent; hoverEnabled: true; enabled: password.length > 0; cursorShape: Qt.PointingHandCursor; onClicked: root.login() }
                    }
                    Image {
                        anchors.centerIn: parent; width: 16; height: 16; sourceSize: Qt.size(32, 32); source: "spinner.svg"; visible: root.checking && !root.succeeded
                        RotationAnimation on rotation { running: root.checking; from: 0; to: 360; duration: 900; loops: Animation.Infinite }
                    }
                }
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: root.message !== "" ? root.message : keyboard.capsLock ? "Caps Lock is on" : " "
                color: root.message !== "" ? "#FFC4BF" : Qt.rgba(1, 1, 1, 0.8); font { family: root.fontFamily; pixelSize: 12 }
            }
        }

        // Sleep, restart, shut down
        Row {
            id: powerButtons
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Math.max(26, root.height * 0.04) }
            spacing: 34; opacity: root.succeeded ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: 240 } }
            Repeater {
                model: [ { icon: "sleep.svg", action: "sleep" }, { icon: "restart.svg", action: "restart" }, { icon: "shutdown.svg", action: "shutdown" } ]
                delegate: Column {
                    id: powerButton
                    required property var modelData
                    spacing: 7
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 40; height: 40; radius: 20
                        color: Qt.rgba(1, 1, 1, area.pressed ? 0.34 : area.containsMouse ? 0.26 : 0.18); border { width: 1; color: Qt.rgba(1, 1, 1, 0.16) }
                        Behavior on color { ColorAnimation { duration: 120 } }
                        Image { anchors.centerIn: parent; width: 20; height: 20; sourceSize: Qt.size(40, 40); source: powerButton.modelData.icon }
                        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: root.pendingAction = powerButton.modelData.action }
                    }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: root.power[powerButton.modelData.action].label; color: Qt.rgba(1, 1, 1, 0.85); font { family: root.fontFamily; pixelSize: 11; weight: Font.Medium } }
                }
            }
        }

        // Power button confirmation
        Rectangle {
            anchors.centerIn: parent
            width: 300; height: 118; radius: 22; visible: root.pendingAction !== ""
            color: Qt.rgba(0.12, 0.12, 0.14, 0.82); border { width: 1; color: Qt.rgba(1, 1, 1, 0.14) }
            Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 24 } text: root.pendingAction !== "" ? root.power[root.pendingAction].title : ""; color: "white"; font { family: root.fontFamily; pixelSize: 15; weight: Font.DemiBold } }
            Row {
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 18 }
                spacing: 10
                Repeater {
                    model: ["no", "yes"]
                    delegate: Rectangle {
                        id: choice
                        required property string modelData
                        readonly property bool yes: modelData === "yes"
                        width: 118; height: 32; radius: 16; color: yes ? Qt.rgba(1, 1, 1, 0.92) : Qt.rgba(1, 1, 1, 0.16)
                        Text { anchors.centerIn: parent; text: choice.yes ? (root.pendingAction !== "" ? root.power[root.pendingAction].label : "") : "Cancel"; color: choice.yes ? "#111114" : "white"; font { family: root.fontFamily; pixelSize: 13; weight: Font.DemiBold } }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: choice.yes ? root.runAction(root.pendingAction) : root.runAction("") }
                    }
                }
            }
        }
    }

    Timer {
        interval: 1000; running: true; repeat: true; triggeredOnStart: true
        readonly property var days: ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"]
        readonly property var months: ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
        onTriggered: { var t = new Date(); clock.text = Qt.formatTime(t, "HH:mm"); date.text = days[t.getDay()] + " " + t.getDate() + " " + months[t.getMonth()] }
    }
    Timer {
        interval: 30000; running: true; repeat: true; triggeredOnStart: true
        onTriggered: {
            root.readFile("capacity", function (s) { root.battery = /^[0-9]{1,3}$/.test(s) ? Math.min(100, parseInt(s)) : -1 })
            root.readFile("status", function (s) { root.charging = s === "Charging" })
        }
    }
    Component.onCompleted: password.forceActiveFocus()
}
