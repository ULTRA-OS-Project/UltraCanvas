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
