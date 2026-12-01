- **iOS: UltraCrypt trusts what the system trusts.** iOS has no way to list
  the roots it trusts, so OpenSSL's store has none of them there. Now, when
  OpenSSL finds no root for a certificate, `UltraCrypt_CheckCertificate`
  asks the system about the whole chain through SecTrust, with the S/MIME
  policy for mail signing and encryption, at the time asked for. iOS's
  verdict is the answer: trusted, expired, not yet valid or revoked.
  Mail certificates from public authorities verify on iOS as they do
  elsewhere.
