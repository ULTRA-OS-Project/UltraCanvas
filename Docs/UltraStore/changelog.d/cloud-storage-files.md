- **The cloud storage keeps files** (portal 0.24.0). An account's folders and
  files are held in an object storage behind the store - Cloudflare R2 first,
  or any other with the S3 API, by changing the settings - and an application
  stores and fetches them through links for one file each. The storage's own
  key never leaves the server.
- **The amount an account has is binding**: a file that does not fit is refused
  before it is sent, uploads on their way count, and nothing is deleted when an
  amount runs out. The storage page and the account's page say how much is
  used, and the page for closing an account says that its files go with it.
- **Nothing is sold before there is a storage**: the offers show once one is
  connected and `ultrastore-portal storage check` can be asked whether it does
  what it must.
