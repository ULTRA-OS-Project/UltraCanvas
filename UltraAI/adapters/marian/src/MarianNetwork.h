// UltraAI/adapters/marian/src/MarianNetwork.h
// The translation network itself, for the small "student" models Marian
// trains: a transformer reads the sentence, and a decoder of simple recurrent
// units (SSRU) with attention writes the translation one piece at a time.
// Matrices are 8-bit integers; everything between them is float.
//
// One loaded network serves any number of threads: Translate() keeps its
// state on its own stack and heap.
// Version: 0.1.0
// Last Modified: 2026-12-25
// Author: UltraAI Module
#pragma once

#include "MarianInt8Kernel.h"

#include <cstdint>
#include <string>
#include <vector>

namespace UltraAI::Marian {

class ModelFile;

class Network {
public:
    // Copies what it needs out of `file`, which can go afterwards. False with
    // a reason when the model's shape is not the one described above.
    bool Build(const ModelFile& file, std::string& error);

    size_t VocabularySize() const { return embeddingRows_; }

    // Pieces never written into a translation (signals, "unknown").
    void ForbidPieces(const std::vector<int32_t>& ids);

    struct Output {
        std::vector<int32_t> ids;       // without the end of the sentence
        double averageLogProbability = 0.0;
        bool cutOff = false;            // reached `maximumLength` first
    };
    // `source` ends with `endOfSentence`. Always takes the likeliest piece.
    Output Translate(const std::vector<int32_t>& source, int32_t endOfSentence,
                     size_t maximumLength) const;

private:
    // y = x * weights + bias, with weights stored one output after another.
    struct Layer {
        size_t inputs = 0;
        size_t outputs = 0;
        std::vector<int8_t> weights;
        std::vector<float> bias;        // empty: none
        float inputScale = 0.0f;        // x is rounded at this scale
        float outputScale = 0.0f;       // integer sums times this are y
    };
    struct Normalisation {
        std::vector<float> scale, bias;
    };
    struct Attention {
        Layer query, key, value, output;
        Normalisation normalisation;
    };
    struct FeedForward {
        Layer widen, narrow;
        Normalisation normalisation;
    };
    struct EncoderLayer {
        Attention attention;
        FeedForward feedForward;
    };
    struct DecoderLayer {
        Layer input, forget;
        Normalisation normalisation;
        Attention attention;
        FeedForward feedForward;
    };

    void Apply(const Layer& layer, const float* in, size_t rows, float* out) const;
    void AddAndNormalise(const Normalisation& n, const float* added, size_t rows, float* x) const;
    void Attend(const Attention& a, const float* keys, const float* values, size_t length,
                const float* in, size_t rows, float* out) const;
    void ApplyFeedForward(const FeedForward& f, size_t rows, float* x) const;
    void Embed(int32_t id, size_t position, float* out) const;

    size_t width_ = 0;
    size_t heads_ = 0;
    std::vector<EncoderLayer> encoder_;
    std::vector<DecoderLayer> decoder_;

    // The embeddings, which are the output layer's weights as well.
    Layer output_;
    size_t embeddingRows_ = 0;
    float embeddingFactor_ = 0.0f;      // int8 value to float, times sqrt(width)
    std::vector<float> frequencies_;

    DotRowsFunction dotRows_ = &DotRowsPortable;
};

} // namespace UltraAI::Marian
