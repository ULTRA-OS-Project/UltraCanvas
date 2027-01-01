# UltraAI/adapters/anthropic/src/AnthropicTextLLM.cpp

- **0.3.1** (2026-12-31) a text that is not valid UTF-8 no longer throws
- **0.3.0** API version 2026-10-21: no sampling fields, no document in an assistant turn; claude-opus-5-5 by default and the current models; forced tool choice as auto + an instruction where the model refuses it; server-side refusal fallbacks by default (not in a batch's requests)
- **0.2.0** Message Batches (ITextBatch); the results of one turn's tool calls go back in one user message
- **0.1.0**
