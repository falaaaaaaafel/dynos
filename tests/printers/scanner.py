#!/usr/bin/env python3
"""A scanner in the network that speaks eSCL, which is what AirPrint devices with a glass speak: scanner.py PORT PICTURE.jpg (A4, 300 dpi).
Only what a client needs to ask, to order one page and to fetch it."""
import http.server
import re
import sys

PORT, PICTURE = int(sys.argv[1]), open(sys.argv[2], "rb").read()
NAMES = 'xmlns:pwg="http://www.pwg.org/schemas/2010/12/sm" xmlns:scan="http://schemas.hp.com/imaging/escl/2011/05/03"'
CAN = f"""<?xml version="1.0" encoding="UTF-8"?>
<scan:ScannerCapabilities {NAMES}><pwg:Version>2.6</pwg:Version><pwg:MakeAndModel>Epson ET-4850</pwg:MakeAndModel><pwg:SerialNumber>DYN1</pwg:SerialNumber>
<scan:Platen><scan:PlatenInputCaps><scan:MinWidth>16</scan:MinWidth><scan:MaxWidth>2480</scan:MaxWidth><scan:MinHeight>16</scan:MinHeight><scan:MaxHeight>3508</scan:MaxHeight><scan:MaxScanRegions>1</scan:MaxScanRegions>
<scan:SettingProfiles><scan:SettingProfile><scan:ColorModes><scan:ColorMode>RGB24</scan:ColorMode></scan:ColorModes>
<scan:DocumentFormats><pwg:DocumentFormat>image/jpeg</pwg:DocumentFormat><scan:DocumentFormatExt>image/jpeg</scan:DocumentFormatExt></scan:DocumentFormats>
<scan:SupportedResolutions><scan:DiscreteResolutions><scan:DiscreteResolution><scan:XResolution>300</scan:XResolution><scan:YResolution>300</scan:YResolution></scan:DiscreteResolution></scan:DiscreteResolutions></scan:SupportedResolutions>
</scan:SettingProfile></scan:SettingProfiles></scan:PlatenInputCaps></scan:Platen></scan:ScannerCapabilities>"""
STATE = f'<?xml version="1.0" encoding="UTF-8"?>\n<scan:ScannerStatus {NAMES}><pwg:Version>2.6</pwg:Version><pwg:State>Idle</pwg:State></scan:ScannerStatus>'
waiting, orders = {}, iter(range(1, 1000))


class Scanner(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def answer(self, status, body=b"", kind="text/xml", **heads):
        self.send_response(status)
        for name, value in {"Content-Type": kind, "Content-Length": str(len(body)), **heads}.items():
            self.send_header(name, value)
        self.end_headers(); self.wfile.write(body)

    def do_GET(self):
        page = re.fullmatch(r"/eSCL/ScanJobs/(\d+)/NextDocument", self.path)
        if self.path == "/eSCL/ScannerCapabilities":
            self.answer(200, CAN.encode())
        elif self.path == "/eSCL/ScannerStatus":
            self.answer(200, STATE.encode())
        elif page and waiting.pop(page[1], None):
            self.answer(200, PICTURE, "image/jpeg")
        else:
            self.answer(404)

    def do_POST(self):
        self.rfile.read(int(self.headers.get("Content-Length", 0)))
        number = str(next(orders)); waiting[number] = True
        self.answer(201, Location=f"/eSCL/ScanJobs/{number}")

    def do_DELETE(self):
        self.answer(200)


http.server.ThreadingHTTPServer(("", PORT), Scanner).serve_forever()
