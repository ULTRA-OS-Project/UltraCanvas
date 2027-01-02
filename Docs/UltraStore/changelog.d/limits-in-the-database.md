- **Every limit of the portal counts the same whichever worker process
  answers.** Orders, reports, reviews, quotes, affiliate links, codes and
  texts, uploads, shared files, recovery keys, advertisement events: each
  was "so many in an hour for one address", counted in the memory of the
  worker process that happened to answer - so, in practice, as many times
  the limit as there were workers. They are counted in the database now, as
  the sign-in and the sign-up already were, and the limit is the number it
  says. The wrong secrets of a service at the sign-in service and the burst
  of clicks on one advertisement moved with them.
- **A showing of an advertisement is counted once**, whichever worker
  process is told of it: each had remembered for itself, and one showing
  could count once in each.
- **An IPv6 address is counted as its /64**, what one subscriber is given: a
  new address with every request had been a new asker every time.
- **A guess is counted by its network**, as the sign-in's tries are: the
  code texted to an affiliate's phone, and what is asked about a recovery
  key without a sign-in.
- What is refused leaves nothing behind: a flood writes at most as many rows
  for an address as its limit allows in the window.
- A try that the API refuses stays counted. A refused request writes
  nothing, which took its count away too; it is counted again after.
