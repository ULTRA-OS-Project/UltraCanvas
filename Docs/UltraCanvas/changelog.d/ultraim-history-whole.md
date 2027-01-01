- **ChatCube Direct: the history from another device comes whole.** A
  linked device could report it as finished with the older messages of a
  chat missing:
  - `HandleHistoryAnswer` gave the pending question up before it had written
    down where the chat goes on. The worker, woken in between, asked for the
    same page again, and the second answer - which does not get on - ended
    the chat. Nothing is asked now while an answer is written down, and a
    chat goes on from the place that was asked for.
  - An answer to `UltraIMHistoryScope::Recent` that came after `Everything`
    was asked for could end the first chat for both. An answer now counts
    only for the request it belongs to.
