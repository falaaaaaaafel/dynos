layout(std140, binding = 0) uniform buf {
    mat4  matrix;
    vec4  cursor;                         // its centre and half its size, in pixels of the sheet
    vec4  pull;                           // the direction it is drawn out in, how much, and its corner
    vec4  body;                           // its colour, straight; a: how much of it is there
    vec4  ink;                            // the colour of a letter in it; a: 1 if it is only an outline
    vec4  cell;                           // width, height, the line under the letters, its thickness
    vec4  grid;                           // columns, rows, pictures in a row of the sheets, 1 in the dark half of blinking
    float opacity;
};
