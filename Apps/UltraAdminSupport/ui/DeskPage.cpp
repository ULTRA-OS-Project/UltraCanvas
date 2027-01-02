// Apps/UltraAdminSupport/ui/DeskPage.cpp
// Author: UltraCanvas Framework / ULTRA OS
#include "DeskPage.h"

#include "../../UltraFeedback/ui/FeedbackFiles.h"

#include "UltraCanvasFormLayout.h"
#include "UltraCanvasImageElement.h"
#include "UltraCanvasUtils.h"
#include "UltraCanvasUtilsUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <utility>

using namespace UltraCanvas;
using UltraAdmin::Field;
using UltraAdmin::FieldKind;

namespace UltraAdminSupport {

namespace {

constexpr float kPictureWidth = 200.0f;
constexpr float kPictureHeight = 130.0f;

// A text that is pressed, with the mouse or from the keyboard.
class PressedText : public UltraCanvasLabel {
public:
    using UltraCanvasLabel::UltraCanvasLabel;
    AccessibleRole GetAccessibleRole() const override { return AccessibleRole::Link; }
    bool AcceptsFocus() const override { return static_cast<bool>(onClick); }
    bool OnEvent(const UCEvent& event) override {
        if (event.type == UCEventType::KeyDown && onClick && IsFocused() && (event.virtualKey == UCKeys::Return || event.virtualKey == UCKeys::Space)) {
            onClick();
            return true;
        }
        return UltraCanvasLabel::OnEvent(event);
    }
    void Render(IRenderContext* ctx, const Rect2Df& dirty) override {
        UltraCanvasLabel::Render(ctx, dirty);
        if (!IsFocused()) return;
        const Rect2Df all = GetLocalBounds();
        ctx->SetStrokePaint(Ui::Roles().focus);
        ctx->SetStrokeWidth(1.0f);
        ctx->DrawRoundedRectangle(Rect2Dd(all.x + 0.5, all.y + 0.5, all.width - 1, all.height - 1), 3);
    }
};

// Its look is a link's; `go` runs after the click is over.
std::shared_ptr<UltraCanvasLabel> MakePressed(const std::string& id, const std::string& text, float size, std::function<void()> go) {
    auto label = std::make_shared<PressedText>(id, 0, 0, 0, size + 12.0f, text);
    label->SetFontSize(size);
    label->SetFollowTheme(true);
    label->SetWrap(TextWrap::WrapWordChar);
    label->size.height = CSSLayout::Dimension::Auto();
    label->layoutItem.SetFlexShrink(0);
    label->SetTextColor(Ui::Roles().accent);
    label->onClick = [go = std::move(go)]() {
        if (auto* app = UltraCanvasApplication::GetInstance()) app->PostToUIThread(go);
    };
    return label;
}

// The text of a cell; one that leads somewhere is pressed, and looks like it.
std::shared_ptr<UltraCanvasLabel> MakeCell(const std::string& id, const DeskCell& cell, const DeskView& view, float size, LabelVariant variant = LabelVariant::Body) {
    std::function<void()> go;
    if (!cell.open.kind.empty() && view.opens(cell.open)) go = [open = view.open, target = cell.open]() { open(target); };
    else if (OfTheWeb(cell.link)) go = [address = cell.link]() { OpenURL(address); };
    auto label = go ? MakePressed(id, CellText(cell), size, go) : Ui::MakeWrapped(id, CellText(cell), size, variant);
    label->SetWrap(TextWrap::WrapWordChar);   // an address or a number is read whole, in a narrow window too
    label->SetInsertHyphens(false);           // and as it is: a hyphen would be read as part of it
    if (OfTheWeb(cell.link)) label->SetTooltip(cell.link);
    return label;
}

// ----- the parts of a page -----
void AddFacts(const Container& box, const std::string& id, const DeskBlock& block, const DeskView& view) {
    auto facts = MakeFacts(id + "Facts");
    int n = 0;
    for (const auto& fact : block.facts) {
        const std::string row = id + "Fact" + std::to_string(n++);
        if (fact.second.Empty()) continue;
        AddFormRow(facts, Ui::MakeWrapped(row + "Caption", DeskText(fact.first), Ui::SizeSmall(), LabelVariant::Muted), MakeCell(row, fact.second, view, Ui::SizeSmall()));
    }
    box->AddChild(facts);
}

int LongestWord(const std::string& text) {
    int longest = 0;
    for (size_t from = 0; from < text.size();) {
        const size_t to = std::min(text.find(' ', from), text.size());
        longest = std::max(longest, utf8_length(text.substr(from, to - from)));
        from = to + 1;
    }
    return longest;
}

// Columns as wide as what is in them asks for, which share the room there is.
void AddTable(const Container& box, const std::string& id, const DeskBlock& block, const DeskView& view) {
    if (block.rows.empty()) {
        AddText(box, id + "Empty", block.empty.empty() ? Tr("Nothing here.") : DeskText(block.empty), LabelVariant::Muted);
        return;
    }
    const size_t columns = block.columns.size();
    std::vector<int> widths(columns, 6);
    std::vector<bool> numbers(columns, true);
    for (size_t c = 0; c < columns; ++c) {
        widths[c] = std::max(widths[c], LongestWord(DeskText(block.columns[c])) + 1);
        bool any = false;
        for (const auto& row : block.rows) {
            if (c >= row.size() || row[c].Empty()) continue;
            widths[c] = std::max(widths[c], std::min(utf8_length(CellText(row[c])), row[c].amount.empty() ? 36 : 18));
            any = true;
            if (row[c].amount.empty()) numbers[c] = false;
        }
        if (!any) numbers[c] = false;
    }
    auto grid = CreateContainer(id + "Table", 0, 0, 0, 0);
    grid->layout.SetGrid();
    std::vector<CSSLayout::GridTrackSize> tracks;
    for (const int width : widths) {
        CSSLayout::GridTrackSize track;
        track.kind = CSSLayout::GridTrackSizeKind::Fr;
        track.value = CSSLayout::Dimension::Fr(static_cast<float>(width));
        tracks.push_back(track);
    }
    grid->layout.SetGridColumns(std::move(tracks));
    grid->layout.SetGridGap(6.0f, 10.0f);
    grid->layout.SetGridAlignItems(CSSLayout::AlignItems::Start);
    grid->layout.SetGridJustifyItems(CSSLayout::JustifyItems::Stretch);
    grid->size.height = CSSLayout::Dimension::Auto();
    grid->layoutItem.SetFlexGrow(0).SetFlexShrink(0);
    DisableScrollbars(grid);
    for (size_t c = 0; c < columns; ++c) {
        auto head = Ui::MakeWrapped(id + "Head" + std::to_string(c), DeskText(block.columns[c]), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold);
        if (numbers[c]) head->SetAlignment(TextAlignment::Right);
        grid->AddChild(head);
    }
    int r = 0;
    for (const auto& row : block.rows) {
        for (size_t c = 0; c < columns; ++c) {
            auto label = MakeCell(id + "Cell" + std::to_string(r) + "-" + std::to_string(c), c < row.size() ? row[c] : DeskCell{}, view, Ui::SizeSmall());
            if (numbers[c]) label->SetAlignment(TextAlignment::Right);
            grid->AddChild(label);
        }
        ++r;
    }
    box->AddChild(grid);
    if (block.more > 0) AddText(box, id + "More", TrN("and {n} more", "and {n} more", block.more), LabelVariant::Muted);
}

// Each is fetched on its own and put in its place when it is there.
void AddPictures(const Container& box, const std::string& id, const DeskBlock& block, const DeskView& view) {
    auto row = CreateContainer(id + "Pictures", 0, 0, 0, 0);
    row->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    row->size.height = CSSLayout::Dimension::Auto();
    row->layoutItem.SetFlexShrink(0);
    DisableScrollbars(row);
    int n = 0;
    for (const auto& shown : block.pictures) {
        const std::string name = id + "Picture" + std::to_string(n++), title = CellText(shown.second);
        auto place = CreateContainer(name, 0, 0, kPictureWidth, 0);
        place->layout.SetFlexColumn().SetFlexGap(2).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        place->size.height = CSSLayout::Dimension::Auto();
        place->layoutItem.SetFlexShrink(0);
        DisableScrollbars(place);
        auto frame = CreateContainer(name + "Frame", 0, 0, 0, kPictureHeight);
        frame->layout.SetFlexColumn().SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
        frame->layoutItem.SetFlexShrink(0);
        frame->SetBorders(1, Ui::Roles().line, 4);
        frame->SetPadding(3);
        DisableScrollbars(frame);
        place->AddChild(frame);
        // Its name enlarges it as the picture does, for the keyboard.
        auto picked = std::make_shared<std::vector<uint8_t>>();
        const auto larger = [window = view.window, title, picked]() {
            if (!picked->empty()) UltraFeedback::Files::ShowPicture(window, title, *picked);
        };
        place->AddChild(MakePressed(name + "Name", title, Ui::SizeSmall(), larger));
        row->AddChild(place);
        view.async.Fetch([store = view.store, url = shown.first]() { return store.GetPicture(url); },
                       [frame = std::weak_ptr<UltraCanvasContainer>(frame), name, picked, larger](const Result<std::vector<uint8_t>>& got) {
                           const auto there = frame.lock();   // the page may be another one by now
                           if (!there) return;
                           if (!got) {
                               there->AddChild(Ui::MakeWrapped(name + "Failed", got.error.message, Ui::SizeSmall(), LabelVariant::Muted));
                               return;
                           }
                           *picked = got.Value();
                           auto picture = CreateImageFromMemory(name + "Shown", 0, 0, 0, 0, *picked);
                           picture->SetFitMode(ImageFitMode::ScaleDown);
                           picture->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
                           picture->SetMouseCursor(UCMouseCursor::Hand);
                           picture->SetTooltip(Tr("Show it larger"));
                           picture->onClick = larger;
                           there->AddChild(picture);
                       });
    }
    box->AddChild(row);
}

void AddFiles(const Container& box, const std::string& id, const DeskBlock& block, const DeskView& view) {
    int n = 0;
    for (const DeskFile& file : block.files) {
        std::string text = DeskText(file.title);
        if (!file.size.empty()) text = TrF("{0} ({1})", text, file.size);
        UltraFeedback::Files::FetchOne fetch;
        if (!file.path.empty()) fetch = [store = view.store, file]() { return store.GetDeskFile(file); };
        box->AddChild(UltraFeedback::Files::MakeFileRow(id + "File" + std::to_string(n++), view.window, view.async, text, file.name, fetch, view.notice,
                                                        file.logged ? Tr("Opening it is written to the audit log") : std::string()));
    }
}

} // namespace

// ===========================================================================
// What is read
// ===========================================================================
bool OfTheWeb(const std::string& address) { return address.rfind("https://", 0) == 0 || address.rfind("http://", 0) == 0; }

std::string CellText(const DeskCell& cell) {
    if (!cell.parts.empty()) {
        std::string all;
        for (const DeskCell& part : cell.parts) {
            const std::string text = CellText(part);
            if (!text.empty()) all += (all.empty() ? "" : " ") + text;
        }
        return all;
    }
    if (!cell.label.empty()) return DeskText(cell.label);
    if (!cell.text.empty()) return cell.text;
    if (!cell.at.empty()) return MomentText(cell.at);
    if (!cell.amount.empty()) return MoneyText(cell.amount, cell.currency);
    return cell.link;
}

BadgeVariant ToneVariant(const std::string& tone) {
    if (tone == "good") return BadgeVariant::Successful;
    if (tone == "bad") return BadgeVariant::Danger;
    if (tone == "wait") return BadgeVariant::Warning;
    if (tone == "info") return BadgeVariant::Info;
    return BadgeVariant::Neutral;
}

Container MakeBadges(const std::string& id, const std::vector<DeskBadge>& badges) {
    auto row = CreateContainer(id, 0, 0, 0, 0);
    row->layout.SetFlexRow().SetFlexWrap(CSSLayout::FlexWrap::Wrap).SetFlexGap(6).SetFlexAlignItems(CSSLayout::AlignItems::Center);
    row->size.width = CSSLayout::Dimension::Auto();
    row->size.height = CSSLayout::Dimension::Auto();
    row->layoutItem.SetFlexShrink(0);
    DisableScrollbars(row);
    int n = 0;
    for (const DeskBadge& badge : badges) row->AddChild(CreateBadge(id + std::to_string(n++), 0, 0, DeskText(badge.label), ToneVariant(badge.tone)));
    return row;
}

void AddBlocks(const Container& pane, const std::string& id, const std::vector<DeskBlock>& blocks, const DeskView& view) {
    int n = 0;
    for (const DeskBlock& block : blocks) {
        const std::string part = id + "Block" + std::to_string(n++);
        if (block.type == "history") {
            AddHistory(*pane, part, block.history);
            continue;
        }
        const bool nothing = (block.type == "facts" && block.facts.empty()) || (block.type == "pictures" && block.pictures.empty()) || (block.type == "files" && block.files.empty()) ||
                             (block.type == "notes" && block.lines.empty()) || (block.type == "text" && block.text.empty());
        if (nothing) continue;
        auto box = MakeBox(part, CellText(block.title));
        if (block.type == "facts") AddFacts(box, part, block, view);
        else if (block.type == "text") box->AddChild(Ui::MakeWrapped(part + "Text", block.text, Ui::SizeBody()));
        else if (block.type == "table") AddTable(box, part, block, view);
        else if (block.type == "pictures") AddPictures(box, part, block, view);
        else if (block.type == "files") AddFiles(box, part, block, view);
        else {
            // Lines to read before something is decided.
            if (block.tone == "bad") box->SetBorders(1, Ui::Roles().danger, 8);
            else if (block.tone == "wait") box->SetBorders(1, Ui::Roles().accent, 8);
            int line = 0;
            for (const DeskCell& cell : block.lines) box->AddChild(MakeCell(part + "Line" + std::to_string(line++), cell, view, Ui::SizeBody()));
        }
        pane->AddChild(box);
    }
}

// ===========================================================================
// What is asked for
// ===========================================================================
UltraAdmin::Action ActionOf(const DeskAct& act) {
    UltraAdmin::Action action;
    action.id = "suDeskAct";
    action.title = DeskText(act.name);
    action.button = action.title;
    action.intro = DeskText(act.intro);
    action.dangerous = act.tone == "danger";
    for (const DeskField& asked : act.fields) {
        Field field;
        field.name = asked.name;
        field.caption = DeskText(asked.label);
        field.hint = DeskText(asked.hint);
        field.text = asked.value;
        if (asked.required) field.missing = TrF("This is needed: {0}", field.caption);
        if (asked.kind == "lines") field.kind = FieldKind::Area;
        else if (asked.kind == "amount") field.text = NumberText(asked.value);
        else if (asked.kind == "day") field.kind = FieldKind::Day;
        else if (asked.kind == "time") field.kind = FieldKind::Moment;
        else if (asked.kind == "tick") {
            field.kind = FieldKind::Check;
            field.hint = std::exchange(field.caption, std::string());
        } else if (asked.kind == "choice") {
            field.kind = FieldKind::Choice;
            bool empty = false;
            for (const auto& option : asked.options) {
                field.choices.emplace_back(option.first, CellText(option.second));
                empty = empty || option.first.empty();
            }
            // Nothing is chosen for somebody who has to choose, or need not.
            if (!empty && asked.value.empty()) field.choices.insert(field.choices.begin(), {std::string(), asked.required ? Tr("Choose...") : std::string("–")});
        }
        action.fields.push_back(std::move(field));
    }
    if (act.code) action.fields.push_back(UltraAdmin::CodeField());
    return action;
}

std::map<std::string, std::string> FieldsOf(const DeskAct& act, const UltraAdmin::Values& values) {
    std::map<std::string, std::string> fields;
    for (const DeskField& asked : act.fields) {
        const auto at = values.find(asked.name);
        if (at == values.end()) continue;
        fields[asked.name] = asked.kind == "amount" ? NumberFrom(at->second) : at->second;
    }
    return fields;
}

} // namespace UltraAdminSupport
