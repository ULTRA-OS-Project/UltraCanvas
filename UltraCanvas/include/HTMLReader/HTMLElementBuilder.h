// include/HTMLReader/HTMLElementBuilder.h
// Builds a native UltraCanvas element tree from an HTML::Document.
// Block-level markup becomes UltraCanvasContainer nodes with CSSLayout box
// properties; runs of inline content become UltraCanvasLabel nodes using
// Pango markup for bold/italic/links/inline color; <img> becomes
// UltraCanvasImageElement fed through a caller-supplied resource loader;
// <video> and <audio> become the player the host makes for them
// (BuildOptions::mediaFactory).
// The CSSLayout engine then does all measurement and layout natively —
// there is no separate HTML layout engine.
// Version: 1.21.0 - BuildResult::textRuns: every label with the nodes it shows,
//                   for an editor that changes a text in place (HTMLSourceText.h)
// Version: 1.20.0 - BuildOptions::onLinkedImageContextMenu: a right-click on a
//                   linked picture, with its href (Copy link)
// Version: 1.19.0 - BuildOptions::mediaFactory and MediaRequest: <video> and
//                   <audio> as players the host builds, sized as a browser
//                   sizes them; their fallback content without one
// Version: 1.18.0 - onLinkActivatedNewWindow: a link whose target names another
//                   window (target="_blank", <base target>) goes there
// Version: 1.17.0 - onChooseFiles (file uploads); a <label>'s text acts on its
//                   control
// Version: 1.16.0 - BuildOptions::interactiveForms / onFormSubmit and
//                   BuildResult::forms: real form widgets and FormController
// Version: 1.15.0 - runBoxes: inline elements' backgrounds and borders drawn by
//                   the label (LabelTextBox)
// Version: 1.14.0 - @import: ExpandImports puts imported sheets before the
//                   importing sheet's rules
// Version: 1.13.0 - AppendInlineSpace: an inline element's horizontal margin,
//                   border and padding as room in its run
// Version: 1.12.0 - flex and grid containers on the CSSLayout flex / grid engines:
//                  BuildContentInto, BuildItemsInto, BuildItem, EstimateContentWidth
// Version: 1.11.0 - BuildOptions::selectableText: the text can be selected across
//                  the whole tree and copied (BuildResult::textSelection)
// Version: 1.10.0 - BuildOptions::linkTooltips (a link's href as a tooltip, or not)
// Version: 1.9.0 - merged with main's 1.3.0 (a list marker carried into the item's
//                  first block)
// Version: 1.8.0 - ApplyBoxStyle: width / height are the content's (CSS content-box)
//                  unless box-sizing: border-box or `borderBoxSizes`
// Version: 1.7.0 - ApplyBorders; collapsed table borders
// Version: 1.6.0 - the gap between images is a space measured in their font
// Version: 1.5.0 - images in a block without text share a wrapping line
// Version: 1.4.0 - background-repeat
// Version: 1.3.0 - background-position
// Version: 1.2.0 - viewport width for @media; background images; margin: auto
// Version: 1.1.0 - tables on the CSSLayout table engine; inline-block boxes
// Last Modified: 2026-12-12
// Author: UltraCanvas Framework
#pragma once

#include "HTMLReader/HTMLDocument.h"
#include "HTMLReader/HTMLForms.h"
#include "HTMLReader/HTMLParser.h"
#include "HTMLReader/HTMLSourceText.h"
#include "HTMLReader/HTMLStyleResolver.h"

#include "UltraCanvasContainer.h"
#include "UltraCanvasLabel.h"
#include "UltraCanvasTextSelection.h"

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace UltraCanvas {
namespace HTML {

// One address a <video> or <audio> may play: its src="" or a <source>'s,
// as the document writes it (unresolved), with the type="" it names.
struct MediaSource {
    std::string src;
    std::string type;
};

// What a <video> or <audio> asks for (BuildOptions::mediaFactory).
struct MediaRequest {
    // The element in its document: the same pointer on every build of one
    // parsed document, so a host can hand the same player back on a rebuild
    // (a new width, pictures arriving) and playback goes on.
    const Node* node = nullptr;
    bool video = true;                 // <video>; false: <audio>
    std::vector<MediaSource> sources;  // src="" first, then the <source>s in order
    std::string poster;                // poster="" (unresolved)
    bool controls = false;
    bool autoplay = false;
    bool loop = false;
    bool muted = false;
    // The box it gets, in CSS px: CSS width / height, else the width and
    // height attributes, else a video's 640 x 360 (one side given: the
    // other at 16:9) and an audio player's 300 x 40. Narrowed to its line.
    float width = 0.f;
    float height = 0.f;
};

struct BuildOptions {
    // Base typography / colors, reading-mode overrides.
    ResolverOptions style;

    // Extra stylesheet applied after the document's own (reader settings —
    // font scale, margins — win over author CSS at equal specificity).
    std::string userCss;

    bool enableImages = true;

    // The width, in CSS px, the document is shown at: @media (min-width /
    // max-width) queries are answered for it. 0 = a desktop mail pane (800).
    float viewportWidth = 0.f;

    // Resolves an <img src> or <link href> to raw bytes. For EPUB this reads
    // from the archive; return an empty vector when the resource is missing.
    // Also used to load <link rel="stylesheet"> targets.
    std::function<std::vector<uint8_t>(const std::string& href)> resourceLoader;

    // Invoked with the raw (unresolved) href of an <a> when the user clicks
    // its text. Labels carry per-byte-range link data, so a run with several
    // links activates exactly the one under the pointer.
    std::function<void(const std::string& href)> onLinkActivated;
    // A link that asks for another window - <a target="_blank">, a target
    // naming a window ("help"), or no target under <base target="_blank"> -
    // is activated here instead, when set (a browser opens a new tab).
    // "_self", "_parent" and "_top" stay with onLinkActivated. Unset, every
    // link goes to onLinkActivated.
    std::function<void(const std::string& href)> onLinkActivatedNewWindow;
    // The link under the pointer, as it moves onto one (its href) and off it
    // (""): text links and linked pictures alike.
    std::function<void(const std::string& href)> onLinkHovered;
    // A right-click on a linked picture (<a><img></a>): its raw href and the
    // event, for the host's menu (Copy link). A text link's right-click goes
    // to the labels' selection instead (selectableText). A right-click never
    // opens the link.
    std::function<void(const std::string& href, const UCEvent& event)> onLinkedImageContextMenu;
    // Show a link's href as a tooltip while the pointer rests on it (text
    // links and linked pictures). An app that shows the address elsewhere -
    // a status line fed by onLinkHovered - turns it off.
    bool linkTooltips = true;

    // The text can be selected and copied as in a browser: every label of the
    // tree joins one UltraCanvasTextSelection (BuildResult::textSelection),
    // so a drag runs on from paragraph to paragraph, a double-click takes a
    // word, and Ctrl+C / Ctrl+A work once the text has been clicked. A text
    // link then opens when the button is released without having dragged.
    bool selectableText = false;

    // Form controls are the framework's real widgets - text inputs and areas,
    // checkboxes, radio groups, dropdowns, buttons - on the line with their
    // text, so the reader can fill a form in (caret, selection, clipboard,
    // focus). Each <form>'s controls are held by a FormController
    // (BuildResult::forms); a submit button or Enter in a field calls
    // onFormSubmit with what the form sends. Off (mail): a control is drawn
    // for display only, its value as text.
    bool interactiveForms = false;
    std::function<void(const FormSubmission& submission)> onFormSubmit;
    // An <input type=file>'s button asks for files here: the host shows its
    // file dialog (several when `multiple`, filtered by the input's accept=""
    // list as written) and calls `done` with the chosen UTF-8 paths, none
    // when cancelled. Without it the button is disabled.
    std::function<void(bool multiple, const std::string& accept,
                       std::function<void(std::vector<std::string> paths)> done)> onChooseFiles;

    // <video> and <audio>: the element that plays one, made by the host
    // (UltraCanvasWebView makes the framework's video player). It is placed
    // like a picture, by the text-align it inherits, at the request's size.
    // Unset, or when it returns null, the element's fallback content - the
    // text and links between its tags - is shown instead, as a browser that
    // cannot play it would. An <audio> without controls that does not play
    // by itself shows nothing.
    std::function<std::shared_ptr<UltraCanvasUIElement>(const MediaRequest& request)> mediaFactory;
};

// One label of the built tree and what it shows: the element whose inline
// content it is and, in order, the text nodes, <br>s and inline pictures the
// label drew (an inline element hidden by CSS is not among them). With the
// document's source, HTML::SourceText turns `parts` into the text a field
// edits and the edit back into the source - a click on the label can open
// an editor over exactly that text.
struct BuiltTextRun {
    std::shared_ptr<UltraCanvasLabel> label;
    const Node* block = nullptr;
    std::vector<SourceTextPart> parts;
};

struct BuildResult {
    std::shared_ptr<UltraCanvasContainer> root;
    std::string title;
    std::vector<std::string> warnings;
    int elementCount = 0;   // native elements created

    // With BuildOptions::selectableText, the selection every label of the
    // tree shares (keep it to offer Copy / Select All); null otherwise.
    std::shared_ptr<UltraCanvasTextSelection> textSelection;

    // id/name attribute → the native element built for (or containing) it.
    // Viewers use this to scroll to #fragment link targets.
    std::unordered_map<std::string, std::shared_ptr<UltraCanvasUIElement>> anchors;

    // With BuildOptions::interactiveForms: one controller per <form> in
    // document order (and one for controls outside every form, last, when
    // there are any). Keep them: they hold the radio groups, and Save /
    // Restore carry what was typed across a rebuild.
    std::vector<std::shared_ptr<FormController>> forms;

    // Every label built from inline content, in document order, with the
    // nodes it shows (BuiltTextRun). The nodes are the document's: they
    // live as long as it does.
    std::vector<BuiltTextRun> textRuns;
};

class ElementBuilder {
public:
    // Parse + resolve + build in one step.
    BuildResult Build(const std::string& html, const BuildOptions& options = {});

    // Build from an already parsed document (stylesheets inside the document
    // are applied automatically; linked stylesheets are fetched through
    // options.resourceLoader).
    BuildResult BuildDocument(Document& document, const BuildOptions& options = {});

private:
    BuildOptions opts;
    StyleResolver resolver;
    std::vector<std::string> warnings;
    int elementCount = 0;
    int nextId = 0;
    std::unordered_map<std::string, std::shared_ptr<UltraCanvasUIElement>> anchors;
    // A list item's marker not yet placed, handed to the item's first block
    // child (<li><div>text</div></li>) so it starts that block's first line.
    std::string carriedMarker;

    // Per-inline-run state: the rendered plain text built alongside the Pango
    // markup (same bytes the text layout reports from hit testing) and the
    // link ranges found in it.
    std::string runPlain;
    // The nodes the run shows, in order (BuiltTextRun::parts), and the runs
    // of the build so far.
    std::vector<SourceTextPart> runParts;
    std::vector<BuiltTextRun> builtRuns;
    std::vector<LabelTextLink> runLinks;
    // Of those, the hrefs whose link asks for another window
    // (onLinkActivatedNewWindow). By href: should one run link the same
    // address both ways, both open in the other window.
    std::set<std::string> runNewWindowHrefs;
    // <base target>, the target a link without one of its own has.
    std::string baseTarget;
    // Whether the link <a> asks for another window; whether `node` sits in
    // such a link.
    bool OpensNewWindow(const Node& link) const;
    bool InNewWindowLink(const Node& node) const;
    // What a click on a link calls: onLinkActivatedNewWindow for one that
    // asks for another window (when set), onLinkActivated otherwise.
    std::function<void(const std::string& href)> LinkActivator(bool newWindow) const;
    // Images flowing in the current run, at U+FFFC placeholders of runPlain.
    // A picture-less one is room (AppendInlineSpace).
    std::vector<LabelInlineImage> runImages;
    // Where the last room ends in runPlain, and the text's last character
    // before it: white space collapses across room as if it were not there.
    // Inline elements' backgrounds and borders in the current run, around
    // byte ranges of runPlain (LabelTextBox).
    std::vector<LabelTextBox> runBoxes;
    size_t runRoomEnd = std::string::npos;
    char runBeforeRoom = '\n';
    // The tallest line-height of the run's text - CSS makes a line as tall as
    // the tallest inline box on it, so <span style="line-height:40px"> in a
    // cell is a 40px line - and whether any of that text sets one. A run
    // where none does keeps the font's own line spacing.
    float runLineHeightPx = 0.f;
    bool runLineHeightSet = false;
    // Notes the line-height `style` gives a piece of visible text of the run.
    void NoteRunLineHeight(const ComputedStyle& style);

    // The width of a space in a style's font, in px - the gap between two
    // images a space apart. Measured on a small offscreen context made on
    // first use, cached per font.
    float SpaceWidth(const ComputedStyle& style);
    std::shared_ptr<IRenderContext> measureContext;
    std::unordered_map<std::string, float> spaceWidths;

    std::string MakeId(const std::string& hint);

    // All containers in the built tree scroll via the host's scroll view, so
    // this creates them with their own scrollbars disabled.
    std::shared_ptr<UltraCanvasContainer> MakeContainer(const std::string& hint);

    std::shared_ptr<UltraCanvasContainer> BuildBlock(Node& element);
    // A box's content by its layout mode: normal flow (BuildChildrenInto) or,
    // for display: flex / grid, its items (BuildItemsInto).
    void BuildContentInto(UltraCanvasContainer& parent, Node& element);
    void BuildChildrenInto(UltraCanvasContainer& parent, Node& element,
                           int listItemIndex = -1);
    // A flex or grid container: `parent` laid out by the CSSLayout flex or
    // grid engine, every child element an item of its own (blockified, as CSS
    // does: a <span> or <a> item is a box) and every run of text between them
    // an anonymous item; whitespace between items renders nothing.
    void BuildItemsInto(UltraCanvasContainer& parent, Node& element);
    // One flex / grid item built from an element, at its own size (no 100%
    // width) with its margins as real margins. Null when it shows nothing.
    std::shared_ptr<UltraCanvasUIElement> BuildItem(Node& element);
    // The content width of `element` estimated before layout, from the
    // viewport down through its ancestors' widths, margins, padding and
    // borders: what repeat(auto-fill, ...) is counted against.
    float EstimateContentWidth(const Node& element) const;
    // `blockNode` is the element whose content the run is: a text node whose
    // parent is some other element (an inline the builder looked through,
    // because it wraps a block) takes that element's formatting.
    std::shared_ptr<UltraCanvasLabel> BuildInlineRun(
        const std::vector<Node*>& run, const ComputedStyle& blockStyle,
        const std::string& markerPrefix, const Node* blockNode = nullptr);
    // Whether a block's inline content has text of its own (not only images
    // and whitespace): then its images flow in that text, as in a browser;
    // otherwise its images go on lines of their own - side by side on a
    // shared, wrapping line while only whitespace separates them.
    bool HasInlineText(const Node& element) const;

    // An image on a line of its own (a wrapping row the next images can
    // join), placed by the text-align it inherits.
    // `linkHref` makes it clickable (an image inside <a href>).
    std::shared_ptr<UltraCanvasUIElement> BuildImage(Node& element,
                                                     const std::string& linkHref = "");
    std::shared_ptr<UltraCanvasUIElement> BuildRule(Node& element);
    // A <video> or <audio> through opts.mediaFactory, on a line of its own
    // placed as a picture's (the row), or null: its fallback content then.
    // `player` is the factory's element itself.
    std::shared_ptr<UltraCanvasUIElement> BuildMedia(Node& element,
                                                     std::shared_ptr<UltraCanvasUIElement>* player = nullptr);
    bool IsMedia(const Node& node) const;
    // A <table> (or display: table) on the CSSLayout table engine: one cell
    // element per <td>/<th> at its row / column / spans, columns shared by
    // every row. A table narrower than its line is placed by its align
    // attribute or the text-align it inherits, unless `inlineBox` (it then
    // sits in a line of inline content, which places it).
    std::shared_ptr<UltraCanvasContainer> BuildTable(Node& element, bool inlineBox = false);
    // An inline-block with a box of its own (background, border, padding,
    // width - a mail "button"), or an inline element holding a block or a
    // table: a shrink-to-fit box on the line, beside the text around it.
    std::shared_ptr<UltraCanvasUIElement> BuildInlineBox(Node& element);
    bool NeedsInlineBox(const Node& element) const;
    bool HasBlockDescendant(const Node& element) const;
    // Display-only render of a form control (input/textarea/button/select):
    // a styled box showing its value/label. Returns null for hidden inputs.
    std::shared_ptr<UltraCanvasContainer> BuildFormControl(Node& element);
    // BuildOptions::interactiveForms: the control as a real widget, sized
    // as a browser sizes it (CSS width / height, else size / cols / rows
    // and the font), registered with its form's controller. Null for a
    // hidden input (registered, not shown).
    std::shared_ptr<UltraCanvasUIElement> BuildFormWidget(Node& element);
    FormController& FormFor(const Node& control);
    static bool IsFormControl(const Node& node);
    bool ContainsFormControl(const Node& node) const;
    // The controls the <label>s of this build act on: a label's text is a
    // quiet link to "#ucform-label:<n>", n indexing `targets`; a click looks
    // its control up in `controls` (filled as the widgets are built).
    struct LabelTargets {
        std::vector<const Node*> targets;
        std::unordered_map<const Node*, std::pair<std::weak_ptr<FormController>, int>> controls;
    };
    std::shared_ptr<LabelTargets> labelTargets;
    // The control a <label> is for (its for="id", else the first control in
    // it); -1 when none. The index is into labelTargets->targets.
    int LabelTargetIndex(const Node& label);
    Document* currentDocument = nullptr;
    std::vector<std::shared_ptr<FormController>> builtForms;
    std::unordered_map<const Node*, std::shared_ptr<FormController>> formByNode;
    std::shared_ptr<FormController> formless;

    // `css` with the sheets its @import rules name (fetched through
    // opts.resourceLoader, read relative to `sheetHref`) put in front of its
    // own rules, each in an @media block when its import names media. At
    // most kMaxImportDepth deep and kMaxImportedSheets in all; a sheet is
    // imported once.
    std::string ExpandImports(const std::string& css, const std::string& sheetHref,
                              int depth, std::vector<std::string>& seen);
    static constexpr int kMaxImportDepth = 8;
    static constexpr size_t kMaxImportedSheets = 64;

    void AppendInlineMarkup(const Node& node, const ComputedStyle& runStyle,
                            bool preserveWhitespace, std::string& out);
    // `px` of empty room in the run (an inline element's margin, border and
    // padding on one side): a picture-less U+FFFC placeholder that wide,
    // joined to the text after it (glueAfter) or before it by a WORD JOINER,
    // so a line does not break between the room and its element.
    void AppendInlineSpace(float px, bool glueAfter, std::string& out);
    // Pango markup that turns `runStyle` text into `style` text (bold, size,
    // color, ...); `tag` adds <sub>/<sup>.
    // withBackground: the element's background as a Pango background (an
    // inline element in a run gets a LabelTextBox instead).
    static void StyleWrap(const ComputedStyle& style, const ComputedStyle& runStyle,
                          std::string& prefix, std::string& suffix,
                          const std::string& tag = std::string(), bool withBackground = true);

    // Maps the node's id (and <a name>) to the built element in `anchors`,
    // recursing into `node`'s subtree when deep is true.
    void RegisterAnchors(const Node& node,
                         const std::shared_ptr<UltraCanvasUIElement>& element,
                         bool deep = false);

    // Horizontal margins fold into padding unless `realMargins` (an inline
    // box, whose background must not reach into its margin). width / height
    // size the content, as CSS's content-box does, unless the style says
    // box-sizing: border-box or the caller sizes the box as a whole
    // (`borderBoxSizes`: tables and their cells, as browsers size them, and
    // images, which set up their own content box).
    void ApplyBoxStyle(UltraCanvasUIElement& target, const ComputedStyle& style,
                       bool fillWidth = true, bool realMargins = false,
                       bool borderBoxSizes = false);
    // The border sides and radius of a style (ApplyBoxStyle calls it; a
    // collapsed table's cells call it once their shared edges are settled).
    void ApplyBorders(UltraCanvasUIElement& target, const ComputedStyle& style);
    // `runLineHeightPx` > 0: the line height of an inline run whose text
    // sets its own (BuildInlineRun), in place of the block's.
    void ConfigureLabel(UltraCanvasLabel& label, const ComputedStyle& style,
                        bool noWrap = false, float runLineHeightPx = 0.f);
    // background-image: the first url() layer that loads, drawn under the
    // box's content (an out-of-flow image element filling it), fitted by that
    // layer's background-size, placed by its background-position and tiled
    // by its background-repeat.
    void ApplyBackgroundImage(UltraCanvasContainer& box, const ComputedStyle& style);
    // A box narrower than its line (width / max-width) with margin-left and /
    // or margin-right auto: centred (or pushed right) in a full-width row.
    std::shared_ptr<UltraCanvasUIElement> PlaceByAutoMargins(
        std::shared_ptr<UltraCanvasUIElement> box, const ComputedStyle& style);

    static std::string MarkerText(ListMarker marker, int index);
};

// One-call convenience mirroring the old ConvertHTMLToElements API.
inline std::shared_ptr<UltraCanvasContainer> BuildElementsFromHTML(
    const std::string& html, const BuildOptions& options = {}) {
    ElementBuilder builder;
    return builder.Build(html, options).root;
}

} // namespace HTML
} // namespace UltraCanvas
