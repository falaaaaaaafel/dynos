import QtQuick
import "../../shell/kit"
import "../../shell/look"

// A large button at the foot of the window.
GlassButton {
    property bool danger: false
    implicitHeight: 36
    width: Math.max(108, implicitWidth + 12)
    Binding on look { when: danger; value: Look { dark: false; accent: "#d92d20"; solid: true } }
}
