# UltraAI Adapters

**Version:** 0.3.0
**Last Modified:** 2027-01-01

## Overview

Each UltraAI capability interface is served by one or more provider
adapters. This document covers configuration, option keys and known limits
for the adapters that ship with the module; the interfaces themselves are
described in [`README.md`](README.md).

Every adapter is created the same way — through the capability factory with
a provider id, or through its own `Create…` function when you want to inject
a transport (tests) or hold the concrete type:

```cpp
#include <UltraAI.h>
using namespace UltraAI;

ImageGenConfig cfg;
cfg.providerId = "comfyui";          // empty -> routing policy decides
auto images = CreateImageGen(cfg);
```

Adapters are independently opt-in at build time (`ULTRAAI_ADAPTER_<NAME>`)
and self-register the moment they are linked, so `ListImageGenProviders()`
and friends report what this build actually has.

| Adapter | Capabilities | Where the model runs |
|---|---|---|
| `mock` | all ten | in-process |
| `anthropic` | `ITextLLM` | cloud |
| `openai` | `ITextLLM`, `IEmbeddings` | cloud or OpenAI-compatible server |
| `minimax` | `IVideoGen`, `IImageGen`, `ITextToSpeech` | cloud |
| `elevenlabs` | `ITextToSpeech` | cloud, direct or through a hosted relay |
| `local` | `ITextLLM`, `IEmbeddings`, `ISpeechToText`, `IImageGen` | local — an engine the runtime downloads and supervises |
| `stable-diffusion-cpp` | `IImageGen` | local — stable-diffusion.cpp's server, which the user runs |
| `qwen` | `ITextLLM`, `IEmbeddings` | local server |
| `qwen-cloud` | `ITextLLM`, `IEmbeddings`, `IImageGen`, `ITextToSpeech`, `ISpeechToText` | cloud |
| `colibri` | `ITextLLM` | local — a colibri server, installed by the user or by UltraAI on request |
| `comfyui` | `IImageGen`, `IVideoGen` | local server |
| `llama-cpp` | `ITextLLM`, `IEmbeddings` | local, in-process |
| `moonshine` | `ITextToSpeech` | local, in-process |
| `marian` | `ITranslator` ([`OfflineTranslation.md`](OfflineTranslation.md)) | local, in-process |
| *text-LLM translator* | `ITranslator` through any of the `ITextLLM` providers above, under the same id | wherever that LLM runs |

---

## `minimax` — MiniMax / Hailuo video, image and speech

Header: `UltraAIMiniMax.h`. Cloud provider; a key is required
(`ai.minimax.api_key` is the canonical vault reference). Default base URL
`https://api.minimax.io`; mainland-China accounts use
`https://api.minimaxi.com`.

Video generation is asynchronous — the adapter submits the task, polls it,
then resolves the finished file:

```
POST /v1/video_generation        -> task_id
GET  /v1/query/video_generation  -> Preparing | Queueing | Processing | Success | Fail
GET  /v1/files/retrieve          -> download_url
```

```cpp
VideoGenConfig cfg;
cfg.providerId     = "minimax";
cfg.apiKeyVaultRef = "ai.minimax.api_key";
auto video = CreateVideoGen(cfg);

VideoGenRequest req;
req.prompt      = "a kettle boiling on a stove, slow push in";
req.durationSec = 6.0;
req.width       = 1920;
req.height      = 1080;          // -> resolution "1080P"

StreamHandle job = video->GenerateJob(req, [](const VideoJobEvent& ev) {
    if (ev.kind == VideoJobEventKind::Completed && ev.result) {
        const GeneratedVideo& out = ev.result->videos.front();
        // out.video.bytes holds the mp4 (or out.video.url with
        // "return_url_only")
    }
});
```

**Option keys** (provider options or per request; never sent to MiniMax):

| Key | Type | Default | Meaning |
|---|---|---|---|
| `job_timeout_ms` | int | 900000 | how long to poll before giving up |
| `poll_interval_ms` | int | 5000 | delay between status polls |
| `return_url_only` | bool | false | report the download URL instead of fetching the bytes |

Any other option is passed through as a top-level API field
(`prompt_optimizer`, and whatever MiniMax adds later).

**Limits.** `negativePrompt`, `steps`, `guidanceScale`, `seed`, `fps` and
`count` have no MiniMax equivalent and are ignored — one video per request.
`VideoToVideo`, `FrameInterpolation` and `Upscale` are rejected with
`ErrorCode::UnsupportedFormat`. MiniMax has no task-cancel endpoint, so
cancelling a job stops the polling while the job keeps running (and
billing) server-side. Download URLs are short-lived; fetch promptly when
using `return_url_only`.

Image generation (`image-01`) is synchronous and supports `TextToImage`
plus `Variation` (sent as MiniMax's `subject_reference`);
`ImageGenRequest::returnAsUrl` selects between a URL and decoded bytes.

**Errors.** MiniMax reports application failures in a `base_resp` envelope
*inside* HTTP 200, so the adapter checks every response body: `1002` →
`RateLimited`, `1004` / `2049` → `AuthenticationFailed`, `1008` →
`QuotaExceeded`, `1026` / `1027` → `ContentFiltered`, `2013` →
`InvalidRequest`. The numeric code is kept in `Error::providerCode`.

### Speech (`ITextToSpeech`)

`POST /v1/t2a_v2`, one-shot or SSE-streamed. The audio comes back hex
encoded in both modes.

```cpp
TextToSpeechConfig cfg;
cfg.providerId     = "minimax";
cfg.apiKeyVaultRef = "ai.minimax.api_key";
auto tts = CreateTextToSpeech(cfg);

// MiniMax has no default voice; ask which ones this account can use.
for (const VoiceInfo& voice : tts->ListVoices()) {
    std::cout << voice.id << "  " << voice.displayName << '\n';
}

SpeakRequest req;
req.text    = "Der Kessel kocht.";
req.voiceId = "male-qn-qingse";
req.style   = "happy";        // -> the API's `emotion`
req.format  = TtsAudioFormat::Mp3;

// Streaming lets playback start before synthesis finishes.
StreamHandle handle = tts->SpeakStream(req, [](const TtsStreamEvent& ev) {
    if (ev.kind == TtsStreamEventKind::AudioChunk) Play(ev.audioChunk);
});
```

| `SpeakRequest` | API field |
|---|---|
| `voiceId`, `speed`, `pitch`, `volume`, `style` | `voice_setting.voice_id` / `speed` / `pitch` / `vol` / `emotion` |
| `format`, `sampleRateHz` | `audio_setting.format` / `sample_rate` |
| `language` | `language_boost` (`"auto"` when empty) |

**Limits.** `voiceId` is required. Formats are Mp3, Wav, Flac and
PcmS16Le; Opus and Ogg are rejected. SSML is rejected — the API takes
plain text. `CloneVoice()` returns `ErrorCode::UnsupportedFormat`: MiniMax
clones through a file upload plus a separate endpoint, and the voice only
becomes listable after its first synthesis, so the console does it better.
`ListVoices()` ignores its `language` argument because MiniMax's voice
records carry no language tag.

**Text needs no adapter.** MiniMax's M-series speaks the OpenAI Chat
Completions format, so the existing `openai` adapter reaches it with a
`baseUrl` — there is deliberately no `minimax` `ITextLLM`:

```cpp
TextLLMConfig cfg;
cfg.providerId     = "openai";
cfg.baseUrl        = "https://api.minimax.io";   // -> /v1/chat/completions
cfg.apiKeyVaultRef = "ai.minimax.api_key";
cfg.defaultModel   = "MiniMax-M2";
auto llm = CreateTextLLM(cfg);
```

Compatibility is not identity — verify the specific fields you rely on.

**Not covered.** Music generation: MiniMax closed that API to new accounts
in August 2026.

---

## `elevenlabs` — ElevenLabs speech

Header: `UltraAIElevenLabs.h`. Cloud provider; a credential is required.
Default base URL `https://api.elevenlabs.io`.

The adapter serves two deployments with the same code:

| Deployment | `baseUrl` | Credential | `auth_scheme` |
|---|---|---|---|
| **Hosted** — ULTRA runs a relay that holds the ElevenLabs key, checks the user's plan and meters usage | the relay's URL | the user's session token | `"bearer"` |
| **Bring your own key** | empty (ElevenLabs) or a data-residency host | the user's key, vault reference `ai.elevenlabs.api_key` | `"xi-api-key"` (default) |

The relay forwards ElevenLabs' own wire format unchanged, so nothing in the
adapter differs between the two except where it connects and which header
carries the credential. The relay itself is not part of this repository.

```cpp
// Bring your own key.
TextToSpeechConfig cfg;
cfg.providerId     = "elevenlabs";
cfg.apiKeyVaultRef = "ai.elevenlabs.api_key";

// Hosted service instead:
//   cfg.baseUrl = "<relay URL>";
//   cfg.apiKey  = sessionToken;
//   cfg.providerOptions["auth_scheme"] = std::string("bearer");

auto tts = CreateTextToSpeech(cfg);

for (const VoiceInfo& voice : tts->ListVoices("de")) {
    std::cout << voice.id << "  " << voice.displayName << '\n';
}

SpeakRequest req;
req.text     = "Der Kessel kocht.";
req.voiceId  = "JBFqnCBsd6RMkjVDRZzb";
req.language = "de-DE";                   // -> language_code "de"
req.options["stability"] = 0.5;           // -> voice_settings.stability

StreamHandle handle = tts->SpeakStream(req, [](const TtsStreamEvent& ev) {
    if (ev.kind == TtsStreamEventKind::AudioChunk) Play(ev.audioChunk);
});
```

```
POST /v1/text-to-speech/{voice_id}?output_format=...                         one-shot, raw audio
POST /v1/text-to-speech/{voice_id}/stream/with-timestamps?output_format=...  streamed, NDJSON
GET  /v1/voices                                                              ListVoices
POST /v1/voices/add                                                          CloneVoice (multipart)
```

Streaming uses the `with-timestamps` variant on purpose: each line is a
JSON object carrying base64 audio, so an error body (`{"detail": ...}`)
cannot be mistaken for audio even though the HTTP status is only known when
the stream ends. It runs over the transport seam's `ByteStream`.

| `SpeakRequest` | API field |
|---|---|
| `voiceId` (or option `default_voice_id`) | path segment |
| `model` (or `defaultModel`, else `eleven_multilingual_v2`) | `model_id` |
| `language` | `language_code` (primary subtag) |
| `speed` (when not 1.0) | `voice_settings.speed` |
| `format`, `sampleRateHz` | `output_format` query: `mp3_44100_128`, `mp3_22050_32`, `pcm_<rate>` (8000–48000, default 24000) |

**Option keys** (provider options or per request; never sent as body
fields):

| Key | Type | Meaning |
|---|---|---|
| `auth_scheme` | string | `"xi-api-key"` (default) or `"bearer"` for a relay; provider options only |
| `default_voice_id` | string | voice used when `SpeakRequest::voiceId` is empty |
| `output_format` | string | ElevenLabs format verbatim (`ulaw_8000`, `mp3_44100_192`, ...), overriding the mapping above |
| `enable_logging` | bool | `false` requests zero-retention mode (enterprise accounts) |
| `stability`, `similarity_boost`, `style` | double | `voice_settings` fields |
| `use_speaker_boost` | bool | `voice_settings.use_speaker_boost` |

Any other option is passed through as a top-level body field (`seed`,
`previous_text`, `next_text`, `apply_text_normalization`, ...).

**Usage.** `SpeakResponse::usage.units` is the character cost from
ElevenLabs' `character-cost` response header, falling back to the
character count of the text. `durationSec` is filled for PCM output only.

**Errors.** ElevenLabs' `detail.status` refines the HTTP mapping and is kept
in `Error::providerCode`: `quota_exceeded` → `QuotaExceeded` (ElevenLabs
sends it with HTTP 401), `invalid_api_key` / `missing_permissions` →
`AuthenticationFailed`, `too_many_concurrent_requests` / `system_busy` →
`RateLimited`, `voice_not_found` → `InvalidRequest`. 422 validation errors
report their first message.

**Limits.** SSML is rejected (inline `<break time="1s" />` tags are plain
text to ElevenLabs and pass through). Wav, Flac, Opus and Ogg are rejected
unless `output_format` names an ElevenLabs format. `style`, `pitch` and
`volume` have no equivalent and are ignored. `CloneVoice()` takes inline
sample bytes only; URL samples are rejected rather than downloaded.
Speech-to-text and the WebSocket input-streaming endpoint are not
implemented yet.

---

## `local` — a model on this computer, nothing to install

Header: `UltraAILocal.h`. The local runtime (`UltraAILocalRuntime.h`,
[`LocalRuntime.md`](LocalRuntime.md)) downloads llama.cpp's server for this
machine and a model from its catalogue on demand, starts the engine on
loopback with a key, and this adapter speaks to it in the OpenAI adapter's
wire format. `defaultModel` is a catalogue id (`qwen3-4b-q4`), a
user-added model (`file:<path>`, `hf:<repo>:<file>`) or empty for the
runtime's recommendation; `providerOptions["allow_download"]` lets the
first call install under the *Ask* policy. First in the local-first
routing. Everything else — the gallery, the catalogue, the settings, the
errors — is in `LocalRuntime.md`.

Pictures (`IImageGen`) are made by stable-diffusion.cpp's server with the
model the runtime recommends, FLUX.2 klein 4B. What a request can ask for is
the next section's.

---

## `stable-diffusion-cpp` — pictures from a local stable-diffusion.cpp server

Header: `UltraAIStableDiffusionCpp.h` (CMake: `ULTRAAI_ADAPTER_SDCPP`, ON).
[stable-diffusion.cpp](https://github.com/leejet/stable-diffusion.cpp) (MIT)
makes pictures without Python; its `sd-server` speaks HTTP. The `local`
provider uses this adapter with an engine it starts itself; under its own id
the adapter speaks to a server the user runs, by default at
`http://127.0.0.1:1234`.

```cpp
#include <UltraAI.h>
#include <UltraAIStableDiffusionCpp.h>
using namespace UltraAI;

ImageGenConfig cfg;
cfg.providerId = "local";        // or "stable-diffusion-cpp" and a baseUrl
auto images = CreateImageGen(cfg);

ImageGenRequest req;
req.prompt = "a kettle on a stove, morning light";
req.width  = 768;
req.height = 512;

StreamHandle job = images->GenerateJob(req, [](const ImageJobEvent& ev) {
    switch (ev.kind) {
        case ImageJobEventKind::InProgress:   /* ev.progress 0..1, ev.step of ev.totalSteps */ break;
        case ImageJobEventKind::PreviewImage: /* ev.preview: a rough picture after each step */ break;
        case ImageJobEventKind::Completed:    /* ev.result->images */ break;
        default: break;
    }
});
```

| Mode | Needs | What it does |
|---|---|---|
| `TextToImage` | `prompt` | makes a picture; `controlImages` of type `Reference` guide it |
| `ImageToImage`, `Variation` | `sourceImage`, `prompt` | changes the picture as the prompt says ("make it winter"). Needs a model that edits, such as FLUX.2 klein |
| `Inpaint` | `sourceImage`, `maskImage`, `prompt` | makes the white part of the mask anew and keeps the black part; `strength` 0..1 |

Other modes and control types are refused with
`ErrorCode::UnsupportedFormat`, before anything is sent. Width and height are
rounded to a multiple of 16, up to 4 megapixels; `count` goes up to 8, with
one seed more for each picture. Pictures go in as PNG or JPEG bytes and come
out as PNG, or as JPEG when asked for. `Cancel()` ends the work in the engine
too, within a step.

**Option keys** (`providerOptions` or `request.options`):

| Key | Type | Default | Meaning |
|---|---|---|---|
| `preview` | bool | true | rough pictures while it is made; they cost no time |
| `sample_method` | string | the model's | the engine's sampler (`euler`, …) |
| `tiles_above` | int | 2097152 | a picture of more pixels is decoded in tiles: less memory, but the tiles can show as faint lines |
| `poll_interval_ms` | int | 500 | how often the job is asked about |

`timeoutMs` is for the whole picture, and the general default of a minute
becomes half an hour for each: without a graphics card a picture takes
minutes.

**Every picture is marked.** The adapter writes a note for programs into the
file (`UltraAIImageBytes.h`): XMP with the IPTC `DigitalSourceType`
`trainedAlgorithmicMedia` - `compositeWithTrainedAlgorithmicMedia` for a
picture that was changed - and the program and model that made it. It holds
neither the prompt nor a path. UltraAI's own window keeps it when it saves as
PNG, JPEG, WebP, AVIF or TIFF; GIF and BMP files have none. The engine has no
filter for what is shown, and `GeneratedImage::flaggedUnsafe` is never set.

---

## `moonshine` — speech on this computer

Header: `UltraAIMoonshine.h`. Built only with
`-DULTRAAI_ADAPTER_MOONSHINE=ON`, which fetches the prebuilt library of
[Moonshine Voice](https://github.com/moonshine-ai/moonshine) (release
v0.1.6, pinned by SHA-256; MIT, with ONNX Runtime inside) or takes an
extracted one from `ULTRAAI_MOONSHINE_LIBRARY_DIR`. It runs Kokoro and
Piper voices in-process with Moonshine's own grapheme-to-phoneme code, so
nothing GPL (espeak-ng, the Piper engine) is linked or run.

```cpp
#include <UltraAIMoonshine.h>
using namespace UltraAI;

TextToSpeechConfig cfg;
cfg.providerId = "moonshine";
cfg.providerOptions["assetRoot"] = "/path/to/voices";   // where the voice files are
cfg.providerOptions["language"]  = "de-de";
auto tts = CreateTextToSpeech(cfg);

SpeakRequest say;
say.text   = "Wo ist der nächste Bahnhof?";
say.format = TtsAudioFormat::Wav;      // or PcmS16Le, PcmF32Le
SpeakResponse spoken = tts->Speak(say); // spoken.audio.bytes: mono, 24 kHz
```

| `providerOptions` key | Meaning |
|---|---|
| `assetRoot` | The folder the voice files are in, laid out as Moonshine's download host has them (`de/dict.tsv`, `de/piper-voices/<voice>.*`, `kokoro/...`). Required to speak |
| `language` | Moonshine's language tag (`de-de`, `en-us`, `fr-fr`, ...), default `en-us`. `SpeakRequest::language` wins |
| `voice` | The default voice (`piper_de_DE-thorsten-medium`, `kokoro_af_heart`). `SpeakRequest::voiceId` wins; empty is the language's reviewed default |
| `allowUnreviewedVoices` | `true` to speak a Piper voice outside the reviewed list (below) |

**Installing a voice.** `MoonshineVoiceFiles` (language, voice, asset
root) lists the files a voice needs, as the library names them, each marked
present or not. `InstallMoonshineVoice` (the same, and a transport)
fetches the missing ones over https through an `ITransport`,
each to a `.part` file renamed when whole; `baseUrl` names a mirror with
the same layout. Moonshine publishes no checksums for these files, so none
is verified. The German voice is six files, 47 MB (30 MB of it the
pronunciation dictionary). `Speak` on a voice that is not installed answers
`ModelNotFound` with the number of missing files.

**Which voices.** Every Kokoro voice is accepted (Apache-2.0 weights;
English, Spanish, French, Hindi, Italian, Japanese, Portuguese, Mandarin -
no German). A Piper voice is accepted only when its training data and the
model it was fine-tuned from were checked for commercial use
(`ReviewedMoonshineVoices`); today that is one,
`piper_de_DE-thorsten-medium` (the CC0 Thorsten-Voice dataset on Piper's
CC0 "rdh" base), which is also German's default. Any other Piper voice, and
a language whose own default is one, is refused with `InvalidRequest`
unless `allowUnreviewedVoices` is set: some are non-commercial
(`de_DE-pavoque` is CC BY-NC-SA), and for others (`thorsten-high` and
`-low`, fine-tuned from the lessac and Ryan English voices; the M-AILABS
voices) the terms were not read. `ListVoices` returns what may be spoken,
with `"installed"` in `styles` for a voice whose files are there.

**Limits.**

- **German is hard to understand.** Ten everyday German sentences spoken
  with the Thorsten voice and transcribed back with Whisper Small came
  back with 27 to 34 % of the words wrong over four runs (28 to 36 of
  105); the same voice through Piper's own engine, which uses espeak-ng,
  had 7 to 11 % wrong, part of it Whisper's own spelling. Moonshine's
  phonemiser drops sounds ("Bitte rufen Sie" comes back as "Bitte ufen
  Sie"). Its own documentation gives German twice the reference's error
  rate. Measured with Moonshine 0.1.6 and Piper 1.8.0 on 2026-12-05.
  English through Kokoro was not measured.

  `scripts/tts_roundtrip.py` is that measurement: it speaks its built-in
  sentences (German, English, or a file) through any engine that reads
  text and writes a WAV, transcribes them with whisper.cpp's `whisper-cli`
  and counts the wrong words; `--max-wer` makes it fail above a rate. For
  this adapter the engine is `ultraai_moonshine_say`, built beside the
  test (`--assets <folder> --language de-de --out {out}`). Run it again
  when the library or a voice changes, and before a voice is added to the
  reviewed list. A voice's timing varies, so compare ranges, not single
  runs.

  **Decided for German (2026-12-05): Piper, not this adapter.** Spoken
  German for the translator goes through Piper's own engine, run as a
  separate program and never linked, as
  `Docs/Research/UltraAILocalRuntimeDesignProposal.md` planned (its
  GPL-3.0 licence labelled in the catalogue, its source offered); that
  engine is not built yet. This adapter stays for the languages Kokoro
  covers and as the path with no GPL program at all.
- WAV (16-bit mono) and raw PCM only; a request for MP3, the default
  `SpeakRequest::format`, answers `UnsupportedFormat`. No SSML, no pitch,
  no voice cloning (Moonshine has ZipVoice cloning; the adapter does not
  expose it).
- `SpeakStream` synthesizes the whole text, then delivers one chunk and
  `Done`: a sentence takes a fraction of a second (4 CPU threads: about
  18 times faster than real time).
- A Piper voice's timing varies from run to run, so the same text does not
  give byte-identical audio.
- Only the Linux x86_64 library has been built and run
  (`.github/workflows/ultraai-moonshine.yml`). Linux arm64, macOS arm64
  (a static library) and Windows x86_64 (MSVC static libraries) are wired
  from their archives' contents and untested; Moonshine publishes nothing
  for macOS x86_64 or Windows arm64.
- The local runtime does not know this adapter yet: its catalogue, the
  *Local models* page and the routing offer no Moonshine voice, and the
  applications are not built with it.

---

## `qwen` — Qwen on a local OpenAI-compatible server

Header: `UltraAIQwen.h`. Runs against Ollama, vLLM, llama.cpp's server or
LM Studio — anything exposing `/v1/chat/completions`. The wire protocol is
the OpenAI adapter's; what this adapter adds is finding the server, listing
what it serves, and picking a Qwen model so nothing has to be configured:

```cpp
TextLLMConfig cfg;
cfg.providerId = "qwen";         // baseUrl and defaultModel optional
auto llm = CreateTextLLM(cfg);

ChatRequest req;
Message m; m.role = Role::User; m.text = "summarise this changelog";
req.messages.push_back(std::move(m));
ChatResponse resp = llm->Chat(req);
```

**Discovery.** With an empty `baseUrl` the adapter probes, in order:

| Endpoint | Server |
|---|---|
| `http://localhost:11434` | Ollama |
| `http://localhost:8000` | vLLM |
| `http://localhost:8080` | llama.cpp server |
| `http://localhost:1234` | LM Studio |

The first that answers `GET /v1/models` wins, and the result is cached for
the lifetime of the adapter instance. `QwenDefaultEndpoints()` returns the
list so an application can tell the user what was tried. Construction never
performs network I/O — discovery happens on first use, and when nothing
answers, calls fail with `ErrorCode::NetworkError` naming the endpoints.

**Model selection.** An empty `defaultModel` picks the first served model
whose id contains `qwen` (preferring a non-embedding model for `ITextLLM`
and an embedding one for `IEmbeddings`), falling back to the server's first
model. `ChatRequest::model` always wins.

**Credentials.** Optional: local servers run keyless. Set `apiKey` for LM
Studio or a locked-down vLLM and it is sent as a bearer token.

**Routing.** The adapter reports `runsLocally = true` and sits in
`KnownLocalProviders("textllm")` after `local`, `llama-cpp` and `colibri`,
so an empty `providerId` prefers the local runtime, in-process llama.cpp
and a set-up colibri, then a local Qwen server, then cloud providers.

An explicitly configured `baseUrl` that refuses `/v1/models` is still used:
requests that name a model work, and the model list is simply empty.

**Drafting (`draft_num_predict`) on Ollama.** Some models, Qwen4 among them,
have extra layers that guess the next few tokens ahead. They take memory of
their own, and a model that only just fits the graphics card can lose layers to
the processor with them and answer far more slowly. Every request for a Qwen4
model on an Ollama server therefore goes out with `draft_num_predict` 0, which
is `/set parameter draft_num_predict 0` in `ollama run`. Where the card has room
to spare, drafting can be faster; set the number yourself, for any model:

```cpp
cfg.providerOptions["draft_num_predict"] = int64_t{4};   // 0 turns it off
```

In UltraAI it is a field of the endpoint (*Accounts > New endpoint*, *Tokens
drafted ahead*, 0 to 64): left empty, the rule above holds.

`ChatRequest::options` takes it for one request. Ollama drops the parameter
without a word on `/v1/chat/completions`, so these requests go to its own
`/api/chat`, with everything else in `options` passed on as a model parameter
(`num_ctx`, `top_k`, ...); all others keep the `/v1` way. A model is known as
Qwen4 by its name. The `openai` provider with an Ollama `baseUrl` does the same.
Pictures go to `/api/chat` as bytes, not as an address. vLLM and llama.cpp's
server decide about drafting when they start, and the `local` runtime's engine
does not draft unless a catalogue entry's `engineArgs` ask for it.

For the Qwen models Alibaba Cloud hosts, use `qwen-cloud`, below. For Qwen
models UltraAI downloads and runs itself, use `local`: its catalogue has them
from 1.7B to 35B, Qwen4 among them, with Qwen3-VL for pictures.

---

## `qwen-cloud` — hosted Qwen (Alibaba Cloud Model Studio)

Header: `UltraAIQwenCloud.h`. The Qwen models Alibaba Cloud serves through
its DashScope API: chat, embeddings, images and speech. Cloud provider; a key
is required, and the canonical vault reference `ai.qwen-cloud.api_key` is used
when the config names neither a key nor a reference. The text-LLM translator
is available under the same id.

```cpp
TextLLMConfig cfg;
cfg.providerId = "qwen-cloud";   // key: ai.qwen-cloud.api_key
auto llm = CreateTextLLM(cfg);

ChatRequest req;
Message m; m.role = Role::User; m.text = "summarise this changelog";
req.messages.push_back(std::move(m));
ChatResponse resp = llm->Chat(req);
```

**Region.** A key belongs to the region it was made in and is refused in
another. `baseUrl` chooses the region:

| `baseUrl` | Region |
|---|---|
| empty, or `https://dashscope-intl.aliyuncs.com` | Singapore (international) |
| `https://dashscope-us.aliyuncs.com` | United States |
| `https://dashscope.aliyuncs.com` | mainland China |
| `https://cn-hongkong.dashscope.aliyuncs.com` | Hong Kong |
| `https://<workspace>.<region>.maas.aliyuncs.com` | a workspace's own address |

An address copied from the service's documentation works as it stands: a
trailing `/compatible-mode/v1` or `/api/v1` is taken off.

**Models.** Any model id of the service can be named; these are the defaults:

| Capability | Default model | Others `GetCapabilities()` lists |
|---|---|---|
| `ITextLLM` | `qwen3.8-flash` | `qwen3.8-max`, `qwen4-max`, `qwen3.7-plus`, `qwen3.7-flash` |
| `IEmbeddings` | `text-embedding-v4` | |
| `IImageGen` | `qwen-image-3.0` | `qwen-image-3.0-pro`, `qwen-image-2.0`, `qwen-image-2.0-pro` |
| `ITextToSpeech` | `qwen-audio-3.1-tts-flash` | `qwen-audio-3.1-tts-plus`, `qwen-audio-3.0-tts-flash`, `qwen-audio-3.0-tts-plus`, `qwen3-tts-flash` |
| `ISpeechToText` | `qwen-audio-3.1-asr-flash` | `qwen-audio-3.0-asr-flash` |

**Option keys** (provider options or per request) go into the request as they
are, so whatever the service adds later is reachable too:

| Capability | Keys |
|---|---|
| `ITextLLM` | `enable_thinking` (bool), `thinking_budget` (int), `enable_search` (bool) |
| `IImageGen` | `prompt_extend` (bool: the service rewrites a short prompt), `watermark` (bool) |
| `ITextToSpeech` | any field of the request's `input` object |
| `ISpeechToText` | `speaker_diarization_enabled` (bool), `keep_dialect` (bool), `vocabulary` (a JSON object of words and weights) |

**Chat and embeddings** go over the service's OpenAI-compatible surface, so
streaming, tools, structured output and pictures in a message work as with
`openai`. The service takes ten texts per embedding request; `Embed()` splits
a longer batch.

**Images** (`TextToImage`, `ImageToImage`, `Variation`). The last two edit
`sourceImage` as the prompt says; `ControlImage` entries of type `Reference`
go along as further pictures. A mask, the other modes and the other control
types return `ErrorCode::UnsupportedFormat`. `steps`, `guidanceScale`,
`strength` and `outputFormat` have no equivalent and are ignored. The service
answers with addresses that expire after a day, so the adapter downloads the
pictures unless `returnAsUrl` is set. The request is answered when the
pictures are finished: an untouched `timeoutMs` counts as five minutes here.

```cpp
ImageGenConfig cfg;
cfg.providerId = "qwen-cloud";
auto gen = CreateImageGen(cfg);

ImageGenRequest req;
req.prompt = "a lighthouse at dusk, watercolour";
req.width  = 1792;
req.height = 1024;
ImageGenResponse resp = gen->Generate(req);   // resp.images[0].image.bytes
```

**Speech synthesis.** The `qwen-audio` (and `cosyvoice`) models answer in MP3,
WAV, Opus and 16-bit PCM, one-shot or streamed. `speed` and `pitch` are held
within the service's half to double, `style` is an instruction such as "speak
calmly" and `language` is a hint. `qwen3-tts` models answer in WAV and stream
24 kHz PCM; `speed`, `pitch`, `volume` and `style` do not reach them. A format
the model cannot answer in, and SSML, return `ErrorCode::UnsupportedFormat`.
The service has no call that lists its voices: `ListVoices()` returns the
known ones of the configured model, its default first, and any other voice id
can be passed as `voiceId`. `CloneVoice()` is not supported.

**Speech recognition** takes a recording: MP3, WAV, FLAC, Opus, Ogg, M4A, WebM,
AAC or AMR, as bytes or by address. The answer is the text alone, without
segments or word timings. Raw PCM and `translateToEnglish` return
`ErrorCode::UnsupportedFormat`; `StartLiveTranscribe()` reports an error, as
live recognition is a separate WebSocket API.

**Errors.** The service's own code is in `Error::providerCode`
(`DataInspectionFailed`, `Arrearage`, `Throttling.RateQuota`), and
`Error::code` is chosen by it: a refused text or picture is `ContentFiltered`,
an unpaid account `QuotaExceeded`. That holds for errors the service sends
inside an HTTP 200 as well.

**Routing.** The provider is a cloud one: an empty `providerId` reaches it
only where cloud fallback is allowed.

---

## `colibri` — very large models through a local colibri server

Header: `UltraAIColibri.h`. [colibri](https://github.com/JustVugg/colibri)
is a program of its own that runs mixture-of-experts models far larger than
the computer's memory — GLM, Kimi, DeepSeek, Qwen 3.6, MiMo and others — by
streaming their experts from the disk, and serves them over an
OpenAI-compatible API. The user installs it with its own setup
(`start-here.sh`, `START-HERE.bat` or `coli setup`), which picks a model for
the machine and writes `setup.json` — or an application installs it with
the calls under *Installing it* below. The wire protocol is the OpenAI
adapter's; this adapter adds what colibri needs:

```cpp
TextLLMConfig cfg;
cfg.providerId = "colibri";      // no URL, no model, no key
auto llm = CreateTextLLM(cfg);

ChatRequest req;
Message m; m.role = Role::User; m.text = "summarise this changelog";
req.messages.push_back(std::move(m));
ChatResponse resp = llm->Chat(req);
```

**Finding it.** With an empty `baseUrl` the address comes from colibri's
own `setup.json`, in its setup home (`COLI_SETUP_HOME`, else
`%LOCALAPPDATA%\colibri` on Windows, `~/Library/Application Support/colibri`
on macOS, `$XDG_DATA_HOME/colibri` or `~/.local/share/colibri` elsewhere —
`ColibriSetupHome()`); with no setup, `http://127.0.0.1:8000`. A server
found this way must answer `Server: colibri …`: vLLM's default port is
8000 too, and another server there is reported (`providerCode`
`not-colibri`), never talked to. A configured `baseUrl` (a trailing `/v1`
is taken off) is used whatever answers, since a reverse proxy may drop the
header.

**The model.** colibri serves one model and answers a request that names
another with 404. An empty `defaultModel` — leave it empty — takes the one
`GET /v1/models` reports, so a model switched with `coli setup` is
followed. `GetCapabilities()` reports that model with its context length,
`runsLocally = true`, vision when it takes images, and no tools for the
Inkling and OLMoE families, which refuse them.

**Its state.** colibri binds its port before it reads the model and
answers nothing until the model is in, so a probe (`GET /health`, two
seconds) that is accepted and never answered means *loading*; a 503 means
its engine is starting again. A request waits through both, up to
`providerOptions["start_timeout_ms"]` (15 minutes by default — the largest
models take minutes to load), then fails with `ErrorCode::Timeout` and
`providerCode` `loading`. Nothing listening is `ErrorCode::NetworkError`
with `providerCode` `not-running` (the message says to run `coli start`)
or `not-installed` (no setup, or one that has not finished; the message
says where colibri comes from). After a call fails that way, the next one
looks for the server again; construction does no I/O at all.

| Config field | Meaning |
|---|---|
| `baseUrl` | the server root; empty: colibri's setup, else `http://127.0.0.1:8000` |
| `defaultModel` | empty (recommended): the model the server serves |
| `apiKey` / `apiKeyVaultRef` | only when colibri was started with `COLI_API_KEY` (sent as a bearer token); without it such a server fails with `AuthenticationFailed`, `providerCode` `needs-key` |
| `timeoutMs` | the default 60 s is raised to 30 minutes: an answer read from the disk can take minutes |
| `providerOptions["setup_home"]` | the folder of colibri's `setup.json`, when it is not `ColibriSetupHome()` |
| `providerOptions["autostart"]` | `true`: when nothing answers and the setup is finished, run `coli start` and wait for the model (off by default) |
| `providerOptions["start_timeout_ms"]` | how long a request waits for the model to load (default 900000) |

**Starting and stopping.** `StartColibriServer(setup)` and
`StopColibriServer(setup)` run colibri's own launcher (`coli start --json
--no-browser`, `coli stop --port N`) with the setup's Python 3
(`py -3`, `python` or `python3` on Windows, as colibri's `coli.cmd` looks
for one), `COLI_SETUP_HOME` and no colours; `ProbeColibriServer(baseUrl)`
says what answers, and `ProbeColibriServerFor(config)` asks the server a
config would use - what an application shows while a request waits
("loading its model"). `ReadColibriSetup` reads the setup (model, backend,
address, colibri's own chat page at the API port + 790); that page is a
server of its own, which `coli serve` does not start:
`ColibriChatPageAnswers(setup)` says whether it answers, and
`ColibriChatPageCommand(setup)` gives the `coli ui` command that adds it.
The launcher needs
the UltraCanvas core in the build (`RunProcessCaptured`;
`ColibriCanRunLauncher()`); a standalone UltraAI build reports that it
cannot run it. The launcher runs with the Python an install put in the
setup home (`ColibriManagedPythonPath()`) when it is there, before the
system's.

**Installing it.** Three blocking calls (for a worker thread), each with
progress (`ColibriInstallOptions::onProgress`, a `ColibriInstallStage` with
bytes, speed and time left) and a `cancel` flag it stops on:

```cpp
ColibriInstallOptions opt;
opt.cancel     = std::make_shared<std::atomic<bool>>(false);
opt.onProgress = [](const ColibriInstallProgress& p) { /* post to the UI thread */ };

ColibriRuntime rt = InstallColibriRuntime(opt);          // Python + colibri's release
ColibriModelList list = ListColibriModels(rt, opt);      // what fits this computer
ColibriSetupRun run = RunColibriSetup(rt, "bonsai-4b", opt);   // the engine and the model
if (run.ok) StartColibriServer(run.setup);
```

- `InstallColibriRuntime` finds a Python 3.10 or newer: the one an earlier
  install put in `<setupHome>/python`, else the system's (as the launcher
  looks for one). Where there is none it downloads a portable CPython
  (python-build-standalone, `ColibriPortablePythonVersion()`; the file's
  URL and SHA-256 are built in per system) and unpacks it there. It then
  takes colibri's prebuilt release for the system — the latest, or
  `releaseTag` — from `github.com/JustVugg/colibri/releases`, checks it
  against the release's `SHA256SUMS.txt` and unpacks it into
  `<setupHome>/runtime/colibri-<tag>`, where colibri's own setup puts one.
  Nothing already there is fetched again, and a setup that already names a
  launcher is used as it is. A file whose SHA-256 does not match is
  removed, never unpacked.
- `ListColibriModels` runs `coli setup --list --json` (a few seconds: it
  measures the memory, the processor and the disk) and gives colibri's
  catalogue with what fits, its pick, its download and memory figures (in
  GB of 10^9 bytes, as colibri gives them) and its speed estimate.
- `RunColibriSetup` runs colibri's own setup for one model (`coli setup
  --json --no-start --no-browser --model <id>`, `--dir` with
  `modelsFolder`): it chooses the engine build, downloads the model from
  Hugging Face and writes `setup.json`. Its progress is read from
  colibri's `install-state.json`. A cancel stops colibri's setup through a
  small Python watcher that holds a lease file (also when the application
  itself goes away), and a download that was stopped goes on where it
  stopped the next time. A second setup in the same folder while one runs
  is refused.

Supported where colibri publishes a prebuilt release: Linux on x86-64 and
ARM64, macOS on Apple silicon, Windows on x86-64
(`ColibriInstallPlatformHere().supported`); elsewhere colibri is built
from its source. The calls need the UltraCanvas core, UltraNet (the
downloads; `ColibriInstallOptions::fetch` replaces it), UltraCrypt
(SHA-256) and VirtualFS (unpacking, symlinks and permissions kept) in the
build — `ColibriCanInstall()`; without them each fails and says so.

**Routing.** `colibri` sits in `KnownLocalProviders` for `textllm` and
`translator` after `local` and `llama-cpp`, before `qwen`. The default
route (no `providerId`) takes it only where colibri is set up
(`ColibriTakesDefaultRoute`), so on a computer without colibri it goes on
to `qwen` as before; a provider named `"colibri"` is always created.

**Limits.** colibri serves one model and one generation at a time (others
queue; a full queue answers 429, `RateLimited`). Embeddings are not served.

---

## `comfyui` — local image generation

Header: `UltraAIComfyUI.h`. ComfyUI is a separate program the user
installs and runs (GPL-3.0); this adapter is an HTTP + WebSocket client of
it and links none of its code. Default base URL `http://127.0.0.1:8188` —
ComfyUI ships without authentication, so the default is loopback on
purpose.

```cpp
ImageGenConfig cfg;
cfg.providerId   = "comfyui";
cfg.defaultModel = "sd_xl_base_1.0.safetensors";   // a checkpoint file name
auto images = CreateImageGen(cfg);

ImageGenRequest req;
req.prompt         = "a kettle on a stove, morning light";
req.negativePrompt = "blurry, watermark";
req.width  = 1024;
req.height = 1024;
req.steps  = 30;

StreamHandle job = images->GenerateJob(req, [](const ImageJobEvent& ev) {
    switch (ev.kind) {
        case ImageJobEventKind::InProgress:   /* ev.progress is 0..1 */ break;
        case ImageJobEventKind::PreviewImage: /* ev.preview holds a frame */ break;
        case ImageJobEventKind::Completed:    /* ev.result->images */ break;
        default: break;
    }
});
```

**How a request becomes a graph.** `/prompt` takes a whole API-format
workflow, so the adapter carries one template per mode and writes the
request into named node inputs. Nodes are found by their `_meta.title`,
falling back to a search by `class_type`:

| Request field | Node title | Node input |
|---|---|---|
| `prompt` | `UltraAI Positive` | `text` |
| `negativePrompt` | `UltraAI Negative` | `text` |
| `model` / `defaultModel` | `UltraAI Checkpoint` | `ckpt_name` |
| `width`, `height`, `count` | `UltraAI Latent` | `width`, `height`, `batch_size` |
| `steps`, `guidanceScale`, `seed`, `scheduler`, `strength` | `UltraAI Sampler` | `steps`, `cfg`, `seed`, `scheduler`, `denoise` |
| `sourceImage` | `UltraAI Source` | `image` (uploaded first) |
| `maskImage` | `UltraAI Mask` | `image` (uploaded first) |
| `upscaleFactor` | `UltraAI Upscale` | `scale_by` |

Give your own exported workflow those titles and it binds the same way.

An unset `seed` becomes a fresh random one: ComfyUI caches results per
(graph, seed), so a constant seed would return the previous image.

**Built-in templates** cover `TextToImage`, `ImageToImage`, `Inpaint` and
`Upscale`, using core nodes only — a stock ComfyUI install runs them, and
no GPL-3.0 custom nodes are redistributed. `Outpaint`,
`BackgroundRemoval`, `Variation` and ControlNet guidance need nodes a
stock install does not have, so they are rejected with
`ErrorCode::UnsupportedFormat` unless you supply a workflow.

**Option keys:**

| Key | Type | Default | Meaning |
|---|---|---|---|
| `workflow` | string | — | API-format workflow JSON to use instead of the built-in template |
| `node_overrides` | string | — | JSON `{"<node id>": {"<input>": value}}` applied after binding |
| `sampler_name` | string | `euler` | `KSampler.sampler_name` |
| `job_timeout_ms` | int | 600000 | generation deadline |
| `poll_interval_ms` | int | 1000 | `/history` poll delay |
| `use_websocket` | bool | true for `GenerateJob`, false for `Generate` | follow the job over `/ws` |

```cpp
// Your own workflow, with UltraAI filling in the parameters.
req.options["workflow"] = LoadFileAsString("flux-txt2img.api.json");
req.options["node_overrides"] = R"({"14": {"lora_strength": 0.7}})";
```

**Progress.** `GenerateJob` opens `/ws?clientId=…` *before* submitting, so
nothing is missed, and maps ComfyUI's frames onto the job events: `progress`
→ `InProgress` with a 0..1 fraction, binary frames → `PreviewImage`,
`executing` with a null node → completion, `execution_error` →
`ErrorCode::ProviderError`. If the socket is unavailable the adapter falls
back to polling `/history`, which is also what blocking `Generate` uses.
Cancelling a job posts `/interrupt`.

**Errors.** A rejected graph comes back as HTTP 400 with `node_errors`
naming the offending node; a `value_not_in_list` entry (a checkpoint or
sampler the server does not have) maps to `ErrorCode::ModelNotFound` with
the node id, class and detail in the message — the difference between
"install this model" and "fix your code".

**Capabilities.** `GetCapabilities()` reads
`GET /object_info/CheckpointLoaderSimple` once and reports the installed
checkpoints as models with `runsLocally = true`; with no server it returns
an empty model list rather than an error.

**Limits.** Source images must carry bytes — ComfyUI has no core
"load from URL" node, so a `MediaBlob` holding only a `url` is rejected.
Uploads land in ComfyUI's shared input directory, so the adapter prefixes
the file name (`ultraai-<n>-<yours>`) and does not pass `overwrite`: an
uploaded source can never replace a file the user put there.
`count` batches only in the modes that start from an empty latent.
`SaveImage` writes PNG, so `outputFormat` is advisory. Video generation
through ComfyUI is not implemented yet.

### Video (`IVideoGen`)

The same machinery with a different graph. The one built-in template is
image-to-video on **Stable Video Diffusion**, whose nodes
(`ImageOnlyCheckpointLoader`, `SVD_img2vid_Conditioning`,
`VideoLinearCFGGuidance`, `SaveAnimatedWEBP`) are part of core ComfyUI.

```cpp
VideoGenConfig cfg;
cfg.providerId   = "comfyui";
cfg.defaultModel = "svd_xt.safetensors";
auto video = CreateVideoGen(cfg);

VideoGenRequest req;
req.mode        = VideoGenMode::ImageToVideo;
req.sourceImage = firstFrame;      // must carry bytes
req.durationSec = 2.0;
req.fps         = 12;              // -> 24 frames
```

| Request field | Node title | Node input |
|---|---|---|
| `model` / `defaultModel` | `UltraAI Checkpoint` | `ckpt_name` |
| `sourceImage` | `UltraAI Source` | `image` (uploaded first) |
| `width`, `height` | `UltraAI Video` | `width`, `height` |
| `durationSec` × `fps` | `UltraAI Video` | `video_frames` |
| `fps` | `UltraAI Video` and the save node | `fps` |
| `seed`, `steps`, `guidanceScale` | `UltraAI Sampler` | `seed`, `steps`, `cfg` |

SVD is image-conditioned and has **no text encoder**, so `prompt` has
nothing to bind to in the built-in template; it is applied when a
caller-supplied workflow has an `UltraAI Positive` node. Text-to-video,
restyling, interpolation and upscaling each need model-specific loaders and
are rejected with `ErrorCode::UnsupportedFormat` unless a `workflow` option
supplies one.

**Why there is no built-in text-to-video template.** Every text-to-video
model brings its own loaders and its own field names — the frame count is
`video_frames` on SVD's conditioning node and `length` on the Hunyuan and
Wan latent nodes; the model is `ckpt_name` on a checkpoint loader and
`unet_name` on a `UNETLoader`; a `SamplerCustomAdvanced` graph has no
`steps` or `cfg` at all. A template pinned to one of those would break on
the next model generation and fail outright on an install without those
exact files. Bring your own workflow instead — the adapter binds into it:

- Nodes are found **by `_meta.title` first**, so the classes may be
  anything. Title them `UltraAI Positive`, `UltraAI Negative`,
  `UltraAI Checkpoint`, `UltraAI Video`, `UltraAI Sampler`,
  `UltraAI Source`, `UltraAI Output`.
- Each request field is written to **the first input the node already
  declares** — model to `ckpt_name` / `unet_name` / `model_name`, frame
  count to `video_frames` / `length` / `num_frames`, seed to `seed` /
  `noise_seed`. A field the node does not declare is dropped, never added:
  an unknown input would make ComfyUI reject the whole graph.
- Anything the interface cannot express goes through `node_overrides`.

The template writes an animated WebP, which `VideoFormat` has no name for:
`GetCapabilities()` reports `VideoFormat::Auto` and the produced blob
carries the real mime type. A workflow ending in `SaveWEBM` produces webm
instead. `IVideoGen` has no `returnAsUrl` field, so the adapter takes
`return_url_only` (bool) as an option — worth setting when the server is
remote and the video is large.

---

## Text-LLM translator — `ITranslator` through any chat model

Header: `UltraAITextLLMTranslator.h`. Not a provider of its own: it serves
`ITranslator` with whatever `ITextLLM` it is given, and the registry knows
one translator provider for every text-LLM provider except `mock`, under
the same id. Always built — it has no dependency beyond the interfaces.

```cpp
TranslatorConfig cfg;
cfg.providerId = "qwen";             // or "anthropic", "openai", "llama-cpp"
                                     // empty -> routing: local LLMs first
auto tr = CreateTranslator(cfg);

TranslateRequest req;
req.texts = { "Guten Morgen", "<b>Speichern</b> Sie die Datei." };
req.targetLanguage = "en";           // required, BCP-47
req.formality = TranslationFormality::Formal;
TranslateResponse resp = tr->Translate(req);
for (const auto& r : resp.results)
    std::cout << r.detectedSourceLanguage << ": " << r.text << '\n';
```

**How it works.** Each batch goes to the model as one chat: a system
message with the task and the rules (register, domain, glossary, keep
markup and placeholders, report the source language) and a user message
holding the texts as a JSON object of numbered segments. The reply is asked
for as JSON (`ResponseFormat::JsonObject`, which every shipped text-LLM
adapter enforces) in the same numbering, so a batch comes back in order
whatever the model does with it; a reply wrapped in a code fence or a
sentence is still read, and a single text answered with the bare
translation is accepted as it is. `DetectLanguage` is the same exchange
with a detection prompt and up to `topN` guesses per text. The prompts and
the parsers are public (`BuildTranslationPrompt`, `ParseTranslationReply`,
`BuildDetectionPrompt`, `ParseDetectionReply`) so a test or an application
can see exactly what is sent.

**Configuration.** `apiKey`, `apiKeyVaultRef`, `baseUrl`, `defaultModel`,
`timeoutMs` and `providerOptions` go to the text LLM unchanged, so whatever
configures the chat provider configures the translator; `TranslateRequest::
model` names the chat model per call. The translator reads these keys of
`providerOptions` itself (and strips `textllm.*` from the per-request
`options` before they reach the LLM):

| Key | Type | Default | Meaning |
|---|---|---|---|
| `textllm.provider` | string | the translator's `providerId` | the text-LLM provider to translate with; `CreateTextLLMTranslator(config)` with this set and an empty `providerId` follows the `textllm` route |
| `textllm.batchSize` | int | 20 | texts per chat request; longer lists are split and the usage summed |
| `textllm.temperature` | double | 0 | sampling temperature |
| `textllm.maxOutputTokens` | int | none | cap on each reply |
| `textllm.glossary` (per-request `options`) | string | — | `source = translation` lines the model is told to use |

To wrap a chat model the application already holds — a mock in a test, or
an instance with vendor settings applied through `RawProvider()` — use
`CreateTextLLMTranslator(std::move(llm), config)`; the translator owns it,
and its own `RawProvider()` returns that `ITextLLM*`.

**What comes back.** `TranslateResult::detectedSourceLanguage` is what the
model reports, or the request's `sourceLanguage` when it reports none;
`confidence` is 0 unless the model volunteers one. `usage` holds the chat
tokens summed over the batches and the input's character count in `units`.
A reply the model cut off (`FinishReason::Length`) is
`ErrorCode::ContextLengthExceeded` and says to lower `textllm.batchSize`
or raise `textllm.maxOutputTokens`; a refusal is `ContentFiltered`; a reply
that is not the expected JSON, or misses segments, is `ProviderError` with
the count. `GetCapabilities()` lists the LLM's models with `runsLocally`
carried over, every one marked as auto-detecting, batching and
formality-aware; `supportedLanguages` is left empty, as a chat model takes
any language it was trained on, and `maxBatchSize` is 0 because batches
are split internally.

**Routing.** `KnownLocalProviders("translator")` is `local`, `llama-cpp`,
`colibri` then `qwen`, so an empty `providerId` translates through a local model when one
is registered and goes to a cloud LLM only when cloud fallback is allowed
or `ULTRAAI_DEFAULT_TRANSLATOR` names it.

**Limits.** Translation quality, speed and cost are the chosen model's; a
small local model may paraphrase or drop a placeholder where a translation
service would not. `glossaryId` (a vendor glossary) is ignored — use
`textllm.glossary`. A provider registered with `RegisterTranslatorProvider`
under a text-LLM provider's id replaces the LLM-backed one for that id.

---

## Related documents

* [`README.md`](README.md) — the module, its interfaces and architecture.
* [`../../Research/ComfyUIIntegrationResearch.md`](../../Research/ComfyUIIntegrationResearch.md)
  — why these adapters are shaped the way they are, and the licensing
  boundary against ComfyUI.
* [`OfflineTranslation.md`](OfflineTranslation.md) — the `marian` provider:
  offline translation with small models, ChatCube's *Translate*, and how good
  it is.
* [`LocalRuntime.md`](LocalRuntime.md) — the local runtime behind the
  `local` provider: engines and models downloaded on demand and run as
  supervised processes, so nothing has to be installed;
  [`../../Research/UltraAILocalRuntimeDesignProposal.md`](../../Research/UltraAILocalRuntimeDesignProposal.md)
  is its design.
* `UltraAI/Docs/UltraNetIntegration.md` — how network adapters use
  UltraNet (HTTP, SSE, WebSocket), threading and cancellation rules.
* `UltraAI/Docs/UltraVault.md` — credential storage for `apiKeyVaultRef`.
