# The signing key

apt installs what is signed with a key it knows, so the key of ULTRA OS's
repository is what every installed system trusts. There is none yet: its owner
has to make it, and nobody else may.

1. On a computer of your own - not a build server, not a cloud session:

   ```bash
   Distro/scripts/make-signing-key.sh ~/ultraos-signing-key
   ```

   It asks for a password and writes the secret key and a revocation
   certificate to that folder. Keep both offline, in two places.
2. Commit the public key it writes here, `ultraos-archive-keyring.asc`. From
   then on `build-packages.sh` builds the package `ultraos-archive-keyring`,
   which gives a computer the key and the repository's address.
3. The address is `packages.ultraos.eu`, set in
   `Distro/packages/ultraos/keyring/ultraos.sources`. That host does not exist
   yet; change the file if the repository is to live elsewhere.
4. To sign on a build server, give it a signing subkey only
   (`gpg --quick-add-key <fingerprint> ed25519 sign 2y`, then
   `gpg --export-secret-subkeys`), so that a stolen server costs a subkey and
   not the repository.

A second key does not replace the first by itself: ship a keyring package with
both, signed with the old one, let every computer update, and only then sign
with the new one.

Until the key exists, an installed ULTRA OS gets Debian's updates and none of
ULTRA OS's own packages.
