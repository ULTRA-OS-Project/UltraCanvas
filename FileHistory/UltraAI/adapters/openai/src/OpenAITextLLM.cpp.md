# UltraAI/adapters/openai/src/OpenAITextLLM.cpp

- **0.2.1** (2026-11-12) consecutive user turns (or assistant turns) are merged into one message (MergeSameRoleTurns), so a server whose chat template demands alternating roles never sees two in a row
- **0.2.0** the Batch API (ITextBatch)
- **0.1.0**
