- **ChatCube Direct: a provider shut down a second time kept its connection.**
  After a shutdown, a new sign-in and another shutdown, the last one did
  nothing: the connection to the relay stayed up while the provider was
  destroyed, and an answer coming in at that moment hung the process or damaged
  its memory. `Shutdown` now ends whatever is there, however often it is called.
  (`DirectDeviceTests` hung on it now and then in CI.)
