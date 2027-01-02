# UltraAI

**Provider-agnostic AI capability module for ULTRA OS.**
Sibling of `UltraCanvas` (UI) and `UltraNet` (networking).

UltraAI gives every ULTRA OS app a single, stable C++ surface for AI
features — chat, vision, speech, image / video / music generation,
translation, code assist, and more — backed by interchangeable
providers (cloud SaaS, local models, or in-process mocks).

---

## Why it exists

The OS owns AI features the same way it owns audio, networking, or
the filesystem: one API for apps, swappable backends underneath.
Without that, every app would re-implement key vault, retries, SSE
parsing, streaming, and provider quirks — and users couldn't switch
between cloud and local models without rebuilding apps.

---

## Capabilities

| # | Interface | What it does |
|---|---|---|
| 1 | `ITextLLM` | Chat / completion, multimodal input, tool calls, structured output, streaming |
| 2 | `IEmbeddings` | Batched text embeddings, variable dimensions, cosine similarity helper |
| 3 | `ISpeechToText` | File transcription + live mic streaming, segments, diarization, word timestamps |
| 4 | `ITextToSpeech` | Synthesis, voice listing, chunked streaming playback, voice cloning |
| 5 | `IImageGen` | txt2img / img2img / inpaint / outpaint / upscale / variation, ControlNet, job progress |
| 6 | `IVisionAnalyzer` | Caption, tags, detection, segmentation, OCR + document layout, faces, safety, VQA |
| 7 | `ITranslator` | Batched translation with auto-detect, formality, glossary; language detection |
| 8 | `IVideoGen` | txt2vid / img2vid / vid2vid / interpolation / upscale, optional audio track |
| 9 | `IMusicGen` | Instrumental / Song / SFX / continuation, lyrics, vocals, separated stems |
| 10 | `ICodeAssist` | Generate / Explain / Refactor / Translate-language / Detect-bugs / Tests / Docs / FIM |

Each interface ships with a programmable mock adapter so apps and
tests run without any network or external model.

On top of them, **agents** (`UltraAIAgent.h`, `UltraAI::Agent`): a model
that uses the application's tools until the task is done. Register C++
functions as tools, call `Run`, and the agent runs the model ↔ tool loop,
with permission hooks, streaming progress events, turn limits,
cancellation, conversations that carry over and subagents. It works over
every `ITextLLM` provider. See
[`../Docs/Modules/UltraAI/Agents.md`](../Docs/Modules/UltraAI/Agents.md).

And **batches** (`UltraAIBatch.h`, `ITextBatch`): many chat requests sent
as one job and answered later, at about half the price, through
Anthropic's Message Batches and OpenAI's Batch API. Every other provider
gets the same interface over one request at a time. See
[`../Docs/Modules/UltraAI/Batches.md`](../Docs/Modules/UltraAI/Batches.md).

And the **Ultra AI Pool** (`UltraAIPool.h`, `UltraAI_Pool`): a computer lends
its local models, or an AI API it may use, to universities and schools that
cannot pay for AI. `PoolClient` joins a pool and reads what is connected and
where; `PoolShare` answers the questions while the computer is not needed, and
never while its owner uses an AI (`UltraAIOwnUse.h`). See
[`../Docs/Modules/UltraAI/Pool.md`](../Docs/Modules/UltraAI/Pool.md).

### Text recognition for UltraCanvas applications

`UltraAI::RegisterUltraAITextRecognition()` (`ui/include/UltraAITextRecognition.h`,
in `UltraAI_UI`) puts UltraAI in front of UltraCanvas's text recognizer: when a
vision provider on the default route - the one chosen for `"visionanalyzer"`,
then the providers on this computer, a cloud one only when chosen or allowed,
never `mock` - declares `VisionTask::Ocr` on one of its models, it reads the
words in pictures and scanned PDF pages (`UltraCanvasFileLoader::ExtractText`)
instead of the OCR plugin's Tesseract. With no such provider, or when it
fails, the recognizer installed before it reads the picture, so register the
framework's first. `FindOcrProvider` says which provider would read now, and
`LastTextRecognitionProvider` which one read the last picture. UltraClipboard's
*Extract text* uses it.

The one vision provider that reads text today is `anthropic`
(`CreateAnthropicVisionAnalyzer`, `adapters/anthropic`): OCR through Claude
(`claude-opus-5-5` by default, low effort, the transcription as structured
output, server-side refusal fallbacks on). It is a cloud provider, so the
default route uses it only once chosen - `ULTRAAI_DEFAULT_VISIONANALYZER=anthropic`,
`SetDefaultProvider("visionanalyzer", "anthropic")` or the dashboard's
settings - with its key in UltraVault under `ai.anthropic.api_key` (or in the
config). Pictures over 3.75 MB of PNG are halved until they fit.

### Speech to text for UltraCanvas applications

`UltraAI::RegisterUltraAISpeechTranscription()`
(`ui/include/UltraAISpeechTranscription.h`, in `UltraAI_UI`) makes UltraAI
`UltraCanvasFileLoader`'s speech transcriber: the words spoken in a sound file
or a video come from the first speech-to-text provider on the default route
(the one chosen for `"speechtotext"`, then the ones on this computer, a cloud
one only when chosen or allowed, never `mock`). A sound file of a type the
provider takes, within its size limit, goes as it is; anything else - every
video, another type, a file over the limit - has its sound track taken out
first with VideoFX as a mono 16 kHz MP3 at 64 kbit/s (about 50 minutes in
25 MB). Without a provider the transcriber installed before it, if any,
transcribes. `FindSpeechProvider` and `LastSpeechTranscriptionProvider` say
which. UltraClipboard's *Extract text* uses it for copied recordings and
videos.

First on the route is `local`: whisper.cpp's `whisper-server`, downloaded
and started by the local runtime ([LocalRuntime.md](../Docs/Modules/UltraAI/LocalRuntime.md)) with
Whisper Small by default - nothing leaves the computer. It is offered on
Linux, macOS and Windows, x64 and ARM: upstream's CPU builds, and the rest
(Metal on Apple silicon, Windows on ARM, Vulkan) built by this repository.
When its model is not downloaded and the download policy does
not let the call fetch it, it steps aside for the next provider and the
error says what to install.

The cloud provider is `openai` (`CreateOpenAISpeechToText`,
`adapters/openai`): the audio API (`/v1/audio/transcriptions`, multipart),
`gpt-4o-transcribe` by default, `whisper-1` for timestamps and translation,
25 MB per file. It is a cloud provider, used once chosen -
`ULTRAAI_DEFAULT_SPEECHTOTEXT=openai` or `SetDefaultProvider("speechtotext",
"openai")` - with its key in UltraVault under `ai.openai.api_key`. A custom
`baseUrl` points it at a self-hosted OpenAI-compatible whisper server
(speaches, faster-whisper-server, LocalAI) instead: keyless, `whisper-1` by
default, nothing leaves the network.

---

## Adapters

| Adapter | Capabilities | Where the model runs | CMake option |
|---|---|---|---|
| `mock` | all ten | in-process | `ULTRAAI_ADAPTER_MOCK` (ON) |
| `anthropic` | `ITextLLM`, `ITextBatch`, `IVisionAnalyzer` (OCR) | cloud | `ULTRAAI_ADAPTER_ANTHROPIC` (ON) |
| `openai` | `ITextLLM`, `IEmbeddings`, `ITextBatch` (hosted API), `ISpeechToText` (audio API) | cloud, or any OpenAI-compatible server via `baseUrl` | `ULTRAAI_ADAPTER_OPENAI` (ON) |
| `minimax` | `IVideoGen`, `IImageGen`, `ITextToSpeech` | cloud (MiniMax / Hailuo) | `ULTRAAI_ADAPTER_MINIMAX` (ON) |
| `qwen` | `ITextLLM`, `IEmbeddings` | local — Ollama, vLLM, llama.cpp server, LM Studio | `ULTRAAI_ADAPTER_QWEN` (ON) |
| `qwen-cloud` | `ITextLLM`, `IEmbeddings`, `IImageGen`, `ITextToSpeech`, `ISpeechToText` | cloud (hosted Qwen: Alibaba Cloud Model Studio, DashScope) | `ULTRAAI_ADAPTER_QWENCLOUD` (ON) |
| `colibri` | `ITextLLM` | local — a [colibri](https://github.com/JustVugg/colibri) server: very large MoE models (GLM, Kimi, DeepSeek, Qwen 3.6, …) streamed from the disk | `ULTRAAI_ADAPTER_COLIBRI` (ON) |
| `comfyui` | `IImageGen`, `IVideoGen` | local — a ComfyUI server the user runs | `ULTRAAI_ADAPTER_COMFYUI` (ON) |
| `local` | `ITextLLM`, `IEmbeddings`, `ISpeechToText`, `IImageGen` | local — an engine the runtime downloads, starts and supervises; nothing to install | `ULTRAAI_LOCAL_RUNTIME` (ON; in-tree only) |
| `stable-diffusion-cpp` | `IImageGen` | local — stable-diffusion.cpp's `sd-server`; the `local` provider's pictures too | `ULTRAAI_ADAPTER_SDCPP` (ON) |
| `llama-cpp` | `ITextLLM`, `IEmbeddings` | local, in-process | `ULTRAAI_ADAPTER_LLAMACPP` (OFF — vendors the engine) |
| `moonshine` | `ITextToSpeech` | local, in-process (Moonshine Voice: Kokoro and Piper voices, no GPL phonemiser) | `ULTRAAI_ADAPTER_MOONSHINE` (OFF — fetches its prebuilt library) |
| `marian` | `ITranslator` | local, in-process — small translation models (Firefox's) on UltraAI's own engine, with language detection, for 30 languages; ChatCube's *Translate* | `ULTRAAI_ADAPTER_MARIAN` (OFF; ChatCube builds it for itself) |
| *text-LLM translator* | `ITranslator` through any `ITextLLM` above, under that provider's id (`anthropic`, `openai`, `qwen`, `llama-cpp`, …) | wherever the LLM runs | always built (`UltraAITextLLMTranslator.h`) |

`Docs/Modules/UltraAI/Adapters.md` documents each adapter's configuration,
option keys and limits. ComfyUI, Ollama, vLLM and colibri are separate
programs the user installs; UltraAI talks to them over HTTP and links none
of their code (colibri's own launcher is run to start and stop it, and on
request its release, a portable Python and colibri's setup for a model are
run to install it). The
`local` provider needs no such program: the local runtime
(`Docs/Modules/UltraAI/LocalRuntime.md`) fetches llama.cpp's server (or
whisper.cpp's for speech to text, stable-diffusion.cpp's for pictures) and a
model from a gallery and a catalogue on demand and runs them itself.

---

## Architecture

```
App
 ├─► UltraAI::I<Capability>          (stable C++ interface)
 │     │
 │     └─► Adapter (mock | anthropic | openai | local-llama | ...)
 │           │
 │           ├─► UltraNet            (HTTP, WebSocket, TLS, DNS)   [opt-in]
 │           └─► UltraVault          (named-secret resolution)     [opt-in]
 │
 └─► UltraCanvas                     (UI widgets)
```

* **Adapters are independently opt-in** via `ULTRAAI_ADAPTER_<NAME>`
  CMake options.
* **Self-registering factories** — adapters appear in
  `Create<Capability>` / `List<Capability>Providers` / `Register<...>Provider`
  the moment they're linked.
* **Escape hatch** — every interface exposes `RawProvider()` returning
  the underlying SDK pointer, so power users keep full provider-specific
  feature access.

---

## Module layout

```
UltraAI/
├── include/                       # Public capability headers
│   ├── UltraAI.h                  # umbrella
│   ├── UltraAICommon.h            # Error, OptionsMap, MediaBlob, TokenUsage, ProviderConfig
│   ├── UltraAITextLLM.h
│   ├── UltraAIEmbeddings.h
│   ├── UltraAISpeechToText.h
│   ├── UltraAITextToSpeech.h
│   ├── UltraAIImageGen.h
│   ├── UltraAIVisionAnalyzer.h
│   ├── UltraAITranslator.h
│   ├── UltraAITextLLMTranslator.h # ITranslator served by any ITextLLM
│   ├── UltraAIVideoGen.h
│   ├── UltraAIMusicGen.h
│   ├── UltraAICodeAssist.h
│   ├── UltraAIAgent.h             # the agent loop over any ITextLLM (tools, hooks, events)
│   └── UltraAIBatch.h             # batches: native (anthropic, openai) or one at a time
├── src/                           # Capability factories (registry)
├── runtime/                       # The local runtime: engine gallery, model catalogue, installs, supervision
├── pool/                          # UltraAI_Pool: this computer as a donor of an Ultra AI Pool
├── ui/                            # UltraAI_UI: the "Get a local model" dialog every application shows, and UltraAI as FileLoader's text recognizer and speech transcriber (in-tree, on the UltraCanvas core)
├── adapters/
│   ├── _shared/                   # Credentials, error mapping, retry, transport seam (HTTP/SSE/byte stream/WebSocket), base64, multipart, job polling, cassettes, the mark that the owner uses an AI
│   ├── mock/                      # In-process mocks for every capability
│   ├── anthropic/                 # Anthropic Messages API (ITextLLM)
│   ├── openai/                    # OpenAI Chat Completions + embeddings (also self-hosted compatibles)
│   ├── minimax/                   # MiniMax / Hailuo video, image and speech
│   ├── elevenlabs/                # ElevenLabs speech (direct or via a hosted relay)
│   ├── local/                     # The `local` provider on the runtime (chat, embeddings, speech to text, pictures)
│   ├── qwen/                      # Qwen on a local OpenAI-compatible server
│   ├── qwencloud/                 # Hosted Qwen (Alibaba Cloud): chat, embeddings, images, speech
│   ├── colibri/                   # A local colibri server: its setup, its state, start / stop, install (ITextLLM)
│   ├── comfyui/                   # Local ComfyUI image + video generation
│   ├── sdcpp/                     # stable-diffusion.cpp's server: pictures (IImageGen)
│   ├── marian/                    # Offline translation with small models (ITranslator; prototype, opt-in)
│   └── llamacpp/                  # Local llama.cpp inference (ITextLLM + IEmbeddings; opt-in)
├── tests/                         # cassert-based unit tests
├── Docs/
│   ├── UltraNetIntegration.md     # how network adapters use UltraNet
│   └── UltraVault.md              # credential storage architecture
└── CMakeLists.txt
```

---

## Quick example

```cpp
#include <UltraAI.h>
using namespace UltraAI;

TextLLMConfig cfg;                  // empty providerId -> default route
auto llm = CreateTextLLM(cfg);

ChatRequest req;
Message m; m.role = Role::User; m.text = "summarize a kettle";
req.messages.push_back(std::move(m));

ChatResponse resp = llm->Chat(req);
if (resp.error) { /* ... */ }
std::cout << resp.text << '\n';
```

Streaming:

```cpp
llm->ChatStream(req, [](const StreamEvent& ev) {
    if (ev.kind == StreamEventKind::TextDelta) std::cout << ev.textDelta;
    if (ev.kind == StreamEventKind::Done)       std::cout << '\n';
});
```

Pattern is identical for every other capability — `Speak`, `Generate`,
`Analyze`, `Transcribe`, `Translate`, `Run`.

---

## Build and test

```bash
cmake -S UltraAI -B build -DULTRAAI_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build
```

Optional sibling-module integration (no-ops gracefully if the targets
aren't visible to CMake):

```bash
cmake -S UltraAI -B build \
    -DULTRAAI_USE_ULTRANET=ON \
    -DULTRAAI_USE_ULTRAVAULT=ON
```

---

## Status (v0.1)

| Component | State |
|---|---|
| 10 capability interfaces | Complete |
| Mock adapters (every capability) | Complete |
| Registry / factory plumbing | Complete |
| Shared adapter infrastructure (credentials, error map, retry, transport seam, cassette record/replay, same-role turn merge) | Complete |
| Anthropic adapter (`ITextLLM`: chat, streaming, tools, structured output, token counting) | Complete |
| OpenAI adapter (`ITextLLM` + `IEmbeddings`: Chat Completions, streaming, tools, structured output, embeddings; a custom `baseUrl` serves keyless OpenAI-compatible servers — Ollama, vLLM, llama.cpp server, LocalAI; two user or two assistant turns in a row are sent as one message, since a self-hosted chat template may demand alternating roles) | Complete |
| Default-provider routing (`UltraAIRouting.h`: explicit > env > local-first > mock, with constructibility fallback; cloud providers only when named or when cloud fallback is allowed via `SetCloudFallbackAllowed` / `ULTRAAI_ALLOW_CLOUD_FALLBACK`) | Complete |
| llama.cpp adapter (`ITextLLM` + `IEmbeddings`: local chat, streaming, schema→GBNF structured output, exact token counting, pooled embeddings; two user or two assistant turns in a row reach the chat template as one message; opt-in) | Complete (v0.1 — no tool calls yet) |
| MiniMax adapter (`IVideoGen`: submit / poll / retrieve with job events; `IImageGen`: image-01 in base64 or url form; `ITextToSpeech`: one-shot and SSE-streamed synthesis, voice listing) | Complete (v0.1 — no text or music capabilities; no voice cloning) |
| ElevenLabs adapter (`ITextToSpeech`: one-shot and streamed synthesis over newline-delimited JSON, voice listing with language filter, instant voice cloning; `xi-api-key` or bearer auth so a hosted relay can front it) | Complete (v0.1 — no speech-to-text, no WebSocket input streaming) |
| Qwen local adapter (`ITextLLM` + `IEmbeddings`: endpoint discovery across Ollama / vLLM / llama.cpp server / LM Studio, model selection, keyless) | Complete |
| Hosted Qwen adapter (`ITextLLM` + `IEmbeddings` over the OpenAI-compatible surface; `IImageGen`: qwen-image generation and editing; `ITextToSpeech`: one-shot and SSE-streamed; `ISpeechToText`: recordings) | Complete (v0.1 — tested against scripted answers, not yet against the live service; no live transcription, no voice cloning) |
| colibri adapter (`ITextLLM` on a local colibri server: its address from colibri's setup, the served model, loading / restarting / not colibri, start and stop through colibri's launcher, autostart; keyless; installing colibri — a portable Python where none is found, colibri's release, its setup for a picked model) | Complete (v0.2 — chat only; colibri serves one model at a time) |
| Local runtime and `local` provider (`ITextLLM` + `IEmbeddings` on a `llama-server`, `ISpeechToText` on a `whisper-server`, `IImageGen` on an `sd-server`, which the runtime downloads from a hash-verified gallery, starts on loopback, shares across applications and stops when idle; curated model catalogue, user GGUFs and whisper models, Hugging Face files; hardware fit) | Complete (v0.1 — chat, embeddings, speech to text and pictures; the picture model is offered once `sd-server`'s builds are in the gallery) |
| stable-diffusion.cpp adapter (`IImageGen` on `sd-server`: making, editing by description, inpainting, reference pictures; job progress with rough previews, cancel; every picture marked as AI-made) | Complete (v0.1 — no outpainting, upscaling or ControlNet) |
| ComfyUI adapter (`IImageGen`: txt2img / img2img / inpaint / upscale templates, uploads, WebSocket progress and previews, `/history` fallback, `/object_info` capabilities; `IVideoGen`: Stable Video Diffusion image-to-video) | Complete (v0.2 — text-to-video needs a caller-supplied workflow) |
| WebSocket on the transport seam (`ITransport::WebSocketStream`, UltraNet-backed, scriptable, recordable) | Complete |
| Text-LLM translator (`ITranslator` over any `ITextLLM`: batched JSON exchange, auto-detect, formality, domain, glossary, markup preservation, language detection; registered for every text-LLM provider) | Complete (v0.1 — quality is the chosen model's; no vendor glossary ids) |
| Offline translator (`UltraAIMarianTranslator.h`: small translation models on the module's own engine; German, English, French, Portuguese, Russian, Spanish) | Prototype (opt-in — no language detection, no du / Sie; `OfflineTranslation.md` has what it gets wrong) |
| Agents (`UltraAIAgent.h`: the model ↔ tool loop over any `ITextLLM`; tools as C++ handlers with `ToolArguments`, permission and after-call hooks, progress events, streaming, turn limits, cancellation, `RunAsync`, conversations, subagents) | Complete (v0.1 — tools run one at a time; no built-in tools) |
| Batches (`UltraAIBatch.h`: `ITextBatch` submit / get / cancel / results, `RunBatch`; Anthropic Message Batches, OpenAI Batch API, one-at-a-time fallback for every other provider) | Complete (v0.1 — chat requests only) |
| Ultra AI Pool (`UltraAIPool.h`: joining, capacity and map, the worker that answers with a local model or an AI API and gives way to the owner's own use of AI; the server is `Server/UltraAIPool`) | Complete (v0.2 — chat in text, one question at a time) |
| Unit tests | Complete (24 test programs, all passing) |
| UltraVault credential lookup | Live — `apiKeyVaultRef` resolves through the UltraVault module (memory + encrypted-file backends; on by default in-tree) |

---

## Design documents

* [`Docs/UltraNetIntegration.md`](Docs/UltraNetIntegration.md) —
  how network adapters use UltraNet (HTTP / WebSocket / SSE),
  threading model, adapter checklist.
* [`Docs/UltraVault.md`](Docs/UltraVault.md) —
  credential-storage architecture comparison and recommendation.
* [`../Docs/Modules/UltraAI/Agents.md`](../Docs/Modules/UltraAI/Agents.md) —
  agents: the tool loop, options, hooks, events, cancellation, subagents.
* [`../Docs/Modules/UltraAI/OfflineTranslation.md`](../Docs/Modules/UltraAI/OfflineTranslation.md) —
  offline translation with small models (the `marian` prototype): how to try
  it, and what it translates well and what not.
* [`../Docs/Modules/UltraAI/Batches.md`](../Docs/Modules/UltraAI/Batches.md) —
  batches: native and fallback providers, `RunBatch`, results.
* [`../Docs/Modules/UltraAI/LocalRuntime.md`](../Docs/Modules/UltraAI/LocalRuntime.md) —
  the local runtime as built: the gallery and catalogue formats, storage,
  settings, the engine's command line, the `local` provider, testing.
* [`../Docs/Modules/UltraAI/Pool.md`](../Docs/Modules/UltraAI/Pool.md) —
  the Ultra AI Pool: sharing a computer, the worker library, what reaches it.
* [`../Docs/Research/UltraAILocalRuntimeDesignProposal.md`](../Docs/Research/UltraAILocalRuntimeDesignProposal.md) —
  the design it follows: why separate processes, why a gallery of our own,
  the phases still to come (UI, speech, images, the supervisor process).

---

*Part of ULTRA OS · MIT license · ULTRA OS Development GmbH*
