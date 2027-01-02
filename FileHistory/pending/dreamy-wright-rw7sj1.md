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

## UltraAI/runtime/src/LocalRuntime.cpp
The messages a person sees go through Tr. A refused download is known by its HTTP status in Error::providerCode, no longer by the words of the message.

## UltraAI/runtime/src/LocalRuntimeStorage.cpp
What cannot be written or unpacked is said through TrF.

## UltraAI/runtime/include/UltraAILocalRuntime.h
FetchFileFn: an HTTP status of 400 or more comes in Error::providerCode.

## UltraAI/adapters/local/src/LocalAdapters.cpp
Its own messages go through Tr.

## scripts/extract_ui_strings.py
Reads UltraAI/runtime and UltraAI/adapters.

## UltraAI/tests/test_local_runtime.cpp
The refused download carries its status; the messages' new words.

## scripts/engine_gallery_entries.py
A rebuild (r2 and later) gives each bundle a version of its own, so a computer that has the build before is offered the new one.

## scripts/tests/test_engine_gallery_entries.py
New: the gallery entries of a first build and of a rebuild.

## UltraAI/runtime/src/LocalRuntimeBuiltinData.cpp
The Vulkan bundles of sd-server are of our rebuild r2, with our fixes for devices that work in groups of four, and carry a version of their own.

## UltraAI/tests/test_local_runtime.cpp
A rebuilt engine's bundle must have a version of its own, the one its address names.

## UltraAI/runtime/src/LocalRuntime.cpp
A newly installed engine version replaces the older ones the gallery names no more; one that still runs goes once it has stopped. The record of a running engine names its program.

## UltraAI/runtime/src/LocalRuntimeHardware.cpp
## UltraAI/runtime/src/LocalRuntimeInternal.h
EngineVersionOlder: which of two engine versions is the older.

## UltraAI/runtime/include/UltraAILocalRuntime.h
InstallEngine removes the versions it replaces.

## UltraAI/tests/test_local_runtime.cpp
New: what an engine's install removes, what stays, and an older version that still runs.
