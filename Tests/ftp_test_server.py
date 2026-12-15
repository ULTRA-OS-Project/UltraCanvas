#!/usr/bin/env python3
# Tests/ftp_test_server.py
# A local FTP server for FilerFtpServerTest (pyftpdlib: pip install pyftpdlib).
#
#   python3 Tests/ftp_test_server.py <root folder> [port] [command log] [bytes per second]
#
# Serves <root folder> on 127.0.0.1:<port> (2121) to the user "tester" with
# the password "secret", read and write, except <root>/locked, which is made
# if missing and can only be read: an upload into it is refused (550). Every
# command the server receives is appended to the command log, one per line
# ("<time> <COMMAND> <argument> cwd=<folder>"), which is how the test counts
# the listings a batch of uploads costs. With a bytes-per-second limit, files
# are taken in and sent out no faster than that: a batch of uploads slow
# enough to watch land one by one in the window. Runs until stopped.
#
# Then, in another shell:
#   XDG_CONFIG_HOME=$(mktemp -d) ULTRAFILER_FTP_TEST_URL=ftp://127.0.0.1:2121 \
#   ULTRAFILER_FTP_TEST_LOG=<command log> ULTRAFILER_FTP_TEST_ROOT=<root folder> \
#   build/bin/FilerFtpServerTest
#
# Version: 1.0.0
# Last Modified: 2026-12-12
# Author: UltraCanvas Framework

import os
import sys
import time

from pyftpdlib.authorizers import DummyAuthorizer
from pyftpdlib.handlers import FTPHandler, ThrottledDTPHandler
from pyftpdlib.servers import FTPServer


def main():
    if len(sys.argv) < 2:
        sys.stderr.write("usage: ftp_test_server.py <root> [port] [command log] [bytes per second]\n")
        return 2
    root = os.path.abspath(sys.argv[1])
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 2121
    log_path = sys.argv[3] if len(sys.argv) > 3 and sys.argv[3] else os.devnull
    limit = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    os.makedirs(os.path.join(root, "locked"), exist_ok=True)
    log = open(log_path, "a", buffering=1, encoding="utf-8")

    class Handler(FTPHandler):
        def pre_process_command(self, line, cmd, arg):
            cwd = self.fs.cwd if self.fs else "-"
            log.write("%.3f %s %s cwd=%s\n" % (time.time(), cmd, arg or "", cwd))
            return super().pre_process_command(line, cmd, arg)

    authorizer = DummyAuthorizer()
    authorizer.add_user("tester", "secret", root, perm="elradfmwMT")
    authorizer.override_perm("tester", os.path.join(root, "locked"), perm="elr", recursive=True)
    Handler.authorizer = authorizer
    Handler.passive_ports = range(30000, 30100)
    if limit > 0:
        class Throttled(ThrottledDTPHandler):
            read_limit = limit
            write_limit = limit
        Handler.dtp_handler = Throttled
    FTPServer(("127.0.0.1", port), Handler).serve_forever()
    return 0


if __name__ == "__main__":
    sys.exit(main())
