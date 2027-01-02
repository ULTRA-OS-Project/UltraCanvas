// core/UltraCanvasDrawingMLPresets.cpp
// DrawingML's preset shapes worked out for a size and adjust values - see
// UltraCanvasDrawingMLPresets.h.
// Author: UltraCanvas Framework

#include "UltraCanvasDrawingMLPresets.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>

namespace UltraCanvas {

namespace {

struct PresetSource {
    const char* name;
    const char* adjust;   // "adj=25000 vf=115470"
    const char* guides;   // "maxAdj=*/ 50000 w ss;a=pin 0 adj maxAdj;..."
    const char* paths;    // "p W H F S;M x y;L x y;A wR hR st sw;Q ..;C ..;Z;p ..."
    const char* rect;     // "l t r b"
};

const PresetSource kPresets[] = {
#include "UltraCanvasDrawingMLPresetData.inc"
};

constexpr double kPi = 3.14159265358979323846;
// DrawingML's angles are in 60000ths of a degree.
constexpr double kAngleUnit = kPi / 180.0 / 60000.0;

// The guides every preset may use (ECMA-376 §20.1.9.11), in this order in a
// preset's value table, then its adjust values, then its own guides.
const char* const kBuiltIns[] = {"w",    "h",    "ss",   "ls",   "l",     "t",     "r",     "b",   "hc",
                                 "vc",   "wd2",  "wd3",  "wd4",  "wd5",   "wd6",   "wd8",   "wd10", "wd12",
                                 "wd32", "hd2",  "hd3",  "hd4",  "hd5",   "hd6",   "hd8",   "hd10", "ssd2",
                                 "ssd4", "ssd6", "ssd8", "ssd16", "ssd32", "cd2",  "cd4",   "cd8",  "3cd4",
                                 "3cd8", "5cd8", "7cd8"};
constexpr int kBuiltInCount = static_cast<int>(sizeof(kBuiltIns) / sizeof(kBuiltIns[0]));

enum class Op { Val, MulDiv, AddSub, AddDiv, IfElse, Abs, At2, Cat2, Cos, Max, Min, Mod, Pin, Sat2, Sin, Sqrt, Tan };

// A number, or a slot of the preset's value table.
struct Operand {
    int slot = -1;
    double number = 0;
};

struct Guide {
    Op op = Op::Val;
    Operand args[3];
};

struct Command {
    char op = 'Z';   // M L A Q C Z
    Operand args[6];
};

struct Path {
    double width = 0, height = 0;   // its own space; 0: the shape's
    DrawingMLPathFill fill = DrawingMLPathFill::Normal;
    bool stroked = true;
    std::vector<Command> commands;
};

struct Preset {
    std::vector<DrawingMLAdjustValue> adjust;   // with their defaults
    std::vector<Guide> guides;                  // in slots kBuiltInCount + adjust.size() ..
    std::vector<Path> paths;
    Operand rect[4];
};

std::vector<std::string> Split(const std::string& text, char by) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t end = text.find(by, start);
        const std::string piece = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (!piece.empty()) out.push_back(piece);
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return out;
}

// An integer as the table writes it ("-8333"); the data holds no other kind.
bool ParseInteger(const std::string& token, double& value) {
    if (token.empty()) return false;
    size_t i = token[0] == '-' ? 1 : 0;
    if (i >= token.size()) return false;
    long long n = 0;
    for (; i < token.size(); ++i) {
        if (token[i] < '0' || token[i] > '9') return false;
        n = n * 10 + (token[i] - '0');
    }
    value = static_cast<double>(token[0] == '-' ? -n : n);
    return true;
}

Op OpOf(const std::string& name) {
    static const std::map<std::string, Op> kOps = {
        {"val", Op::Val},  {"*/", Op::MulDiv}, {"+-", Op::AddSub}, {"+/", Op::AddDiv}, {"?:", Op::IfElse},
        {"abs", Op::Abs},  {"at2", Op::At2},   {"cat2", Op::Cat2}, {"cos", Op::Cos},   {"max", Op::Max},
        {"min", Op::Min},  {"mod", Op::Mod},   {"pin", Op::Pin},   {"sat2", Op::Sat2}, {"sin", Op::Sin},
        {"sqrt", Op::Sqrt}, {"tan", Op::Tan}};
    const auto found = kOps.find(name);
    return found == kOps.end() ? Op::Val : found->second;
}

Preset Parse(const PresetSource& source) {
    Preset preset;
    std::map<std::string, int> slots;
    for (int i = 0; i < kBuiltInCount; ++i) slots[kBuiltIns[i]] = i;
    for (const std::string& pair : Split(source.adjust, ' ')) {
        const size_t eq = pair.find('=');
        DrawingMLAdjustValue value;
        value.name = pair.substr(0, eq);
        ParseInteger(pair.substr(eq + 1), value.value);
        slots[value.name] = kBuiltInCount + static_cast<int>(preset.adjust.size());
        preset.adjust.push_back(value);
    }
    const std::vector<std::string> guideTexts = Split(source.guides, ';');
    const int firstGuide = kBuiltInCount + static_cast<int>(preset.adjust.size());
    for (size_t i = 0; i < guideTexts.size(); ++i)
        slots[guideTexts[i].substr(0, guideTexts[i].find('='))] = firstGuide + static_cast<int>(i);
    auto operand = [&](const std::string& token) {
        Operand o;
        if (!ParseInteger(token, o.number)) {
            const auto found = slots.find(token);
            if (found != slots.end()) o.slot = found->second;
        }
        return o;
    };
    for (const std::string& text : guideTexts) {
        const std::vector<std::string> parts = Split(text.substr(text.find('=') + 1), ' ');
        Guide guide;
        if (!parts.empty()) guide.op = OpOf(parts[0]);
        for (size_t a = 1; a < parts.size() && a <= 3; ++a) guide.args[a - 1] = operand(parts[a]);
        preset.guides.push_back(guide);
    }
    for (const std::string& text : Split(source.paths, ';')) {
        const std::vector<std::string> parts = Split(text, ' ');
        if (parts.empty()) continue;
        if (parts[0] == "p" && parts.size() >= 5) {
            Path path;
            ParseInteger(parts[1], path.width);
            ParseInteger(parts[2], path.height);
            switch (parts[3][0]) {
                case '0': path.fill = DrawingMLPathFill::NoFill; break;
                case 'd': path.fill = DrawingMLPathFill::Darken; break;
                case 'e': path.fill = DrawingMLPathFill::DarkenLess; break;
                case 'l': path.fill = DrawingMLPathFill::Lighten; break;
                case 'm': path.fill = DrawingMLPathFill::LightenLess; break;
                default: path.fill = DrawingMLPathFill::Normal; break;
            }
            path.stroked = parts[4] != "0";
            preset.paths.push_back(std::move(path));
            continue;
        }
        if (preset.paths.empty()) continue;
        Command command;
        command.op = parts[0][0];
        for (size_t a = 1; a < parts.size() && a <= 6; ++a) command.args[a - 1] = operand(parts[a]);
        preset.paths.back().commands.push_back(command);
    }
    const std::vector<std::string> rect = Split(source.rect, ' ');
    for (size_t i = 0; i < rect.size() && i < 4; ++i) preset.rect[i] = operand(rect[i]);
    return preset;
}

const PresetSource* Find(const std::string& name) {
    const PresetSource* begin = std::begin(kPresets);
    const PresetSource* end = std::end(kPresets);
    const PresetSource* found = std::lower_bound(
        begin, end, name, [](const PresetSource& p, const std::string& n) { return std::strcmp(p.name, n.c_str()) < 0; });
    return found != end && name == found->name ? found : nullptr;
}

// Parsed once per preset, on first use.
const Preset* Parsed(const std::string& name) {
    static const std::vector<std::unique_ptr<Preset>> parsed = [] {
        std::vector<std::unique_ptr<Preset>> all;
        for (const PresetSource& source : kPresets) all.push_back(std::make_unique<Preset>(Parse(source)));
        return all;
    }();
    const PresetSource* source = Find(name);
    return source ? parsed[static_cast<size_t>(source - std::begin(kPresets))].get() : nullptr;
}

double Angle(double units) { return units * kAngleUnit; }
double Units(double radians) { return radians / kAngleUnit; }

double Evaluate(const Guide& guide, const std::vector<double>& values) {
    auto v = [&](int i) {
        const Operand& o = guide.args[i];
        return o.slot >= 0 && static_cast<size_t>(o.slot) < values.size() ? values[static_cast<size_t>(o.slot)] : o.number;
    };
    const double x = v(0), y = v(1), z = v(2);
    switch (guide.op) {
        case Op::Val: return x;
        case Op::MulDiv: return z != 0 ? x * y / z : 0;
        case Op::AddSub: return x + y - z;
        case Op::AddDiv: return z != 0 ? (x + y) / z : 0;
        case Op::IfElse: return x > 0 ? y : z;
        case Op::Abs: return std::abs(x);
        case Op::At2: return Units(std::atan2(y, x));
        case Op::Cat2: return x * std::cos(std::atan2(z, y));
        case Op::Cos: return x * std::cos(Angle(y));
        case Op::Max: return std::max(x, y);
        case Op::Min: return std::min(x, y);
        case Op::Mod: return std::sqrt(x * x + y * y + z * z);
        case Op::Pin: return y < x ? x : y > z ? z : y;
        case Op::Sat2: return x * std::sin(std::atan2(z, y));
        case Op::Sin: return x * std::sin(Angle(y));
        case Op::Sqrt: return x > 0 ? std::sqrt(x) : 0;
        case Op::Tan: return x * std::tan(Angle(y));
    }
    return 0;
}

// The point of an ellipse's outline that DrawingML's angle (a visual one:
// the direction from the centre) names, as the parameter of
// (rx cos t, ry sin t) - the same quadrant, continuous through the turns.
double Parameter(double angle, double rx, double ry) {
    const double t = std::atan2(rx * std::sin(angle), ry * std::cos(angle));
    double d = std::fmod(t - angle, 2 * kPi);
    if (d > kPi) d -= 2 * kPi;
    if (d < -kPi) d += 2 * kPi;
    return angle + d;
}

} // namespace

bool IsDrawingMLPreset(const std::string& preset) { return Find(preset) != nullptr; }

std::vector<DrawingMLAdjustValue> DrawingMLPresetAdjustDefaults(const std::string& preset) {
    const Preset* p = Parsed(preset);
    return p ? p->adjust : std::vector<DrawingMLAdjustValue>();
}

bool EvaluateDrawingMLPreset(const std::string& preset, double width, double height,
                             const std::vector<DrawingMLAdjustValue>& adjust, DrawingMLPresetGeometry& out) {
    const Preset* p = Parsed(preset);
    if (!p) return false;
    out = DrawingMLPresetGeometry();
    const double w = std::max(0.0, width), h = std::max(0.0, height);
    const double ss = std::min(w, h), ls = std::max(w, h);
    std::vector<double> values = {w,      h,      ss,      ls,      0,       0,        w,        h,        w / 2,
                                  h / 2,  w / 2,  w / 3,   w / 4,   w / 5,   w / 6,    w / 8,    w / 10,   w / 12,
                                  w / 32, h / 2,  h / 3,   h / 4,   h / 5,   h / 6,    h / 8,    h / 10,   ss / 2,
                                  ss / 4, ss / 6, ss / 8,  ss / 16, ss / 32, 10800000, 5400000,  2700000,  16200000,
                                  8100000, 13500000, 18900000};
    for (const DrawingMLAdjustValue& value : p->adjust) {
        double v = value.value;
        for (const DrawingMLAdjustValue& stated : adjust)
            if (stated.name == value.name && std::isfinite(stated.value)) v = stated.value;
        values.push_back(v);
    }
    for (const Guide& guide : p->guides) values.push_back(Evaluate(guide, values));
    auto at = [&](const Operand& o) {
        return o.slot >= 0 && static_cast<size_t>(o.slot) < values.size() ? values[static_cast<size_t>(o.slot)] : o.number;
    };

    using PathOp = RichShape::PathPoint::Op;
    const double nx = w > 0 ? 1.0 / w : 0.0, ny = h > 0 ? 1.0 / h : 0.0;
    for (const Path& path : p->paths) {
        DrawingMLPresetPath drawn;
        drawn.fill = path.fill;
        drawn.stroked = path.stroked;
        // A path in a space of its own is stretched over the box.
        const double sx = path.width > 0 ? w / path.width : 1.0, sy = path.height > 0 ? h / path.height : 1.0;
        double cx = 0, cy = 0;   // the pen, in the box's units
        auto add = [&](PathOp op, double x, double y) {
            RichShape::PathPoint point;
            point.op = op;
            point.x = static_cast<float>(x * nx);
            point.y = static_cast<float>(y * ny);
            drawn.points.push_back(point);
        };
        auto curve = [&](double x1, double y1, double x2, double y2, double x3, double y3) {
            RichShape::PathPoint point;
            point.op = PathOp::Curve;
            point.c1x = static_cast<float>(x1 * nx);
            point.c1y = static_cast<float>(y1 * ny);
            point.c2x = static_cast<float>(x2 * nx);
            point.c2y = static_cast<float>(y2 * ny);
            point.x = static_cast<float>(x3 * nx);
            point.y = static_cast<float>(y3 * ny);
            drawn.points.push_back(point);
        };
        for (const Command& c : path.commands) {
            switch (c.op) {
                case 'M':
                    cx = at(c.args[0]) * sx;
                    cy = at(c.args[1]) * sy;
                    add(PathOp::Move, cx, cy);
                    break;
                case 'L':
                    cx = at(c.args[0]) * sx;
                    cy = at(c.args[1]) * sy;
                    add(PathOp::Line, cx, cy);
                    break;
                case 'Q': {
                    const double qx = at(c.args[0]) * sx, qy = at(c.args[1]) * sy;
                    const double ex = at(c.args[2]) * sx, ey = at(c.args[3]) * sy;
                    curve(cx + (qx - cx) * 2 / 3, cy + (qy - cy) * 2 / 3, ex + (qx - ex) * 2 / 3, ey + (qy - ey) * 2 / 3, ex,
                          ey);
                    cx = ex;
                    cy = ey;
                    break;
                }
                case 'C': {
                    const double x3 = at(c.args[4]) * sx, y3 = at(c.args[5]) * sy;
                    curve(at(c.args[0]) * sx, at(c.args[1]) * sy, at(c.args[2]) * sx, at(c.args[3]) * sy, x3, y3);
                    cx = x3;
                    cy = y3;
                    break;
                }
                case 'A': {
                    // From the pen, round an ellipse of radii wR, hR: the pen
                    // is its point at stAng, the arc sweeps swAng.
                    const double rx = std::abs(at(c.args[0]) * sx), ry = std::abs(at(c.args[1]) * sy);
                    const double start = Angle(at(c.args[2])), sweep = Angle(at(c.args[3]));
                    if (rx <= 0 || ry <= 0 || sweep == 0) break;
                    const double t0 = Parameter(start, rx, ry), t1 = Parameter(start + sweep, rx, ry);
                    const double ox = cx - rx * std::cos(t0), oy = cy - ry * std::sin(t0);
                    const double total = t1 - t0;
                    const int pieces = std::max(1, static_cast<int>(std::ceil(std::abs(total) / (kPi / 2) - 1e-9)));
                    const double step = total / pieces;
                    const double k = 4.0 / 3.0 * std::tan(step / 4);
                    double a = t0;
                    for (int i = 0; i < pieces; ++i) {
                        const double b = a + step;
                        const double ax = ox + rx * std::cos(a), ay = oy + ry * std::sin(a);
                        const double bx = ox + rx * std::cos(b), by = oy + ry * std::sin(b);
                        curve(ax - k * rx * std::sin(a), ay + k * ry * std::cos(a), bx + k * rx * std::sin(b),
                              by - k * ry * std::cos(b), bx, by);
                        a = b;
                    }
                    cx = ox + rx * std::cos(t1);
                    cy = oy + ry * std::sin(t1);
                    break;
                }
                case 'Z': {
                    RichShape::PathPoint close;
                    close.op = PathOp::Close;
                    drawn.points.push_back(close);
                    break;
                }
                default: break;
            }
        }
        if (!drawn.points.empty()) out.paths.push_back(std::move(drawn));
    }
    if (w > 0) {
        out.textLeft = at(p->rect[0]) * nx;
        out.textRight = at(p->rect[2]) * nx;
    }
    if (h > 0) {
        out.textTop = at(p->rect[1]) * ny;
        out.textBottom = at(p->rect[3]) * ny;
    }
    return true;
}

} // namespace UltraCanvas
