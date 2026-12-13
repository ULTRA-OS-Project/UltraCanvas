- **A tool bar over the message under the pointer.** Hovering a bubble shows
  four small icons over its top right corner, as UltraFiler shows them over
  a file: *Reply*, *Edit*, *Copy text* and *Delete*. A button the message
  does not allow (Edit on someone else's message, Copy on a picture without
  words) is greyed, and its tooltip says so. Copy answers with a check mark
  that flashes on its button; Delete asks *for me* or *for everyone* in a
  small menu when both can be done. The right-click menu stays as it was.
- **Telegram's animated emoji and stickers play.** An emoji sent alone,
  which Telegram plays as an animation, showed as "[AnimatedEmoji - not
  shown in ChatCube yet]". It now plays in its bubble, looping, as do
  Telegram's animated stickers (Lottie, .tgs), drawn by rlottie. The chat
  repaints only while one is in sight. A ChatCube built without rlottie
  shows the sticker's still picture instead, or the emoji itself, large.
- **Animated stickers play on Windows and macOS too.** MSYS2 and Homebrew
  have no rlottie, so those builds showed the still picture. ChatCube now
  builds the copy of rlottie bundled in `UltraCanvas/third_party/rlottie`
  wherever the system has none; Linux keeps using `librlottie-dev`.
- **Video stickers show their picture.** A Telegram sticker that is a video
  (.webm) showed an empty box once its file had come; it shows its preview
  picture, or its emoji.
- **The date tooltip no longer covers the tool bar.** A message's tooltip
  (its date, and how far our message got) opens under the bubble, and only
  while the pointer is on the bubble.
