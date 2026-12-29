# mlkem-native (vendored)

ML-KEM (FIPS 203), the key encapsulation a quantum computer does not break,
in portable C90. UltraCrypt wraps it (`UltraCrypt_KemEncapsulate`,
`core/UltraCrypt/UltraCryptKem.cpp`); nothing else calls it.

- Upstream: https://github.com/pq-code-package/mlkem-native
- Version: 2.1.0 (4d69d6b0358e678e3a694ea1bb8404a41770f68e)
- License: Apache-2.0 OR ISC OR MIT, used here under the MIT licence (see LICENSE)

Vendored are the files of upstream's `mlkem/` folder without the assembler
backends (`src/native`, `src/fips202/native`, `mlkem_native_asm.S`), which are
off by default. The C code is the part upstream proves free of undefined
behaviour (CBMC). `core/UltraCrypt/UltraCryptMlKem.c` includes
`mlkem_native.c` with UltraCanvas's settings, so no file here is changed.

Do not edit; update by replacing with a newer upstream release.
