# UltraCloud

**Cloud storage accounts, providers and share links for every ULTRA OS app.**
Sibling of `UltraCanvas` (UI), `UltraNet` (networking), `UltraDatabase`
(storage), `UltraVault` (secrets) and `VirtualFS` (archives).

UltraCloud gives an app one call for "put this file in my cloud and give me a
link to it", and one place for the accounts behind that call. A cloud account
is set up once and every app — UltraMail attaching a link, UltraFiler sharing
from the context menu, UltraSocial hosting media — uses the same list and the
same default.

> **Status (2026-09, v0.2):** engine and dialogs implemented for
> **Nextcloud / ownCloud** (WebDAV + OCS share links), **generic WebDAV**
> (browse, upload, delete and rename; links only through a public
> web-folder URL),
> **Dropbox**, **OneDrive** and **Google Drive** (OAuth2 + PKCE through the
> system browser, tokens refreshed automatically), the **ULTRA OS Cloud**
> (the storage of an ULTRA OS account: browse, upload, download, delete and
> rename; no share links yet), **Cloudflare R2** (a bucket of one's own, in
> the Standard storage class, over its S3 API: browse, upload, download,
> delete, rename and links), **FTP / FTPS / SFTP**
> (browse, upload, download, delete and rename, so a file manager can carry
> a server as a drive; SFTP with a password or a private key; no share
> links)
> and an **in-memory demo provider**. iCloud Drive cannot mint links from an app at all. Providers
> can also ship as plug-in libraries. Sources under
> `UltraCloud/{include,core,providers,ui}`, targets `UltraCloud` (headless)
> and `UltraCloudUI` (dialogs), header `<UltraCloud/UltraCloud.h>`,
> `namespace UltraCloud`.

---

## Why a module, and why not VirtualFS

Copying a file into a synced OneDrive or Dropbox folder uploads it eventually,
but it never produces a link: a share link is minted by the provider's server
when asked, from a file id or a random token, and the local path carries no
mapping to it. Every provider therefore needs an **account** (credentials,
token refresh), an **API call** for the link, and a place to remember which
account is the default. None of that is an archive concern, which is what
VirtualFS owns. VirtualFS can later expose an account as a `cloud://` folder
*on top of* UltraCloud; the accounts and the links stay here.

What already existed and stays where it is:

- `UltraCanvas::GetCloudStorageFolders()` — discovery of the *local sync
  folders* (OneDrive, Google Drive, Dropbox, iCloud Drive) on this machine.
  UltraFiler's "Cloud Storage" places section. A good place to *browse for a
  file*; not an account and not a link.
- UltraNet's WebDAV plug-in (`IFileShareProtocolPlugin`) and HTTP client.
  UltraCloud's WebDAV provider speaks DAV directly over `UltraNet_HttpRequest`
  (PROPFIND, PUT, GET, MKCOL), so it needs no plug-in DSO on the path.

## How a link is generated, per provider

| Provider | Upload | Link comes from | Auth | Link shape |
|---|---|---|---|---|
| Nextcloud / ownCloud | WebDAV PUT under `/remote.php/dav/files/<user>/` | OCS Share API (`shareType=3`), with password, expiry, label | app password (Basic) | `https://cloud.example.com/s/<token>` |
| WebDAV server | WebDAV PUT; DELETE and MOVE, so it is a drive too | `publicBaseUrl` + path, when the DAV root is also served as a web folder | Basic | `https://files.example.org/pub/<path>` |
| Cloudflare R2 | `PutObject` up to 100 MiB, a multipart upload in parts of 64 MiB above; always in the Standard class | `publicBaseUrl` + path when the bucket has a public address; otherwise, or when an expiry is asked for, a signed address that ends after 7 days at the latest (`ShareLink::expiresAt`) | Access Key ID + Secret Access Key of an R2 API token, AWS Signature Version 4 | `https://files.example.org/<path>`, or `https://<account ID>.r2.cloudflarestorage.com/<bucket>/<path>?X-Amz-…` |
| Dropbox | `files/upload` up to 150 MB, an upload session (`upload_session/start` → `append_v2` → `finish`) in 8 MiB chunks above | `sharing/create_shared_link_with_settings` (password + expiry on paid plans); an existing link is reused | OAuth2 + PKCE, offline access | `https://www.dropbox.com/scl/fi/…` |
| OneDrive | Graph `PUT …:/content` up to 4 MB, an upload session in 10 MiB chunks above | Graph `createLink` (anonymous view; password + expiry on personal accounts) | OAuth2 + PKCE, `offline_access` | `https://1drv.ms/…` |
| Google Drive | multipart `files.create` (or a media update when the name exists) up to 5 MB, a resumable upload in 8 MiB chunks above | `permissions.create` (anyone with the link) + the file's `webViewLink`; no password / expiry | OAuth2 + PKCE, `access_type=offline` | `https://drive.google.com/file/d/<id>/view` |
| ULTRA OS Cloud | a link of the store portal's for this one file, then `PUT` to the object storage behind it, up to just under 5 GB | — (not built yet); a stored file can be handed over to another copy of an application (*A file for somebody without an account*) | the account's own sign-in, OAuth2 + PKCE | not possible yet |
| FTP / FTPS / SFTP | `UltraNet_FtpUpload`, missing folders created on the way | — (no FTP request mints a link) | user + password (`CURLOPT_USERNAME` / `CURLOPT_PASSWORD`); on `sftp://` a private key too (`Credentials::privateKeyFile`, the password as its passphrase); implicit TLS on `ftps://`, explicit on `ftpes://` | not possible from an app |
| iCloud Drive | — | Finder / share sheet only | — | not possible from an app |
| Demo (in memory) | in process | in process | — | `https://demo.ultra-os.local/s/<n>` |

**When a link ends.** `ShareLink::expiresAt` is the end the service gives the
link, not the one that was asked for: a Nextcloud administrator, a Dropbox
team or an organisation on OneDrive can have every link end, or end sooner,
without the application having asked. 0 means that no end is known. An
application that hands the link on says it - UltraMail writes the date in
front of the address.

| Provider | Read from |
|---|---|
| Nextcloud / ownCloud | `expiration` in the OCS answer: a date and time without a zone, in that of the person's account, read as this computer's |
| Dropbox | `expires` of the link, also of one made earlier that is given out again |
| OneDrive | `expirationDateTime` of the permission; the year 1 is "never" |
| Cloudflare R2 | the signature's own end |
| WebDAV, FTP, Google Drive | - (their links do not end) |

## How full an account is

`CloudService::GetUsage(accountId, usage)` asks the service how much the
account holds and how much it may, as a `StorageUsage`: `usedBytes`,
`limitBytes`, `unlimited`, and `FreeBytes()` for what is left. A number the
service does not give is `StorageUsage::kUnknown`, never 0. `moreUrl` is the
service's page to get more storage, to be opened in the browser; empty when it
names none.

| Provider | Asked with |
|---|---|
| Nextcloud / ownCloud, WebDAV | `PROPFIND` of the root for `quota-used-bytes` / `quota-available-bytes` (RFC 4331); `Unsupported` when the server has neither |
| Dropbox | `users/get_space_usage`; in a team, the member's own limit or the space the team shares |
| OneDrive | the drive's `quota` |
| Google Drive | `about.storageQuota` (Drive, Gmail and Photos together) |
| ULTRA OS Cloud | `GET /v1/storage` of the store portal; `moreUrl` is the page to get more, `handOverBytes` the largest file the account may hand over |
| Demo (in memory) | the sum of its files, against `MemoryProvider::SetLimit` |
| Cloudflare R2 | `Unsupported`: the S3 API has no such request, and a bucket has no limit of its own |
| FTP / FTPS / SFTP | `Unsupported`: there is no such request |

A provider offers it by implementing `IStorageUsageProvider` beside
`ICloudProvider` - an interface of its own, so provider plug-ins built before
it keep working.

An upload the account has no room for ends as `ResultCode::StorageFull` on
every provider (HTTP 507, Dropbox's `insufficient_space`, Google's
`storageQuotaExceeded`, FTP's 552), apart from every other refusal: it is the
moment an app says what to do about it - delete files, or get more storage.
The limit itself is the service's; UltraCloud reports it and does not enforce
one of its own.

## Architecture

```
  app (UltraMail, UltraFiler, UltraSocial)
        │  ShowAddAccountDialog / ShowCloudLinkPicker      UltraCloudUI
        ▼
  CloudService ──────────── AddAccount / List / Upload / Download / CreateShareLink / UploadAndShare
    ├── AccountStore        the account list + default      (UltraDatabase, SQLite)
    ├── ISecretStore        passwords / tokens by accountId
    │     ├── VaultSecretStore   UltraVault ("cloud.<id>.password"), the app's own vault
    │     └── MemorySecretStore  process-lifetime (tests, demos)
    └── provider registry   RegisterProvider / GetProvider / RegisterBuiltInProviders
          │                 + LoadProviderPlugins() for provider DSOs
          ├── HttpProviderBase                      one HttpFn, Basic / Bearer auth, HTTP → Result
          │     ├── WebDavProvider                  DAV over UltraNet HTTP
          │     │     └── NextcloudProvider         + OCS share API
          │     ├── R2Provider                      R2's S3 API, signed (AWS Signature V4)
          │     └── OAuthProviderBase               sign-in + refresh over UltraNet OAuth2
          │           ├── DropboxProvider           Dropbox API v2
          │           ├── OneDriveProvider          Microsoft Graph
          │           ├── GoogleDriveProvider       Drive API v3 (paths resolved to ids)
          │           └── UltraOsProvider           the store portal's /v1/storage + links
          ├── FtpProvider                           FTP / FTPS / SFTP over UltraNet FTP
          └── MemoryProvider                        in-process fake
```

Providers are stateless: every call receives the `Account` and the resolved
`Credentials`, so a provider never touches the stores. The HTTP call is a
seam (`HttpFn`) and so are the OAuth authorization and refresh (`OAuthHooks`),
which is how the tests drive every provider through fake servers.

### OAuth2 sign-in

The hosted providers sign in through the system browser: `CloudService::
SignInAccount` asks the provider to sign in, the tokens land in the secret
store, and the provider's account-info call fills the user name. By default
the sign-in goes through the **OAuth2 sign-in service** UltraNet's registry
names (`UltraNet_OAuth2SignInServiceUrl`, built in as ULTRA OS's
`https://oauth-callback.ultraos.eu`; `Server/OAuthCallback` is the
service): it holds the OAuth client registrations, so the application ships
no client id or secret, and it is the https address the providers redirect
to. The provider sends only the PKCE challenge and its scopes, collects the
authorization code from the service and exchanges it - and later refreshes
the token - through the service (`UltraNet_OAuth2AuthorizeViaService`,
`UltraNet_OAuth2ServiceRefresh`). Google Drive signs in as the service's
`google`, OneDrive as its `microsoft`, Dropbox as its `dropbox`
(`OAuthProviderBase::SignInServiceProviderId`). A provider that has an
**OAuth app registration of its own** (below) bypasses the service: UltraNet
runs the PKCE authorization-code flow against a loopback redirect
(`UltraNet_OAuth2AuthorizeInteractive`) and refreshes directly. An expired
access token is renewed from the refresh token inside `CloudService::Resolve`
before any call uses it, and the renewal is stored. A token the service
rejects (HTTP 401) although it had not expired here - revoked early, a clock
that is off, or one that ran out while a request waited on a service
limiting requests - is renewed the same way and the call made once more.

An installation that would rather not go through the service - a private
registration, a build without a service (`-DULTRANET_OAUTH_SERVICE_URL=""`),
`ULTRACLOUD_OAUTH_SERVICE_URL=off` - gives a provider an **OAuth app
registration** of its own — a client id (and, for confidential clients, a
secret) registered with Dropbox, Microsoft or Google. It is configuration,
never a literal in the code:

```cpp
UltraCloud::OAuthApp app;
app.clientId    = "…";
app.redirectUri = "http://127.0.0.1:53682/callback";   // must match the registration
UltraCloud::SetOAuthApp("dropbox", app);
```

or, without code, the environment: `ULTRACLOUD_DROPBOX_CLIENT_ID`,
`ULTRACLOUD_ONEDRIVE_CLIENT_ID`, `ULTRACLOUD_GOOGLEDRIVE_CLIENT_ID` (plus
`_CLIENT_SECRET` and `_REDIRECT_URI` where needed). `UsesSignInService(id)`
says whether a provider goes through the service, `CanSignIn(id)` whether it
can be signed in to at all; when neither a service nor a registration is
there the add-account dialog says so and the provider's `SignIn` returns
`Unsupported`. The service's address is the registry's one setting
(`ULTRACLOUD_OAUTH_SERVICE_URL` or `ULTRANET_OAUTH_SERVICE_URL` in the
environment, an INI file's `[service] url`, the built-in default), shared
with UltraMail.

The registration lives in **UltraNet's OAuth2 app registry**
(`<UltraNet/UltraNetOAuth2Apps.h>`), one per process and shared with
UltraMail; `SetOAuthApp` / `GetOAuthApp` / `HasOAuthApp` are UltraCloud's
profile of it: the `ULTRACLOUD_` environment prefix beside the shared
`ULTRANET_OAUTH_` one, `http://127.0.0.1:53682/callback` when a registration
names no redirect URI, and two aliases — `googledrive` falls back to a
`google` registration and `onedrive` to a `microsoft` one. So the Google and
Microsoft clients a UltraMail build bakes in (or an `oauth.ini` names) serve
Drive and OneDrive too, provided their consent screens carry the Drive and
Files scopes; a registration under the specific id always wins. An
application that wants an INI file of its own loads it with
`UltraNet_OAuth2LoadAppsFile(path)` and every module in the process sees it.

Scopes requested: Dropbox `account_info.read files.metadata.read
files.content.read files.content.write sharing.read sharing.write`
(`token_access_type=offline`); OneDrive `Files.ReadWrite User.Read
offline_access`; Google `https://www.googleapis.com/auth/drive`
(`access_type=offline`, `prompt=consent`).

### Cloudflare R2

One bucket of the person's own Cloudflare account as a drive (`R2Provider`,
id `r2`), over [R2's S3 API](https://developers.cloudflare.com/r2/api/s3/api/).
It is another thing than the ULTRA OS Cloud below, which also keeps its files
on R2, but on ULTRA OS's account and behind the store portal.

**Setting it up.** In the Cloudflare dashboard, under *R2 Object Storage*:

1. Create a bucket.
2. *Manage API Tokens* → create a token with *Object Read & Write*, for this
   bucket alone or for all. The page that follows shows the **Access Key ID**
   and the **Secret Access Key** - the secret this one time only.
3. In the add-account dialog choose *Cloudflare R2* and enter the two keys
   and, as the server URL, the endpoint with the bucket's name after it:
   `https://<account ID>.r2.cloudflarestorage.com/<bucket>` (with `.eu`,
   `.us` or `.fedramp` before `.r2` for a bucket kept in that jurisdiction;
   Cloudflare shows the endpoint without the bucket).
4. The *Public URL* is optional: the bucket's own domain or its `r2.dev`
   address. With it a link works as long as the file is there; without it a
   link is a signed one and ends after 7 days, which is R2's limit.

```cpp
Account a;
a.providerId    = "r2";
a.serverUrl     = "https://<account ID>.r2.cloudflarestorage.com/photos";
a.username      = accessKeyId;
a.publicBaseUrl = "https://files.example.org";   // optional
Credentials c;  c.password = secretAccessKey;
Result r = cloud.AddAccount(a, c, /*verify=*/true);
```

**What to know about it:**

- **The storage class is Standard**, asked for with every upload, whatever
  the bucket's default is: reading a file back costs nothing extra and there
  is no minimum time to keep it. The other class, Infrequent Access, has
  both. A rename leaves a file in the class it is in.
- **Cloudflare bills the bucket's owner** for what is stored and for the
  requests ([prices](https://developers.cloudflare.com/r2/pricing/)). A
  listing, an upload, each part of a large one and each copy are "Class A"
  requests, a download and a link "Class B"; deleting is free.
- **R2 knows no folders**, only keys: `/Docs/a.txt` is the key `Docs/a.txt`,
  and a folder made empty is an object `Docs/` of no bytes. Renaming or
  deleting a folder therefore goes through every file in it, one request
  each - on a folder of many thousands of files that takes a while. A rename
  copies on R2's side, refuses a name that is taken, and when a copy fails
  takes the copies back and leaves the folder as it was.
- **What arrives is checked**: every upload is signed with the SHA-256 of what
  was read from the disk, so a file damaged on the way is refused.
- **An upload that is called off** is ended on R2 as well, so its parts are
  not kept; one whose program was killed is cleared by R2 itself after 7 days.
- **A link has no password**; `Unsupported` when one is asked for.
- **Verify lists the bucket**, not the account: a token for one bucket may
  not list the others.

`AwsSignRequest` and `AwsPresignUrl` (`UltraCloudAwsSignature.h`) are the
signature alone, for another service that speaks S3; `R2AddressOf` accepts
only R2's own host.

The last test of `Tests/UltraCloud/test_r2.cpp` runs against a real bucket
when `ULTRACLOUD_TEST_R2_URL`, `ULTRACLOUD_TEST_R2_KEY_ID` and
`ULTRACLOUD_TEST_R2_SECRET` are set. It works in a folder of its own,
`uctest-<time>`, and removes it.

### The ULTRA OS Cloud

The storage every ULTRA OS account has (`UltraOsProvider`, id `ultraos`):
some of it free, more by the month or the year. The store portal keeps the
folders, the names and the limit; the files lie in an object storage behind
it (Cloudflare R2), and the service is described in
`Server/UltraStorePortal/README.md`, *Cloud storage*.

- **Signing in** opens the account's own page (`https://account.ultraos.eu`)
  as the public client `ultraaccount`, which is built in: there is no secret
  and no sign-in service in between. The scope `cloud_storage` is what lets
  the token ask for files.
- **An upload** asks the portal for room, sends the file straight from the
  disk to the link it gets, and tells the portal that it is there; only then
  it is a file. One that does not get through is cancelled, so that its room
  is free again at once.
- **The account's token goes to the portal alone**, never to the object
  storage: its links are signed for one file and a few minutes. A link that
  does not begin with `https://` is not followed.
- **How much an account keeps is the operator's to say**, not the
  application's: the limit is held by the portal before a link is handed out
  (`StorageFull`), and an account can be stopped from storing anything new -
  the upload then fails with the portal's reason in the message (HTTP 423).
- **Not encrypted by the provider.** An application that promises that only
  the person can read a file encrypts it before `Upload`.
- **An upload longer than the sign-in lasts** is not sent again: when the
  portal rejects the token after the file is through, the token is renewed and
  the portal is told once more (`RenewThreadCredentials`).
- `ULTRACLOUD_ULTRAOS_ACCOUNT_URL` and `ULTRACLOUD_ULTRAOS_STORE_URL` name
  another installation, both the same address when its account has no host of
  its own. Without a storage connected there, adding the account says so.

To try it without an account anywhere, run the portal with the storage
stand-in behind it (`Server/UltraStorePortal/tests/s3_stand_in.py`); the last
test of `Tests/UltraCloud/test_ultraos.cpp` runs against it when
`ULTRACLOUD_TEST_ULTRAOS_URL` and `ULTRACLOUD_TEST_ULTRAOS_TOKEN` are set.

### A file for somebody without an account

Not a share link, which anyone opens in a browser: a **word**, 43 random
characters, that an application passes to another copy of itself over a way of
its own - ChatCube in an encrypted message.

```cpp
std::string word;
Result r = service->HandOver(accountId, "/ChatCube/0f6b...", word);     // asked again: the same word
// ... on the other side, without an account:
r = CloudService::FetchHandedOver("ultraos", word, expectedBytes, localPath);
```

`HandOver` answers `ResultCode::NotInPlan` when the account's plan does not
have it for a file of this size; `StorageUsage::handOverBytes` is the largest
one, 0 for none. `FetchHandedOver` refuses another size than the one expected
before anything is fetched, goes on with a partial copy at `localPath` and
leaves one when it fails; `NotFound` when the file is gone. `TakeBack` ends the
word, and so does deleting the file. The service keeps files as they are given:
an application that promises more encrypts them first and sends the key along
with the word. A provider offers all this by implementing `IHandOverProvider`
beside `ICloudProvider`; the ULTRA OS Cloud does.

### A pass that says the account pays for a plan

Another service of the same people may give something only to who pays, and
know no accounts: ChatCube's relay texts the code that confirms a phone number
only for a ChatCube ID whose owner pays for a plan, because every SMS is its
operator's money. The storage's service knows who pays, and says it in a
**pass** it signs for one subject - `CloudService::GetPlanPass(accountId,
subject, pass)`, the subject being the ChatCube ID. The application carries
the pass over (`UltraIM_ShowPlanPass`); it is good for minutes, so it is asked
for when it is needed. `ResultCode::NotInPlan` when the account pays for
nothing now (`StorageUsage::moreUrl` is where it can), `Unsupported` for a
provider that signs none. A provider offers it by implementing
`IPlanPassProvider` beside `ICloudProvider`; the ULTRA OS Cloud does (the
portal's `POST /v1/chatcube/plan-pass`).

### Watching a transfer, and calling it off

`SetThreadTransferProgress` hears, on the calling thread and several times a
second, how many bytes of a file are through and how large it is; the HTTP
providers tell it, FTP and SFTP do not. `UltraNet_SetThreadAbortCheck` ends a
transfer, as `ResultCode::Cancelled`.

A token that runs out is renewed once for all the transfers of an account:
they wait for one renewal instead of each spending the refresh token. No
network while renewing is `ResultCode::Network`, not a sign-in that ended.

### Provider plug-ins

A cloud storage can also ship as a separate shared library, the way UltraNet
protocol plug-ins do. The library exports

```cpp
extern "C" void UltraCloud_PluginInit(const UltraCloud::UltraCloudPluginHost* host) {
    host->registerProvider(std::make_shared<MyCloudProvider>());
}
```

and `UltraCloud::LoadProviderPlugins()` dlopens every library in the plug-in
directory (`ULTRACLOUD_PLUGIN_DIR`, else `<executable dir>/plugins/ultracloud`)
and calls it. A plug-in derives from `HttpProviderBase` or `OAuthProviderBase`
like the built-in providers do.

## The session log, and what a refusal says

Every request a cloud provider makes goes through `HttpProviderBase::Send`,
so that is where it is logged. A caller that wants the lines sets a sink for
its thread around the calls it makes - UltraFiler's drive worker does, and
shows them in its connection log next to an FTP drive's commands and replies:

```cpp
UltraCloud::LogCallback previous = UltraCloud::SetThreadLog(
        [](const UltraCloud::LogLine& line) { Show(line.kind, line.text, line.httpStatus); });
cloud.List(accountId, "/Photos", entries);
UltraCloud::SetThreadLog(std::move(previous));
```

```
Step:      The access token has expired - renewing it
Step:      Access token renewed
Request:   POST https://api.dropboxapi.com/2/files/list_folder
Response:  200 OK - 420 ms
Step:      The listing continues - page 2 (2000 entries so far)
Request:   POST https://api.dropboxapi.com/2/files/list_folder/continue
Response:  429 Too Many Requests - too_many_requests (80 ms)
Step:      The service is limiting requests: it asks to wait 30 s
```

- **Request** lines are the method and the URL; **Response** lines the
  status, the service's own reason when it refused, and how long it took
  (`LogLine::httpStatus` carries the number). A request that got no answer
  at all is an **Error** line with the transport's reason.
- **Step** lines come from `CloudService` (an access token renewed, or the
  renewal refused - `invalid_grant` when the user revoked the access) and
  from the providers that page through a long folder (Dropbox, OneDrive,
  Google Drive).
- Nothing secret is written: no header (the `Authorization` bearer token
  among them), no body, and no value of a query parameter whose name says it
  carries one - `LoggableUrl` masks `tempauth=`, `key=`, `code=`, `sig=` and
  the like as `***` and drops a URL's user name and password.
- With no sink set on the thread nothing is formatted.

A failure's `Result` says the same things without the log
(`HttpProviderBase::FromHttp`):

- **Two languages.** `message` is English, for a log, a bug report and a
  comparison in a test; `ShownMessage()` is what a window shows: the same
  text in the person's language (`localMessage`), or `message` where a
  provider gave no translation. What the server itself said is in both, word
  for word. A provider builds the pair with `TrBoth` (UltraLocalisation) and
  hands it to `Result::Error`; a plain string is the same in both.
  `UltraCloudUI`'s `DescribeResult(r)` is the whole sentence to put before it.

- `message` keeps the service's reason, read from each service's error body
  (`ServerErrorReason`: Dropbox's `error_summary`, Graph's `error.code` and
  `message`, Google's `errors[].reason`, OAuth's `error` /
  `error_description`, the WebDAV `<s:message>`) - `list /Photos: HTTP 409 -
  path/not_found` rather than `HTTP 409`. A 401 says *sign-in rejected*, a
  403 *not allowed*, a 404 *not found*, each with the status and the reason
  after it.
- A request the service throttled - 429, a 503 with `Retry-After`, or Google
  Drive's 403 `rateLimitExceeded` / `userRateLimitExceeded` - is first sent
  again (below); when that does not get through it is
  `ResultCode::RateLimited`, and its message says how long the service asks
  to wait (`Retry-After` in seconds or as an HTTP date, `RetryAfterSeconds`).
- `diagnostics` carries the HTTP status, the service's reason, `Retry-After`,
  the request ID the service's support asks for (`x-dropbox-request-id`,
  `request-id`, `x-request-id`, ...), the URL that answered and the time it
  took, then the transport's connection chain when the request never got an
  answer (UltraNet fills `UltraNetResult::diagnostics` for a failed HTTP
  transfer as it does for FTP).

### Waiting out a service that limits requests

A throttled request was not acted on, so `Send` waits as long as the service
asks - or 1, 2, 4 s when it gives no time - and sends it again. How many
times, how long at most and how to wait is the calling thread's
`RateLimitPolicy`:

```cpp
UltraCloud::RateLimitPolicy policy;           // default: 3 more tries, waits up to 30 s, sleeps
policy.maxRetries = backgroundWork ? 0 : 3;   // work nobody waits on: fail at once
policy.maxWaitSeconds = 60;                   // a longer wait fails as RateLimited
policy.wait = [&](long long seconds) {        // false: stop waiting, fail now
    std::unique_lock<std::mutex> lock(mutex);
    return !stopping.wait_for(lock, std::chrono::seconds(seconds), [&] { return quit; });
};
UltraCloud::RateLimitPolicy previous = UltraCloud::SetThreadRateLimitPolicy(std::move(policy));
cloud.List(accountId, "/Photos", entries);
UltraCloud::SetThreadRateLimitPolicy(std::move(previous));
```

Each wait is a line in the log - *The service is limiting requests: it asks
to wait 20 s - trying again in 20 s (try 2 of 4)* - and so is a request given
up.

### Watching a sign-in

The browser sign-in logs its steps too: where it waits for the browser's
answer, the sign-in page it opens (its address without the query, which
carries the one-time state and code challenge), and whether the service gave
an access token or why it did not. The add-account dialog runs its sign-in on
a thread of its own; `AddAccountWatch` lets a host set that thread's log
sinks around it:

```cpp
UltraCloud::AddAccountWatch watch;
watch.onBegin = [](const Account& a) { /* on the sign-in thread: SetThreadLog(...) */ };
watch.onEnd = [](const Account& a, const Result& r) { /* put the sink back; r: how it ended */ };
watch.cancelled = [&] { return shuttingDown.load(); };   // optional: call it off
UltraCloud::ShowAddAccountDialog(window, cloud, onAdded, {}, "", watch);
```

The dialog's sign-in thread can outlive the dialog and the window that
opened it. Given a `std::shared_ptr<CloudService>`, the thread holds the
service until the sign-in ends; a service made with the shared_ptr
constructor keeps its stores alive too, so nothing the sign-in uses is freed
under it:

```cpp
auto accounts = std::make_shared<AccountStore>();
accounts->Open("myapp-cloud", dataDir + "/cloud.db");
auto cloud = std::make_shared<CloudService>(accounts, std::make_shared<VaultSecretStore>());
UltraCloud::ShowAddAccountDialog(window, cloud, onAdded);   // the thread holds `cloud`
```

A sign-in waits on the user for up to five minutes, and the user can walk
away. The thread that signs in sets a check for itself
(`SetThreadSignInCancel`); once it says true the wait for the browser ends
within a fraction of a second, the sign-in ends as `ResultCode::Cancelled`,
and `CloudService::AddAccount` / `SignInAccount` store no account. The
dialog's *Cancel* and close box set it, and so does `watch.cancelled`.

## A transfer keeps the file's dates

A file copied to a drive keeps the date it was made, and a file copied off
one is given the date the server holds - before, an upload was dated the
moment it arrived and a download the moment it was written. Every provider
reads the local file's dates (`UltraCanvas::GetFileTimes`) for an upload and
sets the server's on a downloaded file (`UltraCanvas::SetFileTimes`); a
service that cannot keep a date, or refuses, leaves the transfer a success.

| Provider | Upload sends | Download takes |
|---|---|---|
| FTP / SFTP | modified - `MFMT` / SFTP `mtime` after the file is written (`UltraNetFtpOptions::setRemoteModificationTime`) | modified - `MDTM` / the SFTP stat |
| WebDAV, Nextcloud | modified and created - `X-OC-Mtime` / `X-OC-CTime`, which Nextcloud and ownCloud keep; other WebDAV servers have no way and ignore them | modified - `Last-Modified` |
| Cloudflare R2 | modified - `mtime` in the object's metadata, the way rclone keeps it; a listing shows when the file was uploaded, since it does not carry the metadata | modified - `mtime`, else `Last-Modified` |
| Dropbox | modified - `client_modified` (Dropbox keeps no creation date) | modified - `client_modified` of `Dropbox-API-Result` |
| Google Drive | modified and created - `modifiedTime` / `createdTime` in the metadata (a replaced file: modified, in a metadata update after the bytes) | modified and created - the file's metadata |
| ULTRA OS Cloud | modified - `modified` in the request for room | modified - in the answer with the link |
| OneDrive | modified and created - `fileSystemInfo` (with the upload session's item, or an update of the item after a simple upload) | modified and created - the item's `fileSystemInfo` |
| Memory (demo) | modified and created | modified and created |

A creation date is set on the local copy where the system lets a program set
one (Windows, macOS). `HttpProviderBase::DownloadToFile` hands back the
answer's headers (`answered`) for the providers that read the date there.
`Tests/UltraCloud/test_file_dates.cpp` checks each row.

## Uploads to a server that writes them as they arrive

An FTP, FTPS or SFTP server writes an upload into the file as it comes in
(`ProviderCapabilities::partialUploadsRemain`), and the protocol has no way
to take one back: sent straight to its name, an upload that replaces a file
destroys the old one with its first byte, and one stopped part way leaves
the part looking like the file. `CloudService::Upload` and `UploadAndShare`
therefore, for every application (`UltraCloudUploads.h`):

- write the upload to a hidden part name beside the file
  (`UploadPartName`: `.report.pdf.part`) and rename it into place once the
  last byte is in (`PutUploadInPlace`). A server that will not rename onto
  an existing file - OpenSSH's SFTP, some Windows servers - has the old one
  set aside (`.report.pdf.replaced`) for that moment and put back if the
  rename fails.
- go straight to the name for an anonymous FTP login, a name too long to
  mark, a server that refuses the part name at STOR, and an account whose
  server refused to rename an upload - remembered in the account store for
  30 days (`AccountStore::UploadsDirect`).
- keep a `PendingUpload` in the account store while anything the upload
  wrote could be left behind: from before the first byte at a part name,
  from the moment the server created the file at its own name (the FTP
  provider watches the reply to STOR; on SFTP, which says nothing, a name
  that was free before the upload counts). A process that ends during the
  upload leaves the record too.

Every later call on that account - in the same run or the next - first
removes what those records point to, where it is still the upload's
(`IsLeftByPendingUpload`: any part; at the file's own name, one shorter than
the whole file), and says each step in the thread's log:

```text
An upload of "big.bin" did not finish: removing what it left (/up/.big.bin.part)
Not in the listing - the server may leave out names that start with a dot: removing it by name
Removed /up/.big.bin.part
```

A part the server will not remove stays recorded for the next run; one whose
server did not answer - or whose step the thread called off, quitting - is
asked again straight after a later call gets through
(`kPendingCleanupTriesPerRun` times a run), and a listing then leaves out
what was removed. An application has nothing to do for any of this; one that
asks before it quits can say that what an upload sent is removed later
(`partialUploadsRemain` on the account's provider).

### An upload complete before its rename

The connection can go - or the application quit - between the last byte and
the rename. The whole file is then under the part name, and it is put in
place rather than removed: the upload notes its record as complete
(`PendingUpload::completedAt`; its error says *it is given that name the
next time this account reaches the server*), and a part the folder lists at
the file's full size counts as complete too - a process that ended in
between (`IsCompletePart`). The next call that reaches the server gives it
its name (`PlaceCompletePart`):

| At the name | What happens |
|---|---|
| nothing (an old file set aside or not) | the part takes the name; a set-aside old file is removed |
| a file, the upload finished within the hour (`kCompleteUploadReplacesSeconds`) | it replaces the file, as the upload was doing (`PutUploadInPlace`) |
| a file, the upload older - or a folder | kept beside it as *name (2).ext* (`UploadKeptName`): what has the name may have been written since |
| the server refuses the rename | the part is removed, as before |

```text
An upload of "big.bin" was complete when the server stopped answering, before it had its name: giving it that name (/up/.big.bin.part)
"big.bin" is in place
```

A step that is called off or not answered is never taken for a refusal: the
account does not go over to uploading straight to its names, and the record
waits for the server to answer.

## Quick examples

```cpp
#include <UltraCloud/UltraCloud.h>
using namespace UltraCloud;

// Once per process.
RegisterBuiltInProviders();
AccountStore accounts;  accounts.Open("myapp-cloud", dataDir + "/cloud.db");
// The secrets go into the application's own vault (UltraVault::DeviceKeyVault,
// Docs/Modules/UltraVault/README.md), opened before the accounts are touched.
UltraVault::DeviceKeyVault vault(dataDir + "/vault", {"myapp.vault", "myapp.myapp."});
vault.TryAutoUnlock();
VaultSecretStore secrets;                            // "cloud.<accountId>.*" in that vault
CloudService cloud(accounts, secrets);

// Set up an account (the first one becomes the default).
Account a;
a.providerId = "nextcloud";
a.serverUrl  = "https://cloud.example.com";
a.username   = "erika";
Credentials c; c.password = "app-password";
if (Result r = cloud.AddAccount(a, c, /*verify=*/true); !r) Report(r.message);

// Share a file through the default account: upload + link in one call.
Account def;  accounts.GetDefault(def);
ShareLink link;
ShareLinkOptions opts;  opts.expiresAt = now + 7 * 86400;
if (cloud.UploadAndShare(def.accountId, "/home/erika/Q3.pdf", "", opts, link))
    body += "\nQ3.pdf: " + link.url;

// Browse.
std::vector<Entry> entries;
cloud.List(def.accountId, "/Documents", entries);
```

For an OAuth provider the account is created with a browser sign-in instead
of a password:

```cpp
Account d;  d.providerId = "dropbox";
cloud.SignInAccount(d, [](const std::string& url) { UltraCanvas::OpenURL(url); });
// d.username / d.displayName / d.accountId are filled from the provider
```

The dialogs (`UltraCloudUI`):

```cpp
#include "UltraCloudAccountDialog.h"
#include "UltraCloudPickerDialog.h"

UltraCloud::ShowAddAccountDialog(window, cloud, [](const Account& added) { ... });

// Narrowed to one kind of provider, with a title to match - what a host does
// when it offers "add an FTP drive" and "add a cloud drive" as two commands.
UltraCloud::ShowAddAccountDialog(window, cloud, onAdded,
        [](const std::string& id) { return id == "ftp"; },
        "Add an FTP / SFTP drive");
// A stored account in the same form, to be changed: filled in, the provider
// fixed, the password kept unless a new one is typed. After a sign-in that
// failed it offers "Save without signing in", for a server out of reach.
// False when there is no such account (or its provider is not in this build).
UltraCloud::ShowEditAccountDialog(window, cloud, accountId,
        [](const Account& saved) { /* re-read the list */ }, "Configure drive");
UltraCloud::ShowCloudLinkPicker(window, cloud, [](const CloudLinkPick& pick) {
    InsertIntoBody(pick.entry.name + ": " + pick.link.url);
});
```

For the FTP provider the dialog asks for the protocol (SFTP, FTP with TLS,
FTP over TLS, plain FTP), the server's name or address and the port - empty
for the protocol's own - each on its own rather than as one URL, and stores
them as the one URL the command line takes (`FtpServerUrl`:
`sftp://files.example.org:2222`, the protocol's own port left out so the
account keeps its id); a URL typed into the server field is refused with the
reason. The private key row, shown for SFTP, has a *Choose* button that opens
the file dialog in `~/.ssh`. A server URL whose scheme the provider does not
speak - `https://`, pasted from the browser - is refused by `Verify` before
anything is sent, so the command line and UltraFiler's "+ Drive" say so too.

The picker lists the accounts (default preselected), browses the chosen one,
uploads a local file into the current folder, and returns a share link for the
selected file. When no account exists yet it offers the add-account dialog,
whose "Add account" button becomes "Sign in in browser" for the OAuth
providers.

Both dialogs do their work on threads of their own - the picker's listings,
uploads and links, the add-account dialog's sign-in - and any of it can still
be running after the dialog, or the window that opened it, has closed. Give
them a `std::shared_ptr<CloudService>` made with the shared_ptr constructor
and each thread holds the service, and through it the stores, until it ends;
the `CloudService&` forms leave keeping the service alive to the caller.

## Public surface

| Header | Contents |
|---|---|
| `UltraCloudTypes.h` | `Result` / `ResultCode` (`RateLimited` for a throttled request, `StorageFull` for an upload the account has no room for, `NotInPlan` for what the account's plan does not include, `Cancelled` for a sign-in or a transfer called off; a failure carries `diagnostics` - the HTTP providers' status, reason, request ID and timing, and the transport's connection chain, which the FTP provider fills from `UltraNetResult::diagnostics`), `Account`, `Credentials` (password or token + refresh token + expiry, and the SFTP private key's path), `Entry`, `StorageUsage` (used, limit, unlimited, `FreeBytes`, `handOverBytes`), `ShareLinkOptions`, `ShareLink`, `ProviderCapabilities` |
| `UltraCloudProvider.h` | `ICloudProvider` (Verify, List, MakeDirectory, Upload, Download, CreateShareLink, SignIn, RefreshCredentials, AccountInfo, and the optional Delete / Rename); `IStorageUsageProvider` (`GetUsage`); `IHandOverProvider` (`HandOver`, `TakeBack`, `FetchHandedOver`); `IPlanPassProvider` (`GetPlanPass`); `SetThreadTransferProgress`, `SetThreadCredentialRenewal`, `RenewThreadCredentials`; `RegisterProvider`, `GetProvider`, `ListProviders`, `RegisterBuiltInProviders`; `UltraCloudPluginHost`, `LoadProviderPlugins`, `Get/SetPluginDirectory`; `SetThreadSignInCancel`, `SignInCancelled` |
| `UltraCloudHttp.h` | `HttpFn`, `HttpProviderBase` (auth from credentials, every request logged, a throttled request sent again, HTTP → Result with the service's reason; `DownloadToFile` writes a download to disk as it arrives, never holding the file in memory, with no whole-transfer time limit and a half-written file removed; uploads send their bytes from the file as they go - `UltraNetHttpRequest::bodyFilePath`, a range of it per upload-session chunk - except Google Drive's multipart body, at most 5 MB), `RateLimitPolicy`, `SetThreadRateLimitPolicy` |
| `UltraCloudLog.h` | The session log: `LogKind`, `LogLine`, `LogCallback`, `SetThreadLog`, `ThreadLogActive`, `LogToThread`; `LoggableUrl`, `ServerErrorReason`, `RetryAfterSeconds` |
| `UltraCloudOAuth.h` | `OAuthApp` (= `UltraNetOAuth2App`), `SetOAuthApp` / `GetOAuthApp` / `HasOAuthApp` / `UsesSignInService` / `CanSignIn` / `DefaultRedirectUri` / `EnsureOAuthAppsRegistered` (the profile of UltraNet's shared app registry and its sign-in service), `OAuthHooks`, `OAuthProviderBase` (`OAuthConfig`, `SignInServiceProviderId`, `OAuthServiceConfig`) |
| `UltraCloudFtp.h` | `FtpProvider`, `FtpOps` (the injectable FTP seam), `FtpTransportFor`, `FtpHostAndBase`, `FtpUrl`, `FtpEntryToEntry`, `FromFtp`; the server as a form asks for it: `FtpServer`, `FtpServerOf`, `FtpServerUrl`, `FtpDefaultPort`, `FtpSchemeKnown` |
| `UltraCloudDropbox.h` | `DropboxProvider`, `DropboxPath` |
| `UltraCloudOneDrive.h` | `OneDriveProvider`, `OneDriveItemUrl` |
| `UltraCloudGoogleDrive.h` | `GoogleDriveProvider` (+ `ResolveId`), `GoogleDriveChildQuery` |
| `UltraCloudUltraOs.h` | `UltraOsProvider`: the storage of an ULTRA OS account, through the store portal and its links |
| `UltraCloudR2.h` | `R2Provider` (`SetUploadLimits`, `SetCopyLimits`, `kLongestLinkSeconds`), `R2Address`, `R2AddressOf` |
| `UltraCloudAwsSignature.h` | AWS Signature Version 4: `AwsKey`, `AwsSignRequest`, `AwsPresignUrl`, `AwsQuery`, `AwsHash`, `AwsHashFile` |
| `UltraCloudAccounts.h` | `AccountStore` (Open, Upsert, Remove, Get, List, SetDefault, GetDefault; the uploads' records: `AddPendingUpload`, `RemovePendingUpload`, `ListPendingUploads`, `SetUploadsDirect`, `UploadsDirect`), `MakeAccountId` |
| `UltraCloudUploads.h` | Uploads to a server that writes them as they arrive: `UploadPartName`, `UploadNameOfPart`, `UploadSetAsideName`, `IsAnonymousFtpLogin`, `InPlaceOps` / `InPlace` / `PutUploadInPlace`, `PendingUpload`, `IsLeftByPendingUpload`, `kPendingUploadMaxAgeSeconds`, `kPendingCleanupTriesPerRun`; a complete upload whose rename was cut off: `IsCompletePart`, `CompletePartReplaces`, `kCompleteUploadReplacesSeconds`, `UploadKeptName`, `AtName` / `CompletePart` / `PlaceCompletePart` |
| `UltraCloudSecrets.h` | `ISecretStore`, `VaultSecretStore`, `MemorySecretStore`, `MigrateLegacyFileSecrets` (carries the obfuscated per-account files of earlier builds into a store once) |
| `UltraCloudService.h` | `CloudService` (over stores the caller keeps, or owning shared ones; AddAccount, SignInAccount, RemoveAccount, List, Upload, Download, CreateShareLink, UploadAndShare, `GetUsage`, `HandOver` / `TakeBack` / `FetchHandedOver`, `GetPlanPass`, and the change verbs Delete / Rename / MakeDirectory); `TransfersInProgress` - the uploads and downloads under way, for a host that asks before it quits |
| `UltraCloudWebDav.h` | `WebDavProvider` (with `Delete` and `Rename`: DELETE and MOVE) and the helpers `EncodePath`, `JoinUrl`, `NormalizePath`, `ParseMultistatus`, `ParseQuota`, `PublicFolderLink`, `WebDavErrorMessage` |
| `UltraCloudNextcloud.h` | `NextcloudProvider`, `NextcloudDavUrl`, `BuildOcsShareForm`, `ParseOcsShareResponse` |
| `UltraCloudMemory.h` | `MemoryProvider` (+ `Seed` / `SetLimit` / `Clear`) |
| `ui/UltraCloudAccountDialog.h`, `ui/UltraCloudPickerDialog.h` | `ShowAddAccountDialog` (over a shared or a caller-kept service, with an optional provider filter, title and `AddAccountWatch`), `ShowEditAccountDialog` (a stored account in the same form, its password kept unless a new one is typed; an OAuth account saved as it is or signed in again), `ShowCloudLinkPicker` (over a shared or a caller-kept service) (the `UltraCloudUI` library) |
| `ui/UltraCloudUiStyle.h` | The dialogs' shared palette and control styles (`UiStyle::PrimaryButton`, `SecondaryButton`, `StyleInput`, `MakeCaption`, `ListHeader`) — the same look as the ULTRA OS apps that host them |

## Building and testing

```sh
cmake -S . -B build -DBUILD_ULTRACLOUD=ON -DULTRACANVAS_BUILD_ULTRACLOUD_TESTS=ON
cmake --build build --target UltraCloudTests
ctest --test-dir build -R UltraCloud --output-on-failure
```

The suite is headless: the account store runs on an in-memory SQLite
database, the secret store on a temp directory, the providers against a fake
`HttpFn` that records the requests (PROPFIND with `Depth: 1`, MKCOL, PUT, the
OCS POST, Dropbox's `Dropbox-API-Arg`, Graph's upload session and
`Content-Range` chunks, Drive's path queries and multipart create) and
answers with canned bodies, and the OAuth flow through `OAuthHooks`. R2's
signature is checked against the examples Amazon publishes, and the provider
against a bucket in memory that refuses a request with a wrong content hash,
as R2 does (`test_r2.cpp`). The
large-upload paths are exercised with small thresholds
(`SetUploadLimits(simpleLimit, chunkSize)` on the three hosted providers),
so a 25-byte file walks the same start / append / finish, upload-session or
resumable code as a multi-gigabyte one. The FTP uploads' part names, their
records, the cleanup and the placing of a complete upload whose rename was
cut off run against a fake FTP server that can refuse renames, deletes or
dot names, hide dot names from a listing, break an upload part way, stop
answering once an upload is in, call a rename off or not answer at all
(`test_uploads.cpp`). Chunks are read from disk as they are
sent; a large upload never holds more than one chunk in memory.

## Roadmap

1. **System-wide account list**: one store under the user's config dir
   shared by all apps (today each app opens its own `cloud.db`), secrets in
   UltraVault once the platform-native backends land.
2. **VirtualFS provider** `cloud://<account>/…` so any app that walks
   VirtualFS can walk a cloud account.
3. **Sync-folder shortcut**: offer `GetCloudStorageFolders()` results as a
   place to pick a local file from, then upload + link through the matching
   account.
4. The ULTRA OS Cloud, which is a provider already, as the default account.
