// MatterTlv.cpp
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#include "MatterTlv.h"

#include <cstdio>
#include <cstring>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterTlv {

namespace {

constexpr uint8_t kEndOfContainer = 0x18;
constexpr int kMaxDepth = 32;

void PutLE(Bytes& out, uint64_t value, int size) {
    for (int i = 0; i < size; ++i) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}

uint64_t GetLE(const uint8_t* p, int size) {
    uint64_t value = 0;
    for (int i = size - 1; i >= 0; --i) value = (value << 8) | p[i];
    return value;
}

int UnsignedWidth(uint64_t v) {
    if (v <= 0xFF) return 0;
    if (v <= 0xFFFF) return 1;
    if (v <= 0xFFFFFFFFull) return 2;
    return 3;
}

int SignedWidth(int64_t v) {
    if (v >= INT8_MIN && v <= INT8_MAX) return 0;
    if (v >= INT16_MIN && v <= INT16_MAX) return 1;
    if (v >= INT32_MIN && v <= INT32_MAX) return 2;
    return 3;
}

Element Make(uint32_t tag, Type type) {
    Element e;
    e.ElementType = type;
    if (tag != Anonymous) {
        e.Kind = TagKind::Context;
        e.Tag = tag;
    }
    return e;
}

void WriteControlAndTag(const Element& e, uint8_t elementType, Bytes& out) {
    uint8_t control = 0;
    Bytes tag;
    switch (e.Kind) {
        case TagKind::Anonymous: break;
        case TagKind::Context:
            control = 1;
            tag.push_back(static_cast<uint8_t>(e.Tag));
            break;
        case TagKind::CommonProfile:
            control = e.Tag <= 0xFFFF ? 2 : 3;
            PutLE(tag, e.Tag, e.Tag <= 0xFFFF ? 2 : 4);
            break;
        case TagKind::ImplicitProfile:
            control = e.Tag <= 0xFFFF ? 4 : 5;
            PutLE(tag, e.Tag, e.Tag <= 0xFFFF ? 2 : 4);
            break;
        case TagKind::FullyQualified:
            control = e.Tag <= 0xFFFF ? 6 : 7;
            PutLE(tag, e.VendorId, 2);
            PutLE(tag, e.ProfileNumber, 2);
            PutLE(tag, e.Tag, e.Tag <= 0xFFFF ? 2 : 4);
            break;
    }
    out.push_back(static_cast<uint8_t>((control << 5) | elementType));
    out.insert(out.end(), tag.begin(), tag.end());
}

bool DecodeOne(const uint8_t* data, size_t size, size_t& pos, Element& out, int depth, bool& end) {
    end = false;
    if (pos >= size) return false;
    const uint8_t control = data[pos++];
    const uint8_t type = control & 0x1F;
    const uint8_t tagControl = control >> 5;
    if (type == kEndOfContainer) {
        if (tagControl != 0) return false;
        end = true;
        return true;
    }
    if (type > kEndOfContainer) return false;

    out = Element();
    static const int tagSizes[8] = {0, 1, 2, 4, 2, 4, 6, 8};
    const int tagSize = tagSizes[tagControl];
    if (size - pos < static_cast<size_t>(tagSize)) return false;
    const uint8_t* t = data + pos;
    switch (tagControl) {
        case 0: out.Kind = TagKind::Anonymous; break;
        case 1: out.Kind = TagKind::Context; out.Tag = t[0]; break;
        case 2: case 3: out.Kind = TagKind::CommonProfile; out.Tag = static_cast<uint32_t>(GetLE(t, tagSize)); break;
        case 4: case 5: out.Kind = TagKind::ImplicitProfile; out.Tag = static_cast<uint32_t>(GetLE(t, tagSize)); break;
        default:
            out.Kind = TagKind::FullyQualified;
            out.VendorId = static_cast<uint16_t>(GetLE(t, 2));
            out.ProfileNumber = static_cast<uint16_t>(GetLE(t + 2, 2));
            out.Tag = static_cast<uint32_t>(GetLE(t + 4, tagSize - 4));
            break;
    }
    pos += tagSize;

    auto need = [&](size_t n) { return size - pos >= n; };
    if (type <= 0x03) {
        const int width = 1 << type;
        if (!need(width)) return false;
        uint64_t raw = GetLE(data + pos, width);
        pos += width;
        if (width < 8 && (raw >> (8 * width - 1)) & 1) raw |= ~0ull << (8 * width);   // sign-extend
        out.ElementType = Type::Signed;
        out.Int = static_cast<int64_t>(raw);
        return true;
    }
    if (type <= 0x07) {
        const int width = 1 << (type - 4);
        if (!need(width)) return false;
        out.ElementType = Type::Unsigned;
        out.UInt = GetLE(data + pos, width);
        pos += width;
        return true;
    }
    if (type == 0x08 || type == 0x09) {
        out.ElementType = Type::Boolean;
        out.Boolean = type == 0x09;
        return true;
    }
    if (type == 0x0A) {
        if (!need(4)) return false;
        const uint32_t raw = static_cast<uint32_t>(GetLE(data + pos, 4));
        float f;
        std::memcpy(&f, &raw, 4);
        pos += 4;
        out.ElementType = Type::Float;
        out.Real = f;
        return true;
    }
    if (type == 0x0B) {
        if (!need(8)) return false;
        const uint64_t raw = GetLE(data + pos, 8);
        double d;
        std::memcpy(&d, &raw, 8);
        pos += 8;
        out.ElementType = Type::Double;
        out.Real = d;
        return true;
    }
    if (type <= 0x13) {
        const int width = 1 << ((type - 0x0C) & 3);
        if (!need(width)) return false;
        const uint64_t length = GetLE(data + pos, width);
        pos += width;
        if (length > size - pos) return false;
        out.ElementType = type <= 0x0F ? Type::Utf8 : Type::Octets;
        out.Data.assign(data + pos, data + pos + length);
        pos += static_cast<size_t>(length);
        return true;
    }
    if (type == 0x14) {
        out.ElementType = Type::Null;
        return true;
    }
    // A container: members until the end-of-container marker.
    if (depth >= kMaxDepth) return false;
    out.ElementType = type == 0x15 ? Type::Structure : type == 0x16 ? Type::Array : Type::List;
    for (;;) {
        Element child;
        bool childEnd = false;
        if (!DecodeOne(data, size, pos, child, depth + 1, childEnd)) return false;
        if (childEnd) return true;
        out.Items.push_back(std::move(child));
    }
}

void AppendHex(std::string& s, const Bytes& data) {
    static const char* digits = "0123456789abcdef";
    for (uint8_t b : data) {
        s += digits[b >> 4];
        s += digits[b & 15];
    }
}

}  // namespace

const Element* Element::Find(uint32_t contextTag) const {
    for (const Element& item : Items) {
        if (item.IsContext(contextTag)) return &item;
    }
    return nullptr;
}

Element* Element::Find(uint32_t contextTag) {
    for (Element& item : Items) {
        if (item.IsContext(contextTag)) return &item;
    }
    return nullptr;
}

bool Element::GetUInt(uint32_t contextTag, uint64_t& out) const {
    const Element* e = Find(contextTag);
    if (!e) return false;
    if (e->ElementType == Type::Unsigned) { out = e->UInt; return true; }
    if (e->ElementType == Type::Signed && e->Int >= 0) { out = static_cast<uint64_t>(e->Int); return true; }
    return false;
}

bool Element::GetInt(uint32_t contextTag, int64_t& out) const {
    const Element* e = Find(contextTag);
    if (!e) return false;
    if (e->ElementType == Type::Signed) { out = e->Int; return true; }
    if (e->ElementType == Type::Unsigned && e->UInt <= static_cast<uint64_t>(INT64_MAX)) {
        out = static_cast<int64_t>(e->UInt);
        return true;
    }
    return false;
}

bool Element::GetBool(uint32_t contextTag, bool& out) const {
    const Element* e = Find(contextTag);
    if (!e || e->ElementType != Type::Boolean) return false;
    out = e->Boolean;
    return true;
}

bool Element::GetOctets(uint32_t contextTag, Bytes& out) const {
    const Element* e = Find(contextTag);
    if (!e || e->ElementType != Type::Octets) return false;
    out = e->Data;
    return true;
}

bool Element::GetString(uint32_t contextTag, std::string& out) const {
    const Element* e = Find(contextTag);
    if (!e || e->ElementType != Type::Utf8) return false;
    out = e->Text();
    return true;
}

std::string Element::ToString() const {
    std::string s;
    switch (ElementType) {
        case Type::Signed: return std::to_string(Int);
        case Type::Unsigned: return std::to_string(UInt);
        case Type::Boolean: return Boolean ? "true" : "false";
        case Type::Float:
        case Type::Double: {
            char buf[40];
            std::snprintf(buf, sizeof buf, "%.9g", Real);
            return buf;
        }
        case Type::Utf8: return Text();
        case Type::Octets: AppendHex(s, Data); return s;
        case Type::Null: return "null";
        case Type::Structure:
        case Type::Array:
        case Type::List: {
            s = ElementType == Type::Array ? "[" : "{";
            bool first = true;
            for (const Element& item : Items) {
                if (!first) s += ",";
                first = false;
                if (item.Kind != TagKind::Anonymous) s += std::to_string(item.Tag) + ":";
                const bool quote = item.ElementType == Type::Utf8;
                if (quote) s += "\"";
                s += item.ToString();
                if (quote) s += "\"";
            }
            s += ElementType == Type::Array ? "]" : "}";
            return s;
        }
    }
    return s;
}

Element UInt(uint32_t tag, uint64_t value) { Element e = Make(tag, Type::Unsigned); e.UInt = value; return e; }
Element Int(uint32_t tag, int64_t value) { Element e = Make(tag, Type::Signed); e.Int = value; return e; }
Element Boolean(uint32_t tag, bool value) { Element e = Make(tag, Type::Boolean); e.Boolean = value; return e; }
Element Float(uint32_t tag, float value) { Element e = Make(tag, Type::Float); e.Real = value; return e; }
Element Double(uint32_t tag, double value) { Element e = Make(tag, Type::Double); e.Real = value; return e; }
Element Str(uint32_t tag, const std::string& value) {
    Element e = Make(tag, Type::Utf8);
    e.Data.assign(value.begin(), value.end());
    return e;
}
Element Octets(uint32_t tag, const Bytes& value) { Element e = Make(tag, Type::Octets); e.Data = value; return e; }
Element Null(uint32_t tag) { return Make(tag, Type::Null); }
Element Struct(uint32_t tag, std::vector<Element> items) {
    Element e = Make(tag, Type::Structure);
    e.Items = std::move(items);
    return e;
}
Element Array(uint32_t tag, std::vector<Element> items) {
    Element e = Make(tag, Type::Array);
    e.Items = std::move(items);
    return e;
}
Element List(uint32_t tag, std::vector<Element> items) {
    Element e = Make(tag, Type::List);
    e.Items = std::move(items);
    return e;
}
Element Tagged(uint32_t tag, Element element) {
    element.VendorId = 0;
    element.ProfileNumber = 0;
    if (tag == Anonymous) {
        element.Kind = TagKind::Anonymous;
        element.Tag = 0;
    } else {
        element.Kind = TagKind::Context;
        element.Tag = tag;
    }
    return element;
}

void EncodeTo(const Element& e, Bytes& out) {
    switch (e.ElementType) {
        case Type::Signed: {
            const int w = SignedWidth(e.Int);
            WriteControlAndTag(e, static_cast<uint8_t>(0x00 + w), out);
            PutLE(out, static_cast<uint64_t>(e.Int), 1 << w);
            return;
        }
        case Type::Unsigned: {
            const int w = UnsignedWidth(e.UInt);
            WriteControlAndTag(e, static_cast<uint8_t>(0x04 + w), out);
            PutLE(out, e.UInt, 1 << w);
            return;
        }
        case Type::Boolean:
            WriteControlAndTag(e, e.Boolean ? 0x09 : 0x08, out);
            return;
        case Type::Float: {
            WriteControlAndTag(e, 0x0A, out);
            const float f = static_cast<float>(e.Real);
            uint32_t raw;
            std::memcpy(&raw, &f, 4);
            PutLE(out, raw, 4);
            return;
        }
        case Type::Double: {
            WriteControlAndTag(e, 0x0B, out);
            uint64_t raw;
            std::memcpy(&raw, &e.Real, 8);
            PutLE(out, raw, 8);
            return;
        }
        case Type::Utf8:
        case Type::Octets: {
            const int w = UnsignedWidth(e.Data.size());
            WriteControlAndTag(e, static_cast<uint8_t>((e.ElementType == Type::Utf8 ? 0x0C : 0x10) + w), out);
            PutLE(out, e.Data.size(), 1 << w);
            out.insert(out.end(), e.Data.begin(), e.Data.end());
            return;
        }
        case Type::Null:
            WriteControlAndTag(e, 0x14, out);
            return;
        case Type::Structure:
        case Type::Array:
        case Type::List:
            WriteControlAndTag(e, e.ElementType == Type::Structure ? 0x15 : e.ElementType == Type::Array ? 0x16 : 0x17, out);
            for (const Element& item : e.Items) EncodeTo(item, out);
            out.push_back(kEndOfContainer);
            return;
    }
}

Bytes Encode(const Element& element) {
    Bytes out;
    EncodeTo(element, out);
    return out;
}

bool Decode(const uint8_t* data, size_t size, Element& out, size_t* used) {
    size_t pos = 0;
    bool end = false;
    if (!DecodeOne(data, size, pos, out, 0, end) || end) return false;
    if (used) *used = pos;
    return true;
}

}  // namespace MatterTlv
}  // namespace SmartHome
}  // namespace UltraCanvas
