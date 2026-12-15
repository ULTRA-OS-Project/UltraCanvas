// MatterTlv.h
// Matter's TLV encoding (Matter Core Specification, appendix A): the tagged
// binary format every Matter message, certificate and attribute value is
// written in. An Element is one value with its tag; a structure, array or
// list holds its members in Items. Encode writes the shortest form of each
// integer and length; Decode reads every form the format allows.
//
// Version: 1.0.0
// Last Modified: 2026-12-14
// Author: UltraCanvas Framework

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace UltraCanvas {
namespace SmartHome {
namespace MatterTlv {

using Bytes = std::vector<uint8_t>;

enum class Type : uint8_t {
    Signed, Unsigned, Boolean, Float, Double, Utf8, Octets, Null, Structure, Array, List
};

enum class TagKind : uint8_t {
    Anonymous, Context, CommonProfile, ImplicitProfile, FullyQualified
};

// The tag value an anonymous element is built with.
constexpr uint32_t Anonymous = 0xFFFFFFFFu;

struct Element {
    TagKind Kind = TagKind::Anonymous;
    uint32_t Tag = 0;           // context tag, or the profile tag number
    uint16_t VendorId = 0;      // fully-qualified tags only
    uint16_t ProfileNumber = 0; // fully-qualified tags only

    Type ElementType = Type::Null;
    int64_t Int = 0;            // Signed
    uint64_t UInt = 0;          // Unsigned
    bool Boolean = false;
    double Real = 0;            // Float and Double
    Bytes Data;                 // Utf8 and Octets
    std::vector<Element> Items; // Structure, Array and List

    bool IsContainer() const {
        return ElementType == Type::Structure || ElementType == Type::Array || ElementType == Type::List;
    }
    bool IsContext(uint32_t tag) const { return Kind == TagKind::Context && Tag == tag; }

    // The member with this context tag, or null.
    const Element* Find(uint32_t contextTag) const;
    Element* Find(uint32_t contextTag);

    // Typed reads of a member; false when it is absent or of another type.
    // GetUInt also takes a non-negative signed value, and GetInt an unsigned
    // one that fits, as senders are free to pick either for small numbers.
    bool GetUInt(uint32_t contextTag, uint64_t& out) const;
    bool GetInt(uint32_t contextTag, int64_t& out) const;
    bool GetBool(uint32_t contextTag, bool& out) const;
    bool GetOctets(uint32_t contextTag, Bytes& out) const;
    bool GetString(uint32_t contextTag, std::string& out) const;

    std::string Text() const { return std::string(Data.begin(), Data.end()); }

    // A readable form for logs and attribute values: numbers in decimal,
    // octets in hex, containers as JSON-like brackets with "tag:" prefixes.
    std::string ToString() const;

    Element& Add(Element child) { Items.push_back(std::move(child)); return Items.back(); }
};

// Builders. `tag` is a context tag, or Anonymous.
Element UInt(uint32_t tag, uint64_t value);
Element Int(uint32_t tag, int64_t value);
Element Boolean(uint32_t tag, bool value);
Element Float(uint32_t tag, float value);
Element Double(uint32_t tag, double value);
Element Str(uint32_t tag, const std::string& value);
Element Octets(uint32_t tag, const Bytes& value);
Element Null(uint32_t tag);
Element Struct(uint32_t tag, std::vector<Element> items = {});
Element Array(uint32_t tag, std::vector<Element> items = {});
Element List(uint32_t tag, std::vector<Element> items = {});
// The same element under another tag.
Element Tagged(uint32_t tag, Element element);

Bytes Encode(const Element& element);
void EncodeTo(const Element& element, Bytes& out);

// Reads one element from the start of `data`. `used`, when given, gets the
// number of bytes it took. Containers nest at most 32 deep.
bool Decode(const uint8_t* data, size_t size, Element& out, size_t* used = nullptr);
inline bool Decode(const Bytes& data, Element& out, size_t* used = nullptr) {
    return Decode(data.data(), data.size(), out, used);
}

}  // namespace MatterTlv
}  // namespace SmartHome
}  // namespace UltraCanvas
