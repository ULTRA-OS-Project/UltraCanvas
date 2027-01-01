- **UltraVerify, its second phase: people** (`Server/UltraStorePortal` 0.36.0, its README's *UltraVerify*). Anybody from 16 on can have checked who they are
  and how old, in a video call or with a picture of their document. **Still off until `ULTRASTORE_PORTAL_VERIFY=1`.** After the update: `migrate`, and
  `migrate --database verify` where UltraVerify has a database of its own; and the two new parts of `deploy/nginx.conf`, for the papers under the store's address
  and for the page that checks a code.
  - The picture is prepared on the person's device: what it is for and the date across it, its number covered. It is encrypted as it arrives and gone with
    the decision, after 14 days at the latest; the daily job looks for one that is left and fails when it finds one.
  - Our services can ask at the sign-in whether somebody is 16 or 18 or older, for their checked name and for the organisations they act for. The person
    says yes first, sees who was told what and can end it. **A service never learns a "no"**, nor that somebody is too young.
  - One statement can be shown as a QR code that is good for five minutes and checked without a network.
  - An adult who wants it has *Identity checked* beside their name under reviews, as long as the account shows the name that was checked.
  - A telephone number is proven with a code by text; the number itself is not kept.
  - The new application [UltraVerify](../UltraVerify/README.md) does all of this in a window; its calls are under `/v1/verify/`.
- **Affiliates are checked by UltraVerify where it is on.** The programme learns whether somebody was met and is an adult, not their name or birthday; what it
  had written down of a document itself is moved there and deleted. Affiliates who were there before are asked to be met within six months, and nothing of theirs stops for it.
