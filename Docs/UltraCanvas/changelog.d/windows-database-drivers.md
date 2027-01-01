- **The Windows packages carry UltraDatabase's PostgreSQL, MySQL / MariaDB and
  MongoDB drivers.** CI did not install the MSYS2 packages `postgresql`,
  `libmariadbclient` and `mongo-c-driver`, and nothing noticed that the drivers
  were left out. It installs them now, fails a Windows build configured without
  one of the three, and runs the database suite on Windows x86_64 against
  PostgreSQL, MySQL and MongoDB.
  - The MongoDB driver builds with libmongoc 2 (`mongoc2`, what MSYS2 has) as
    well as 1.x.
  - New tests sign in to PostgreSQL, MySQL and MongoDB with a password -
    a wrong one is refused, and is not repeated in the message - without TLS
    and, where the server offers it, with TLS required.
- **`UltraDatabaseDuckdbExit.exe`, a test program, is no longer in the Windows
  package.**
- **The packages carry the sign-in plug-ins of the MySQL / MariaDB client**,
  which it opens by name when a server asks for one: `parsec.dll` in the
  Windows packages and SDK, `lib/mariadb/plugin` in the Linux package and the
  store's Linux packages, where MySQL 8's standard sign-in is one of them. A
  package that has the client and not its plug-ins is no longer made.
