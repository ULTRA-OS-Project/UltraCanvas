# UltraCanvas/include/UltraCrypt/UltraCryptCore.h

- **0.7.0** key encapsulation: ML-KEM-768 (FIPS 203), which a quantum computer does not break
- **0.6.1** UltraCrypt_HashFile and UltraCryptHasher take UltraCryptHashOptions and refuse SHA1 without allowLegacy, as UltraCrypt_Hash always did
- **0.6.0** UltraCrypt_AesGcmDecrypt (portable AES-GCM, interop); Argon2id with more than one lane (UltraCryptKdfParams::parallelism), for files written elsewhere
- **0.5.0** UltraCrypt_DeriveKeyPbkdf2 takes UltraCryptHashOptions: PBKDF2-HMAC-SHA-1 with allowLegacy, for OpenDocument's password encryption
- **0.4.1** X.509 and CMS in UltraCryptX509.h
- **0.4.0**
