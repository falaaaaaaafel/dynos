"""spot.py WIDTH < pixels (RGB, 8 bit): where the name under the chosen picture in Vault is, "x y" of the middle of its upper edge.
It lies on the blue of dynOS, in light and dark; a row of 20 dots or more tells it from the blue in the pictures."""
import sys

width, data = int(sys.argv[1]), sys.stdin.buffer.read()
for y in range(len(data) // width // 3):
    row, begin = data[y * width * 3:(y + 1) * width * 3], None
    for x in range(width + 1):
        blue = x < width and row[3 * x] < 40 and 95 < row[3 * x + 1] < 155 and row[3 * x + 2] > 225
        if blue and begin is None:
            begin = x
        elif not blue and begin is not None:
            if x - begin >= 20:
                print((begin + x) // 2, y)
                sys.exit()
            begin = None
