- An ID chats once its e-mail address is confirmed (relay 1.20.0). Until the link in the e-mail was opened,
  ChatCube says so over the chats, with *Send again* and *Edit profile*, and nothing is written, called, added or
  joined on its own network; the other messengers work, and what others send arrives. It goes on by itself the
  moment the link is opened. The same holds after the address was changed, and for IDs from before that never
  confirmed theirs. A relay that cannot send e-mail asks for none; `CHATCUBE_RELAY_REQUIRE_EMAIL=0` switches it off.
- *Recover my ChatCube ID* sends its e-mail also when the ID's address was never confirmed; confirming the recovery
  confirms the address. An ID without recovery gets an e-mail that says so, with the link that confirms the
  address. An ID that did confirm the address always comes before one that did not.
- Saving the profile on a linked device no longer takes the ID's e-mail address and phone number away, and a device
  that was off while the address was changed on another one no longer puts the old address back at its next sign-in.
