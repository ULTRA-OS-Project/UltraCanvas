// Apps/UltraAffiliates/ui/AffiliateLinks.cpp
// Making a link - where it leads, which campaign it belongs to - with its QR
// code, the products and what a link to each pays, and saving what the store
// hands out as a file.
//
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "AffiliateWindow.h"

#include "UltraCanvasClipboard.h"
#include "UltraCanvasFileLoader.h"
#include "UltraCanvasPathUtf8.h"
#include "UltraLocalisation/UltraLocalisation.h"

#include <chrono>
#include <thread>

using namespace UltraCanvas;

namespace UltraAffiliates {

namespace {
// What the list of targets calls the link that brings affiliates in; no
// app's id has a slash.
constexpr const char* kJoinTarget = "/join";
constexpr float kPictureSize = 240.0f;
constexpr int kTypingPauseMs = 400;       // the code is drawn again once nobody has typed for so long

std::optional<Color> ColourOf(const std::string& hex) {
    if (hex.size() != 7 || hex.front() != '#') return std::nullopt;
    int parts[3];
    for (int i = 0; i < 3; ++i) {
        parts[i] = 0;
        for (char c : hex.substr(static_cast<size_t>(1 + 2 * i), 2)) {
            const int digit = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (digit < 0) return std::nullopt;
            parts[i] = parts[i] * 16 + digit;
        }
    }
    return Color(parts[0], parts[1], parts[2]);
}
} // namespace

// ===========================================================================
// A link and its QR code
// ===========================================================================
void AffiliateWindow::BuildLinks() {
    UltraCanvasContainer& pane = NewPane(Tr("Links and QR codes"));
    pane.AddChild(Ui::MakeWrapped("uaLinksIntro", Tr("Say that it is advertising wherever you put a link or its code."), Ui::SizeBody(), LabelVariant::Muted));
    if (!Active())
        pane.AddChild(Ui::MakeWrapped("uaLinksPaused", TrF("Your links win nothing at the moment: your profile is {0}.", StateLabel(me_->profile->state)), Ui::SizeBody()));

    auto section = Ui::MakeSection("uaLink", Tr("The link"));
    Ui::Form form("uaLinkForm");
    targetChoice_ = CreateDropdown("uaTarget", 0, 0, 0, Ui::kControlHeight);
    targetChoice_->SetAccessibleName(Tr("Where it leads"));
    form.AddRow("target", Tr("Where it leads"), targetChoice_);
    auto campaign = form.AddLine("campaign", Tr("Campaign"), Tr("If you like: a newsletter, a video, a poster. Your numbers tell them apart."), campaign_);
    campaign->SetMaxLength(static_cast<int>(kCampaignMost));
    campaign->onTextChanged = [this](const std::string& text) {
        campaign_ = text;
        UpdateLink();
    };
    section->AddContent(form.Element());

    auto row = Ui::MakeRow("uaLinkRow");
    link_ = Ui::Grow(CreateTextInput("uaLinkText", 0, 0, 0, Ui::kControlHeight));
    link_->SetReadOnly(true);
    link_->SetAccessibleName(Tr("Your link"));
    row->AddChild(link_);
    auto copy = Ui::MakePill("uaLinkCopy", Tr("Copy"), 90, ButtonVariant::Primary);
    copy->onClick = [this]() { CopyText(link_->GetText()); };
    row->AddChild(copy);
    section->AddContent(row);
    earns_ = Ui::MakeWrapped("uaEarns", "", Ui::SizeSmall(), LabelVariant::Muted);
    section->AddContent(earns_);
    pane.AddChild(section);

    auto code = Ui::MakeSection("uaCode", Tr("The QR code"));
    auto beside = Ui::MakeRow("uaCodeRow");
    beside->size.height = CSSLayout::Dimension::Auto();
    beside->layout.SetFlexGap(18).SetFlexAlignItems(CSSLayout::AlignItems::Start);
    picture_ = std::make_shared<UltraCanvasImageElement>("uaPicture", 0, 0, kPictureSize, kPictureSize);
    picture_->SetFitMode(ImageFitMode::Contain);
    picture_->SetAccessibleName(Tr("The QR code"));
    picture_->layoutItem.SetFlexShrink(0);
    beside->AddChild(picture_);

    auto settings = Ui::Grow(Ui::MakeColumn("uaCodeSettings", Ui::kGap));
    Ui::Form look("uaLook");
    std::vector<Color> colours;
    for (const std::string& hex : programme_->qrColours)
        if (const std::optional<Color> colour = ColourOf(hex)) colours.push_back(*colour);
    if (!colours.empty()) {
        auto swatches = CreateColorSwatchBar("uaColour", 0, 0, 0, Ui::kControlHeight);
        swatches->SetColors(colours);
        swatches->SetSwatchSize(Ui::kControlHeight - 6);
        swatches->size.width = CSSLayout::Dimension::Px(swatches->GetPreferredWidth());   // no wider: it centres what it has
        swatches->layoutItem.SetAlignSelf(CSSLayout::AlignSelf::Start);
        const std::optional<Color> chosen = ColourOf(colour_);
        swatches->SelectColor(chosen ? *chosen : colours.front());
        swatches->SetAccessibleName(Tr("Colour"));
        swatches->onColorSelected = [this](const Color& colour) {
            for (const std::string& hex : programme_->qrColours) {
                const std::optional<Color> offered = ColourOf(hex);
                if (offered && offered->r == colour.r && offered->g == colour.g && offered->b == colour.b) colour_ = hex;
            }
            LoadPicture();
        };
        look.AddRow("colour", Tr("Colour"), swatches);
    }
    auto caption = look.AddLine("caption", Tr("Text under it"), {}, caption_);
    if (programme_->captionMost > 0) caption->SetMaxLength(programme_->captionMost);
    caption->SetPlaceholder(TrC("affiliate", "Advertising"));
    caption->onTextChanged = [this](const std::string& text) {
        caption_ = Trimmed(text);
        LoadPicture();
    };
    settings->AddChild(look.Element());
    auto save = Ui::MakeRow("uaCodeSave");
    const auto saveAs = [this](const std::string& format, const std::string& kind, int size) {
        const QrLook wanted{colour_, caption_, size};
        const std::string link = link_->GetText();
        SaveAs(QrFileName(link, format), kind, format,
               [client = client_, address = QrAddress(link, format, wanted)]() { return client.Picture(address); });
    };
    auto svg = Ui::MakePill("uaSaveSvg", Tr("Save as SVG"), 120);
    svg->SetTooltip(Tr("For print: sharp at every size"));
    svg->onClick = [saveAs]() { saveAs("svg", Tr("Drawing (SVG)"), 0); };
    save->AddChild(svg);
    auto png = Ui::MakePill("uaSavePng", Tr("Save as PNG"), 120);
    png->SetTooltip(Tr("For the screen: 1200 pixels wide"));
    png->onClick = [saveAs]() { saveAs("png", Tr("Picture (PNG)"), 1200); };
    save->AddChild(png);
    save->AddStretchSpacer(1);
    settings->AddChild(save);
    pictureNote_ = Ui::MakeWrapped("uaCodeNote", Tr("Leave the white border around the code, and print it no smaller than 2 cm."), Ui::SizeSmall(), LabelVariant::Muted);
    settings->AddChild(pictureNote_);
    beside->AddChild(settings);
    code->AddContent(beside);
    pane.AddChild(code);

    FillTargets();
    targetChoice_->onSelectionChanged = [this](int, const DropdownItem& item) {
        target_ = item.value;
        UpdateLink();
    };
    UpdateLink();
    if (products_.empty())
        async_.Run([client = client_, token = session_.token]() { return client.Products(token); },
                   [this](const Result<std::vector<Product>>& products) {
                       if (!products) {
                           if (!Handled(products.error)) SetNotice(ErrorText(products.error), true);
                           return;
                       }
                       products_ = products.Value();
                       FillTargets();
                       UpdateLink();
                   },
                   pane_alive_);
}

void AffiliateWindow::FillTargets() {
    if (!targetChoice_) return;
    targetChoice_->ClearItems();
    int chosen = 0;
    targetChoice_->AddItem(Tr("The whole store"), "");
    if (target_ == kJoinTarget) chosen = targetChoice_->GetItemCount();
    targetChoice_->AddItem(Tr("Becoming an affiliate"), kJoinTarget);
    if (!products_.empty()) targetChoice_->AddSeparator();
    for (const Product& product : products_) {
        if (product.app == target_) chosen = targetChoice_->GetItemCount();
        targetChoice_->AddItem(product.name + "  -  " + PercentText(product.total), product.app);
    }
    targetChoice_->SetSelectedIndex(chosen, false);
}

void AffiliateWindow::UpdateLink() {
    if (!link_) return;
    const Profile& profile = *me_->profile;
    std::string link = profile.shopLink, earns;
    if (target_ == kJoinTarget) {
        // Who becomes an affiliate through it is what counts; it has no campaign.
        link = profile.joinLink;
        earns = TrF("Whoever follows this link and becomes an affiliate earns you {0} of what they earn, on top of it. It costs them nothing.",
                    PercentText(programme_->superPercent));
    } else {
        earns = TrF("Somebody new to the store who comes through it becomes your customer: {0} or more of what they buy later is yours.", PercentText(programme_->basePercent));
        for (const Product& product : products_)
            if (product.app == target_) {
                link = product.link;
                earns = TrF("{0} of the net price is yours when somebody follows it and buys {1} within {2}.", PercentText(product.total), product.name,
                            DaysText(programme_->linkDays));
            }
        link = WithCampaign(link, campaign_);
    }
    link_->SetReadOnly(false);   // a field that is read-only takes no text from here either
    link_->SetText(link);
    link_->SetReadOnly(true);
    earns_->SetText(earns);
    LoadPicture();
}

void AffiliateWindow::LoadPicture() {
    if (!link_ || !picture_) return;
    const int turn = ++*pictureTurn_;
    const std::string address = QrAddress(link_->GetText(), "png", QrLook{colour_, caption_, static_cast<int>(2 * kPictureSize)});
    async_.Run(
        [client = client_, address, turn, turns = pictureTurn_]() {
            // Not one for every letter typed: the last one, once the typing pauses.
            std::this_thread::sleep_for(std::chrono::milliseconds(kTypingPauseMs));
            if (*turns != turn) return Result<std::string>::Fail(Error{"cancelled", {}, 0});
            return client.Picture(address);
        },
        [this, turn](const Result<std::string>& got) {
            if (turn != *pictureTurn_ || !picture_) return;
            if (!got) {
                SetNotice(ErrorText(got.error), true);
                return;
            }
            const std::vector<uint8_t> bytes(got.Value().begin(), got.Value().end());
            picture_->LoadFromImage(UCImageRaster::LoadFromMemory(bytes));
        },
        pane_alive_);
}

void AffiliateWindow::MakeLinkTo(const std::string& target) {
    target_ = target;
    app_.PostToUIThread([this]() { ShowPage(Page::Links); });   // the button is on the page that goes
}

void AffiliateWindow::CopyText(const std::string& text) {
    if (SetClipboardText(text)) SetNotice(Tr("Copied."));
    else SetNotice(Tr("The link could not be copied."), true);
}

// ===========================================================================
// The products
// ===========================================================================
void AffiliateWindow::BuildProducts() {
    UltraCanvasContainer& pane = NewPane(Tr("Products to share"));
    pane.AddChild(Ui::MakeWrapped("uaProductsIntro", Tr("Every paid product of the store, with what a link to it earns you: the store's share of a sale, and what the publisher adds."),
                                  Ui::SizeBody(), LabelVariant::Muted));
    auto row = Ui::MakeRow("uaProductSearchRow");
    auto search = Ui::Grow(CreateTextInput("uaProductSearch", 0, 0, 0, Ui::kControlHeight));
    search->SetPlaceholder(Tr("Search the products"));
    search->onEnterPressed = [this](const std::string& text) {
        LoadProducts(Trimmed(text));
        return true;
    };
    search->onCleared = [this]() { LoadProducts(""); };
    row->AddChild(search);
    auto make = Ui::MakePill("uaProductLink", Tr("Make a link"), 120, ButtonVariant::Primary);
    make->SetDisabled(true);
    row->AddChild(make);
    pane.AddChild(row);

    productTable_ = std::make_shared<Ui::Table>("uaProductTable", std::vector<Ui::Column>{{Tr("Product")}, {Tr("Publisher")}, {Tr("Price"), true}, {Tr("From the store"), true},
                                                                                       {Tr("From the publisher"), true}, {Tr("You earn"), true}}, 0, 16);
    const auto take = [this]() {
        const int index = productTable_ ? productTable_->SelectedRow() : -1;
        if (index >= 0 && static_cast<size_t>(index) < found_.size()) MakeLinkTo(found_[static_cast<size_t>(index)].app);
    };
    make->onClick = take;
    productTable_->onSelectionChanged = [button = make.get()](const std::vector<int>& rows) { button->SetDisabled(rows.empty()); };
    productTable_->onItemActivated = [take](int) { take(); };       // Enter
    productTable_->onItemDoubleClicked = [take](int) { take(); };
    productTable_->SetVisible(false);
    pane.AddChild(productTable_);
    pane.AddChild(Ui::MakeWrapped("uaProductsNone", Tr("Loading…"), Ui::SizeBody(), LabelVariant::Muted));
    LoadProducts("");
}

void AffiliateWindow::LoadProducts(const std::string& query) {
    async_.Run([client = client_, token = session_.token, query]() { return client.Products(token, query); },
               [this, query](const Result<std::vector<Product>>& products) {
                   if (!products) {
                       if (!Handled(products.error)) SetNotice(ErrorText(products.error), true);
                       return;
                   }
                   found_ = products.Value();
                   if (query.empty()) products_ = found_;
                   ShowProducts();
               },
               pane_alive_);
}

void AffiliateWindow::ShowProducts() {
    if (!productTable_) return;
    std::vector<std::vector<std::string>> rows;
    std::vector<std::string> tips;
    for (const Product& product : found_) {
        double boost = 0;
        TryParseFloat(product.boost, boost);
        rows.push_back({product.name, product.publisher, PriceText(product), PercentText(product.base), boost > 0 ? PercentText(product.boost) : "-",
                        PercentText(product.total)});
        tips.push_back(product.summary);
    }
    productTable_->SetRows(rows, tips);
    productTable_->SetVisible(!rows.empty());
    if (auto none = dynamic_cast<UltraCanvasLabel*>(pane_->FindChildById("uaProductsNone"))) {
        none->SetText(Tr("Nothing found."));
        none->SetVisible(rows.empty());
    }
}

// ===========================================================================
// A file of the store's
// ===========================================================================
void AffiliateWindow::SaveAs(const std::string& name, const std::string& kind, const std::string& extension, std::function<Result<std::string>()> fetch) {
    FileDialogOptions options;
    options.title = Tr("Save");
    options.defaultFileName = name;
    options.AddFilter(kind, extension);
    options.defaultExtension = extension;
    options.registerAsRecent = false;
    options.saveSettingsButton = false;   // the store drew it: the bytes are written as they come
    options.parentWindow = window_.get();
    // Named, for the dialog has a second form that reports a picture's size.
    std::function<void(DialogResult, const std::string&)> chosen = [this, fetch = std::move(fetch)](DialogResult result, const std::string& path) {
        if (result != DialogResult::OK || path.empty()) return;
        async_.Run(fetch, [this, path](const Result<std::string>& got) {
            const std::string file = PathToUtf8(PathFromUtf8(path).filename());
            std::string error;
            if (!got) error = ErrorText(got.error);
            else if (!UltraCanvasFileLoader::SaveFile(path, std::vector<uint8_t>(got.Value().begin(), got.Value().end()), error) && error.empty())
                error = TrF("{0} could not be saved.", file);
            if (error.empty()) SetNotice(TrF("Saved {0}", file));
            else SetNotice(error, true);
        });
    };
    UltraCanvasFileLoader::SaveFileDialog(options, chosen);
}

} // namespace UltraAffiliates
