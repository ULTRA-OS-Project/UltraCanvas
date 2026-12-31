- **The pass a ChatCube relay takes for a paid plan** (`POST
  /v1/chatcube/plan-pass`). A ChatCube relay texts the code that confirms a
  phone number only for a ChatCube ID whose owner pays for a plan - every SMS
  is its operator's money - and it knows no accounts. The account says it: a
  token signed with the key of the identity tokens, good for ten minutes,
  naming the ChatCube ID the account vouches for, the last paid day, and the
  account under a name of its own for the relays (not its number, and not
  what any other service is told). The relay checks it against `/oauth/jwks`
  alone; the portal keeps nothing. An account that pays for nothing is
  answered `402 plan_required` with the page where it can.
