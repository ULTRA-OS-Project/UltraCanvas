// Tests/Fuzz/WordPackageFuzz.h
// What the fuzz targets of the Word readers that open a zip package share
// (DocxReaderFuzz.cpp, OdtReaderFuzz.cpp): the package is made of the input's
// parts (FuzzParts.h), read by UCWordDocumentIO, and what was read is used as
// an application would.
// Author: UltraCanvas Framework
#pragma once

#include "FuzzParts.h"
#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasCompoundFile.h"
#include "UltraCanvasZipPackage.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace UltraCanvasFuzz {

// `unnamed`: the part an input that names none is. An input that is a zip or
// a compound file already is read as it is.
inline void FuzzWordPackage(const uint8_t* data, size_t size, const FuzzScratchFile& scratch, const char* unnamed) {
    using namespace UltraCanvas;
    // As a viewer of files from strangers would: a lower in-memory limit than
    // the 2 GiB default, so a size a header merely claims fails the read
    // instead of the fuzzer.
    UCZipPackageReader::SetMaxEntrySize(size_t(64) << 20);

    const std::string_view input(reinterpret_cast<const char*>(data), size);
    if (input.substr(0, 4) == "PK\x03\x04" ||
        UCCompoundFileReader::HasSignature(std::vector<uint8_t>(data, data + size))) {
        if (!scratch.Write(data, size)) return;
    } else {
        UCZipPackageWriter package;
        if (!package.OpenInMemory()) return;
        for (const FuzzPart& part : SplitFuzzParts(input, unnamed)) {
            // Stored, not deflated: the fuzzer's time is for the reader.
            (void)package.AddEntry(part.name, part.content.data(), part.content.size(), false);
        }
        if (!package.Finalize()) return;
        const std::vector<uint8_t> bytes = package.TakeBytes();
        if (!scratch.Write(bytes.data(), bytes.size())) return;
    }

    UCRichDocument document;
    std::string error;
    if (!UCWordDocumentIO::Load(scratch.Path(), document, error)) return;
    // What was read is the model's: an application searches it, copies it and
    // shows it.
    (void)document.ToPlainText();
    (void)document.ToMarkdown();
    (void)document.ToHTML();
}

} // namespace UltraCanvasFuzz
