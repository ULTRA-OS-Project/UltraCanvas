- **UltraCloud speaks Cloudflare R2** (`R2Provider`, id `r2`): a bucket of
  the person's own Cloudflare account, offered wherever an application adds a
  cloud account - UltraFiler carries it as a drive, UltraMail shares a file
  from it. It browses, uploads, downloads, deletes, renames and makes folders
  and links.
  - Every file goes into R2's Standard storage class, whatever the bucket's
    default is.
  - It signs in with the Access Key ID and the Secret Access Key of an R2 API
    token. A link is the bucket's public address when it has one, otherwise a
    signed one that ends after 7 days, R2's limit; `ShareLink::expiresAt` says
    when.
  - A file over 100 MiB goes up in parts, straight from the disk; what
    arrives is checked against a SHA-256 of what was read, and an upload
    called off leaves no parts behind.
  - How to make the token and what to enter:
    `Docs/Modules/UltraCloud/README.md`, *Cloudflare R2*.
- **AWS Signature Version 4** for a service that speaks S3:
  `AwsSignRequest` and `AwsPresignUrl` (`UltraCloudAwsSignature.h`).
- **The add-account dialog's hint is there again after the provider is
  changed.** Chosen from the list, *FTP / SFTP server* showed no hint at all;
  now the hint and the *default account* switch lie under the form's rows and
  are as tall as their text, in every language.
