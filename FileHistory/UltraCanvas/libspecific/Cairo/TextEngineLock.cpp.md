# UltraCanvas/libspecific/Cairo/TextEngineLock.cpp

- **1.0.1** (2027-01-02) New: one thread at a time lays out, draws or frees text, the UI thread first; cairo can close a font file another thread is about to read
