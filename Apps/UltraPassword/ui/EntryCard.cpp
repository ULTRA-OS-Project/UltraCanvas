// Apps/UltraPassword/ui/EntryCard.cpp
// Version: 0.4.0 - Show works in every language (it compared the button's text with the English word); every
//                  text goes through Tr; the captions' column fits the language
// Version: 0.3.0 - the colours follow the look
// Version: 0.2.0 - the interface texts go through Tr / TrF / TrN (UltraLocalisation); the colours and sizes are the theme's (Theme.h)
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "EntryCard.h"

#include "Theme.h"

#include "UltraCanvasButton.h"
#include "UltraCanvasLabel.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <ctime>

using namespace UltraCanvas;

namespace UltraPassword {

namespace {
const char* const kMask = "••••••••••••";

std::string FormatDate(int64_t seconds) {
    if (seconds <= 0) return {};
    std::time_t t = static_cast<std::time_t>(seconds);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
    return buf;
}

std::shared_ptr<UltraCanvasContainer> MakeRow(const std::string& id, float height) {
    auto row = CreateContainer(id, 0, 0, 0, height);
    row->layout.SetFlexRow()
               .SetFlexGap(Theme::kInnerGap)
               .SetFlexAlignItems(CSSLayout::AlignItems::Center);
    return row;
}

// "User name   value" — the caption in the form's first column, then a row of
// the value, which grows, and the buttons the caller adds to it.
std::shared_ptr<UltraCanvasLabel> AddField(const std::shared_ptr<UltraCanvasContainer>& form,
                                           const std::shared_ptr<UltraCanvasContainer>& row,
                                           const std::string& id, const std::string& caption,
                                           const std::string& value) {
    Theme::AddRow(form, id + ".cap", caption, row);
    auto val = Theme::MakeLine(id + ".val", value, Theme::kControlHeight, Theme::SizeBody(),
                               Theme::TextPrimary);
    val->layoutItem.SetFlexGrow(1);
    row->AddChild(val);
    return val;
}
} // namespace

std::shared_ptr<UltraCanvasContainer>
BuildEntryCard(const PasswordEntry& entry, const std::string& groupPath,
               bool highlighted, const EntryCardCallbacks& callbacks) {
    const std::string id = "card." + entry.id;
    const auto info = GetSignInMethodInfo(entry.method);

    auto card = CreateContainer(id, 0, 0, 0, 0);
    Theme::ApplyCard(card);
    if (highlighted) Theme::SetFrame(card, 2.0f, Theme::Accent, Theme::kCardRadius);
    card->SetPadding(12);
    // Keeps the right border inside the scroll pane's clip.
    card->SetMargin(0, 2, 0, 0);
    card->layout.SetFlexColumn()
                .SetFlexGap(4)
                .SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    card->size.height = CSSLayout::Dimension::Auto();
    card->layoutItem.SetFlexShrink(0);

    // ----- title + sign-in method + rating -----
    auto head = MakeRow(id + ".head", 26);
    auto title = Theme::MakeLine(id + ".title", entry.title, 26, Theme::SizeHeading(),
                                 Theme::TextPrimary, FontWeight::Bold);
    title->layoutItem.SetFlexGrow(1);
    head->AddChild(title);
    auto method = Theme::MakePill(id + ".method", info.shortName, Theme::Accent);
    method->SetTooltip(TrF("Sign-in: {0}", info.name));
    head->AddChild(method);
    auto rating = Theme::MakePill(id + ".level", SecurityLevelName(info.level),
                                  [level = info.level]() { return Theme::SecurityColor(level); });
    rating->SetTooltip(Tr("How well this sign-in method resists phishing and stolen passwords"));
    head->AddChild(rating);
    card->AddChild(head);

    auto form = CreateFormGrid(id + ".fields", 4, Theme::kInnerGap);
    card->AddChild(form);

    // ----- website -----
    if (!entry.url.empty()) {
        auto row = MakeRow(id + ".urlRow", Theme::kControlHeight);
        AddField(form, row, id + ".url", Tr("Website"), entry.url);
        if (callbacks.openWebsite) {
            auto open = Theme::MakeButton(id + ".open", Tr("Open"), 56);
            const std::string url = entry.url;
            open->onClick = [cb = callbacks.openWebsite, url]() { cb(url); };
            row->AddChild(open);
        }
    }

    // ----- user name -----
    if (!entry.username.empty()) {
        auto row = MakeRow(id + ".userRow", Theme::kControlHeight);
        AddField(form, row, id + ".user", Tr("User name"), entry.username);
        auto copy = Theme::MakeButton(id + ".copyUser", Tr("Copy"), 56);
        const std::string user = entry.username;
        copy->onClick = [cb = callbacks.copyUserName, user]() { if (cb) cb(user); };
        row->AddChild(copy);
    }

    // ----- password, masked -----
    if (info.usesPassword || !entry.password.empty()) {
        auto row = MakeRow(id + ".passRow", Theme::kControlHeight);
        auto value = AddField(form, row, id + ".pass", Tr("Password"),
                              entry.password.empty() ? Tr("(none stored)") : kMask);
        if (!entry.password.empty()) {
            auto show = Theme::MakeButton(id + ".show", Tr("Show"), 56);
            // Raw pointers: the label and the button live in this card, which
            // owns the callback (a shared_ptr here would be a cycle).
            show->onClick = [value = value.get(), button = show.get(),
                             cb = callbacks.passwordOf, entryId = entry.id, shown = false]() mutable {
                shown = !shown;
                if (shown) {
                    std::string pw = cb ? cb(entryId) : std::string();
                    value->SetText(pw);
                    WipeString(pw);
                    button->SetText(Tr("Hide"));
                } else {
                    value->SetText(kMask);
                    button->SetText(Tr("Show"));
                }
            };
            row->AddChild(show);
            auto copy = Theme::MakeButton(id + ".copyPass", Tr("Copy"), 56);
            copy->onClick = [cbPw = callbacks.passwordOf, cbCopy = callbacks.copyPassword,
                             entryId = entry.id]() {
                if (!cbPw || !cbCopy) return;
                std::string pw = cbPw(entryId);
                cbCopy(pw);
                WipeString(pw);
            };
            row->AddChild(copy);
        }
    }

    // ----- single sign-on provider -----
    if (entry.method == SignInMethod::SingleSignOn) {
        auto row = MakeRow(id + ".ssoRow", Theme::kControlHeight);
        AddField(form, row, id + ".sso", Tr("Signs in with"),
                 entry.ssoProvider.empty() ? Tr("(provider not recorded)") : entry.ssoProvider);
    }

    // ----- what the method means -----
    auto why = Theme::MakeLine(id + ".why", info.description, 30, Theme::SizeSmall(),
                               [level = info.level]() { return Theme::SecurityColor(level); });
    why->SetWrap(TextWrap::WrapWord);
    why->size.height = CSSLayout::Dimension::Auto();
    card->AddChild(why);

    if (!entry.notes.empty()) {
        auto notes = Theme::MakeLine(id + ".notes", entry.notes, 32, Theme::SizeSmall(),
                                     Theme::TextSecondary);
        notes->SetWrap(TextWrap::WrapWord);
        notes->size.height = CSSLayout::Dimension::Auto();
        card->AddChild(notes);
    }

    // ----- footer -----
    auto foot = MakeRow(id + ".foot", Theme::kControlHeight);
    std::string meta = groupPath.empty() ? Tr("Top level") : groupPath;
    const std::string changed = FormatDate(entry.modified);
    if (!changed.empty()) meta += "  ·  " + TrF("changed {0}", changed);
    auto metaLabel = Theme::MakeLine(id + ".meta", meta, Theme::kControlHeight,
                                     Theme::SizeSmall(), Theme::TextMuted);
    metaLabel->layoutItem.SetFlexGrow(1);
    foot->AddChild(metaLabel);
    auto edit = Theme::MakeButton(id + ".edit", Tr("Edit"), 56);
    edit->onClick = [cb = callbacks.edit, entryId = entry.id]() { if (cb) cb(entryId); };
    foot->AddChild(edit);
    auto del = Theme::MakeButton(id + ".delete", Tr("Delete"), 64);
    del->onClick = [cb = callbacks.remove, entryId = entry.id]() { if (cb) cb(entryId); };
    foot->AddChild(del);
    card->AddChild(foot);

    return card;
}

} // namespace UltraPassword
