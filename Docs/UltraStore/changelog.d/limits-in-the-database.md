- **Every limit of the portal counts the same whichever worker process
  answers.** Orders, reports, reviews, quotes, affiliate links, codes and
  texts, uploads, shared files, recovery keys, advertisement events: each
  was "so many in an hour for one address", counted in the memory of the
  worker process that happened to answer - so, in practice, as many times
  the limit as there were workers. They are counted in the database now, as
  the sign-in and the sign-up already were, and the limit is the number it
  says. The wrong secrets of a service at the sign-in service and the burst
  of clicks on one advertisement moved with them.
- What is refused leaves nothing behind: a flood writes at most as many rows
  for an address as its limit allows in the window.
- A try that the API refuses stays counted. A refused request writes
  nothing, which took its count away too; it is counted again after.
