- **UltraIM, ChatCube Direct: a changed address goes to the relay before the
  outbox does.** `Pump` holds back what is for others from the change until
  the relay answered `PUT /v1/profile` (`AddressGoesFirst`); until now both
  left side by side after a sign-in, and a message that was first went out
  before the new address was confirmed. A change that got no answer is sent
  again by the worker (`TendProfile`, `ProviderTimings::profileRetryMs`), one
  the relay refuses holds nothing back. Copies for the owner's own devices
  pass, and so does the local network while the relay is out of reach.
  And an answer to a request asked before the relay's newest word on
  `waits_for_email` - pushed meanwhile, on the socket's thread - no longer
  undoes it (`AskWhetherItWaits`): an ID whose link was opened at once could
  go on waiting until the next connection.
  `DirectDeviceEmailTests` holds, loses and refuses that request on its way.
