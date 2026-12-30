// Layar masuk DynOS. Ukuran, warna, dan geraknya mengikuti layar kunci DynoShell
// (components/lock): pil gembok, tanggal, jam, foto akun, kotak sandi, tombol daya.
import QtQuick
import QtQuick.Effects

Rectangle {
    id: layar
    width: 1280; height: 800
    color: "#12151C"

    readonly property string huruf: "Inter"
    readonly property bool utama: primaryScreen
    property int akun: userModel.lastIndex >= 0 ? userModel.lastIndex : 0
    property string namaAkun: ""
    property bool memeriksa: false
    property bool berhasil: false
    property string pesan: ""
    property string konfirmasi: ""
    property int baterai: -1
    property bool mengisi: false

    readonly property var daya: ({
        tidur: { label: "Sleep", judul: "Sleep now?" },
        ulang: { label: "Restart", judul: "Restart this Mac?" },
        mati: { label: "Shut Down", judul: "Shut down this Mac?" }
    })

    function masuk() {
        if (memeriksa || namaAkun === "" || sandi.length === 0) return
        memeriksa = true; pesan = ""
        sddm.login(namaAkun, sandi.text, sessionModel.lastIndex >= 0 ? sessionModel.lastIndex : 0)
        sandi.clear()
    }
    function jalankan(aksi) {
        konfirmasi = ""; sandi.forceActiveFocus()
        if (aksi === "tidur") sddm.suspend(); else if (aksi === "ulang") sddm.reboot(); else if (aksi === "mati") sddm.powerOff()
    }
    function inisial(nama) {
        var k = nama.trim().split(/\s+/).filter(function (w) { return w !== "" })
        return k.length === 0 ? "?" : (k[0].charAt(0) + (k.length > 1 ? k[k.length - 1].charAt(0) : "")).toUpperCase()
    }
    function baca(berkas, selesai) {
        var x = new XMLHttpRequest()
        x.onreadystatechange = function () { if (x.readyState === XMLHttpRequest.DONE) selesai(String(x.responseText || "").trim()) }
        try { x.open("GET", "file://" + config.baterai + "/" + berkas); x.send() } catch (e) { }
    }

    Connections {
        target: sddm
        function onLoginFailed() { layar.memeriksa = false; layar.pesan = "Wrong password. Try again."; sandi.forceActiveFocus(); goyang.restart() }
        function onLoginSucceeded() { layar.berhasil = true }
    }

    // Latar: gambar yang dikaburkan dan digelapkan sebanyak di layar kunci
    Item {
        anchors.fill: parent; clip: true
        Image {
            id: gambar
            anchors { fill: parent; margins: -96 }
            source: "file://" + config.background
            fillMode: Image.PreserveAspectCrop; sourceSize.width: 1280; visible: false
        }
        MultiEffect { anchors.fill: gambar; source: gambar; autoPaddingEnabled: false; blurEnabled: true; blur: 1; blurMax: 64; saturation: 0.15 }
        Rectangle { anchors.fill: parent; color: "black"; opacity: 0.24 }
    }

    Item {
        id: isi
        anchors.fill: parent; visible: layar.utama
        opacity: 0
        NumberAnimation on opacity { from: 0; to: 1; duration: 420; easing.type: Easing.OutCubic }

        // Pil gembok, menempati tempat Island
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: 15; width: 57; height: 35; radius: 17.5
            color: "black"; border { width: 1; color: Qt.rgba(1, 1, 1, 0.09) }
            Item {
                id: gembok
                readonly property real u: 16
                property real buka: layar.berhasil ? 1 : 0
                Behavior on buka { NumberAnimation { duration: 260; easing.type: Easing.OutBack } }
                width: u; height: u; anchors.centerIn: parent
                Item {
                    x: (gembok.u - width) / 2; y: gembok.u * 0.06 - gembok.buka * gembok.u * 0.3
                    width: gembok.u * 0.52; height: gembok.u * 0.62; clip: true
                    Rectangle { width: parent.width; height: parent.width; radius: width / 2; color: "transparent"; border { width: 2.1; color: "white" } }
                    Rectangle { y: parent.width / 2; width: 2.1; height: parent.height - y; color: "white" }
                    Rectangle { x: parent.width - width; y: parent.width / 2; width: 2.1; height: parent.height - y; color: "white" }
                }
                Rectangle {
                    x: (gembok.u - width) / 2; y: gembok.u - height; width: gembok.u * 0.78; height: gembok.u * 0.56; radius: gembok.u * 0.14; color: "white"
                    Rectangle { width: 2; height: 2; radius: 1; anchors.centerIn: parent; color: "black" }
                }
            }
        }

        // Baterai
        Row {
            anchors { top: parent.top; right: parent.right; topMargin: 14; rightMargin: 20 }
            spacing: 12; visible: layar.baterai >= 0
            Text { anchors.verticalCenter: parent.verticalCenter; text: layar.baterai + "%"; color: "white"; font { family: layar.huruf; pixelSize: 13; weight: Font.Medium } }
            Item {
                anchors.verticalCenter: parent.verticalCenter; width: 25; height: 13
                Rectangle { width: 22.6; height: 13; radius: 4.2; color: layar.mengisi ? "#9DBFA6" : layar.baterai <= 20 ? "#BCA3A1" : "#9A9AA2" }
                Item {
                    width: 22.6 * layar.baterai / 100; height: 13; clip: true
                    Rectangle { width: 22.6; height: 13; radius: 4.2; color: layar.mengisi ? "#32D65F" : layar.baterai <= 20 ? "#FF6B61" : "white" }
                }
                Rectangle { x: 23.4; y: 4.2; width: 1.6; height: 4.6; radius: 0.8; color: layar.baterai >= 100 ? "white" : "#9A9AA2" }
            }
        }

        // Tanggal dan jam
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            y: layar.height * 0.085 - (layar.berhasil ? 90 : 0)
            opacity: layar.berhasil ? 0 : 1
            Behavior on y { NumberAnimation { duration: 420; easing.type: Easing.InCubic } }
            Behavior on opacity { NumberAnimation { duration: 320 } }
            Text { id: tanggal; anchors.horizontalCenter: parent.horizontalCenter; color: Qt.rgba(1, 1, 1, 0.9); font { family: layar.huruf; pixelSize: Math.round(Math.max(18, Math.min(28, layar.height * 0.024))); weight: Font.DemiBold } }
            Text { id: jam; anchors.horizontalCenter: parent.horizontalCenter; color: Qt.rgba(1, 1, 1, 0.94); font { family: layar.huruf; pixelSize: Math.round(Math.max(78, Math.min(160, layar.height * 0.14))); weight: Font.Bold; letterSpacing: -2 } }
        }

        // Akun dan sandi
        Column {
            anchors { horizontalCenter: parent.horizontalCenter; bottom: tombolDaya.top; bottomMargin: Math.max(40, layar.height * 0.07) }
            spacing: 10
            opacity: layar.berhasil ? 0 : layar.konfirmasi !== "" ? 0.35 : 1
            Behavior on opacity { NumberAnimation { duration: 240 } }

            Row {
                anchors.horizontalCenter: parent.horizontalCenter; spacing: 30
                Repeater {
                    model: userModel
                    delegate: Column {
                        id: kartu
                        required property int index
                        required property string name
                        required property string realName
                        readonly property bool dipilih: index === layar.akun
                        readonly property string tampil: realName !== "" ? realName : name
                        onDipilihChanged: if (dipilih) layar.namaAkun = name
                        Component.onCompleted: if (dipilih) layar.namaAkun = name
                        spacing: 10; opacity: dipilih ? 1 : 0.45
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: 72; height: 72; radius: 36
                            gradient: Gradient { GradientStop { position: 0; color: Qt.rgba(1, 1, 1, 0.42) } GradientStop { position: 1; color: Qt.rgba(1, 1, 1, 0.22) } }
                            border { width: 1; color: Qt.rgba(1, 1, 1, 0.25) }
                            Text { anchors.centerIn: parent; text: layar.inisial(kartu.tampil); color: "white"; font { family: layar.huruf; pixelSize: 27; weight: Font.DemiBold } }
                            MouseArea { anchors.fill: parent; onClicked: { layar.akun = kartu.index; layar.pesan = ""; sandi.clear(); sandi.forceActiveFocus() } }
                        }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: kartu.tampil; color: "white"; font { family: layar.huruf; pixelSize: 17; weight: Font.DemiBold } }
                    }
                }
            }

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                width: 220; height: 34; radius: 17
                color: Qt.rgba(1, 1, 1, sandi.activeFocus ? 0.26 : 0.2); border { width: 1; color: Qt.rgba(1, 1, 1, sandi.activeFocus ? 0.32 : 0.18) }
                transform: Translate { id: geser }
                SequentialAnimation {
                    id: goyang
                    NumberAnimation { target: geser; property: "x"; to: -10; duration: 55 }
                    NumberAnimation { target: geser; property: "x"; to: 9; duration: 75 }
                    NumberAnimation { target: geser; property: "x"; to: -6; duration: 75 }
                    NumberAnimation { target: geser; property: "x"; to: 3; duration: 65 }
                    NumberAnimation { target: geser; property: "x"; to: 0; duration: 55 }
                }
                Text { anchors.centerIn: parent; visible: sandi.length === 0 && !layar.memeriksa; text: "Enter Password"; color: Qt.rgba(1, 1, 1, 0.62); font { family: layar.huruf; pixelSize: 13 } }
                TextInput {
                    id: sandi
                    anchors { left: parent.left; right: aksi.left; leftMargin: 16; rightMargin: 6; verticalCenter: parent.verticalCenter }
                    echoMode: TextInput.Password; passwordCharacter: "\u2022"; passwordMaskDelay: 0; selectByMouse: false
                    horizontalAlignment: TextInput.AlignHCenter; clip: true; focus: true; readOnly: layar.memeriksa
                    color: "white"; selectionColor: Qt.rgba(1, 1, 1, 0.3); font { family: layar.huruf; pixelSize: 15; letterSpacing: 1.5 }
                    onTextEdited: layar.pesan = ""
                    Keys.onReturnPressed: layar.konfirmasi !== "" ? layar.jalankan(layar.konfirmasi) : layar.masuk()
                    Keys.onEnterPressed: layar.konfirmasi !== "" ? layar.jalankan(layar.konfirmasi) : layar.masuk()
                    Keys.onEscapePressed: { clear(); layar.konfirmasi = "" }
                }
                Item {
                    id: aksi
                    width: 24; height: 24; anchors { right: parent.right; rightMargin: 5; verticalCenter: parent.verticalCenter }
                    Rectangle {
                        anchors.fill: parent; radius: 12; color: Qt.rgba(1, 1, 1, panah.containsMouse ? 0.42 : 0.3)
                        opacity: sandi.length > 0 ? 1 : 0; scale: sandi.length > 0 ? 1 : 0.6
                        Behavior on opacity { NumberAnimation { duration: 140 } }
                        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutBack } }
                        Image { anchors.centerIn: parent; width: 14; height: 14; sourceSize: Qt.size(28, 28); source: "arrow.svg" }
                        MouseArea { id: panah; anchors.fill: parent; hoverEnabled: true; enabled: sandi.length > 0; cursorShape: Qt.PointingHandCursor; onClicked: layar.masuk() }
                    }
                    Image {
                        anchors.centerIn: parent; width: 16; height: 16; sourceSize: Qt.size(32, 32); source: "spinner.svg"; visible: layar.memeriksa && !layar.berhasil
                        RotationAnimation on rotation { running: layar.memeriksa; from: 0; to: 360; duration: 900; loops: Animation.Infinite }
                    }
                }
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: layar.pesan !== "" ? layar.pesan : keyboard.capsLock ? "Caps Lock is on" : " "
                color: layar.pesan !== "" ? "#FFC4BF" : Qt.rgba(1, 1, 1, 0.8); font { family: layar.huruf; pixelSize: 12 }
            }
        }

        // Tidur, mulai ulang, matikan
        Row {
            id: tombolDaya
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Math.max(26, layar.height * 0.04) }
            spacing: 34; opacity: layar.berhasil ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: 240 } }
            Repeater {
                model: [ { g: "sleep.svg", a: "tidur" }, { g: "restart.svg", a: "ulang" }, { g: "shutdown.svg", a: "mati" } ]
                delegate: Column {
                    id: tombol
                    required property var modelData
                    spacing: 7
                    Rectangle {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 40; height: 40; radius: 20
                        color: Qt.rgba(1, 1, 1, area.pressed ? 0.34 : area.containsMouse ? 0.26 : 0.18); border { width: 1; color: Qt.rgba(1, 1, 1, 0.16) }
                        Behavior on color { ColorAnimation { duration: 120 } }
                        Image { anchors.centerIn: parent; width: 20; height: 20; sourceSize: Qt.size(40, 40); source: tombol.modelData.g }
                        MouseArea { id: area; anchors.fill: parent; hoverEnabled: true; cursorShape: Qt.PointingHandCursor; onClicked: layar.konfirmasi = tombol.modelData.a }
                    }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: layar.daya[tombol.modelData.a].label; color: Qt.rgba(1, 1, 1, 0.85); font { family: layar.huruf; pixelSize: 11; weight: Font.Medium } }
                }
            }
        }

        // Konfirmasi tombol daya
        Rectangle {
            anchors.centerIn: parent
            width: 300; height: 118; radius: 22; visible: layar.konfirmasi !== ""
            color: Qt.rgba(0.12, 0.12, 0.14, 0.82); border { width: 1; color: Qt.rgba(1, 1, 1, 0.14) }
            Text { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 24 } text: layar.konfirmasi !== "" ? layar.daya[layar.konfirmasi].judul : ""; color: "white"; font { family: layar.huruf; pixelSize: 15; weight: Font.DemiBold } }
            Row {
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 18 }
                spacing: 10
                Repeater {
                    model: ["tidak", "ya"]
                    delegate: Rectangle {
                        id: pilih
                        required property string modelData
                        readonly property bool ya: modelData === "ya"
                        width: 118; height: 32; radius: 16; color: ya ? Qt.rgba(1, 1, 1, 0.92) : Qt.rgba(1, 1, 1, 0.16)
                        Text { anchors.centerIn: parent; text: pilih.ya ? (layar.konfirmasi !== "" ? layar.daya[layar.konfirmasi].label : "") : "Cancel"; color: pilih.ya ? "#111114" : "white"; font { family: layar.huruf; pixelSize: 13; weight: Font.DemiBold } }
                        MouseArea { anchors.fill: parent; cursorShape: Qt.PointingHandCursor; onClicked: pilih.ya ? layar.jalankan(layar.konfirmasi) : layar.jalankan("") }
                    }
                }
            }
        }
    }

    Timer {
        interval: 1000; running: true; repeat: true; triggeredOnStart: true
        readonly property var hari: ["Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"]
        readonly property var bulan: ["January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"]
        onTriggered: { var t = new Date(); jam.text = Qt.formatTime(t, "HH:mm"); tanggal.text = hari[t.getDay()] + " " + t.getDate() + " " + bulan[t.getMonth()] }
    }
    Timer {
        interval: 30000; running: true; repeat: true; triggeredOnStart: true
        onTriggered: {
            layar.baca("capacity", function (s) { layar.baterai = /^[0-9]{1,3}$/.test(s) ? Math.min(100, parseInt(s)) : -1 })
            layar.baca("status", function (s) { layar.mengisi = s === "Charging" })
        }
    }
    Component.onCompleted: sandi.forceActiveFocus()
}
