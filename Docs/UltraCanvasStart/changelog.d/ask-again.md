- **A request the server does not answer is made again.** One connection in
  fifty to start.ultraos.eu was reset. When that hit the update check after
  its first question, a Mac was told that "0.9.826 is out, without ... yet",
  although 0.9.823 was there for it. The check and *Download* now ask up to
  three times, and when there is still no answer, *Newest SDK* and
  `--update-check` say that the server did not answer. A version that has no
  archive for the machine is reported as before, without asking again.
