# Apps/DemoApp/UltraCanvasCDRExamples.cpp

- **1.5.0** (2026-10-27) one drawing at a time, a tab per file on the left; each is read when its tab is first shown, on a worker thread (LoadFromFileAsync) behind a busy indicator, so opening the page no longer freezes the window while all three load
- **1.4.0** the shared page look (UltraCanvasDemoPageKit): each drawing in a card with its controls in a row, the two panels as cards, the status line at the bottom sized to its text
- **1.3.0** Save as XAR works: the Vector plugin's CDRConverter reads the drawing into its document model and XARConverter writes that (the CDR plugin alone cannot reach either)
- **1.2.1**
