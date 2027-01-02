- **`DirectProviderTests` no longer fails when the relay's news is slow.**
  `TestRelayOutOfReach` took the relay away from Iris right after Kim had
  accepted her request. That Kim did is news the relay brings Iris a moment
  later, and until she has heard, a file to Kim is refused ("... until then
  you can send text only") - so the picture she sends without a relay was
  refused whenever that news lost the race, and four more checks fell with
  it (seen once on a pull request's Linux row, and on the first local run).
  The test now has Iris send Kim a small file before the relay goes, waiting
  until it is taken and has arrived, as its sibling tests do. A test's race:
  ChatCube itself is unchanged. With the news held back 2.5 s in the provider
  the old test failed every time and the new one passed.
