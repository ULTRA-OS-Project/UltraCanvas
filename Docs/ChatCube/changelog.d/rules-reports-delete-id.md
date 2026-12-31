- **Making a ChatCube ID shows the terms, and the house rules to tick one by
  one.** Two new steps after the name: the terms of service and the privacy
  declaration, to read in English or German and accept; and *Our house rules* -
  no sexual abuse of children, no violence, no racism, no drugs or weapons, no
  terrorism, no harassment, nothing intimate without consent, no fraud - each a
  card with one sentence that says what it means. Continue waits for all eight.
  The relay keeps which version was accepted, and when. Both texts are in
  *Settings > Extras > About* too. The texts are drafts (0.2): once version 1.0 is
  in a release, whoever has an ID already is asked as well.
- **Report… for ChatCube's own chats.** In a chat's menu, a message's menu, a
  request from somebody new, and beside a public group: what is wrong, a few
  words, and the text of the message - never a picture or a file. It goes to the
  people who run the relay; the person is not told.
- **Delete my ID**, in *Settings > Extras*: the ID, its name, addresses, contacts
  and everything waiting for it are deleted at the relay, and the key and the
  chats on all the owner's devices. Without the application, the relay's page
  `/delete-id` does it by a link sent to the ID's e-mail address.
- **Relay 1.18.0**: takes reports and e-mails the operator that one came in
  (`CHATCUBE_RELAY_REPORTS_TO`); `deploy/moderate.sh` lists and decides them, and
  blocks an ID or closes a group with a reason its owner is told
  (`CHATCUBE_RELAY_SUPPORT_ADDRESS` is where to object); deletes an ID; keeps the
  terms accepted. ChatCube needs it for all of these - with an older relay the
  menus have no *Report…*, and *Delete my ID* says that the relay cannot do it.
