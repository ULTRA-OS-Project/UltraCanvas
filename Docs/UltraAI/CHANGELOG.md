#### 2027-01-02 *0.1.51*
- **Pictures are made on your own computer.** The Image Generation window now
  offers FLUX.2 klein 4B (Apache-2.0) by itself on Windows, macOS and Linux,
  Intel/AMD and ARM: it asks before the first download, 5 GB, or 2.7 GB where
  the chat model Qwen3 4B is installed already. After that nothing typed leaves
  the computer. Without a graphics card a picture of 512 x 512 takes about two
  minutes on four processor cores.
- The window that offers a model download shows the model's whole description;
  a long one was cut off at the top and the bottom.

#### 2027-01-02 *0.1.50*
- **The *Endpoints* dialog behind *Settings* in the chat, the translator and the
  agents speaks the system's language**, as the settings window does: every
  label, hint, button and message. A label that needs two lines takes them, a
  button is as wide as its text, and a long message wraps and is shown whole in
  its tooltip. On a low screen the form scrolls.
- **Why a server's model list did not come** ("The server answered with HTTP 401 -
  check the API key") is said in the system's language, in both places.
- **A lost connection is explained in the system's language** in every reply of a
  provider and in the *Endpoints* dialog, no longer in the network library's
  English.

#### 2027-01-02 *0.1.49*
- **Making pictures on this computer is built in, but not switched on yet.**
  UltraAI can run FLUX.2 klein 4B (Apache-2.0) on stable-diffusion.cpp's
  `sd-server`, so that nothing typed leaves the computer. The builds of that
  engine are not published yet: until they are, the Image Generation window
  offers no model of its own and says so. An `sd-server` of your own works
  already.
- **The Image Generation window is new.** It shows the picture, and a rough one
  after every step while it is made; it changes a picture you open, or the one
  just made, as you describe ("make it winter"); it goes back and forth through
  the pictures made, saves in every picture format of the save dialog, and
  works with the cloud services and ComfyUI as before. `UltraAIApp --images`
  opens it.
- **Pictures are marked as made or changed by AI**, for programs to read (XMP,
  IPTC `DigitalSourceType`), with the model's name and without the prompt. The
  mark stays when the window saves as PNG, JPEG, WebP, AVIF or TIFF.
- A file two local models share is downloaded once, and the Local models page
  says so.
- A model download that loses its connection goes on by itself where it
  stopped. Only the third failure in a row stops it.
- The window that offers a model download no longer cuts off its buttons, and
  says why a download failed.
- For developers: `IImageGen` on the `local` provider (create, edit, inpaint,
  reference pictures, progress, cancel), the `stable-diffusion-cpp` provider
  for an `sd-server` of your own, and `LocalModelFile::role` for models of
  several parts.

#### 2027-01-01 *0.1.48*
- **The corners are the framework's, and the person's choice.** Buttons, fields,
  lists and menus have the corners of every other application, 4, 8 and 3 px,
  and follow *Corners* (UOS-Settings > Appearance > Look): *Square*, *Soft* or
  *Round*.

#### 2027-01-01 *0.1.47*
- **Hosted Qwen has a provider of its own, `qwen-cloud`** (Alibaba Cloud
  Model Studio, the DashScope API; `UltraAIQwenCloud.h`,
  `ULTRAAI_ADAPTER_QWENCLOUD`): chat, embeddings, images (`qwen-image`:
  making and editing), speech synthesis (one-shot and streamed) and speech
  recognition of a recording. The key is `ai.qwen-cloud.api_key`; `baseUrl`
  chooses the region. Tested against scripted answers, not yet against the
  live service.
- **The local catalogue has Qwen for pictures and larger Qwen models**:
  Qwen3-VL 2B, 4B and 8B, Qwen3 14B, Qwen3.6 35B A3B, Qwen4 35B A3B (for 64 GB
  of memory), Qwen3.8 27B and Qwen3 Coder 30B A3B, offered in the chat,
  programming and pictures topics. The topics' defaults have not changed.
- **The local engine is llama.cpp b13171**, for Qwen4, which b11669 cannot
  read. A computer that has the older one downloads it again (about 13 to
  39 MB) with the next model it starts.
- **The Local models page sets the disk limit**: 20 GB as before, up to 500 GB,
  or none. An install that ran into it named a setting that was nowhere to be
  found, and the largest models need more than 20 GB on their own.
- OpenAI-compatible servers: a base URL that ends in `/v1` works as well, and
  a streamed tool call keeps its id and name when the server sends them empty
  after the first part, as hosted Qwen does.
- **A prompt with a byte that is not UTF-8 no longer throws** (one read from
  an old text file, for example): the byte is sent as the replacement
  character. This holds for the OpenAI, Anthropic, MiniMax, ElevenLabs,
  ComfyUI and hosted Qwen adapters, and for batches.
- **Muse Glimmer 1.5 30B, Meta's open model for programming and tools, is in
  the local catalogue** (15.7 GB, in the chat and programming topics). It
  thinks briefly before it answers. Text only: reading pictures needs a newer
  engine than the one UltraAI brings.
- A catalogue may set how long a model thinks (`--reasoning-effort`).
- **Qwen4 on Ollama is asked with `draft_num_predict` 0**, through the `qwen`
  provider and through `openai` with an Ollama address: its drafting layers
  could push the model off the graphics card and slow it down. The option
  `draft_num_predict` sets another number, for any model. Ollama ignores it on
  `/v1/chat/completions`, so these requests go to its own `/api/chat`.
- **An endpoint has a field for it**, *Tokens drafted ahead*, in the settings
  and in the Endpoints dialog of the chat, the translator and the agents: 0
  to 64, or empty for the rule above. Only an Ollama server is sent it.

#### 2027-01-01 *0.1.46*
- **Any picture, drawing or 3D model in the chat.** *Attach* offered six picture types, one of which (BMP) the services refuse. It now offers everything FileLoader makes a picture of, and what the models do not read is sent as a PNG or JPEG made of it. PDFs and texts are still sent as documents.

#### 2026-12-31 *0.1.45*
- **Offline translation (`marian`) has Japanese and Chinese**: ja, zh-Hans and
  zh-Hant, each to and from English and so to and from any other of the 30.
  - The engine reads models with one vocabulary for reading and another for
    writing.
  - `GuessMarianLanguage` tells them apart by their characters, sentences end
    at "。", and "19時" and "八点三刻" are read as times. An "am" or "p.m." that
    only the model says is taken away.
  - `MarianLanguageOf` gives the code of a language for a system's tag:
    "zh-Hant" for `zh_TW`, "de" for `de-AT`.
  - The files are in a new release, `translation-models-r3`.

#### 2026-12-31 *0.1.44*
- **Offline translation (`marian`) has 21 more languages**, 27 with English: ar,
  ca, cs, da, el, fi, he, hi, hu, id, it, ko, nb, nl, pl, ro, sv, th, tr, uk
  and vi, each to and from English and so between any two.
  - Their clock times are read (`MarianClockPhrases`): "half acht", "v půl osmé"
    and "साढ़े सात बजे" are 7:30. Without this about half came out wrong.
  - `GuessMarianLanguage` knows 41 languages, and counts the same person's other
    messages unless the message speaks against them.
  - The files are in a new release, `translation-models-r2`; applications
    already out go on reading `-r1`.

#### 2026-12-29 *0.1.43*
- **The translator's languages are in the order of the interface's language**: a
  name that begins with an accent is with its letter and no longer after "Z".

#### 2026-12-28 *0.1.42*
- **Share with the Ultra AI Pool while UltraAI is closed.** *Settings > Ultra
  AI Pool > Share this computer > Share also while UltraAI is closed* (asked
  once, when sharing is first started) lets a small program without a window
  share the computer from sign-in to sign-out. It follows what is changed in
  UltraAI, which shows what it does and starts it again when it has died. It
  ends when sharing is stopped, the pool is left, the entry in the computer's
  startup list is switched off or UltraAI is removed.
- **Your own AI always comes first.** While an AI works for you, in UltraAI or
  another program built on it, or in Ollama, and for five minutes after, the
  pool gets nothing from the computer: neither the local models nor your AI
  services. An answer to the pool that is being written breaks off at once,
  and its model's memory is freed.
- **The sharing page's status followed no longer** once the settings window had
  been closed and opened again; it does.

#### 2026-12-27 *0.1.41*
- **Offline translation with small models.** A new opt-in
  provider, `marian` (`ULTRAAI_ADAPTER_MARIAN`), translates between German,
  English, French, Portuguese, Russian and Spanish on the device with the
  models Firefox uses, 32 to 44 MB for one direction, about 20 ms a message: no
  chat model, no server, no account. The engine is UltraAI's own and links no
  library; two languages besides English go through it. Links, mentions and emoji in a message stay as they are.
  - Clock times are written in digits before a model reads them ("halb drei",
    "half past two", "las dos y media", "duas e meia", "deux heures et demie"
    and "в половине третьего" are 2:30, "2:30 pm" is 14:30), because the models get them wrong by an hour otherwise.
  - Ordinary sentences come out well; slang and set phrases often do not.
    `Docs/Modules/UltraAI/OfflineTranslation.md` has the measurements.
  - Nothing is turned on or downloaded without the user asking for it; the same
    page has the rule for applications.
  - `scripts/fetch_translation_models.py` fetches the models of the languages
    named, and
    `ultraai_marian_translate` translates standard input with them.
  - `GuessMarianLanguage` finds out which language a short message is in, or
    says that it is not clear; an empty `sourceLanguage` uses it.
  - `UltraAIMarianModels.h` lets an application fetch and remove a language:
    a cut-off download goes on where it stopped, and every file is checked.
    The models come from a release of the UltraCanvas repository, and from
    another copy when that cannot be reached; when a server says "too many
    requests", the download waits and asks again.
  - `scripts/fetch_translation_models.py --copy` makes the folder for a copy of
    the models on a server of your own.
  - ChatCube is the first application with it.

#### 2026-12-26 *0.1.40*
- **Ultra AI Pool: lend your computer's AI to universities and schools that
  cannot pay for it.** *Settings > Ultra AI Pool > Share this computer* joins a
  pool and offers what you tick: the local models, an Ollama or LM Studio on
  this computer, or an AI service whose terms allow it, with a daily limit. By
  default it answers only while nobody uses the computer and while it is
  plugged in. Questions come as text alone, without who asks; no port is
  opened, and an API key never leaves the computer.
- **The pool's capacity and map.** *Settings > Ultra AI Pool > Capacity and
  map* shows the computers and AI services connected, tokens a second, answers
  today, the offers and the universities and schools on a world map, and the
  last 24 hours.
- **The pool's server** (`Server/UltraAIPool`): approves donors and
  institutions, gives each institution a daily allowance and access keys,
  hands questions to the fastest free computer without letting a large
  university keep a small one waiting, and has a chat page for students'
  phones in five languages. Questions and answers are never written down.
- **Laptops without a graphics card run models on their GPU.** The memory a
  GPU inside the processor borrows from the system now counts, so a laptop
  with 32 GB is recommended models its GPU can hold. Before, only a card's own
  memory did, and such a laptop was told that every model runs on the CPU.

#### 2026-12-16 *0.1.39*
- **The dashboard's remaining 142 English texts are translated** in all 30
  languages: the colibri page, the endpoint dialogs, the translation and
  speech tiles' messages. Drafted per language against the catalogue's
  terms and read a second time by an independent reader.

#### 2026-12-15 *0.1.38*
- **Speech on this computer, through Moonshine Voice.** A new opt-in
  adapter (`ULTRAAI_ADAPTER_MOONSHINE`, provider `moonshine`) serves
  `ITextToSpeech` in-process: Kokoro and Piper voices on ONNX Runtime with
  Moonshine's own phonemiser, so nothing GPL is involved. It lists and
  fetches a voice's files, writes WAV or raw PCM, and speaks only voices
  whose licence was reviewed - every Kokoro voice, and for German the
  Thorsten medium voice. German is hard to understand for now (a third of
  the words wrong in a round trip through Whisper; `Adapters.md` has the
  measurement). The dashboard app is not built with it yet.
- **A measurement for any voice.** `scripts/tts_roundtrip.py` speaks ten
  sentences through an engine, transcribes them with whisper.cpp and
  counts the wrong words, so a voice or an engine update can be compared
  with what was there; `ultraai_moonshine_say` (text on standard input to
  a WAV) is the engine for this adapter. German through Moonshine: 27 to
  34 % of the words wrong; through Piper's own engine: 7 to 11 %. Spoken
  German will therefore go through Piper, run as a separate program.

#### 2026-12-14 *0.1.37*
- **Install colibri.** Settings > Services > Colibri installs colibri on a
  computer that does not have it: *Install colibri* fetches a portable Python
  when the computer has no Python 3.10 or newer, and colibri's release for
  the computer, each checked against its SHA-256; then it lists the models
  that fit the computer's memory and disk, with colibri's recommendation,
  sizes and expected speed, and *Install model* runs colibri's setup for the
  one picked - a progress bar with the download's size, speed and time
  left, and *Cancel*. A stopped download goes on where it stopped. Once the
  model is in, colibri starts with it. On a computer where colibri is set up,
  *Choose another model* lists the others.
- **The dashboard and the service dialogs are translated.** The service
  cards (*Chat (LLM)*, *Translation*, ... and what each does), the
  dashboard's title and its Settings button, the endpoint editor's title and
  the service dialogs' titles (*UltraAI — Embeddings*, ...) go through the
  translations, as the chat and translation dialogs already did; so do the
  service names in the settings window's default providers and endpoint
  modes.

#### 2026-12-14 *0.1.36*
- **Very large models through colibri.** Settings > Services > Colibri shows
  what colibri's setup chose (the model, the backend, its folder) and its
  server's state - not running, loading the model, ready with the model it
  serves and its context - with Refresh, Start, Stop and *Open colibri's
  chat*. *Add chat endpoint* adds an endpoint the chat and translation
  dialogs offer (no URL, model or key to type), *Use by default* makes
  colibri the default for chat and translation, and *Start colibri when a
  chat needs it* lets a colibri endpoint start the server on its first
  request. The endpoint editor's *Fetch models* asks a colibri server which
  model it serves. `--settings colibri` opens the page at start.
  *Open colibri's chat* is offered only while colibri's own chat page
  answers: a colibri started with `coli serve` has none, and the page then
  names the `coli ui` command that adds it.
- **The chat and translation dialogs say what colibri is doing while they
  wait.** Instead of "Contacting..." for the whole wait, the status line
  says that colibri is
  starting, loading its model or working on the answer, with the time so
  far ("colibri is loading its model - 1:20 so far; the largest take
  minutes.").
- **The settings window in the dark look.** Its page area, the list on the
  left, the notes, the buttons, the check boxes and the tables of every page
  now take the look's colours - the page area was white and the list hard
  to read in the dark look - and they follow a change of look at once
  (Display > Theme), without reopening the window.
- **The chat and translation dialogs in the dark look and in other
  languages.** The frames around their text boxes take the look's line
  colour (they were a light grey that glared on the dark look), and their
  labels, buttons and status lines - "Contacting…", "Error: …", "Done" -
  are translated with the rest of the app. The Send and Run buttons say
  *Sending* and *Running* while they wait.

#### 2026-12-12 *0.1.35*
- **A theme of its own: System, Light or Dark.** Settings > Display > Theme in the dashboard's settings window. System follows the desktop, Light and Dark hold for the UltraAI dashboard alone whatever the desktop shows; the choice applies at once and is kept for the next start (the framework's `SetAppLook`, kept in `Appearance.<App>.conf`).

#### 2026-12-02 *0.1.34*
- **Gemma 4 for local translation.** The built-in catalogue (and the model
  server's seed) offers Gemma 4 E2B, E4B and 12B (Apache-2.0, Q4_0) in the
  *Translation* topic, after its default. They run on the llama.cpp build
  already shipped and start with their thinking step off, so a translation
  comes at once; their hashes are pinned.
- A third party's catalogue may set `--reasoning on|off|auto` for a model.

#### 2026-12-01 *0.1.33*
- The model download bar on the Local models page is the desktop's accent colour, not a fixed blue.

#### 2026-11-26 *0.1.32*
- **Every text in 29 languages.** The application had no translation, so
  it showed English whatever the language; its whole catalogue is now
  translated into all 29 (machine drafts, reviewed by -; Brazilian
  Portuguese uses the Portuguese).

#### 2026-11-17 *0.1.31*
- **The settings window's pages scroll.** A page taller than the window was
  cut off at the bottom bar with no way to reach the rest: the Endpoints
  page lost its notes even at the window's full 800 px, and in a window
  made smaller every page lost its foot - at 480 px the Endpoints form
  stopped at "Default model", with the modes, *Save* and *Delete* out of
  reach. Each page now scrolls vertically when it needs to, as UOS-Settings'
  pages do, with the theme's scrollbar; a page that fits shows none and
  keeps its notes at the foot. Each page keeps its own place when another
  is shown.
- **The Endpoints form keeps to its width.** With a new endpoint open, the
  status beside *Save* ("Editing a new endpoint - fill in the form and
  Save.") took one line and widened the whole form past the page, so every
  field ran under the page's edge and *Delete* was cut off. The status
  wraps between the two buttons instead.
- **The Local models page has its room back.** To fit 800 px without
  scrolling it had given up its usual spacing, the note on *Refresh
  catalogue* and *Search Hugging Face*, and the line saying what each
  catalogue source holds whenever an action's result was shown. Now that
  the page scrolls, all three are back.
- **The Model topics table shows its State column whole.** Its columns
  added up to 476 px in a 480 px table, so once the list showed its own
  scrollbar (seven topics in six rows) the table scrolled sideways and
  *State* read "Not installe". The columns now fit beside the scrollbar.

#### 2026-11-16 *0.1.30*
- **The list of local models is downloaded, from where LocalAI gets its
  own.** The Local models page offered the nine models compiled into the
  framework; *Refresh catalogue* asked a repository that was never made
  (`UltraCanvas-AI-Engines`) and could only fail. The runtime now has
  **catalogue sources** (`LocalRuntimeSettings::catalogueSources`,
  `RefreshCatalogueSources`, `ListCatalogueSources`): each is an index at an
  address - a LocalAI model gallery, or one of our `catalogue.json`
  documents - and a new installation starts with LocalAI's own gallery
  (`github:mudler/LocalAI/gallery/index.yaml@master`). Of its 2327 entries
  on 2026-11-15 the two engines run 1614 - 1557 chat models, 36 embedding
  models, 21 whisper models - each with the SHA-256 of its files; the other
  713 need a backend UltraAI does not have and are counted, not offered.
  The files themselves come from Hugging Face, as LocalAI's do, and the
  engine a model needs is downloaded with it as before.
  - A LocalAI entry is a `llama-server` model when its files are GGUFs for
    `llama-cpp` (embeddings when it says so, the vision projector marked,
    every part of a split model, no draft model) and a `whisper-server`
    model when it is a whisper ggml `.bin`. The gallery's YAML is read by
    the runtime itself; it agrees with PyYAML on LocalAI's three index
    files and refuses the constructs it does not read.
  - A source is somebody else's list: its files must come over `https://`
    and land under plain names inside the model's folder, and a third
    party's `catalogue.json` may hand the engine a few arguments only. Its
    models are never chosen on their own - `Recommend()` and the topics
    keep to the curated catalogue - and an installed one stays listed and
    removable after its source drops it or is turned off.
  - A LocalAI gallery states no sizes: selecting a model asks its host for
    the size once (`ProbeModel`), so *Size* and *Fits* are known before
    anything is downloaded.
  - The default gallery address is gone. `RefreshGallery()` fetches a model
    server's index when the settings name one and does nothing otherwise;
    the Topics page says so instead of reporting a server it could not read.
- **Search Hugging Face.** *Add from Hugging Face...* asked for
  "organisation/repository:file.gguf" to be typed from memory. It is a
  dialog now: a search of huggingface.co's repositories, most downloaded
  first (`SearchHuggingFace`), and for the one selected its runnable files
  with quantisation, size and whether each fits this computer
  (`ListHuggingFaceFiles`) - Q4_K_M preselected when it fits. *Add* or *Add
  and install* registers the file, with the further parts of a split GGUF
  and the repository's vision projector when wanted
  (`AddHuggingFaceModel(HuggingFaceModelRequest)`); a file in a folder of
  the repository works, and a gated repository says that its download will
  be refused. Typing a repository's name or address lists its files at once.
- **The engine line shows the engine of the selected model.** It and the
  *Acceleration* choice were written for `llama-server` alone, so with a
  whisper model selected - even a running one - the page still read
  "Engine: llama-server", and *Install engine* installed that. Both follow
  the selection now ("Engine for Whisper Small: whisper-server v1.9.0 - CPU
  only, installed"), *Install engine* / *Remove engine* act on that engine,
  and the accelerator is kept per engine
  (`LocalRuntimeSettings::engineAccelerators`, `PreferredAccelerator`): the
  one setting for every engine made a Vulkan choice for llama-server pick
  whisper-server's optional Vulkan build too, which needs glibc 2.39. An
  engine with one build for this computer shows it with the choice
  disabled: there is nothing to choose, and it is installed with the first
  of its models.
- **The Local models page finds a model among sixteen hundred.** A search
  field (every word must be in the name, the id, a tag or the licence), a
  service filter and a source filter (recommended, each catalogue source,
  your own, installed) above the table; installed models first, then the
  recommended ones. *Sources* lists the catalogue sources with their model
  counts and dates, turns one off or on, removes one and adds one by its
  address. The result of an action has a line of its own - it was cut off
  in the corner beside the buttons - and names what each source returned.
  *Forget* is offered for the models the user added only; the buttons no
  longer end in "...".
- Checked against the live services on 2026-11-15: a whisper model and a
  GGUF chat model picked from LocalAI's gallery were installed from the
  page - engine first, the files' hashes as the gallery states them - and
  `llama-server` answered with the chat model; Hugging Face's search, file
  lists and a repository that does not exist (it answers 401, not 404)
  behave as the runtime expects.
- An installed model's `model.json` records the sizes the host reported,
  and `AddHuggingFaceModel` records the repository as the model's homepage
  and its licence when the caller knows it.

#### 2026-11-13 *0.1.29*
- **Local speech to text on every platform.** The gallery's `whisper-server`
  now has a build for macOS (Metal on Apple silicon, CPU on Intel Macs, from
  13.3), Windows on ARM (CPU and Vulkan) and Vulkan on Windows x64, from this
  repository's release `whisper-server-v1.9.0-r1`, each built by
  `.github/workflows/whisper-server.yml` and tested by transcribing a sample
  with the runtime's own command line, and pinned by SHA-256. The speech
  models are offered there, and Auto picks Metal or Vulkan where the computer
  has the GPU. Linux keeps upstream's CPU builds by default: its Vulkan
  builds need glibc 2.39 (Ubuntu 24.04 and later), so they are optional,
  used only when chosen. The model server's seed carries the same list.

#### 2026-11-12 *0.1.28*
- **The llama.cpp adapter is built and tested in CI, on a generated model.**
  The adapter is opt-in (it vendors the engine), so the build rows never
  compiled it and its test skipped its inference checks without a model file
  in `ULTRAAI_TEST_LLAMA_MODEL`; a change to it was compile-checked by hand
  at best. Now `UltraAI/tests/make_tiny_llama_gguf.py` writes the fixture at
  build time with the gguf-py of the llama.cpp checkout the adapter is built
  from: a random one-layer llama with a byte-fallback vocabulary and Gemma's
  chat template, 115 KB, with its output rows arranged so greedy decoding
  never picks end-of-sequence. `ctest` points the test at it (when Python
  with numpy is available; otherwise the test still skips and says so), and
  the new `ultraai-llamacpp.yml` workflow builds the adapter on every change
  under `UltraAI/` and fails unless the inference checks ran. The test also
  checks the same-role turn merge end to end: a history with two user turns
  prompts with the same token count and the same greedy reply as the merged
  turn.
- **A local whisper engine in the gallery: speech to text on this
  computer.** The built-in gallery publishes whisper.cpp's `whisper-server`
  v1.9.0 - the upstream CPU builds for Linux x64, Linux arm64 and Windows
  x64, pinned by SHA-256 - and the catalogue offers Whisper Small (the
  default), Whisper Base and Whisper Large v3 Turbo (Q5_0) under a new
  `transcription` topic. The runtime starts it on loopback with
  `--inference-path /v1/audio/transcriptions --language auto`, so the
  `local` provider now serves `ISpeechToText` (`CreateLocalSpeechToText`)
  through the OpenAI adapter: WAV, MP3, FLAC and Ogg Vorbis as they are, no
  size limit, translation through whisper's own `translate`, segments and
  (when asked) word timings, 30 minutes' timeout by default. `local` is
  first on the speech-to-text route, so UltraClipboard's *Extract text* on a
  recording or video runs on this computer once the model is there; with it
  not downloaded under the *Ask* policy the transcriber steps aside for the
  next provider, and the error says what to install.
- **Models whose engine has no build here are not offered.** `ListModels`
  and `Recommend` leave out a catalogue model whose engine has no gallery
  build for this platform, no installed bundle and no override - the whisper
  models on macOS and Windows on ARM, where whisper.cpp publishes no server
  (`ULTRAAI_LOCAL_ENGINE_WHISPER_SERVER` brings one's own). A model on an
  engine with CPU builds only here (whisper-server; llama-server on an Intel
  Mac) fits as *runs on CPU*, whatever the GPU, unless the engine is an
  override.
- **User whisper models.** `AddModelFile` and `AddHuggingFaceModel` take
  `"speechtotext"` (a whisper.cpp ggml `.bin`, served by `whisper-server`);
  the dashboard's *Local models* page adds a `.bin` as a speech-to-text
  model and labels it so, and the *Get a local model* dialog names a
  speech-to-text model. The OpenAI adapter reads the word timings inside
  each segment, as whisper.cpp's server returns them.
- The model server's seed carries the new engine, models and topic.
- **whisper-server built here for the platforms upstream leaves out.** A new
  workflow, `.github/workflows/whisper-server.yml`, builds whisper.cpp's
  server at a release tag for macOS (Metal on Apple silicon, CPU on Intel),
  Windows on ARM (CPU and Vulkan) and Vulkan on Windows x64 and Linux x64 and
  arm64, tests each build by transcribing whisper.cpp's JFK sample with the
  runtime's own command line, and publishes them as a release of this
  repository with `SHA256SUMS` and the gallery's bundle entries
  (`scripts/whisper_gallery_entries.py`). Run by hand; a pull request that
  changes it builds and tests without publishing. The gallery takes the
  entries once the first release is out.

#### 2026-11-12 *0.1.27*
- **The model server's lists are signed, and the client checks them.** The
  model server signs `index.json`, `catalogue.json` and `topics.json` with its
  Ed25519 key (the signature in the `X-UltraAI-Signature` header and as
  `<document>.sig`) and publishes its keys in `keys.json`. The local runtime
  pins those keys on the first refresh from a server
  (`LocalRuntimeSettings::trustedKeys`) and from then on refuses a refresh
  whose index, catalogue or topics are not signed by a pinned key - nothing
  is replaced, and the error's `providerCode` is `"bad-signature"`. A new
  model server address drops the old pins; a gallery that publishes no keys
  (the built-in one, a plain mirror) stays unsigned. Settings > Model topics
  says whether the lists in use are signed and by which key.
- The settings window's pages - Default providers, Local models, Model
  topics, Local & cloud, Endpoints - go through `Tr`, so they show in the
  desktop's language once `media/locale/<lang>/UltraAI.json` has them.

#### 2026-11-12 *0.1.26*
- **Consecutive same-role turns are merged before a chat template sees
  them.** Two `user` messages in a row (or two `assistant` ones) now reach
  the wire as one message, texts joined with a blank line and parts, tool
  calls and names kept in order; tool results and turns from different named
  speakers stay apart. OpenAI accepts either shape, but an OpenAI-compatible
  server that hands the history to the model's chat template (LocalAI,
  llama.cpp server, vLLM with Gemma, Llama 2 or Mistral) refuses two in a
  row with *"Conversation roles must alternate user/assistant/user/assistant"*
  - the HTTP 500 the dashboard's Chat hit through LiteLLM. The merge is
  `MergeSameRoleTurns` in the shared adapter library
  (`UltraAIMessageHistory.h`): the OpenAI adapter applies it, so the Qwen and
  `local` providers that delegate to it are covered, and the in-process
  llama.cpp adapter applies it before `llama_chat_apply_template`. The
  dashboard no longer produces such a history since 0.1.20, and now no other
  UltraAI client can trip it either.

#### 2026-11-11 *0.1.25*
- **Settings > Services > Proxy.** The cloud providers are reached through
  the proxy every ULTRA OS application shares - the system's until another
  is chosen - and the page opens the Proxy settings dialog to choose one; a
  local model on this machine is never reached through it.

#### 2026-11-10 *0.1.24*
- **Speech to text for UltraCanvas applications.**
  `RegisterUltraAISpeechTranscription()` (`UltraAISpeechTranscription.h`, in
  `UltraAI_UI`) makes UltraAI `UltraCanvasFileLoader`'s speech transcriber:
  the words spoken in a sound file or a video come from the first
  speech-to-text provider on the default route (chosen, then local, a cloud
  one only when chosen or allowed, never `mock`), chosen again at every file.
  A sound file of a type the provider takes, within its size limit, goes as
  it is; every video, another type or a file over the limit has its sound
  track taken out with VideoFX first, as a mono 16 kHz MP3 at 64 kbit/s
  (about 50 minutes in 25 MB). Without a provider the transcriber installed
  before it transcribes. `FindSpeechProvider` and
  `LastSpeechTranscriptionProvider` say which. `UltraAI_UI` links VideoFX
  where it is in the build. `UltraAISpeechTranscriptionTest` covers it with a
  generated WAV, the MP3 conversion, and a video where the ffmpeg command
  line is installed.
- **OpenAI speech to text.** `CreateOpenAISpeechToText` (`UltraAIOpenAI.h`)
  transcribes over the audio API: a multipart upload to
  `/v1/audio/transcriptions` (or `/v1/audio/translations` with `whisper-1`),
  `gpt-4o-transcribe` by default, `whisper-1` with segment and word
  timestamps (`verbose_json`), the language as its primary subtag, options as
  form fields, 25 MB refused before upload, errors mapped. Without a key in
  the config it reads the UltraVault entry `ai.openai.api_key`. Against a
  custom `baseUrl` - a self-hosted OpenAI-compatible whisper server - it runs
  keyless with `whisper-1` by default. Live transcription is not supported.
  Registered as `"openai"` for `"speechtotext"`, a cloud provider used once
  chosen (`ULTRAAI_DEFAULT_SPEECHTOTEXT=openai`). `ultraai.openai_speech`
  tests it offline.

#### 2026-11-10 *0.1.23*
- **The Anthropic text adapter moves to the current API and models.**
  Requests send `anthropic-version: 2026-10-21` (migration guide:
  https://platform.claude.com/docs/en/api/migration-2026-10-21) and default to
  `claude-opus-5-5`; the model list is Claude Opus 5.5, Sonnet 5.5 and
  Haiku 5.5. On that version:
  - `temperature`, `top_p` and `top_k` are a 400 on every model, so the
    adapter no longer sends them - from `ChatRequest::sampling` or from the
    options. Every model samples with its defaults; a caller that set a
    lower temperature (the text-LLM translator's 0.0) gets the default, which
    Claude 4.7 and later models were already limited to - on the old
    `claude-opus-5` default, the translator's 0.0 was a 400 before this.
  - A document directly in an assistant message is a 400: a `FilePart` in an
    assistant message is sent as a user message just before that turn.
  - Forced tool choice is a 400 on Claude Fable 5.1, Mythos 5.1, Opus 5.5 and
    Sonnet 5.5: `ToolChoice::Required` / `Specific` become `auto` with a
    system instruction to call the tool(s) there; older models still get
    `any` / `tool`.
  - Server-side refusal fallbacks are on by default for Claude Fable 5.1,
    Opus 5.5, Opus 5 and Sonnet 5.5 (`"fallbacks": "default"`, beta
    `server-side-fallback-2026-07-01`): a refusal is re-run on another model
    in the same call. A configured `fallbacks` replaces it; token counting
    sends none. The Anthropic vision adapter takes the default from here.
  `ultraai.anthropic_adapter` covers each rule.
- **Claude reads text: the Anthropic vision adapter.**
  `CreateAnthropicVisionAnalyzer` (`UltraAIAnthropicVisionAnalyzer.h`, in
  `UltraAI_AdapterAnthropic`) is an `IVisionAnalyzer` for `VisionTask::Ocr`
  over the Messages API, built on the Anthropic text adapter (its
  serialization, key resolution, error mapping and transport). The picture
  goes as a base64 image block with an instruction to transcribe every word
  in reading order - lines, paragraphs, table rows by tabs, nothing
  translated or corrected - and the transcription comes back as structured
  output (`{"text": ...}`), so no commentary is mixed in. Defaults:
  `claude-opus-5-5`, effort `low`, server-side refusal fallbacks
  (`"fallbacks": "default"`, beta `server-side-fallback-2026-07-01`); a
  configured `output_config` or `fallbacks` replaces them. A refusal is
  `ContentFiltered`, a cut-off transcription an error, other tasks
  `InvalidRequest`. Without a key or a vault reference in the config it
  reads the UltraVault entry `ai.anthropic.api_key`, so the default route can
  build it. Registered as `"anthropic"` for `"visionanalyzer"`: a cloud
  provider, used only once chosen. With `RegisterUltraAITextRecognition` it
  reads pictures and scanned pages for `UltraCanvasFileLoader::ExtractText`
  (UltraClipboard's *Extract text*); pictures over 3.75 MB of PNG are halved
  there until they fit the API's image limit. `ultraai.anthropic_vision`
  tests it offline.
- **UltraAI reads the words in pictures for UltraCanvas applications.**
  `RegisterUltraAITextRecognition()` (`UltraAITextRecognition.h`, in
  `UltraAI_UI`) installs UltraAI in front of `UltraCanvasFileLoader`'s text
  recognizer: when a vision provider on the default route declares
  `VisionTask::Ocr` - the one chosen for `"visionanalyzer"`, then the ones on
  this computer, a cloud one only when chosen or allowed, never `mock` - it
  reads pictures and scanned PDF pages (a PNG, with the model that declares
  OCR; the OCR text, else the spans, else the document regions in reading
  order). Without one, or when it fails, the recognizer installed before it
  (the OCR plugin's Tesseract) reads the picture. The provider is chosen at
  every picture, so one set up while the application runs is used from the
  next. `FindOcrProvider` and `LastTextRecognitionProvider` say which.
  `UltraAI_UI` now links `UltraAI_Core`. No adapter but the mock implements
  `IVisionAnalyzer` yet, so the built-in OCR keeps reading until one does.
  `UltraAITextRecognitionTest` covers the choice with stand-in providers.

#### 2026-11-10 *0.1.22*
- **The Agents tile.** The dashboard has an *Agents* tile (and the
  `--agents` start option). Give a model a task and it works through it
  with the ticked tools: a clock, a calculator, text statistics and
  random numbers, none of which touch files or programs. The transcript
  shows its text as it arrives, every tool call with its arguments and
  each result. *Ask before a tool runs* puts each call to you first,
  *Stop* ends the task, and the conversation carries over between tasks
  until *New conversation*. The instructions (the system prompt) and the
  most model calls per task can be set, and the status line counts the
  model calls, tool calls and tokens.
- The dashboard lays its tiles out six to a row.
- **Agents: a model that uses tools until the task is done**
  (`UltraAIAgent.h`, part of `UltraAI_Core`). `UltraAI::Agent` runs the
  model ↔ tool loop over any `ITextLLM` (anthropic, openai, qwen, local,
  llama-cpp, mock). An application registers C++ functions as tools
  (`AddTool`; `ToolArguments` reads the arguments the model wrote,
  `ToolResult::Ok` / `Fail` answers) and calls `Run`. The agent calls the
  model, runs the tools it asks for and feeds the results back until it
  answers. Each tool call is offered to `AgentOptions::canUseTool` (allow,
  deny with a reason the model reads, or stop the run), and each result
  passes `afterToolCall`. Progress events (turns, streamed text with
  `stream`, tool calls and results) all arrive on the run's thread. Also:
  `maxTurns`, `Cancel()` from any thread, `RunAsync`, a conversation that
  carries over between runs (`History` / `SetHistory` / `ClearHistory`;
  a run that fails before the model answered leaves it unchanged),
  `CreateAgent` from a provider config, and subagents
  (`MakeSubagentTool`). Every tool call gets a result in the history
  (denied, unknown, throwing and cancelled ones too), so the conversation
  stays one a provider accepts. `Docs/Modules/UltraAI/Agents.md`; tests in
  `UltraAI/tests/test_agent.cpp`.
- The text-LLM translator's private JSON reader moved to
  `UltraAI/src/UltraAIMiniJson.h`, shared with the agent.
- **Batches: many chat requests as one job, at about half the price**
  (`UltraAIBatch.h`, part of `UltraAI_Core`). `ITextBatch` submits a list
  of `ChatRequest`s with a custom id each (`Submit`), reports the job
  (`Get`: state and counts), cancels it (`Cancel`) and returns one
  `ChatResponse` per request when it is finished (`Results`).
  `RunBatch` does all four: submit, poll with a growing interval, report
  progress, honour a cancel flag and a timeout, collect.
  `CreateTextBatch` gives Anthropic's Message Batches
  (`CreateAnthropicTextBatch`) and OpenAI's Batch API
  (`CreateOpenAITextBatch`: a JSONL file upload, then a batch from it).
  Every other provider, and an OpenAI-compatible server, gets a fallback
  that sends the requests one at a time on a thread of its own
  (`CreateSequentialTextBatch`, optionally several at once), so an
  application uses one API everywhere. `IsNative()` says which kind it
  got. `Docs/Modules/UltraAI/Batches.md`; tests in
  `UltraAI/tests/test_batch.cpp`.
- The `anthropic` adapter sends the results of one turn's tool calls
  together, in one user message, instead of one user message each.
- **Chat is a playground now.** A settings panel above the conversation
  (*Hide settings* / *Show settings*) chooses the model: the endpoint's
  default, a model its server lists, or any model id typed in. It also
  sets the system prompt, the temperature, top p and the most output
  tokens, and declares tools as JSON (`[{"name", "description",
  "parameters"}]`). An out-of-range number or broken tools JSON is
  reported before anything is sent. When the model calls a tool, the call
  and its arguments are shown and the next message goes back as the
  tool's result. The status line reads out the model and the tokens of
  the last reply and of the whole chat.

#### 2026-11-07 *0.1.21*
- **Model topics: which model is used for what, and what happens to new
  models.** Settings > Services > *Model topics* lists the topics - general
  chat, programming, translation, summaries, pictures and documents, search -
  with the local model each uses on this computer. A topic follows the model
  server's choice (and downloads it when the server changes it, unless that
  is switched off) or keeps a model the user picks. New models the server
  publishes are reported, downloaded when they become a followed topic's
  choice, or ignored, as the user says. The page also takes the model
  server's address and refreshes from it.
- The local runtime reads `topics.json` beside the gallery index (a built-in
  copy otherwise): `LocalRuntime::ListTopics`, `ModelForTopic`,
  `GetTopicPreferences` / `SetTopicPreferences` / `SetTopicModel`,
  `NewModels`, `MarkModelsSeen` and `ApplyTopicUpdates`; the preferences are
  kept in `topic-preferences.json`. The `local` provider takes
  `providerOptions["topic"]` and uses the model the user set for it.
- **The UltraAI model server** (`Server/UltraAIModelServer`): a FastAPI
  service on SQLite that publishes the gallery index, the catalogue and the
  topics every UltraAI client reads, serves the uploaded model files (range
  requests for a resumed download), and has the admin API UltraAI
  ServerAdmin (`Docs/UltraAIServerAdmin/CHANGELOG.md`) works through: models
  from draft to published to withdrawn, files uploaded or by address, topics,
  engines, super and editor accounts, an audit log. A new server starts with
  the framework's built-in gallery, catalogue and topics.

#### 2026-10-31 *0.1.20*
- **A failed chat request no longer poisons the next one.** The dashboard's
  Chat kept the user message of a request that failed before the model
  answered (a provider that was down, a wrong endpoint, a local model not yet
  installed), so the next send carried two consecutive `user` turns - and a
  server whose chat template insists on alternating roles (LiteLLM in front of
  LocalAI running Gemma) refused the whole conversation with HTTP 500
  *"Conversation roles must alternate user/assistant/user/assistant"*. Switching
  to a working endpoint and resending therefore failed too, while the same
  question sent to that endpoint first worked. An unanswered user turn is now
  dropped from the history when the stream ends in an error with no reply, and
  a send always replaces a trailing unanswered user turn instead of appending
  after it; the transcript still shows the attempt and its error, and a
  partial reply is kept as the assistant's turn.

#### 2026-10-21 *0.1.19*
- **No enumerator is named `None` any more.** X11's `None` macro rewrote
  `ErrorCode::None`, `ToolChoice::None` and `ControlType::None` in any file
  that included a UltraCanvas UI header before a UltraAI one, so every such
  file worked around it with include order and `UltraAICommon.h` carried an
  `#undef`. They are `ErrorCode::Ok`, `ToolChoice::NoTool` and
  `ControlType::NoControl`; the `#undef` and the include-order comments are
  gone. `Error::IsOk()` is unchanged.
- **The built-in catalogue's files were checked against Hugging Face.** The
  six models' file names match their repositories; Qwen3 1.7B (Q8_0) is
  2.17 GB (the catalogue said 1.83) and Qwen3 8B (Q4_K_M) carries its exact
  size, so the fit and the download figures are right. The hashes are still
  read from the tree API at install time.

#### 2026-10-21 *0.1.18*
- **The "Get a local model" dialog is the module's, for every application.**
  It moved from the dashboard into `UltraAI/ui/` (`UltraAILocalModelDialog.h`,
  library `UltraAI_UI`, built in-tree with the UltraCanvas core), so UltraTexter's
  new Edit > Translate Selection... asks for a model the same way the
  dashboard's Chat does. `UltraAILocalModelDialog::NeedsInstall(error)` is
  the test an application makes on a chat, embedding or translation error
  before showing it.

#### 2026-10-21 *0.1.17*
- **Local models in the dashboard.** Settings > Services has a *Local models*
  page: what this computer is (memory, cores, GPU) and which acceleration
  the engine will use, with the choice to override it; the llama-server
  engine's state with Install / Remove; a table of the catalogue's models and
  the user's own with service, size, fit (GPU / CPU / too large) and state
  (installed, running, not installed), and Install, Remove, Stop and Forget
  for the selected one; the progress of the install in flight, with Cancel;
  *Add model file...* (a GGUF of your own, used in place), *Add from Hugging
  Face...* (organisation/repository:file), *Refresh catalogue* and *Open
  folder*; the download policy (ask, automatic, never) and the idle time
  after which an unused engine stops; disk use. Restore defaults puts the
  policy back to Ask, the accelerator to Auto and the idle time to 15 min.
- **A service that needs a model asks for it.** The first time Chat is sent
  to a `local` endpoint whose model is not installed, the *Get a local model*
  dialog opens: the models that fit this computer with the recommended one
  preselected, size, licence and what else is downloaded (the engine), a
  checkbox to download future models without asking, and *Download and
  continue*, which shows the download's progress and then sends the message
  that was waiting. *Not now* leaves everything as it was.
- **The endpoint editor knows the `local` provider.** With it picked, *Fetch
  models* lists the local runtime's models (installed or not) instead of
  asking a server, and the hint under the provider says so.
- The settings pages' shared parts (the type scale, the page skeleton, the
  control factories) moved into `UltraAISettingsWidgets.h` so the new page is
  built from the same ones as the rest of the window.

#### 2026-10-20 *0.1.16*
- **Models run on this computer with nothing to install.** The new local
  runtime (`UltraAILocalRuntime.h`, `UltraAI/runtime/`) downloads an inference
  engine (llama.cpp's `llama-server`, from a gallery of prebuilt bundles per
  platform and accelerator, verified by SHA-256) and a model (from a curated
  catalogue, or a GGUF the user has, or a Hugging Face file) on demand,
  starts the engine on a loopback port with a per-installation key, shares
  it between every UltraCanvas application through a record under a lock
  file, and stops it when idle. The new `local` provider serves chat and
  embeddings through it and ranks first in the local-first routing, so an
  empty provider id reaches a model on this machine whenever one is
  installed or can be. The hardware inventory decides the bundle (Metal on
  macOS, Vulkan beside a GPU on Linux and Windows, CPU otherwise) and marks
  each model *recommended*, *runs on CPU* or *too large*. Under the default
  *Ask* policy a first call answers with `ModelNotFound` / `needs-install`
  for the application to ask the user; `allow_download` or the *Automatic*
  policy lets it install and answer. Doc: `Docs/Modules/UltraAI/LocalRuntime.md`;
  design: `Docs/Research/UltraAILocalRuntimeDesignProposal.md` (phase 1 of
  its plan; the dashboard page, the framework dialog, speech and images
  follow). Tested against a fake engine over real loopback HTTP
  (`UltraAI/tests/test_local_runtime.cpp`), and the module's whole suite now
  runs in CI (`ULTRACANVAS_BUILD_ULTRAAI_TESTS`).

#### 2026-10-16 *0.1.15*
- **The dashboard draws its own icons.** The ten service buttons and the
  Settings button were labelled with emoji, which show as empty boxes where
  the system font has no emoji glyphs. Each service is now a tile with a
  128 x 128 icon over its name (and a tooltip saying what it does); Settings
  carries a gear. The set lives in `media/icons/ultraai/`: one SVG per icon
  (rounded gradient tile, white glyph), the 128 px PNG rendered from it that
  the app loads, and `generate_icons.py`, which writes the SVGs. The window
  grows to 1000 x 468 to fit the tiles.

#### 2026-10-13 *0.1.14*
- **The endpoint settings are found in a profile named in any script.**
  `endpoints.json`'s folder was built by hand from `HOME` and
  `XDG_CONFIG_HOME` read through the narrow `getenv` on macOS and Linux; it
  comes from the framework's settings root now
  (`UltraCanvasSettingsFolderRoot`, every variable read as UTF-8) and lands in
  the same folder as before on every platform (framework changelog:
  `settings-root-and-xdg-everywhere`).

#### 2026-10-12 *0.1.13*
- **One UltraAI at a time.** Starting UltraAI while it is already running brings
  the open window forward (restored if minimised; an open dialog comes forward
  with it) instead of opening a second copy. Two starts at the same moment
  cannot both stay, and a copy that does not answer is reported with
  *"UltraAI is already running"*. Command-line modes are unaffected.
  Framework: `UltraCanvasSingleInstance` (framework changelog: `instance-lock`).

#### 2026-10-09 *0.1.12*
- **New dashboard icon.** The face is drawn larger and without the light blue
  disc behind it (`media/appicon/UltraAI.svg`, the uploaded artwork).
  `media/appicon/UltraAI.png` is re-rendered from it at 256 px through
  librsvg; the drawing is taller than wide (229 x 303 units), so it is padded
  to a square on a transparent background. The window and taskbar icon, the
  Windows `.exe` icon and the `hicolor` theme icons are all made from this
  pair, so every one of them changes with it.

#### 2026-10-07 *0.1.11*
- **The Translation dialog takes the source language and the formality.**
  It sent only the texts and a target language, so the register and a known
  source language could not be tried from the dashboard. The target field now
  shares a row with a source-language field (empty: the provider detects it)
  and a Default / Formal / Informal picker, and the run happens off the UI
  thread like the other dialogs, since a chat model behind the translator
  takes seconds per batch where the mock answered at once.
- **The Translation dialog names the model.** The provider row carries a
  model field, as the image, video and speech dialogs do: the translator
  providers translate through their chat models, and until now only the
  provider's default model could be used.

#### 2026-10-07 *0.1.10*
- **Translation works through every chat model.** `ITranslator` had only the
  mock behind it; the module now serves it with any `ITextLLM`
  (`UltraAITextLLMTranslator.h`): the texts go to the model as numbered JSON
  segments with the register, domain, glossary and markup rules in the
  system prompt, and the reply is asked for as JSON in the same numbering,
  so batches come back in order. Every text-LLM provider but the mock is a
  translator provider under its own id — `anthropic`, `openai`, `qwen`,
  `llama-cpp` — so the dashboard's Translation dialog lists them, and an
  empty provider follows the routing policy, local LLMs first
  (`KnownLocalProviders("translator")`). `DetectLanguage` goes the same way.
  Options: `textllm.provider`, `textllm.batchSize`, `textllm.temperature`,
  `textllm.maxOutputTokens`, and a per-request `textllm.glossary`. Doc:
  `Docs/Modules/UltraAI/Adapters.md`; test: `test_textllm_translator`.

#### 2026-10-05 *0.1.9*
- **The dashboard keeps its settings and endpoints in a Windows profile
  named in any script.** Its configuration folder was read with the narrow
  `getenv("APPDATA")`, which answers in the ANSI code page, and handed to the
  JSON file helpers, which open it as UTF-8; for a user name outside the code
  page `endpoints.json` and `config.ini` were neither saved nor read back. The
  folder is read with the framework's `GetEnvUtf8` now and every file in it
  opened as UTF-8 (framework changelog: `check_path_string` sees what a
  header declares, and `env-narrow`).

#### 2026-10-04 *0.1.8*
- **The chat dialog sends on Enter.** Its message box only sent through the
  Send button; now Enter sends and Shift+Enter starts a new line, through the
  text area's `onBeforeKeyDown` hook (framework,
  `Docs/UltraCanvas/changelog.d/textarea-before-keydown.md`). The placeholder
  says so. While a reply is still on its way Enter does nothing, as Send.

#### 2026-09-29 *0.1.7*
- **Ctrl-C and SIGTERM exit in order.** The signal handler called
  `RequestExit()` (which logs and runs a callback) and then `std::exit`,
  running the static destructors under live threads. It now makes the one
  call a handler may, `UltraCanvasApplicationBase::RequestExitFromSignal()`,
  and the main loop turns it into the same shutdown as a closed window.

#### 2026-09-28 *0.1.6*
- **The version is in the window title** — `UltraAI 0.1.6` — so a screenshot or a
  bug report says which build it came from. The number is this changelog's
  first line, as everywhere else (`cmake/UltraCanvasVersion.cmake`).

#### 2026-09-24 *0.1.5*
- **The dashboard app reports this changelog's version.** `UltraAIApp`'s
  `ULTRAAI_APP_VERSION` was a literal `"0.1.0"` in `CMakeLists.txt`, and
  `--version` printed its own literal `0.1.0`; both now come from the first
  line of this file through `cmake/UltraCanvasVersion.cmake`, as for the
  other applications. `Apps/UltraAIApp/main.cpp` fails at compile time if
  the definition is missing instead of falling back to a number.

#### 2026-09-24 *0.1.4*
- **ElevenLabs text-to-speech.** A new `elevenlabs` adapter
  (`UltraAI/adapters/elevenlabs/`, `ULTRAAI_ADAPTER_ELEVENLABS`, on by
  default) implements `ITextToSpeech`: one-shot synthesis, streamed
  synthesis, voice listing filtered by language, and instant voice cloning.
  It serves both ways of offering the service: pointed at a hosted relay
  with the user's session token as a bearer credential
  (`providerOptions["auth_scheme"] = "bearer"`), or straight at ElevenLabs
  with the user's own key from `ai.elevenlabs.api_key`. Responses report the
  character cost ElevenLabs bills, which is what a relay meters. See
  `Docs/Modules/UltraAI/Adapters.md`.
- **The transport seam streams raw response bodies.** `ITransport::ByteStream`
  hands a chunked body over as it arrives, for bodies that are not
  Server-Sent Events (newline-delimited JSON, streamed audio).
  `UltraNetTransport` backs it with UltraNet's `onDataChunk`; every other
  transport — `ScriptedTransport`, `RecordingTransport`, cassette replay —
  gets a default that delivers the whole body as one chunk.
- **Local AI is the default.** With no provider named, a service now
  routes to a provider that runs on this machine (llama.cpp, an Ollama /
  vLLM server, ComfyUI, ...) and to the in-process test double where there
  is none — never to a cloud service. Until now the default route fell back
  to the first registered cloud provider by name, so text-to-speech would
  have gone to `elevenlabs`, a paid service, without anyone choosing it.
  A cloud provider is used when it is named: as `providerId`, with
  `SetDefaultProvider`, or with `ULTRAAI_DEFAULT_<CAPABILITY>`. The old
  fallback is still there as an opt-in — `SetCloudFallbackAllowed(true)` or
  `ULTRAAI_ALLOW_CLOUD_FALLBACK=1` — and `IsLocalProvider()` tells the two
  kinds apart (`UltraAIRouting.h`).
- **The dashboard has a settings window like UltraFiler's.** "⚙ Settings"
  now opens a window with a page tree on the left and the page on the
  right: *Services > Default providers* picks the provider each service's
  "(default route)" uses — "Automatic — local first" unless one is chosen,
  with what Automatic resolves to right now shown beside it — *Services >
  Local & cloud* turns cloud fallback on (off by default), and *Accounts >
  Endpoints* opens the endpoint editor, which is titled "UltraAI —
  Endpoints" now. Every change applies at once and is saved to
  `config.ini` beside `endpoints.json` in the UltraAI config directory; the
  app applies it at startup.

#### 2026-09-22 *0.1.3*
- **The dashboard icon is back.** `media/appicon/UltraAI.svg` had been
  overwritten by an empty Xara page — a blank A4 canvas with nothing on the
  one layer — so the scalable half of the pair drew nothing at all, while
  `media/appicon/UltraAI.png` still held the artwork from 0.1.2. Nothing in
  the window would have changed, because that reads the PNG; what breaks is
  the desktop lookup, which prefers `share/icons/hicolor/scalable/apps` where
  the install rules put the SVG, so the application menu would have shown an
  empty tile. The SVG is restored, and it renders pixel-identical to the
  shipped PNG again.

#### 2026-09-21 *0.1.2*
- **The dashboard app has an icon.** `media/appicon/UltraAI.svg` is the
  uploaded artwork; `media/appicon/UltraAI.png` is its 256 px render and
  what the window and taskbar icon (`main.cpp` hands it to
  `SetDefaultWindowIcon`) and the Windows `.exe` icon are made from, as for
  the other applications. The app now takes the build's asset copy as a
  dependency, so the icon is in its resources dir. A freedesktop entry
  (`Apps/UltraAIApp/UltraAI.desktop`) puts UltraAI in the application menu;
  the install rules place it, the binary and both icon files where the
  desktop looks for them.

#### 2026-08-31 *0.1.1*
- **UltraAI keeps its own changelog from here.** Everything up to and including
  this version shipped as part of a framework release and is recorded in
  [`Docs/UltraCanvas/CHANGELOG.md`](../UltraCanvas/CHANGELOG.md) — nothing was
  rewritten or moved, so that history stays where it was published. From now on
  a change to the UltraAI module and its dashboard app (`UltraAI/`,
  `Apps/UltraAIApp`) is described here and carries this file's version, and
  UltraAI no longer moves when the framework releases.
- A framework change UltraAI needs still belongs in the framework changelog.
  Cross-reference it from here when a release depends on it; never describe one
  change in two files under two version numbers.

<!--
Version source of truth: the first line of this file, format
`#### YYYY-MM-DD *x.y.z*`, read by cmake/UltraCanvasVersion.cmake.
-->
