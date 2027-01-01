# UltraAI/adapters/openai/src/OpenAITextLLM.cpp

- **0.2.4** (2026-12-31) draft_num_predict is never sent on /v1/chat/completions
- **0.2.3** a request to Ollama that sets draft_num_predict (Qwen4: 0) goes to its /api/chat, which honours it (OllamaChat.h)
- **0.2.2** a streamed tool call keeps its id and name when later chunks send them empty; a prompt that is not valid UTF-8 no longer throws
- **0.2.1** consecutive user turns (or assistant turns) are merged into one message (MergeSameRoleTurns), so a server whose chat template demands alternating roles never sees two in a row
- **0.2.0** the Batch API (ITextBatch)
- **0.1.0**
