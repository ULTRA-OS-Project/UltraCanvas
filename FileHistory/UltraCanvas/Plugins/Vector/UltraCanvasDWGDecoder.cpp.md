# UltraCanvas/Plugins/Vector/UltraCanvasDWGDecoder.cpp

- **1.0.2** (2026-12-06) every read checks its position without overflowing it (Fits): a string stream placed before the start of a short object set the position past the end of size_t's range and the next read ran wild (found by DwgReaderFuzzer in CI)
- **1.0.1** a count an object cannot hold (vertex ids, reactors, owned handles, points, knots) is damage, not a number of times to read past its end
- **1.0.0**
