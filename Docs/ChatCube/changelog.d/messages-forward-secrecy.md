- **Old messages stay secret even if a key is stolen later.** Every ChatCube
  message now has a key of its own, which both sides throw away once it was used.
  Whoever recorded your encrypted messages and gets hold of your key or your
  computer later cannot open what you had already read by then. Before, the same
  key opened everything two people ever wrote to each other.
  - **A future quantum computer does not open them either:** the keys are also
    made with ML-KEM-768, the method standardised against it (FIPS 203).
  - Nothing to switch on. Both people need this version; with somebody who has an
    older one you chat as before, and the protection begins by itself with the
    first answer after they update.
  - If your computer lost its message record, messages still on their way are
    asked for again by themselves, and the sender's ChatCube sends them once
    more.
  - What it does not cover: the history on your own computer (it is encrypted
    there, and opens with your key vault), and voice and video calls, which have
    their own encryption without the protection against quantum computers.
- **An older server that has no public groups is recognised again**, so ChatCube
  says that it needs a newer one.
