// Plugins/Diagrams/UltraCanvasNodeDiagram.cpp
// Interactive Node Diagram component implementation
// Version: 2.6.0 - selection, hover and viewport in the theme's accent where the style keeps the stock blue
// Version: 2.5.0
// Last Modified: 2026-11-16
// Author: UltraCanvas Framework
//
// See header for full changelog (2.0.6 + 2.0.5 + 2.0.4 + 2.0.3 + 2.0.2 + 2.0.1 patches + 2.0.0 mayor).

#include "Plugins/Diagrams/UltraCanvasNodeDiagram.h"
#include "UltraCanvasTheme.h"
#include "UltraCanvasImage.h"
#include "UltraCanvasTextUtils.h"   // TryParseFloat / ParseFloatClassic - dot-decimal, non-throwing
#include <locale>
#include <sstream>
#include <iomanip>
#include <cmath>
#include <algorithm>
#include <random>
#include <cstdio>

namespace UltraCanvas {

// =============================================================================
// CONSTANTS
// =============================================================================

static constexpr double NODE_DIAGRAM_PI = 3.14159265358979323846f;
static constexpr double HANDLE_HIT_TOLERANCE = 4.0f;  // Extra pixels around handle for easier targeting
static constexpr double LINK_HIT_TOLERANCE = 8.0f;    // World pixels distance to link line

// =============================================================================
// SHAPE GEOMETRY shared by the drawing, the hit test and the link ends (2.5.0)
// =============================================================================

namespace {

// The ten points of the star, the first at the top.
std::vector<Point2Dd> StarPoints(const NodeDiagramNode& node) {
    const double cx = node.x + node.width / 2.0, cy = node.y + node.height / 2.0;
    const double outerR = std::min(node.width, node.height) / 2.0, innerR = outerR * 0.4;
    std::vector<Point2Dd> pts;
    pts.reserve(10);
    for (int i = 0; i < 10; ++i) {
        const double angle = i * 36.0 * NODE_DIAGRAM_PI / 180.0 - NODE_DIAGRAM_PI / 2.0;
        const double r = (i % 2 == 0) ? outerR : innerR;
        pts.emplace_back(cx + r * std::cos(angle), cy + r * std::sin(angle));
    }
    return pts;
}

// The six points of the hexagon, pointed left and right.
std::vector<Point2Dd> HexagonPoints(const NodeDiagramNode& node) {
    const double cx = node.x + node.width / 2.0, cy = node.y + node.height / 2.0;
    std::vector<Point2Dd> pts;
    pts.reserve(6);
    for (int i = 0; i < 6; ++i) {
        const double angle = i * 60.0 * NODE_DIAGRAM_PI / 180.0;
        pts.emplace_back(cx + node.width / 2.0 * std::cos(angle), cy + node.height / 2.0 * std::sin(angle));
    }
    return pts;
}

// The cloud: a flat base and three lobes over it, as the boxes of four
// ellipses that together fill `box` from edge to edge.
std::vector<Rect2Dd> CloudLobes(const Rect2Dd& box) {
    const double x = box.x, y = box.y, w = box.width, h = box.height;
    return {
        Rect2Dd(x + w * 0.06, y + h * 0.46, w * 0.88, h * 0.54),   // base
        Rect2Dd(x,            y + h * 0.30, w * 0.42, h * 0.52),   // left
        Rect2Dd(x + w * 0.22, y,            w * 0.46, h * 0.66),   // top
        Rect2Dd(x + w * 0.56, y + h * 0.20, w * 0.44, h * 0.58),   // right
    };
}

bool PointInEllipseBox(const Rect2Dd& box, const Point2Dd& p) {
    if (box.width <= 0.0 || box.height <= 0.0) return false;
    const double nx = (p.x - (box.x + box.width / 2.0)) / (box.width / 2.0);
    const double ny = (p.y - (box.y + box.height / 2.0)) / (box.height / 2.0);
    return nx * nx + ny * ny <= 1.0;
}

bool PointInPolygon(const std::vector<Point2Dd>& pts, const Point2Dd& p) {
    bool inside = false;
    for (size_t i = 0, j = pts.size() - 1; i < pts.size(); j = i++) {
        if ((pts[i].y > p.y) != (pts[j].y > p.y) &&
            p.x < (pts[j].x - pts[i].x) * (p.y - pts[i].y) / (pts[j].y - pts[i].y) + pts[i].x) {
            inside = !inside;
        }
    }
    return inside;
}

// A cluster title outside its box takes no room from it.
bool IsOutsideLabel(GroupLabelPosition position) {
    switch (position) {
        case GroupLabelPosition::OutsideTopLeft:
        case GroupLabelPosition::OutsideTopCenter:
        case GroupLabelPosition::OutsideTopRight:
        case GroupLabelPosition::OutsideBottomLeft:
        case GroupLabelPosition::OutsideBottomCenter:
        case GroupLabelPosition::OutsideBottomRight:
        case GroupLabelPosition::OutsideLeftTop:
        case GroupLabelPosition::OutsideLeftBottom:
        case GroupLabelPosition::OutsideRightTop:
        case GroupLabelPosition::OutsideRightBottom:
            return true;
        default:
            return false;
    }
}

// Where a title of textW x textH is drawn for a box: inside, `margin` from
// its edges; outside, `margin` clear of the edge it sits on and flush with
// the box's corner.
Point2Dd GroupTitleOrigin(GroupLabelPosition position, const Rect2Dd& box,
                          double textW, double textH, double margin) {
    const double left = box.x, right = box.x + box.width;
    const double top = box.y, bottom = box.y + box.height;
    const double centre = box.x + (box.width - textW) * 0.5;
    switch (position) {
        case GroupLabelPosition::TopCenter:           return {centre, top + margin};
        case GroupLabelPosition::TopRight:            return {right - textW - margin, top + margin};
        case GroupLabelPosition::BottomLeft:          return {left + margin, bottom - textH - margin};
        case GroupLabelPosition::BottomCenter:        return {centre, bottom - textH - margin};
        case GroupLabelPosition::BottomRight:         return {right - textW - margin, bottom - textH - margin};
        case GroupLabelPosition::OutsideTopLeft:      return {left, top - textH - margin};
        case GroupLabelPosition::OutsideTopCenter:    return {centre, top - textH - margin};
        case GroupLabelPosition::OutsideTopRight:     return {right - textW, top - textH - margin};
        case GroupLabelPosition::OutsideBottomLeft:   return {left, bottom + margin};
        case GroupLabelPosition::OutsideBottomCenter: return {centre, bottom + margin};
        case GroupLabelPosition::OutsideBottomRight:  return {right - textW, bottom + margin};
        case GroupLabelPosition::OutsideLeftTop:      return {left - textW - margin, top};
        case GroupLabelPosition::OutsideLeftBottom:   return {left - textW - margin, bottom - textH};
        case GroupLabelPosition::OutsideRightTop:     return {right + margin, top};
        case GroupLabelPosition::OutsideRightBottom:  return {right + margin, bottom - textH};
        case GroupLabelPosition::TopLeft:
        default:                                      return {left + margin, top + margin};
    }
}

} // namespace

// =============================================================================
// CONSTRUCTOR
// =============================================================================

UltraCanvasNodeDiagram::UltraCanvasNodeDiagram(const std::string& id,
                                                int x, int y, int width, int height)
    : UltraCanvasUIElement(id, x, y, width, height) {
    viewport.SetViewportSize(width, height);
    // Repaint each eased step of a wheel zoom, so it glides instead of
    // stepping (see UltraCanvasDiagramViewport::ZoomAtPoint).
    viewport.SetRepaintCallback([this] { RequestRedraw(); });
    ApplyDefaultTheme();
}

// =============================================================================
// NODE MANAGEMENT - SIMPLE API
// =============================================================================

void UltraCanvasNodeDiagram::AddNode(const std::string& id, const std::string& label, double x, double y) {
    // 2.0.1: Default size 60 (was 40). 40px-diameter circles cropped labels
    // longer than ~5 chars at the default 11pt bold font. 60 fits "Charlie".
    AddNode(id, label, x, y, 60.0f);
}

void UltraCanvasNodeDiagram::AddNode(const std::string& id, const std::string& label, double x, double y, double size) {
    AddNode(id, label, x, y, size, size);
}

void UltraCanvasNodeDiagram::AddNode(const std::string& id, const std::string& label,
                                      double x, double y, double width, double height) {
    if (nodes.find(id) != nodes.end()) return;
    
    NodeDiagramNode node(id, label);
    node.x = x;
    node.y = y;
    node.width = width;
    node.height = height;
    
    // Apply theme-based default colors
    switch (theme) {
        case NodeDiagramTheme::Professional:
            node.fillColor = Color(80, 140, 200, 255);
            node.borderColor = Color(40, 80, 120, 255);
            break;
        case NodeDiagramTheme::Colorful:
            {
                size_t colorIndex = nodes.size() % 8;
                Color colors[] = {
                    Color(220, 80, 80, 255),
                    Color(80, 200, 80, 255),
                    Color(80, 80, 220, 255),
                    Color(220, 220, 80, 255),
                    Color(220, 80, 220, 255),
                    Color(80, 220, 220, 255),
                    Color(255, 140, 0, 255),
                    Color(140, 80, 255, 255)
                };
                node.fillColor = colors[colorIndex];
                node.borderColor = Color(60, 60, 60, 255);
            }
            break;
        case NodeDiagramTheme::Minimal:
            node.fillColor = Color(255, 255, 255, 255);
            node.borderColor = Color(0, 0, 0, 255);
            node.textColor = Color(0, 0, 0, 255);
            break;
        case NodeDiagramTheme::Dark:
            node.fillColor = Color(50, 50, 60, 255);
            node.borderColor = Color(100, 100, 120, 255);
            node.textColor = Color(220, 220, 220, 255);
            break;
        default:
            break;
    }
    
    // 2.2.0: remember the authored size so a later switch back to
    // NodeSizeMode::Fixed can restore it exactly.
    node.baseWidth  = width;
    node.baseHeight = height;

    nodes[id] = node;
    nodeOrder.push_back(id);
    InvalidateDegreeCache();
    InvalidateLabelFit();   // 2.4.0: the next frame grows it for its label if it must
    RequestRedraw();
}

// NEW in 2.0.0: Verbose API
void UltraCanvasNodeDiagram::AddNode(const NodeDiagramNode& node) {
    if (node.id.empty() || nodes.find(node.id) != nodes.end()) return;
    nodes[node.id] = node;
    // 2.2.0: capture the authored size when the caller did not set it.
    NodeDiagramNode& stored = nodes[node.id];
    if (stored.baseWidth  <= 0.0) stored.baseWidth  = stored.width;
    if (stored.baseHeight <= 0.0) stored.baseHeight = stored.height;
    nodeOrder.push_back(node.id);
    InvalidateDegreeCache();
    InvalidateLabelFit();   // 2.4.0
    RequestRedraw();
}

void UltraCanvasNodeDiagram::RemoveNode(const std::string& id) {
    auto it = nodes.find(id);
    if (it == nodes.end()) return;
    
    // Remove dependent links
    links.erase(
        std::remove_if(links.begin(), links.end(),
            [&id](const NodeDiagramLink& link) {
                return link.sourceNodeId == id || link.targetNodeId == id;
            }),
        links.end()
    );
    
    nodes.erase(it);
    nodeOrder.erase(std::remove(nodeOrder.begin(), nodeOrder.end(), id), nodeOrder.end());

    selectedNodes.erase(id);
    if (selectedNodeId == id) selectedNodeId.clear();

    // 2.2.0: drop the node from any cluster it belonged to, so the group box
    // stops reserving space for a node that no longer exists.
    for (auto& group : groups) {
        group.nodeIds.erase(std::remove(group.nodeIds.begin(), group.nodeIds.end(), id),
                            group.nodeIds.end());
    }
    InvalidateDegreeCache();

    RequestRedraw();
}

void UltraCanvasNodeDiagram::UpdateNodePosition(const std::string& id, double x, double y) {
    auto* node = GetNode(id);
    if (node) {
        node->x = x;
        node->y = y;
        RequestRedraw();
    }
}

void UltraCanvasNodeDiagram::UpdateNodeLabel(const std::string& id, const std::string& label) {
    auto* node = GetNode(id);
    if (node) {
        node->label = label;
        InvalidateLabelFit();   // 2.4.0: a longer name may need a larger node
        RequestRedraw();
    }
}

void UltraCanvasNodeDiagram::SetNodeColor(const std::string& id, const Color& fillColor, const Color& borderColor) {
    auto* node = GetNode(id);
    if (node) {
        node->fillColor = fillColor;
        node->borderColor = borderColor;
        RequestRedraw();
    }
}

void UltraCanvasNodeDiagram::SetNodeShape(const std::string& id, NodeShape shape) {
    auto* node = GetNode(id);
    if (node) {
        node->shape = shape;
        InvalidateLabelFit();   // 2.4.0: a diamond holds less text than a square
        RequestRedraw();
    }
}

void UltraCanvasNodeDiagram::PinNode(const std::string& id, bool pinned) {
    auto* node = GetNode(id);
    if (node) node->isPinned = pinned;
}

// NEW in 2.5.0: the paragraph beside a node.
void UltraCanvasNodeDiagram::SetNodeAnnotation(const std::string& id, const std::string& text,
                                               NodeAnnotationPosition position) {
    auto it = nodes.find(id);
    if (it == nodes.end()) return;
    it->second.annotation = text;
    it->second.annotationPosition = position;
    RequestRedraw();
}

Rect2Dd UltraCanvasNodeDiagram::GetNodeAnnotationBounds(const std::string& id) const {
    auto it = nodes.find(id);
    if (it == nodes.end()) return Rect2Dd(0.0, 0.0, 0.0, 0.0);
    return ComputeAnnotationBounds(it->second, nullptr);
}

double UltraCanvasNodeDiagram::AnnotationFontSize(const NodeDiagramNode& node) const {
    return node.annotationFontSize > 0.0 ? node.annotationFontSize : style.baseFontSize * 0.85;
}

// The annotation's box: the wrapped text's size, set against the side of the
// node it belongs to. Beside the node it is centred on the node's height
// while it is the shorter of the two and starts at the node's top once it is
// the longer; above and below it is centred on the node's width.
Rect2Dd UltraCanvasNodeDiagram::ComputeAnnotationBounds(const NodeDiagramNode& node,
                                                        IRenderContext* ctx) const {
    if (node.annotation.empty()) return Rect2Dd(0.0, 0.0, 0.0, 0.0);
    const double fontSize = AnnotationFontSize(node);
    const double maxWidth = std::max(20.0, node.annotationMaxWidth);

    double textW = 0.0, textH = 0.0;
    if (!ctx) ctx = GetRenderContext();
    if (ctx) {
        ctx->PushState();
        ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
        ctx->SetFontSize(fontSize);
        ctx->SetTextWrap(TextWrap::WrapWord);
        const Size2Di dim = ctx->GetTextDimensions(node.annotation, Size2Di(static_cast<int>(maxWidth), 0));
        ctx->PopState();
        textW = std::min<double>(dim.width, maxWidth);
        textH = dim.height;
    } else {
        // No window yet: the words wrapped greedily at an average glyph
        // width. The first frame measures with the font.
        const double charW = fontSize * 0.55;
        const int perLine = std::max(1, static_cast<int>(maxWidth / charW));
        int lines = 1, column = 0, word = 0, widest = 0;
        auto endWord = [&]() {
            if (word == 0) return;
            if (column > 0 && column + 1 + word > perLine) { ++lines; column = 0; }
            column += (column > 0 ? 1 : 0) + word;
            while (column > perLine) { ++lines; column -= perLine; widest = perLine; }
            widest = std::max(widest, column);
            word = 0;
        };
        for (unsigned char c : node.annotation) {
            if (c == '\n') { endWord(); ++lines; column = 0; }
            else if (c == ' ' || c == '\t') endWord();
            else if ((c & 0xC0) != 0x80) ++word;
        }
        endWord();
        textW = std::min(maxWidth, std::ceil(widest * charW));
        textH = std::ceil(lines * fontSize * 1.3);
    }
    if (textW <= 0.0 || textH <= 0.0) return Rect2Dd(0.0, 0.0, 0.0, 0.0);

    const double gap = std::max(0.0, node.annotationGap);
    const double besideY = textH <= node.height ? node.y + (node.height - textH) * 0.5 : node.y;
    switch (node.annotationPosition) {
        case NodeAnnotationPosition::Left:
            return Rect2Dd(node.x - gap - textW, besideY, textW, textH);
        case NodeAnnotationPosition::Top:
            return Rect2Dd(node.x + (node.width - textW) * 0.5, node.y - gap - textH, textW, textH);
        case NodeAnnotationPosition::Bottom:
            return Rect2Dd(node.x + (node.width - textW) * 0.5, node.y + node.height + gap, textW, textH);
        case NodeAnnotationPosition::Right:
        default:
            return Rect2Dd(node.x + node.width + gap, besideY, textW, textH);
    }
}

NodeDiagramNode* UltraCanvasNodeDiagram::GetNode(const std::string& id) {
    auto it = nodes.find(id);
    return (it != nodes.end()) ? &it->second : nullptr;
}

const NodeDiagramNode* UltraCanvasNodeDiagram::GetNode(const std::string& id) const {
    auto it = nodes.find(id);
    return (it != nodes.end()) ? &it->second : nullptr;
}

std::vector<std::string> UltraCanvasNodeDiagram::GetAllNodeIds() const {
    return std::vector<std::string>(nodeOrder.begin(), nodeOrder.end());
}

// NEW in 2.0.0: Handle management
void UltraCanvasNodeDiagram::AddHandle(const std::string& nodeId, const NodeHandle& handle) {
    auto* node = GetNode(nodeId);
    if (node) {
        node->handles.push_back(handle);
        RequestRedraw();
    }
}

void UltraCanvasNodeDiagram::AddDefaultHandles(const std::string& nodeId) {
    auto* node = GetNode(nodeId);
    if (!node) return;
    node->handles.clear();
    node->handles.push_back(NodeHandle("target", HandleType::Target, HandlePosition::Left));
    node->handles.push_back(NodeHandle("source", HandleType::Source, HandlePosition::Right));
    RequestRedraw();
}

void UltraCanvasNodeDiagram::RemoveHandle(const std::string& nodeId, const std::string& handleId) {
    auto* node = GetNode(nodeId);
    if (!node) return;
    node->handles.erase(
        std::remove_if(node->handles.begin(), node->handles.end(),
            [&handleId](const NodeHandle& h) { return h.id == handleId; }),
        node->handles.end()
    );
    RequestRedraw();
}

NodeHandle* UltraCanvasNodeDiagram::GetHandle(const std::string& nodeId, const std::string& handleId) {
    auto* node = GetNode(nodeId);
    if (!node) return nullptr;
    for (auto& h : node->handles) {
        if (h.id == handleId) return &h;
    }
    return nullptr;
}

// =============================================================================
// LINK MANAGEMENT - SIMPLE API
// =============================================================================

void UltraCanvasNodeDiagram::AddLink(const std::string& id, const std::string& sourceId, const std::string& targetId) {
    if (nodes.find(sourceId) == nodes.end() || nodes.find(targetId) == nodes.end()) {
        return;
    }
    NodeDiagramLink link(id, sourceId, targetId);
    link.style = defaultLinkStyle;
    links.push_back(link);
    InvalidateDegreeCache();   // 2.2.0
    RequestRedraw();
}

void UltraCanvasNodeDiagram::AddLink(const std::string& id, const std::string& sourceId,
                                     const std::string& targetId, const Color& lineColor) {
    AddLink(id, sourceId, targetId);
    SetLinkColor(id, lineColor);
}

// NEW in 2.0.0: Verbose API
void UltraCanvasNodeDiagram::AddLink(const NodeDiagramLink& link) {
    if (link.id.empty() ||
        nodes.find(link.sourceNodeId) == nodes.end() ||
        nodes.find(link.targetNodeId) == nodes.end()) {
        return;
    }
    // Check duplicate id
    for (const auto& existing : links) {
        if (existing.id == link.id) return;
    }
    links.push_back(link);
    InvalidateDegreeCache();   // 2.2.0
    RequestRedraw();
}

void UltraCanvasNodeDiagram::RemoveLink(const std::string& id) {
    links.erase(
        std::remove_if(links.begin(), links.end(),
            [&id](const NodeDiagramLink& link) { return link.id == id; }),
        links.end()
    );
    selectedLinks.erase(id);
    if (selectedLinkId == id) selectedLinkId.clear();
    InvalidateDegreeCache();   // 2.2.0
    RequestRedraw();
}

void UltraCanvasNodeDiagram::RemoveLink(const std::string& sourceId, const std::string& targetId) {
    links.erase(
        std::remove_if(links.begin(), links.end(),
            [&sourceId, &targetId](const NodeDiagramLink& link) {
                return (link.sourceNodeId == sourceId && link.targetNodeId == targetId);
            }),
        links.end()
    );
    InvalidateDegreeCache();   // 2.2.0
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetLinkColor(const std::string& id, const Color& color) {
    for (auto& link : links) {
        if (link.id == id) {
            link.lineColor = color;
            RequestRedraw();
            break;
        }
    }
}

void UltraCanvasNodeDiagram::SetLinkWidth(const std::string& id, double width) {
    for (auto& link : links) {
        if (link.id == id) {
            link.lineWidth = width;
            RequestRedraw();
            break;
        }
    }
}

void UltraCanvasNodeDiagram::SetLinkLabel(const std::string& id, const std::string& label) {
    for (auto& link : links) {
        if (link.id == id) {
            link.label = label;
            RequestRedraw();
            break;
        }
    }
}

void UltraCanvasNodeDiagram::SetLinkStyle(const std::string& id, LinkStyle s) {
    for (auto& link : links) {
        if (link.id == id) {
            link.style = s;
            RequestRedraw();
            break;
        }
    }
}

// NEW in 2.5.0: path highlighting.
int UltraCanvasNodeDiagram::HighlightPath(const std::vector<std::string>& nodeIds,
                                          const Color& color, double width) {
    int marked = 0;
    for (size_t i = 1; i < nodeIds.size(); ++i) {
        const std::string& a = nodeIds[i - 1];
        const std::string& b = nodeIds[i];
        for (auto& link : links) {
            const bool joins = (link.sourceNodeId == a && link.targetNodeId == b) ||
                               (link.sourceNodeId == b && link.targetNodeId == a);
            if (!joins) continue;
            link.highlighted = true;
            link.highlightColor = color;
            link.highlightWidth = std::max(0.5, width);
            ++marked;
        }
    }
    if (marked > 0) RequestRedraw();
    return marked;
}

void UltraCanvasNodeDiagram::HighlightLink(const std::string& id, const Color& color, double width) {
    NodeDiagramLink* link = GetLink(id);
    if (!link) return;
    link->highlighted = true;
    link->highlightColor = color;
    link->highlightWidth = std::max(0.5, width);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ClearLinkHighlight(const std::string& id) {
    NodeDiagramLink* link = GetLink(id);
    if (!link || !link->highlighted) return;
    link->highlighted = false;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ClearHighlights() {
    for (auto& link : links) link.highlighted = false;
    RequestRedraw();
}

// NEW in 2.5.0: the world points a link passes through.
void UltraCanvasNodeDiagram::SetLinkWaypoints(const std::string& id, const std::vector<Point2Dd>& waypoints) {
    NodeDiagramLink* link = GetLink(id);
    if (!link) return;
    link->waypoints = waypoints;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::AddLinkWaypoint(const std::string& id, const Point2Dd& waypoint) {
    NodeDiagramLink* link = GetLink(id);
    if (!link) return;
    link->waypoints.push_back(waypoint);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ClearLinkWaypoints(const std::string& id) {
    NodeDiagramLink* link = GetLink(id);
    if (!link || link->waypoints.empty()) return;
    link->waypoints.clear();
    RequestRedraw();
}

std::vector<std::string> UltraCanvasNodeDiagram::GetHighlightedLinkIds() const {
    std::vector<std::string> ids;
    for (const auto& link : links) {
        if (link.highlighted) ids.push_back(link.id);
    }
    return ids;
}

NodeDiagramLink* UltraCanvasNodeDiagram::GetLink(const std::string& id) {
    for (auto& link : links) {
        if (link.id == id) return &link;
    }
    return nullptr;
}

std::vector<std::string> UltraCanvasNodeDiagram::GetAllLinkIds() const {
    std::vector<std::string> ids;
    ids.reserve(links.size());
    for (const auto& link : links) {
        ids.push_back(link.id);
    }
    return ids;
}

// =============================================================================
// LAYOUT
// =============================================================================

void UltraCanvasNodeDiagram::SetLayout(NodeDiagramLayout newLayout) {
    layout = newLayout;
}

void UltraCanvasNodeDiagram::RunLayout() {
    // 2.2.0: size the nodes before laying them out - the anti-overlap pass
    // separates nodes by their bounding-box radii, so it needs the final sizes
    // or a freshly grown hub will still be clipping its neighbours.
    // 2.4.0: that includes the size a label needs, in every sizing mode.
    SizeNodes();

    switch (layout) {
        case NodeDiagramLayout::ForceDirected:
            RunForceDirectedLayout(style.iterations);
            break;
        case NodeDiagramLayout::Circular:
            ApplyCircularLayout();
            ResolveOverlaps(6.0);   // 2.4.0: a ring of wide nodes overlaps at the sides
            break;
        case NodeDiagramLayout::Grid:
            ApplyGridLayout();
            ResolveOverlaps(6.0);   // 2.4.0: cells are the element's share, not the node's size
            break;
        case NodeDiagramLayout::Hierarchical:
            if (!nodes.empty()) {
                ApplyHierarchicalLayout(nodes.begin()->first);
                ResolveOverlaps(6.0);   // 2.4.0: levels are 100 apart, whatever the nodes' width
            }
            break;
        default:
            break;
    }
    // 2.4.0: cluster boxes apart from each other, like the nodes.
    SeparateGroups(8.0);
    // 2.0.1: Auto-fit so the user never sees a stranded cluster in the corner.
    // FitView is safe even with bounds==0 (early returns) and respects user pan
    // afterwards via SetPanOffset.
    if (autoFitOnLayout && !nodes.empty()) {
        FitView();
        // 2.4.0: a cluster box makes room for its title at the zoom the fit
        // just chose, so the boxes are separated once more at that zoom.
        SettleGroups(true);
        // Sizes from the estimate (no window yet) are corrected on the first
        // frame; the view is fitted again then.
        if (labelFitDirty) refitViewAfterMeasure = true;
    }
    RequestRedraw();
}

void UltraCanvasNodeDiagram::RunForceDirectedLayout(int iterations) {
    if (nodes.empty()) return;
    
    // 2.0.1: Bounds may not yet be set when the user calls RunLayout() right
    // after AddNode (parent layout pass hasn't run). Use a sane fallback so the
    // simulation always has a finite area to converge in.
    double width  = static_cast<double>(finalBounds.width);
    double height = static_cast<double>(finalBounds.height);
    if (width  < 100.0f) width  = 800.0f;
    if (height < 100.0f) height = 600.0f;
    double centerX = width  / 2.0f;
    double centerY = height / 2.0f;

    // 2.4.0: the simulation's area grows with what is in it. Forty nodes of
    // a hundred pixels do not fit an 800 x 600 element, and holding them in
    // it (the old clamp) left them piled up for the overlap pass to scatter
    // through each other's clusters. The area is at least three times the
    // nodes' own, about the element's centre; the view fits it afterwards.
    {
        double area = 0.0;
        for (const auto& pair : nodes) area += (pair.second.width + 12.0) * (pair.second.height + 12.0);
        const double side = std::sqrt(area * 3.0);
        width  = std::max(width, side);
        height = std::max(height, side);
    }
    const double minX = centerX - width  / 2.0 + 30.0, maxX = centerX + width  / 2.0 - 30.0;
    const double minY = centerY - height / 2.0 + 30.0, maxY = centerY + height / 2.0 - 30.0;

    // The half-size a node keeps others out of: springs rest beyond it and
    // the repulsion counts from it, so a wide node is as far from its
    // neighbours as a narrow one, border to border.
    auto radiusOf = [](const NodeDiagramNode& n) { return 0.5 * std::max(n.width, n.height); };
    
    // 2.0.4: DETERMINISTIC circular initialization. The previous version used
    // rand() (never seeded -> first call always gave the same arrangement, but
    // the algorithm sometimes settled into a local minimum with overlapping
    // nodes). Placing nodes evenly on a ring gives the repulsion forces a
    // symmetric starting point so they fan out reliably.
    // 2.4.0: the members of a group go on the ring together, so the cohesion
    // gathers them where they are instead of dragging them through the
    // other clusters.
    {
        std::vector<NodeDiagramNode*> ring;
        ring.reserve(nodes.size());
        std::set<std::string> onRing;
        for (const auto& group : groups) {
            for (const auto& nodeId : group.nodeIds) {
                auto it = nodes.find(nodeId);
                if (it == nodes.end() || onRing.count(nodeId)) continue;
                ring.push_back(&it->second);
                onRing.insert(nodeId);
            }
        }
        for (auto& pair : nodes) {
            if (!onRing.count(pair.first)) ring.push_back(&pair.second);
        }
        const size_t n = ring.size();
        if (n == 0) return;
        double initRadius = std::min(width, height) * 0.30f;
        if (initRadius < 50.0f) initRadius = 50.0f;
        const double TWO_PI = 6.28318530717958647692f;
        for (size_t idx = 0; idx < n; ++idx) {
            NodeDiagramNode& node = *ring[idx];
            if (!node.isPinned) {
                double angle = (static_cast<double>(idx) / static_cast<double>(n)) * TWO_PI;
                node.x = centerX + initRadius * std::cos(angle) - node.width * 0.5;
                node.y = centerY + initRadius * std::sin(angle) - node.height * 0.5;
            }
        }
    }
    
    // 2.0.4: 2.5x more iterations + simulated annealing temperature factor
    // that limits how far a node can move per iteration. Starts at 1.0 (full
    // step) and cools to 0.05 (small adjustments) so the layout settles
    // instead of oscillating.
    int iters = std::max(iterations, 250);
    
    // 2.0.4: Center-pulling force (very weak) keeps disconnected components
    // from drifting off-screen.
    const double kCenterPull = 0.005f;
    
    for (int iter = 0; iter < iters; ++iter) {
        // Cool from 1.0 down to 0.05 over the run
        double t = static_cast<double>(iter) / static_cast<double>(iters);
        double temperature = 1.0f - 0.95f * t;
        
        // Reset velocities
        for (auto& pair : nodes) {
            pair.second.vx = 0;
            pair.second.vy = 0;
        }
        
        // Spring force from links
        for (auto& link : links) {
            auto* source = GetNode(link.sourceNodeId);
            auto* target = GetNode(link.targetNodeId);
            if (!source || !target) continue;
            
            double dx = (target->x + target->width * 0.5) - (source->x + source->width * 0.5);
            double dy = (target->y + target->height * 0.5) - (source->y + source->height * 0.5);
            double dist = std::sqrt(dx * dx + dy * dy);
            if (dist < 0.1f) dist = 0.1f;

            // 2.4.0: the link's rest length is between the borders, so two
            // wide nodes are linked as closely as two small ones.
            const double rest = style.linkDistance + radiusOf(*source) + radiusOf(*target);
            double force = (dist - rest) * style.linkStrength;
            double fx = (dx / dist) * force;
            double fy = (dy / dist) * force;
            
            if (!source->isPinned) {
                source->vx += fx;
                source->vy += fy;
            }
            if (!target->isPinned) {
                target->vx -= fx;
                target->vy -= fy;
            }
        }
        
        // Repulsion (Coulomb-like) between all node pairs
        for (auto it1 = nodes.begin(); it1 != nodes.end(); ++it1) {
            if (it1->second.isPinned) continue;
            
            for (auto it2 = nodes.begin(); it2 != nodes.end(); ++it2) {
                if (it1 == it2) continue;
                
                double dx = (it2->second.x + it2->second.width * 0.5) - (it1->second.x + it1->second.width * 0.5);
                double dy = (it2->second.y + it2->second.height * 0.5) - (it1->second.y + it1->second.height * 0.5);
                double distSq = dx * dx + dy * dy;
                if (distSq < 1.0f) distSq = 1.0f;
                const double dist = std::sqrt(distSq);

                // 2.4.0: the charge acts over the gap between the borders,
                // not between the centres: two touching hubs a hundred pixels
                // across repel as hard as two touching dots.
                const double gap = std::max(1.0, dist - radiusOf(it1->second) - radiusOf(it2->second));
                double force = style.chargeStrength / (gap * gap);
                double invDist = 1.0f / dist;
                it1->second.vx += dx * invDist * force;
                it1->second.vy += dy * invDist * force;
            }
        }
        
        // 2.0.4: Center-pulling force - prevents drift
        for (auto& pair : nodes) {
            if (pair.second.isPinned) continue;
            double ncx = pair.second.x + pair.second.width  * 0.5f;
            double ncy = pair.second.y + pair.second.height * 0.5f;
            pair.second.vx += (centerX - ncx) * kCenterPull;
            pair.second.vy += (centerY - ncy) * kCenterPull;
        }

        // 2.2.0: GROUP COHESION.
        //
        // Pull every member of a cluster toward that cluster's centroid. Without
        // it, repulsion scatters group members across the canvas and the cluster
        // boxes grow until they all overlap - the boxes only read as clusters if
        // the layout keeps their members together in the first place.
        if (style.groupCohesion > 0.0 && !groups.empty()) {
            for (const auto& group : groups) {
                if (group.nodeIds.size() < 2) continue;

                double sumX = 0.0, sumY = 0.0;
                int count = 0;
                for (const auto& nodeId : group.nodeIds) {
                    auto it = nodes.find(nodeId);
                    if (it == nodes.end()) continue;
                    sumX += it->second.x + it->second.width  * 0.5f;
                    sumY += it->second.y + it->second.height * 0.5f;
                    ++count;
                }
                if (count < 2) continue;

                double gcx = sumX / static_cast<double>(count);
                double gcy = sumY / static_cast<double>(count);

                for (const auto& nodeId : group.nodeIds) {
                    auto it = nodes.find(nodeId);
                    if (it == nodes.end() || it->second.isPinned) continue;
                    double ncx = it->second.x + it->second.width  * 0.5f;
                    double ncy = it->second.y + it->second.height * 0.5f;
                    it->second.vx += (gcx - ncx) * style.groupCohesion;
                    it->second.vy += (gcy - ncy) * style.groupCohesion;
                }
            }
        }


        // Apply velocities with annealing temperature
        for (auto& pair : nodes) {
            if (pair.second.isPinned) continue;
            
            // Cap per-step movement: heavily limited at high temperature loses
            // the swing, so we cap by absolute value rather than scaling.
            double maxStep = 30.0f * temperature + 2.0f;
            double vx = std::max(-maxStep, std::min(maxStep, pair.second.vx));
            double vy = std::max(-maxStep, std::min(maxStep, pair.second.vy));
            
            pair.second.x += vx;
            pair.second.y += vy;
            
            pair.second.x = std::max(minX, std::min(maxX - pair.second.width, pair.second.x));
            pair.second.y = std::max(minY, std::min(maxY - pair.second.height, pair.second.y));
        }
    }
    
    // 2.0.6 / 2.3.0: what the discrete simulation leaves clipping, moved
    // apart by the nodes' rectangles. Not clamped back into the bounds: that
    // is what used to push them onto each other again; the view fits the
    // content instead.
    ResolveOverlaps(6.0);
}

void UltraCanvasNodeDiagram::ApplyCircularLayout() {
    if (nodes.empty()) return;
    
    double centerX = finalBounds.width / 2.0;
    double centerY = finalBounds.height / 2.0;
    double radius = std::min(finalBounds.width, finalBounds.height) / 2.5f;
    
    size_t count = nodes.size();
    double angleStep = 2.0 * NODE_DIAGRAM_PI / count;
    
    size_t idx = 0;
    for (auto& pair : nodes) {
        double angle = idx * angleStep;
        pair.second.x = centerX + radius * std::cos(angle) - pair.second.width / 2.0;
        pair.second.y = centerY + radius * std::sin(angle) - pair.second.height / 2.0;
        idx++;
    }
    
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ApplyGridLayout() {
    if (nodes.empty()) return;
    
    size_t count = nodes.size();
    size_t cols = static_cast<size_t>(std::sqrt(count));
    if (cols == 0) cols = 1;
    size_t rows = (count + cols - 1) / cols;
    
    double cellWidth = finalBounds.width / static_cast<double>(cols);
    double cellHeight = finalBounds.height / static_cast<double>(rows);
    
    size_t idx = 0;
    for (auto& pair : nodes) {
        size_t row = idx / cols;
        size_t col = idx % cols;
        
        pair.second.x = static_cast<double>(col) * cellWidth + (cellWidth - pair.second.width) / 2.0;
        pair.second.y = static_cast<double>(row) * cellHeight + (cellHeight - pair.second.height) / 2.0;
        
        idx++;
    }
    
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ApplyHierarchicalLayout(const std::string& rootId) {
    if (nodes.empty()) return;
    
    // BFS to assign levels
    std::map<std::string, int> levels;
    std::vector<std::string> queue;
    queue.push_back(rootId);
    levels[rootId] = 0;
    
    while (!queue.empty()) {
        std::string current = queue.front();
        queue.erase(queue.begin());
        
        int currentLevel = levels[current];
        
        for (const auto& link : links) {
            if (link.sourceNodeId == current) {
                const std::string& targetId = link.targetNodeId;
                if (levels.find(targetId) == levels.end()) {
                    levels[targetId] = currentLevel + 1;
                    queue.push_back(targetId);
                }
            }
        }
    }
    
    // Group by level
    std::map<int, std::vector<std::string>> nodesByLevel;
    for (const auto& pair : levels) {
        nodesByLevel[pair.second].push_back(pair.first);
    }
    
    // Orphan nodes -> level 0
    for (const auto& pair : nodes) {
        if (levels.find(pair.first) == levels.end()) {
            nodesByLevel[0].push_back(pair.first);
        }
    }
    
    double levelSpacing = 150.0;
    double startY = 50.0;
    
    for (const auto& levelPair : nodesByLevel) {
        int level = levelPair.first;
        const auto& levelNodes = levelPair.second;
        
        double y = startY + level * levelSpacing;
        
        for (size_t i = 0; i < levelNodes.size(); ++i) {
            double x = 50.0 + i * 100.0;
            nodes[levelNodes[i]].x = x;
            nodes[levelNodes[i]].y = y;
        }
    }
    
    RequestRedraw();
}

// =============================================================================
// DATA-DRIVEN NODE SIZING (NEW in 2.2.0)
// =============================================================================
//
// Degree counts are cached because a sizing pass would otherwise be O(nodes *
// links). The cache is invalidated by any link or node mutation and rebuilt
// lazily on first read, so bulk-loading a graph costs one rebuild rather than
// one per AddLink call.
// =============================================================================

void UltraCanvasNodeDiagram::RebuildDegreeCache() const {
    degreeIn.clear();
    degreeOut.clear();
    for (const auto& link : links) {
        // Only count links whose endpoints actually exist - a dangling link
        // would otherwise inflate a neighbour's degree.
        if (nodes.find(link.sourceNodeId) == nodes.end()) continue;
        if (nodes.find(link.targetNodeId) == nodes.end()) continue;
        degreeOut[link.sourceNodeId]++;
        degreeIn[link.targetNodeId]++;
    }
    degreeCacheDirty = false;
}

void UltraCanvasNodeDiagram::InvalidateDegreeCache() {
    degreeCacheDirty = true;
    // Only re-run sizing when it would actually change something.
    if (sizing.mode == NodeSizeMode::ByDegree) {
        ApplyNodeSizing();
    }
}

int UltraCanvasNodeDiagram::GetNodeDegree(const std::string& id) const {
    return GetNodeDegree(id, sizing.degreeMode);
}

int UltraCanvasNodeDiagram::GetNodeDegree(const std::string& id, NodeDegreeMode mode) const {
    if (nodes.find(id) == nodes.end()) return 0;
    if (degreeCacheDirty) RebuildDegreeCache();

    auto lookup = [](const std::map<std::string, int>& m, const std::string& key) {
        auto it = m.find(key);
        return it == m.end() ? 0 : it->second;
    };

    switch (mode) {
        case NodeDegreeMode::Incoming: return lookup(degreeIn, id);
        case NodeDegreeMode::Outgoing: return lookup(degreeOut, id);
        case NodeDegreeMode::Total:
        default:                        return lookup(degreeIn, id) + lookup(degreeOut, id);
    }
}

void UltraCanvasNodeDiagram::ApplyNodeSizing() {
    if (nodes.empty()) return;
    SizeNodes();
    // 2.4.0: a node that grew (by its degree, its value or its label) must not
    // sit on its neighbour.
    ResolveOverlaps(6.0);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SizeNodes() {
    if (nodes.empty()) return;

    if (degreeCacheDirty && sizing.mode == NodeSizeMode::ByDegree) {
        RebuildDegreeCache();
    }

    for (auto& pair : nodes) {
        NodeDiagramNode& node = pair.second;

        // Remember the authored size the first time we touch this node, so
        // returning to Fixed mode restores it exactly.
        if (node.baseWidth <= 0.0)  node.baseWidth  = node.width;
        if (node.baseHeight <= 0.0) node.baseHeight = node.height;

        // Keep the node centred on the same point while it grows or shrinks -
        // resizing from the top-left corner would make hubs visibly drift.
        const double oldCenterX = node.x + node.width  * 0.5;
        const double oldCenterY = node.y + node.height * 0.5;

        if (sizing.mode == NodeSizeMode::Fixed) {
            node.width  = node.baseWidth;
            node.height = node.baseHeight;
            node.x = oldCenterX - node.width  * 0.5;
            node.y = oldCenterY - node.height * 0.5;
            continue;
        }

        double quantity = (sizing.mode == NodeSizeMode::ByDegree)
                            ? static_cast<double>(GetNodeDegree(node.id))
                            : node.value;
        if (quantity < 0.0) quantity = 0.0;

        // sqrt transfer: node AREA tracks the quantity, which is the mapping
        // the eye actually reads for a filled mark.
        double scaled = sizing.baseSize * std::sqrt(quantity);
        double target = std::max(sizing.minSize, std::min(sizing.maxSize, scaled));

        node.width = target;
        if (sizing.keepAspect) {
            node.height = target;
        } else if (node.baseHeight > 0.0) {
            node.height = node.baseHeight;
        }

        node.x = oldCenterX - node.width  * 0.5;
        node.y = oldCenterY - node.height * 0.5;
    }

    // 2.4.0: whatever the data says, a node is at least as large as its label.
    GrowNodesForLabels(nullptr);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetNodeSizeMode(NodeSizeMode mode) {
    if (sizing.mode == mode) return;
    sizing.mode = mode;
    ApplyNodeSizing();
}

void UltraCanvasNodeDiagram::SetNodeSizing(const NodeDiagramSizing& newSizing) {
    sizing = newSizing;
    if (sizing.minSize > sizing.maxSize) std::swap(sizing.minSize, sizing.maxSize);
    ApplyNodeSizing();
}

void UltraCanvasNodeDiagram::SetNodeSizeRange(double baseSize, double minSize, double maxSize) {
    sizing.baseSize = baseSize;
    sizing.minSize  = std::min(minSize, maxSize);
    sizing.maxSize  = std::max(minSize, maxSize);
    ApplyNodeSizing();
}

void UltraCanvasNodeDiagram::SetNodeValue(const std::string& id, double value) {
    auto it = nodes.find(id);
    if (it == nodes.end()) return;
    it->second.value = value;
    if (sizing.mode == NodeSizeMode::ByValue) {
        ApplyNodeSizing();
    }
}

double UltraCanvasNodeDiagram::GetNodeValue(const std::string& id) const {
    auto it = nodes.find(id);
    return it == nodes.end() ? 0.0 : it->second.value;
}

// =============================================================================
// CLUSTER CONTAINERS / GROUPS (NEW in 2.2.0)
// =============================================================================

void UltraCanvasNodeDiagram::AddGroup(const NodeDiagramGroup& group) {
    if (group.id.empty()) return;
    for (auto& existing : groups) {
        if (existing.id == group.id) {
            existing = group;   // Replace in place, keeping draw order
            RequestRedraw();
            return;
        }
    }
    groups.push_back(group);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::AddGroup(const std::string& id, const std::string& label,
                                       const std::vector<std::string>& nodeIds,
                                       const Color& borderColor,
                                       const Color& fillColor) {
    NodeDiagramGroup group(id, label);
    group.nodeIds = nodeIds;
    group.borderColor = borderColor;
    group.fillColor = fillColor;
    group.labelColor = borderColor;
    AddGroup(group);
}

void UltraCanvasNodeDiagram::RemoveGroup(const std::string& id) {
    groups.erase(std::remove_if(groups.begin(), groups.end(),
                    [&id](const NodeDiagramGroup& g) { return g.id == id; }),
                 groups.end());
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ClearGroups() {
    groups.clear();
    RequestRedraw();
}

// NEW in 2.5.0: free-placed regions.
void UltraCanvasNodeDiagram::AddRegion(const std::string& id, const std::string& label,
                                       const Rect2Dd& bounds, const Color& fillColor,
                                       const Color& borderColor) {
    NodeDiagramGroup region(id, label);
    region.freeBounds = true;
    region.bounds = bounds;
    region.fillColor = fillColor;
    region.borderColor = borderColor;
    region.labelColor = borderColor.a > 0 ? borderColor
                                          : Color(fillColor.r, fillColor.g, fillColor.b, 255);
    AddGroup(region);
}

void UltraCanvasNodeDiagram::SetGroupBounds(const std::string& id, const Rect2Dd& bounds) {
    NodeDiagramGroup* group = GetGroup(id);
    if (!group) return;
    group->freeBounds = true;
    group->bounds = bounds;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ClearGroupBounds(const std::string& id) {
    NodeDiagramGroup* group = GetGroup(id);
    if (!group || !group->freeBounds) return;
    group->freeBounds = false;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::AddNodeToGroup(const std::string& groupId, const std::string& nodeId) {
    NodeDiagramGroup* group = GetGroup(groupId);
    if (!group) return;
    if (std::find(group->nodeIds.begin(), group->nodeIds.end(), nodeId) != group->nodeIds.end()) {
        return;
    }
    group->nodeIds.push_back(nodeId);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::RemoveNodeFromGroup(const std::string& groupId, const std::string& nodeId) {
    NodeDiagramGroup* group = GetGroup(groupId);
    if (!group) return;
    group->nodeIds.erase(std::remove(group->nodeIds.begin(), group->nodeIds.end(), nodeId),
                         group->nodeIds.end());
    RequestRedraw();
}

NodeDiagramGroup* UltraCanvasNodeDiagram::GetGroup(const std::string& id) {
    for (auto& group : groups) {
        if (group.id == id) return &group;
    }
    return nullptr;
}

const NodeDiagramGroup* UltraCanvasNodeDiagram::GetGroup(const std::string& id) const {
    for (const auto& group : groups) {
        if (group.id == id) return &group;
    }
    return nullptr;
}

std::vector<std::string> UltraCanvasNodeDiagram::GetAllGroupIds() const {
    std::vector<std::string> ids;
    ids.reserve(groups.size());
    for (const auto& group : groups) ids.push_back(group.id);
    return ids;
}

std::string UltraCanvasNodeDiagram::GetNodeGroupId(const std::string& nodeId) const {
    for (const auto& group : groups) {
        if (std::find(group.nodeIds.begin(), group.nodeIds.end(), nodeId) != group.nodeIds.end()) {
            return group.id;
        }
    }
    return std::string();
}

// 2.4.0: cluster boxes do not overlap either. Groups that share a member
// overlap on purpose (the member sits in both), so they move as one unit:
// the units are the connected components of "shares a member", each with
// the union of its boxes and of its members. Each overlapping pair of units
// moves apart along the axis it overlaps least, half each, a unit's members
// as one so the clusters keep their shape, pass after pass. A unit squeezed
// between two others can be pushed back and forth; when the passes run out,
// the units are placed one at a time instead, each at the nearest free spot
// beside what it touches, which cannot cycle. A node in no group is then
// pushed out of any box it sits in, and the nodes are separated again. A
// unit with a pinned member does not move.
// 2.5.0: a free-placed region takes no part - it is where the application
// put it, over whatever lies there.
int UltraCanvasNodeDiagram::SeparateGroups(double margin, int maxPasses) {
    if (groups.empty()) return 0;

    // The units.
    struct Unit {
        std::vector<size_t> groupIds;
        std::set<std::string> nodeIds;
        bool pinned = false;
    };
    std::vector<Unit> units;
    {
        std::vector<size_t> owner(groups.size(), groups.size());
        for (size_t i = 0; i < groups.size(); ++i) {
            if (owner[i] != groups.size() || groups[i].freeBounds) continue;
            Unit u;
            std::vector<size_t> stack{i};
            owner[i] = units.size();
            while (!stack.empty()) {
                const size_t g = stack.back();
                stack.pop_back();
                u.groupIds.push_back(g);
                for (const auto& id : groups[g].nodeIds) {
                    if (nodes.find(id) != nodes.end()) u.nodeIds.insert(id);
                }
                for (size_t k = 0; k < groups.size(); ++k) {
                    if (owner[k] != groups.size() || groups[k].freeBounds) continue;
                    bool shares = false;
                    for (const auto& id : groups[k].nodeIds) {
                        if (std::find(groups[g].nodeIds.begin(), groups[g].nodeIds.end(), id) != groups[g].nodeIds.end()) { shares = true; break; }
                    }
                    if (shares) { owner[k] = units.size(); stack.push_back(k); }
                }
            }
            for (const auto& id : u.nodeIds) if (nodes.find(id)->second.isPinned) u.pinned = true;
            units.push_back(std::move(u));
        }
    }
    auto boundsOf = [this](const Unit& u) {
        Rect2Dd r(0.0, 0.0, 0.0, 0.0);
        for (size_t g : u.groupIds) {
            const Rect2Dd b = ComputeGroupBounds(groups[g]);
            if (b.width <= 0.0) continue;
            if (r.width <= 0.0) { r = b; continue; }
            const double x0 = std::min(r.x, b.x), y0 = std::min(r.y, b.y);
            const double x1 = std::max(r.x + r.width, b.x + b.width), y1 = std::max(r.y + r.height, b.y + b.height);
            r = Rect2Dd(x0, y0, x1 - x0, y1 - y0);
        }
        return r;
    };
    auto shift = [this](const Unit& u, double dx, double dy) {
        for (const auto& id : u.nodeIds) {
            NodeDiagramNode& n = nodes.find(id)->second;
            n.x += dx;
            n.y += dy;
        }
    };
    constexpr double kSlack = 0.5;

    int pass = 0;
    if (units.size() >= 2) {
        for (; pass < maxPasses; ++pass) {
            bool moved = false;
            for (size_t i = 0; i < units.size(); ++i) {
                for (size_t j = i + 1; j < units.size(); ++j) {
                    const Unit& a = units[i];
                    const Unit& b = units[j];
                    if (a.pinned && b.pinned) continue;
                    const Rect2Dd ra = boundsOf(a), rb = boundsOf(b);
                    if (ra.width <= 0.0 || rb.width <= 0.0) continue;
                    const double dx = (rb.x + rb.width * 0.5) - (ra.x + ra.width * 0.5);
                    const double dy = (rb.y + rb.height * 0.5) - (ra.y + ra.height * 0.5);
                    const double px = (ra.width + rb.width) * 0.5 + margin - std::abs(dx);
                    const double py = (ra.height + rb.height) * 0.5 + margin - std::abs(dy);
                    if (px <= 0.01 || py <= 0.01) continue;
                    const double aShare = a.pinned ? 0.0 : (b.pinned ? 1.0 : 0.5);
                    const double bShare = 1.0 - aShare;
                    if (px < py) {
                        const double dir = dx != 0.0 ? (dx > 0.0 ? 1.0 : -1.0) : 1.0;
                        shift(a, -dir * (px + kSlack) * aShare, 0.0);
                        shift(b,  dir * (px + kSlack) * bShare, 0.0);
                    } else {
                        const double dir = dy != 0.0 ? (dy > 0.0 ? 1.0 : -1.0) : 1.0;
                        shift(a, 0.0, -dir * (py + kSlack) * aShare);
                        shift(b, 0.0,  dir * (py + kSlack) * bShare);
                    }
                    moved = true;
                }
            }
            if (!moved) break;
        }

        if (pass == maxPasses) {
            // Did not settle: place the units one at a time, the pinned ones
            // first, each where it is if that is free, else at the nearest
            // free spot beside one of the units it touches.
            std::vector<const Unit*> order;
            for (const auto& u : units) order.push_back(&u);
            std::stable_sort(order.begin(), order.end(),
                             [](const Unit* a, const Unit* b) { return a->pinned && !b->pinned; });
            std::vector<Rect2Dd> placed;
            for (const Unit* u : order) {
                const Rect2Dd box = boundsOf(*u);
                if (box.width <= 0.0) continue;
                auto freeAt = [&](double x, double y) {
                    for (const Rect2Dd& o : placed) {
                        if (x < o.x + o.width + margin - 0.01 && o.x < x + box.width + margin - 0.01 &&
                            y < o.y + o.height + margin - 0.01 && o.y < y + box.height + margin - 0.01) return false;
                    }
                    return true;
                };
                double bestX = box.x, bestY = box.y;
                if (!u->pinned && !freeAt(box.x, box.y)) {
                    double best = -1.0;
                    for (const Rect2Dd& o : placed) {
                        const double cx[4] = {o.x - box.width - margin, o.x + o.width + margin, box.x, box.x};
                        const double cy[4] = {box.y, box.y, o.y - box.height - margin, o.y + o.height + margin};
                        for (int k = 0; k < 4; ++k) {
                            const double d = (cx[k] - box.x) * (cx[k] - box.x) + (cy[k] - box.y) * (cy[k] - box.y);
                            if ((best < 0.0 || d < best) && freeAt(cx[k], cy[k])) { best = d; bestX = cx[k]; bestY = cy[k]; }
                        }
                    }
                    if (best < 0.0) {
                        double bottom = box.y;
                        for (const Rect2Dd& o : placed) bottom = std::max(bottom, o.y + o.height + margin);
                        bestY = bottom;
                    }
                    shift(*u, bestX - box.x, bestY - box.y);
                }
                placed.emplace_back(bestX, bestY, box.width, box.height);
            }
        }
    }

    // A node in no group out of every box: along the axis it is least
    // inside, a few passes, since leaving one box can mean entering another.
    bool pushed = false;
    {
        std::set<std::string> grouped;
        for (const auto& u : units) grouped.insert(u.nodeIds.begin(), u.nodeIds.end());
        for (int round = 0; round < 8; ++round) {
            bool any = false;
            for (auto& pair : nodes) {
                NodeDiagramNode& n = pair.second;
                if (n.isPinned || grouped.count(n.id)) continue;
                for (const auto& u : units) {
                    const Rect2Dd b = boundsOf(u);
                    if (b.width <= 0.0) continue;
                    const double dx = (n.x + n.width * 0.5) - (b.x + b.width * 0.5);
                    const double dy = (n.y + n.height * 0.5) - (b.y + b.height * 0.5);
                    const double px = (n.width + b.width) * 0.5 + margin - std::abs(dx);
                    const double py = (n.height + b.height) * 0.5 + margin - std::abs(dy);
                    if (px <= 0.01 || py <= 0.01) continue;
                    if (px < py) n.x += (dx != 0.0 ? (dx > 0.0 ? 1.0 : -1.0) : 1.0) * (px + kSlack);
                    else         n.y += (dy != 0.0 ? (dy > 0.0 ? 1.0 : -1.0) : 1.0) * (py + kSlack);
                    any = pushed = true;
                }
            }
            if (!any) break;
        }
    }
    if (pass > 0 || pushed) {
        // A moved cluster may have landed on a node outside any box.
        ResolveOverlaps(6.0);
        RequestRedraw();
    }
    return pass > 0 ? pass : (pushed ? 1 : 0);
}

// The boxes apart at the zoom the view ends on: a box reserves room for its
// title at the current zoom, and fitting the view changes the zoom, so the
// two alternate, and the last word is the separation's - the view may then
// be a few pixels short of the content, never a box on another.
void UltraCanvasNodeDiagram::SettleGroups(bool fit) {
    if (groups.empty()) return;
    for (int round = 0; round < 3; ++round) {
        if (SeparateGroups(8.0) == 0) return;
        if (!fit) return;
        FitView();
    }
    SeparateGroups(8.0);
}

Rect2Dd UltraCanvasNodeDiagram::ComputeGroupBounds(const NodeDiagramGroup& group) const {
    // 2.5.0: a free-placed region is its own rectangle.
    if (group.freeBounds) {
        if (group.bounds.width <= 0.0 || group.bounds.height <= 0.0) return Rect2Dd(0.0, 0.0, 0.0, 0.0);
        return group.bounds;
    }

    bool any = false;
    double minX = 0.0, minY = 0.0, maxX = 0.0, maxY = 0.0;

    for (const auto& nodeId : group.nodeIds) {
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) continue;   // Tolerate stale ids
        const NodeDiagramNode& node = it->second;
        if (!any) {
            minX = node.x;
            minY = node.y;
            maxX = node.x + node.width;
            maxY = node.y + node.height;
            any = true;
        } else {
            minX = std::min(minX, node.x);
            minY = std::min(minY, node.y);
            maxX = std::max(maxX, node.x + node.width);
            maxY = std::max(maxY, node.y + node.height);
        }
    }

    if (!any) return Rect2Dd(0.0, 0.0, 0.0, 0.0);

    // 2.4.0: room for the title. It is drawn at a screen size (labelFontSize
    // over the zoom) inside the padding, and at a low zoom it is taller than
    // the padding and sat on the first member: the edge that carries it
    // moves out by what the title needs beyond the padding.
    double titleRoom = 0.0;
    // 2.5.0: a title outside the box needs none.
    if (!group.label.empty() && group.labelPosition != GroupLabelPosition::NoLabel &&
        !IsOutsideLabel(group.labelPosition)) {
        double zoom = viewport.GetZoomLevel();
        if (zoom < 0.001) zoom = 1.0;
        const double titleHeight = (group.labelFontSize * 1.3 + group.labelMargin * 2.0) / zoom;
        titleRoom = std::max(0.0, titleHeight - group.padding);
    }
    const bool titleAtTop = group.labelPosition == GroupLabelPosition::TopLeft ||
                            group.labelPosition == GroupLabelPosition::TopCenter ||
                            group.labelPosition == GroupLabelPosition::TopRight;

    return Rect2Dd(minX - group.padding,
                   minY - group.padding - (titleAtTop ? titleRoom : 0.0),
                   (maxX - minX) + group.padding * 2.0,
                   (maxY - minY) + group.padding * 2.0 + titleRoom);
}

Rect2Dd UltraCanvasNodeDiagram::GetGroupBounds(const std::string& id) const {
    const NodeDiagramGroup* group = GetGroup(id);
    if (!group) return Rect2Dd(0.0, 0.0, 0.0, 0.0);
    return ComputeGroupBounds(*group);
}

void UltraCanvasNodeDiagram::SetGroupsVisible(bool visible) {
    groupsVisible = visible;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetGroupCohesion(double strength) {
    style.groupCohesion = std::max(0.0, strength);
}

// =============================================================================
// COLOR LEGEND (NEW in 2.2.0)
// =============================================================================

void UltraCanvasNodeDiagram::SetLegendVisible(bool visible) {
    legend.visible = visible;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetLegendPosition(NodeDiagramPanelPosition pos) {
    legend.position = pos;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetLegendConfig(const NodeDiagramLegendConfig& cfg) {
    legend = cfg;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::AddLegendEntry(const std::string& label, const Color& color) {
    legend.entries.emplace_back(label, color);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ClearLegendEntries() {
    legend.entries.clear();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::BuildLegendFromGroups() {
    legend.entries.clear();
    for (const auto& group : groups) {
        if (group.label.empty()) continue;
        // 2.5.0: a region without a border is known by its title's colour.
        legend.entries.emplace_back(group.label, group.borderColor.a > 0 ? group.borderColor
                                                                         : group.labelColor);
    }
    RequestRedraw();
}

// =============================================================================
// LABEL MEASUREMENT (NEW in 2.0.4)
// =============================================================================
//
// Conservative heuristic - the real text would be measured against the actual
// font metrics during Render() but those are not available here. Tuned for
// Arial Bold (the default node label font); other fonts may need a per-glyph
// fudge factor but this is good enough for sizing a node so its label fits.
// =============================================================================

void UltraCanvasNodeDiagram::MeasureLabel(const std::string& label, double fontSize,
                                           int& outWidth, int& outHeight) const {
    MeasureText(label, fontSize, FontWeight::Bold, outWidth, outHeight);
}

void UltraCanvasNodeDiagram::MeasureText(const std::string& label, double fontSize, FontWeight weight,
                                          int& outWidth, int& outHeight) const {
    // 2.4.0: the window's font when the element has a window - the same
    // measurement Render() makes - so a size computed from it is exact.
    if (IRenderContext* ctx = GetRenderContext()) {
        ctx->PushState();
        ctx->SetFontFace(style.fontFamily, weight, FontSlant::Normal);
        ctx->SetFontSize(fontSize);
        const Size2Di dim = ctx->GetTextLineDimensions(label.empty() ? std::string("M") : label);
        ctx->PopState();
        outWidth  = label.empty() ? 0 : dim.width;
        outHeight = dim.height;
        return;
    }
    if (label.empty()) {
        outWidth = 0;
        outHeight = static_cast<int>(fontSize * 1.3f);
        return;
    }
    // UTF-8 conscious char count: only count bytes that aren't continuation
    // bytes (0x80-0xBF). Approximation - good enough since we're estimating.
    int chars = 0;
    for (unsigned char c : label) {
        if ((c & 0xC0) != 0x80) chars++;
    }
    // 2.0.5: factor 0.58->0.70. The smaller value worked for thin labels but
    // bold text with capital letters ("Superficial") overflowed; 0.70 is closer
    // to the upper-bound average glyph width and avoids visible cropping.
    double charWidth = fontSize * 0.70f;
    outWidth  = static_cast<int>(std::ceil(chars * charWidth));
    outHeight = static_cast<int>(std::ceil(fontSize * 1.30f));
}

void UltraCanvasNodeDiagram::SuggestNodeSizeForLabel(const std::string& label,
                                                     double fontSize,
                                                     double minSize,
                                                     double& outWidth,
                                                     double& outHeight) const {
    int textW = 0, textH = 0;
    MeasureLabel(label, fontSize, textW, textH);
    
    // 2.0.5: padding 24->32. Circle nodes lose ~14% of their horizontal interior
    // to curvature near the top/bottom; the extra padding ensures the label
    // doesn't kiss the border on either side.
    const double kHorizontalPadding = 32.0;
    const double kVerticalPadding   = 16.0;
    
    double w = static_cast<double>(textW) + kHorizontalPadding;
    double h = static_cast<double>(textH) + kVerticalPadding;
    
    // For circular-ish use, the node should be at least roughly square AND big
    // enough to contain the text - use the larger dimension as both width and
    // height for circles. Caller can override for non-circle shapes.
    if (w < minSize) w = minSize;
    if (h < minSize) h = minSize;
    
    outWidth  = w;
    outHeight = h;
}

// =============================================================================
// LABEL FIT (NEW in 2.4.0)
// =============================================================================
//
// A label is drawn in the widest horizontal band of its node's shape at the
// label's own height: the chord of a circle, the full width of a rectangle,
// the narrowing middle of a diamond. The fit works in both directions on that
// band - the font that fits the band, or the node whose band holds the text.
// =============================================================================

// A text is measured in whole pixels and the room for it computed in
// fractions, so an exact fit can come out a hundredth short and a label the
// arithmetic says fits is shortened. One pixel of slack on both sides of the
// comparison: the room a node grows for its text is a pixel more than the
// text, and the drawing lets a text run a pixel past its room before it
// shortens it. (Measured against the backend: text drawn under a zoom is the
// unscaled measurement times the zoom, see Tests/TextMeasureZoomTest.cpp.)
static constexpr double kTextSlack = 1.0;

void UltraCanvasNodeDiagram::LabelBandForShape(NodeShape shape, double width, double height,
                                               double textHeight,
                                               double& outBandWidth, double& outBandHeight) const {
    const double padX = std::max(0.0, labelFit.paddingX);
    const double padY = std::max(0.0, labelFit.paddingY);
    const double boxH = textHeight + 2.0 * padY;    // the text and its vertical padding
    double availW = width, availH = height;
    switch (shape) {
        case NodeShape::Circle: {
            // The chord at half the box height above and below the centre.
            const double r = std::min(width, height) / 2.0;
            const double hh = std::min(boxH / 2.0, r);
            availW = 2.0 * std::sqrt(std::max(0.0, r * r - hh * hh));
            availH = 2.0 * r;
            break;
        }
        case NodeShape::Ellipse: {
            // 2.5.0: the chord of the ellipse at half the box height.
            const double t = std::min(1.0, boxH / std::max(1.0, height));
            availW = width * std::sqrt(std::max(0.0, 1.0 - t * t));
            break;
        }
        case NodeShape::Diamond:
            // Width shrinks linearly from the middle to nothing at the tips.
            availW = width * std::max(0.0, 1.0 - boxH / std::max(1.0, height));
            break;
        case NodeShape::Hexagon:
            // Pointed left and right, flat top and bottom: the sides slope
            // from the full width at the centre to half of it at the top.
            availW = width * std::max(0.0, 1.0 - boxH / (1.7320508 * std::max(1.0, height)));
            break;
        case NodeShape::Triangle:
            // Apex up: the band's top edge is the narrow one.
            availW = width * std::max(0.0, 1.0 - boxH / std::max(1.0, height)) * 0.5;
            break;
        case NodeShape::Star: {
            // Between the two side points the outline is at about half the
            // radius; the text sits in that middle.
            const double r = std::min(width, height) / 2.0;
            availW = r;
            availH = r;
            break;
        }
        case NodeShape::Cloud:
            availW = width * 0.6;
            availH = height * 0.5;
            break;
        case NodeShape::Square:
        case NodeShape::Rectangle:
        case NodeShape::RoundedSquare:
        default:
            break;
    }
    outBandWidth  = availW - 2.0 * padX;
    outBandHeight = availH - 2.0 * padY;
}

void UltraCanvasNodeDiagram::NodeSizeForText(NodeShape shape, double textWidth, double textHeight,
                                             double& outWidth, double& outHeight) const {
    const double bw = textWidth + kTextSlack + 2.0 * std::max(0.0, labelFit.paddingX);
    const double bh = textHeight + 2.0 * std::max(0.0, labelFit.paddingY);
    double side = std::max(bw, bh);
    switch (shape) {
        case NodeShape::Rectangle:
            outWidth  = bw;
            outHeight = bh;
            return;
        case NodeShape::Ellipse:
            // 2.5.0: the ellipse through the box's corners with the box's
            // proportions - each axis the box's side times the square root of 2.
            outWidth  = bw * 1.41421356;
            outHeight = bh * 1.41421356;
            return;
        case NodeShape::Circle:   side = std::sqrt(bw * bw + bh * bh); break;   // the box's diagonal
        case NodeShape::Diamond:  side = bw + bh; break;                        // s(1 - bh/s) >= bw
        case NodeShape::Hexagon:  side = bw + bh / 1.7320508; break;
        case NodeShape::Triangle: side = 2.0 * bw + bh; break;                  // (s - bh)/2 >= bw
        case NodeShape::Star:     side = 2.0 * std::max(bw, bh); break;
        case NodeShape::Cloud:    side = std::max(bw / 0.6, bh / 0.5); break;
        case NodeShape::Square:
        case NodeShape::RoundedSquare:
        default:
            break;
    }
    outWidth = outHeight = side;
}

void UltraCanvasNodeDiagram::MinimumNodeSizeForLabel(const std::string& label, double fontSize,
                                                     NodeShape shape,
                                                     double& outWidth, double& outHeight) const {
    int textW = 0, textH = 0;
    MeasureLabel(label, fontSize, textW, textH);
    NodeSizeForText(shape, static_cast<double>(textW), static_cast<double>(textH), outWidth, outHeight);
}

bool UltraCanvasNodeDiagram::LabelFitGrows() const {
    return labelFit.mode == NodeLabelFit::GrowNode || labelFit.mode == NodeLabelFit::ShrinkThenGrow;
}

double UltraCanvasNodeDiagram::GrowthFontSize(const NodeDiagramNode& node) const {
    const double own = node.fontSize > 0 ? node.fontSize : style.baseFontSize;
    if (labelFit.mode == NodeLabelFit::ShrinkThenGrow) {
        return std::min(own, std::max(1.0, labelFit.minFontSize));
    }
    return own;
}

int UltraCanvasNodeDiagram::GrowNodesForLabels(IRenderContext* ctx) {
    if (!LabelFitGrows() || nodes.empty()) return 0;
    if (!ctx) ctx = GetRenderContext();
    // Measured by the estimate: the first frame measures again with the font.
    if (!ctx) labelFitDirty = true;

    auto measure = [&](const std::string& text, double fontSize, FontWeight weight) {
        if (ctx) {
            ctx->PushState();
            ctx->SetFontFace(style.fontFamily, weight, FontSlant::Normal);
            ctx->SetFontSize(fontSize);
            const Size2Di dim = ctx->GetTextLineDimensions(text);
            ctx->PopState();
            return dim;
        }
        int w = 0, h = 0;
        MeasureText(text, fontSize, weight, w, h);
        return Size2Di(w, h);
    };

    int grew = 0;
    for (auto& pair : nodes) {
        NodeDiagramNode& node = pair.second;
        const bool card = !node.iconPath.empty() || !node.sublabel.empty();
        if (node.label.empty() && !card) continue;

        const double fontSize = GrowthFontSize(node);
        double needW = 0.0, needH = 0.0;
        if (card) {
            // A card: the label over the sublabel beside the icon disc.
            Size2Di labelDim = measure(node.label.empty() ? std::string("M") : node.label, fontSize, FontWeight::Bold);
            if (node.label.empty()) labelDim.width = 0;
            const Size2Di subDim = node.sublabel.empty() ? Size2Di(0, 0)
                                                         : measure(node.sublabel, fontSize * 0.85, FontWeight::Normal);
            CardSizeForText(node, labelDim, subDim, needW, needH);
        } else {
            const Size2Di dim = measure(node.label, fontSize, FontWeight::Bold);
            NodeSizeForText(node.shape, dim.width, dim.height, needW, needH);
        }
        if (needW <= node.width + 0.01 && needH <= node.height + 0.01) continue;

        const double cx = node.x + node.width  * 0.5;
        const double cy = node.y + node.height * 0.5;
        double newW = std::max(node.width, needW);
        double newH = std::max(node.height, needH);
        // Every shape but the rectangle and the ellipse keeps its proportions:
        // a square that grows stays a square.
        if (node.shape != NodeShape::Rectangle && node.shape != NodeShape::Ellipse) {
            newW = newH = std::max(newW, newH);
        }
        node.width  = newW;
        node.height = newH;
        node.x = cx - newW * 0.5;
        node.y = cy - newH * 0.5;
        ++grew;
    }
    return grew;
}

int UltraCanvasNodeDiagram::FitNodesToLabels() {
    const int grew = GrowNodesForLabels(nullptr);
    if (grew > 0) {
        ResolveOverlaps(6.0);
        if (autoFitOnLayout) FitView();
        RequestRedraw();
    }
    return grew;
}

void UltraCanvasNodeDiagram::SetLabelFit(NodeLabelFit mode) {
    NodeDiagramLabelFit cfg = labelFit;
    cfg.mode = mode;
    SetLabelFitConfig(cfg);
}

void UltraCanvasNodeDiagram::SetLabelFitConfig(const NodeDiagramLabelFit& cfg) {
    labelFit = cfg;
    labelFit.minFontSize = std::max(1.0, labelFit.minFontSize);
    labelFit.paddingX = std::max(0.0, labelFit.paddingX);
    labelFit.paddingY = std::max(0.0, labelFit.paddingY);
    if (nodes.empty()) return;
    // Back to the data-driven (or authored) sizes, then up to what the new fit
    // needs, apart, and in view.
    SizeNodes();
    ResolveOverlaps(6.0);
    if (autoFitOnLayout) FitView();
    InvalidateLabelFit();
    RequestRedraw();
}

double UltraCanvasNodeDiagram::GetNodeLabelFontSize(const std::string& id) const {
    const NodeDiagramNode* node = GetNode(id);
    if (!node) return 0.0;
    const double own = node->fontSize > 0 ? node->fontSize : style.baseFontSize;
    if (labelFit.mode == NodeLabelFit::Overflow || labelFit.mode == NodeLabelFit::GrowNode) return own;
    if (!node->iconPath.empty() || !node->sublabel.empty()) {
        Size2Di labelDim, subDim;
        return FitCardFontWith(*node, [this](const std::string& text, double fontSize, FontWeight weight) {
            int tw = 0, th = 0;
            MeasureText(text, fontSize, weight, tw, th);
            return Size2Di(tw, th);
        }, labelDim, subDim);
    }
    if (node->label.empty()) return own;
    int w = 0, h = 0;
    MeasureLabel(node->label, own, w, h);
    Size2Di dim(w, h);
    return FitLabelFontWith(*node, [this, node](double fontSize) {
        int tw = 0, th = 0;
        MeasureLabel(node->label, fontSize, tw, th);
        return Size2Di(tw, th);
    }, dim);
}

// The largest font size, down from the node's own, at which the label fits
// the node's band; `measure` gives the text's size at a font size and `dim`
// goes in as the size at the node's own font size and comes out as the size
// at the returned one.
double UltraCanvasNodeDiagram::FitLabelFontWith(const NodeDiagramNode& node,
                                                const std::function<Size2Di(double)>& measure,
                                                Size2Di& dim) const {
    double fontSize = node.fontSize > 0 ? node.fontSize : style.baseFontSize;
    if (labelFit.mode == NodeLabelFit::Overflow || labelFit.mode == NodeLabelFit::GrowNode) return fontSize;
    const double minFont = std::min(fontSize, std::max(1.0, labelFit.minFontSize));
    for (int round = 0; round < 4; ++round) {
        double bandW = 0.0, bandH = 0.0;
        LabelBandForShape(node.shape, node.width, node.height, dim.height, bandW, bandH);
        if (dim.width <= bandW + 0.01 && dim.height <= bandH + 0.01) break;
        if (fontSize <= minFont + 0.01) break;
        // Text scales with its font size; a little under the exact ratio so
        // rounding does not leave it a pixel over.
        const double scale = std::min(bandW / std::max(1.0, static_cast<double>(dim.width)),
                                      bandH / std::max(1.0, static_cast<double>(dim.height)));
        fontSize = std::max(minFont, fontSize * std::min(0.98, std::max(0.1, scale)));
        dim = measure(fontSize);
    }
    return fontSize;
}

// A card's text area: how far from the node's left edge the text starts
// (after the padding and the icon disc) and how wide it may be, for a card
// of the given size. The same arithmetic as RenderNodeLabel's card path.
void UltraCanvasNodeDiagram::CardTextArea(const NodeDiagramNode& node, double width, double height,
                                          double& outTextLeft, double& outMaxWidth, double& outPad) const {
    const double pad = std::max(4.0, height * 0.14);
    double textLeft = pad + 2.0;
    if (!node.iconPath.empty()) {
        const double d = std::max(8.0, height - 2.0 * pad);
        textLeft = pad + d + pad * 0.9;
    }
    outPad = pad;
    outTextLeft = textLeft;
    outMaxWidth = width - pad - textLeft;
}

// The font size a card's label is drawn at (the sublabel at 0.85 of it):
// the node's own unless ShrinkFont / ShrinkThenGrow must reduce it for the
// text area. `measure` gives a text's size at a font size and weight; the
// label's and sublabel's sizes at the returned font come out in the dims.
double UltraCanvasNodeDiagram::FitCardFontWith(
        const NodeDiagramNode& node,
        const std::function<Size2Di(const std::string&, double, FontWeight)>& measure,
        Size2Di& labelDim, Size2Di& subDim) const {
    double fontSize = node.fontSize > 0 ? node.fontSize : style.baseFontSize;
    auto measureBoth = [&](double f) {
        labelDim = measure(node.label.empty() ? std::string("M") : node.label, f, FontWeight::Bold);
        if (node.label.empty()) labelDim.width = 0;
        subDim = node.sublabel.empty() ? Size2Di(0, 0) : measure(node.sublabel, f * 0.85, FontWeight::Normal);
    };
    measureBoth(fontSize);
    if (labelFit.mode == NodeLabelFit::Overflow || labelFit.mode == NodeLabelFit::GrowNode) return fontSize;
    const double minFont = std::min(fontSize, std::max(1.0, labelFit.minFontSize));
    double textLeft = 0.0, maxWidth = 0.0, pad = 0.0;
    CardTextArea(node, node.width, node.height, textLeft, maxWidth, pad);
    const double maxHeight = node.height - 2.0 * pad;
    for (int round = 0; round < 4; ++round) {
        const double textW = std::max(labelDim.width, subDim.width);
        const double textH = labelDim.height + subDim.height;
        if (textW <= maxWidth + 0.01 && textH <= maxHeight + 0.01) break;
        if (fontSize <= minFont + 0.01) break;
        const double scale = std::min(maxWidth / std::max(1.0, textW), maxHeight / std::max(1.0, textH));
        fontSize = std::max(minFont, fontSize * std::min(0.98, std::max(0.1, scale)));
        measureBoth(fontSize);
    }
    return fontSize;
}


// The smallest card holding `labelDim` over `subDim` beside its icon: the
// text area's left edge and padding depend on the height, so two rounds.
void UltraCanvasNodeDiagram::CardSizeForText(const NodeDiagramNode& node, const Size2Di& labelDim,
                                             const Size2Di& subDim, double& outWidth, double& outHeight) const {
    const double textW = std::max(labelDim.width, subDim.width) + kTextSlack;
    const double textH = labelDim.height + subDim.height;
    double height = node.height;
    double width = node.width;
    for (int round = 0; round < 2; ++round) {
        double textLeft = 0.0, maxWidth = 0.0, pad = 0.0;
        CardTextArea(node, width, height, textLeft, maxWidth, pad);
        height = std::max(height, textH + 2.0 * pad);
        width = std::max(width, textLeft + textW + pad);
    }
    outWidth = width;
    outHeight = height;
}

// =============================================================================
// STYLING & THEME
// =============================================================================

void UltraCanvasNodeDiagram::SetTheme(NodeDiagramTheme newTheme) {
    theme = newTheme;
    ApplyTheme(theme);
    InvalidateLabelFit();   // 2.4.0: the theme sets the font
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetBackgroundColor(const Color& color) {
    style.backgroundColor = color;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetGridVisible(bool visible, double spacing) {
    style.showGrid = visible;
    style.gridSpacing = spacing;
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetFontFamily(const std::string& fontFamily) {
    style.fontFamily = fontFamily;
    InvalidateLabelFit();   // 2.4.0
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetFontSize(double size) {
    style.baseFontSize = size;
    InvalidateLabelFit();   // 2.4.0
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetLinkDistance(double distance) {
    style.linkDistance = distance;
}

void UltraCanvasNodeDiagram::SetChargeStrength(double strength) {
    style.chargeStrength = strength;
}

// 2.3.0: rectangles, not circles - a 140x36 card treated as a circle of
// radius 70 is pushed far too far vertically and not far enough at the
// corners. Each overlapping pair moves apart along the axis it overlaps
// least, which is the smallest move that separates them; repeated, because
// moving A off B can push it onto C.
int UltraCanvasNodeDiagram::ResolveOverlaps(double margin, int maxPasses) {
    if (nodes.size() < 2) return 0;
    std::vector<NodeDiagramNode*> list;
    list.reserve(nodes.size());
    for (auto& pair : nodes) list.push_back(&pair.second);

    int pass = 0;
    for (; pass < maxPasses; ++pass) {
        bool moved = false;
        for (size_t i = 0; i < list.size(); ++i) {
            for (size_t j = i + 1; j < list.size(); ++j) {
                NodeDiagramNode& a = *list[i];
                NodeDiagramNode& b = *list[j];
                if (a.isPinned && b.isPinned) continue;
                const double dx = (b.x + b.width * 0.5) - (a.x + a.width * 0.5);
                const double dy = (b.y + b.height * 0.5) - (a.y + a.height * 0.5);
                const double px = (a.width + b.width) * 0.5 + margin - std::abs(dx);
                const double py = (a.height + b.height) * 0.5 + margin - std::abs(dy);
                // Floating-point residue of an earlier separation is not an
                // overlap: below a hundredth of a pixel, the pair is apart.
                if (px <= 0.01 || py <= 0.01) continue;
                moved = true;
                // The later node of the pair moves the whole way and the
                // earlier one stays (unless the later is pinned): the crowd
                // then builds outwards from the first nodes instead of
                // shuffling back and forth through itself.
                const double aShare = b.isPinned ? 1.0 : 0.0;
                const double bShare = 1.0 - aShare;
                // Half a pixel more than the overlap, so a separated pair is
                // clearly apart and is not found again by the next pass.
                constexpr double kSlack = 0.5;
                // Two nodes on the same spot: the later one goes right / down,
                // the same for every pair, so they spread instead of swapping.
                if (px < py) {
                    const double dir = dx != 0.0 ? (dx > 0.0 ? 1.0 : -1.0) : 1.0;
                    a.x -= dir * (px + kSlack) * aShare;
                    b.x += dir * (px + kSlack) * bShare;
                } else {
                    const double dir = dy != 0.0 ? (dy > 0.0 ? 1.0 : -1.0) : 1.0;
                    a.y -= dir * (py + kSlack) * aShare;
                    b.y += dir * (py + kSlack) * bShare;
                }
            }
        }
        if (!moved) break;
    }

    // Did not settle (a node squeezed between two others can be pushed back
    // and forth): place the nodes one at a time instead, pinned ones first,
    // each where it is if that is free, otherwise at the nearest free spot
    // beside one of the nodes it touches. Cannot cycle - a placed node does
    // not move again.
    if (pass == maxPasses) {
        auto overlaps = [margin](const NodeDiagramNode& a, double x, double y, const NodeDiagramNode& b) {
            return x < b.x + b.width + margin - 0.01 && b.x < x + a.width + margin - 0.01 &&
                   y < b.y + b.height + margin - 0.01 && b.y < y + a.height + margin - 0.01;
        };
        std::stable_sort(list.begin(), list.end(),
                         [](const NodeDiagramNode* a, const NodeDiagramNode* b) { return a->isPinned && !b->isPinned; });
        std::vector<NodeDiagramNode*> placed;
        for (NodeDiagramNode* n : list) {
            auto freeAt = [&](double x, double y) {
                for (const NodeDiagramNode* p : placed) if (overlaps(*n, x, y, *p)) return false;
                return true;
            };
            if (!n->isPinned && !freeAt(n->x, n->y)) {
                double bestX = n->x, bestY = n->y, best = -1.0;
                for (const NodeDiagramNode* p : placed) {
                    const double cx[4] = {p->x - n->width - margin, p->x + p->width + margin, n->x, n->x};
                    const double cy[4] = {n->y, n->y, p->y - n->height - margin, p->y + p->height + margin};
                    for (int k = 0; k < 4; ++k) {
                        const double d = (cx[k] - n->x) * (cx[k] - n->x) + (cy[k] - n->y) * (cy[k] - n->y);
                        if ((best < 0.0 || d < best) && freeAt(cx[k], cy[k])) { best = d; bestX = cx[k]; bestY = cy[k]; }
                    }
                }
                if (best < 0.0) {   // nothing free beside anything: below everything
                    double bottom = n->y;
                    for (const NodeDiagramNode* p : placed) bottom = std::max(bottom, p->y + p->height + margin);
                    bestY = bottom;
                }
                n->x = bestX;
                n->y = bestY;
            }
            placed.push_back(n);
        }
    }
    if (pass > 0) RequestRedraw();
    return pass;
}

void UltraCanvasNodeDiagram::ApplyTheme(NodeDiagramTheme t) {
    switch (t) {
        case NodeDiagramTheme::Default:      ApplyDefaultTheme(); break;
        case NodeDiagramTheme::Professional: ApplyProfessionalTheme(); break;
        case NodeDiagramTheme::Colorful:     ApplyColorfulTheme(); break;
        default:                              ApplyDefaultTheme(); break;
    }
}

void UltraCanvasNodeDiagram::ApplyDefaultTheme() {
    style.fontFamily = "Arial";
    style.baseFontSize = 11.0;
    style.backgroundColor = Color(248, 248, 248, 255);
    // 2.0.1: Was (230,230,230) which is barely visible on (248,248,248).
    style.gridColor = Color(215, 215, 215, 255);
    style.showGrid = false;
    style.selectionColor = Color(255, 100, 0, 255);
    style.linkDistance = 100.0;
    style.linkStrength = 0.1f;
    style.chargeStrength = -300.0;
    style.iterations = 100;
}

void UltraCanvasNodeDiagram::ApplyProfessionalTheme() {
    style.fontFamily = "Arial";
    style.baseFontSize = 11.0;
    style.backgroundColor = Color(245, 247, 250, 255);
    style.gridColor = Color(220, 225, 230, 255);
    style.showGrid = true;
    style.gridSpacing = 25.0;
    style.selectionColor = Color(0, 123, 255, 255);
    style.linkDistance = 120.0;
    style.linkStrength = 0.15f;
    style.chargeStrength = -400.0;
}

void UltraCanvasNodeDiagram::ApplyColorfulTheme() {
    style.fontFamily = "Arial";
    style.baseFontSize = 11.0;
    style.backgroundColor = Color(255, 255, 255, 255);
    // 2.0.1: Was (235,235,235) which is barely visible on white.
    style.gridColor = Color(218, 218, 218, 255);
    style.showGrid = false;
    style.selectionColor = Color(255, 100, 0, 255);
    // 2.0.5: linkDistance 80->130, chargeStrength -250->-500.
    // The old values were tuned for 40px nodes; with the 60px+ nodes that 2.0.1
    // made the default, the layout converged with overlapping circles.
    style.linkDistance = 130.0;
    style.linkStrength = 0.08f;
    style.chargeStrength = -500.0;
}


// =============================================================================
// SELECTION
// =============================================================================

void UltraCanvasNodeDiagram::SelectNode(const std::string& id, bool addToSelection) {
    auto it = nodes.find(id);
    if (it == nodes.end()) return;
    
    if (!addToSelection) {
        DeselectAll();
    }
    
    selectedNodes.insert(id);
    it->second.isSelected = true;
    selectedNodeId = id;  // Last selected
    
    // Bring to front in z-order
    auto orderIt = std::find(nodeOrder.begin(), nodeOrder.end(), id);
    if (orderIt != nodeOrder.end()) {
        nodeOrder.erase(orderIt);
        nodeOrder.push_back(id);
    }
    
    if (onNodeClick) onNodeClick(id);
    NotifySelectionChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SelectLink(const std::string& id, bool addToSelection) {
    if (!addToSelection) {
        DeselectAll();
    }
    
    bool found = false;
    for (auto& link : links) {
        if (link.id == id) {
            link.isSelected = true;
            found = true;
            break;
        }
    }
    if (!found) return;
    
    selectedLinks.insert(id);
    selectedLinkId = id;
    
    if (onLinkClick) onLinkClick(id);
    NotifySelectionChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SelectAll() {
    selectedNodes.clear();
    selectedLinks.clear();
    
    for (auto& pair : nodes) {
        if (!pair.second.selectable) continue;
        pair.second.isSelected = true;
        selectedNodes.insert(pair.first);
    }
    for (auto& link : links) {
        if (!link.selectable) continue;
        link.isSelected = true;
        selectedLinks.insert(link.id);
    }
    
    NotifySelectionChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::DeselectAll() {
    for (auto& pair : nodes) {
        pair.second.isSelected = false;
    }
    for (auto& link : links) {
        link.isSelected = false;
    }
    selectedNodes.clear();
    selectedLinks.clear();
    selectedNodeId.clear();
    selectedLinkId.clear();
    NotifySelectionChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::DeleteSelected() {
    // Snapshot ids first because RemoveNode modifies the sets
    std::vector<std::string> nodesToDelete(selectedNodes.begin(), selectedNodes.end());
    std::vector<std::string> linksToDelete(selectedLinks.begin(), selectedLinks.end());
    
    for (const auto& nid : nodesToDelete) {
        auto* node = GetNode(nid);
        if (node && node->deletable) {
            RemoveNode(nid);
        }
    }
    for (const auto& lid : linksToDelete) {
        // Skip if the link was already removed by node deletion
        bool stillExists = false;
        for (const auto& l : links) {
            if (l.id == lid) {
                if (l.deletable) stillExists = true;
                break;
            }
        }
        if (stillExists) {
            RemoveLink(lid);
        }
    }
    
    NotifySelectionChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::Clear() {
    nodes.clear();
    nodeOrder.clear();
    links.clear();
    groups.clear();          // 2.2.0
    degreeIn.clear();        // 2.2.0
    degreeOut.clear();
    degreeCacheDirty = false;
    DeselectAll();
    RequestRedraw();
}

std::vector<std::string> UltraCanvasNodeDiagram::GetSelectedNodeIds() const {
    return std::vector<std::string>(selectedNodes.begin(), selectedNodes.end());
}

std::vector<std::string> UltraCanvasNodeDiagram::GetSelectedLinkIds() const {
    return std::vector<std::string>(selectedLinks.begin(), selectedLinks.end());
}

bool UltraCanvasNodeDiagram::IsNodeSelected(const std::string& id) const {
    return selectedNodes.count(id) > 0;
}

bool UltraCanvasNodeDiagram::IsLinkSelected(const std::string& id) const {
    return selectedLinks.count(id) > 0;
}

void UltraCanvasNodeDiagram::NotifySelectionChange() {
    if (onSelectionChange) {
        onSelectionChange(GetSelectedNodeIds(), GetSelectedLinkIds());
    }
}

// =============================================================================
// VIEWPORT
// =============================================================================

// =============================================================================
// VIEWPORT - forwards onto the shared UltraCanvasDiagramViewport (2.1.0).
// The element keeps its public API; the mechanics live in the shared component.
// =============================================================================

void UltraCanvasNodeDiagram::SyncViewportSize() {
    viewport.SetViewportSize(finalBounds.width, finalBounds.height);
}

DiagramContentBounds UltraCanvasNodeDiagram::ComputeContentBounds() const {
    DiagramContentBounds bounds;
    for (const auto& pair : nodes) {
        const auto& n = pair.second;
        bounds.Include(n.x, n.y);
        bounds.Include(n.x + n.width, n.y + n.height);
        // 2.5.0: and the paragraph beside it.
        if (!n.annotation.empty()) {
            const Rect2Dd note = ComputeAnnotationBounds(n, nullptr);
            if (note.width > 0.0 && note.height > 0.0) {
                bounds.Include(note.x, note.y);
                bounds.Include(note.x + note.width, note.y + note.height);
            }
        }
    }
    // 2.2.0: cluster boxes extend past their members by the group padding, so
    // FitView and the minimap must account for them or the boxes get clipped.
    if (groupsVisible) {
        for (const auto& group : groups) {
            if (!group.visible) continue;
            Rect2Dd box = ComputeGroupBounds(group);
            if (box.width <= 0.0 || box.height <= 0.0) continue;
            bounds.Include(box.x, box.y);
            bounds.Include(box.x + box.width, box.y + box.height);
            // 2.5.0: a title outside its box is content too.
            if (!group.label.empty() && IsOutsideLabel(group.labelPosition)) {
                double zoom = viewport.GetZoomLevel();
                if (zoom < 0.001) zoom = 1.0;
                int textW = 0, textH = 0;
                MeasureText(group.label, group.labelFontSize / zoom, FontWeight::Bold, textW, textH);
                const Point2Dd at = GroupTitleOrigin(group.labelPosition, box, textW, textH,
                                                     group.labelMargin / zoom);
                bounds.Include(at.x, at.y);
                bounds.Include(at.x + textW, at.y + textH);
            }
        }
    }
    // 2.5.0: and the points a link is led through.
    for (const auto& link : links) {
        for (const auto& point : link.waypoints) bounds.Include(point.x, point.y);
    }
    return bounds;
}

void UltraCanvasNodeDiagram::SetZoomLevel(double zoom) {
    viewport.SetZoomLevel(zoom);
    NotifyViewportChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetPanOffset(double x, double y) {
    viewport.SetPanOffset(x, y);
    NotifyViewportChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ZoomIn(double factor) {
    SetZoomLevel(viewport.GetZoomLevel() * factor);
}

void UltraCanvasNodeDiagram::ZoomOut(double factor) {
    SetZoomLevel(viewport.GetZoomLevel() / factor);
}

void UltraCanvasNodeDiagram::FitView(double padding) {
    if (nodes.empty()) return;
    SyncViewportSize();
    if (!viewport.FitView(ComputeContentBounds(), padding)) return;
    NotifyViewportChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::CenterOn(double worldX, double worldY) {
    SyncViewportSize();
    viewport.CenterOn(worldX, worldY);
    NotifyViewportChange();
    RequestRedraw();
}

void UltraCanvasNodeDiagram::ClampZoom() {
    viewport.SetZoomLevel(viewport.GetZoomLevel());  // Re-applies the clamp
}

void UltraCanvasNodeDiagram::NotifyViewportChange() {
    if (onViewportChange) {
        Point2Dd pan = viewport.GetPanOffset();
        onViewportChange(viewport.GetZoomLevel(), pan.x, pan.y);
    }
}

double UltraCanvasNodeDiagram::GetZoomLevel() const {
    return viewport.GetZoomLevel();
}

Point2Dd UltraCanvasNodeDiagram::GetPanOffset() const {
    return viewport.GetPanOffset();
}

void UltraCanvasNodeDiagram::SetMinZoom(double minZ) {
    viewport.SetZoomRange(minZ, viewport.GetMaxZoom());
}

void UltraCanvasNodeDiagram::SetMaxZoom(double maxZ) {
    viewport.SetZoomRange(viewport.GetMinZoom(), maxZ);
}

// =============================================================================
// SNAP-TO-GRID
// =============================================================================

void UltraCanvasNodeDiagram::SetSnapToGrid(bool enabled) {
    viewport.SetSnapToGrid(enabled);
}

void UltraCanvasNodeDiagram::SetSnapGrid(double snapX, double snapY) {
    viewport.SetSnapGrid(snapX, snapY);
}

bool UltraCanvasNodeDiagram::IsSnapToGridEnabled() const {
    return viewport.IsSnapToGridEnabled();
}

Point2Dd UltraCanvasNodeDiagram::SnapPoint(const Point2Dd& p) const {
    return viewport.SnapPoint(p);
}

// =============================================================================
// MINIMAP CONFIG
// =============================================================================

void UltraCanvasNodeDiagram::SetMinimapVisible(bool visible) {
    viewport.SetMinimapVisible(visible);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetMinimapPosition(NodeDiagramPanelPosition pos) {
    viewport.SetMinimapPosition(pos);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetMinimapConfig(const NodeDiagramMinimapConfig& cfg) {
    viewport.SetMinimapConfig(cfg);
    RequestRedraw();
}

NodeDiagramMinimapConfig UltraCanvasNodeDiagram::GetMinimapConfig() const {
    return viewport.MinimapConfig();
}

// =============================================================================
// CONTROLS CONFIG
// =============================================================================

void UltraCanvasNodeDiagram::SetControlsVisible(bool visible) {
    viewport.SetControlsVisible(visible);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetControlsPosition(NodeDiagramPanelPosition pos) {
    viewport.SetControlsPosition(pos);
    RequestRedraw();
}

void UltraCanvasNodeDiagram::SetControlsConfig(const NodeDiagramControlsConfig& cfg) {
    viewport.SetControlsConfig(cfg);
    RequestRedraw();
}

NodeDiagramControlsConfig UltraCanvasNodeDiagram::GetControlsConfig() const {
    return viewport.ControlsConfig();
}

// =============================================================================
// COORDINATE TRANSFORMS
// =============================================================================

Point2Dd UltraCanvasNodeDiagram::ScreenToWorld(const Point2Di& screenPos) const {
    return viewport.ScreenToWorld(screenPos);
}

Point2Di UltraCanvasNodeDiagram::WorldToScreen(const Point2Dd& worldPos) const {
    return viewport.WorldToScreen(worldPos);
}

double UltraCanvasNodeDiagram::CalculateDistance(const Point2Dd& a, const Point2Dd& b) const {
    double dx = b.x - a.x;
    double dy = b.y - a.y;
    return std::sqrt(dx * dx + dy * dy);
}

// =============================================================================
// HANDLE GEOMETRY
// =============================================================================

Point2Dd UltraCanvasNodeDiagram::GetHandleWorldPosition(const NodeDiagramNode& node,
                                                         const NodeHandle& handle) const {
    Point2Dd p;
    switch (handle.position) {
        case HandlePosition::Top:
            p.x = node.x + node.width / 2.0 + handle.offsetX;
            p.y = node.y + handle.offsetY;
            break;
        case HandlePosition::Right:
            p.x = node.x + node.width + handle.offsetX;
            p.y = node.y + node.height / 2.0 + handle.offsetY;
            break;
        case HandlePosition::Bottom:
            p.x = node.x + node.width / 2.0 + handle.offsetX;
            p.y = node.y + node.height + handle.offsetY;
            break;
        case HandlePosition::Left:
        default:
            p.x = node.x + handle.offsetX;
            p.y = node.y + node.height / 2.0 + handle.offsetY;
            break;
    }
    return p;
}

HandlePosition UltraCanvasNodeDiagram::InferHandleSide(const NodeDiagramNode& fromNode,
                                                       const NodeDiagramNode& toNode) const {
    // Pick the face of fromNode that points towards toNode (dominant axis)
    double fcx = fromNode.x + fromNode.width  * 0.5f;
    double fcy = fromNode.y + fromNode.height * 0.5f;
    double tcx = toNode.x   + toNode.width    * 0.5f;
    double tcy = toNode.y   + toNode.height   * 0.5f;
    double dx = tcx - fcx;
    double dy = tcy - fcy;
    if (std::abs(dx) >= std::abs(dy)) {
        return (dx >= 0.0) ? HandlePosition::Right : HandlePosition::Left;
    } else {
        return (dy >= 0.0) ? HandlePosition::Bottom : HandlePosition::Top;
    }
}

// =============================================================================
// HIT TESTING - PROPER PER-SHAPE
// =============================================================================
//
// Iteration order: nodes in REVERSE z-order so the topmost is hit first.
// We test in WORLD coordinates, so PointInNode receives a world point.
// =============================================================================

bool UltraCanvasNodeDiagram::PointInNode(const NodeDiagramNode& node, const Point2Dd& worldPos) const {
    // First a quick AABB reject for everything except Cloud which extends slightly
    double halfW = node.width  * 0.5f;
    double halfH = node.height * 0.5f;
    double cx = node.x + halfW;
    double cy = node.y + halfH;
    double dx = worldPos.x - cx;
    double dy = worldPos.y - cy;
    
    switch (node.shape) {
        case NodeShape::Circle: {
            double r = std::min(halfW, halfH);
            return (dx * dx + dy * dy) <= (r * r);
        }
        case NodeShape::Square:
        case NodeShape::RoundedSquare:
        case NodeShape::Rectangle: {
            return std::abs(dx) <= halfW && std::abs(dy) <= halfH;
        }
        case NodeShape::Diamond: {
            // |dx|/halfW + |dy|/halfH <= 1
            if (halfW <= 0 || halfH <= 0) return false;
            return (std::abs(dx) / halfW + std::abs(dy) / halfH) <= 1.0;
        }
        case NodeShape::Ellipse: {
            if (halfW <= 0 || halfH <= 0) return false;
            double nx = dx / halfW;
            double ny = dy / halfH;
            return (nx * nx + ny * ny) <= 1.0;
        }
        case NodeShape::Hexagon:
            // 2.5.0: the hexagon itself (an ellipse around it before).
            if (halfW <= 0 || halfH <= 0) return false;
            return PointInPolygon(HexagonPoints(node), worldPos);
        case NodeShape::Triangle: {
            // Apex at top center, base at bottom edge.
            // Outside vertical band -> miss.
            if (dy < -halfH || dy > halfH) return false;
            // Width at this y: 0 at top apex, full width at base.
            double t = (dy + halfH) / node.height;  // 0 at apex, 1 at base
            double halfWAtY = halfW * t;
            return std::abs(dx) <= halfWAtY;
        }
        case NodeShape::Star:
            // 2.5.0: the star itself (the circle around it before).
            if (halfW <= 0 || halfH <= 0) return false;
            return PointInPolygon(StarPoints(node), worldPos);
        case NodeShape::Cloud: {
            // 2.5.0: any of the cloud's lobes (the ellipse around it before).
            for (const Rect2Dd& lobe : CloudLobes(Rect2Dd(node.x, node.y, node.width, node.height))) {
                if (PointInEllipseBox(lobe, worldPos)) return true;
            }
            return false;
        }
    }
    return false;
}

std::string UltraCanvasNodeDiagram::FindNodeAt(const Point2Di& screenPos) {
    Point2Dd worldPos = ScreenToWorld(screenPos);
    
    // Iterate in reverse z-order (topmost first)
    for (auto it = nodeOrder.rbegin(); it != nodeOrder.rend(); ++it) {
        auto nodeIt = nodes.find(*it);
        if (nodeIt == nodes.end()) continue;
        if (PointInNode(nodeIt->second, worldPos)) {
            return nodeIt->first;
        }
    }
    return "";
}

std::string UltraCanvasNodeDiagram::FindLinkAt(const Point2Di& screenPos) {
    Point2Dd worldPos = ScreenToWorld(screenPos);
    double toleranceWorld = LINK_HIT_TOLERANCE / viewport.GetZoomLevel();

    // 2.5.0: against the line as it is drawn - its curve, its steps, its
    // waypoints - not the straight line between the two centres.
    std::vector<Point2Dd> path;
    for (const auto& link : links) {
        if (!BuildLinkPath(link, path)) continue;
        for (size_t i = 1; i < path.size(); ++i) {
            const double sx = path[i - 1].x, sy = path[i - 1].y;
            const double dx = path[i].x - sx, dy = path[i].y - sy;
            const double lengthSq = dx * dx + dy * dy;
            double t = lengthSq > 0.0 ? ((worldPos.x - sx) * dx + (worldPos.y - sy) * dy) / lengthSq : 0.0;
            t = std::clamp(t, 0.0, 1.0);
            const double distX = worldPos.x - (sx + t * dx);
            const double distY = worldPos.y - (sy + t * dy);
            if (std::sqrt(distX * distX + distY * distY) <= toleranceWorld) return link.id;
        }
    }
    return "";
}

std::pair<std::string, std::string> UltraCanvasNodeDiagram::FindHandleAt(const Point2Di& screenPos) {
    Point2Dd worldPos = ScreenToWorld(screenPos);
    
    // Iterate in reverse z-order so handles of the topmost node win
    for (auto it = nodeOrder.rbegin(); it != nodeOrder.rend(); ++it) {
        auto nodeIt = nodes.find(*it);
        if (nodeIt == nodes.end()) continue;
        const auto& node = nodeIt->second;
        
        for (const auto& handle : node.handles) {
            if (!handle.connectable) continue;
            Point2Dd hp = GetHandleWorldPosition(node, handle);
            double dx = worldPos.x - hp.x;
            double dy = worldPos.y - hp.y;
            double r = handle.radius + HANDLE_HIT_TOLERANCE / viewport.GetZoomLevel();
            if ((dx * dx + dy * dy) <= (r * r)) {
                return { node.id, handle.id };
            }
        }
    }
    return { "", "" };
}

bool UltraCanvasNodeDiagram::PointInMinimap(const Point2Di& screenPos) const {
    return viewport.PointInMinimap(screenPos);
}

int UltraCanvasNodeDiagram::FindControlButtonAt(const Point2Di& screenPos) {
    return viewport.FindControlButtonAt(screenPos);
}



// =============================================================================
// MAIN RENDER
// =============================================================================

void UltraCanvasNodeDiagram::Render(IRenderContext* ctx, const Rect2Df& dirtyRect) {
    if (!ctx || !IsVisible()) return;

    // Keep the shared viewport's drawable area in step with the element size,
    // so overlay placement and FitView stay correct after a resize.
    SyncViewportSize();

    // 2.4.0: labels measured with the real font. Whatever changed what a
    // label needs since the last frame (a node, a name, a shape, the font,
    // the fit, or a layout run before there was a window to measure in) is
    // settled here, before anything is drawn: a node too small for its label
    // grows, and the nodes it then touches move apart.
    if (labelFitDirty) {
        labelFitDirty = false;
        const int grew = GrowNodesForLabels(ctx);
        if (grew > 0) ResolveOverlaps(6.0);
        const bool refit = refitViewAfterMeasure && autoFitOnLayout && !nodes.empty();
        refitViewAfterMeasure = false;
        if (refit) FitView();
        // The boxes' title room depends on the zoom the fit chose.
        SettleGroups(refit);
    }
    
    // Background (in screen space, no transform)
    ctx->SetFillPaint(style.backgroundColor);
    ctx->FillRectangle(GetLocalBounds());
    
    // Apply viewport transform: translate then scale.
    // After this, all draw calls accept WORLD coordinates.
    ctx->PushState();
    Point2Dd pan = viewport.GetPanOffset();
    ctx->Translate(pan.x, pan.y);
    ctx->Scale(viewport.GetZoomLevel(), viewport.GetZoomLevel());
    
    if (style.showGrid) {
        RenderGrid(ctx);
    }

    // 2.2.0: cluster containers sit behind the links so edges crossing between
    // clusters stay readable on top of the boxes.
    if (groupsVisible && !groups.empty()) {
        RenderGroups(ctx);
    }

    RenderLinks(ctx);
    RenderNodes(ctx);

    // 2.2.0: group titles go LAST. Drawn with the boxes they end up underneath
    // whichever node happens to sit in that corner, and a cluster title is
    // exactly the label you cannot afford to lose.
    if (groupsVisible && !groups.empty()) {
        RenderGroupTitles(ctx);
    }
    
    // In-progress drag-to-connect line stays in WORLD space
    if (isConnecting) {
        RenderConnectionLine(ctx);
    }
    
    // Selection box also in WORLD space
    if (isSelectingBox) {
        RenderSelectionBox(ctx);
    }
    
    ctx->PopState();
    
    // Overlays in SCREEN space (after PopState)
    if (viewport.IsMinimapVisible()) {
        RenderMinimap(ctx);
    }
    if (viewport.AreControlsVisible()) {
        RenderControls(ctx);
    }
    if (legend.visible && !legend.entries.empty()) {
        RenderLegend(ctx);   // 2.2.0
    }
}

// =============================================================================
// CLUSTER CONTAINERS (NEW in 2.2.0)
// =============================================================================
//
// Rendered in WORLD space, before the links, so a box never covers the edges
// that cross it. Bounds are recomputed every frame rather than cached: node
// positions change on drag and on every layout run, and re-deriving a box from
// its members is a handful of comparisons.
// =============================================================================

void UltraCanvasNodeDiagram::RenderGroups(IRenderContext* ctx) {
    for (const auto& group : groups) {
        if (!group.visible) continue;

        Rect2Dd box = ComputeGroupBounds(group);
        if (box.width <= 0.0 || box.height <= 0.0) continue;

        // Fill first (usually a very low alpha wash, or fully transparent)
        if (group.fillColor.a > 0) {
            ctx->SetFillPaint(group.fillColor);
            if (group.cornerRadius > 0.0) {
                ctx->FillRoundedRectangle(box, group.cornerRadius);
            } else {
                ctx->FillRectangle(box);
            }
        }

        // Border. Stroke width is divided by the zoom so the box outline stays
        // visually constant instead of thickening as the user zooms in.
        if (group.borderWidth > 0.0 && group.borderColor.a > 0) {
            double zoom = viewport.GetZoomLevel();
            if (zoom < 0.001) zoom = 1.0;

            ctx->SetStrokePaint(group.borderColor);
            ctx->SetStrokeWidth(group.borderWidth / zoom);

            if (group.dashed) {
                ctx->SetLineDash(UCDashPattern({group.dashLength / zoom,
                                                 group.dashGap / zoom}, 0.0));
            }

            if (group.cornerRadius > 0.0) {
                ctx->DrawRoundedRectangle(box, group.cornerRadius);
            } else {
                ctx->DrawRectangle(box);
            }

            if (group.dashed) {
                ctx->SetLineDash(UCDashPattern());   // Restore solid
            }
        }
    }
}

void UltraCanvasNodeDiagram::RenderGroupTitles(IRenderContext* ctx) {
    for (const auto& group : groups) {
        if (!group.visible) continue;
        if (group.labelPosition == GroupLabelPosition::NoLabel) continue;
        if (group.label.empty()) continue;

        Rect2Dd box = ComputeGroupBounds(group);
        if (box.width <= 0.0 || box.height <= 0.0) continue;

        RenderGroupLabel(ctx, group, box);
    }
}

void UltraCanvasNodeDiagram::RenderGroupLabel(IRenderContext* ctx,
                                               const NodeDiagramGroup& group,
                                               const Rect2Dd& box) {
    // Titles are drawn inside the world transform (so they track their box) but
    // sized in SCREEN pixels: dividing by the zoom keeps a cluster title legible
    // and proportionate at every zoom level, the same trick the box border uses.
    if (group.labelPosition == GroupLabelPosition::NoLabel) return;
    double zoom = viewport.GetZoomLevel();
    if (zoom < 0.001) zoom = 1.0;

    ctx->SetTextPaint(group.labelColor);
    ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
    ctx->SetFontSize(group.labelFontSize / zoom);

    Size2Di dims = ctx->GetTextLineDimensions(group.label);
    // 2.5.0: inside any corner or outside any edge - see GroupTitleOrigin().
    const Point2Dd at = GroupTitleOrigin(group.labelPosition, box, dims.width, dims.height,
                                         group.labelMargin / zoom);
    ctx->DrawText(group.label, {at.x, at.y});
}

// =============================================================================
// COLOR LEGEND OVERLAY (NEW in 2.2.0)
// =============================================================================
//
// Screen space, like the minimap and controls: a legend that panned away with
// the diagram would be useless. Panel size is measured from the actual text so
// long category names are never clipped.
// =============================================================================

Rect2Dd UltraCanvasNodeDiagram::ComputeLegendPanel(IRenderContext* ctx) const {
    ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
    ctx->SetFontSize(legend.fontSize);

    double rowHeight = std::max(legend.swatchHeight,
                                 static_cast<double>(ctx->GetTextLineHeight("Ag")));
    double widest = 0.0;
    for (const auto& entry : legend.entries) {
        double w = static_cast<double>(ctx->GetTextLineWidth(entry.label));
        widest = std::max(widest, w);
    }

    double titleHeight = 0.0;
    if (!legend.title.empty()) {
        ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
        ctx->SetFontSize(legend.titleFontSize);
        titleHeight = static_cast<double>(ctx->GetTextLineHeight(legend.title)) + legend.titleGap;
        widest = std::max(widest, static_cast<double>(ctx->GetTextLineWidth(legend.title))
                                   - legend.swatchWidth - legend.swatchGap);
    }

    size_t rows = legend.entries.size();
    double contentW = legend.swatchWidth + legend.swatchGap + widest;
    double contentH = titleHeight
                    + static_cast<double>(rows) * rowHeight
                    + static_cast<double>(rows > 0 ? rows - 1 : 0) * legend.rowGap;

    double panelW = contentW + legend.innerPadding * 2.0;
    double panelH = contentH + legend.innerPadding * 2.0;

    double x = legend.padding;
    double y = legend.padding;
    switch (legend.position) {
        case DiagramPanelPosition::TopLeft:
            break;
        case DiagramPanelPosition::TopRight:
            x = finalBounds.width - panelW - legend.padding;
            break;
        case DiagramPanelPosition::BottomLeft:
            y = finalBounds.height - panelH - legend.padding;
            break;
        case DiagramPanelPosition::BottomRight:
            x = finalBounds.width  - panelW - legend.padding;
            y = finalBounds.height - panelH - legend.padding;
            break;
    }

    return Rect2Dd(x, y, panelW, panelH);
}

void UltraCanvasNodeDiagram::RenderLegend(IRenderContext* ctx) {
    Rect2Dd panel = ComputeLegendPanel(ctx);

    if (legend.showBackground) {
        ctx->SetFillPaint(legend.backgroundColor);
        ctx->FillRoundedRectangle(panel, 4.0);
        ctx->SetStrokePaint(legend.borderColor);
        ctx->SetStrokeWidth(1.0);
        ctx->DrawRoundedRectangle(panel, 4.0);
    }

    double x = panel.x + legend.innerPadding;
    double y = panel.y + legend.innerPadding;

    if (!legend.title.empty()) {
        ctx->SetTextPaint(legend.textColor);
        ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
        ctx->SetFontSize(legend.titleFontSize);
        double titleH = static_cast<double>(ctx->GetTextLineHeight(legend.title));
        ctx->DrawText(legend.title, {x, y});
        y += titleH + legend.titleGap;
    }

    ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
    ctx->SetFontSize(legend.fontSize);
    double rowHeight = std::max(legend.swatchHeight,
                                 static_cast<double>(ctx->GetTextLineHeight("Ag")));

    for (const auto& entry : legend.entries) {
        double swatchY = y + (rowHeight - legend.swatchHeight) * 0.5;

        ctx->SetFillPaint(entry.color);
        ctx->FillRectangle(Rect2Dd(x, swatchY, legend.swatchWidth, legend.swatchHeight));
        if (legend.showSwatchBorder) {
            ctx->SetStrokePaint(legend.swatchBorderColor);
            ctx->SetStrokeWidth(0.5);
            ctx->DrawRectangle(Rect2Dd(x, swatchY, legend.swatchWidth, legend.swatchHeight));
        }

        ctx->SetTextPaint(legend.textColor);
        double textH = static_cast<double>(ctx->GetTextLineHeight(entry.label));
        ctx->DrawText(entry.label,
                      {x + legend.swatchWidth + legend.swatchGap,
                       y + (rowHeight - textH) * 0.5});

        y += rowHeight + legend.rowGap;
    }
}

// =============================================================================
// GRID
// =============================================================================
//
// Grid is rendered in WORLD space. To make it cover the visible viewport at
// any zoom/pan, we compute the world rectangle that maps to the screen bounds
// and step through grid lines starting from a multiple of gridSpacing.
// =============================================================================

void UltraCanvasNodeDiagram::RenderGrid(IRenderContext* ctx) {
    ctx->SetStrokePaint(style.gridColor);
    ctx->SetStrokeWidth(1.0 / viewport.GetZoomLevel());  // Keep line visually constant at 1px
    
    double spacing = style.gridSpacing;
    if (spacing < 1.0) return;
    
    Point2Dd topLeft     = ScreenToWorld({0,0});
    Point2Dd bottomRight = ScreenToWorld(Point2Di(finalBounds.width,
                                                   finalBounds.height));
    
    double startX = std::floor(topLeft.x / spacing) * spacing;
    double endX   = std::ceil (bottomRight.x / spacing) * spacing;
    double startY = std::floor(topLeft.y / spacing) * spacing;
    double endY   = std::ceil (bottomRight.y / spacing) * spacing;
    
    for (double x = startX; x <= endX; x += spacing) {
        ctx->DrawLine({x, topLeft.y}, {x, bottomRight.y});
    }
    for (double y = startY; y <= endY; y += spacing) {
        ctx->DrawLine({topLeft.x, y}, {bottomRight.x, y});
    }
}

// =============================================================================
// LINK PATH BUILDERS
// =============================================================================
//
// All paths are returned as polylines for hit-testing and uniform rendering.
// Bezier paths use cubic De Casteljau sampled at 24 steps.
// =============================================================================

void UltraCanvasNodeDiagram::BuildLinkBezier(const Point2Dd& src, const Point2Dd& tgt,
                                              HandlePosition srcSide, HandlePosition tgtSide,
                                              std::vector<Point2Dd>& outPath) const {
    // Control point offset: tangent perpendicular to face, length proportional
    // to distance for organic curvature.
    double dx = tgt.x - src.x;
    double dy = tgt.y - src.y;
    double dist = std::sqrt(dx * dx + dy * dy);
    double offset = std::max(40.0, dist * 0.4f);
    
    auto offsetForSide = [offset](HandlePosition side) {
        switch (side) {
            case HandlePosition::Right:  return Point2Dd( offset,  0.0);
            case HandlePosition::Left:   return Point2Dd(-offset,  0.0);
            case HandlePosition::Bottom: return Point2Dd( 0.0,    offset);
            case HandlePosition::Top:    return Point2Dd( 0.0,   -offset);
        }
        return Point2Dd(offset, 0.0);
    };
    
    Point2Dd cp1Off = offsetForSide(srcSide);
    Point2Dd cp2Off = offsetForSide(tgtSide);
    
    Point2Dd cp1(src.x + cp1Off.x, src.y + cp1Off.y);
    Point2Dd cp2(tgt.x + cp2Off.x, tgt.y + cp2Off.y);
    
    const int segments = 24;
    outPath.clear();
    outPath.reserve(segments + 1);
    for (int i = 0; i <= segments; ++i) {
        double t = static_cast<double>(i) / segments;
        double omt = 1.0 - t;
        double omt2 = omt * omt;
        double omt3 = omt2 * omt;
        double t2 = t * t;
        double t3 = t2 * t;
        double bx = omt3 * src.x + 3.0 * omt2 * t * cp1.x + 3.0 * omt * t2 * cp2.x + t3 * tgt.x;
        double by = omt3 * src.y + 3.0 * omt2 * t * cp1.y + 3.0 * omt * t2 * cp2.y + t3 * tgt.y;
        outPath.emplace_back(bx, by);
    }
}

void UltraCanvasNodeDiagram::BuildLinkStep(const Point2Dd& src, const Point2Dd& tgt,
                                            HandlePosition srcSide, HandlePosition tgtSide,
                                            bool smooth, std::vector<Point2Dd>& outPath) const {
    // smooth=false -> sharp orthogonal; smooth=true -> rounded corners
    // (for now both produce the same polyline — corner rounding can be added later).
    (void)smooth;
    
    outPath.clear();
    outPath.push_back(src);
    
    bool srcHorizontal = (srcSide == HandlePosition::Left || srcSide == HandlePosition::Right);
    bool tgtHorizontal = (tgtSide == HandlePosition::Left || tgtSide == HandlePosition::Right);
    
    if (srcHorizontal && tgtHorizontal) {
        // H-V-H pattern
        double midX = (src.x + tgt.x) * 0.5f;
        outPath.emplace_back(midX, src.y);
        outPath.emplace_back(midX, tgt.y);
    }
    else if (!srcHorizontal && !tgtHorizontal) {
        // V-H-V pattern
        double midY = (src.y + tgt.y) * 0.5f;
        outPath.emplace_back(src.x, midY);
        outPath.emplace_back(tgt.x, midY);
    }
    else if (srcHorizontal && !tgtHorizontal) {
        // H-V: leave horizontally, then vertical to target
        outPath.emplace_back(tgt.x, src.y);
    }
    else {
        // V-H: leave vertically, then horizontal to target
        outPath.emplace_back(src.x, tgt.y);
    }
    
    outPath.push_back(tgt);
}

// =============================================================================
// LINKS
// =============================================================================

void UltraCanvasNodeDiagram::RenderLinks(IRenderContext* ctx) {
    // 2.5.0: the highlighted links last, so a path reads as one line over
    // the links it crosses.
    for (const auto& link : links) {
        if (!link.highlighted) RenderLink(ctx, link);
    }
    for (const auto& link : links) {
        if (link.highlighted) RenderLink(ctx, link);
    }
}

// 2.5.0: the line a link is drawn along. Its ends are the handles it names,
// else the centres of its nodes; between them it goes through the link's
// waypoints (a Catmull-Rom curve through them for Bezier, straight runs
// otherwise) or, without any, takes its style's own route. An end on a node
// is then cut where the line leaves the node's shape - PointInNode() is the
// outline, so the cut follows a star's points and a cloud's lobes - which is
// what puts an arrowhead on the outline instead of under the node.
bool UltraCanvasNodeDiagram::BuildLinkPath(const NodeDiagramLink& link, std::vector<Point2Dd>& path,
                                           bool* outSourceCut, bool* outTargetCut) const {
    path.clear();
    if (outSourceCut) *outSourceCut = false;
    if (outTargetCut) *outTargetCut = false;
    const auto* sourceNode = GetNode(link.sourceNodeId);
    const auto* targetNode = GetNode(link.targetNodeId);
    if (!sourceNode || !targetNode) return false;

    Point2Dd srcPoint, tgtPoint;
    HandlePosition srcSide = HandlePosition::Right;
    HandlePosition tgtSide = HandlePosition::Left;

    bool srcHandleResolved = false;
    if (!link.sourceHandleId.empty()) {
        for (const auto& h : sourceNode->handles) {
            if (h.id == link.sourceHandleId) {
                srcPoint = GetHandleWorldPosition(*sourceNode, h);
                srcSide = h.position;
                srcHandleResolved = true;
                break;
            }
        }
    }
    if (!srcHandleResolved) {
        srcPoint.x = sourceNode->x + sourceNode->width  / 2.0;
        srcPoint.y = sourceNode->y + sourceNode->height / 2.0;
        srcSide = InferHandleSide(*sourceNode, *targetNode);
    }

    bool tgtHandleResolved = false;
    if (!link.targetHandleId.empty()) {
        for (const auto& h : targetNode->handles) {
            if (h.id == link.targetHandleId) {
                tgtPoint = GetHandleWorldPosition(*targetNode, h);
                tgtSide = h.position;
                tgtHandleResolved = true;
                break;
            }
        }
    }
    if (!tgtHandleResolved) {
        tgtPoint.x = targetNode->x + targetNode->width  / 2.0;
        tgtPoint.y = targetNode->y + targetNode->height / 2.0;
        tgtSide = InferHandleSide(*targetNode, *sourceNode);
    }

    if (!link.waypoints.empty()) {
        std::vector<Point2Dd> through;
        through.reserve(link.waypoints.size() + 2);
        through.push_back(srcPoint);
        through.insert(through.end(), link.waypoints.begin(), link.waypoints.end());
        through.push_back(tgtPoint);
        if (link.style == LinkStyle::Bezier) {
            // Catmull-Rom: through every point, the ends repeated.
            const int segments = 16;
            path.push_back(through.front());
            for (size_t i = 0; i + 1 < through.size(); ++i) {
                const Point2Dd& p0 = through[i == 0 ? 0 : i - 1];
                const Point2Dd& p1 = through[i];
                const Point2Dd& p2 = through[i + 1];
                const Point2Dd& p3 = through[std::min(i + 2, through.size() - 1)];
                for (int k = 1; k <= segments; ++k) {
                    const double t = static_cast<double>(k) / segments, t2 = t * t, t3 = t2 * t;
                    path.emplace_back(
                        0.5 * (2.0 * p1.x + (p2.x - p0.x) * t + (2.0 * p0.x - 5.0 * p1.x + 4.0 * p2.x - p3.x) * t2 +
                               (3.0 * p1.x - p0.x - 3.0 * p2.x + p3.x) * t3),
                        0.5 * (2.0 * p1.y + (p2.y - p0.y) * t + (2.0 * p0.y - 5.0 * p1.y + 4.0 * p2.y - p3.y) * t2 +
                               (3.0 * p1.y - p0.y - 3.0 * p2.y + p3.y) * t3));
                }
            }
        } else {
            path = through;
        }
    } else {
        switch (link.style) {
            case LinkStyle::Bezier:
                BuildLinkBezier(srcPoint, tgtPoint, srcSide, tgtSide, path);
                break;
            case LinkStyle::SmoothStep:
                BuildLinkStep(srcPoint, tgtPoint, srcSide, tgtSide, true, path);
                break;
            case LinkStyle::Step:
                BuildLinkStep(srcPoint, tgtPoint, srcSide, tgtSide, false, path);
                break;
            case LinkStyle::Straight:
            default:
                path = { srcPoint, tgtPoint };
                break;
        }
    }

    // Cut the start of `path` where it leaves `node`: the first point outside
    // it, and the crossing between that and the point before, by bisection.
    // Nothing to cut when the path starts outside the node or never leaves it
    // (two nodes on top of each other).
    auto cutStart = [this](std::vector<Point2Dd>& line, const NodeDiagramNode& node) {
        if (line.size() < 2 || !PointInNode(node, line.front())) return false;
        size_t out = 1;
        while (out < line.size() && PointInNode(node, line[out])) ++out;
        if (out >= line.size()) return false;
        Point2Dd inside = line[out - 1], outside = line[out];
        for (int i = 0; i < 16; ++i) {
            const Point2Dd mid((inside.x + outside.x) * 0.5, (inside.y + outside.y) * 0.5);
            if (PointInNode(node, mid)) inside = mid; else outside = mid;
        }
        line.erase(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(out - 1));
        line.front() = outside;
        return true;
    };
    if (!srcHandleResolved && sourceNode != targetNode) {
        const bool cut = cutStart(path, *sourceNode);
        if (outSourceCut) *outSourceCut = cut;
    }
    if (!tgtHandleResolved && sourceNode != targetNode) {
        std::reverse(path.begin(), path.end());
        const bool cut = cutStart(path, *targetNode);
        std::reverse(path.begin(), path.end());
        if (outTargetCut) *outTargetCut = cut;
    }
    return path.size() >= 2;
}

void UltraCanvasNodeDiagram::RenderLink(IRenderContext* ctx, const NodeDiagramLink& link) {
    std::vector<Point2Dd> path;
    bool targetCut = false;
    if (!BuildLinkPath(link, path, nullptr, &targetCut)) return;

    // Style resolution: selection > hover > highlight (2.5.0) > base
    Color linkColor = link.highlighted ? link.highlightColor : link.lineColor;
    double linkWidth = link.highlighted ? link.highlightWidth : link.lineWidth;
    if (link.isSelected) {
        linkColor = style.selectionColor;
        linkWidth = linkWidth + 1.5f;
    } else if (hoveredLinkId == link.id) {
        linkColor = Color(
            std::min(255, linkColor.r + 30),
            std::min(255, linkColor.g + 30),
            std::min(255, linkColor.b + 30),
            linkColor.a
        );
    }

    // Draw the polyline
    ctx->SetStrokePaint(linkColor);
    ctx->SetStrokeWidth(linkWidth);
    for (size_t i = 1; i < path.size(); ++i) {
        ctx->DrawLine(path[i - 1], path[i]);
    }

    // Arrow head: use last segment's local direction (lesson from BlockDiagram v2.3)
    if (link.directed && path.size() >= 2) {
        const Point2Dd& tip = path.back();
        const Point2Dd& prev = path[path.size() - 2];
        double ddx = tip.x - prev.x;
        double ddy = tip.y - prev.y;
        double dlen = std::sqrt(ddx * ddx + ddy * ddy);
        if (dlen > 0.001f) {
            ddx /= dlen;
            ddy /= dlen;
        } else {
            ddx = 1.0; ddy = 0.0;
        }
        // On a handle the tip is pulled back off it. 2.5.0: on a node's
        // outline it stops just clear of the node's border.
        double nudge = 6.0;
        if (targetCut) {
            const auto* targetNode = GetNode(link.targetNodeId);
            nudge = (targetNode ? targetNode->borderWidth * 0.5 : 0.0) + 1.0;
        }
        double arrowTipX = tip.x - ddx * nudge;
        double arrowTipY = tip.y - ddy * nudge;
        // A thick link gets a head to match.
        RenderArrowHead(ctx, arrowTipX, arrowTipY, ddx, ddy, linkColor, std::max(10.0, linkWidth * 3.0));
    }

    if (!link.label.empty()) {
        RenderLinkLabel(ctx, link);
    }
}

void UltraCanvasNodeDiagram::RenderLinkLabel(IRenderContext* ctx, const NodeDiagramLink& link) {
    if (link.label.empty()) return;

    // 2.5.0: halfway along the line as drawn - on the curve, between the
    // outlines - not halfway between the two centres.
    std::vector<Point2Dd> path;
    if (!BuildLinkPath(link, path)) return;
    double total = 0.0;
    for (size_t i = 1; i < path.size(); ++i) total += CalculateDistance(path[i - 1], path[i]);
    double midX = path.front().x, midY = path.front().y;
    double walked = 0.0;
    for (size_t i = 1; i < path.size(); ++i) {
        const double step = CalculateDistance(path[i - 1], path[i]);
        if (walked + step >= total * 0.5) {
            const double t = step > 0.0 ? (total * 0.5 - walked) / step : 0.0;
            midX = path[i - 1].x + (path[i].x - path[i - 1].x) * t;
            midY = path[i - 1].y + (path[i].y - path[i - 1].y) * t;
            break;
        }
        walked += step;
    }

    ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
    ctx->SetFontSize(style.baseFontSize - 1.0);

    Size2Di textDim = ctx->GetTextLineDimensions(link.label);
    int textWidth = textDim.width;
    int textHeight = textDim.height;

    double padding = 3.0;
    ctx->SetFillPaint(Color(255, 255, 255, 220));
    ctx->FillRoundedRectangle(
        Rect2Dd(
            midX - textWidth / 2.0 - padding,
            midY - textHeight / 2.0 - padding,
            textWidth + padding * 2,
            textHeight + padding * 2),
        3.0
    );

    ctx->SetTextPaint(Color(60, 60, 60, 255));
    // 2.0.6: Y is the TOP of text (Cairo+Pango), not baseline. Same canonical
    // pattern as RenderNodeLabel: top = midY - textHeight/2.
    ctx->DrawText(link.label,
                  {midX - textWidth  / 2.0,
                  midY - textHeight / 2.0});
}

void UltraCanvasNodeDiagram::RenderArrowHead(IRenderContext* ctx, double tipX, double tipY,
                                              double dirX, double dirY, const Color& color, double size) {
    // Two thick stroke lines forming a solid V at the tip.
    // Equivalent to a filled arrow at line widths >= 1.6, works without FillPolygon
    // (lesson from BlockDiagram v2.3).
    const double arrowAngle = 0.45f;
    double cosA = std::cos(arrowAngle);
    double sinA = std::sin(arrowAngle);
    
    // Rotate -dirX,-dirY by +/- arrowAngle to get the two rear points
    double backX = -dirX;
    double backY = -dirY;
    
    double ax1 = tipX + size * (backX * cosA - backY * sinA);
    double ay1 = tipY + size * (backX * sinA + backY * cosA);
    double ax2 = tipX + size * (backX * cosA + backY * sinA);
    double ay2 = tipY + size * (-backX * sinA + backY * cosA);
    
    double headStroke = 2.5f;
    ctx->SetStrokePaint(color);
    ctx->SetStrokeWidth(headStroke);
    ctx->DrawLine({ax1, ay1}, {tipX, tipY});
    ctx->DrawLine({ax2, ay2}, {tipX, tipY});
}

// =============================================================================
// NODES
// =============================================================================

bool UltraCanvasNodeDiagram::IsShowingIconsOnly() const {
    return detailZoom > 0.0 && viewport.GetZoomLevel() < detailZoom;
}

void UltraCanvasNodeDiagram::RenderNodes(IRenderContext* ctx) {
    const bool iconsOnly = IsShowingIconsOnly();
    // Render in z-order (back to front)
    for (const auto& nodeId : nodeOrder) {
        auto it = nodes.find(nodeId);
        if (it == nodes.end()) continue;
        const NodeDiagramNode& node = it->second;

        if (iconsOnly && !node.iconPath.empty()) {
            const bool named = node.isSelected || node.id == hoveredNodeId;
            if (!named) RenderNodeIconOnly(ctx, node, false);
            continue;
        }
        RenderNodeShape(ctx, node);
        RenderNodeLabel(ctx, node);
        if (!node.handles.empty()) {
            RenderNodeHandles(ctx, node);
        }
    }
    // 2.5.0: the annotations after every node, so none is covered by a
    // neighbour drawn later.
    for (const auto& nodeId : nodeOrder) {
        auto it = nodes.find(nodeId);
        if (it == nodes.end() || it->second.annotation.empty()) continue;
        RenderNodeAnnotation(ctx, it->second);
    }
    // The hovered or selected node's name, drawn last so no icon covers it.
    if (iconsOnly) {
        for (const auto& nodeId : nodeOrder) {
            auto it = nodes.find(nodeId);
            if (it == nodes.end() || it->second.iconPath.empty()) continue;
            if (it->second.isSelected || it->second.id == hoveredNodeId) RenderNodeIconOnly(ctx, it->second, true);
        }
    }
}

void UltraCanvasNodeDiagram::RenderNodeIconOnly(IRenderContext* ctx, const NodeDiagramNode& node, bool withLabel) {
    const double cx = node.x + node.width / 2.0;
    const double cy = node.y + node.height / 2.0;
    const double r = node.height / 2.0;
    const Color disc = node.iconBackground.a > 0 ? node.iconBackground : node.fillColor;

    if (node.shadow) {
        ctx->SetFillPaint(Color(0, 0, 0, 30));
        ctx->FillCircle({cx, cy + 2.0}, r + 1.0);
    }
    ctx->SetFillPaint(disc);
    ctx->FillCircle({cx, cy}, r);
    // A ring in the node's border colour where it has a heavy border (a hub),
    // the selection colour when selected.
    if (node.isSelected || node.borderWidth > 1.0) {
        ctx->SetStrokePaint(node.isSelected ? style.selectionColor : node.borderColor);
        ctx->SetStrokeWidth(node.isSelected ? style.selectionWidth : node.borderWidth);
        ctx->DrawCircle({cx, cy}, r + 2.0);
    }
    if (auto img = UCImage::Get(node.iconPath); img && img->IsValid()) {
        const double inset = r * 0.45;
        ctx->DrawImage(*img, Rect2Dd(cx - r + inset, cy - r + inset, 2 * (r - inset), 2 * (r - inset)),
                       ImageFitMode::Contain);
    }
    if (!withLabel || node.label.empty()) return;

    // The name in a pill under the disc, at a size that reads at this zoom.
    const double zoom = std::max(0.05, viewport.GetZoomLevel());
    const double fontSize = (node.fontSize > 0 ? node.fontSize : style.baseFontSize) * 1.15 / zoom;
    ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
    ctx->SetFontSize(fontSize);
    const Size2Di dim = ctx->GetTextLineDimensions(node.label);
    const double padX = 6.0 / zoom, padY = 3.0 / zoom;
    const Rect2Dd pill(cx - dim.width / 2.0 - padX, cy + r + 4.0 / zoom, dim.width + 2 * padX, dim.height + 2 * padY);
    ctx->SetFillPaint(Color(33, 33, 33, 230));
    ctx->FillRoundedRectangle(pill, pill.height / 2.0);
    ctx->SetTextPaint(Color(255, 255, 255, 255));
    ctx->DrawText(node.label, {pill.x + padX, pill.y + padY});
}

void UltraCanvasNodeDiagram::RenderNodeShape(IRenderContext* ctx, const NodeDiagramNode& node) {
    Color fillColor = node.fillColor;
    Color borderColor = node.borderColor;
    double borderWidth = node.borderWidth;
    
    // Hover: lighten fill
    if (!hoveredNodeId.empty() && hoveredNodeId == node.id && !node.isSelected) {
        fillColor = Color(
            std::min(255, fillColor.r + 20),
            std::min(255, fillColor.g + 20),
            std::min(255, fillColor.b + 20),
            fillColor.a
        );
        borderWidth = node.borderWidth + 1.0;
    }
    
    if (node.isSelected) {
        borderColor = style.selectionColor;
        borderWidth = style.selectionWidth;
    }
    
    double centerX = node.x + node.width / 2.0;
    double centerY = node.y + node.height / 2.0;
    double radius = std::min(node.width, node.height) / 2.0;
    // 2.3.0: corners for Rectangle / RoundedSquare; < 0 keeps the old 15%.
    const double corner = node.cornerRadius >= 0.0 ? node.cornerRadius
                                                   : std::min(node.width, node.height) * 0.15;
    const bool rounded = node.shape == NodeShape::RoundedSquare ||
                         (node.shape == NodeShape::Rectangle && node.cornerRadius > 0.0);

    // 2.3.0: a soft shadow, two offset layers under the shape.
    if (node.shadow) {
        for (int layer = 0; layer < 2; ++layer) {
            const double grow = 1.0 + layer;
            ctx->SetFillPaint(Color(0, 0, 0, layer == 0 ? 28 : 14));
            const Rect2Dd r(node.x - grow + 1.0, node.y - grow + 3.0, node.width + 2 * grow - 2.0,
                            node.height + 2 * grow - 2.0);
            if (node.shape == NodeShape::Circle) ctx->FillCircle({centerX, centerY + 2.0}, radius + grow - 1.0);
            else if (node.shape == NodeShape::Ellipse) ctx->FillEllipse(r);
            else if (node.shape == NodeShape::Cloud) {
                for (const Rect2Dd& lobe : CloudLobes(r)) ctx->FillEllipse(lobe);
            }
            else if (rounded) ctx->FillRoundedRectangle(r, corner + grow);
            else ctx->FillRectangle(r);
        }
    }

    ctx->SetFillPaint(fillColor);
    ctx->SetStrokePaint(borderColor);
    ctx->SetStrokeWidth(borderWidth);

    switch (node.shape) {
        case NodeShape::Circle:
            ctx->FillCircle({centerX, centerY}, radius);
            ctx->DrawCircle({centerX, centerY}, radius);
            break;
        case NodeShape::Ellipse:   // 2.5.0
            ctx->FillEllipse(Rect2Dd(node.x, node.y, node.width, node.height));
            ctx->DrawEllipse(Rect2Dd(node.x, node.y, node.width, node.height));
            break;
        case NodeShape::RoundedSquare: {
            ctx->FillRoundedRectangle(Rect2Dd(node.x, node.y, node.width, node.height), corner);
            ctx->DrawRoundedRectangle(Rect2Dd(node.x, node.y, node.width, node.height), corner);
            break;
        }
        case NodeShape::Square:
        case NodeShape::Rectangle:
            if (rounded) {
                ctx->FillRoundedRectangle(Rect2Dd(node.x, node.y, node.width, node.height), corner);
                ctx->DrawRoundedRectangle(Rect2Dd(node.x, node.y, node.width, node.height), corner);
                break;
            }
            ctx->FillRectangle(Rect2Dd(node.x, node.y, node.width, node.height));
            ctx->DrawRectangle(Rect2Dd(node.x, node.y, node.width, node.height));
            break;
        case NodeShape::Diamond: {
            std::vector<Point2Dd> pts = {
                { centerX, node.y },
                { node.x + node.width, centerY },
                { centerX, node.y + node.height },
                { node.x, centerY }
            };
            ctx->FillLinePath(pts);
            ctx->DrawLinePath(pts, true);
            break;
        }
        case NodeShape::Hexagon: {
            const std::vector<Point2Dd> pts = HexagonPoints(node);
            ctx->FillLinePath(pts);
            ctx->DrawLinePath(pts, true);
            break;
        }
        case NodeShape::Triangle: {
            std::vector<Point2Dd> pts = {
                { centerX, node.y },
                { node.x + node.width, node.y + node.height },
                { node.x, node.y + node.height }
            };
            ctx->FillLinePath(pts);
            ctx->DrawLinePath(pts, true);
            break;
        }
        case NodeShape::Star: {
            const std::vector<Point2Dd> pts = StarPoints(node);
            ctx->FillLinePath(pts);
            ctx->DrawLinePath(pts, true);
            break;
        }
        case NodeShape::Cloud: {
            // 2.5.0: one cloud. Each lobe is outlined at twice the border
            // width, then all are filled: the fills cover every stroke that
            // falls inside the cloud and half the width of those on its
            // edge, which leaves one outline of the border's width. (A fill
            // that is not opaque lets the inner strokes show through.)
            const std::vector<Rect2Dd> lobes = CloudLobes(Rect2Dd(node.x, node.y, node.width, node.height));
            if (borderWidth > 0.0 && borderColor.a > 0) {
                ctx->SetStrokeWidth(borderWidth * 2.0);
                for (const Rect2Dd& lobe : lobes) ctx->DrawEllipse(lobe);
                ctx->SetStrokeWidth(borderWidth);
            }
            for (const Rect2Dd& lobe : lobes) ctx->FillEllipse(lobe);
            break;
        }
        default:
            ctx->FillCircle({centerX, centerY}, radius);
            ctx->DrawCircle({centerX, centerY}, radius);
            break;
    }
}

namespace {

// `text` cut at a character boundary and ended with an ellipsis so it fits
// `maxWidth` in the context's current font; unchanged when it fits.
std::string FitTextToWidth(IRenderContext* ctx, const std::string& text, double maxWidth) {
    if (maxWidth <= 0.0) return {};
    if (ctx->GetTextLineDimensions(text).width <= maxWidth) return text;
    static const std::string kEllipsis = "\xE2\x80\xA6";   // U+2026
    std::string cut = text;
    while (!cut.empty()) {
        // Drop one UTF-8 character: its continuation bytes, then its lead.
        size_t n = cut.size() - 1;
        while (n > 0 && (static_cast<unsigned char>(cut[n]) & 0xC0) == 0x80) --n;
        cut.erase(n);
        while (!cut.empty() && cut.back() == ' ') cut.pop_back();
        if (ctx->GetTextLineDimensions(cut + kEllipsis).width <= maxWidth) return cut + kEllipsis;
    }
    return kEllipsis;
}

} // namespace

void UltraCanvasNodeDiagram::RenderNodeLabel(IRenderContext* ctx, const NodeDiagramNode& node) {
    // 2.3.0: the card layout - an icon in a disc at the leading edge, the
    // label (and the sublabel under it) left-aligned beside it, shortened
    // with an ellipsis when they do not fit.
    if (!node.iconPath.empty() || !node.sublabel.empty()) {
        const double pad = std::max(4.0, node.height * 0.14);
        double textLeft = node.x + pad + 2.0;
        if (!node.iconPath.empty()) {
            const double d = std::max(8.0, node.height - 2.0 * pad);
            const Rect2Dd disc(node.x + pad, node.y + (node.height - d) / 2.0, d, d);
            if (node.iconBackground.a > 0) {
                ctx->SetFillPaint(node.iconBackground);
                ctx->FillCircle({disc.x + d / 2.0, disc.y + d / 2.0}, d / 2.0);
            }
            const double inset = node.iconBackground.a > 0 ? d * 0.2 : 0.0;
            if (auto img = UCImage::Get(node.iconPath); img && img->IsValid()) {
                ctx->DrawImage(*img, Rect2Dd(disc.x + inset, disc.y + inset, d - 2 * inset, d - 2 * inset),
                               ImageFitMode::Contain);
            }
            textLeft = disc.x + d + pad * 0.9;
        }
        const double maxWidth = node.x + node.width - pad - textLeft;

        // 2.4.0: the font the fit allows (ShrinkFont / ShrinkThenGrow reduce
        // it for the text area); what still does not fit is shortened.
        Size2Di labelDim, subDim;
        const double cardFont = FitCardFontWith(node, [ctx, this](const std::string& text, double size, FontWeight weight) {
            ctx->SetFontFace(style.fontFamily, weight, FontSlant::Normal);
            ctx->SetFontSize(size);
            return ctx->GetTextLineDimensions(text);
        }, labelDim, subDim);

        const double fitWidth = maxWidth + kTextSlack;
        ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
        ctx->SetFontSize(cardFont);
        const std::string label = FitTextToWidth(ctx, node.label, fitWidth);
        const double labelHeight = ctx->GetTextLineDimensions(label.empty() ? std::string("M") : label).height;

        std::string sub;
        double subHeight = 0.0;
        if (!node.sublabel.empty()) {
            ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
            ctx->SetFontSize(cardFont * 0.85);
            sub = FitTextToWidth(ctx, node.sublabel, fitWidth);
            subHeight = ctx->GetTextLineDimensions(sub).height;
        }
        double y = node.y + (node.height - labelHeight - subHeight) / 2.0;
        if (!label.empty()) {
            ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
            ctx->SetFontSize(cardFont);
            ctx->SetTextPaint(node.textColor);
            ctx->DrawText(label, {textLeft, y});
        }
        if (!sub.empty()) {
            ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
            ctx->SetFontSize(cardFont * 0.85);
            ctx->SetTextPaint(node.sublabelColor);
            ctx->DrawText(sub, {textLeft, y + labelHeight});
        }
        return;
    }

    if (node.label.empty()) return;

    // 2.4.0: the font the fit allows (the node's own unless it had to
    // shrink), and the text shortened when even that does not fit.
    std::string text;
    Size2Di nodeTextDim;
    const double drawnFontSize = FitLabelFont(ctx, node, text, nodeTextDim);
    ctx->SetTextPaint(node.textColor);
    ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
    ctx->SetFontSize(drawnFontSize);
    int textWidth = nodeTextDim.width;
    int textHeight = nodeTextDim.height;
    
    // 2.0.6: Cairo+Pango DrawText (cairo_move_to + pango_cairo_show_layout)
    // treats Y as the TOP of the text bounding box, not the baseline. The old
    // formula (centerY + textHeight/3.0) assumed baseline anchoring and
    // pushed the label below center. Use the canonical framework pattern
    // (same as UltraCanvasButton, FlowChart): y = nodeY + (nodeH - textH)/2.
    double textX = node.x + (node.width  - static_cast<double>(textWidth))  / 2.0;
    double textY = node.y + (node.height - static_cast<double>(textHeight)) / 2.0;
    
    // 2.0.5: keep label inside node bounds when text is wider than the node.
    // Anchor the leading edge to a small inset; trailing edge may overflow if
    // the label is genuinely too long.
    const double kInset = 4.0;
    if (textX < node.x + kInset) {
        textX = node.x + kInset;
    }
    if (textY < node.y + kInset) {
        textY = node.y + kInset;
    }
    
    ctx->DrawText(text, {textX, textY});
}

double UltraCanvasNodeDiagram::FitLabelFont(IRenderContext* ctx, const NodeDiagramNode& node,
                                            std::string& outText, Size2Di& outDim) const {
    const double own = node.fontSize > 0 ? node.fontSize : style.baseFontSize;
    ctx->SetFontFace(style.fontFamily, FontWeight::Bold, FontSlant::Normal);
    ctx->SetFontSize(own);
    outDim = ctx->GetTextLineDimensions(node.label);
    outText = node.label;
    if (labelFit.mode == NodeLabelFit::Overflow) return own;

    const double fontSize = FitLabelFontWith(node, [ctx, &node](double size) {
        ctx->SetFontSize(size);
        return ctx->GetTextLineDimensions(node.label);
    }, outDim);
    ctx->SetFontSize(fontSize);

    // What the band still cannot hold is shortened - in ShrinkFont that is
    // the rule, in the growing modes a frame at most, until the node grows.
    double bandW = 0.0, bandH = 0.0;
    LabelBandForShape(node.shape, node.width, node.height, outDim.height, bandW, bandH);
    if (outDim.width > bandW + kTextSlack) {
        outText = FitTextToWidth(ctx, node.label, bandW + kTextSlack);
        outDim = ctx->GetTextLineDimensions(outText);
    }
    return fontSize;
}

// 2.5.0: the paragraph beside the node, wrapped in its box. The lines run
// towards the node: ranged left on its right, ranged right on its left,
// centred above and below.
void UltraCanvasNodeDiagram::RenderNodeAnnotation(IRenderContext* ctx, const NodeDiagramNode& node) {
    const Rect2Dd box = ComputeAnnotationBounds(node, ctx);
    if (box.width <= 0.0 || box.height <= 0.0) return;

    TextAlignment align = TextAlignment::Left;
    if (node.annotationPosition == NodeAnnotationPosition::Left) align = TextAlignment::Right;
    else if (node.annotationPosition != NodeAnnotationPosition::Right) align = TextAlignment::Center;

    ctx->PushState();
    ctx->SetFontFace(style.fontFamily, FontWeight::Normal, FontSlant::Normal);
    ctx->SetFontSize(AnnotationFontSize(node));
    ctx->SetTextPaint(node.annotationColor);
    ctx->SetTextWrap(TextWrap::WrapWord);
    ctx->SetTextAlignment(align);
    ctx->SetTextVerticalAlignment(VerticalAlignment::Top);
    // A pixel of slack, as for the labels: the box is the measured text.
    ctx->DrawTextInRect(node.annotation, Rect2Dd(box.x, box.y, box.width + kTextSlack, box.height + kTextSlack));
    ctx->PopState();
}

void UltraCanvasNodeDiagram::RenderNodeHandles(IRenderContext* ctx, const NodeDiagramNode& node) {
    for (const auto& handle : node.handles) {
        Point2Dd hp = GetHandleWorldPosition(node, handle);
        
        // Determine color
        Color hcolor = handle.color;
        bool isHovered = (hoveredHandleNodeId == node.id && hoveredHandleId == handle.id);
        if (isHovered) {
            hcolor = UltraCanvasTheme::Accented(handle.hoverColor);
        } else if (handle.currentConnections > 0) {
            hcolor = handle.connectedColor;
        }
        
        // Outer ring (white outline for visibility)
        ctx->SetFillPaint(Color(255, 255, 255, 255));
        ctx->FillCircle({hp.x, hp.y}, handle.radius + 1.0);

        // Inner colored disk
        ctx->SetFillPaint(hcolor);
        ctx->FillCircle({hp.x, hp.y}, handle.radius);

        // Border
        ctx->SetStrokePaint(Color(60, 60, 60, 255));
        ctx->SetStrokeWidth(1.0);
        ctx->DrawCircle({hp.x, hp.y}, handle.radius);
    }
}

// =============================================================================
// OVERLAYS
// =============================================================================

void UltraCanvasNodeDiagram::RenderConnectionLine(IRenderContext* ctx) {
    auto* node = GetNode(connectionSourceNode);
    if (!node) return;
    
    Point2Dd from;
    HandlePosition fromSide = HandlePosition::Right;
    bool found = false;
    for (const auto& h : node->handles) {
        if (h.id == connectionSourceHandle) {
            from = GetHandleWorldPosition(*node, h);
            fromSide = h.position;
            found = true;
            break;
        }
    }
    if (!found) {
        from.x = node->x + node->width  / 2.0;
        from.y = node->y + node->height / 2.0;
    }
    
    // Build a bezier preview
    std::vector<Point2Dd> path;
    HandlePosition guessTo;
    switch (fromSide) {
        case HandlePosition::Right:  guessTo = HandlePosition::Left;   break;
        case HandlePosition::Left:   guessTo = HandlePosition::Right;  break;
        case HandlePosition::Top:    guessTo = HandlePosition::Bottom; break;
        case HandlePosition::Bottom: guessTo = HandlePosition::Top;    break;
    }
    BuildLinkBezier(from, connectionEndPoint, fromSide, guessTo, path);
    
    ctx->SetStrokePaint(style.connectionLineColor);
    ctx->SetStrokeWidth(style.connectionLineWidth);
    for (size_t i = 1; i < path.size(); ++i) {
        ctx->DrawLine(path[i-1], path[i]);
    }
}

void UltraCanvasNodeDiagram::RenderSelectionBox(IRenderContext* ctx) {
    double x = std::min(selectionBoxStart.x, selectionBoxEnd.x);
    double y = std::min(selectionBoxStart.y, selectionBoxEnd.y);
    double w = std::abs(selectionBoxEnd.x - selectionBoxStart.x);
    double h = std::abs(selectionBoxEnd.y - selectionBoxStart.y);
    if (w < 1 || h < 1) return;
    
    ctx->SetFillPaint(UltraCanvasTheme::Accented(style.selectionBoxFill));
    ctx->FillRectangle(Rect2Dd(x, y, w, h));
    ctx->SetStrokePaint(UltraCanvasTheme::Accented(style.selectionBoxStroke));
    ctx->SetStrokeWidth(1.0 / viewport.GetZoomLevel());
    ctx->DrawRectangle(Rect2Dd(x, y, w, h));
}

void UltraCanvasNodeDiagram::RenderMinimap(IRenderContext* ctx) {
    viewport.RenderMinimap(ctx, ComputeContentBounds(),
        [&](const DiagramMinimapProjection& projection) {
            for (const auto& pair : nodes) {
                const auto& n = pair.second;
                Point2Dd topLeft = projection.WorldToMinimap(n.x, n.y);
                double w = std::max(1.0, n.width * projection.scale);
                double h = std::max(1.0, n.height * projection.scale);
                ctx->FillRectangle(Rect2Dd(topLeft.x, topLeft.y, w, h));
            }
        });
}

void UltraCanvasNodeDiagram::RenderControls(IRenderContext* ctx) {
    viewport.RenderControls(ctx, hoveredControlButton, !isInteractive);
}


// =============================================================================
// EVENT DISPATCH
// =============================================================================

bool UltraCanvasNodeDiagram::OnEvent(const UCEvent& event) {
    if (!IsVisible() || IsDisabled()) return false;
    
    // Track multi-select modifier (shift) at all times so click handlers know.
    isMultiSelectKeyHeld = event.shift;
    
    switch (event.type) {
        case UCEventType::MouseDown:        return HandleMouseDown(event);
        case UCEventType::MouseUp:          return HandleMouseUp(event);
        case UCEventType::MouseMove:        return HandleMouseMove(event);
        case UCEventType::MouseWheel:       return HandleMouseWheel(event);
        case UCEventType::MouseDoubleClick: {  // NEW in 2.0.3
            if (!Contains(Point2Di(event.pointer.x, event.pointer.y))) return false;
            std::string nid = FindNodeAt(Point2Di(event.pointer.x, event.pointer.y));
            if (!nid.empty() && onNodeDoubleClick) {
                onNodeDoubleClick(nid);
                return true;
            }
            return false;
        }
        case UCEventType::KeyDown:          return HandleKeyDown(event);
        default:                             break;
    }
    return UltraCanvasUIElement::OnEvent(event);
}

// =============================================================================
// MOUSE DOWN
// =============================================================================

bool UltraCanvasNodeDiagram::HandleMouseDown(const UCEvent& event) {
    if (!Contains(Point2Di(event.pointer.x, event.pointer.y))) return false;
    if (!isInteractive && event.button != UCMouseButton::Middle) {
        // Locked: only allow panning via middle button
        return false;
    }
    
    Point2Di mousePos(event.pointer.x, event.pointer.y);
    lastMousePos = mousePos;
    dragStartPos = mousePos;
    
    // -------- 1. Controls overlay buttons --------
    int controlIdx = FindControlButtonAt(mousePos);
    if (controlIdx >= 0) {
        // Button roles come from the shared viewport, so the index->action
        // mapping stays correct whichever button groups are enabled.
        SyncViewportSize();
        DiagramControlButton role =
            viewport.ApplyControlButton(controlIdx, ComputeContentBounds());
        if (role == DiagramControlButton::ToggleLock) {
            isInteractive = !isInteractive;   // Lock state is the element's, not the viewport's
        } else if (role != DiagramControlButton::NoAction) {
            NotifyViewportChange();
        }
        RequestRedraw();
        return true;
    }
    
    // -------- 1b. (NEW in 2.0.3) Right-click on canvas: dispatch callback --------
    // Right-click is only meaningful on empty canvas (no node, no link, no
    // handle, no overlay). If a handler is hooked up, dispatch the world
    // coordinates so the app can show a context menu / create a node / etc.
    if (event.button == UCMouseButton::Right) {
        // Skip if click landed on a node, link, handle, or minimap - those are
        // not "canvas" empty space. Hit-test in priority order.
        if (PointInMinimap(mousePos)) return true;  // Reserved for future minimap context menu
        auto [hNode, hHandle] = FindHandleAt(mousePos);
        if (!hNode.empty()) return true;            // Right-click on handle: ignored for now
        if (!FindNodeAt(mousePos).empty()) return true;
        if (!FindLinkAt(mousePos).empty()) return true;
        // Empty canvas: dispatch
        if (onCanvasRightClick) {
            Point2Dd world = ScreenToWorld(mousePos);
            onCanvasRightClick(world.x, world.y);
        }
        return true;
    }
    
    // -------- 2. Minimap --------
    if (PointInMinimap(mousePos) && viewport.MinimapConfig().pannable) {
        // Centre on the clicked world coordinate straight away, then keep
        // following the pointer for the rest of the drag.
        isDraggingMinimap = true;
        viewport.HandleMinimapDrag(mousePos, ComputeContentBounds());
        NotifyViewportChange();
        RequestRedraw();
        return true;
    }
    
    // -------- 3. Connection handles (start drag-to-connect) --------
    if (nodesConnectable && event.button == UCMouseButton::Left) {
        auto [hNodeId, hHandleId] = FindHandleAt(mousePos);
        if (!hNodeId.empty()) {
            auto* node = GetNode(hNodeId);
            if (node) {
                for (const auto& h : node->handles) {
                    if (h.id == hHandleId && h.connectable) {
                        isConnecting = true;
                        connectionSourceNode = hNodeId;
                        connectionSourceHandle = hHandleId;
                        connectionSourceType = h.type;
                        connectionEndPoint = ScreenToWorld(mousePos);
                        RequestRedraw();
                        return true;
                    }
                }
            }
        }
    }
    
    // -------- 4. Middle-click pan (always works when interactive) --------
    if (event.button == UCMouseButton::Middle) {
        isDraggingViewport = true;
        SetMouseCursor(UCMouseCursor::SizeAll);
        return true;
    }
    
    // -------- 5. Left-click on node --------
    if (event.button == UCMouseButton::Left) {
        std::string clickedNodeId = FindNodeAt(mousePos);
        if (!clickedNodeId.empty()) {
            auto* node = GetNode(clickedNodeId);
            if (!node) return false;
            
            if (node->selectable) {
                if (isMultiSelectKeyHeld) {
                    // Toggle individual selection
                    if (IsNodeSelected(clickedNodeId)) {
                        selectedNodes.erase(clickedNodeId);
                        node->isSelected = false;
                        if (selectedNodeId == clickedNodeId) selectedNodeId.clear();
                        NotifySelectionChange();
                        RequestRedraw();
                    } else {
                        SelectNode(clickedNodeId, true);
                    }
                } else {
                    if (!IsNodeSelected(clickedNodeId)) {
                        SelectNode(clickedNodeId, false);
                    }
                }
            }
            
            // Begin drag (single or multi)
            if (node->draggable) {
                isDraggingNode = true;
                dragStartPositions.clear();
                for (const auto& sid : selectedNodes) {
                    if (auto* sn = GetNode(sid)) {
                        dragStartPositions[sid] = Point2Dd(sn->x, sn->y);
                        sn->isDragging = true;
                    }
                }
                // Always include the clicked node even if selection logic skipped it
                if (dragStartPositions.find(clickedNodeId) == dragStartPositions.end()) {
                    dragStartPositions[clickedNodeId] = Point2Dd(node->x, node->y);
                    node->isDragging = true;
                }
                SetMouseCursor(UCMouseCursor::SizeAll);
            }
            return true;
        }
        
        // -------- 6. Left-click on link --------
        std::string clickedLinkId = FindLinkAt(mousePos);
        if (!clickedLinkId.empty()) {
            SelectLink(clickedLinkId, isMultiSelectKeyHeld);
            return true;
        }
        
        // -------- 7. Empty-area click --------
        if (!isMultiSelectKeyHeld) {
            DeselectAll();
        }
        
        // Shift+drag in empty area = selection box
        // Plain drag in empty area = pan (if panOnDrag enabled)
        if (isMultiSelectKeyHeld) {
            isSelectingBox = true;
            Point2Dd worldPos = ScreenToWorld(mousePos);
            selectionBoxStart = worldPos;
            selectionBoxEnd = worldPos;
        } else if (panOnDrag) {
            isDraggingViewport = true;
            SetMouseCursor(UCMouseCursor::SizeAll);
        }
        return true;
    }
    
    return false;
}

// =============================================================================
// MOUSE UP
// =============================================================================

bool UltraCanvasNodeDiagram::HandleMouseUp(const UCEvent& event) {
    Point2Di mousePos(event.pointer.x, event.pointer.y);
    
    // Drag-to-connect completion
    if (isConnecting) {
        bool linkCreated = false;
        auto [tgtNodeId, tgtHandleId] = FindHandleAt(mousePos);
        if (!tgtNodeId.empty() && tgtNodeId != connectionSourceNode) {
            auto* tgtNode = GetNode(tgtNodeId);
            if (tgtNode) {
                for (const auto& h : tgtNode->handles) {
                    if (h.id == tgtHandleId && h.connectable) {
                        // Compose the link. If we started from a Target handle,
                        // swap so the link points the natural direction.
                        NodeDiagramLink newLink;
                        if (connectionSourceType == HandleType::Source) {
                            newLink.sourceNodeId = connectionSourceNode;
                            newLink.sourceHandleId = connectionSourceHandle;
                            newLink.targetNodeId = tgtNodeId;
                            newLink.targetHandleId = tgtHandleId;
                        } else {
                            newLink.sourceNodeId = tgtNodeId;
                            newLink.sourceHandleId = tgtHandleId;
                            newLink.targetNodeId = connectionSourceNode;
                            newLink.targetHandleId = connectionSourceHandle;
                        }
                        // Auto-generate id
                        std::ostringstream idStream;
                        idStream << "link_" << newLink.sourceNodeId << "_"
                                 << newLink.targetNodeId << "_" << links.size();
                        newLink.id = idStream.str();
                        newLink.style = defaultLinkStyle;
                        
                        // Avoid exact duplicate (same src+tgt)
                        bool dup = false;
                        for (const auto& l : links) {
                            if (l.sourceNodeId == newLink.sourceNodeId &&
                                l.targetNodeId == newLink.targetNodeId &&
                                l.sourceHandleId == newLink.sourceHandleId &&
                                l.targetHandleId == newLink.targetHandleId) {
                                dup = true; break;
                            }
                        }
                        if (!dup) {
                            AddLink(newLink);
                            linkCreated = true;
                            if (onLinkCreated) onLinkCreated(newLink);
                        }
                        break;
                    }
                }
            }
        }
        isConnecting = false;
        connectionSourceNode.clear();
        connectionSourceHandle.clear();
        SetMouseCursor(UCMouseCursor::Default);
        RequestRedraw();
        return true;
    }
    
    // Selection box completion
    if (isSelectingBox) {
        double minX = std::min(selectionBoxStart.x, selectionBoxEnd.x);
        double maxX = std::max(selectionBoxStart.x, selectionBoxEnd.x);
        double minY = std::min(selectionBoxStart.y, selectionBoxEnd.y);
        double maxY = std::max(selectionBoxStart.y, selectionBoxEnd.y);
        
        // Select nodes whose center falls inside the box
        for (auto& pair : nodes) {
            auto& n = pair.second;
            if (!n.selectable) continue;
            double ncx = n.x + n.width  * 0.5f;
            double ncy = n.y + n.height * 0.5f;
            if (ncx >= minX && ncx <= maxX && ncy >= minY && ncy <= maxY) {
                if (selectedNodes.find(pair.first) == selectedNodes.end()) {
                    selectedNodes.insert(pair.first);
                    n.isSelected = true;
                }
            }
        }
        isSelectingBox = false;
        NotifySelectionChange();
        RequestRedraw();
        return true;
    }
    
    // Node drag end
    if (isDraggingNode) {
        for (auto& sid : selectedNodes) {
            if (auto* sn = GetNode(sid)) sn->isDragging = false;
        }
        for (const auto& kv : dragStartPositions) {
            if (auto* sn = GetNode(kv.first)) sn->isDragging = false;
        }
        isDraggingNode = false;
        dragStartPositions.clear();
        SetMouseCursor(UCMouseCursor::Default);
        return true;
    }
    
    // Viewport drag end
    if (isDraggingViewport) {
        isDraggingViewport = false;
        SetMouseCursor(UCMouseCursor::Default);
        return true;
    }
    
    // Minimap drag end
    if (isDraggingMinimap) {
        isDraggingMinimap = false;
        return true;
    }
    
    return false;
}

// =============================================================================
// MOUSE MOVE
// =============================================================================

bool UltraCanvasNodeDiagram::HandleMouseMove(const UCEvent& event) {
    Point2Di mousePos(event.pointer.x, event.pointer.y);
    Point2Di delta(mousePos.x - lastMousePos.x, mousePos.y - lastMousePos.y);
    
    // ----- Active drag operations -----
    if (isConnecting) {
        connectionEndPoint = ScreenToWorld(mousePos);
        RequestRedraw();
        lastMousePos = mousePos;
        return true;
    }
    
    if (isDraggingNode) {
        // Compute total cursor delta in world space relative to drag start
        Point2Dd startWorld = ScreenToWorld(dragStartPos);
        Point2Dd currentWorld = ScreenToWorld(mousePos);
        double worldDx = currentWorld.x - startWorld.x;
        double worldDy = currentWorld.y - startWorld.y;
        
        // Apply movement to every dragged node from its captured start position
        for (const auto& kv : dragStartPositions) {
            auto* n = GetNode(kv.first);
            if (!n || !n->draggable) continue;
            Point2Dd newPos(kv.second.x + worldDx, kv.second.y + worldDy);
            newPos = SnapPoint(newPos);
            n->x = newPos.x;
            n->y = newPos.y;
            if (onNodeDrag) onNodeDrag(n->id, n->x, n->y);
        }
        RequestRedraw();
        lastMousePos = mousePos;
        return true;
    }
    
    if (isDraggingViewport) {
        viewport.PanBy(delta.x, delta.y);
        NotifyViewportChange();
        RequestRedraw();
        lastMousePos = mousePos;
        return true;
    }
    
    if (isSelectingBox) {
        selectionBoxEnd = ScreenToWorld(mousePos);
        RequestRedraw();
        lastMousePos = mousePos;
        return true;
    }
    
    if (isDraggingMinimap) {
        // Delegate to the shared viewport, which inverts the same projection
        // RenderMinimap uses, so click position and pan stay consistent.
        viewport.HandleMinimapDrag(mousePos, ComputeContentBounds());
        NotifyViewportChange();
        RequestRedraw();
        lastMousePos = mousePos;
        return true;
    }
    
    // ----- Hover detection -----
    std::string prevHoveredNode = hoveredNodeId;
    std::string prevHoveredLink = hoveredLinkId;
    std::string prevHoveredHandleNode = hoveredHandleNodeId;
    std::string prevHoveredHandle = hoveredHandleId;
    int prevHoveredCtrl = hoveredControlButton;
    
    hoveredControlButton = FindControlButtonAt(mousePos);
    
    auto [hNodeId, hHandleId] = FindHandleAt(mousePos);
    hoveredHandleNodeId = hNodeId;
    hoveredHandleId = hHandleId;
    
    if (hNodeId.empty()) {
        hoveredNodeId = FindNodeAt(mousePos);
    } else {
        hoveredNodeId.clear();
    }
    
    if (hoveredNodeId.empty() && hNodeId.empty()) {
        hoveredLinkId = FindLinkAt(mousePos);
    } else {
        hoveredLinkId.clear();
    }
    
    // Hover callback
    if (prevHoveredNode != hoveredNodeId && !hoveredNodeId.empty() && onNodeHover) {
        onNodeHover(hoveredNodeId);
    }
    
    // Cursor feedback
    if (hoveredControlButton >= 0) {
        SetMouseCursor(UCMouseCursor::Hand);
    } else if (!hoveredHandleId.empty()) {
        SetMouseCursor(UCMouseCursor::Cross);
    } else if (!hoveredNodeId.empty()) {
        auto* node = GetNode(hoveredNodeId);
        if (node && node->draggable && isInteractive) {
            SetMouseCursor(UCMouseCursor::SizeAll);
        } else {
            SetMouseCursor(UCMouseCursor::Default);
        }
    } else {
        SetMouseCursor(UCMouseCursor::Default);
    }
    
    if (prevHoveredNode != hoveredNodeId ||
        prevHoveredLink != hoveredLinkId ||
        prevHoveredHandleNode != hoveredHandleNodeId ||
        prevHoveredHandle != hoveredHandleId ||
        prevHoveredCtrl != hoveredControlButton) {
        RequestRedraw();
    }
    
    lastMousePos = mousePos;
    return false;
}

// =============================================================================
// MOUSE WHEEL - zoom anchored at cursor (FIXED in 2.0.0)
// =============================================================================

bool UltraCanvasNodeDiagram::HandleMouseWheel(const UCEvent& event) {
    if (!Contains(Point2Di(event.pointer.x, event.pointer.y))) return false;
    if (!isInteractive || !zoomOnScroll) return false;
    
    double zoomFactor = (event.wheelDelta > 0) ? 1.1 : (1.0 / 1.1);
    SyncViewportSize();
    if (!viewport.ZoomAtPoint(Point2Di(event.pointer.x, event.pointer.y), zoomFactor)) {
        return true;  // Already at the zoom limit; event is still consumed
    }
    
    NotifyViewportChange();
    RequestRedraw();
    return true;
}

// =============================================================================
// KEYBOARD - Delete, Ctrl+A, Escape
// =============================================================================

bool UltraCanvasNodeDiagram::HandleKeyDown(const UCEvent& event) {
    if (!isInteractive) return false;
    
    if (event.virtualKey == UCKeys::Delete || event.virtualKey == UCKeys::Backspace) {
        if (!selectedNodes.empty() || !selectedLinks.empty()) {
            DeleteSelected();
            return true;
        }
    }
    
    // Ctrl+A: select all
    if ((event.ctrl || event.meta) && event.virtualKey == UCKeys::A) {
        SelectAll();
        return true;
    }
    
    if (event.virtualKey == UCKeys::Escape) {
        if (isConnecting) {
            isConnecting = false;
            connectionSourceNode.clear();
            connectionSourceHandle.clear();
            RequestRedraw();
            return true;
        }
        if (isSelectingBox) {
            isSelectingBox = false;
            RequestRedraw();
            return true;
        }
        if (!selectedNodes.empty() || !selectedLinks.empty()) {
            DeselectAll();
            return true;
        }
    }
    
    return false;
}

// =============================================================================
// JSON SERIALIZATION
// =============================================================================
//
// Compact, hand-rolled JSON. Self-contained, no external dependencies.
// Format mirrors a simplified ReactFlow document: nodes, links, viewport.
// =============================================================================

namespace {

std::string EscapeJsonString(const std::string& s) {
    std::ostringstream out;
    out << '"';
    for (char c : s) {
        switch (c) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b";  break;
            case '\f': out << "\\f";  break;
            case '\n': out << "\\n";  break;
            case '\r': out << "\\r";  break;
            case '\t': out << "\\t";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0')
                        << static_cast<int>(c) << std::dec;
                } else {
                    out << c;
                }
        }
    }
    out << '"';
    return out.str();
}

std::string ColorToJsonString(const Color& c) {
    std::ostringstream s;
    s << "[" << static_cast<int>(c.r) << "," << static_cast<int>(c.g)
      << "," << static_cast<int>(c.b) << "," << static_cast<int>(c.a) << "]";
    return s.str();
}

const char* ShapeToString(NodeShape s) {
    switch (s) {
        case NodeShape::Circle: return "circle";
        case NodeShape::Square: return "square";
        case NodeShape::Rectangle: return "rectangle";
        case NodeShape::RoundedSquare: return "roundedSquare";
        case NodeShape::Diamond: return "diamond";
        case NodeShape::Hexagon: return "hexagon";
        case NodeShape::Triangle: return "triangle";
        case NodeShape::Star: return "star";
        case NodeShape::Cloud: return "cloud";
        case NodeShape::Ellipse: return "ellipse";
    }
    return "circle";
}

NodeShape ShapeFromString(const std::string& s) {
    if (s == "square") return NodeShape::Square;
    if (s == "rectangle") return NodeShape::Rectangle;
    if (s == "roundedSquare") return NodeShape::RoundedSquare;
    if (s == "diamond") return NodeShape::Diamond;
    if (s == "hexagon") return NodeShape::Hexagon;
    if (s == "triangle") return NodeShape::Triangle;
    if (s == "star") return NodeShape::Star;
    if (s == "cloud") return NodeShape::Cloud;
    if (s == "ellipse") return NodeShape::Ellipse;
    return NodeShape::Circle;
}

// ---- 2.5.0 ----

const char* AnnotationPositionToString(NodeAnnotationPosition p) {
    switch (p) {
        case NodeAnnotationPosition::Bottom: return "bottom";
        case NodeAnnotationPosition::Left:   return "left";
        case NodeAnnotationPosition::Top:    return "top";
        case NodeAnnotationPosition::Right:  return "right";
    }
    return "right";
}

NodeAnnotationPosition AnnotationPositionFromString(const std::string& s) {
    if (s == "bottom") return NodeAnnotationPosition::Bottom;
    if (s == "left")   return NodeAnnotationPosition::Left;
    if (s == "top")    return NodeAnnotationPosition::Top;
    return NodeAnnotationPosition::Right;
}

// The text of a JSON string from between its quotes: the escapes
// EscapeJsonString() writes, and \uXXXX for the Basic Multilingual Plane.
std::string UnescapeJsonString(const std::string& raw) {
    if (raw.find('\\') == std::string::npos) return raw;
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        if (raw[i] != '\\' || i + 1 >= raw.size()) { out += raw[i]; continue; }
        const char e = raw[++i];
        switch (e) {
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'u': {
                unsigned code = 0;
                bool ok = i + 4 < raw.size();
                for (size_t k = 1; ok && k <= 4; ++k) {
                    const char h = raw[i + k];
                    code <<= 4;
                    if (h >= '0' && h <= '9') code |= static_cast<unsigned>(h - '0');
                    else if (h >= 'a' && h <= 'f') code |= static_cast<unsigned>(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') code |= static_cast<unsigned>(h - 'A' + 10);
                    else ok = false;
                }
                if (!ok) { out += "\\u"; break; }
                i += 4;
                if (code < 0x80) out += static_cast<char>(code);
                else if (code < 0x800) {
                    out += static_cast<char>(0xC0 | (code >> 6));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                } else {
                    out += static_cast<char>(0xE0 | (code >> 12));
                    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                }
                break;
            }
            default: out += e; break;   // \" \\ \/
        }
    }
    return out;
}

const char* LinkStyleToString(LinkStyle s) {
    switch (s) {
        case LinkStyle::Bezier:     return "bezier";
        case LinkStyle::SmoothStep: return "smoothStep";
        case LinkStyle::Step:       return "step";
        case LinkStyle::Straight:   return "straight";
    }
    return "straight";
}

LinkStyle LinkStyleFromString(const std::string& s) {
    if (s == "bezier") return LinkStyle::Bezier;
    if (s == "smoothStep") return LinkStyle::SmoothStep;
    if (s == "step") return LinkStyle::Step;
    return LinkStyle::Straight;
}

// ---- 2.2.0 enums ----

const char* NodeSizeModeToString(NodeSizeMode m) {
    switch (m) {
        case NodeSizeMode::ByDegree: return "byDegree";
        case NodeSizeMode::ByValue:  return "byValue";
        case NodeSizeMode::Fixed:    return "fixed";
    }
    return "fixed";
}

NodeSizeMode NodeSizeModeFromString(const std::string& s) {
    if (s == "byDegree") return NodeSizeMode::ByDegree;
    if (s == "byValue")  return NodeSizeMode::ByValue;
    return NodeSizeMode::Fixed;
}

const char* NodeDegreeModeToString(NodeDegreeMode m) {
    switch (m) {
        case NodeDegreeMode::Incoming: return "incoming";
        case NodeDegreeMode::Outgoing: return "outgoing";
        case NodeDegreeMode::Total:    return "total";
    }
    return "total";
}

NodeDegreeMode NodeDegreeModeFromString(const std::string& s) {
    if (s == "incoming") return NodeDegreeMode::Incoming;
    if (s == "outgoing") return NodeDegreeMode::Outgoing;
    return NodeDegreeMode::Total;
}

// ---- 2.4.0 ----

const char* NodeLabelFitToString(NodeLabelFit f) {
    switch (f) {
        case NodeLabelFit::Overflow:       return "overflow";
        case NodeLabelFit::ShrinkFont:     return "shrinkFont";
        case NodeLabelFit::GrowNode:       return "growNode";
        case NodeLabelFit::ShrinkThenGrow: return "shrinkThenGrow";
    }
    return "shrinkThenGrow";
}

NodeLabelFit NodeLabelFitFromString(const std::string& s) {
    if (s == "overflow")   return NodeLabelFit::Overflow;
    if (s == "shrinkFont") return NodeLabelFit::ShrinkFont;
    if (s == "growNode")   return NodeLabelFit::GrowNode;
    return NodeLabelFit::ShrinkThenGrow;
}

const char* GroupLabelPositionToString(GroupLabelPosition p) {
    switch (p) {
        case GroupLabelPosition::TopCenter:    return "topCenter";
        case GroupLabelPosition::TopRight:     return "topRight";
        case GroupLabelPosition::BottomLeft:   return "bottomLeft";
        case GroupLabelPosition::BottomCenter: return "bottomCenter";
        case GroupLabelPosition::NoLabel:      return "none";
        case GroupLabelPosition::TopLeft:      return "topLeft";
        case GroupLabelPosition::BottomRight:         return "bottomRight";           // 2.5.0
        case GroupLabelPosition::OutsideTopLeft:      return "outsideTopLeft";
        case GroupLabelPosition::OutsideTopCenter:    return "outsideTopCenter";
        case GroupLabelPosition::OutsideTopRight:     return "outsideTopRight";
        case GroupLabelPosition::OutsideBottomLeft:   return "outsideBottomLeft";
        case GroupLabelPosition::OutsideBottomCenter: return "outsideBottomCenter";
        case GroupLabelPosition::OutsideBottomRight:  return "outsideBottomRight";
        case GroupLabelPosition::OutsideLeftTop:      return "outsideLeftTop";
        case GroupLabelPosition::OutsideLeftBottom:   return "outsideLeftBottom";
        case GroupLabelPosition::OutsideRightTop:     return "outsideRightTop";
        case GroupLabelPosition::OutsideRightBottom:  return "outsideRightBottom";
    }
    return "topLeft";
}

GroupLabelPosition GroupLabelPositionFromString(const std::string& s) {
    if (s == "topCenter")    return GroupLabelPosition::TopCenter;
    if (s == "topRight")     return GroupLabelPosition::TopRight;
    if (s == "bottomLeft")   return GroupLabelPosition::BottomLeft;
    if (s == "bottomCenter") return GroupLabelPosition::BottomCenter;
    if (s == "none")         return GroupLabelPosition::NoLabel;
    if (s == "bottomRight")         return GroupLabelPosition::BottomRight;           // 2.5.0
    if (s == "outsideTopLeft")      return GroupLabelPosition::OutsideTopLeft;
    if (s == "outsideTopCenter")    return GroupLabelPosition::OutsideTopCenter;
    if (s == "outsideTopRight")     return GroupLabelPosition::OutsideTopRight;
    if (s == "outsideBottomLeft")   return GroupLabelPosition::OutsideBottomLeft;
    if (s == "outsideBottomCenter") return GroupLabelPosition::OutsideBottomCenter;
    if (s == "outsideBottomRight")  return GroupLabelPosition::OutsideBottomRight;
    if (s == "outsideLeftTop")      return GroupLabelPosition::OutsideLeftTop;
    if (s == "outsideLeftBottom")   return GroupLabelPosition::OutsideLeftBottom;
    if (s == "outsideRightTop")     return GroupLabelPosition::OutsideRightTop;
    if (s == "outsideRightBottom")  return GroupLabelPosition::OutsideRightBottom;
    return GroupLabelPosition::TopLeft;
}

// Tiny JSON helpers operating on std::string. Robust enough for the
// well-formed JSON produced by ToJson(); not a general-purpose parser.

std::string ExtractStringValue(const std::string& json, const std::string& key) {
    std::string searchKey = "\"" + key + "\"";
    size_t kp = json.find(searchKey);
    if (kp == std::string::npos) return "";
    size_t cp = json.find(':', kp);
    if (cp == std::string::npos) return "";
    size_t qs = json.find('"', cp + 1);
    if (qs == std::string::npos) return "";
    // Find the closing quote: an escape takes the character after it with
    // it, so the quote after an escaped backslash does close the string.
    size_t qe = qs + 1;
    while (qe < json.size() && json[qe] != '"') {
        qe += (json[qe] == '\\') ? 2 : 1;
    }
    if (qe >= json.size()) return "";
    return UnescapeJsonString(json.substr(qs + 1, qe - qs - 1));   // 2.5.0: unescaped
}

double ExtractNumberValue(const std::string& json, const std::string& key, double defaultVal = 0.0) {
    std::string searchKey = "\"" + key + "\"";
    size_t kp = json.find(searchKey);
    if (kp == std::string::npos) return defaultVal;
    size_t cp = json.find(':', kp);
    if (cp == std::string::npos) return defaultVal;
    size_t vs = cp + 1;
    while (vs < json.size() && (json[vs] == ' ' || json[vs] == '\t')) vs++;
    size_t ve = vs;
    while (ve < json.size() &&
           (std::isdigit(static_cast<unsigned char>(json[ve])) ||
            json[ve] == '.' || json[ve] == '-' || json[ve] == '+' ||
            json[ve] == 'e' || json[ve] == 'E')) {
        ve++;
    }
    if (ve == vs) return defaultVal;
    float value = defaultVal;
    TryParseFloat(json.substr(vs, ve - vs), value);   // JSON: dot-decimal
    return value;
}

bool ExtractBoolValue(const std::string& json, const std::string& key, bool defaultVal = false) {
    std::string searchKey = "\"" + key + "\"";
    size_t kp = json.find(searchKey);
    if (kp == std::string::npos) return defaultVal;
    size_t cp = json.find(':', kp);
    if (cp == std::string::npos) return defaultVal;
    size_t vs = cp + 1;
    while (vs < json.size() && (json[vs] == ' ' || json[vs] == '\t')) vs++;
    if (vs + 4 <= json.size() && json.substr(vs, 4) == "true") return true;
    if (vs + 5 <= json.size() && json.substr(vs, 5) == "false") return false;
    return defaultVal;
}

Color ExtractColorValue(const std::string& json, const std::string& key, const Color& fallback) {
    std::string searchKey = "\"" + key + "\"";
    size_t kp = json.find(searchKey);
    if (kp == std::string::npos) return fallback;
    size_t cp = json.find(':', kp);
    if (cp == std::string::npos) return fallback;
    size_t bs = json.find('[', cp);
    if (bs == std::string::npos) return fallback;
    size_t be = json.find(']', bs);
    if (be == std::string::npos) return fallback;
    
    std::string contents = json.substr(bs + 1, be - bs - 1);
    std::vector<int> nums;
    std::stringstream ss(contents);
    std::string token;
    while (std::getline(ss, token, ',')) {
        try { nums.push_back(std::stoi(token)); }
        catch (...) {}
    }
    if (nums.size() >= 4) return Color(nums[0], nums[1], nums[2], nums[3]);
    if (nums.size() == 3) return Color(nums[0], nums[1], nums[2], 255);
    return fallback;
}

// Extract array of objects (each being a balanced { ... })
std::vector<std::string> ExtractObjectArray(const std::string& json, const std::string& key) {
    std::vector<std::string> result;
    std::string searchKey = "\"" + key + "\"";
    size_t kp = json.find(searchKey);
    if (kp == std::string::npos) return result;
    size_t cp = json.find(':', kp);
    if (cp == std::string::npos) return result;
    size_t bs = json.find('[', cp);
    if (bs == std::string::npos) return result;
    
    int bracketDepth = 1;
    size_t pos = bs + 1;
    int braceDepth = 0;
    size_t objStart = std::string::npos;
    
    while (pos < json.size() && bracketDepth > 0) {
        char c = json[pos];
        if (c == '{') {
            if (braceDepth == 0) objStart = pos;
            braceDepth++;
        } else if (c == '}') {
            braceDepth--;
            if (braceDepth == 0 && objStart != std::string::npos) {
                result.push_back(json.substr(objStart, pos - objStart + 1));
                objStart = std::string::npos;
            }
        } else if (c == '[' && braceDepth == 0) {
            bracketDepth++;
        } else if (c == ']' && braceDepth == 0) {
            bracketDepth--;
        }
        pos++;
    }
    return result;
}

// 2.5.0: a flat array of numbers, e.g. "waypoints": [10, 20, 30.5, 40].
std::vector<double> ExtractNumberArray(const std::string& json, const std::string& key) {
    std::vector<double> result;
    std::string searchKey = "\"" + key + "\"";
    size_t kp = json.find(searchKey);
    if (kp == std::string::npos) return result;
    size_t cp = json.find(':', kp);
    if (cp == std::string::npos) return result;
    size_t bs = json.find('[', cp);
    if (bs == std::string::npos) return result;
    size_t be = json.find(']', bs);
    if (be == std::string::npos) return result;

    std::stringstream ss(json.substr(bs + 1, be - bs - 1));
    std::string token;
    while (std::getline(ss, token, ',')) {
        const size_t first = token.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) continue;
        const size_t last = token.find_last_not_of(" \t\r\n");
        float value = 0.0f;
        if (TryParseFloat(token.substr(first, last - first + 1), value)) result.push_back(value);   // dot-decimal
    }
    return result;
}

// 2.2.0: pull a flat array of strings, e.g. "nodeIds": ["a", "b", "c"].
std::vector<std::string> ExtractStringArray(const std::string& json, const std::string& key) {
    std::vector<std::string> result;
    std::string searchKey = "\"" + key + "\"";
    size_t kp = json.find(searchKey);
    if (kp == std::string::npos) return result;
    size_t cp = json.find(':', kp);
    if (cp == std::string::npos) return result;
    size_t bs = json.find('[', cp);
    if (bs == std::string::npos) return result;
    size_t be = json.find(']', bs);
    if (be == std::string::npos) return result;

    size_t pos = bs + 1;
    while (pos < be) {
        size_t qs = json.find('"', pos);
        if (qs == std::string::npos || qs > be) break;
        size_t qe = qs + 1;
        while (qe < be) {
            if (json[qe] == '"' && json[qe - 1] != '\\') break;
            qe++;
        }
        if (qe >= be) break;
        result.push_back(json.substr(qs + 1, qe - qs - 1));
        pos = qe + 1;
    }
    return result;
}

} // anonymous namespace

std::string UltraCanvasNodeDiagram::ToJson() const {
    std::ostringstream out;
    out.imbue(std::locale::classic());   // dot-decimal, whatever the host's C++ locale
    out << "{\n";
    
    // Viewport
    out << "  \"viewport\": {\n";
    out << "    \"zoom\": " << viewport.GetZoomLevel() << ",\n";
    out << "    \"panX\": " << viewport.GetPanOffset().x << ",\n";
    out << "    \"panY\": " << viewport.GetPanOffset().y << "\n";
    out << "  },\n";
    
    // Nodes
    out << "  \"nodes\": [\n";
    bool first = true;
    for (const auto& nid : nodeOrder) {
        auto it = nodes.find(nid);
        if (it == nodes.end()) continue;
        const auto& n = it->second;
        if (!first) out << ",\n";
        first = false;
        out << "    {\n";
        out << "      \"id\": " << EscapeJsonString(n.id) << ",\n";
        out << "      \"label\": " << EscapeJsonString(n.label) << ",\n";
        out << "      \"shape\": \"" << ShapeToString(n.shape) << "\",\n";
        out << "      \"x\": " << n.x << ",\n";
        out << "      \"y\": " << n.y << ",\n";
        out << "      \"width\": " << n.width << ",\n";
        out << "      \"height\": " << n.height << ",\n";
        out << "      \"fillColor\": " << ColorToJsonString(n.fillColor) << ",\n";
        out << "      \"borderColor\": " << ColorToJsonString(n.borderColor) << ",\n";
        out << "      \"textColor\": " << ColorToJsonString(n.textColor) << ",\n";
        out << "      \"borderWidth\": " << n.borderWidth << ",\n";
        out << "      \"fontSize\": " << n.fontSize << ",\n";
        out << "      \"value\": " << n.value << ",\n";
        out << "      \"isPinned\": " << (n.isPinned ? "true" : "false") << ",\n";
        out << "      \"draggable\": " << (n.draggable ? "true" : "false") << ",\n";
        out << "      \"selectable\": " << (n.selectable ? "true" : "false") << ",\n";
        out << "      \"deletable\": " << (n.deletable ? "true" : "false");
        // 2.3.0: the card look, written only when used.
        if (!n.iconPath.empty()) {
            out << ",\n      \"iconPath\": " << EscapeJsonString(n.iconPath);
            out << ",\n      \"iconBackground\": " << ColorToJsonString(n.iconBackground);
        }
        if (!n.sublabel.empty()) {
            out << ",\n      \"sublabel\": " << EscapeJsonString(n.sublabel);
            out << ",\n      \"sublabelColor\": " << ColorToJsonString(n.sublabelColor);
        }
        if (n.cornerRadius >= 0.0) out << ",\n      \"cornerRadius\": " << n.cornerRadius;
        if (n.shadow) out << ",\n      \"shadow\": true";
        // 2.5.0: the annotation, written only when there is one.
        if (!n.annotation.empty()) {
            out << ",\n      \"annotation\": " << EscapeJsonString(n.annotation);
            out << ",\n      \"annotationPosition\": \"" << AnnotationPositionToString(n.annotationPosition) << "\"";
            out << ",\n      \"annotationColor\": " << ColorToJsonString(n.annotationColor);
            out << ",\n      \"annotationFontSize\": " << n.annotationFontSize;
            out << ",\n      \"annotationMaxWidth\": " << n.annotationMaxWidth;
            out << ",\n      \"annotationGap\": " << n.annotationGap;
        }
        if (!n.handles.empty()) {
            out << ",\n      \"handles\": [\n";
            for (size_t i = 0; i < n.handles.size(); ++i) {
                const auto& h = n.handles[i];
                if (i > 0) out << ",\n";
                out << "        { \"id\": " << EscapeJsonString(h.id)
                    << ", \"type\": \"" << (h.type == HandleType::Source ? "source" : "target") << "\""
                    << ", \"position\": \"";
                switch (h.position) {
                    case HandlePosition::Top:    out << "top"; break;
                    case HandlePosition::Right:  out << "right"; break;
                    case HandlePosition::Bottom: out << "bottom"; break;
                    case HandlePosition::Left:   out << "left"; break;
                }
                out << "\" }";
            }
            out << "\n      ]";
        }
        out << "\n    }";
    }
    out << "\n  ],\n";
    
    // Links
    out << "  \"links\": [\n";
    first = true;
    for (const auto& l : links) {
        if (!first) out << ",\n";
        first = false;
        out << "    {\n";
        out << "      \"id\": " << EscapeJsonString(l.id) << ",\n";
        out << "      \"source\": " << EscapeJsonString(l.sourceNodeId) << ",\n";
        out << "      \"target\": " << EscapeJsonString(l.targetNodeId) << ",\n";
        if (!l.sourceHandleId.empty()) {
            out << "      \"sourceHandle\": " << EscapeJsonString(l.sourceHandleId) << ",\n";
        }
        if (!l.targetHandleId.empty()) {
            out << "      \"targetHandle\": " << EscapeJsonString(l.targetHandleId) << ",\n";
        }
        out << "      \"style\": \"" << LinkStyleToString(l.style) << "\",\n";
        out << "      \"lineColor\": " << ColorToJsonString(l.lineColor) << ",\n";
        out << "      \"lineWidth\": " << l.lineWidth << ",\n";
        out << "      \"directed\": " << (l.directed ? "true" : "false");
        if (!l.label.empty()) {
            out << ",\n      \"label\": " << EscapeJsonString(l.label);
        }
        if (l.highlighted) {   // 2.5.0
            out << ",\n      \"highlighted\": true";
            out << ",\n      \"highlightColor\": " << ColorToJsonString(l.highlightColor);
            out << ",\n      \"highlightWidth\": " << l.highlightWidth;
        }
        if (!l.waypoints.empty()) {   // 2.5.0: x, y, x, y ...
            out << ",\n      \"waypoints\": [";
            for (size_t i = 0; i < l.waypoints.size(); ++i) {
                if (i > 0) out << ", ";
                out << l.waypoints[i].x << ", " << l.waypoints[i].y;
            }
            out << "]";
        }
        out << "\n    }";
    }
    out << "\n  ],\n";

    // Sizing (2.2.0)
    out << "  \"sizing\": {\n";
    out << "    \"mode\": \"" << NodeSizeModeToString(sizing.mode) << "\",\n";
    out << "    \"degreeMode\": \"" << NodeDegreeModeToString(sizing.degreeMode) << "\",\n";
    out << "    \"baseSize\": " << sizing.baseSize << ",\n";
    out << "    \"minSize\": " << sizing.minSize << ",\n";
    out << "    \"maxSize\": " << sizing.maxSize << ",\n";
    out << "    \"keepAspect\": " << (sizing.keepAspect ? "true" : "false") << "\n";
    out << "  },\n";

    // Label fit (2.4.0)
    out << "  \"labelFit\": {\n";
    out << "    \"mode\": \"" << NodeLabelFitToString(labelFit.mode) << "\",\n";
    out << "    \"minFontSize\": " << labelFit.minFontSize << ",\n";
    out << "    \"paddingX\": " << labelFit.paddingX << ",\n";
    out << "    \"paddingY\": " << labelFit.paddingY << "\n";
    out << "  },\n";

    // Groups (2.2.0)
    out << "  \"groups\": [\n";
    first = true;
    for (const auto& g : groups) {
        if (!first) out << ",\n";
        first = false;
        out << "    {\n";
        out << "      \"id\": " << EscapeJsonString(g.id) << ",\n";
        out << "      \"label\": " << EscapeJsonString(g.label) << ",\n";
        out << "      \"fillColor\": " << ColorToJsonString(g.fillColor) << ",\n";
        out << "      \"borderColor\": " << ColorToJsonString(g.borderColor) << ",\n";
        out << "      \"labelColor\": " << ColorToJsonString(g.labelColor) << ",\n";
        out << "      \"borderWidth\": " << g.borderWidth << ",\n";
        out << "      \"dashed\": " << (g.dashed ? "true" : "false") << ",\n";
        out << "      \"padding\": " << g.padding << ",\n";
        out << "      \"cornerRadius\": " << g.cornerRadius << ",\n";
        out << "      \"labelFontSize\": " << g.labelFontSize << ",\n";
        out << "      \"labelPosition\": \"" << GroupLabelPositionToString(g.labelPosition) << "\",\n";
        out << "      \"visible\": " << (g.visible ? "true" : "false") << ",\n";
        if (g.freeBounds) {   // 2.5.0: a free-placed region
            out << "      \"freeBounds\": true,\n";
            out << "      \"boundsX\": " << g.bounds.x << ",\n";
            out << "      \"boundsY\": " << g.bounds.y << ",\n";
            out << "      \"boundsWidth\": " << g.bounds.width << ",\n";
            out << "      \"boundsHeight\": " << g.bounds.height << ",\n";
        }
        out << "      \"nodeIds\": [";
        for (size_t i = 0; i < g.nodeIds.size(); ++i) {
            if (i > 0) out << ", ";
            out << EscapeJsonString(g.nodeIds[i]);
        }
        out << "]\n";
        out << "    }";
    }
    out << "\n  ]\n";
    out << "}\n";
    return out.str();
}

bool UltraCanvasNodeDiagram::FromJson(const std::string& json) {
    if (json.empty()) return false;
    
    Clear();
    
    // Viewport
    {
        size_t vpStart = json.find("\"viewport\"");
        if (vpStart != std::string::npos) {
            size_t braceStart = json.find('{', vpStart);
            size_t braceEnd = json.find('}', braceStart);
            if (braceStart != std::string::npos && braceEnd != std::string::npos) {
                std::string vpJson = json.substr(braceStart, braceEnd - braceStart + 1);
                viewport.SetZoomLevel(ExtractNumberValue(vpJson, "zoom", 1.0));
                viewport.SetPanOffset(ExtractNumberValue(vpJson, "panX", 0.0),
                                      ExtractNumberValue(vpJson, "panY", 0.0));
                ClampZoom();
            }
        }
    }
    
    // Nodes
    auto nodeObjects = ExtractObjectArray(json, "nodes");
    for (const auto& nodeJson : nodeObjects) {
        NodeDiagramNode n;
        n.id = ExtractStringValue(nodeJson, "id");
        if (n.id.empty()) continue;
        n.label = ExtractStringValue(nodeJson, "label");
        n.shape = ShapeFromString(ExtractStringValue(nodeJson, "shape"));
        n.x = ExtractNumberValue(nodeJson, "x");
        n.y = ExtractNumberValue(nodeJson, "y");
        n.width  = ExtractNumberValue(nodeJson, "width", 40.0);
        n.height = ExtractNumberValue(nodeJson, "height", 40.0);
        n.fillColor   = ExtractColorValue(nodeJson, "fillColor",   n.fillColor);
        n.borderColor = ExtractColorValue(nodeJson, "borderColor", n.borderColor);
        n.textColor   = ExtractColorValue(nodeJson, "textColor",   n.textColor);
        n.borderWidth = ExtractNumberValue(nodeJson, "borderWidth", 2.0);
        n.fontSize    = ExtractNumberValue(nodeJson, "fontSize", 10.0);
        n.value       = ExtractNumberValue(nodeJson, "value", 1.0);   // 2.2.0
        n.isPinned    = ExtractBoolValue(nodeJson, "isPinned", false);
        n.draggable   = ExtractBoolValue(nodeJson, "draggable", true);
        n.selectable  = ExtractBoolValue(nodeJson, "selectable", true);
        n.deletable   = ExtractBoolValue(nodeJson, "deletable", true);
        n.iconPath       = ExtractStringValue(nodeJson, "iconPath");                     // 2.3.0
        n.iconBackground = ExtractColorValue(nodeJson, "iconBackground", n.iconBackground);
        n.sublabel       = ExtractStringValue(nodeJson, "sublabel");
        n.sublabelColor  = ExtractColorValue(nodeJson, "sublabelColor", n.sublabelColor);
        n.cornerRadius   = ExtractNumberValue(nodeJson, "cornerRadius", -1.0);
        n.shadow         = ExtractBoolValue(nodeJson, "shadow", false);
        n.annotation         = ExtractStringValue(nodeJson, "annotation");                // 2.5.0
        if (!n.annotation.empty()) {
            n.annotationPosition = AnnotationPositionFromString(ExtractStringValue(nodeJson, "annotationPosition"));
            n.annotationColor    = ExtractColorValue(nodeJson, "annotationColor", n.annotationColor);
            n.annotationFontSize = ExtractNumberValue(nodeJson, "annotationFontSize", 0.0);
            n.annotationMaxWidth = ExtractNumberValue(nodeJson, "annotationMaxWidth", 160.0);
            n.annotationGap      = ExtractNumberValue(nodeJson, "annotationGap", 6.0);
        }
        
        // Handles
        auto handleObjects = ExtractObjectArray(nodeJson, "handles");
        for (const auto& hJson : handleObjects) {
            NodeHandle h;
            h.id = ExtractStringValue(hJson, "id");
            if (h.id.empty()) continue;
            std::string typeStr = ExtractStringValue(hJson, "type");
            h.type = (typeStr == "target") ? HandleType::Target : HandleType::Source;
            std::string posStr = ExtractStringValue(hJson, "position");
            if (posStr == "top")    h.position = HandlePosition::Top;
            else if (posStr == "bottom") h.position = HandlePosition::Bottom;
            else if (posStr == "left")   h.position = HandlePosition::Left;
            else                          h.position = HandlePosition::Right;
            n.handles.push_back(h);
        }
        AddNode(n);
    }
    
    // Links
    auto linkObjects = ExtractObjectArray(json, "links");
    for (const auto& linkJson : linkObjects) {
        NodeDiagramLink l;
        l.id = ExtractStringValue(linkJson, "id");
        if (l.id.empty()) continue;
        l.sourceNodeId = ExtractStringValue(linkJson, "source");
        l.targetNodeId = ExtractStringValue(linkJson, "target");
        l.sourceHandleId = ExtractStringValue(linkJson, "sourceHandle");
        l.targetHandleId = ExtractStringValue(linkJson, "targetHandle");
        l.style = LinkStyleFromString(ExtractStringValue(linkJson, "style"));
        l.lineColor = ExtractColorValue(linkJson, "lineColor", l.lineColor);
        l.lineWidth = ExtractNumberValue(linkJson, "lineWidth", 2.0);
        l.directed  = ExtractBoolValue(linkJson, "directed", true);
        l.label     = ExtractStringValue(linkJson, "label");
        l.highlighted = ExtractBoolValue(linkJson, "highlighted", false);                 // 2.5.0
        if (l.highlighted) {
            l.highlightColor = ExtractColorValue(linkJson, "highlightColor", l.highlightColor);
            l.highlightWidth = ExtractNumberValue(linkJson, "highlightWidth", 4.0);
        }
        {
            const std::vector<double> flat = ExtractNumberArray(linkJson, "waypoints");
            for (size_t i = 0; i + 1 < flat.size(); i += 2) l.waypoints.emplace_back(flat[i], flat[i + 1]);
        }
        AddLink(l);
    }

    // Groups (2.2.0) - loaded before sizing so a degree-driven sizing pass sees
    // the finished graph exactly once.
    {
        size_t groupsKey = json.find("\"groups\"");
        if (groupsKey != std::string::npos) {
            auto groupObjects = ExtractObjectArray(json, "groups");
            for (const auto& groupJson : groupObjects) {
                NodeDiagramGroup g;
                g.id = ExtractStringValue(groupJson, "id");
                if (g.id.empty()) continue;
                g.label         = ExtractStringValue(groupJson, "label");
                g.fillColor     = ExtractColorValue(groupJson, "fillColor",   g.fillColor);
                g.borderColor   = ExtractColorValue(groupJson, "borderColor", g.borderColor);
                g.labelColor    = ExtractColorValue(groupJson, "labelColor",  g.labelColor);
                g.borderWidth   = ExtractNumberValue(groupJson, "borderWidth", 1.0);
                g.dashed        = ExtractBoolValue(groupJson, "dashed", false);
                g.padding       = ExtractNumberValue(groupJson, "padding", 24.0);
                g.cornerRadius  = ExtractNumberValue(groupJson, "cornerRadius", 0.0);
                g.labelFontSize = ExtractNumberValue(groupJson, "labelFontSize", 12.0);
                g.labelPosition = GroupLabelPositionFromString(
                                      ExtractStringValue(groupJson, "labelPosition"));
                g.visible       = ExtractBoolValue(groupJson, "visible", true);
                g.nodeIds       = ExtractStringArray(groupJson, "nodeIds");
                g.freeBounds    = ExtractBoolValue(groupJson, "freeBounds", false);        // 2.5.0
                if (g.freeBounds) {
                    g.bounds = Rect2Dd(ExtractNumberValue(groupJson, "boundsX", 0.0),
                                       ExtractNumberValue(groupJson, "boundsY", 0.0),
                                       ExtractNumberValue(groupJson, "boundsWidth", 0.0),
                                       ExtractNumberValue(groupJson, "boundsHeight", 0.0));
                }
                AddGroup(g);
            }
        }
    }

    // Sizing (2.2.0)
    {
        size_t sizingStart = json.find("\"sizing\"");
        if (sizingStart != std::string::npos) {
            size_t braceStart = json.find('{', sizingStart);
            size_t braceEnd = json.find('}', braceStart);
            if (braceStart != std::string::npos && braceEnd != std::string::npos) {
                std::string sizingJson = json.substr(braceStart, braceEnd - braceStart + 1);
                NodeDiagramSizing s;
                s.mode       = NodeSizeModeFromString(ExtractStringValue(sizingJson, "mode"));
                s.degreeMode = NodeDegreeModeFromString(ExtractStringValue(sizingJson, "degreeMode"));
                s.baseSize   = ExtractNumberValue(sizingJson, "baseSize", s.baseSize);
                s.minSize    = ExtractNumberValue(sizingJson, "minSize", s.minSize);
                s.maxSize    = ExtractNumberValue(sizingJson, "maxSize", s.maxSize);
                s.keepAspect = ExtractBoolValue(sizingJson, "keepAspect", true);
                SetNodeSizing(s);
            }
        }
    }

    // Label fit (2.4.0). A file from before it carries none and keeps the
    // element's current setting.
    {
        size_t fitStart = json.find("\"labelFit\"");
        if (fitStart != std::string::npos) {
            size_t braceStart = json.find('{', fitStart);
            size_t braceEnd = json.find('}', braceStart);
            if (braceStart != std::string::npos && braceEnd != std::string::npos) {
                std::string fitJson = json.substr(braceStart, braceEnd - braceStart + 1);
                NodeDiagramLabelFit f = labelFit;
                f.mode        = NodeLabelFitFromString(ExtractStringValue(fitJson, "mode"));
                f.minFontSize = ExtractNumberValue(fitJson, "minFontSize", f.minFontSize);
                f.paddingX    = ExtractNumberValue(fitJson, "paddingX", f.paddingX);
                f.paddingY    = ExtractNumberValue(fitJson, "paddingY", f.paddingY);
                labelFit = f;
            }
        }
    }
    InvalidateLabelFit();

    NotifyViewportChange();
    RequestRedraw();
    return true;
}


} // namespace UltraCanvas