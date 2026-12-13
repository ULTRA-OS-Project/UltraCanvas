- **UltraAI: colibri as a local provider.** The new `colibri` text-LLM
  provider (`UltraAIColibri.h`, `ULTRAAI_ADAPTER_COLIBRI`, on by default)
  talks to [colibri](https://github.com/JustVugg/colibri), a program that
  runs mixture-of-experts models far larger than the computer's memory (GLM,
  Kimi, DeepSeek, Qwen 3.6, MiMo, ...) by streaming their experts from the
  disk. Nothing to configure: the address comes from colibri's own
  `setup.json`, the server must say it is colibri (vLLM shares its port
  8000), and the model is the one it serves, followed when `coli setup`
  switches it. A request waits while the model loads and fails with
  `providerCode` `loading`, `not-running` or `not-installed` otherwise;
  `providerOptions["autostart"]` starts it with colibri's own launcher.
  `ReadColibriSetup`, `ProbeColibriServer`, `StartColibriServer` and
  `StopColibriServer` give an application its setup, its state and start /
  stop; `ProbeColibriServerFor` asks the server a config names (what a
  request is waiting for), and `ColibriChatPageAnswers` /
  `ColibriChatPageCommand` say whether colibri's own chat page runs and how
  to start it. It routes as local, after `local` and `llama-cpp`; the default route
  takes it only where colibri is set up, so elsewhere it goes on to `qwen`
  as before.
