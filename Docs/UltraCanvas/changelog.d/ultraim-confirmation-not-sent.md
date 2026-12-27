- **UltraIM: an account's profile says when the link for its e-mail address or
  the code for its phone number could not be sent.**
  `UltraIMAccountProfile::emailLinkFailed` and `phoneCodeFailed`, and a
  `ProfileChange` event when the service says so after a sign-in or a changed
  address or number; `UltraIM_ResendContactCode` fails then. Plug-in interface
  24: provider modules are rebuilt with the application.
