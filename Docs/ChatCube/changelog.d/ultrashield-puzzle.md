- **Making IDs by the thousand costs something now (UltraShield).** A
  ChatCube ID is a key, and a relay made one for every request: whoever
  wanted a hundred thousand had them for the asking. The relay (1.19.0) now
  gives a network its first three IDs of an hour as before, and makes the
  next only for a computer that solves a puzzle first - computing, a third of
  a second at the start and double with each doubling of the IDs that network
  asked for, sixty an hour at most. ChatCube solves it by itself while the
  sign-in page connects; there is nothing to look at and nothing to type. It
  is a price, not proof of a person: a computer solves it, a larger one
  faster.
  - **Updating a relay:** a ChatCube from before this cannot solve the puzzle
    and says so in the relay's words. Where many people make their IDs from
    one address with older ChatCubes, set `CHATCUBE_RELAY_REGISTER_PUZZLE=off`
    until they have updated.
- The relay keeps at most 50,000 sign-in challenges waiting for their answer
  (the oldest goes), and its nginx configuration limits what nobody has to
  sign in for to two requests a second from one address.
