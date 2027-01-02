## UltraAI/ui/src/LocalModelDialog.cpp
## UltraAI/ui/include/UltraAILocalModelDialog.h
Every text goes through Tr; the two buttons sit in the dialog's own button bar, which was an empty strip below them; the window takes the height of its texts and the theme's colours.

## UltraAI/runtime/src/LocalRuntime.cpp
A cancelled download ends at once: the thread's abort check is asked while the bytes come and while the server is silent. Before, the file came down whole first.

## UltraAI/tests/test_local_runtime.cpp
TestCancelDownload: cancels a real transfer, one that flows and one that stands still.

## UltraAI/tests/fake_engine.cpp
/endless and /silent: files that do not arrive whole while a test waits.

## Apps/UltraAIApp/UltraAILocalModelsPage.cpp
The model descriptions in the tooltips are translated.

## Apps/UltraAIApp/UltraAIDashboard.cpp
The name of the chat service is given to the download window translated.

## scripts/extract_ui_strings.py
Reads UltraAI/ui and UltraCanvas/PixelFX, and the texts shown through Tr that a data file holds (DATA_TEXTS: UltraAI's model descriptions).

## scripts/tests/test_extract_ui_strings.py
DataTexts: the descriptions of UltraAI's model catalogue are found.
