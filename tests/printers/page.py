#!/usr/bin/env python3
"""The page that is printed in the tests: page.py OUT.pdf [WIDTH HEIGHT in mm]. Words, thin lines, a photo-like area and colours, to see what is lost."""
import os
import subprocess
import sys

out, width, height = os.path.abspath(sys.argv[1]), *(float(v) * 72 / 25.4 for v in (sys.argv[2:4] or (210, 297)))
page = f"""%!PS-Adobe-3.0
<< /PageSize [{width:.2f} {height:.2f}] >> setpagedevice
/W {width:.2f} def /H {height:.2f} def
/Helvetica-Bold findfont 30 scalefont setfont 50 H 90 sub moveto (dynOS prints this page) show
/Helvetica findfont 12 scalefont setfont 50 H 120 sub moveto (Jalan Merdeka 17, 40115 Bandung. 0123456789 AaBbCc) show
0 1 11 {{ /i exch def 0.25 i 0.25 mul add setlinewidth 50 H 150 sub i 9 mul sub moveto W 50 sub H 150 sub i 9 mul sub lineto stroke }} for
0 1 99 {{ /i exch def i 99 div setgray 50 i W 100 sub 100 div mul add H 330 sub W 100 sub 100 div 1 add 50 rectfill }} for
0 1 5 {{ /i exch def i 6 div 1 1 sethsbcolor 50 i W 100 sub 6 div mul add H 460 sub W 100 sub 6 div 10 sub 100 rectfill }} for
0 setgray 2 setlinewidth 30 30 W 60 sub H 60 sub rectstroke
showpage
"""
done = subprocess.run(["gs", "-q", "-dBATCH", "-dNOPAUSE", "-sDEVICE=pdfwrite", f"-dDEVICEWIDTHPOINTS={width:.2f}", f"-dDEVICEHEIGHTPOINTS={height:.2f}", "-sOutputFile=-", "-"], input=page.encode(), capture_output=True)
if done.returncode or not done.stdout.startswith(b"%PDF"):
    raise SystemExit(f"no page: {done.returncode} {done.stderr.decode()[-300:]} {done.stdout[:300]}")
with open(out, "wb") as f:
    f.write(done.stdout)
