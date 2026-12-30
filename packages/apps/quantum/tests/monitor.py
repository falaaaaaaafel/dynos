# A picture of a system monitor, with all that such programs draw: boxes, bars, colours, the alternate screen.
import math, os, sys, time
cols, rows = os.get_terminal_size()
out = ["\x1b[?1049h\x1b[?25l\x1b[H\x1b[2J"]
def at(y, x, text): out.append(f"\x1b[{y};{x}H{text}")
def box(y, x, h, w, title):
    at(y, x, "\x1b[90m╭─\x1b[m " + title + " \x1b[90m" + "─" * (w - len(title) - 5) + "╮")
    for i in range(1, h - 1): at(y + i, x, "│"); at(y + i, x + w - 1, "│")
    at(y + h - 1, x, "╰" + "─" * (w - 2) + "╯\x1b[m")
half = cols // 2
box(1, 1, 8, half, "Processors"); box(1, half + 1, 8, cols - half, "Memory"); box(9, 1, rows - 9, cols, "Programs")
for i, v in enumerate((.82, .35, .54, .12)):
    n = half - 14
    at(3 + i, 3, f"{i}  " + "".join(f"\x1b[38;5;{(35 if k < n * .5 else 178 if k < n * .8 else 167)}m{'■' if k < v * n else ' '}" for k in range(n)) + f"\x1b[m {round(v * 100):3} %")
for x in range(cols - half - 4):
    level = (math.sin(x / 5) + math.sin(x / 2.3) * .4 + 1.6) / 3.2 * 4 * 8
    for row in range(4):
        part = max(0, min(8, round(level - row * 8)))
        at(6 - row, half + 3 + x, f"\x1b[36m{' ▁▂▃▄▅▆▇█'[part]}\x1b[m")
at(10, 3, "\x1b[7m" + f"{'PID':>6}  {'Name':<24}{'State':<10}{'CPU':>6}{'Memory':>10}".ljust(cols - 4) + "\x1b[m")
names = "compositor browser terminal compiler shell editor database index music network printer clock mail notes".split()
for i in range(min(len(names), rows - 12)):
    line = f"{812 + i * 37:>6}  {names[i]:<24}{'runs' if i < 3 else 'waits':<10}{82 / (i + 1.3):>4.1f} % {620 / (i + 1):>7.0f} MB".ljust(cols - 4)
    at(11 + i, 3, ("\x1b[48;5;24;97m" if i == 2 else "") + line.replace("runs", "\x1b[32mruns\x1b[39m" if i < 2 else "runs") + "\x1b[m")
at(rows, 1, "".join(f"\x1b[7m {k} \x1b[m {v} " for k, v in (("F1", "Help"), ("F5", "Tree"), ("F6", "Sort"), ("F9", "Stop"), ("F10", "Quit"))))
sys.stdout.write("".join(out)); sys.stdout.flush()
time.sleep(30)
