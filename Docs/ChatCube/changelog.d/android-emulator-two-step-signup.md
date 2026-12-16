- **Making a ChatCube ID takes two steps.** The first page asked for
  everything at once - name, e-mail, phone, the network box, how this
  device signs in and the passwords - which filled a phone's screen. Now it
  asks for the name alone, with **Next** (and **Recover my ChatCube ID**);
  the second step has the e-mail address and phone number, *Also find
  people on this network*, *Signing in on this device* and its passwords,
  **Create my ChatCube ID** and **Back**, which keeps the name. Each step
  says which it is (*Step 1 of 2: your name*, *Step 2 of 2: keeping your ID
  safe*), and the field that opens it has the focus with its hint still
  showing.
- **ChatCube for Android has been run.** CI now runs the x86_64 APK on a
  phone-sized emulator against a relay of its own: it makes an ID through
  both steps, opens *Chats*, *Me* and *New chat*, makes a group and types in
  its composer with the soft keyboard up, a screenshot of each
  (`scripts/android-emulator-chatcube.sh`, on `main` and on a pull request
  labelled `ci:emulator`). Its first run showed two flaws, both fixed in the
  framework: after **Next** the keyboard closed though the e-mail field had
  the focus, and each tap left the tapped button's tooltip up. The test now
  fails on either.
- **The message field stays above the keyboard on Android.** The keyboard
  used to cover the bottom of the window, composer included, so what was
  typed could not be seen; the window now makes room for it (the
  framework's change).
- **`ChatCube --relay <url>`** sets the relay before it starts and keeps it,
  as *Settings > Networks > Relay* does.
