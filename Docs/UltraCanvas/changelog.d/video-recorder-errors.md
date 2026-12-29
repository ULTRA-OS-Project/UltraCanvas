- **`UltraCanvasVideoRecorder` keeps its state and its last error safe between
  threads.** When a camera failed to open, the capture backend's thread and
  the caller's both wrote the error at the same moment, without a lock.
  `GetLastError()` returns a `std::string` now, not a reference to one that
  the next error writes over.
