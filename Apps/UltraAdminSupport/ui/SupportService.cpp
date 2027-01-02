// Apps/UltraAdminSupport/ui/SupportService.cpp
// The pages of the feedback service: the standard replies, the apps and
// libraries its form offers, and its numbers.
// Author: UltraCanvas Framework / ULTRA OS
#include "SupportDialogs.h"
#include "SupportWindow.h"

#include "../../UltraAdminShared/ui/Conversation.h"

#include "UltraLocalisation/UltraLocalisation.h"

using namespace UltraCanvas;
using UltraFeedback::kHelp;
using UltraFeedback::KindPlural;
using UltraFeedback::kOtherProduct;
using UltraFeedback::Product;
using UltraFeedback::StandardReply;
using UltraFeedback::Stats;
using UltraFeedback::StatusLabel;

namespace UltraAdminSupport {

namespace {

// A number with what it counts under it.
Container MakeTile(const std::string& id, int number, const std::string& caption) {
    auto tile = Ui::MakeColumn(id, 2);
    tile->SetPadding(12, 14, 12, 14);
    tile->SetBorders(1, Ui::Roles().line, 8);
    tile->SetBackgroundColor(Ui::Roles().raised);
    tile->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    tile->AddChild(Ui::MakeLine(id + "Number", UltraLocalisation::FormatNumber(number, 0), Ui::SizeTitle(), LabelVariant::Heading, FontWeight::Bold));
    tile->AddChild(Ui::MakeWrapped(id + "Caption", caption, Ui::SizeSmall(), LabelVariant::Muted));
    return tile;
}

// "Planned ............ 4"
Container MakeCount(const std::string& id, const std::string& text, int count) {
    auto row = Ui::MakeRow(id, 24);
    auto name = Ui::MakeLine(id + "Name", text, Ui::SizeBody());
    name->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    row->AddChild(name);
    auto number = Ui::MakeLine(id + "Count", UltraLocalisation::FormatNumber(count, 0), Ui::SizeBody(), LabelVariant::Muted);
    number->SetElementSize(Size2Df(60, 24));
    number->SetAlignment(TextAlignment::Right);
    number->layoutItem.SetFlexShrink(0);
    row->AddChild(number);
    return row;
}

Container MakeCounts(const std::string& id, const std::string& heading) {
    auto counts = Ui::MakeColumn(id, 2);
    counts->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
    counts->AddChild(Ui::MakeWrapped(id + "Head", heading, Ui::SizeBody(), LabelVariant::Heading, FontWeight::Bold));
    return counts;
}

} // namespace

// ===========================================================================
// A page
// ===========================================================================
void SupportWindow::LoadPage() {
    const int turn = listTurn_;
    if (newList_) {   // one that is there already stays until the new one is read
        page_->ClearChildren();
        AddText(page_, "suPageLoading", Tr("Loading…"), LabelVariant::Muted);
    }
    auto failed = [this](const Error& error) {
        if (newList_) page_->ClearChildren();
        Failed(error);
    };
    if (view_ == View::Replies) {
        async_.Run([talk = Talk()]() { return talk.Replies(true); },
                   [this, turn, failed](const Result<std::vector<StandardReply>>& replies) {
                       if (turn != listTurn_) return;
                       if (!replies) return failed(replies.error);
                       replies_ = replies.Value();
                       answer_.SetReplies(replies_);
                       ShowReplies();
                   });
    } else if (view_ == View::Products) {
        async_.Run([talk = Talk()]() { return talk.Products(); },
                   [this, turn, failed](const Result<std::vector<Product>>& products) {
                       if (turn != listTurn_) return;
                       if (!products) return failed(products.error);
                       products_ = products.Value();
                       ShowProducts();
                   });
    } else {
        async_.Run([talk = Talk()]() { return talk.GetStats(true); },
                   [this, turn, failed](const Result<Stats>& stats) {
                       if (turn != listTurn_) return;
                       if (!stats) return failed(stats.error);
                       ShowNumbers(stats.Value());
                   });
    }
}

// The page emptied, with what it is about at its head - and "Add", for who
// may change what is on it.
UltraCanvasContainer& SupportWindow::StartPage(const std::string& intro, std::function<void()> add) {
    listPlace_ = std::exchange(newList_, false) ? 0 : page_->GetVerticalScrollPosition();
    page_->ClearChildren();
    if (!intro.empty()) {
        auto head = Ui::MakeRow("suPageHead");
        head->size.height = CSSLayout::Dimension::Auto();
        auto text = Ui::MakeWrapped("suPageIntro", intro, Ui::SizeBody(), LabelVariant::Muted);
        text->layoutItem.SetFlexGrow(1).SetFlexShrink(1).SetFlexBasis(CSSLayout::Dimension::Px(0));
        head->AddChild(text);
        if (add && MayAnswer()) {
            auto button = Ui::MakePill("suPageAdd", Tr("Add"), 90, ButtonVariant::Primary);
            button->onClick = [this, add = std::move(add)]() { app_.PostToUIThread(add); };
            head->AddChild(button);
        }
        page_->AddChild(head);
    }
    return *page_;
}

void SupportWindow::PageFilled() {
    if (listPlace_ > 0) page_->ScrollToVertical(listPlace_);
}

// ===========================================================================
// The standard replies
// ===========================================================================
void SupportWindow::ShowReplies() {
    auto& page = StartPage(Tr("Texts that fill in an answer with one click, each with the status that goes with it. In a text {name} becomes the "
                              "person's name, {title} the conversation's title and {product} what it is about."),
                           [this]() { EditReply(StandardReply{}, true); });
    for (const StandardReply& reply : replies_) {
        std::string line;
        for (const std::string& kind : reply.kinds) line += (line.empty() ? "" : ", ") + KindPlural(kind);
        if (line.empty()) line = Tr("Everything but Help");
        if (reply.shown && reply.For(kHelp)) line += "  ·  " + Tr("offered before a question is sent");
        line += "  ·  " + TrN("{n} language", "{n} languages", static_cast<long long>(reply.texts.size()) + 1);
        std::string languages = UltraAdmin::LanguageName("en");
        for (const auto& text : reply.texts) languages += ", " + UltraAdmin::LanguageName(text.first);
        auto card = MakeEntry("suReply." + reply.id, reply.title, line, MayAnswer() ? [this, reply]() { EditReply(reply, false); } : std::function<void()>());
        card->SetTooltip(languages);
        if (!reply.status.empty()) {
            const bool help = reply.kinds.size() == 1 && reply.kinds.front() == kHelp;
            Ui::SetCardBadge(card, CreateBadge("suReplyStatus." + reply.id, 0, 0, help ? UltraFeedback::HelpStatusLabel(reply.status, true) : StatusLabel(reply.status),
                                               UltraFeedback::StatusVariant(reply.status)));
        }
        card->AddContent(Ui::MakeWrapped("suReplyBody." + reply.id, reply.body, Ui::SizeBody()));
        page.AddChild(card);
    }
    if (replies_.empty()) page.AddChild(Ui::MakeWrapped("suNoReply", Tr("No standard reply yet."), Ui::SizeBody(), LabelVariant::Faint));
    PageFilled();
}

void SupportWindow::EditReply(const StandardReply& reply, bool isNew) {
    std::vector<std::string> taken;
    for (const StandardReply& other : replies_) taken.push_back(other.id);
    Dialogs::EditReply(
        window_.get(), async_, [this]() { return Talk(); }, reply, isNew, taken,
        [this]() {
            if (view_ == View::Replies) Reload();
            else LoadReplies();
        },
        [this](const Error& error) {
            if (error.status == 401) Failed(error);
        });
}

// ===========================================================================
// The apps and libraries
// ===========================================================================
void SupportWindow::ShowProducts() {
    auto& page = StartPage(Tr("What the form's \"About\" list offers. An internal tool and a retired product stay here and are not offered."),
                           [this]() { EditProduct(Product{}, true); });
    for (const std::string kind : {"app", "library"}) {
        page.AddChild(Ui::MakeWrapped("suProducts-" + kind, kind == "app" ? Tr("Apps") : Tr("Framework and libraries"), Ui::SizeBody(),
                                      LabelVariant::Heading, FontWeight::Bold));
        for (const Product& product : products_) {
            if (product.kind != kind) continue;
            std::string line = product.id;
            if (!product.description.empty()) line += "  ·  " + product.description;
            if (!product.components.empty()) line += "  ·  " + TrN("{n} part", "{n} parts", static_cast<long long>(product.components.size()));
            if (!product.assignee.empty()) line += "  ·  " + TrF("with {0}", product.assignee);
            auto card = MakeEntry("suProduct." + product.id, product.name, line,
                                  MayAnswer() ? [this, product]() { EditProduct(product, false); } : std::function<void()>());
            if (product.retired) Ui::SetCardBadge(card, CreateBadge("suRetired." + product.id, 0, 0, Tr("Retired"), BadgeVariant::Neutral));
            else if (product.internal) Ui::SetCardBadge(card, CreateBadge("suInternal." + product.id, 0, 0, Tr("Internal"), BadgeVariant::Warning));
            page.AddChild(card);
        }
    }
    PageFilled();
}

void SupportWindow::EditProduct(const Product& product, bool isNew) {
    std::vector<std::string> taken;
    for (const Product& other : products_) taken.push_back(other.id);
    Dialogs::EditProduct(window_.get(), async_, Talk(), product, isNew, taken, [this](const Product&) {
        if (view_ == View::Products) Reload();
    });
}

// ===========================================================================
// The numbers
// ===========================================================================
void SupportWindow::ShowNumbers(const Stats& stats) {
    auto& page = StartPage();
    auto tiles = Ui::MakeRow("suTiles", 0);
    tiles->size.height = CSSLayout::Dimension::Auto();
    tiles->layout.SetFlexAlignItems(CSSLayout::AlignItems::Stretch);
    tiles->AddChild(MakeTile("suOpenCount", stats.open, Tr("open items")));
    tiles->AddChild(MakeTile("suNobodys", stats.unassigned, Tr("open and assigned to nobody")));
    tiles->AddChild(MakeTile("suThisWeek", stats.newThisWeek, Tr("came in the last seven days")));
    tiles->AddChild(MakeTile("suAllCount", stats.items, Tr("items in all")));
    page.AddChild(tiles);

    auto columns = Ui::MakeRow("suCounts", 0);
    columns->size.height = CSSLayout::Dimension::Auto();
    columns->layout.SetFlexAlignItems(CSSLayout::AlignItems::Start).SetFlexGap(28);
    auto kinds = MakeCounts("suOpenKinds", Tr("Open, by kind"));
    for (const auto& kind : stats.openByKind) kinds->AddChild(MakeCount("suOpenKind-" + kind.first, KindPlural(kind.first), kind.second));
    columns->AddChild(kinds);
    auto states = MakeCounts("suStates", Tr("Everything, by status"));
    for (const auto& status : stats.byStatus)
        if (status.second > 0) states->AddChild(MakeCount("suState-" + status.first, StatusLabel(status.first), status.second));
    columns->AddChild(states);
    auto products = MakeCounts("suOpenProducts", Tr("Most open items"));
    for (const auto& counted : stats.byProduct) {
        const Product* product = UltraFeedback::FindProduct(products_, counted.product);
        products->AddChild(MakeCount("suOpenProduct-" + counted.product,
                                     product ? product->name : counted.product == kOtherProduct ? Tr("Other") : counted.product.empty() ? Tr("Nothing in particular") : counted.product,
                                     counted.open));
    }
    if (stats.byProduct.empty()) products->AddChild(Ui::MakeWrapped("suNothingOpen", Tr("Nothing is open."), Ui::SizeBody(), LabelVariant::Faint));
    columns->AddChild(products);
    page.AddChild(columns);
    PageFilled();
}

} // namespace UltraAdminSupport
