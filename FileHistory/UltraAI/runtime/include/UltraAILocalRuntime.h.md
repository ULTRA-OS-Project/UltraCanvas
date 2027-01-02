# UltraAI/runtime/include/UltraAILocalRuntime.h

- **0.7.1** (2027-01-02) picture models (sd-server): LocalModelFile::role, a file two models share is downloaded once (LocalModelInfo::sharedBytes)
- **0.7.0** (2026-12-26) lending: StopLent, RunningEngineInfo::lent, Runs
- **0.6.0** an integrated GPU's borrowed system memory counts (Gpu::sharedMemoryBytes); HardwareProfile::npus
- **0.5.0** catalogue sources (LocalAI galleries), Hugging Face search, the accelerator per engine, no default gallery address, installed models a catalogue no longer lists
- **0.4.0** speech models (whisper-server); ListModels leaves out models whose engine has no build for this platform
- **0.3.0** signed galleries: trustedKeys, keys.json pinned on first use, every refreshed document checked (RefreshGallery)
- **0.2.0** topics: the server's topics.json, the user's model per topic, new models (ListTopics, ModelForTopic, TopicPreferences, NewModels, ApplyTopicUpdates)
- **0.1.0**
