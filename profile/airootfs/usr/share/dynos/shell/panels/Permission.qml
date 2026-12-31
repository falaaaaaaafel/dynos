import QtQuick
import Quickshell
import Quickshell.Services.Polkit

// Whoever wants to change the system asks here for permission. Between two questions only the ear is there, no window.
Scope {
    id: scope
    required property var desk
    PolkitAgent { id: agent; path: "/org/dynos/PermissionAgent" }
    LazyLoader {
        active: agent.isActive
        component: PermissionSheet { desk: scope.desk; flow: agent.flow; uid: scope.uid }
    }
    // Quickshell does not say who runs it; the folder of the session does: /run/user/1000.
    readonly property int uid: { const at = /^\/run\/user\/(\d+)/.exec(Quickshell.env("XDG_RUNTIME_DIR") || ""); return at ? Number(at[1]) : -1 }
}
