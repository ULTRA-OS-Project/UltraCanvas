// Apps/UltraPress/engine/UltraPressBlocks.cpp
// The built-in block types and the site validator.
// Version: 0.9.1 - the block types' titles and descriptions, and what ValidateSite reports, through Tr
// Version: 0.9.0 - ValidateSite: the site's output, and a block that output cannot show
// Version: 0.8.0 - ValidateSite: the site's url has to be an address (IsSiteAddress)
// Version: 0.1.0
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraPressBlocks.h"

#include "UltraLocalisation/UltraLocalisation.h"

#include <set>

using UltraCanvas::JSONValue;
using UltraCanvas::Tr;
using UltraCanvas::TrF;

namespace UltraPress {

const BlockProperty* BlockType::FindProperty(const std::string& propertyName) const {
    for (const BlockProperty& property : properties) {
        if (property.name == propertyName) return &property;
    }
    return nullptr;
}

void BlockRegistry::Register(BlockType type) {
    for (BlockType& existing : types) {
        if (existing.name == type.name) {
            existing = std::move(type);
            return;
        }
    }
    types.push_back(std::move(type));
}

const BlockType* BlockRegistry::Find(const std::string& name) const {
    for (const BlockType& type : types) {
        if (type.name == name) return &type;
    }
    return nullptr;
}

namespace {

BlockProperty Prop(const char* name, PropertyKind kind, bool required, std::string description) {
    return BlockProperty{name, kind, required, std::move(description)};
}

// The titles and descriptions are what the editor shows, so they are in the
// language of the program - looked up once, when the registry is first
// used: in the window that is after the application started its
// localisation, on the command line and in a test there is none and they
// are the English they are written in. The names ("hero", "text") are the
// site files' and never translated.

BlockRegistry MakeBuiltIn() {
    using K = PropertyKind;
    BlockRegistry r;
    r.Register({"heading", Tr("Heading"), Tr("A section heading."), {
        Prop("text", K::Text, true, Tr("The heading")),
        Prop("level", K::Number, false, Tr("2, 3 or 4; 2 when absent")),
    }});
    r.Register({"text", Tr("Text"), Tr("Paragraphs of plain text, with an optional heading."), {
        Prop("heading", K::Text, false, Tr("A heading above the text")),
        Prop("text", K::LongText, true, Tr("The paragraphs, separated by blank lines")),
    }});
    r.Register({"richtext", Tr("Rich text"), Tr("Formatted text from the editor, kept as HTML."), {
        Prop("html", K::Html, true, Tr("The HTML the editor wrote")),
    }});
    r.Register({"hero", Tr("Hero"), Tr("The large opening section: a kicker, a title, a lead and buttons."), {
        Prop("kicker", K::Text, false, Tr("The small line above the title")),
        Prop("title", K::Text, true, Tr("The title")),
        Prop("text", K::LongText, false, Tr("The lead")),
        Prop("buttons", K::Links, false, Tr("Buttons: title, url or page, primary")),
        Prop("picture", K::Image, false, Tr("A picture beside or behind the text")),
    }});
    r.Register({"picture", Tr("Picture"), Tr("One picture with its alt text and a caption."), {
        Prop("src", K::Image, true, Tr("The media path")),
        Prop("alt", K::Text, false, Tr("What the picture shows, for those who cannot see it")),
        Prop("caption", K::Text, false, Tr("A caption under it")),
    }});
    r.Register({"columns", Tr("Columns"), Tr("Blocks side by side; each child is one column."), {
        Prop("heading", K::Text, false, Tr("A heading above the columns")),
    }, true});
    r.Register({"card", Tr("Card"), Tr("A titled box with text, a picture and a link; usually inside columns."), {
        Prop("title", K::Text, true, Tr("The title")),
        Prop("text", K::LongText, false, Tr("The text")),
        Prop("picture", K::Image, false, Tr("A picture at the top")),
        Prop("link", K::Link, false, Tr("Where the card leads: url or page")),
        Prop("linkTitle", K::Text, false, Tr("The link's words; 'Read more' when absent")),
    }});
    r.Register({"features", Tr("Feature list"), Tr("A heading and a list of short points."), {
        Prop("heading", K::Text, false, Tr("The heading")),
        Prop("items", K::Strings, true, Tr("The points")),
    }});
    r.Register({"cta", Tr("Call to action"), Tr("A band asking for one action."), {
        Prop("title", K::Text, true, Tr("The title")),
        Prop("text", K::LongText, false, Tr("The text")),
        Prop("buttons", K::Links, false, Tr("Buttons: title, url or page, primary")),
    }});
    r.Register({"faq", Tr("FAQ"), Tr("Questions and answers; the HTML shadow carries them as structured data too."), {
        Prop("heading", K::Text, false, Tr("The heading")),
        Prop("items", K::Items, true, Tr("Objects with q and a")),
    }});
    r.Register({"quote", Tr("Quote"), Tr("A quotation and who said it."), {
        Prop("text", K::LongText, true, Tr("The quotation")),
        Prop("cite", K::Text, false, Tr("Who said it")),
    }});
    r.Register({"buttons", Tr("Buttons"), Tr("A row of buttons."), {
        Prop("items", K::Links, true, Tr("Buttons: title, url or page, primary")),
    }});
    r.Register({"form", Tr("Form"), Tr("A form the server tier receives; static sites need a form service."), {
        Prop("id", K::Text, true, Tr("The form's name, the route it posts to")),
        Prop("heading", K::Text, false, Tr("The heading")),
        Prop("text", K::LongText, false, Tr("Text above the fields")),
        Prop("fields", K::Items, true, Tr("Objects with name, label, type (text, email, textarea, checkbox), required")),
        Prop("submit", K::Text, false, Tr("The button's words; 'Send' when absent")),
    }});
    r.Register({"newsletter", Tr("Newsletter"), Tr("An e-mail address field that subscribes to the newsletter."), {
        Prop("heading", K::Text, false, Tr("The heading")),
        Prop("text", K::LongText, false, Tr("Why to subscribe")),
        Prop("list", K::Text, false, Tr("The list's name; 'default' when absent")),
    }});
    r.Register({"downloads", Tr("Downloads"), Tr("Files to download, with version and size."), {
        Prop("heading", K::Text, false, Tr("The heading")),
        Prop("items", K::Items, true, Tr("Objects with title, file (a media path or URL), version, size, description")),
    }});
    r.Register({"html", Tr("HTML"), Tr("HTML written by the site owner, passed through unchanged."), {
        Prop("html", K::Html, true, Tr("The HTML")),
    }});
    r.Register({"spacer", Tr("Spacer"), Tr("Vertical space."), {
        Prop("height", K::Number, false, Tr("Pixels; 32 when absent")),
    }});
    return r;
}

bool HasShape(const JSONValue& value, PropertyKind kind) {
    switch (kind) {
        case PropertyKind::Text:
        case PropertyKind::LongText:
        case PropertyKind::Html:
        case PropertyKind::Url:
        case PropertyKind::Image:
            return value.IsString();
        case PropertyKind::Boolean: return value.IsBoolean();
        case PropertyKind::Number: return value.IsNumber();
        case PropertyKind::Link: return value.IsObject();
        case PropertyKind::Links:
        case PropertyKind::Strings:
        case PropertyKind::Items:
            return value.IsArray();
    }
    return false;
}

void ValidateBlock(const Site& site, const Page& page, const Block& block, const std::string& path,
                   const BlockRegistry& registry, std::vector<ValidationIssue>& issues) {
    const BlockType* type = registry.Find(block.type);
    if (!type) {
        issues.push_back({page.slug, path, TrF("unknown block type '{0}'", block.type)});
        return;
    }
    if (site.output == kOutputWasm ? !type->wasmOutput : !type->htmlOutput) {
        issues.push_back({page.slug, path, TrF("{0} cannot be shown by the site's output ({1})", block.type, site.output)});
    }
    for (const BlockProperty& property : type->properties) {
        const JSONValue& value = block.props[property.name];
        if (value.IsNull()) {
            if (property.required) {
                issues.push_back({page.slug, path, TrF("{0} needs '{1}'", block.type, property.name)});
            }
            continue;
        }
        if (!HasShape(value, property.kind)) {
            issues.push_back({page.slug, path, TrF("{0} has the wrong shape", block.type + "." + property.name)});
            continue;
        }
        if (property.kind == PropertyKind::Link || property.kind == PropertyKind::Links) {
            const std::vector<JSONValue> links = property.kind == PropertyKind::Link
                                                     ? std::vector<JSONValue>{value}
                                                     : value.GetElements();
            for (const JSONValue& link : links) {
                const std::string slug = link["page"].GetString();
                if (!slug.empty() && !site.FindPage(slug)) {
                    issues.push_back({page.slug, path, TrF("{0} names a page the site does not have: '{1}'",
                                                           block.type + "." + property.name, slug)});
                }
                if (slug.empty() && link["url"].GetString().empty()) {
                    issues.push_back({page.slug, path, TrF("{0} has a link with neither url nor page", block.type + "." + property.name)});
                }
            }
        }
    }
    for (const auto& [name, value] : block.props.GetMembers()) {
        if (!type->FindProperty(name)) {
            issues.push_back({page.slug, path, TrF("{0} does not have a property '{1}'", block.type, name)});
        }
    }
    if (!block.children.empty() && !type->acceptsChildren) {
        issues.push_back({page.slug, path, TrF("{0} takes no children", block.type)});
    }
    for (size_t i = 0; i < block.children.size(); ++i) {
        ValidateBlock(site, page, block.children[i], path + ".children[" + std::to_string(i) + "]", registry, issues);
    }
}

void ValidateMenuItems(const Site& site, const std::string& menuName, const std::vector<MenuItem>& items,
                       std::vector<ValidationIssue>& issues) {
    for (const MenuItem& item : items) {
        if (!item.page.empty() && !site.FindPage(item.page)) {
            issues.push_back({"", "menus." + menuName, TrF("'{0}' names a page the site does not have: '{1}'", item.title, item.page)});
        }
        if (item.page.empty() && item.url.empty() && item.children.empty()) {
            issues.push_back({"", "menus." + menuName, TrF("'{0}' leads nowhere", item.title)});
        }
        ValidateMenuItems(site, menuName, item.children, issues);
    }
}

} // namespace

const BlockRegistry& BlockRegistry::BuiltIn() {
    static const BlockRegistry registry = MakeBuiltIn();
    return registry;
}

std::vector<ValidationIssue> ValidateSite(const Site& site, const BlockRegistry& registry) {
    std::vector<ValidationIssue> issues;
    if (site.url.empty()) issues.push_back({"", "site", Tr("no url")});
    else if (!IsSiteAddress(site.url)) issues.push_back({"", "site", TrF("url is not an address (https://host, no trailing slash): {0}", site.url)});
    if (site.output != kOutputHtml && site.output != kOutputWasm) {
        issues.push_back({"", "site", TrF("output is neither html nor wasm: {0}", site.output)});
    }
    std::set<std::string> slugs;
    for (const Page& page : site.pages) {
        if (page.slug.empty()) issues.push_back({page.slug, "page", Tr("a page without a slug")});
        if (!slugs.insert(page.slug).second) issues.push_back({page.slug, "page", Tr("two pages with this slug")});
        if (page.title.empty()) issues.push_back({page.slug, "page", Tr("no title")});
        if (page.status != "published" && page.status != "draft" && page.status != "scheduled") {
            issues.push_back({page.slug, "page", Tr("status is not published, draft or scheduled")});
        }
        for (size_t i = 0; i < page.blocks.size(); ++i) {
            ValidateBlock(site, page, page.blocks[i], "blocks[" + std::to_string(i) + "]", registry, issues);
        }
    }
    for (const Menu& menu : site.menus) ValidateMenuItems(site, menu.name, menu.items, issues);
    return issues;
}

} // namespace UltraPress
