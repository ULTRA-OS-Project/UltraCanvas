// Apps/UltraFeedback/ui/FeedbackFiles.cpp
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FeedbackFiles.h"

#include "UltraCanvasFileLoader.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasTextArea.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <system_error>

using namespace UltraCanvas;

namespace UltraFeedback {
namespace Files {

namespace {

std::string ExtensionOf(const std::string& name) {
    const auto dot = name.rfind('.');
    if (dot == std::string::npos) return {};
    std::string ext = name.substr(dot + 1);
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
}

bool OneOf(const std::string& ext, std::initializer_list<const char*> list) {
    for (const char* e : list)
        if (ext == e) return true;
    return false;
}

bool IsPicture(const std::string& name) {
    return OneOf(ExtensionOf(name), {"png", "jpg", "jpeg", "gif", "bmp", "webp"});
}

bool IsText(const std::string& name) {
    return OneOf(ExtensionOf(name), {"txt", "log", "md", "json", "xml", "csv", "ini", "conf", "cfg", "yaml", "yml", "diff", "patch"});
}

std::string SizeText(int64_t bytes) {
    return UltraLocalisation::FormatFileSize(static_cast<unsigned long long>(bytes < 0 ? 0 : bytes));
}

// A picture or a text, in a dialog. Nothing of the file runs: a picture is
// decoded and a text is shown as text.
void Show(UltraCanvasWindowBase* parent, const std::string& name, const std::vector<uint8_t>& bytes) {
    DialogConfig config;
    config.title = name;
    config.width = 860;
    config.height = 640;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    auto* dlg = dialog.get();
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(14);

    if (IsPicture(name)) {
        auto picture = CreateImageFromMemory("ffPicture", 0, 0, 0, 0, bytes);
        picture->SetFitMode(ImageFitMode::ScaleDown);
        picture->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        dialog->AddChild(picture);
    } else {
        auto text = std::make_shared<UltraCanvasTextArea>("ffText", 0, 0, 0, 0);
        text->SetShowLineNumbers(false);
        text->SetHighlightSyntax(false);
        text->SetText(std::string(bytes.begin(), bytes.end()));
        text->SetReadOnly(true);
        text->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        dialog->AddChild(text);
    }
    auto foot = Ui::MakeRow("ffFoot", Ui::kControlHeight + 4);
    foot->AddStretchSpacer(1);
    auto close = Ui::MakePill("ffClose", Tr("Close"), 90, ButtonVariant::Primary);
    close->onClick = [dlg]() { dlg->CloseDialog(DialogResult::OK); };
    foot->AddChild(close);
    dialog->AddChild(foot);
    dialog->SetFollowTheme(true);
    UltraCanvasDialogManager::ShowDialog(dialog, [](DialogResult) {}, parent);
}

} // namespace

void Pick(std::shared_ptr<bool> alive, std::function<void(std::vector<PickedFile>, const std::string& problem)> onPicked) {
    FileDialogOptions options;
    options.title = Tr("Attach files");
    options.registerAsRecent = false;
    UltraCanvasFileLoader::OpenMultipleFilesDialog(
        options, [alive = std::move(alive), onPicked = std::move(onPicked)](DialogResult result, const std::vector<std::string>& paths) {
            if (result != DialogResult::OK || paths.empty() || (alive && !*alive)) return;
            std::vector<PickedFile> files;
            std::string problem;
            auto refuse = [&problem](const std::string& text) { problem += (problem.empty() ? "" : "\n") + text; };
            for (const std::string& path : paths) {
                const std::filesystem::path file = PathFromUtf8(path);
                const std::string name = PathToUtf8(file.filename());
                std::error_code failed;
                const auto size = std::filesystem::file_size(file, failed);
                if (!failed && static_cast<int64_t>(size) > kMaxAttachmentBytes) {
                    refuse(TrF("{0} is larger than {1} and was left out.", name, SizeText(kMaxAttachmentBytes)));
                    continue;
                }
                // As it is on the disk: a compressed log stays compressed.
                FileBytesResult loaded = UltraCanvasFileLoader::LoadFile(path, false);
                if (!loaded.success) {
                    refuse(TrF("{0} could not be read.", name));
                    continue;
                }
                if (loaded.bytes.empty()) {
                    refuse(TrF("{0} is empty and was left out.", name));
                    continue;
                }
                files.push_back(PickedFile{name, std::move(loaded.bytes)});
            }
            onPicked(std::move(files), problem);
        });
}

std::string Names(const std::vector<PickedFile>& files) {
    std::string out;
    for (const PickedFile& file : files)
        out += (out.empty() ? "" : ", ") + TrF("{0} ({1})", file.name, SizeText(static_cast<int64_t>(file.bytes.size())));
    return out;
}

bool Showable(const std::string& name) {
    return IsPicture(name) || IsText(name);
}

std::shared_ptr<UltraCanvasContainer> MakeList(const std::string& id, UltraCanvasWindowBase* parent, Async& async,
                                               const std::vector<Attachment>& files, Fetch fetch,
                                               std::function<void(const std::string&)> notice) {
    auto list = Ui::MakeColumn(id, 4);
    for (const Attachment& file : files) {
        const std::string rowId = id + std::to_string(file.id);
        auto row = Ui::MakeRow(rowId);
        auto name = Ui::MakeLine(rowId + "Name", TrF("{0} ({1})", file.name, SizeText(file.size)), Ui::SizeBody());
        name->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        row->AddChild(name);
        if (file.readable && fetch) {
            if (Showable(file.name)) {
                auto open = Ui::MakePill(rowId + "Open", Tr("Open"), 70);
                open->SetTooltip(Tr("Show this file here"));
                open->onClick = [parent, &async, file, fetch, notice]() {
                    async.Run([file, fetch]() { return fetch(file); }, [parent, file, notice](const Result<std::vector<uint8_t>>& got) {
                        if (!got) {
                            if (notice) notice(got.error.message);
                            return;
                        }
                        Show(parent, file.name, got.Value());
                    });
                };
                row->AddChild(open);
            }
            auto save = Ui::MakePill(rowId + "Save", Tr("Save"), 70);
            save->SetTooltip(Tr("Save a copy of this file"));
            save->onClick = [&async, file, fetch, notice]() {
                FileDialogOptions options;
                options.title = Tr("Save the file");
                options.defaultFileName = file.name;
                options.registerAsRecent = false;
                // Named, for the dialog has a second form that reports a picture's size.
                std::function<void(DialogResult, const std::string&)> chosen =
                    [&async, file, fetch, notice](DialogResult result, const std::string& path) {
                        if (result != DialogResult::OK || path.empty()) return;
                        async.Run([file, fetch]() { return fetch(file); },
                                  [file, path, notice](const Result<std::vector<uint8_t>>& got) {
                                      std::string error;
                                      if (!got) error = got.error.message;
                                      else if (!UltraCanvasFileLoader::SaveFile(path, got.Value(), error) && error.empty())
                                          error = TrF("{0} could not be saved.", file.name);
                                      if (notice) notice(error.empty() ? TrF("Saved {0}", file.name) : error);
                                  });
                    };
                UltraCanvasFileLoader::SaveFileDialog(options, chosen);
            };
            row->AddChild(save);
        }
        list->AddChild(row);
    }
    return list;
}

} // namespace Files
} // namespace UltraFeedback
