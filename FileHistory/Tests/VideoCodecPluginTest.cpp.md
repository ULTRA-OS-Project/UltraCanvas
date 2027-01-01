# Tests/VideoCodecPluginTest.cpp

- **1.4.0** (2026-12-29) damaged videos end at once, for a thumbnail and in the player (TestDamagedVideosEndAtOnce, GStreamer only)
- **1.3.0** a player destroyed in the middle of a frame callback (TestPlayerDestroyedDuringAFrame)
- **1.2.0** LoadFromFile refuses an empty, missing or folder source (TestPlayerRefusesNoFile)
- **1.1.0** the backend's start / stop race (TestBackendStopsRightAfterStart)
