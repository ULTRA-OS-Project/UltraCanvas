#!/usr/bin/env python3
"""Network scanners with the troubles real ones have, for
IODeviceScannerESCLTroubleTest to scan from.

One plain HTTP server on 127.0.0.1, and on it one eSCL scanner for each kind of
trouble, told apart by the first part of the path:

  warming   answers 503 to the first requests for a job and for its page, with
            a status of Processing, and then works
  jammed    gives two pages and then 404 - what an empty feeder answers - with
            a status that says the paper is stuck
  nopaper   turns every job down with 409, its feeder empty
  drained   gives one page and then 503 for ever, idle and with an empty feeder
  stack     has more sheets than the test takes
  slow      takes half a minute over a page

It starts the test it is given with the server's address and ends with the
test's own exit code:

    IODeviceScannerESCLTroubleScanner.py <test executable>

GET /<scanner>/requests returns what that scanner was asked, one line each.
"""

import http.server
import os
import re
import socketserver
import struct
import subprocess
import sys
import threading
import zlib

SCAN_NS = "http://schemas.hp.com/imaging/escl/2011/05/03"
PWG_NS = "http://www.pwg.org/schemas/2010/12/sm"

CAPS = """<scan:MaxWidth>2550</scan:MaxWidth><scan:MaxHeight>3508</scan:MaxHeight>
  <scan:SettingProfiles><scan:SettingProfile>
    <scan:ColorModes><scan:ColorMode>Grayscale8</scan:ColorMode>
      <scan:ColorMode>RGB24</scan:ColorMode></scan:ColorModes>
    <scan:DocumentFormats><pwg:DocumentFormat>image/png</pwg:DocumentFormat></scan:DocumentFormats>
    <scan:SupportedResolutions><scan:DiscreteResolutions><scan:DiscreteResolution>
      <scan:XResolution>300</scan:XResolution><scan:YResolution>300</scan:YResolution>
    </scan:DiscreteResolution></scan:DiscreteResolutions></scan:SupportedResolutions>
  </scan:SettingProfile></scan:SettingProfiles>"""

CAPABILITIES = f"""<?xml version="1.0" encoding="UTF-8"?>
<scan:ScannerCapabilities xmlns:scan="{SCAN_NS}" xmlns:pwg="{PWG_NS}">
  <pwg:MakeAndModel>Acme Trouble</pwg:MakeAndModel>
  <scan:Platen><scan:PlatenInputCaps>{CAPS}</scan:PlatenInputCaps></scan:Platen>
  <scan:Adf><scan:AdfSimplexInputCaps>{CAPS}</scan:AdfSimplexInputCaps></scan:Adf>
</scan:ScannerCapabilities>""".encode()


def status(state, feeder):
    return (f'<?xml version="1.0"?><scan:ScannerStatus xmlns:scan="{SCAN_NS}" '
            f'xmlns:pwg="{PWG_NS}"><pwg:State>{state}</pwg:State>'
            f'<scan:AdfState>{feeder}</scan:AdfState></scan:ScannerStatus>').encode()


def png_page(shade):
    """A small grey PNG, every pixel the same."""
    raw = (b"\x00" + bytes([shade]) * 32) * 40

    def chunk(tag, data):
        body = tag + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 32, 40, 8, 0, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


class Scanner:
    def __init__(self, trouble):
        self.trouble = trouble
        self.requests = []
        self.posts = 0          # jobs asked for
        self.fetches = 0        # pages asked for
        self.pages = 0          # pages given
        self.gone = threading.Event()

    def status(self):
        return {
            "warming": status("Processing", "ScannerAdfProcessing"),
            "jammed": status("Stopped", "ScannerAdfJam" if self.pages == 2 else "ScannerAdfLoaded"),
            "nopaper": status("Idle", "ScannerAdfEmpty"),
            "drained": status("Idle", "ScannerAdfEmpty"),
        }.get(self.trouble, status("Idle", "ScannerAdfLoaded"))

    def start_job(self):
        """The HTTP status a request for a job gets."""
        self.posts += 1
        if self.trouble == "nopaper":
            return 409
        return 503 if self.trouble == "warming" and self.posts == 1 else 201

    def next_page(self):
        """The HTTP status a request for a page gets; 200 gives one."""
        self.fetches += 1
        if self.trouble == "slow":
            self.gone.wait(30)
        if self.trouble == "warming" and self.fetches == 1:
            return 503
        if self.trouble == "jammed" and self.pages == 2:
            return 404
        if self.trouble == "drained" and self.pages == 1:
            return 503
        self.pages += 1
        return 200


SCANNERS = {name: Scanner(name)
            for name in ("warming", "jammed", "nopaper", "drained", "stack", "slow")}


class Handler(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *args):
        pass

    def send(self, code, body=b"", content_type="text/xml", headers=None):
        self.send_response(code)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        for name, value in (headers or {}).items():
            self.send_header(name, value)
        self.end_headers()
        self.wfile.write(body)

    def handle_any(self):
        # Read whatever comes with it, or it is taken for the next request.
        self.rfile.read(int(self.headers.get("Content-Length") or 0))
        match = re.fullmatch(r"/(\w+)/(.*)", self.path)
        scanner = SCANNERS.get(match.group(1)) if match else None
        if scanner is None:
            return self.send(404)
        what = match.group(2)
        if what == "requests":
            return self.send(200, "\n".join(scanner.requests).encode(), "text/plain")
        scanner.requests.append(f"{self.command} {what}")
        if what == "eSCL/ScannerCapabilities":
            return self.send(200, CAPABILITIES)
        if what == "eSCL/ScannerStatus":
            return self.send(200, scanner.status())
        if self.command == "POST" and what == "eSCL/ScanJobs":
            code = scanner.start_job()
            where = {"Location": f"/{scanner.trouble}/eSCL/ScanJobs/1"} if code == 201 else {}
            return self.send(code, headers=where)
        if self.command == "DELETE":
            scanner.gone.set()
            return self.send(200)
        if what == "eSCL/ScanJobs/1/NextDocument":
            code = scanner.next_page()
            try:
                return self.send(code, png_page(scanner.pages) if code == 200 else b"", "image/png")
            except OSError:
                return None     # the client walked away from the slow page
        return self.send(404)

    do_GET = do_POST = do_DELETE = do_HEAD = handle_any


class Server(socketserver.ThreadingMixIn, http.server.HTTPServer):
    daemon_threads = True

    def server_bind(self):
        # Without HTTPServer's reverse DNS lookup of the address, which can
        # stall for many seconds (see IODeviceScannerESCLLiveScanner.py).
        socketserver.TCPServer.server_bind(self)
        self.server_name, self.server_port = self.server_address[:2]


def main():
    server = Server(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    address = f"http://127.0.0.1:{server.server_address[1]}"
    # The scanner is on this machine: no proxy between it and the test.
    environment = dict(os.environ, no_proxy="127.0.0.1", NO_PROXY="127.0.0.1")
    return subprocess.run(sys.argv[1:2] + [address], env=environment, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
