- **The macOS packages carry UltraDatabase's PostgreSQL, MySQL / MariaDB and
  MongoDB drivers**, for Apple silicon and Intel. Their client libraries were
  not among those built for macOS (`MacOS/deps/vcpkg.json`), so a connection to
  such a server said that its driver was missing. CI now fails a macOS build
  configured without one of the three and runs the database suite against
  PostgreSQL, MySQL and MongoDB there.
  - MariaDB Connector/C is built with every way to sign in inside the library
    (`MacOS/deps/ports/libmariadb`), MySQL 8's standard one and MariaDB's PARSEC
    included.
  - A local build finds Homebrew's `libpq` and `mariadb-connector-c` too, which
    Homebrew keeps off the usual search path.
