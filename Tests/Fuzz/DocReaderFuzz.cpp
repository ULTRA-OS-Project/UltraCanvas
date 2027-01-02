// Tests/Fuzz/DocReaderFuzz.cpp
// Fuzz target: the Word 97-2003 reader (UCWordDocumentIO over
// Plugins/Documents/Word/UltraCanvasDocLegacyFormat.cpp) and the OfficeArt
// drawings in it (UltraCanvasOfficeArt.cpp). A .doc is somebody else's file,
// and its streams are lengths and offsets the reader must never trust.
//
// The input is the document's streams - WordDocument, 0Table or 1Table, Data -
// each under a line with its name (FuzzParts.h); the target puts them into a
// compound file of its own, so mutations land on the records rather than on
// the container. An input that names no stream is WordDocument alone. One
// that is a compound file already is read as it is.
//
// Needs no UI: a deterministic smoke test (FuzzSmokeMain.cpp) in every build,
// a libFuzzer binary with ULTRACANVAS_BUILD_FUZZERS; see Tests/Fuzz/README.md.
// Author: UltraCanvas Framework

#include "FuzzParts.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasCompoundFile.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvasFuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static const FuzzScratchFile scratch(".doc");
    std::vector<uint8_t> file(data, data + size);
    if (!UCCompoundFileReader::HasSignature(file)) {
        UCCompoundFileWriter writer;
        const std::string_view input(reinterpret_cast<const char*>(data), size);
        for (const FuzzPart& part : SplitFuzzParts(input, "WordDocument")) {
            (void)writer.AddStream(part.name, std::vector<uint8_t>(part.content.begin(), part.content.end()));
        }
        file = writer.Build();
    }
    if (!scratch.Write(file.data(), file.size())) return 0;

    UCRichDocument document;
    std::string error;
    if (!UCWordDocumentIO::LoadDoc(scratch.Path(), document, error)) return 0;
    // What was read is the model's: an application searches it, copies it and
    // shows it.
    (void)document.ToPlainText();
    (void)document.ToMarkdown();
    (void)document.ToHTML();
    return 0;
}
