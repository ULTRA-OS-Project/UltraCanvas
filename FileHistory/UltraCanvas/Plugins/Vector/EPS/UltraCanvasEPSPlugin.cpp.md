# UltraCanvas/Plugins/Vector/EPS/UltraCanvasEPSPlugin.cpp

- **1.0.4** (2026-12-27) what a program keeps is limited to 256 MB (PSAlloc), and handling large objects counts towards the execution budget; nesting without end, objects changed while they are read, and images of no components or no bits no longer crash; nothing is leaked by a dictionary that holds itself
- **1.0.3** `exit` outside a loop and `stop` outside `stopped` end the program, not the application; `copy` checks its operands' types; the execution budget is 10 million operators
- **1.0.2** numbers a program gives are clamped before they become integers (ClampInt, ClampLong): an infinite hue (sethsbcolor), a huge image size or shift, or cvs of 1e300 was undefined behaviour; bitshift shifts by at most 63
- **1.0.1** an arc's sweep is folded with fmod: a huge angle looped for ever adding 2 pi (found by EPSReaderFuzzer)
- **1.0.0**
