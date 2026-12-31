.pragma library

// Tools that the set of glyphs of dynOS has no drawing for, in the same manner: 24 x 24, a line of 2, round ends.
const SHAPES = {
    highlight: "<path d='m9 11-5 5v3h5l2-2'/><path d='m21 11-5 5a2 2 0 0 1-3 0l-4-4a2 2 0 0 1 0-3l5-5'/><path d='M3 22h18'/>",
    marker: "<path d='m14 4 6 6-9 9H5v-6z'/><path d='m10 8 6 6'/><path d='M3 22h18'/>",
    underline: "<path d='M6 4v6a6 6 0 0 0 12 0V4'/><path d='M4 20h16'/>",
    strike: "<path d='M16 5H9.5a3.5 3.5 0 0 0-2.8 5.6'/><path d='M14.5 12a3.6 3.6 0 0 1 0 7.2H6'/><path d='M4 12h16'/>",
    line: "<path d='M5 19 19 5'/>",
    arrow: "<path d='M5 19 19 5'/><path d='M9 5h10v10'/>",
    rect: "<rect x='3' y='5' width='18' height='14' rx='1.5'/>",
    oval: "<ellipse cx='12' cy='12' rx='9.5' ry='7.5'/>",
    polygon: "<path d='m12 3 8.5 6.2-3.2 10H6.7l-3.2-10z'/>",
    speech: "<path d='M21 14a2 2 0 0 1-2 2H9l-5 5V5a2 2 0 0 1 2-2h13a2 2 0 0 1 2 2z'/>",
    loupe: "<circle cx='12' cy='12' r='9'/><path d='M7.5 11A4.8 4.8 0 0 1 11 7.5'/>",
    spot: "<rect x='3' y='4' width='18' height='16' rx='2'/><circle cx='12' cy='12' r='4'/><path d='M5.5 8.5 8 6M5.5 14.5 9 18M16 18l3-3M15.5 6.5l3 3'/>",
    step: "<circle cx='12' cy='12' r='9'/><path d='m10 9 2.5-1.5v9'/>",
    stamp: "<path d='M5 21h14'/><path d='M19 13.5V17H5v-3.5A1.5 1.5 0 0 1 6.500 12H10c0-2-1.500-3-1.500-5.500a3.500 3.500 0 0 1 7 0C15.500 9 14 10 14 12h3.500a1.500 1.500 0 0 1 1.500 1.500z'/>",
    sign: "<path d='M3 17c3 0 6-13 9-13 3.500 0 1 9-2 9s-2.500-3 1-3 2 5 4 5 2-2 4-2'/><path d='M3 21h18'/>",
    redact: "<path d='M4 5h16M4 19h9'/><rect x='4' y='9' width='16' height='6' rx='0.500' fill='currentColor'/>",
    angle: "<path d='M20 19H4L16 5'/><path d='M12.500 19a8 8 0 0 0-3-6.200'/>",
    lasso: "<ellipse cx='12.500' cy='9' rx='8.500' ry='5.500'/><path d='M5.500 12a2.500 2.500 0 1 0 1.500 4.500c.7 2-.5 3.500-2 4.500'/>",
    sketch: "<path d='M3 18c2-6 4-9 6-9s1 6 3 6 3-6 5-6'/><rect x='14.500' y='14.500' width='7' height='7' rx='1'/>",
    ink: "<path d='M12 3s6.500 6.800 6.500 11.500a6.500 6.500 0 0 1-13 0C5.500 9.800 12 3 12 3z'/>",
    fill: "<path d='m5 11 7-7 8 8-7 7a2 2 0 0 1-3 0l-5-5a2 2 0 0 1 0-3z'/><path d='M4.500 12.500H19'/>",
    width: "<path d='M4 6h16'/><path d='M4 12h16' stroke-width='3'/><path d='M4 18.500h16' stroke-width='4.500'/>",
    compare: "<rect x='3' y='5' width='18' height='14' rx='2'/><path d='M12 3v18'/><path d='m8 10-2 2 2 2M16 10l2 2-2 2'/>",
    perspective: "<path d='M7 5h10l4 14H3z'/><path d='M12 5v14M5 12h14'/>",
    pipette: "<path d='m12 9-8.400 8.400A2 2 0 0 0 3 18.800V21h2.200a2 2 0 0 0 1.400-.6L15 12'/><path d='m10.500 7.500 6 6'/><path d='m14 6 2.500-2.500a2.500 2.500 0 0 1 4 4L18 10'/>",
    left: "<path d='M4 3v18'/><rect x='8' y='6' width='12' height='4' rx='1'/><rect x='8' y='14' width='7' height='4' rx='1'/>",
    mirror: "<path d='M12 3v18' stroke-dasharray='2 3'/><path d='M9 7v10H3zM15 7v10h6z'/>"
}
function uri(name, colour, line) {
    const two = v => ("0" + Math.round(v * 255).toString(16)).slice(-2), hex = "%23" + two(colour.r) + two(colour.g) + two(colour.b)
    return SHAPES[name] === undefined ? "" : "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='none' stroke='" + hex + "' stroke-width='" + line + "' stroke-linecap='round' stroke-linejoin='round'>" + SHAPES[name].replace(/currentColor/g, hex) + "</svg>"
}
