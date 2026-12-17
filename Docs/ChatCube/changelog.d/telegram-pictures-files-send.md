- **Telegram: pictures, videos, files and voice messages are sent.** Every
  one of them ended as *Not sent*, with the reason `400 InputFile is not
  specified`, because the Telegram library ChatCube ships (TDLib 1.8.69)
  expects the file in a different place in the request than ChatCube put
  it. ChatCube now sends it where the library in use reads it. Text
  messages and ChatCube's own network were never affected. What failed
  this way has to be sent once more.
