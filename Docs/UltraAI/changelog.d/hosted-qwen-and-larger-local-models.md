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
