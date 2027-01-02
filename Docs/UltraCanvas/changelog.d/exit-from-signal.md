- **A program told to quit by a signal always ends (Linux).**
  `RequestExitFromSignal`, the call for a signal handler, now wakes the event
  loop: a loop that waited for an event did not see the request when the signal
  arrived on another thread or just before the wait began. A second signal three
  seconds or more after one that is still unanswered ends a program that no
  longer reacts.
  - An open native dialog no longer holds the program up: it closes as if it had
    been cancelled.
  - `ExitFromSignalTest` covers each case.
