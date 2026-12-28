- **CI: a change to ChatCube starts no iOS build either.** The iOS build runs
  on `main` only when code that nothing but an iOS app is made of changes, and
  otherwise when it is asked for: with the label `ci:ios` on a pull request,
  or by hand - as before ChatCube is published for iPhone or iPad.
