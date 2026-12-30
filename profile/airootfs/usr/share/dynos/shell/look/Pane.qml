import "../dynoshell/components/theme" as DynoShell

// A pane of liquid glass, drawn by DynoShell's own shader. The compositor blurs what is behind it.
DynoShell.SmoothRectangle {
    required property var look
    color: look.menu
    radius: 14
    smoothness: 0.6
    glass: look.solid ? 0.01 : 0.6
    pane: look.rim
    shade: look.shade
}
