# UltraCloud/ui/UltraCloudAccountDialog.cpp

- **0.11.0** (2026-12-27) Cloudflare R2: its keys by the names Cloudflare gives them, the bucket's address checked before anything is sent; the hint is as tall as its text and always shown (a change of provider hid it)
- **0.10.3** the ULTRA OS Cloud among the providers
- **0.10.2** "Use as the default cloud account" wraps instead of being cut in a longer language
- **0.10.1** the colours are the theme's (UiStyle 0.3.0): the form is dark under a dark look, so its dropdowns, fields and the checkbox's label read on it
- **0.10.0** the status line is as tall as what it says, so a long refusal is read whole; the edit form offers "Save without signing in" once a sign-in has failed
- **0.9.0** ShowEditAccountDialog: the same form over a stored account, filled in, the provider fixed; an empty password keeps the stored one, and an OAuth account is saved as it is or signed in again
- **0.8.2** the FTP provider asks for the protocol, the server and the port each on its own; the private key is chosen with a file dialog; a refusal is shown whole, on two lines; the callbacks reach the widgets through plain pointers; the texts through Tr
- **0.8.1** a failed sign-in says why in a translated sentence by its result code (DescribeResult); the service's technical message is the status line's tooltip
- **0.8.0** every text a person reads goes through Tr / TrF (the standard set: UltraFiler and UltraPress both show this dialog); the OAuth hint is one sentence with the provider as {0}
- **0.7.1** a private key row for SFTP
- **0.7.0** the shared_ptr form: the sign-in thread holds the service until it ends
