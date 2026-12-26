# Ultra AI Pool — lend this computer's AI to universities and schools

**Version:** 0.1.0
**Last Modified:** 2026-12-25

## Overview

Universities and schools that cannot pay for AI ask questions; computers and
AI APIs that people lend answer them, free of charge. A pool is a server
(`Server/UltraAIPool`, see its [README](../../../Server/UltraAIPool/README.md)
for running one and for the students' side). This document is about the side
that gives: the pages in UltraAI and the library behind them.

Header: `UltraAIPool.h` (`UltraAI/pool`, target `UltraAI_Pool`).

## Contents

- [Sharing a computer with UltraAI](#sharing-a-computer-with-ultraai)
- [Capacity and map](#capacity-and-map)
- [What reaches this computer](#what-reaches-this-computer)
- [The library](#the-library)
- [Asking a pool](#asking-a-pool)
- [Limits](#limits)
- [Testing](#testing)

## Sharing a computer with UltraAI

*Settings > Ultra AI Pool > Share this computer* (or `UltraAIApp --settings
pool`):

1. **Join the pool.** Its address, your name and, if you like, an e-mail
   address, which only the pool's administrator sees. With an invitation you
   are in at once; without one the administrator approves you first. Click on
   the map where you are if you want the pool's map to show it; the pool keeps
   it to about 100 km.
2. **Tick what may answer.** The list holds the installed local chat models
   and the chat endpoints from *Accounts*. An endpoint on this computer or in
   its local network (Ollama, LM Studio) counts as *runs here*; any other is an
   *AI service*, and may be offered only once you confirm that its terms allow
   answering other people. An AI service gives at most the tokens a day you
   set.
3. **Start sharing.** By default only while nobody uses the computer (five
   minutes without a key or the mouse, and no program that keeps the screen on)
   and only while it is plugged in. An answer that has begun is finished when
   you come back.

Sharing goes on while UltraAI is open, also with the settings closed, and
again at its next start. *Leave the pool* makes the pool forget this computer.

| File in UltraAI's settings folder | |
|---|---|
| `pool.json` | the address, what is ticked, when to work |
| `pool-usage.json` | what each offer has given today |

The donor's token is in UltraVault (`ai.endpoint.ultra-ai-pool.donor_token`).

## Capacity and map

*Settings > Ultra AI Pool > Capacity and map* (`--settings pool-map`) shows
what the pool's own page shows: computers, AI services, tokens a second and
answers today; the offers (blue circles) and the universities and schools
(orange diamonds) on the world map; the tokens a second of the last 24 hours;
the models offered. Point at a mark or at the graph for its figures. Only
computers that answered a test question correctly are counted.

## What reaches this computer

- **Text.** A question is text for the model: no tools, no files, no command.
  It arrives with nothing about who asks.
- **No open port.** This computer connects to the pool and asks for work.
- **An API's key stays here.** The question comes to this computer, which asks
  the API; the pool never sees the key.
- **A failure stays here.** The pool hears that a model failed, not the
  message, which may hold a path with your name in it. The settings page shows
  it.

## The library

`PoolClient` has the short, blocking calls; `PoolShare` is the worker with its
own thread.

```cpp
#include <UltraAIPool.h>
using namespace UltraAI;

// Join once, and keep the token.
PoolDonor me, joined;
me.name = "Ada";
me.hasPosition = true;
me.latitude = 48.1;
me.longitude = 11.6;
std::string token;
PoolClient client("https://pool.example.org");
Error e = client.Join(me, "UAP-INVITE-...", joined, token);

// Share a local model while nobody is at the computer.
PoolOffer offer;
offer.id = "gemma";
offer.model = "gemma-4-e4b-q4";
offer.provider.providerId = "local";
offer.provider.defaultModel = "gemma-4-e4b-q4";

PoolShareOptions options;
options.address = "https://pool.example.org";
options.token = token;
options.computerId = "the-same-on-every-start";
options.offers = { offer };
options.mayWork = [](const PoolOffer&) {
    return SomebodyIsHere() ? std::string("in use") : std::string();
};
options.onStatus = [](const PoolShareStatus& s) { /* on the worker's thread */ };

PoolShare share(options);
share.Start();
```

| Call | What it does |
|---|---|
| `PoolAddress(typed, why)` | The address in its full form; refuses `http` to another computer. |
| `PoolClient::GetCapacity(out)` | What is connected, where, and the last day. Needs no account. |
| `PoolClient::Join(donor, invite, out, outToken)` | Joins; `out.status` is `approved` or `pending`. The token is told once. |
| `PoolClient::GetDonor` / `ChangeDonor` / `Leave` | The donor's own entry. |
| `PoolShare::Start` / `Stop` / `Wait` | The worker. `Stop` returns at once and a running answer breaks off; `Wait` until it has left. |
| `PoolShare::GetStatus()` | Resting, connecting, waiting, answering or in trouble, with the answers and tokens since `Start`. |
| `PoolShare::TokensToday(offerId)` | What an offer has given today. |

`mayWork` is asked every few seconds and before every question. It returns why
the offer rests, or an empty string. `PoolOffer::termsConfirmed` must be set
for `Kind::Api`, and `dailyTokens` limits an offer; `usageFile` keeps the count
over a restart.

The worker answers one question at a time. When the pool cannot be reached it
tries again after longer and longer waits; when the pool does not know the
token it gives up (`PoolShareStatus::final`).

For a computer without a screen, the test program `ultraai_pool_share` joins
and shares from the command line.

## Asking a pool

With an access key from a university or school, a pool is an ordinary chat
endpoint: provider `openai`, the pool's address without `/v1` as the base URL,
the access key as the API key, and the model `auto` or one of the list. An
endpoint that is the pool itself is never offered back to it.

## Limits

- Chat in text only: no pictures, no embeddings, no tools.
- A neural processor (NPU) is reported to the pool but does not answer
  questions: none of the local runtime's engines uses one yet. Answers come
  from the GPU, or from the CPU.
- The page shares while UltraAI runs; there is no background service.
- On a system that does not say when somebody is at the computer, sharing
  rests until *Only while I am not using the computer* is unticked.

## Testing

`ctest -R ultraai.pool` runs the client and the worker against a pretended
server. `Server/UltraAIPool/tests/test_share.py` runs the real worker against
the real server.
