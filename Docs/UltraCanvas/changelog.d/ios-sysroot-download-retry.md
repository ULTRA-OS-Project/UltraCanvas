- **The iOS build waits for a server that refuses a download.**
  `scripts/ios-bootstrap-sysroot.sh` runs vcpkg again, up to four times with a
  growing wait, when all it lacked were sources that did not download; before,
  one refused archive ended the run. A library that does not compile still
  ends it at once.
