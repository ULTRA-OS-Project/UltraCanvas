- **A changed e-mail address reaches the relay before the messages that wait.**
  Changed while ChatCube was offline, the address went to the relay together
  with what had been written meanwhile, and a message could be first: it was
  sent, although an ID writes to nobody until its new address is confirmed.
  Now the address goes first, and the messages wait for it.
  - An address that got lost on the way is sent again within seconds, no longer
    only at the next start.
  - If the relay refuses the address, the ID keeps the one it has and the
    messages go.
  - Opening the link at once could leave ChatCube waiting for it until it
    connected again: the relay's *to be confirmed* arrived after its
    *confirmed*, and counted. What was said first no longer undoes what was
    said last.
  - On the local network you can go on writing while the relay is out of reach,
    as before.
