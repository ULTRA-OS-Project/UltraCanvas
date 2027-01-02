// Plugins/Documents/Word/UltraCanvasWordDocumentIO.cpp
// Format detection and load/save dispatch for word-processing documents.
// The per-format readers/writers live in UltraCanvasOdtFormat.cpp,
// UltraCanvasDocxFormat.cpp and Plugins/Documents/LaTeX/.
// Author: UltraCanvas Framework

#include "Plugins/Documents/Word/UltraCanvasWordDocumentIO.h"
#include "UltraCanvasPathUtf8.h"   // PathFromUtf8 / PathToUtf8
#include "Plugins/Documents/LaTeX/UltraCanvasLaTeXDocumentReader.h"
#include "UltraCanvasWordFormatInternal.h"
#include "UltraCanvasZipPackage.h"
#include "UltraCanvasOfficeEncryption.h"

#include <cstdint>
#include <filesystem>
#include <fstream>

namespace UltraCanvas {

size_t WordFormatInternal::ApproximateSize(const RichPageFurniture& furniture) {
    size_t size = 0;
    auto addRuns = [&size](const std::vector<RichTextRun>& runs) {
        for (const RichTextRun& run : runs) {
            size += sizeof(RichTextRun) + run.text.size() + run.linkTarget.size() + run.fontFamily.size()
                  + run.fieldArgument.size() + run.commentIds.size() * sizeof(int);
        }
    };
    for (const std::vector<RichDocBlock>* part : {&furniture.header, &furniture.footer}) {
        for (const RichDocBlock& block : *part) {
            size += sizeof(RichDocBlock) + block.numberTemplate.size() + block.bulletText.size();
            addRuns(block.runs);
            for (const RichTableRow& row : block.tableRows) {
                size += sizeof(RichTableRow);
                for (const RichTableCell& cell : row.cells) {
                    size += sizeof(RichTableCell);
                    addRuns(cell.runs);
                }
            }
        }
    }
    return size;
}

WordDocumentFormat WordDocumentFormatFromExtension(const std::string& extension) {
    std::string ext = WordFormatInternal::ToLower(extension);
    if (!ext.empty() && ext[0] == '.') ext = ext.substr(1);
    if (ext == "odt" || ext == "ott") return WordDocumentFormat::Odt;
    if (ext == "docx" || ext == "dotx" || ext == "dotm") return WordDocumentFormat::Docx;
    if (ext == "doc") return WordDocumentFormat::LegacyDoc;
    if (ext == "tex" || ext == "latex" || ext == "ltx") return WordDocumentFormat::LaTeX;
    return WordDocumentFormat::Unknown;
}

bool IsWordTemplateExtension(const std::string& extensionOrPath) {
    std::string ext = WordFormatInternal::ToLower(extensionOrPath);
    const size_t dot = ext.find_last_of('.');
    const size_t slash = ext.find_last_of("/\\");
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) ext = ext.substr(dot + 1);
    return ext == "ott" || ext == "dotx" || ext == "dotm";
}

WordDocumentFormat DetectWordDocumentFormat(const std::string& filePath) {
    std::ifstream file(UltraCanvas::PathFromUtf8(filePath), std::ios::binary);
    uint8_t magic[8] = {};
    if (file.is_open()) {
        file.read(reinterpret_cast<char*>(magic), sizeof(magic));
    }
    if (!file.is_open() || file.gcount() < 4) {
        // Unreadable/short file: the extension is the best remaining signal.
        return WordDocumentFormatFromExtension(
            PathToUtf8(PathFromUtf8(filePath).extension()));
    }

    // OLE2 Compound File Binary — the legacy Word 97-2003 container.
    static const uint8_t cfbMagic[8] = {0xD0, 0xCF, 0x11, 0xE0, 0xA1, 0xB1, 0x1A, 0xE1};
    if (file.gcount() >= 8 && std::equal(cfbMagic, cfbMagic + 8, magic)) {
        return WordDocumentFormat::LegacyDoc;
    }

    // ZIP container: distinguish ODF (mimetype entry) from OPC ([Content_Types].xml).
    if (magic[0] == 'P' && magic[1] == 'K' && magic[2] == 0x03 && magic[3] == 0x04) {
        UCZipPackageReader zip;
        if (zip.Open(filePath)) {
            std::string mimetype;
            if (zip.ReadEntry("mimetype", mimetype)
                && mimetype.find("application/vnd.oasis.opendocument.text") != std::string::npos) {
                return WordDocumentFormat::Odt;
            }
            if (!WordFormatInternal::FindDocxMainPart(zip).empty()) {
                return WordDocumentFormat::Docx;
            }
            // Some producers omit the mimetype entry; fall back to content.xml
            // presence for ODF-shaped packages with an .odt extension.
            if (zip.HasEntry("content.xml")
                && WordDocumentFormatFromExtension(
                       PathToUtf8(PathFromUtf8(filePath).extension()))
                       == WordDocumentFormat::Odt) {
                return WordDocumentFormat::Odt;
            }
        }
        return WordDocumentFormat::Unknown;
    }

    // LaTeX is plain text: a \documentclass / \begin{document} head, or the
    // .tex extension on a text file that starts with a command.
    {
        file.clear();
        file.seekg(0);
        std::string head(4096, '\0');
        file.read(head.data(), static_cast<std::streamsize>(head.size()));
        head.resize(static_cast<size_t>(std::max<std::streamsize>(0, file.gcount())));
        if (UltraCanvasLaTeXDocumentReader::LooksLikeLaTeXDocument(head)) {
            return WordDocumentFormat::LaTeX;
        }
        if (WordDocumentFormatFromExtension(PathToUtf8(PathFromUtf8(filePath).extension()))
                == WordDocumentFormat::LaTeX
            && head.find('\\') != std::string::npos
            && head.find('\0') == std::string::npos) {
            return WordDocumentFormat::LaTeX;
        }
    }

    return WordDocumentFormat::Unknown;
}

bool UCWordDocumentIO::Load(const std::string& filePath, UCRichDocument& outDocument,
                            std::string& outError, const std::string& password) {
    outError.clear();
    if (!LoadByFormat(filePath, outDocument, outError, password)) return false;
    // Every format can carry text in a Windows symbol font; the model holds
    // what it depicts instead, so it draws without that font installed.
    WordFormatInternal::MapSymbolFontRuns(outDocument);
    // A check box drawn in a symbol font (Wingdings' box) is a ballot box
    // only once it has been mapped, so the check list pass runs again here.
    outDocument.ReadCheckboxPrefixes();
    return true;
}

bool UCWordDocumentIO::LoadByFormat(const std::string& filePath, UCRichDocument& outDocument,
                                    std::string& outError, const std::string& password) {
    switch (DetectWordDocumentFormat(filePath)) {
        case WordDocumentFormat::Odt:
            return LoadOdt(filePath, outDocument, outError, password);
        case WordDocumentFormat::Docx:
            return LoadDocx(filePath, outDocument, outError);
        case WordDocumentFormat::LegacyDoc: {
            // A password-protected .docx is a compound file as well.
            if (IsEncryptedOfficePackage(filePath)) {
                return LoadDocx(filePath, outDocument, outError, password);
            }
            // Read-only: the binary format is never written (export goes
            // to .docx or .odt).
            std::string extractError;
            if (LoadDoc(filePath, outDocument, extractError)) {
                return true;
            }
            outError = "Could not read this legacy Word 97-2003 (.doc) file ("
                     + extractError + "). Please open it in a word processor "
                       "and save it as .docx or .odt.";
            return false;
        }
        case WordDocumentFormat::LaTeX:
            return LoadLaTeX(filePath, outDocument, outError);
        default:
            outError = "The file is not a recognized word-processing document "
                       "(.odt, .docx or .tex): " + filePath;
            return false;
    }
}

bool UCWordDocumentIO::LoadLaTeX(const std::string& filePath, UCRichDocument& outDocument,
                                 std::string& outError) {
    return UltraCanvasLaTeXDocumentReader::Load(filePath, outDocument, outError);
}

bool UCWordDocumentIO::Save(const std::string& filePath, const UCRichDocument& document,
                            std::string& outError, const std::string& password) {
    outError.clear();
    const WordDocumentFormat format = WordDocumentFormatFromExtension(
        PathToUtf8(PathFromUtf8(filePath).extension()));
    // Only a .docx can carry a password; saving another format without it
    // would drop the protection without a word.
    if (!password.empty() && format != WordDocumentFormat::Docx) {
        outError = "Only a Word document (.docx) can be saved with a password: " + filePath;
        return false;
    }
    // A macro-enabled template is read, its macros left out: written back
    // without them it would be a .dotx under the wrong name.
    if (WordFormatInternal::ToLower(PathToUtf8(PathFromUtf8(filePath).extension())) == ".dotm") {
        outError = "Word macro-enabled templates (.dotm) are read, not written. Save as .dotx instead: " + filePath;
        return false;
    }
    switch (format) {
        case WordDocumentFormat::Odt:
            return SaveOdt(filePath, document, outError);
        case WordDocumentFormat::Docx:
            return SaveDocx(filePath, document, outError, password);
        case WordDocumentFormat::LegacyDoc:
            outError = "Saving to the legacy .doc format is not supported. "
                       "Save as .docx instead.";
            return false;
        case WordDocumentFormat::LaTeX:
            outError = "Saving as LaTeX (.tex) is not supported. "
                       "Save as .docx, .odt or .md instead.";
            return false;
        default:
            outError = "Unsupported document extension for saving: " + filePath;
            return false;
    }
}

} // namespace UltraCanvas
