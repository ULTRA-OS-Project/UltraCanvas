- **ChatCube Direct: a relay connection closed in the moment it was made was
  not noticed.** The connection is read as soon as it is there, and a close that
  was read before `RelayClient` had noted which connection it is on was not
  matched to it: ChatCube showed "Connected" and nothing came in until it was
  started again. The connection is noted before it is read now.
  - A connection the relay closed, or that broke, was never given back to
    UltraNet: each one kept two files open for as long as ChatCube ran.
