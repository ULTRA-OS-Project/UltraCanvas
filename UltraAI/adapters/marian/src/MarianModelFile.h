// UltraAI/adapters/marian/src/MarianModelFile.h
// Reads Marian's binary model format (version 1, little-endian): a table of
// named tensors, and the training configuration as YAML in the tensor
// "special:model.yml".
//
//   uint64 version (1), uint64 count
//   count x { uint64 nameBytes, type, dimensions, dataBytes }
//   the names (each ends in NUL), the shapes (int32 each)
//   uint64 padding, that many bytes, then the tensors' data
//
// Every offset is checked against the file's size: a damaged download is an
// error, not a crash.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace UltraAI::Marian {

struct Tensor {
    enum class Kind {
        Bytes,       // the configuration
        Float32,
        Int8         // quantised: value = int8 / scale, the scale follows the data
    };
    Kind kind = Kind::Bytes;
    size_t rows = 0;
    size_t columns = 0;
    const char* data = nullptr;     // into ModelFile's bytes; not aligned
    size_t dataBytes = 0;
};

class ModelFile {
public:
    // False with a reason in `error` when the file is not a model.
    bool Read(const std::string& utf8Path, std::string& error);
    bool Parse(std::vector<char> bytes, std::string& error);

    // nullptr when the model has no tensor of that name.
    const Tensor* Find(const std::string& name) const;

    // A top-level "key: value" of the configuration; empty when missing.
    std::string ConfigValue(const std::string& key) const;

private:
    std::vector<char> bytes_;
    std::map<std::string, Tensor> tensors_;
    std::string config_;
};

// The whole file at a UTF-8 path; false when it cannot be read.
bool ReadFileBytes(const std::string& utf8Path, std::vector<char>& bytes);

} // namespace UltraAI::Marian
