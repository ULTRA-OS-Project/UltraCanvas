- **UltraIM Telegram: photos, videos, files and voice notes reach TDLib
  1.8.65 and later.** TDLib 1.8.65 moved a media message's file into an
  object of its own (`inputPhoto`, `inputVideo`, `inputDocument`,
  `inputVoiceNote`). The provider still put the file where earlier versions
  read it, and TDLib 1.8.69 - the one the build ships - found no file there
  and refused every such message with `400 InputFile is not specified`.
  The requests are now built in the layout of the library in use, chosen by
  its version when it is loaded (`Request::NestedMediaFor`,
  `Request::SetNestedMedia`). Checked against TDLib 1.8.60, 1.8.64, 1.8.69
  and 1.8.72.
  - `TelegramTdlibTests` only checked that TDLib parses each request, and
    TDLib parses a file put where it reads none. It now also makes each file
    of a media request a kind TDLib does not know, in turn, and checks that
    the request then no longer parses - which proves TDLib reads the file
    where the request puts it. With the earlier layout that check fails
    against 1.8.69.
  - The test suite's stand-in for TDLib (`FakeTdJson`) reads a media
    message where 1.8.65 and later read it, and answers
    `InputFile is not specified` for a file anywhere else, as TDLib does.
