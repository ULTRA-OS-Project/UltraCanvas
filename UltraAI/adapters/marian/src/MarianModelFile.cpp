// UltraAI/adapters/marian/src/MarianModelFile.cpp
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module

#include "MarianModelFile.h"

#include "../../../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <cstring>
#include <fstream>

namespace UltraAI::Marian {

namespace {

// Marian's type numbers: the low byte is the size of one value, the rest say
// what it is. 0x4000 marks its 8-bit integer matrices.
constexpr uint64_t kTypeInt8 = 0x0101;
constexpr uint64_t kTypeFloat32 = 0x0404;
constexpr uint64_t kTypeQuantisedInt8 = 0x4101;

constexpr size_t kMaxTensors = 100000;
constexpr size_t kMaxDimensions = 8;

// Moves through the file without ever stepping past its end.
class Cursor {
public:
    explicit Cursor(const std::vector<char>& bytes) : bytes_(bytes) {}

    const char* Take(uint64_t count) {
        if (count > bytes_.size() - at_) return nullptr;
        const char* here = bytes_.data() + at_;
        at_ += static_cast<size_t>(count);
        return here;
    }
    template <typename T> bool Number(T& value) {
        const char* here = Take(sizeof(T));
        if (!here) return false;
        std::memcpy(&value, here, sizeof(T));
        return true;
    }

private:
    const std::vector<char>& bytes_;
    size_t at_ = 0;
};

struct Header {
    uint64_t nameBytes = 0, type = 0, dimensions = 0, dataBytes = 0;
};

} // namespace

bool ReadFileBytes(const std::string& utf8Path, std::vector<char>& bytes) {
    std::ifstream in(UltraCanvas::PathFromUtf8(utf8Path), std::ios::binary | std::ios::ate);
    if (!in) return false;
    const std::streamoff size = in.tellg();
    if (size < 0) return false;
    bytes.resize(static_cast<size_t>(size));
    in.seekg(0);
    in.read(bytes.data(), size);
    return static_cast<bool>(in) || size == 0;
}

bool ModelFile::Read(const std::string& utf8Path, std::string& error) {
    std::vector<char> bytes;
    if (!ReadFileBytes(utf8Path, bytes)) {
        error = "cannot read " + utf8Path;
        return false;
    }
    if (!Parse(std::move(bytes), error)) {
        error = utf8Path + ": " + error;
        return false;
    }
    return true;
}

bool ModelFile::Parse(std::vector<char> bytes, std::string& error) {
    bytes_ = std::move(bytes);
    tensors_.clear();
    config_.clear();

    error = "not a complete Marian model file";
    Cursor cursor(bytes_);
    uint64_t version = 0, count = 0;
    if (!cursor.Number(version) || !cursor.Number(count)) return false;
    if (version != 1) {
        error = "not a Marian model file of version 1";
        return false;
    }
    if (count == 0 || count > kMaxTensors) return false;

    std::vector<Header> headers(static_cast<size_t>(count));
    for (Header& h : headers) {
        if (!cursor.Number(h.nameBytes) || !cursor.Number(h.type) ||
            !cursor.Number(h.dimensions) || !cursor.Number(h.dataBytes)) return false;
        if (h.nameBytes == 0 || h.dimensions > kMaxDimensions) return false;
    }

    std::vector<std::string> names;
    for (const Header& h : headers) {
        const char* name = cursor.Take(h.nameBytes);
        if (!name || name[h.nameBytes - 1] != '\0') return false;
        names.emplace_back(name);
    }

    // Leading dimensions are 1 in every matrix the engine reads, so a shape
    // is its last dimension and the product of the others.
    std::vector<Tensor> tensors(headers.size());
    for (size_t i = 0; i < headers.size(); ++i) {
        Tensor& t = tensors[i];
        t.rows = t.columns = 1;
        for (uint64_t d = 0; d < headers[i].dimensions; ++d) {
            int32_t length = 0;
            if (!cursor.Number(length) || length <= 0) return false;
            t.rows *= t.columns;
            t.columns = static_cast<size_t>(length);
            // Also keeps the products below from overflowing.
            if (t.rows > bytes_.size() || t.columns > bytes_.size()) return false;
        }
    }

    uint64_t padding = 0;
    if (!cursor.Number(padding) || !cursor.Take(padding)) return false;

    for (size_t i = 0; i < headers.size(); ++i) {
        Tensor& t = tensors[i];
        t.dataBytes = static_cast<size_t>(headers[i].dataBytes);
        t.data = cursor.Take(headers[i].dataBytes);
        if (!t.data) return false;

        const uint64_t values = static_cast<uint64_t>(t.rows) * t.columns;
        uint64_t needed = values;
        if (headers[i].type == kTypeFloat32) {
            t.kind = Tensor::Kind::Float32;
            needed = values * sizeof(float);
        } else if (headers[i].type == kTypeQuantisedInt8) {
            t.kind = Tensor::Kind::Int8;
            needed = values + sizeof(float);
        } else if (headers[i].type == kTypeInt8) {
            t.kind = Tensor::Kind::Bytes;
        } else {
            error = "tensor " + names[i] + " has a type this engine does not read";
            return false;
        }
        if (t.dataBytes < needed) return false;

        if (names[i] == "special:model.yml") {
            config_.assign(t.data, t.dataBytes);
        } else {
            tensors_[names[i]] = t;
        }
    }
    error.clear();
    return true;
}

const Tensor* ModelFile::Find(const std::string& name) const {
    const auto it = tensors_.find(name);
    return it == tensors_.end() ? nullptr : &it->second;
}

std::string ModelFile::ConfigValue(const std::string& key) const {
    size_t start = 0;
    while (start < config_.size()) {
        size_t end = config_.find('\n', start);
        if (end == std::string::npos) end = config_.size();
        if (config_.compare(start, key.size(), key) == 0 &&
            start + key.size() < end && config_[start + key.size()] == ':') {
            std::string value = config_.substr(start + key.size() + 1, end - start - key.size() - 1);
            const size_t first = value.find_first_not_of(" \"");
            if (first == std::string::npos) return {};
            const size_t last = value.find_last_not_of(std::string(" \"\r\0", 4));
            return last == std::string::npos ? std::string() : value.substr(first, last - first + 1);
        }
        start = end + 1;
    }
    return {};
}

} // namespace UltraAI::Marian
