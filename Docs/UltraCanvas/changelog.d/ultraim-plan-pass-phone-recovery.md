- **UltraIM: a phone number confirmed only with a paid plan, and an account
  back by a link texted to it** (plug-in interface 28, ChatCube Direct 0.20.0).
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
