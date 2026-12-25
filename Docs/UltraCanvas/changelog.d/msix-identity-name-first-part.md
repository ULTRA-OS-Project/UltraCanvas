- **The MSIX guide says what `MSIX_IDENTITY_NAME` really is: the first part of
  the identity name.** `package-win-msix.sh` adds `.<package name>` to it, but
  the guide, the script's own help and its error message asked for Partner
  Center's full *Package/Identity/Name*. A package built that way was called
  `....UltraTexter.UltraTexter`, which is not the product's identity. The same
  goes for the Actions variable `MSIX_TEXTER_IDENTITY_NAME`.
