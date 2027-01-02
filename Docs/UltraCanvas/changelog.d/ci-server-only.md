- **CI: a pull request that changes only server packages no longer builds the
  applications.** The services under `Server/` are Python and have workflows
  of their own; a one-line change to one still took a Linux and a Windows
  runner for the better part of an hour each. The Build's gate now asks
  `scripts/ci_server_only.py`, and where every changed file is a server's (or
  its workflow, or a note that goes with it) each row reports that it was not
  built. `Server/ChatCubeRelay` and the portal's `feedback/products.json`
  build as ever, since ChatCube's tests run the one and UltraFeedback has the
  other compiled in; a test looks through the sources for a file that joins
  them. A label such as `ci:linux-x86_64` builds such a pull request all the
  same, and `main` builds everything as before.
