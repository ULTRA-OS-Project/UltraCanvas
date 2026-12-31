// UltraAI/adapters/marian/src/MarianNetwork.cpp
// Version: 0.3.0 - a matrix of embeddings for each language
// Version: 0.2.0 - the older of Mozilla's two shapes too
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "MarianNetwork.h"

#include "MarianModelFile.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace UltraAI::Marian {

namespace {

constexpr float kForbidden = -std::numeric_limits<float>::infinity();
constexpr float kNormalisationEpsilon = 1e-9f;

float FloatAt(const char* data) {
    float value = 0.0f;
    std::memcpy(&value, data, sizeof(value));
    return value;
}

// Collects what is wrong with a model while its tensors are taken over, so
// Build() reads as the list of what a model has.
class Loader {
public:
    explicit Loader(const ModelFile& file) : file_(file) {}

    const std::string& Problem() const { return problem_; }
    bool Ok() const { return problem_.empty(); }
    void Fail(const std::string& why) { if (Ok()) problem_ = why; }

    const Tensor* Matrix(const std::string& name, size_t rows, size_t columns, Tensor::Kind kind) {
        const Tensor* t = file_.Find(name);
        if (!t) { Fail("the model has no " + name); return nullptr; }
        if (t->kind != kind || t->rows != rows || t->columns != columns) {
            Fail(name + " has an unexpected type or shape");
            return nullptr;
        }
        return t;
    }

    std::vector<float> Row(const std::string& name, size_t columns) {
        std::vector<float> values(columns, 0.0f);
        if (const Tensor* t = Matrix(name, 1, columns, Tensor::Kind::Float32)) {
            std::memcpy(values.data(), t->data, columns * sizeof(float));
        }
        return values;
    }

    // A scale the quantisation divides by: a positive, finite number.
    float Scale(const std::string& name, const char* at) {
        const float value = FloatAt(at);
        if (std::isfinite(value) && value > 0.0f) return value;
        Fail(name + " has no usable quantisation scale");
        return 1.0f;
    }

private:
    const ModelFile& file_;
    std::string problem_;
};

float Dot(const float* a, const float* b, size_t length) {
    // Eight sums side by side, which the compiler turns into vector code; one
    // sum it may not, as float addition has an order.
    float sums[8] = {};
    size_t i = 0;
    for (; i + 8 <= length; i += 8) {
        for (size_t k = 0; k < 8; ++k) sums[k] += a[i + k] * b[i + k];
    }
    float total = 0.0f;
    for (float s : sums) total += s;
    for (; i < length; ++i) total += a[i] * b[i];
    return total;
}

void SoftMax(float* values, size_t count) {
    const float highest = *std::max_element(values, values + count);
    float sum = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        values[i] = std::exp(values[i] - highest);
        sum += values[i];
    }
    for (size_t i = 0; i < count; ++i) values[i] /= sum;
}

} // namespace

bool Network::Build(const ModelFile& file, std::string& error) {
    dotRows_ = FastestDotRows();
    Loader load(file);

    // What the engine assumes of the network, checked in its configuration.
    const struct { const char* key; const char* value; } expected[] = {
        {"type", "transformer"},
        {"dec-cell", "ssru"},
        {"transformer-decoder-autoreg", "rnn"},
        {"transformer-preprocess", ""},
        {"transformer-postprocess", "dan"},
        {"transformer-postprocess-top", ""},
        {"transformer-ffn-activation", "relu"},
        {"transformer-ffn-depth", "2"},
        {"transformer-tied-layers", "[]"},
        {"transformer-train-position-embeddings", "false"},
        {"transformer-no-projection", "false"},
        {"transformer-rnn-projection", "false"},
    };
    for (const auto& e : expected) {
        const std::string value = file.ConfigValue(e.key);
        // Older ones say nothing of what they could not have had yet.
        const bool notSaid = value.empty() && std::string(e.value) == "false";
        if (value != e.value && !notSaid) {
            error = std::string("the engine does not support a model with ") + e.key + ": " + value;
            return false;
        }
    }
    // One vocabulary for both languages and one matrix for its pieces; or, where
    // the writing has little in common, one for each.
    const bool shared = file.ConfigValue("tied-embeddings-all") == "true";
    if (!shared && file.ConfigValue("tied-embeddings") != "true") {
        error = "the engine does not support a model with an output layer of its own";
        return false;
    }
    const auto number = [&](const char* key, long highest) -> size_t {
        const long value = std::strtol(file.ConfigValue(key).c_str(), nullptr, 10);
        if (value < 1 || value > highest) load.Fail(std::string("the model's ") + key + " is not usable");
        return load.Ok() ? static_cast<size_t>(value) : 1;
    };
    width_ = number("dim-emb", 8192);
    heads_ = number("transformer-heads", 256);
    const size_t wide = number("transformer-dim-ffn", 65536);
    const size_t encoderDepth = number("enc-depth", 64);
    const size_t decoderDepth = number("dec-depth", 64);
    if (load.Ok() && (width_ % heads_ != 0 || width_ % 2 != 0 || width_ < 4)) {
        load.Fail("the model's width does not divide by its attention heads");
    }
    if (!load.Ok()) { error = load.Problem(); return false; }

    const auto layer = [&](const std::string& weights, const std::string& bias,
                           size_t inputs, size_t outputs) {
        Layer l;
        l.inputs = inputs;
        l.outputs = outputs;
        const Tensor* t = load.Matrix(weights, inputs, outputs, Tensor::Kind::Int8);
        const Tensor* scale = load.Matrix(weights + "_QuantMultA", 1, 1, Tensor::Kind::Float32);
        if (!t || !scale) return l;
        // Marian names the shape inputs x outputs but stores its 8-bit
        // matrices transposed: one output's weights after another's.
        const int8_t* from = reinterpret_cast<const int8_t*>(t->data);
        l.weights.assign(from, from + inputs * outputs);
        l.inputScale = load.Scale(weights, scale->data);
        l.outputScale = 1.0f / (l.inputScale * load.Scale(weights, t->data + inputs * outputs));
        if (!bias.empty()) l.bias = load.Row(bias, outputs);
        return l;
    };
    const auto normalisation = [&](const std::string& prefix) {
        return Normalisation{load.Row(prefix + "_ln_scale", width_), load.Row(prefix + "_ln_bias", width_)};
    };
    const auto attention = [&](const std::string& p) {
        Attention a;
        a.query = layer(p + "_Wq", p + "_bq", width_, width_);
        a.key = layer(p + "_Wk", p + "_bk", width_, width_);
        a.value = layer(p + "_Wv", p + "_bv", width_, width_);
        a.output = layer(p + "_Wo", p + "_bo", width_, width_);
        a.normalisation = normalisation(p + "_Wo");
        return a;
    };
    const auto feedForward = [&](const std::string& p) {
        FeedForward f;
        f.widen = layer(p + "_W1", p + "_b1", width_, wide);
        f.narrow = layer(p + "_W2", p + "_b2", wide, width_);
        f.normalisation = normalisation(p + "_ffn");
        return f;
    };

    encoder_.clear();
    for (size_t i = 1; i <= encoderDepth && load.Ok(); ++i) {
        const std::string p = "encoder_l" + std::to_string(i);
        encoder_.push_back({attention(p + "_self"), feedForward(p + "_ffn")});
    }
    decoder_.clear();
    for (size_t i = 1; i <= decoderDepth && load.Ok(); ++i) {
        const std::string p = "decoder_l" + std::to_string(i);
        DecoderLayer d;
        d.input = layer(p + "_rnn_W", "", width_, width_);
        d.forget = layer(p + "_rnn_Wf", p + "_rnn_bf", width_, width_);
        d.normalisation = normalisation(p + "_rnn_ffn");
        d.attention = attention(p + "_context");
        d.feedForward = feedForward(p + "_ffn");
        decoder_.push_back(std::move(d));
    }

    // The target's embeddings are the output layer too; a row per piece is
    // already that layer's order. Its input scale in that role is stored as
    // "none_QuantMultA", the name Marian gives a transposed matrix, or, with a
    // matrix for each language, under the matrix's name and in 8 bits itself.
    const auto embeddings = [&](const char* name) {
        const Tensor* t = file.Find(name);
        if (t && t->kind == Tensor::Kind::Int8 && t->columns == width_ && t->rows > 0) return t;
        load.Fail(std::string("the model has no ") + name + " of its width");
        return static_cast<const Tensor*>(nullptr);
    };
    const auto factor = [&](const char* name, const Tensor& t) {
        return std::sqrt(static_cast<float>(width_)) / load.Scale(name, t.data + t.rows * width_);
    };
    const char* targetName = shared ? "Wemb" : "decoder_Wemb";
    const Tensor* target = embeddings(targetName);
    const Tensor* source = shared ? nullptr : embeddings("encoder_Wemb");
    const Tensor* inputScale = shared ? load.Matrix("none_QuantMultA", 1, 1, Tensor::Kind::Float32)
                                      : load.Matrix("decoder_Wemb_QuantMultA", 1, 1, Tensor::Kind::Int8);
    if (load.Ok()) {
        output_.inputs = width_;
        output_.outputs = target->rows;
        output_.weights.resize(target->rows * width_);
        std::memcpy(output_.weights.data(), target->data, output_.weights.size());
        output_.inputScale = shared ? load.Scale("none_QuantMultA", inputScale->data)
                                    : static_cast<float>(static_cast<int8_t>(inputScale->data[0])) /
                                          load.Scale("decoder_Wemb_QuantMultA", inputScale->data + 1);
        if (!(output_.inputScale > 0.0f)) load.Fail("the output layer has no usable quantisation scale");
        output_.outputScale = 1.0f / (output_.inputScale * load.Scale(targetName, target->data + target->rows * width_));
        output_.bias = load.Row("decoder_ff_logit_out_b", target->rows);
        targetFactor_ = sourceFactor_ = factor(targetName, *target);
        source_.clear();
        if (source) {
            source_.resize(source->rows * width_);
            std::memcpy(source_.data(), source->data, source_.size());
            sourceFactor_ = factor("encoder_Wemb", *source);
        }
    }

    // Positions are told apart by sine and cosine waves, from one of length
    // 2 pi to one 10000 times as long.
    frequencies_.resize(width_ / 2);
    const float step = std::log(10000.0f) / static_cast<float>(frequencies_.size() - 1);
    for (size_t i = 0; i < frequencies_.size(); ++i) {
        frequencies_[i] = std::exp(static_cast<float>(i) * -step);
    }

    error = load.Problem();
    return load.Ok();
}

void Network::ForbidPieces(const std::vector<int32_t>& ids) {
    for (int32_t id : ids) {
        if (id >= 0 && static_cast<size_t>(id) < output_.bias.size()) {
            output_.bias[static_cast<size_t>(id)] = kForbidden;
        }
    }
}

void Network::Apply(const Layer& layer, const float* in, size_t rows, float* out) const {
    std::vector<int8_t> rounded(layer.inputs);
    std::vector<int32_t> sums(layer.outputs);
    for (size_t r = 0; r < rows; ++r, in += layer.inputs, out += layer.outputs) {
        for (size_t i = 0; i < layer.inputs; ++i) {
            const float value = std::clamp(in[i] * layer.inputScale, -127.0f, 127.0f);
            rounded[i] = static_cast<int8_t>(std::lrint(value));
        }
        dotRows_(rounded.data(), layer.weights.data(), layer.inputs, layer.outputs, sums.data());
        for (size_t o = 0; o < layer.outputs; ++o) {
            out[o] = static_cast<float>(sums[o]) * layer.outputScale;
        }
        for (size_t o = 0; o < layer.bias.size(); ++o) out[o] += layer.bias[o];
    }
}

void Network::AddAndNormalise(const Normalisation& n, const float* added, size_t rows, float* x) const {
    for (size_t r = 0; r < rows; ++r, x += width_, added += width_) {
        float mean = 0.0f;
        for (size_t i = 0; i < width_; ++i) {
            x[i] += added[i];
            mean += x[i];
        }
        mean /= static_cast<float>(width_);
        float variance = 0.0f;
        for (size_t i = 0; i < width_; ++i) variance += (x[i] - mean) * (x[i] - mean);
        const float inverse = 1.0f / std::sqrt(variance / static_cast<float>(width_) + kNormalisationEpsilon);
        for (size_t i = 0; i < width_; ++i) x[i] = (x[i] - mean) * inverse * n.scale[i] + n.bias[i];
    }
}

void Network::Attend(const Attention& a, const float* keys, const float* values, size_t length,
                     const float* in, size_t rows, float* out) const {
    const size_t headWidth = width_ / heads_;
    const float scale = 1.0f / std::sqrt(static_cast<float>(headWidth));
    std::vector<float> queries(rows * width_);
    std::vector<float> mixed(rows * width_, 0.0f);
    std::vector<float> weights(length);
    Apply(a.query, in, rows, queries.data());
    for (size_t r = 0; r < rows; ++r) {
        for (size_t h = 0; h < heads_; ++h) {
            const size_t from = h * headWidth;
            const float* query = queries.data() + r * width_ + from;
            float* target = mixed.data() + r * width_ + from;
            for (size_t k = 0; k < length; ++k) {
                weights[k] = Dot(query, keys + k * width_ + from, headWidth) * scale;
            }
            SoftMax(weights.data(), length);
            for (size_t k = 0; k < length; ++k) {
                const float* value = values + k * width_ + from;
                for (size_t i = 0; i < headWidth; ++i) target[i] += weights[k] * value[i];
            }
        }
    }
    Apply(a.output, mixed.data(), rows, out);
}

void Network::ApplyFeedForward(const FeedForward& f, size_t rows, float* x) const {
    std::vector<float> wide(rows * f.widen.outputs);
    std::vector<float> narrow(rows * width_);
    Apply(f.widen, x, rows, wide.data());
    for (float& v : wide) v = std::max(v, 0.0f);
    Apply(f.narrow, wide.data(), rows, narrow.data());
    AddAndNormalise(f.normalisation, narrow.data(), rows, x);
}

// The embedding of a piece at a position; id < 0 is the empty start of a
// translation, which has a position only.
void Network::Embed(const std::vector<int8_t>& matrix, float factor, int32_t id, size_t position, float* out) const {
    const size_t half = width_ / 2;
    for (size_t i = 0; i < half; ++i) {
        const float angle = static_cast<float>(position) * frequencies_[i];
        out[i] = std::sin(angle);
        out[half + i] = std::cos(angle);
    }
    if (id < 0) return;
    const int8_t* row = matrix.data() + static_cast<size_t>(id) * width_;
    for (size_t i = 0; i < width_; ++i) out[i] += static_cast<float>(row[i]) * factor;
}

Network::Output Network::Translate(const std::vector<int32_t>& source, int32_t endOfSentence,
                                   size_t maximumLength) const {
    Output result;
    const size_t length = source.size();
    if (length == 0) return result;
    for (int32_t id : source) {
        if (id < 0 || static_cast<size_t>(id) >= SourceSize()) return result;
    }

    // Read the sentence.
    std::vector<float> x(length * width_), keys(x.size()), values(x.size()), added(x.size());
    const std::vector<int8_t>& read = source_.empty() ? output_.weights : source_;
    for (size_t i = 0; i < length; ++i) Embed(read, sourceFactor_, source[i], i, x.data() + i * width_);
    for (const EncoderLayer& layer : encoder_) {
        Apply(layer.attention.key, x.data(), length, keys.data());
        Apply(layer.attention.value, x.data(), length, values.data());
        Attend(layer.attention, keys.data(), values.data(), length, x.data(), length, added.data());
        AddAndNormalise(layer.attention.normalisation, added.data(), length, x.data());
        ApplyFeedForward(layer.feedForward, length, x.data());
    }

    // What the decoder looks up in it, which stays the same for every piece.
    struct State {
        std::vector<float> keys, values, cell;
    };
    std::vector<State> states(decoder_.size());
    for (size_t i = 0; i < decoder_.size(); ++i) {
        states[i].keys.resize(x.size());
        states[i].values.resize(x.size());
        states[i].cell.assign(width_, 0.0f);
        Apply(decoder_[i].attention.key, x.data(), length, states[i].keys.data());
        Apply(decoder_[i].attention.value, x.data(), length, states[i].values.data());
    }

    // Write the translation.
    std::vector<float> y(width_), input(width_), forget(width_), logits(TargetSize());
    int32_t previous = -1;
    double logProbability = 0.0;
    size_t written = 0;
    result.cutOff = true;
    for (; written < maximumLength; ++written) {
        Embed(output_.weights, targetFactor_, previous, written, y.data());
        for (size_t i = 0; i < decoder_.size(); ++i) {
            const DecoderLayer& layer = decoder_[i];
            Apply(layer.input, y.data(), 1, input.data());
            Apply(layer.forget, y.data(), 1, forget.data());
            float* cell = states[i].cell.data();
            for (size_t k = 0; k < width_; ++k) {
                const float keep = 1.0f / (1.0f + std::exp(-forget[k]));
                cell[k] = keep * cell[k] + (1.0f - keep) * input[k];
                input[k] = std::max(cell[k], 0.0f);
            }
            AddAndNormalise(layer.normalisation, input.data(), 1, y.data());
            Attend(layer.attention, states[i].keys.data(), states[i].values.data(), length,
                   y.data(), 1, input.data());
            AddAndNormalise(layer.attention.normalisation, input.data(), 1, y.data());
            ApplyFeedForward(layer.feedForward, 1, y.data());
        }
        Apply(output_, y.data(), 1, logits.data());

        const auto best = std::max_element(logits.begin(), logits.end());
        // How sure that was: its share of all pieces. One 20 below the best
        // is two billionths of it and left out.
        double sum = 0.0;
        for (float l : logits) {
            if (l > *best - 20.0f) sum += std::exp(static_cast<double>(l - *best));
        }
        logProbability -= std::log(sum);

        previous = static_cast<int32_t>(best - logits.begin());
        if (previous == endOfSentence) {
            result.cutOff = false;
            ++written;
            break;
        }
        result.ids.push_back(previous);
    }
    if (written > 0) result.averageLogProbability = logProbability / static_cast<double>(written);
    return result;
}

} // namespace UltraAI::Marian
