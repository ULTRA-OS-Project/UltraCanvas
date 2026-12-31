- **UltraIM: a phone number confirmed only with a paid plan, and an account
  back by a link texted to it** (plug-in interface 29, ChatCube Direct 0.21.0).
  `UltraIM_ShowPlanPass` hands a service the pass that says the account's
  owner pays for a plan - a provider only carries it; the profile says
  `paidPlan` and `paidUntil`. `UltraIM_StartRecovery` takes the account's
  confirmed phone number in place of the address
  (`UltraIMRecoveryChallenge::byPhone`, `waitSeconds`): the service hands the
  account over only so long after the texted link was confirmed, the provider
  keeps such a recovery across restarts (`UltraIM_GetPendingRecovery`), and
  every device signed in to the account is told (`ProfileChange`,
  `UltraIMAccountProfile::recoveryWaitingUntil`) and can stop it
  (`UltraIM_StopRecovery`). See ChatCube's changelog for why.
- **UltraCloud: `CloudService::GetPlanPass`** (`IPlanPassProvider`). A pass,
  signed by the storage's service, that says an account pays for a plan and
  vouches for one subject; the ULTRA OS Cloud gives one (the portal's `POST
  /v1/chatcube/plan-pass`). `NotInPlan` for an account that pays for nothing.
- **ChatCube Direct 0.22.0 solves a relay's puzzle before it gets an ID**
  (`DirectPuzzle.h`: `SolvePuzzle`, `PuzzleSolved`). A relay (1.19.0,
  UltraShield) that was asked for many IDs from one network answers `POST
  /v1/register` with `428 puzzle_required`; the provider finds the nonce whose
  `SHA-256(SHA-256(challenge) || nonce)` starts with the bits asked for, on
  its worker thread, and registers again with it - once, for at most 32 bits,
  and not past a shutdown. No change to the plug-in interface.
- **OAuth callback 1.0.1** (`Server/OAuthCallback`): its rate limiter counts
  by the address the proxy appended to `X-Forwarded-For` (the last), not by
  the first, which the caller writes and could change with every request.
