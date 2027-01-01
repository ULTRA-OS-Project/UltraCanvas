- **Making an account, the confirmation link again and a new password have
  limits that hold, and a price for asking often (UltraShield).** The three
  pages take an address from anybody and mail it; each was limited to a few
  an hour for one address and one of the portal's worker processes - nine in
  practice, none from the next address, and nothing against mailing one
  person all day or filling the table with accounts. They are now counted in
  the database, the same for every worker:
  - five mails a day to one address, whichever page and whoever asks;
  - a network's first five requests of an hour are free, so a person who
    makes an account notices nothing;
  - after that each costs the browser a computing puzzle - the one ChatCube's
    relay asks before it makes an ID - a tenth of a second to start and double
    the work each time the network's requests double. The page's script asks
    for it, solves it and sends the form; a browser without scripts is told
    that it needs them, and only then;
  - sixty requests an hour for one network at most.
  It is a price, not proof of a person. Adds migration
  `accounts.0004_counted`, `POST /account/shield/`, and request limits for
  these pages in `deploy/nginx.conf`.
- **Signing in is counted in the database too, and guessing at one account
  from many places costs something.** The ten tries in a quarter of an hour
  were for one address and one worker process; they are for the network now,
  and the same for every worker. An account that has had five wrong passwords
  in an hour - from anywhere - costs every further try the puzzle, harder as
  the wrong ones go on. It is never locked: a stranger's guesses cannot keep
  the owner out, whose browser computes for a moment. A network that gets
  twenty passwords wrong in an hour, whichever accounts, pays the same, and
  at two hundred waits for the hour. The second step of a sign-in and the
  sign-in of the team's applications are counted the same way; the latter's
  limit had only held because the old counter was not undone with a refused
  request.
