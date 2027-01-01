// Apps/UltraNewsAdmin/ui/NewsAdminWindow.cpp
// Version: 0.4.1 - the corners are the theme's
// Version: 0.4.0 - a post's picture is any picture, drawing or 3D model (FileLoader's list); what the
//                  service does not take is sent as PNG or JPEG
// Version: 0.3.1
// Author: UltraCanvas Framework / ULTRA OS
#include "NewsAdminWindow.h"

#include "UltraCanvasAppLookChoice.h"
#include "UltraCanvasBadge.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasFormLayout.h"
#include "UltraCanvasModalDialog.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraCanvasUtils.h"   // OpenURL
#include "UltraLocalisation/UltraLocalisation.h"

#include <algorithm>
#include <ctime>

#ifndef ULTRANEWSADMIN_VERSION
#error "ULTRANEWSADMIN_VERSION is set by Apps/UltraNewsAdmin/CMakeLists.txt from Docs/UltraNewsAdmin/CHANGELOG.md"
#endif

using namespace UltraCanvas;
namespace Ui = UltraFeedback::Ui;

namespace UltraNewsAdmin {

namespace {
constexpr float kListWidth = 380.0f;
constexpr float kPreviewWidth = 330.0f;
// Where the sign-in dialog's help leads: the app's guide, *Signing in* - who
// may sign in, how an account becomes an operator, what each refusal means.
constexpr const char* kSignInHelpUrl =
    "https://github.com/ULTRA-OS-Project/UltraCanvas/blob/main/Docs/UltraNewsAdmin/README.md#signing-in";
// The width a picture has in the preview's page: the pane less its padding and the page's.
constexpr float kPreviewPictureWidth = kPreviewWidth - 34.0f;
constexpr float kThumbWidth = 96.0f, kThumbHeight = 54.0f;

// What is in a column that scrolls keeps its height: the column scrolls
// rather than squeezing a line of text away when there is more than fits.
void KeepHeights(UltraCanvasContainer& column) {
    for (const auto& child : column.GetChildren())
        if (child) child->layoutItem.SetFlexShrink(0);
}

std::string Trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

std::string ValueOf(const std::shared_ptr<UltraCanvasDropdown>& picker) {
    const DropdownItem* item = picker ? picker->GetSelectedItem() : nullptr;
    return item ? item->value : std::string();
}

std::shared_ptr<UltraCanvasDropdown> MakeFilter(const std::string& id) {
    auto filter = CreateDropdown(id, 0, 0, 0, Ui::kControlHeight);
    filter->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    return filter;
}

std::shared_ptr<UltraCanvasTextInput> MakeInput(const std::string& id, const std::string& text = {}) {
    auto input = CreateTextInput(id, 0, 0, 0, Ui::kControlHeight);
    input->SetText(text);
    return input;
}

// A category's colour in the desktop's widget (UltraDesktopWidgetBoard's
// NewsCategoryColor): the preview draws the small line above a title in it.
Color CategoryColor(const std::string& category) {
    if (category == "security") return Color(225, 60, 60);
    if (category == "release") return Color(64, 185, 110);
    if (category == "update") return Color(64, 156, 255);
    if (category == "event") return Color(170, 100, 220);
    return Ui::Roles().inkMuted;
}


std::string RoleLabel(const std::string& role) {
    if (role == "admin") return Tr("Administrator");
    if (role == "support") return Tr("Support");
    if (role == "reviewer") return Tr("Reviewer");
    if (role == "auditor") return Tr("Auditor");
    return role;
}

// "Release  ·  2026-12-16 11:00  ·  Rita"
std::string CardLine(const Post& post) {
    std::string line = CategoryLabel(post.category);
    if (!post.publishedAt.empty()) line += "  ·  " + LocalFieldOf(post.publishedAt);
    if (!post.author.empty()) line += "  ·  " + post.author;
    return line;
}

// ----- the sign-in -----
// An operator's email, password and second factor at the portal, the news
// service having the last word on the session. `onSignedIn` gets the
// settings with the session in them; they are not saved here.
void SignInDialog(UltraCanvasWindowBase* parent, const NewsAdminSettings& settings,
                  std::function<void(const NewsAdminSettings&)> onSignedIn) {
    DialogConfig config;
    config.title = Tr("Sign in to ULTRA OS News Admin");
    config.width = 560;
    config.height = 420;
    config.dialogType = DialogType::Custom;
    config.buttons = DialogButtons::NoButtons;
    config.showIcon = false;
    auto dialog = UltraCanvasDialogManager::CreateDialog(config);
    dialog->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    dialog->SetPadding(18);
    dialog->SetFollowTheme(true);
    auto* dlg = dialog.get();

    dialog->AddChild(Ui::MakeWrapped("nsIntro",
                                     Tr("Sign in with your operator account at the UltraStore portal. The role it has there decides "
                                        "what you may do here: an administrator and a reviewer write the news, everyone else reads it."),
                                     Ui::SizeBody(), LabelVariant::Muted));
    auto grid = CreateFormGrid("nsGrid");
    auto email = MakeInput("nsEmail", settings.email);
    email->SetInputType(TextInputType::Email);
    AddFormRow(grid, "nsEmailRow", Tr("Email"), email);
    auto password = MakeInput("nsPassword");
    password->SetInputType(TextInputType::Password);
    AddFormRow(grid, "nsPasswordRow", Tr("Password"), password);
    auto code = MakeInput("nsCode");
    code->SetPlaceholder(Tr("Only when the account has two-factor sign-in"));
    AddFormRow(grid, "nsCodeRow", Tr("Code"), code);
    auto url = MakeInput("nsUrl", settings.url);
    AddFormRow(grid, "nsUrlRow", Tr("News service"), url);
    auto signInUrl = MakeInput("nsSignInUrl", settings.signInUrl);
    AddFormRow(grid, "nsSignInUrlRow", Tr("Sign-in service"), signInUrl);
    dialog->AddChild(grid);

    auto error = Ui::MakeWrapped("nsError", "", Ui::SizeBody());
    error->SetTextColor(Ui::Roles().danger);
    dialog->AddChild(error);
    auto spacer = CreateContainer("nsSpace", 0, 0, 0, 0);
    spacer->layoutItem.SetFlexGrow(1);
    dialog->AddChild(spacer);

    auto buttons = Ui::MakeRow("nsButtons", Ui::kControlHeight + 4);
    auto help = Ui::MakePill("nsHelp", Tr("Help with signing in"), 170, ButtonVariant::Ghost);
    help->SetTextColors(Ui::Roles().accent, Ui::Roles().accentHover);   // the accent: it reads as a link
    help->SetTooltip(Tr("Opens the guide in your web browser: who may sign in and what to do when it is refused."));
    help->onClick = []() { OpenURL(kSignInHelpUrl); };
    buttons->AddChild(help);
    buttons->AddStretchSpacer(1);
    auto cancel = Ui::MakePill("nsCancel", Tr("Cancel"), 90);
    cancel->onClick = [dlg]() { dlg->CloseDialog(DialogResult::Cancel); };
    buttons->AddChild(cancel);
    auto go = Ui::MakePill("nsGo", Tr("Sign in"), 110, ButtonVariant::Primary);
    buttons->AddChild(go);
    dialog->AddChild(buttons);

    auto result = std::make_shared<NewsAdminSettings>(settings);
    UltraCanvasTextInput* emailIn = email.get();
    UltraCanvasTextInput* passwordIn = password.get();
    UltraCanvasTextInput* codeIn = code.get();
    UltraCanvasTextInput* urlIn = url.get();
    UltraCanvasTextInput* signInUrlIn = signInUrl.get();
    UltraCanvasLabel* errorOut = error.get();
    auto attempt = [dlg, result, emailIn, passwordIn, codeIn, urlIn, signInUrlIn, errorOut]() {
        NewsAdminSettings next = *result;
        next.url = Trimmed(urlIn->GetText());
        next.signInUrl = Trimmed(signInUrlIn->GetText());
        next.email = Trimmed(emailIn->GetText());
        if (next.url.empty() || next.signInUrl.empty()) {
            errorOut->SetText(Tr("Name the news service and the sign-in service."));
            return;
        }
        if (next.email.empty() || passwordIn->GetText().empty()) {
            errorOut->SetText(Tr("Enter the email and the password of your operator account."));
            return;
        }
        // The operator's session is the portal's, the one UltraFeedback Admin signs in with.
        const auto session = UltraFeedback::AdminClient::SignIn(next.signInUrl, next.email, passwordIn->GetText(), Trimmed(codeIn->GetText()));
        if (!session) {
            errorOut->SetText(session.error.code == "two_factor_required"
                                  ? Tr("This account has two-factor sign-in: enter the code from your authenticator.")
                                  : session.error.message);
            return;
        }
        next.token = session.Value().token;
        const auto me = NewsAdminClient(next.url, next.token).Me();
        if (!me) {
            errorOut->SetText(me.error.message);
            return;
        }
        *result = next;
        dlg->CloseDialog(DialogResult::OK);
    };
    go->onClick = attempt;
    password->onEnterPressed = [attempt](const std::string&) {
        attempt();
        return true;
    };
    code->onEnterPressed = [attempt](const std::string&) {
        attempt();
        return true;
    };
    UltraCanvasDialogManager::ShowDialog(
        dialog,
        [result, onSignedIn](DialogResult answer) {
            if (answer == DialogResult::OK && onSignedIn) onSignedIn(*result);
        },
        parent);
    dlg->SetFocusedElement(settings.email.empty() ? email.get() : password.get());
}
} // namespace

std::string CategoryLabel(const std::string& category) {
    if (category == "announcement") return Tr("Announcement");
    if (category == "release") return Tr("Release");
    if (category == "update") return Tr("Update");
    if (category == "security") return Tr("Security");
    if (category == "event") return Tr("Event");
    if (category == "community") return Tr("Community");
    return category;
}

std::string StateLabel(const std::string& state) {
    if (state == "draft") return Tr("Draft");
    if (state == "scheduled") return Tr("Scheduled");
    if (state == "live") return Tr("Live");
    if (state == "ended") return Tr("Ended");
    return state;
}

BadgeVariant StateVariant(const std::string& state) {
    if (state == "live") return BadgeVariant::Successful;
    if (state == "scheduled") return BadgeVariant::Info;
    if (state == "draft") return BadgeVariant::Warning;
    return BadgeVariant::Neutral;
}

NewsAdminWindow::NewsAdminWindow(UltraCanvasApplication& app, NewsAdminSettings settings)
    : app_(app), settings_(std::move(settings)), async_(app) {}

NewsAdminWindow::~NewsAdminWindow() {
    if (themeHandler_ >= 0) UltraCanvasTheme::RemoveChangeHandler(themeHandler_);
}

// ===========================================================================
// Building
// ===========================================================================
bool NewsAdminWindow::Create() {
    WindowConfig config;
    config.title = "ULTRA OS News Admin " ULTRANEWSADMIN_VERSION;
    config.width = 1460;
    config.height = 780;
    config.minWidth = 860;
    config.minHeight = 540;
    window_ = CreateWindow(config);
    if (!window_) return false;
    UltraCanvasWindow* window = window_.get();
    window->layout.SetFlexColumn().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    window->SetPadding(Ui::kPagePadding);

    window->AddChild(BuildTopBar());
    notice_ = Ui::MakeWrapped("naNotice", "", Ui::SizeBody());
    notice_->SetVisible(false);
    window->AddChild(notice_);

    auto body = CreateContainer("naBody", 0, 0, 0, 0);
    body->layout.SetFlexRow().SetFlexGap(Ui::kGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    body->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    body->AddChild(BuildListPane());
    editorPane_ = Ui::MakeScrollColumn("naEditor", Ui::kGap);
    body->AddChild(editorPane_);
    previewPane_ = Ui::MakeScrollColumn("naPreview", Ui::kInnerGap);
    previewPane_->layoutItem.SetFlexGrow(0).SetFlexShrink(0).SetFlexBasis(CSSLayout::Dimension::Px(kPreviewWidth));
    previewPane_->size.width = CSSLayout::Dimension::Px(kPreviewWidth);
    body->AddChild(previewPane_);
    window->AddChild(body);

    window->onWindowClosing = [this]() {
        app_.RequestExit();
        return true;
    };
    themeHandler_ = UltraCanvasTheme::AddChangeHandler([this](const UltraCanvasTheme&) {
        app_.PostToUIThread([this]() {
            ShowPosts(posts_);
            RedrawEditor();
        });
    });

    UpdateAccount();
    ShowEmpty(Tr("Sign in to write the news."));
    if (SignedIn()) Connect();
    else app_.PostToUIThread([this]() { OpenSignIn(); });
    return true;
}

void NewsAdminWindow::Show() {
    if (window_) window_->Show();
}

std::shared_ptr<UltraCanvasContainer> NewsAdminWindow::BuildTopBar() {
    auto bar = Ui::MakeRow("naTop", Ui::kControlHeight + 6);
    auto title = Ui::MakeLine("naTitle", "ULTRA OS News Admin", Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold);
    title->size.width = CSSLayout::Dimension::Auto();
    CSSLayout::BoxConstraints limits = title->boxConstraints.value_or(CSSLayout::BoxConstraints{});
    limits.minWidth = CSSLayout::Dimension::Px(kListWidth - 120);
    title->boxConstraints = limits;
    title->layoutItem.SetFlexShrink(0);
    bar->AddChild(title);

    search_ = CreateTextInput("naSearch", 0, 0, 0, Ui::kControlHeight);
    search_->SetPlaceholder(Tr("Search the posts, the drafts too"));
    search_->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    search_->onEnterPressed = [this](const std::string& text) {
        filter_.query = Trimmed(text);
        Reload();
        return true;
    };
    search_->onCleared = [this]() {
        filter_.query.clear();
        Reload();
    };
    bar->AddChild(search_);

    newPost_ = Ui::MakePill("naNew", Tr("New post"), 100, ButtonVariant::Primary);
    newPost_->onClick = [this]() { NewPost(); };
    bar->AddChild(newPost_);

    previewToggle_ = Ui::MakePill("naPreviewToggle", Tr("Preview"), 90, ButtonVariant::Selected);
    previewToggle_->SetTooltip(Tr("Shows the post beside the editor as the desktop's widget and the news page show it"));
    previewToggle_->onClick = [this]() { SetPreviewShown(!previewShown_); };
    bar->AddChild(previewToggle_);

    auto refresh = Ui::MakePill("naRefresh", Tr("Refresh"), 90);
    refresh->onClick = [this]() {
        Reload();
        if (selected_ > 0) Select(selected_);
    };
    bar->AddChild(refresh);

    auto look = Ui::MakePill("naTheme", AppLookCaption(), 80);
    look->SetTooltip(AppLookNote());
    look->onClick = [this]() { ShowAppLookDialog(window_.get()); };
    bar->AddChild(look);

    account_ = Ui::MakePill("naAccount", Tr("Sign in"), 110);
    account_->onClick = [this]() {
        if (SignedIn()) SignOut();
        else OpenSignIn();
    };
    bar->AddChild(account_);
    return bar;
}

std::shared_ptr<UltraCanvasContainer> NewsAdminWindow::BuildListPane() {
    auto left = CreateContainer("naListSide", 0, 0, kListWidth, 0);
    left->layout.SetFlexColumn().SetFlexGap(Ui::kInnerGap).SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    left->layoutItem.SetFlexShrink(0);

    stateFilter_ = MakeFilter("naState");
    stateFilter_->AddItem(Tr("Every state"), "");
    for (const std::string& state : States()) stateFilter_->AddItem(StateLabel(state), state);
    stateFilter_->SetSelectedIndex(0, false);
    categoryFilter_ = MakeFilter("naCategory");
    categoryFilter_->AddItem(Tr("Every category"), "");
    for (const std::string& category : Categories()) categoryFilter_->AddItem(CategoryLabel(category), category);
    categoryFilter_->SetSelectedIndex(0, false);
    auto reload = [this](int, const DropdownItem&) {
        filter_.state = ValueOf(stateFilter_);
        filter_.category = ValueOf(categoryFilter_);
        Reload();
    };
    stateFilter_->onSelectionChanged = reload;
    categoryFilter_->onSelectionChanged = reload;
    auto filters = Ui::MakeRow("naFilters");
    filters->AddChild(stateFilter_);
    filters->AddChild(categoryFilter_);
    left->AddChild(filters);

    listInfo_ = Ui::MakeWrapped("naListInfo", "", Ui::SizeSmall(), LabelVariant::Muted);
    left->AddChild(listInfo_);
    list_ = Ui::MakeScrollColumn("naList");
    left->AddChild(list_);
    left->AddChild(Ui::MakeWrapped("naHint",
                                   Tr("The desktop's ULTRA OS News widget, the news page and its feed show the live posts, pinned ones first. "
                                      "A desktop reads them again every half hour or so."),
                                   Ui::SizeSmall(), LabelVariant::Faint));
    return left;
}

// ===========================================================================
// Showing
// ===========================================================================
void NewsAdminWindow::SetNotice(const std::string& text) {
    notice_->SetText(text);
    notice_->SetVisible(!text.empty());
}

void NewsAdminWindow::UpdateAccount() {
    newPost_->SetDisabled(!SignedIn() || !staff_.mayWrite);
    if (!SignedIn()) {
        account_->SetText(Tr("Sign in"));
        account_->SetTooltip(Tr("Sign in with your operator account"));
        return;
    }
    account_->SetText(staff_.name.empty() ? Tr("Sign out") : TrF("{0} · sign out", staff_.name));
    account_->SetTooltip(staff_.role.empty() ? Tr("Signed in")
                                             : TrF("Signed in as {0}, {1}. Click to sign out: the session ends everywhere.", staff_.name,
                                                   RoleLabel(staff_.role)));
}

void NewsAdminWindow::Reload() {
    if (!SignedIn()) return;
    const int turn = ++listTurn_;
    listInfo_->SetText(Tr("Loading…"));
    async_.Run([service = Service(), filter = filter_]() { return service.Posts(filter); },
               [this, turn](const Result<std::vector<Post>>& posts) {
                   if (turn != listTurn_) return;
                   if (!posts) {
                       listInfo_->SetText("");
                       Failed(posts.error);
                       return;
                   }
                   ShowPosts(posts.Value());
               });
}

void NewsAdminWindow::ShowPosts(const std::vector<Post>& posts) {
    posts_ = posts;
    list_->ClearChildren();
    cards_.clear();
    for (const Post& post : posts_) {
        const std::string id = "naPost" + std::to_string(post.id);
        auto card = CreateCard(id, post.title, CardLine(post));
        card->layoutItem.SetFlexShrink(0);
        Ui::QuietCard(card);
        auto marks = Ui::MakeRow(id + ".marks", 22);
        marks->size.width = CSSLayout::Dimension::Auto();
        if (post.pinned) marks->AddChild(CreateBadge(id + ".pinned", 0, 0, Tr("Pinned"), BadgeVariant::Primary));
        marks->AddChild(CreateBadge(id + ".state", 0, 0, StateLabel(post.state), StateVariant(post.state)));
        Ui::SetCardBadge(card, marks);
        card->onClick = [this, number = post.id]() { Select(number); };
        card->SetSelected(post.id == selected_);
        cards_.emplace_back(post.id, card.get());
        list_->AddChild(card);
    }
    if (!SignedIn()) listInfo_->SetText("");
    else if (posts_.empty()) listInfo_->SetText(filter_.state.empty() && filter_.category.empty() && filter_.query.empty()
                                                    ? Tr("No post yet: New post writes the first.")
                                                    : Tr("Nothing matches."));
    else listInfo_->SetText(TrN("{n} post", "{n} posts", static_cast<long long>(posts_.size())));
    // The first post opens when nothing is being written yet.
    if (!editorOpen_ && selected_ == 0 && !posts_.empty()) Select(posts_.front().id);
    else if (!editorOpen_ && posts_.empty()) ShowEmpty(staff_.mayWrite ? Tr("New post writes the first post.") : "");
}

void NewsAdminWindow::Select(int64_t id) {
    selected_ = id;
    for (const auto& card : cards_) card.second->SetSelected(card.first == id);
    const int turn = ++detailTurn_;
    async_.Run([service = Service(), id]() { return service.Get(id); },
               [this, turn](const Result<Post>& post) {
                   if (turn != detailTurn_) return;
                   if (!post) Failed(post.error);
                   else ShowEditor(post.Value());
               });
}

void NewsAdminWindow::ShowEmpty(const std::string& text) {
    editorOpen_ = false;
    editing_ = Post{};
    title_.reset(); slug_.reset(); summary_.reset(); link_.reset(); publishedAt_.reset(); expiresAt_.reset();
    category_.reset(); body_.reset(); pinned_.reset(); picturesBox_.reset();
    editorPane_->ClearChildren();
    if (!text.empty()) editorPane_->AddChild(Ui::MakeWrapped("naEmpty", text, Ui::SizeBody(), LabelVariant::Muted));
    ShowPreview();
}

// The post by value: ShowEmpty() empties editing_, and a reference to it - the
// post redrawn is the one being edited - would be emptied with it.
void NewsAdminWindow::ShowEditor(Post post) {
    ShowEmpty("");
    editorOpen_ = true;
    editing_ = post;
    auto& pane = *editorPane_;
    const bool write = staff_.mayWrite;
    const bool isNew = post.id == 0;

    pane.AddChild(Ui::MakeWrapped("naeHead", isNew ? Tr("A new post") : post.title, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
    if (!isNew) {
        auto marks = Ui::MakeRow("naeMarks", 24);
        marks->AddChild(CreateBadge("naeState", 0, 0, StateLabel(post.state), StateVariant(post.state)));
        marks->AddChild(CreateBadge("naeCategory", 0, 0, CategoryLabel(post.category), post.category == "security" ? BadgeVariant::Danger
                                                                                                                  : BadgeVariant::Neutral));
        if (post.pinned) marks->AddChild(CreateBadge("naePinned", 0, 0, Tr("Pinned"), BadgeVariant::Primary));
        marks->AddStretchSpacer(1);
        pane.AddChild(marks);
        std::string origin = post.author.empty() ? std::string() : TrF("Written by {0}", post.author);
        if (!post.updated.empty()) origin += (origin.empty() ? "" : "  ·  ") + TrF("last changed {0}", LocalFieldOf(post.updated));
        if (!origin.empty()) pane.AddChild(Ui::MakeWrapped("naeOrigin", origin, Ui::SizeSmall(), LabelVariant::Muted));
    }

    auto grid = CreateFormGrid("naeGrid");
    title_ = MakeInput("naeTitle", post.title);
    title_->SetPlaceholder(Tr("What the widget shows in bold"));
    AddFormRow(grid, "naeTitleRow", Tr("Title"), title_);
    slug_ = MakeInput("naeSlug", post.slug);
    slug_->SetPlaceholder(Tr("Made from the title when left empty"));
    if (post.Readable()) {
        slug_->SetReadOnly(true);
        slug_->SetTooltip(Tr("Published: the address stays as it is, the desktops and feed readers link to it."));
    }
    AddFormRow(grid, "naeSlugRow", Tr("Address"), slug_);
    category_ = CreateDropdown("naeCategoryPick", 0, 0, 0, Ui::kControlHeight);
    for (size_t i = 0; i < Categories().size(); ++i) {
        category_->AddItem(CategoryLabel(Categories()[i]), Categories()[i]);
        if (Categories()[i] == post.category) category_->SetSelectedIndex(static_cast<int>(i), false);
    }
    if (category_->GetSelectedIndex() < 0) category_->SetSelectedIndex(0, false);
    AddFormRow(grid, "naeCategoryRow", Tr("Category"), category_);
    summary_ = MakeInput("naeSummary", post.summary);
    summary_->SetPlaceholder(Tr("One or two sentences: what the widget and the lists show under the title"));
    AddFormRow(grid, "naeSummaryRow", Tr("Summary"), summary_);
    link_ = MakeInput("naeLink", post.link);
    link_->SetPlaceholder(Tr("Where Read more leads instead of the post's own page - release notes, an event's site"));
    AddFormRow(grid, "naeLinkRow", Tr("Read more at"), link_);
    publishedAt_ = MakeInput("naePublished", LocalFieldOf(post.publishedAt));
    publishedAt_->SetPlaceholder(Tr("Empty: a draft. YYYY-MM-DD HH:MM, your time; a time to come schedules it"));
    AddFormRow(grid, "naePublishedRow", Tr("Published from"), publishedAt_);
    expiresAt_ = MakeInput("naeExpires", LocalFieldOf(post.expiresAt));
    expiresAt_->SetPlaceholder(Tr("Empty: never. Off the lists from then on, its page stays"));
    AddFormRow(grid, "naeExpiresRow", Tr("Off the lists from"), expiresAt_);
    pinned_ = UltraCanvasCheckbox::CreateCheckbox("naePinnedPick", 0, 0, 0, Ui::kControlHeight,
                                                  Tr("Pinned: first in every list while it is live"), post.pinned);
    AddFormWideRow(grid, pinned_);
    pane.AddChild(grid);

    pane.AddChild(Ui::MakeLine("naePicturesCaption", Tr("Pictures"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
    picturesBox_ = Ui::MakeColumn("naePictures", 6);
    pane.AddChild(picturesBox_);
    ShowPictures();

    pane.AddChild(Ui::MakeLine("naeBodyCaption", Tr("The post"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
    body_ = std::make_shared<UltraCanvasTextArea>("naeBody", 0, 0, 0, 210);
    body_->SetWordWrap(true);
    body_->SetShowLineNumbers(false);
    body_->SetHighlightSyntax(false);
    body_->SetText(post.body, false);
    body_->SetPlaceholder(Tr("The whole post, as plain text; an empty line starts a paragraph"));
    body_->layoutItem.SetFlexShrink(0);
    pane.AddChild(body_);

    for (UltraCanvasUIElement* control : {static_cast<UltraCanvasUIElement*>(title_.get()), static_cast<UltraCanvasUIElement*>(slug_.get()),
                                          static_cast<UltraCanvasUIElement*>(category_.get()), static_cast<UltraCanvasUIElement*>(summary_.get()),
                                          static_cast<UltraCanvasUIElement*>(link_.get()), static_cast<UltraCanvasUIElement*>(publishedAt_.get()),
                                          static_cast<UltraCanvasUIElement*>(expiresAt_.get()), static_cast<UltraCanvasUIElement*>(pinned_.get())})
        control->SetDisabled(!write);
    body_->SetReadOnly(!write);

    auto buttons = Ui::MakeRow("naeButtons", Ui::kControlHeight + 4);
    if (write) {
        auto save = Ui::MakePill("naeSave", Tr("Save"), 90);
        save->SetTooltip(Tr("Keeps the post as the fields say: a draft, scheduled or published"));
        save->onClick = [this]() { SaveEditor(false); };
        buttons->AddChild(save);
        if (!post.Readable()) {
            auto publish = Ui::MakePill("naePublish", Tr("Save and publish now"), 150, ButtonVariant::Primary);
            publish->onClick = [this]() { SaveEditor(true); };
            buttons->AddChild(publish);
        } else {
            auto withdraw = Ui::MakePill("naeWithdraw", Tr("Withdraw"), 100);
            withdraw->SetTooltip(Tr("Takes the post off the widget, the lists and its page: a draft again"));
            withdraw->onClick = [this]() { Withdraw(); };
            buttons->AddChild(withdraw);
        }
    }
    buttons->AddStretchSpacer(1);
    if (!post.url.empty() && post.Readable()) {
        auto open = Ui::MakePill("naeOpen", Tr("Open on the web"), 120);
        open->onClick = [url = post.url]() { OpenURL(url); };
        buttons->AddChild(open);
    }
    if (write && !isNew) {
        auto remove = Ui::MakePill("naeDelete", Tr("Delete"), 90);
        remove->onClick = [this]() { DeletePost(); };
        buttons->AddChild(remove);
    }
    pane.AddChild(buttons);
    if (!write)
        pane.AddChild(Ui::MakeWrapped("naeReadOnly", TrF("Your role, {0}, reads the news and does not change it.", RoleLabel(staff_.role)),
                                      Ui::SizeSmall(), LabelVariant::Muted));

    // Whatever changes in the fields shows in the preview.
    auto changed = [this](const std::string&) { PreviewSoon(); };
    for (const auto& input : {title_, summary_, link_, publishedAt_, expiresAt_}) input->onTextChanged = changed;
    body_->SetOnTextChanged(changed);
    category_->onSelectionChanged = [this](int, const DropdownItem&) { PreviewSoon(); };
    pinned_->onStateChanged = [this](CheckedState, CheckedState) { PreviewSoon(); };
    KeepHeights(pane);
    ShowPreview();
}

// The same post drawn again in new colours. What is typed and not saved yet
// goes back into the fields as it was, a time still being written too.
void NewsAdminWindow::RedrawEditor() {
    if (!editorOpen_ || !title_) return;
    window_->ClearFocus();   // a caption being written is saved when its field is left
    const std::string title = title_->GetText(), slug = slug_->GetText(), summary = summary_->GetText(), link = link_->GetText();
    const std::string published = publishedAt_->GetText(), expires = expiresAt_->GetText(), body = body_->GetText();
    const int category = category_->GetSelectedIndex();
    const bool pinned = pinned_->IsChecked();
    ShowEditor(editing_);
    title_->SetText(title);
    slug_->SetText(slug);
    summary_->SetText(summary);
    link_->SetText(link);
    publishedAt_->SetText(published);
    expiresAt_->SetText(expires);
    body_->SetText(body, false);
    category_->SetSelectedIndex(category, false);
    pinned_->SetChecked(pinned);
    PreviewSoon();
}

// ===========================================================================
// The preview
// ===========================================================================
void NewsAdminWindow::SetPreviewShown(bool shown) {
    previewShown_ = shown;
    previewToggle_->SetThemeVariant(shown ? ButtonVariant::Selected : ButtonVariant::Standard);
    previewPane_->SetVisible(shown);
    ShowPreview();
}

void NewsAdminWindow::PreviewSoon() {
    if (previewPending_) return;
    previewPending_ = true;
    app_.PostToUIThread([this]() {
        previewPending_ = false;
        ShowPreview();
    });
}

void NewsAdminWindow::ShowPreview() {
    if (!previewPane_) return;
    previewPane_->ClearChildren();
    if (!previewShown_ || !editorOpen_ || !title_) return;
    const ThemeRoles& roles = Ui::Roles();
    auto& pane = *previewPane_;

    // The fields as they are now; a time not yet complete is no time.
    Post post = editing_;
    post.title = Trimmed(title_->GetText());
    post.summary = Trimmed(summary_->GetText());
    post.link = Trimmed(link_->GetText());
    post.category = ValueOf(category_);
    post.pinned = pinned_->IsChecked();
    post.body = body_->GetText();
    const std::optional<std::string> published = IsoOfLocalField(publishedAt_->GetText());
    const std::optional<std::string> expires = IsoOfLocalField(expiresAt_->GetText());
    const std::time_t now = std::time(nullptr);
    const std::optional<std::time_t> from = published && !published->empty() ? ParseIsoUtc(*published) : std::nullopt;
    const std::optional<std::time_t> until = expires && !expires->empty() ? ParseIsoUtc(*expires) : std::nullopt;
    // The day the widget writes: the day it is published, today when that is still to be chosen.
    const std::string day = (from ? FormatIsoUtc(*from) : FormatIsoUtc(now)).substr(0, 10);
    const std::string title = post.title.empty() ? Tr("(no title yet)") : post.title;

    pane.AddChild(Ui::MakeLine("napHead", Tr("Preview"), Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    std::string where;
    if (!from) where = Tr("A draft: no desktop shows it until it is published.");
    else if (*from > now) where = TrF("Scheduled: the desktops show it from {0}.", LocalFieldOf(*published));
    else if (until && *until <= now) where = TrF("Ended: off the lists since {0}; its page stays.", LocalFieldOf(*expires));
    if (!where.empty()) pane.AddChild(Ui::MakeWrapped("napWhere", where, Ui::SizeSmall(), LabelVariant::Muted));

    // ----- the desktop's widget: the card with this post first -----
    pane.AddChild(Ui::MakeLine("napDesktopCaption", Tr("On the desktop"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
    auto widget = Ui::MakeColumn("napWidget", 4);
    widget->SetBackgroundColor(roles.panel);
    widget->SetBorders(1, roles.line, ThemeRadius::Surface);
    widget->SetPadding(10);
    widget->AddChild(Ui::MakeLine("napWidgetTitle", "ULTRA OS News", Ui::SizeBody(), LabelVariant::Body, FontWeight::Bold));
    widget->AddChild(Ui::MakeLine("napWidgetFrom", Tr("From the ULTRA OS team"), Ui::SizeSmall(), LabelVariant::Muted));
    std::string tag = CategoryLabel(post.category) + "  ·  " + day;
    if (post.pinned) tag = Tr("Pinned") + "  ·  " + tag;
    auto meta = Ui::MakeLine("napWidgetMeta", tag, 8.5f);
    meta->SetTextColor(CategoryColor(post.category));
    widget->AddChild(meta);
    auto headline = Ui::MakeWrapped("napWidgetHeadline", title, 10.5f);
    headline->SetTextColor(roles.accent);
    headline->SetTooltip(post.summary);
    const Picture* cover = PictureById(post.cover);
    if (post.pinned && cover) {
        // A pinned post with a cover: the widget shows it small beside the title.
        auto row = Ui::MakeRow("napWidgetRow", 44);
        row->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start);
        row->AddChild(PictureView("napWidgetThumb", *cover, cover->widgetUrl, 44, 44));
        headline->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        row->AddChild(headline);
        widget->AddChild(row);
    } else {
        widget->AddChild(headline);
    }
    pane.AddChild(widget);
    pane.AddChild(Ui::MakeWrapped("napWidgetNote", Tr("Pointing at the title shows the summary; a click opens Read more."), Ui::SizeSmall(),
                                  LabelVariant::Faint));

    // ----- the news page -----
    pane.AddChild(Ui::MakeLine("napPageCaption", Tr("On the news page"), Ui::SizeSmall(), LabelVariant::Muted, FontWeight::Bold));
    auto page = Ui::MakeColumn("napPage", 8);
    page->SetBackgroundColor(roles.well);
    page->SetBorders(1, roles.line, ThemeRadius::Surface);
    page->SetPadding(12);
    std::string line = CategoryLabel(post.category) + "  ·  " + day;
    if (post.pinned) line = Tr("Pinned") + "  ·  " + line;
    auto pageMeta = Ui::MakeLine("napPageMeta", line, Ui::SizeSmall());
    pageMeta->SetTextColor(CategoryColor(post.category));
    page->AddChild(pageMeta);
    page->AddChild(Ui::MakeWrapped("napPageTitle", title, Ui::SizeHeading(), LabelVariant::Heading, FontWeight::Bold));
    if (cover) page->AddChild(PictureView("napPageCover", *cover, cover->thumb, kPreviewPictureWidth));
    if (!post.summary.empty()) page->AddChild(Ui::MakeWrapped("napPageSummary", post.summary, Ui::SizeBody(), LabelVariant::Muted));
    const std::vector<TextBlock> blocks = BlocksOf(post.body);
    for (size_t i = 0; i < blocks.size(); ++i) {
        const std::string id = "napPageBlock" + std::to_string(i);
        if (!blocks[i].picture) {
            page->AddChild(Ui::MakeWrapped(id, blocks[i].text, Ui::SizeBody()));
            continue;
        }
        const Picture* picture = PictureById(blocks[i].pictureId);
        if (!picture) {
            page->AddChild(Ui::MakeWrapped(id, TrF("This post has no picture {0}: the page leaves the line out.", blocks[i].pictureId),
                                           Ui::SizeSmall(), LabelVariant::Faint));
            continue;
        }
        page->AddChild(PictureView(id, *picture, picture->thumb, kPreviewPictureWidth));
        const std::string caption = blocks[i].caption.empty() ? picture->caption : blocks[i].caption;
        if (!caption.empty()) page->AddChild(Ui::MakeWrapped(id + ".caption", caption, Ui::SizeSmall(), LabelVariant::Muted));
    }
    if (!post.link.empty()) {
        auto more = Ui::MakeWrapped("napPageMore", Tr("Read more") + "  →  " + post.link, Ui::SizeSmall());
        more->SetTextColor(roles.accent);
        page->AddChild(more);
    }
    if (!post.author.empty())
        page->AddChild(Ui::MakeLine("napPageAuthor", TrF("Written by {0}", post.author), Ui::SizeSmall(), LabelVariant::Faint));
    pane.AddChild(page);
    KeepHeights(*widget);
    KeepHeights(*page);
    KeepHeights(pane);
}

// ===========================================================================
// Acting
// ===========================================================================
void NewsAdminWindow::Failed(const Error& error) {
    SetNotice(error.message);
    if (error.status == 401 && SignedIn()) {
        // The session is over (an operator's lasts some hours): sign in again.
        settings_.token.clear();
        staff_ = NewsStaff{};
        UpdateAccount();
        app_.PostToUIThread([this]() { OpenSignIn(); });
    }
}

void NewsAdminWindow::OpenSignIn() {
    SignInDialog(window_.get(), settings_, [this](const NewsAdminSettings& signedIn) {
        settings_ = signedIn;
        settings_.Save();
        SetNotice("");
        Connect();
    });
}

void NewsAdminWindow::SignOut() {
    async_.Run([signInUrl = settings_.signInUrl, token = settings_.token]() { return UltraFeedback::AdminClient::SignOut(signInUrl, token); },
               [this](const Result<bool>& ended) {
                   if (SignedIn()) return;
                   if (!ended)
                       SetNotice(TrF("Signed out on this machine. The session could not be ended at the sign-in service ({0}); "
                                     "it ends there with its hours.", ended.error.message));
                   else if (ended.Value())
                       SetNotice(Tr("Signed out. The session is ended at the sign-in service too."));
               });
    settings_.token.clear();
    settings_.Save();
    staff_ = NewsStaff{};
    selected_ = 0;
    ++listTurn_;
    ++detailTurn_;
    ShowPosts({});
    ShowEmpty(Tr("Sign in to write the news."));
    UpdateAccount();
    SetNotice(Tr("Signed out on this machine."));
}

void NewsAdminWindow::Connect() {
    async_.Run([service = Service()]() { return service.Me(); },
               [this](const Result<NewsStaff>& me) {
                   if (!me) {
                       Failed(me.error);
                       return;
                   }
                   staff_ = me.Value();
                   UpdateAccount();
                   ShowEmpty("");
                   Reload();
               });
}

void NewsAdminWindow::NewPost() {
    if (!SignedIn() || !staff_.mayWrite) return;
    selected_ = 0;
    ++detailTurn_;
    for (const auto& card : cards_) card.second->SetSelected(false);
    SetNotice("");
    ShowEditor(Post{});
    if (title_) window_->SetFocusedElement(title_.get());
}

std::optional<Post> NewsAdminWindow::FromEditor() {
    Post post = editing_;
    post.title = Trimmed(title_->GetText());
    post.slug = Trimmed(slug_->GetText());
    post.category = ValueOf(category_);
    post.summary = Trimmed(summary_->GetText());
    post.link = Trimmed(link_->GetText());
    post.body = body_->GetText();
    post.pinned = pinned_->IsChecked();
    const std::optional<std::string> published = IsoOfLocalField(publishedAt_->GetText());
    const std::optional<std::string> expires = IsoOfLocalField(expiresAt_->GetText());
    if (!published || !expires) {
        SetNotice(Tr("A time is written YYYY-MM-DD HH:MM, such as 2026-12-24 09:00, in your own time."));
        return std::nullopt;
    }
    post.publishedAt = *published;
    post.expiresAt = *expires;
    if (post.title.empty() || post.summary.empty()) {
        SetNotice(Tr("A post needs a title and a summary."));
        return std::nullopt;
    }
    return post;
}

void NewsAdminWindow::SaveEditor(bool publishNow) {
    if (!editorOpen_ || !title_) return;
    const std::optional<Post> post = FromEditor();
    if (!post) return;
    async_.Run([service = Service(), post = *post, publishNow]() { return service.Save(post, publishNow); },
               [this, publishNow](const Result<Post>& saved) { Answered(saved, publishNow ? Tr("Published.") : Tr("Saved.")); });
}

void NewsAdminWindow::Withdraw() {
    if (editing_.id == 0) return;
    async_.Run([service = Service(), id = editing_.id]() { return service.Unpublish(id); },
               [this](const Result<Post>& post) { Answered(post, Tr("Withdrawn: a draft again.")); });
}

void NewsAdminWindow::DeletePost() {
    if (editing_.id == 0) return;
    const int64_t id = editing_.id;
    UltraCanvasDialogManager::ShowConfirmation(
        TrF("Delete \"{0}\"? It goes from the widget, the lists and its address, and cannot be brought back.", editing_.title),
        Tr("Delete the post"),
        [this, id](bool confirmed) {
            if (!confirmed) return;
            async_.Run([service = Service(), id]() { return service.Delete(id); },
                       [this](const Result<Done>& done) {
                           if (!done) {
                               Failed(done.error);
                               return;
                           }
                           SetNotice(Tr("The post is deleted."));
                           selected_ = 0;
                           ShowEmpty("");
                           Reload();
                       });
        },
        window_.get());
}

void NewsAdminWindow::Answered(const Result<Post>& post, const std::string& done) {
    if (!post) {
        Failed(post.error);
        return;
    }
    SetNotice(done);
    selected_ = post.Value().id;
    ShowEditor(post.Value());
    Reload();
}

// ===========================================================================
// Pictures
// ===========================================================================
const Picture* NewsAdminWindow::PictureById(int64_t id) const {
    if (id == 0) return nullptr;
    for (const Picture& picture : editing_.pictures)
        if (picture.id == id) return &picture;
    return nullptr;
}

std::shared_ptr<UltraCanvasImageElement> NewsAdminWindow::PictureView(const std::string& id, const Picture& picture,
                                                                      const std::string& url, float width, float height) {
    const float tall = height > 0 ? height
                                  : picture.width > 0 && picture.height > 0 ? width * static_cast<float>(picture.height) / static_cast<float>(picture.width)
                                                                            : width * 9.0f / 16.0f;
    auto view = CreateImageElement(id, 0, 0, width, tall);
    view->SetFitMode(height > 0 ? ImageFitMode::Cover : ImageFitMode::Contain);
    view->layoutItem.SetFlexShrink(0);
    view->SetTooltip(picture.caption);
    const auto known = pictureFiles_.find(url);
    if (known != pictureFiles_.end()) {
        view->LoadFromImage(known->second);
        return view;
    }
    waiting_.emplace_back(url, view);
    if (!url.empty() && fetching_.insert(url).second) {
        async_.Run([service = Service(), url]() { return service.Fetch(url); },
                   [this, url](const Result<std::string>& file) {
                       fetching_.erase(url);
                       if (file) Fetched(url, file.Value());
                   });
    }
    return view;
}

void NewsAdminWindow::Fetched(const std::string& url, const std::string& bytes) {
    const std::vector<uint8_t> data(bytes.begin(), bytes.end());
    std::shared_ptr<UCImage> image = UCImageRaster::LoadFromMemory(data);
    if (!image || !image->IsValid()) return;
    pictureFiles_[url] = image;
    for (auto it = waiting_.begin(); it != waiting_.end();) {
        if (it->first != url) {
            ++it;
            continue;
        }
        if (auto view = it->second.lock()) view->LoadFromImage(image);
        it = waiting_.erase(it);
    }
}

void NewsAdminWindow::ShowPictures() {
    if (!picturesBox_) return;
    picturesBox_->ClearChildren();
    // The elements gone with the rows no longer wait for anything.
    waiting_.erase(std::remove_if(waiting_.begin(), waiting_.end(), [](const auto& w) { return w.second.expired(); }), waiting_.end());
    const bool write = staff_.mayWrite;
    if (editing_.id == 0) {
        picturesBox_->AddChild(Ui::MakeWrapped("naePicturesNew", Tr("Save the post first: then it takes pictures."), Ui::SizeSmall(),
                                               LabelVariant::Muted));
        return;
    }
    for (const Picture& picture : editing_.pictures) {
        const std::string id = "naePicture" + std::to_string(picture.id);
        auto row = Ui::MakeRow(id, kThumbHeight);
        row->AddChild(PictureView(id + ".view", picture, picture.thumb, kThumbWidth, kThumbHeight));
        auto caption = MakeInput(id + ".caption", picture.caption);
        caption->SetPlaceholder(Tr("Caption: read out in place of the picture, shown under it in the text"));
        caption->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        caption->SetDisabled(!write);
        auto* field = caption.get();
        const int64_t pictureId = picture.id;
        caption->onEnterPressed = [this, pictureId](const std::string& text) {
            Recaption(pictureId, text);
            return true;
        };
        caption->onFocusLost = [this, pictureId, field]() { Recaption(pictureId, field->GetText()); };
        row->AddChild(caption);
        const bool isCover = picture.id == editing_.cover;
        if (write) {
            auto cover = Ui::MakePill(id + ".cover", Tr("Cover"), 70, isCover ? ButtonVariant::Selected : ButtonVariant::Standard);
            cover->SetTooltip(isCover ? Tr("The cover: on top of the post's page, in the feeds, beside a pinned post in the widget. Click: no cover")
                                      : Tr("Makes it the cover: on top of the post's page, in the feeds, beside a pinned post in the widget"));
            cover->onClick = [this, pictureId, isCover]() { MakeCover(isCover ? 0 : pictureId); };
            row->AddChild(cover);
            auto put = Ui::MakePill(id + ".put", Tr("Put in the text"), 110);
            put->SetTooltip(Tr("Puts its line in the text where the cursor is: the page shows the picture there"));
            put->onClick = [this, picture]() { PutInText(picture); };
            row->AddChild(put);
            auto remove = Ui::MakePill(id + ".remove", Tr("Remove"), 80);
            remove->onClick = [this, picture]() { RemovePicture(picture); };
            row->AddChild(remove);
        } else if (isCover) {
            row->AddChild(CreateBadge(id + ".coverMark", 0, 0, Tr("Cover"), BadgeVariant::Primary));
        }
        picturesBox_->AddChild(row);
    }
    if (write) {
        auto add = Ui::MakeRow("naePicturesAdd", Ui::kControlHeight);
        auto button = Ui::MakePill("naePicturesAddButton", Tr("Add a picture..."), 120);
        button->onClick = [this]() { AddPicture(); };
        add->AddChild(button);
        auto hint = Ui::MakeWrapped("naePicturesHint", editing_.pictures.empty() ? Tr("A photo, a drawing or a 3D model. The first one is the cover.")
                                                                                 : Tr("A photo, a drawing or a 3D model."),
                                    Ui::SizeSmall(), LabelVariant::Faint);
        hint->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        add->AddChild(hint);
        picturesBox_->AddChild(add);
    } else if (editing_.pictures.empty()) {
        picturesBox_->AddChild(Ui::MakeWrapped("naePicturesNone", Tr("No pictures."), Ui::SizeSmall(), LabelVariant::Muted));
    }
}

void NewsAdminWindow::AddPicture() {
    if (editing_.id == 0 || !staff_.mayWrite) return;
    FileDialogOptions options;
    options.SetTitle(Tr("Add a picture")).SetParentWindow(window_.get());
    UltraCanvasFileLoader::AddPictureLoadTypes(options);
    UltraCanvasFileLoader::OpenFileDialog(options, [this, postId = editing_.id](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        SetNotice(Tr("Sending the picture..."));
        async_.Run([service = Service(), postId, path]() {
                       // The service takes PNG, JPEG and WebP and keeps a
                       // picture at most 1920 pixels wide.
                       FilePictureFormats formats;
                       formats.types = {"png", "jpg", "webp"};
                       formats.maxSide = formats.drawnSide = 1920;
                       formats.maxBytes = 7 * 1024 * 1024;
                       FilePictureFile picture;
                       std::string reason;
                       if (!UltraCanvasFileLoader::LoadPictureAs(path, formats, picture, reason))
                           return Result<Picture>::Fail(Error{"unreadable", reason, 0});
                       return service.AddPicture(postId, std::string(picture.bytes.begin(), picture.bytes.end()),
                                                 picture.name, "");
                   },
                   [this, postId](const Result<Picture>& added) {
                       if (!added) {
                           Failed(added.error);
                           return;
                       }
                       if (editing_.id != postId) return;
                       editing_.pictures.push_back(added.Value());
                       SetNotice(Tr("The picture is added. Write its caption beside it: it is read out in place of the picture."));
                       if (editing_.cover == 0) {
                           MakeCover(added.Value().id);
                       } else {
                           ShowPictures();
                           PreviewSoon();
                       }
                   });
    });
}

void NewsAdminWindow::MakeCover(int64_t pictureId) {
    if (editing_.id == 0) return;
    async_.Run([service = Service(), postId = editing_.id, pictureId]() { return service.SetCover(postId, pictureId); },
               [this](const Result<Post>& post) {
                   if (!post) Failed(post.error);
                   else PicturesChanged(post.Value());
               });
}

void NewsAdminWindow::RemovePicture(const Picture& picture) {
    const int64_t pictureId = picture.id;
    UltraCanvasDialogManager::ShowConfirmation(
        Tr("Remove the picture? A line that puts it in the text then shows nothing; when it is the cover, the post has none."),
        Tr("Remove the picture"),
        [this, pictureId](bool confirmed) {
            if (!confirmed) return;
            async_.Run([service = Service(), pictureId]() { return service.DeletePicture(pictureId); },
                       [this, pictureId](const Result<Done>& done) {
                           if (!done) {
                               Failed(done.error);
                               return;
                           }
                           auto& list = editing_.pictures;
                           list.erase(std::remove_if(list.begin(), list.end(), [pictureId](const Picture& p) { return p.id == pictureId; }),
                                      list.end());
                           if (editing_.cover == pictureId) editing_.cover = 0;
                           SetNotice(Tr("The picture is removed."));
                           ShowPictures();
                           PreviewSoon();
                           Reload();
                       });
        },
        window_.get());
}

void NewsAdminWindow::PutInText(const Picture& picture) {
    if (!body_ || !staff_.mayWrite) return;
    // On a line of its own, wherever the cursor is.
    body_->InsertText("\n" + PictureLine(picture.id, picture.caption) + "\n");
    window_->SetFocusedElement(body_.get());
    PreviewSoon();
}

void NewsAdminWindow::Recaption(int64_t pictureId, const std::string& caption) {
    Picture* picture = nullptr;
    for (Picture& p : editing_.pictures)
        if (p.id == pictureId) picture = &p;
    if (!picture || !staff_.mayWrite || Trimmed(caption) == picture->caption) return;
    picture->caption = Trimmed(caption);   // shown at once; the service's answer confirms it
    PreviewSoon();
    async_.Run([service = Service(), pictureId, text = picture->caption]() { return service.SetCaption(pictureId, text); },
               [this](const Result<Picture>& saved) {
                   if (!saved) Failed(saved.error);
               });
}

void NewsAdminWindow::PicturesChanged(const Post& post) {
    if (post.id != editing_.id) return;
    editing_.pictures = post.pictures;
    editing_.cover = post.cover;
    editing_.updated = post.updated;
    ShowPictures();
    PreviewSoon();
    Reload();
}

} // namespace UltraNewsAdmin
