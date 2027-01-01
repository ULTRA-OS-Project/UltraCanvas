- **Why a network call failed is said in the person's language in more cases**:
  a refused access, a file on this computer that cannot be read or written, a
  bare HTTP status, an answer that is too large, a protocol that is not
  installed, a new or changed SSH key (`UltraNet_ResultText`).
- **`UltraNet_FailureText(result)`** is that reason as one string that is never
  empty, **`UltraNet_FailureText(response)`** the same for an async request, and
  **`UltraNet_SignInText(result)`** is the one for a sign-in in the browser.
  `UltraNetResponse::transferCode` is new: the code that goes with
  `transferError`, which had only English words.
- The proxy test and a document that is fetched from a web address use them.
