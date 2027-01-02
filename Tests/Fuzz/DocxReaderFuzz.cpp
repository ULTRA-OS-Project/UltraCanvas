// Tests/Fuzz/DocxReaderFuzz.cpp
// Fuzz target: the Word 2007+ reader (UCWordDocumentIO over
// Plugins/Documents/Word/UltraCanvasDocxFormat.cpp) - styles, lists, tables,
// fields, comments, notes, headers, DrawingML and VML shapes, charts, maths.
// A .docx is somebody else's file - a mail attachment, a download.
//
// The input is the package's parts, each under a line with its name
// (FuzzParts.h); the target makes the package of them, so mutations land on
// the XML rather than on the deflated bytes. An input that names no part is
// word/document.xml alone. One that is a zip or a compound file already (a
// password-protected document is one) is read as it is.
//
// Needs no UI: a deterministic smoke test (FuzzSmokeMain.cpp) in every build,
// a libFuzzer binary with ULTRACANVAS_BUILD_FUZZERS; see Tests/Fuzz/README.md.
// Author: UltraCanvas Framework

#include "FuzzParts.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasCompoundFile.h"
#include "UltraCanvasZipPackage.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace UltraCanvas;
using namespace UltraCanvasFuzz;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    static const FuzzScratchFile scratch(".docx");
    // As a viewer of files from strangers would: a lower in-memory limit than
    // the 2 GiB default, so a size a header merely claims fails the read
    // instead of the fuzzer.
    UCZipPackageReader::SetMaxEntrySize(size_t(64) << 20);

    const std::string_view input(reinterpret_cast<const char*>(data), size);
    if (input.substr(0, 4) == "PK\x03\x04" ||
        UCCompoundFileReader::HasSignature(std::vector<uint8_t>(data, data + size))) {
        if (!scratch.Write(data, size)) return 0;
    } else {
        UCZipPackageWriter package;
        if (!package.OpenInMemory()) return 0;
        for (const FuzzPart& part : SplitFuzzParts(input, "word/document.xml")) {
            // Stored, not deflated: the fuzzer's time is for the reader.
            (void)package.AddEntry(part.name, part.content.data(), part.content.size(), false);
        }
        if (!package.Finalize()) return 0;
        const std::vector<uint8_t> bytes = package.TakeBytes();
        if (!scratch.Write(bytes.data(), bytes.size())) return 0;
    }

    UCRichDocument document;
    std::string error;
    if (!UCWordDocumentIO::Load(scratch.Path(), document, error)) return 0;
    // What was read is the model's: an application searches it, copies it and
    // shows it.
    (void)document.ToPlainText();
    (void)document.ToMarkdown();
    (void)document.ToHTML();
    return 0;
}
