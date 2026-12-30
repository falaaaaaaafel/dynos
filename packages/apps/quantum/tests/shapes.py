# Says a bit of everything a terminal can show, for tests/TermScene.qml.
import sys, time
o=sys.stdout
E=lambda s:o.write(s)
E("\x1b[1mbold\x1b[m \x1b[3mitalic\x1b[m \x1b[1;3mboth\x1b[m \x1b[2mdim\x1b[m \x1b[4msingle\x1b[m \x1b[4:2mdouble\x1b[m \x1b[4:3mcurly line\x1b[m \x1b[4:4mdotted\x1b[m \x1b[4:5mdashed\x1b[m \x1b[9mstrike\x1b[m \x1b[53mover\x1b[m \x1b[7minverse\x1b[m \x1b[58;2;255;60;60;4:3mred wave\x1b[m\n")
for b in (30,90,40,100):
    E(" ".join("\x1b[%dm%s\x1b[m"%(b+i," %3d "%(b+i)) for i in range(8))+"\n")
for r in range(2):
    E("".join("\x1b[48;5;%dm  "%(16+r*36+i) for i in range(36))+"\x1b[m\n")
E("".join("\x1b[48;2;%d;%d;%dm "%(i*3,120,255-i*3) for i in range(80))+"\x1b[m\n")
E("┌──────┬──────┐ ╔══════╦══════╗ ╭──────╮ ┏━━━┳━━━┓ ┍━┑┎─┒ ╓─╖╒═╕ ┄┄┄ ┅┅┅ ┈┈┈ ╌╌╌ ╱╲╳\n")
E("│ box  │ line │ ║ two  ║ fold ║ │round │ ┃ a ┃ b ┃ │ │┃ ┃ ║ ║│ │ ┆ ┇ ┊ ┋ ╎ ╏ ▏▎▍▌▋▊▉█\n")
E("├──────┼──────┤ ╠══════╬══════╣ ├──────┤ ┣━━━╋━━━┫ ┝━┥┠─┨ ╟─╢╞═╡ ╺╸╹╻╼╾╽╿ ▁▂▃▄▅▆▇█ ▀▔▐▕\n")
E("└──────┴──────┘ ╚══════╩══════╝ ╰──────╯ ┗━━━┻━━━┛ ┕━┙┖─┚ ╙─╜╘═╛ ░░▒▒▓▓██ ▖▗▘▙▚▛▜▝▞▟\n")
E("⣿⣷⣯⣟⡿⢿⣻⣽⣾⡇⢸⠁⠂⠄⡀⢀ \U0001fb00\U0001fb01\U0001fb02\U0001fb13\U0001fb14\U0001fb27\U0001fb28\U0001fb3b     ╥╨╫╪╬ ┼┽┾┿╀╁╂╃╄╅╆╇╈╉╊╋\n")
E("wide 你好世界 日本語 한국어  accents é ñ ü e\u0301 a\u0308\u0323  emoji 😀🚀👩‍💻🇮🇩❤️ 🙂  \n")
E("Greek αβγδ ∑∫√∞ Cyrillic Привет  Hebrew שלום Arabic سلام Thai สวัสดี arrows ←↑→↓ ⇒ ✓ ✗ • … “quote”\n")
E("ij lI1| O0Q {}[]() <=> != -> => www === // agpqyj ÅÇÊ_____ \x1b]8;;https://example.org\x1b\\a link\x1b]8;;\x1b\\\n")
E("\x1b[5mblink\x1b[m $ ")
o.flush()
time.sleep(30)
