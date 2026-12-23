- UltraCrypt: key encapsulation with ML-KEM-768 (FIPS 203), which a quantum
  computer does not break: `UltraCrypt_KemEncapsulate`,
  `UltraCrypt_KemDecapsulate`, `UltraCrypt_GenerateKemKeyPair` and
  `UltraCrypt_KemKeyPairFromSeed`, on the vendored mlkem-native in every
  build. To be used together with X25519, never instead of it.
