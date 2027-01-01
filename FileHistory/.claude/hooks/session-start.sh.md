# .claude/hooks/session-start.sh

- **1.10.0** (2026-12-26) origin/HEAD named and fetches prune, so a branch GitHub deleted after its merge no longer reads as unpushed in the image's Stop hook
- **1.9.0** Python's websockets package (pip, as CI): the loopback server of UltraNet's WebSocket tests, twelve of which skipped here; libavahi-client-dev, without which the mDNS plug-in was not built
- **1.8.0** libc++'s headers unpacked privately for scripts/check_libcxx_syntax.py (the Windows rows' library); not installed: libc++-dev removes libunwind-dev, and GStreamer with it
- **1.7.0** xvfb, xauth and xclip, for the window tests CI runs on a virtual display
- **1.6.0** Tesseract, Leptonica and the English OCR data (the OCR plugin)
- **1.5.0** the fetch refspec widened to every branch and the session's branch copy fetched, for the Stop hooks on a shallow clone
- **1.4.0** openssh-server, for the SSH tunnel tests
- **1.3.0** the libraries of the MQTT, AMQP, CoAP, SNMP and SSH plug-ins
- **1.2.0** the de_DE.UTF-8 locale the locale tests need
- **1.1.1** Hunspell and the en_US dictionary, as CI now installs
- **1.1.0** every library CI installs, not only libsodium
- **1.0.0**
