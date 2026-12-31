- **Qwen4 on Ollama is asked with `draft_num_predict` 0**, through the `qwen`
  provider and through `openai` with an Ollama address: its drafting layers
  could push the model off the graphics card and slow it down. The option
  `draft_num_predict` sets another number, for any model. Ollama ignores it on
  `/v1/chat/completions`, so these requests go to its own `/api/chat`.
- **An endpoint has a field for it**, *Tokens drafted ahead*, in the settings
  and in the Endpoints dialog of the chat, the translator and the agents: 0
  to 64, or empty for the rule above. Only an Ollama server is sent it.
