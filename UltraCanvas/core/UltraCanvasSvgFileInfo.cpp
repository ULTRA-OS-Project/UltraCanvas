// core/UltraCanvasSvgFileInfo.cpp
// See UltraCanvasSvgFileInfo.h.
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework

#include "UltraCanvasSvgFileInfo.h"
#include "UltraCanvasPathUtf8.h"

#include "miniz.h"
#include "tinyxml2.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <locale>
#include <sstream>

namespace UltraCanvas {

namespace {

constexpr size_t kMaxSvgBytes = 16u * 1024u * 1024u;

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

// Runs of white space (line breaks in a <desc>) as one space.
std::string Collapse(const std::string& s) {
    std::string out;
    bool space = false;
    for (char c : s) {
        if (std::isspace(static_cast<unsigned char>(c))) { space = true; continue; }
        if (space && !out.empty()) out += ' ';
        space = false;
        out += c;
    }
    return out;
}

// The part of a qualified name after the prefix: "svg:title" -> "title".
const char* LocalName(const char* name) {
    if (!name) return "";
    const char* colon = std::strrchr(name, ':');
    return colon ? colon + 1 : name;
}

// All the text inside an element, its children's included.
std::string TextOf(const tinyxml2::XMLElement* e) {
    std::string out;
    for (const tinyxml2::XMLNode* n = e->FirstChild(); n; n = n->NextSibling()) {
        if (const auto* t = n->ToText()) out += t->Value();
        else if (const auto* c = n->ToElement()) out += TextOf(c);
    }
    return Collapse(out);
}

// A .svgz: the gzip member's header skipped, its deflate data inflated.
bool Gunzip(const std::string& in, std::string& out) {
    const auto* d = reinterpret_cast<const unsigned char*>(in.data());
    const size_t n = in.size();
    if (n < 18 || d[0] != 0x1F || d[1] != 0x8B || d[2] != 8) return false;
    const unsigned char flags = d[3];
    size_t pos = 10;
    if (flags & 0x04) {
        if (pos + 2 > n) return false;
        pos += 2 + (size_t(d[pos]) | (size_t(d[pos + 1]) << 8));
    }
    for (unsigned char bit : { 0x08, 0x10 }) {
        if (!(flags & bit)) continue;
        while (pos < n && d[pos] != 0) ++pos;
        ++pos;
    }
    if (flags & 0x02) pos += 2;
    if (pos + 8 > n) return false;
    size_t produced = 0;
    void* p = tinfl_decompress_mem_to_heap(d + pos, n - pos - 8, &produced, 0);
    if (!p) return false;
    out.assign(static_cast<const char*>(p), std::min(produced, kMaxSvgBytes));
    mz_free(p);
    return true;
}

// Dublin Core and Creative Commons terms, as a person reads them. Those
// every SVG says the same of (dc:format "image/svg+xml", dc:type
// "StillImage") are left out: they tell nothing about this drawing.
const char* RdfLabel(const std::string& local, const std::string& prefix) {
    if (prefix == "dc") {
        static const std::pair<const char*, const char*> dc[] = {
            {"title", "Title"}, {"creator", "Creator"}, {"description", "Description"},
            {"subject", "Keywords"}, {"publisher", "Publisher"}, {"contributor", "Contributors"},
            {"date", "Date"}, {"rights", "Rights"}, {"language", "Language"},
            {"source", "Source"}, {"identifier", "Identifier"}, {"relation", "Relation"},
            {"coverage", "Coverage"},
        };
        for (const auto& [k, v] : dc) if (local == k) return v;
    }
    if (prefix == "cc" && local == "license") return "Licence";
    if (prefix == "cc" && local == "attributionName") return "Attribution";
    return nullptr;
}

bool Skipped(const std::string& qualified) {
    return qualified == "dc:format" || qualified == "dc:type" ||
           qualified == "rdf:type";
}

void Add(SvgFileInfo& info, const std::string& label, const std::string& value) {
    const std::string v = Trim(value);
    if (v.empty()) return;
    for (const auto& [k, existing] : info.metadata)
        if (k == label && existing == v) return;   // <title> and dc:title often agree
    info.metadata.emplace_back(label, v);
}

// One property of an RDF resource (cc:Work, rdf:Description): its text, a
// nested agent's name (dc:creator / cc:Agent / dc:title), a bag's items, or
// the resource it points at (cc:license rdf:resource="...").
std::string RdfValue(const tinyxml2::XMLElement* prop) {
    if (const char* res = prop->Attribute("rdf:resource")) return res;
    std::string joined;
    bool nested = false;
    for (const auto* c = prop->FirstChildElement(); c; c = c->NextSiblingElement()) {
        nested = true;
        const std::string local = LocalName(c->Name());
        std::string part;
        if (local == "Bag" || local == "Seq" || local == "Alt") {
            for (const auto* li = c->FirstChildElement(); li; li = li->NextSiblingElement()) {
                const std::string item = RdfValue(li);
                if (item.empty()) continue;
                if (!part.empty()) part += ", ";
                part += item;
                if (local == "Alt") break;   // the first language is enough
            }
        } else if (const auto* title = c->FirstChildElement("dc:title")) {
            part = TextOf(title);            // cc:Agent
        } else {
            part = RdfValue(c);
        }
        if (part.empty()) continue;
        if (!joined.empty()) joined += ", ";
        joined += part;
    }
    return nested ? joined : TextOf(prop);
}

void ReadRdf(SvgFileInfo& info, const tinyxml2::XMLElement* rdf) {
    for (const auto* res = rdf->FirstChildElement(); res; res = res->NextSiblingElement()) {
        // cc:Work / rdf:Description hold the drawing's properties; a
        // cc:License block only spells out what its licence permits.
        if (std::strcmp(LocalName(res->Name()), "License") == 0) continue;
        // Properties written as attributes (rdf:Description dc:title="...").
        for (const auto* a = res->FirstAttribute(); a; a = a->Next()) {
            const std::string q = a->Name();
            const size_t colon = q.find(':');
            if (colon == std::string::npos || q.compare(0, 6, "xmlns:") == 0 ||
                q.compare(0, 4, "rdf:") == 0 || Skipped(q)) continue;
            const char* label = RdfLabel(q.substr(colon + 1), q.substr(0, colon));
            Add(info, label ? label : q, a->Value());
        }
        for (const auto* p = res->FirstChildElement(); p; p = p->NextSiblingElement()) {
            const std::string q = p->Name();
            if (Skipped(q)) continue;
            const size_t colon = q.find(':');
            const char* label = colon == std::string::npos ? nullptr
                              : RdfLabel(q.substr(colon + 1), q.substr(0, colon));
            Add(info, label ? label : q, RdfValue(p));
        }
    }
}

const tinyxml2::XMLElement* FindChild(const tinyxml2::XMLElement* parent, const char* local) {
    for (const auto* c = parent->FirstChildElement(); c; c = c->NextSiblingElement())
        if (std::strcmp(LocalName(c->Name()), local) == 0) return c;
    return nullptr;
}

// "Generator: Adobe Illustrator 27.0.0, SVG Export Plug-In . SVG Version:
// 6.00 Build 0)" -> "Adobe Illustrator 27.0.0"; "Created with Inkscape
// (http://www.inkscape.org/)" -> "Inkscape".
std::string GeneratorFromComment(std::string text) {
    text = Collapse(text);
    for (const char* lead : { "Generator:", "Created with", "Created by", "Generated by" }) {
        const size_t at = text.find(lead);
        if (at == std::string::npos) continue;
        std::string rest = Trim(text.substr(at + std::strlen(lead)));
        for (const char* stop : { ",", " (", " -->", " http" }) {
            const size_t s = rest.find(stop);
            if (s != std::string::npos) rest = rest.substr(0, s);
        }
        return Trim(rest);
    }
    return "";
}

// A length: its number and unit ("120mm" -> 120, "mm"). False when it is
// no number.
bool ParseLength(const std::string& s, double& value, std::string& unit) {
    const std::string t = Trim(s);
    if (t.empty()) return false;
    char* end = nullptr;
    value = std::strtod(t.c_str(), &end);   // locale-ok: SVG numbers use '.'
    if (end == t.c_str()) return false;
    unit = Trim(std::string(end));
    for (auto& c : unit) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return true;
}

std::string Number(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", v);   // locale-ok: shown as written in the file
    std::string s = buf;
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s;
}

} // namespace

SvgFileInfo ParseSvgFileInfo(const std::string& xml) {
    SvgFileInfo info;
    tinyxml2::XMLDocument doc;
    if (doc.Parse(xml.c_str(), xml.size()) != tinyxml2::XML_SUCCESS) return info;
    const tinyxml2::XMLElement* root = doc.RootElement();
    if (!root || std::strcmp(LocalName(root->Name()), "svg") != 0) return info;
    info.valid = true;

    if (const char* w = root->Attribute("width"))  info.width = Trim(w);
    if (const char* h = root->Attribute("height")) info.height = Trim(h);
    if (const char* vb = root->Attribute("viewBox")) {
        std::string s = vb;
        for (auto& c : s) if (c == ',') c = ' ';
        std::istringstream in(s);
        in.imbue(std::locale::classic());
        double v[4];
        if (in >> v[0] >> v[1] >> v[2] >> v[3] && v[2] > 0 && v[3] > 0) {
            info.hasViewBox = true;
            for (int i = 0; i < 4; ++i) info.viewBox[i] = v[i];
        }
    }

    // The program that wrote it: Inkscape stamps the root, Illustrator and
    // others leave a comment before it.
    if (const char* ink = root->Attribute("inkscape:version")) {
        std::string v = Trim(ink);
        const size_t sp = v.find(' ');
        if (sp != std::string::npos) v = v.substr(0, sp);   // "1.3.2 (091e20e, 2023-11-25)"
        info.generator = "Inkscape " + v;
    }
    if (info.generator.empty()) {
        for (const tinyxml2::XMLNode* n = doc.FirstChild(); n && info.generator.empty(); n = n->NextSibling())
            if (const auto* c = n->ToComment()) info.generator = GeneratorFromComment(c->Value());
        for (const tinyxml2::XMLNode* n = root->FirstChild(); n && info.generator.empty(); n = n->NextSibling())
            if (const auto* c = n->ToComment()) info.generator = GeneratorFromComment(c->Value());
    }

    if (const auto* title = FindChild(root, "title")) Add(info, "Title", TextOf(title));
    if (const auto* desc = FindChild(root, "desc"))   Add(info, "Description", TextOf(desc));
    if (const auto* meta = FindChild(root, "metadata")) {
        if (const auto* rdf = FindChild(meta, "RDF")) ReadRdf(info, rdf);
    }
    if (const char* name = root->Attribute("sodipodi:docname")) Add(info, "Saved as", name);
    return info;
}

SvgFileInfo ReadSvgFileInfo(const std::string& path) {
    std::ifstream f(PathFromUtf8(path), std::ios::binary);
    if (!f) return {};
    std::string bytes;
    bytes.resize(kMaxSvgBytes);
    f.read(&bytes[0], static_cast<std::streamsize>(bytes.size()));
    bytes.resize(static_cast<size_t>(f.gcount()));
    if (bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0x1F &&
        static_cast<unsigned char>(bytes[1]) == 0x8B) {
        std::string text;
        if (!Gunzip(bytes, text)) return {};
        return ParseSvgFileInfo(text);
    }
    return ParseSvgFileInfo(bytes);
}

std::string DescribeSvgSize(const SvgFileInfo& info) {
    if (!info.valid) return "";
    double w = 0, h = 0;
    std::string wu, hu;
    const bool hasW = ParseLength(info.width, w, wu);
    const bool hasH = ParseLength(info.height, h, hu);
    if (!hasW || !hasH || wu == "%" || hu == "%" || w <= 0 || h <= 0)
        return "not set - it scales to fit";
    if (wu.empty()) wu = "px";
    if (hu.empty()) hu = "px";
    if (wu == hu) return Number(w) + " x " + Number(h) + " " + wu;
    return Number(w) + " " + wu + " x " + Number(h) + " " + hu;
}

std::string DescribeSvgViewBox(const SvgFileInfo& info) {
    if (!info.valid || !info.hasViewBox) return "";
    std::string s = Number(info.viewBox[2]) + " x " + Number(info.viewBox[3]);
    if (info.viewBox[0] != 0 || info.viewBox[1] != 0)
        s = "from " + Number(info.viewBox[0]) + ", " + Number(info.viewBox[1]) + ", " + s;
    return s;
}

} // namespace UltraCanvas
