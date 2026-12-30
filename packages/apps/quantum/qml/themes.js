.pragma library

// The colour schemes. `named` are the 16 of a terminal: black, red, green, yellow, blue, magenta, cyan, white, and the
// same again, brighter. One that has only a dark or a light half looks the same by day and by night.
// Those of Newton are equally light to the eye (OKLCH: lightness 0.72 and 0.82 in the dark, 0.52 and 0.60 in the light).
var THEMES = {
    Newton: {
        dark: { text: "#e8e8ea", ground: "#1e1e20", cursor: "#e8e8ea", selection: "#3d4b5e", hit: "#5c5130", current: "#e3bf72",
            named: ["#3a3a3d", "#e48780", "#75b877", "#c69f47", "#72a7eb", "#cd8ac7", "#29b9c7", "#c7c7cc", "#7d7d82", "#feaba4", "#99d69a", "#e3bf72", "#9cc7ff", "#ebabe5", "#65d8e4", "#f5f5f7"] },
        light: { text: "#1d1d1f", ground: "#ffffff", cursor: "#1d1d1f", selection: "#c4daf3", hit: "#f6e7bd", current: "#e8b53c",
            named: ["#1d1d1f", "#a9433f", "#2a7c32", "#846305", "#2a69b4", "#93488d", "#097781", "#aeaeb2", "#76767b", "#c65954", "#419547", "#a17904", "#4081d2", "#ae5ea8", "#03919d", "#e5e5ea"] }
    },
    Solarized: {
        dark: { text: "#839496", ground: "#002b36", cursor: "#93a1a1", selection: "#0c4552", hit: "#4a4a1a", current: "#b58900",
            named: ["#073642", "#dc322f", "#859900", "#b58900", "#268bd2", "#d33682", "#2aa198", "#eee8d5", "#586e75", "#cb4b16", "#859900", "#b58900", "#839496", "#6c71c4", "#93a1a1", "#fdf6e3"] },
        light: { text: "#657b83", ground: "#fdf6e3", cursor: "#586e75", selection: "#e3dcc6", hit: "#eedfa8", current: "#d8a820",
            named: ["#073642", "#dc322f", "#859900", "#b58900", "#268bd2", "#d33682", "#2aa198", "#93a1a1", "#586e75", "#cb4b16", "#859900", "#b58900", "#657b83", "#6c71c4", "#839496", "#eee8d5"] }
    },
    Gruvbox: {
        dark: { text: "#ebdbb2", ground: "#282828", cursor: "#ebdbb2", selection: "#504945", hit: "#5a4a20", current: "#d79921",
            named: ["#282828", "#cc241d", "#98971a", "#d79921", "#458588", "#b16286", "#689d6a", "#a89984", "#928374", "#fb4934", "#b8bb26", "#fabd2f", "#83a598", "#d3869b", "#8ec07c", "#ebdbb2"] },
        light: { text: "#3c3836", ground: "#fbf1c7", cursor: "#3c3836", selection: "#d5c4a1", hit: "#f0d890", current: "#d79921",
            named: ["#fbf1c7", "#cc241d", "#98971a", "#d79921", "#458588", "#b16286", "#689d6a", "#7c6f64", "#928374", "#9d0006", "#79740e", "#b57614", "#076678", "#8f3f71", "#427b58", "#3c3836"] }
    },
    Catppuccin: {
        dark: { text: "#cdd6f4", ground: "#1e1e2e", cursor: "#f5e0dc", selection: "#45475a", hit: "#55492f", current: "#f9e2af",
            named: ["#45475a", "#f38ba8", "#a6e3a1", "#f9e2af", "#89b4fa", "#f5c2e7", "#94e2d5", "#bac2de", "#585b70", "#f38ba8", "#a6e3a1", "#f9e2af", "#89b4fa", "#f5c2e7", "#94e2d5", "#a6adc8"] },
        light: { text: "#4c4f69", ground: "#eff1f5", cursor: "#dc8a78", selection: "#ccd0da", hit: "#f3e0bb", current: "#df8e1d",
            named: ["#5c5f77", "#d20f39", "#40a02b", "#df8e1d", "#1e66f5", "#ea76cb", "#179299", "#acb0be", "#6c6f85", "#d20f39", "#40a02b", "#df8e1d", "#1e66f5", "#ea76cb", "#179299", "#bcc0cc"] }
    },
    Nord: {
        dark: { text: "#d8dee9", ground: "#2e3440", cursor: "#d8dee9", selection: "#434c5e", hit: "#5b5540", current: "#ebcb8b",
            named: ["#3b4252", "#bf616a", "#a3be8c", "#ebcb8b", "#81a1c1", "#b48ead", "#88c0d0", "#e5e9f0", "#4c566a", "#bf616a", "#a3be8c", "#ebcb8b", "#81a1c1", "#b48ead", "#8fbcbb", "#eceff4"] }
    },
    Dracula: {
        dark: { text: "#f8f8f2", ground: "#282a36", cursor: "#f8f8f2", selection: "#44475a", hit: "#5b5433", current: "#f1fa8c",
            named: ["#21222c", "#ff5555", "#50fa7b", "#f1fa8c", "#bd93f9", "#ff79c6", "#8be9fd", "#f8f8f2", "#6272a4", "#ff6e6e", "#69ff94", "#ffffa5", "#d6acff", "#ff92df", "#a4ffff", "#ffffff"] }
    }
}

function names() { return Object.keys(THEMES) }
function find(name, dark) {
    var theme = THEMES[name] || THEMES.Newton
    return (dark ? theme.dark : theme.light) || theme.dark || theme.light
}
function isDark(theme) {
    var c = theme.ground
    return parseInt(c.substr(1, 2), 16) * 0.3 + parseInt(c.substr(3, 2), 16) * 0.59 + parseInt(c.substr(5, 2), 16) * 0.11 < 128
}
