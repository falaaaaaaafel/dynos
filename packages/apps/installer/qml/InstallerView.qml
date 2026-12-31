pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "../vault" as Vault

// The way through the installer: welcome, a place, an account, a last look, and then it works. One thing on each page.
FocusScope {
    id: view
    required property var look
    required property var setup           // Setup.hpp
    signal leave()

    readonly property var zones: [{ id: "Asia/Jakarta", label: "WIB" }, { id: "Asia/Makassar", label: "WITA" }, { id: "Asia/Jayapura", label: "WIT" }]
    readonly property var order: ["welcome", "place", "account", "check", "work", "end"]
    property int page: 0
    property int choice: 0
    property string zone: "Asia/Jakarta"
    property bool agreed: false
    property bool good: false
    property string why: ""
    property string told: ""              // the account name that was suggested; another one is the user's own

    readonly property var place: setup.places[choice] || null
    readonly property bool erases: !!place && place.erase.length > 0
    readonly property var plain: Look { dark: view.look.dark; accent: view.look.accent; solid: true }
    readonly property bool same: secret.text === again.text
    readonly property bool known: setup.nameFits(person.text) && setup.accountFits(account.text) && secret.text.length >= 6 && same
    readonly property string now: order[page]
    readonly property bool ready: now === "place" ? !!place : now === "account" ? known : now === "check" ? !erases || agreed : now !== "work"

    function size(bytes) { return bytes >= 1e12 ? (bytes / 1e12).toFixed(1) + " TB" : Math.round(bytes / 1e9) + " GB" }
    // "UNTITLED (exfat)" → "UNTITLED"; two without a name are told apart by nothing, so they are counted.
    function lost(place) {
        const names = place.contents.filter(c => c !== "free space").map(c => c.replace(/ \([^()]*\)$/, "")), known = names.filter(n => n !== "no name"), more = names.length - known.length
        return known.concat(more ? [more === 1 ? "a partition without a name" : more + " partitions without a name"] : []).join(", ")
    }
    function go(to) {
        page = to
        agreed = false
        if (now === "place") setup.look()
        if (now === "account") person.input.forceActiveFocus()
        else view.forceActiveFocus()
    }
    function next() {
        if (!ready) return
        if (now === "check") setup.begin(place.id, person.text, account.text, zone, secret.text)
        if (now === "end") return good ? setup.restart() : go(1)
        go(page + 1)
    }
    function back() { if (page > 0 && page < 4) go(page - 1) }
    // A field passes Return on to here, so none of them may do the same itself: that would be two pages at once. Nor may a
    // key that is held down run through all of them.
    Keys.onReturnPressed: e => { if (!e.isAutoRepeat) next() }
    Keys.onEnterPressed: e => { if (!e.isAutoRepeat) next() }
    Keys.onEscapePressed: back()
    Connections {
        target: view.setup
        function onOver(good, why) { view.good = good; view.why = why; if (good) secret.text = again.text = ""; view.go(5) }
    }

    component Words: Text { color: view.look.text; wrapMode: Text.Wrap; font { family: view.look.font; pixelSize: 13 } }
    component Page: Item {
        id: sheet
        property int at: 0
        property string title: ""
        property string text: ""
        default property alias content: inside.data
        width: view.width
        height: view.height - foot.height
        x: (at - slide.value) * view.width
        visible: view.page === at || Math.abs(x) < view.width - 1    // at once: what is hidden cannot be typed into
        enabled: view.page === at
        Column {
            id: head
            y: Math.max(8, (sheet.height - height - inside.anchors.topMargin - inside.childrenRect.height) / 2)   // all of it in the middle
            width: parent.width
            spacing: 8
            Words { width: parent.width; visible: text !== ""; horizontalAlignment: Text.AlignHCenter; text: sheet.title; font { pixelSize: 26; weight: Font.Bold; letterSpacing: -0.4 } }
            Words { anchors.horizontalCenter: parent.horizontalCenter; width: 440; visible: text !== ""; horizontalAlignment: Text.AlignHCenter; text: sheet.text; color: view.look.quiet; font.pixelSize: 14 }
        }
        Item { id: inside; anchors { top: head.bottom; topMargin: head.height ? 28 : 0; bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } width: 480 }
    }
    component Line: Item {                // a sign and what it stands for
        id: line
        property string glyph: ""
        property string title: ""
        property string text: ""
        property color tint: view.look.accent
        width: parent.width
        height: Math.max(44, both.height)
        Glyph { id: sign; x: 4; anchors.verticalCenter: parent.verticalCenter; name: line.glyph; size: 22; line: 1.8; color: line.tint }
        Column {
            id: both
            anchors { left: sign.right; leftMargin: 16; right: parent.right; verticalCenter: parent.verticalCenter }
            spacing: 1
            Words { width: parent.width; text: line.title; font { pixelSize: 14; weight: Font.DemiBold } }
            Words { width: parent.width; visible: text !== ""; text: line.text; color: view.look.quiet }
        }
    }

    Body { id: slide; size: 420; goal: view.page; fine: 0.0005 }

    Page {
        at: 0
        Fall { id: fall; anchors.horizontalCenter: parent.horizontalCenter; width: 132; height: 132; look: view.look; full: 1 }
        Column {
            anchors { top: fall.bottom; topMargin: 28; horizontalCenter: parent.horizontalCenter }
            width: 440
            spacing: 10
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: "Welcome to dynOS"; font { pixelSize: 30; weight: Font.Bold; letterSpacing: -0.6 } }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: "Choose a place, make your account, done.\nmacOS and everything in it stay as they are."; color: view.look.quiet; font.pixelSize: 15; lineHeight: 1.25 }
        }
    }

    Page {
        at: 1
        title: "Where should dynOS go?"
        text: view.place ? "This is your disk afterwards." : ""
        Column {
            visible: view.setup.places.length > 0
            height: visible ? implicitHeight : 0
            width: parent.width
            spacing: 24
            Disk { width: parent.width; look: view.look; parts: view.place ? view.place.picture : []; size: view.size }
            Column {
                width: parent.width
                spacing: 8
                Repeater {
                    model: view.setup.places
                    Rectangle {
                        id: option
                        required property var modelData
                        required property int index
                        readonly property bool chosen: view.choice === index
                        readonly property bool clean: !modelData.erase.length
                        width: parent.width
                        height: 58
                        radius: 13
                        color: view.look.dark ? Qt.rgba(1, 1, 1, chosen ? 0.1 : 0.05) : Qt.rgba(0, 0, 0, chosen ? 0.06 : 0.03)
                        border { width: chosen || activeFocus ? 2 : 0; color: view.look.accent }
                        activeFocusOnTab: true
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: what.text + ". " + loss.text
                        Keys.onSpacePressed: view.choice = index
                        Column {
                            anchors { left: parent.left; leftMargin: 18; right: mark.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                            spacing: 2
                            Words { id: what; width: parent.width; elide: Text.ElideRight; maximumLineCount: 1; text: view.size(option.modelData.size) + (option.clean ? " of free space" : " in place of " + view.lost(option.modelData)); font { pixelSize: 14; weight: Font.DemiBold } }
                            Words { id: loss; width: parent.width; text: option.clean ? "Nothing is erased" : "Everything on it is erased for good"; color: option.clean ? view.look.quiet : view.look.red }
                        }
                        Glyph { id: mark; anchors { right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter } visible: option.chosen; name: "check"; size: 18; line: 2.6; color: view.look.accent }
                        TapHandler { onTapped: view.choice = option.index; onDoubleTapped: view.next() }
                    }
                }
            }
        }
        Column {
            visible: !view.setup.places.length && !view.setup.looking
            height: visible ? implicitHeight : 0
            width: parent.width
            spacing: 18
            Line { glyph: "hard-drive"; title: "There is no room yet"; text: "dynOS needs 43 GB of free space. In macOS, open Disk Utility, choose the internal disk, then Partition, and add a partition of that size. Come back afterwards." }
            Glide { look: view.plain; text: "Look Again"; x: 42; onClicked: view.setup.look() }
        }
    }

    Page {
        at: 2
        title: "Who uses this Mac?"
        text: "The password unlocks the Mac and allows changes to the system."
        Column {
            width: parent.width
            spacing: 14
            Vault.Field {
                id: person
                width: 440; lead: 130; look: view.plain; label: "Full name"
                onTextChanged: { const name = view.setup.accountFor(text); if (account.text === view.told) account.text = name; view.told = name }
                onSubmitted: account.input.forceActiveFocus()
            }
            Vault.Field { id: account; width: 440; lead: 130; look: view.plain; label: "Account name"; onSubmitted: secret.input.forceActiveFocus() }
            Vault.Field { id: secret; width: 440; lead: 130; look: view.plain; label: "Password"; secret: true; onSubmitted: again.input.forceActiveFocus() }
            Vault.Field { id: again; width: 440; lead: 130; look: view.plain; label: "Once more"; secret: true }
            Item {
                width: 440
                height: 28
                Words { width: 120; anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignRight; text: "Time zone" }
                Vault.Segments { x: 130; width: 310; look: view.plain; items: view.zones; chosen: view.zone; onPicked: id => view.zone = id }
            }
            Words {
                x: 130
                width: 310
                readonly property bool wrong: account.text !== "" && !view.setup.accountFits(account.text) || again.text !== "" && !view.same
                color: wrong ? view.look.red : view.look.quiet
                text: account.text !== "" && !view.setup.accountFits(account.text) ? "The account name takes small letters and numbers, and begins with a letter." : again.text !== "" && !view.same ? "The two passwords are not the same." : secret.text.length < 6 ? "The password has at least 6 characters." : ""
            }
        }
    }

    Page {
        at: 3
        title: view.erases ? "Erase and install?" : "Ready to install"
        text: "It takes about ten minutes."
        Column {
            width: parent.width
            spacing: 12
            Line { glyph: "hard-drive"; title: view.place ? view.size(view.place.size) + " for dynOS" : ""; text: view.erases ? "Erased for good: " + view.lost(view.place) : "Into free space. Nothing is erased."; tint: view.erases ? view.look.red : view.look.accent }
            Line { glyph: "shield"; title: "macOS stays as it is"; text: "So do all its files, and everything else on this Mac" }
            Line { glyph: "user"; title: person.text.trim(); text: account.text + ", " + view.zones.find(z => z.id === view.zone).label + " time" }
            Line { visible: !view.setup.plugged; glyph: "battery"; tint: view.look.red; title: "Connect the charger"; text: "The Mac must not run empty while it installs." }
            Item { width: 1; height: 4; visible: view.erases }
            Vault.Check { visible: view.erases; x: 42; width: parent.width - 42; look: view.plain; text: "I have a copy of what is erased, or do not need it"; on: view.agreed; onToggled: on => view.agreed = on }
        }
    }

    Page {
        at: 4
        Fall { id: vessel; still: true; anchors.horizontalCenter: parent.horizontalCenter; width: 160; height: 160; look: view.look; full: view.page === 4 ? view.setup.done : 0 }
        Column {
            anchors { top: vessel.bottom; topMargin: 26; horizontalCenter: parent.horizontalCenter }
            width: 440
            spacing: 8
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: Math.round(view.setup.done * 100) + " %"; font { pixelSize: 30; weight: Font.Bold; features: ({ "tnum": 1 }) } }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: view.setup.step; font.pixelSize: 15 }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; color: view.look.quiet; text: !view.setup.plugged ? "Connect the charger, please." : view.setup.left < 0 ? "Keep the charger connected." : view.setup.left <= 1 ? "Less than a minute left" : "About " + view.setup.left + " minutes left" }
        }
    }

    Page {
        at: 5
        title: view.good ? "dynOS is on your Mac" : "That did not work"
        text: view.good ? "Three steps and you are in." : view.why
        Column {
            visible: view.good
            height: visible ? implicitHeight : 0
            anchors.horizontalCenter: parent.horizontalCenter
            width: 400
            spacing: 18
            Line { glyph: "rotate-cw"; title: "Restart"; text: "The button below does it." }
            Line { glyph: "option"; title: "Hold Option at once"; text: "Keep the key ⌥ down until you see the disks." }
            Line { glyph: "check"; title: "Choose dynOS"; text: "It may be called EFI Boot. macOS is there as well." }
        }
        Column {
            visible: !view.good && view.page === 5
            height: visible ? implicitHeight : 0
            width: parent.width
            spacing: 18
            Line { glyph: "shield"; title: "macOS was not touched"; text: "You can start it as always, or try here again." }
        }
    }

    Item {
        id: foot
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 76
        Glide {
            anchors { left: parent.left; leftMargin: 28; verticalCenter: parent.verticalCenter }
            visible: view.page < 4
            look: view.plain
            text: view.page ? "Back" : "Try It First"
            onClicked: view.page ? view.back() : view.leave()
        }
        Glide {
            anchors { right: parent.right; rightMargin: 28; verticalCenter: parent.verticalCenter }
            visible: view.now !== "work"
            enabled: view.ready
            accent: true
            danger: view.now === "check" && view.erases
            look: view.plain
            text: view.now === "check" ? view.erases ? "Erase and Install" : "Install" : view.now === "end" ? view.good ? "Restart" : "Try Again" : "Continue"
            onClicked: view.next()
        }
    }
}
