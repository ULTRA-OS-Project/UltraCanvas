- **CI: a Windows row whose MSYS2 has no package keys makes them again.** MSYS2
  makes its keyring the first time it starts, and nothing noticed when that
  failed: the row then stopped at "key ... is unknown" five times over, before
  a line was compiled. `scripts/ci-msys2-keyring.sh` looks at the keyring
  before the first download and makes a new one when it is not whole.
