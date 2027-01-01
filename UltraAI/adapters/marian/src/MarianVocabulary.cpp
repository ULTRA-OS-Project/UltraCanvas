// UltraAI/adapters/marian/src/MarianVocabulary.cpp
// Version: 0.2.0 - EndsClause
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module

#include "MarianVocabulary.h"

#include "MarianModelFile.h"
#include "MarianUnicode.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <limits>

namespace UltraAI::Marian {

namespace {

// How SentencePiece writes a space inside a piece: U+2581.
constexpr std::string_view kSpace = "\xE2\x96\x81";
constexpr std::string_view kReplacementCharacter = "\xEF\xBF\xBD";
// What SentencePiece takes off the lowest score for an unknown character.
constexpr float kUnknownPenalty = 10.0f;

// The fields of one protobuf message.
class ProtoReader {
public:
    explicit ProtoReader(std::string_view bytes) : bytes_(bytes) {}

    // The next field; false at the end or on damage (then Failed()).
    bool Next() {
        if (at_ >= bytes_.size()) return false;
        uint64_t key = 0;
        if (!Varint(key)) return Fail();
        field = static_cast<uint32_t>(key >> 3);
        number = 0;
        text = {};
        switch (key & 7) {
            case 0: return Varint(number) || Fail();
            case 1: return Take(8) || Fail();
            case 2: {
                uint64_t length = 0;
                return (Varint(length) && Take(length)) || Fail();
            }
            case 5: return Take(4) || Fail();
            default: return Fail();
        }
    }
    bool Failed() const { return failed_; }
    float Float() const {
        float value = 0.0f;
        if (text.size() == sizeof(value)) std::memcpy(&value, text.data(), sizeof(value));
        return value;
    }

    uint32_t field = 0;
    uint64_t number = 0;            // a varint field's value
    std::string_view text;          // any other field's bytes

private:
    bool Fail() { failed_ = true; return false; }
    bool Take(uint64_t count) {
        if (count > bytes_.size() - at_) return false;
        text = bytes_.substr(at_, static_cast<size_t>(count));
        at_ += static_cast<size_t>(count);
        return true;
    }
    bool Varint(uint64_t& value) {
        value = 0;
        for (int shift = 0; shift < 64; shift += 7) {
            if (at_ >= bytes_.size()) return false;
            const uint8_t byte = static_cast<uint8_t>(bytes_[at_++]);
            value |= static_cast<uint64_t>(byte & 0x7F) << shift;
            if (!(byte & 0x80)) return true;
        }
        return false;
    }

    std::string_view bytes_;
    size_t at_ = 0;
    bool failed_ = false;
};

// One cell of the double-array trie, as the Darts-clone library packs it.
bool TrieHasValue(uint32_t cell) { return ((cell >> 8) & 1) != 0; }
uint32_t TrieValue(uint32_t cell) { return cell & 0x7FFFFFFFu; }
uint32_t TrieLabel(uint32_t cell) { return cell & (0x80000000u | 0xFFu); }
uint32_t TrieOffset(uint32_t cell) { return (cell >> 10) << ((cell & (1u << 9)) >> 6); }

} // namespace

bool Vocabulary::Read(const std::string& utf8Path, std::string& error) {
    std::vector<char> bytes;
    if (!ReadFileBytes(utf8Path, bytes)) {
        error = "cannot read " + utf8Path;
        return false;
    }
    if (!Parse(bytes, error)) {
        error = utf8Path + ": " + error;
        return false;
    }
    return true;
}

bool Vocabulary::Parse(const std::vector<char>& bytes, std::string& error) {
    *this = Vocabulary();
    std::fill(std::begin(byteIds_), std::end(byteIds_), -1);
    error = "not a complete SentencePiece vocabulary";

    std::string_view charsMap;
    uint64_t modelType = 1;
    ProtoReader model(std::string_view(bytes.data(), bytes.size()));
    while (model.Next()) {
        if (model.field == 1) {                         // a piece
            Piece piece;
            ProtoReader part(model.text);
            while (part.Next()) {
                if (part.field == 1) piece.text = std::string(part.text);
                else if (part.field == 2) piece.score = part.Float();
                else if (part.field == 3 && part.number >= 1 && part.number <= 6)
                    piece.kind = static_cast<PieceKind>(part.number);
            }
            if (part.Failed()) return false;
            pieces_.push_back(std::move(piece));
        } else if (model.field == 2) {                  // how it was trained
            ProtoReader part(model.text);
            while (part.Next()) {
                if (part.field == 3) modelType = part.number;
            }
            if (part.Failed()) return false;
        } else if (model.field == 3) {                  // the normaliser
            ProtoReader part(model.text);
            while (part.Next()) {
                if (part.field == 2) charsMap = part.text;
                else if (part.field == 3) addPrefixSpace_ = part.number != 0;
                else if (part.field == 4) removeExtraSpaces_ = part.number != 0;
                else if (part.field == 5) escapeSpaces_ = part.number != 0;
            }
            if (part.Failed()) return false;
        }
    }
    if (model.Failed() || pieces_.empty()) return false;
    if (modelType != 1) {
        error = "not a unigram SentencePiece vocabulary, the only kind read";
        return false;
    }

    float lowest = std::numeric_limits<float>::max();
    for (size_t i = 0; i < pieces_.size(); ++i) {
        const Piece& piece = pieces_[i];
        const int32_t id = static_cast<int32_t>(i);
        if (piece.kind == PieceKind::Normal && !piece.text.empty()) {
            idOfText_.emplace(piece.text, id);
            longestPiece_ = std::max(longestPiece_, piece.text.size());
            lowest = std::min(lowest, piece.score);
        } else if (piece.kind == PieceKind::Byte && piece.text.size() == 6) {   // <0x1F>
            byteIds_[std::strtoul(piece.text.substr(3, 2).c_str(), nullptr, 16) & 0xFF] = id;
        } else if (piece.kind == PieceKind::Unknown) {
            unknown_ = id;
        } else if (piece.kind == PieceKind::Control && piece.text == "</s>") {
            endOfSentence_ = id;
        }
    }
    if (unknown_ < 0 || endOfSentence_ < 0 || idOfText_.empty()) {
        error = "the vocabulary has no words, no <unk> or no </s>";
        return false;
    }
    unknownScore_ = lowest - kUnknownPenalty;

    if (!charsMap.empty()) {
        uint32_t trieBytes = 0;
        if (charsMap.size() < sizeof(trieBytes)) return false;
        std::memcpy(&trieBytes, charsMap.data(), sizeof(trieBytes));
        charsMap.remove_prefix(sizeof(trieBytes));
        if (trieBytes > charsMap.size() || trieBytes % sizeof(uint32_t) != 0) return false;
        trie_.resize(trieBytes / sizeof(uint32_t));
        if (trieBytes) std::memcpy(trie_.data(), charsMap.data(), trieBytes);
        replacements_ = std::string(charsMap.substr(trieBytes));
        if (replacements_.empty() || replacements_.back() != '\0') return false;
    }
    error.clear();
    return true;
}

std::string_view Vocabulary::NormaliseStart(std::string_view text, size_t& used) const {
    // The longest run of characters the map replaces.
    size_t longest = 0;
    uint32_t replacement = 0;
    if (!trie_.empty()) {
        uint32_t at = TrieOffset(trie_[0]);
        for (size_t i = 0; i < text.size(); ++i) {
            const uint8_t byte = static_cast<uint8_t>(text[i]);
            at ^= byte;
            if (at >= trie_.size() || TrieLabel(trie_[at]) != byte) break;
            const uint32_t cell = trie_[at];
            at ^= TrieOffset(cell);
            if (at >= trie_.size()) break;
            if (TrieHasValue(cell)) {
                longest = i + 1;
                replacement = TrieValue(trie_[at]);
            }
        }
    }
    if (longest > 0 && replacement < replacements_.size()) {
        used = longest;
        return std::string_view(replacements_.data() + replacement);   // ends in NUL
    }
    used = 0;
    if (DecodeUtf8(text, 0, used) == kInvalidCharacter) return kReplacementCharacter;
    return text.substr(0, used);
}

std::string Vocabulary::Normalise(const std::string& text) const {
    std::string out;
    out.reserve(text.size() + text.size() / 2 + kSpace.size());
    const std::string_view space = escapeSpaces_ ? kSpace : std::string_view(" ");
    if (addPrefixSpace_) out += space;

    // Spaces at the start go, and a run of them counts as one.
    bool afterSpace = removeExtraSpaces_;
    std::string_view rest(text);
    while (!rest.empty()) {
        size_t used = 0;
        std::string_view part = NormaliseStart(rest, used);
        rest.remove_prefix(used);
        while (afterSpace && !part.empty() && part.front() == ' ') part.remove_prefix(1);
        if (part.empty()) continue;
        for (char c : part) {
            if (c == ' ') out += space; else out += c;
        }
        afterSpace = removeExtraSpaces_ && part.back() == ' ';
    }
    if (removeExtraSpaces_) {
        while (out.size() >= space.size() &&
               std::string_view(out).substr(out.size() - space.size()) == space) {
            out.resize(out.size() - space.size());
        }
    }
    return out;
}

std::vector<int32_t> Vocabulary::Encode(const std::string& text) const {
    const std::string normal = Normalise(text);
    const std::string_view view(normal);

    // The best way to reach every byte position: Viterbi.
    struct Step {
        float score = 0.0f;
        size_t from = std::string::npos;
        int32_t id = -1;
    };
    std::vector<Step> best(normal.size() + 1);
    best[0].from = 0;
    for (size_t at = 0; at < normal.size();) {
        size_t characterBytes = 0;
        DecodeUtf8(view, at, characterBytes);
        const float scoreHere = best[at].score;
        bool characterKnown = false;
        const size_t longest = std::min(longestPiece_, normal.size() - at);
        for (size_t length = 1; length <= longest; ++length) {
            const auto it = idOfText_.find(view.substr(at, length));
            if (it == idOfText_.end()) continue;
            const float score = scoreHere + pieces_[static_cast<size_t>(it->second)].score;
            Step& step = best[at + length];
            if (step.from == std::string::npos || score > step.score) {
                step = {score, at, it->second};
            }
            if (length == characterBytes) characterKnown = true;
        }
        if (!characterKnown) {
            const float score = scoreHere + unknownScore_;
            Step& step = best[at + characterBytes];
            if (step.from == std::string::npos || score > step.score) {
                step = {score, at, unknown_};
            }
        }
        at += characterBytes;
    }

    std::vector<int32_t> ids;
    for (size_t end = normal.size(); end > 0;) {
        const Step& step = best[end];
        if (step.id != unknown_) {
            ids.push_back(step.id);
        } else {
            // The bytes of an unknown character, when the vocabulary has
            // pieces for them; else one "unknown" for a run.
            for (size_t i = end; i > step.from; --i) {
                const int32_t byteId = byteIds_[static_cast<uint8_t>(normal[i - 1])];
                if (byteId >= 0) ids.push_back(byteId);
                else if (ids.empty() || ids.back() != unknown_) ids.push_back(unknown_);
            }
        }
        end = step.from;
    }
    std::reverse(ids.begin(), ids.end());
    return ids;
}

std::string Vocabulary::Decode(const std::vector<int32_t>& ids) const {
    std::string raw;
    for (int32_t id : ids) {
        if (!IsText(id)) continue;
        const Piece& piece = pieces_[static_cast<size_t>(id)];
        if (piece.kind == PieceKind::Byte) {
            raw += static_cast<char>(std::strtoul(piece.text.substr(3, 2).c_str(), nullptr, 16));
        } else {
            raw += piece.text;
        }
    }
    // Spaces back from their escape, bytes that form no character dropped.
    std::string out;
    out.reserve(raw.size());
    for (size_t at = 0; at < raw.size();) {
        size_t used = 0;
        const char32_t c = DecodeUtf8(raw, at, used);
        if (std::string_view(raw).substr(at, used) == kSpace) {
            if (!out.empty()) out += ' ';
        } else if (c != kInvalidCharacter) {
            out.append(raw, at, used);
        }
        at += used;
    }
    return out;
}

bool Vocabulary::StartsWord(int32_t id) const {
    return id >= 0 && static_cast<size_t>(id) < pieces_.size() &&
           std::string_view(pieces_[static_cast<size_t>(id)].text).substr(0, kSpace.size()) == kSpace;
}

bool Vocabulary::EndsClause(int32_t id) const {
    if (id < 0 || static_cast<size_t>(id) >= pieces_.size()) return false;
    const std::string_view text = pieces_[static_cast<size_t>(id)].text;
    for (const std::string_view mark : {"\u3001", "\uFF0C", "\uFF1B", ","})
        if (text.size() >= mark.size() && text.substr(text.size() - mark.size()) == mark) return true;
    return false;
}

bool Vocabulary::IsText(int32_t id) const {
    if (id < 0 || static_cast<size_t>(id) >= pieces_.size()) return false;
    const PieceKind kind = pieces_[static_cast<size_t>(id)].kind;
    return kind == PieceKind::Normal || kind == PieceKind::Byte;
}

} // namespace UltraAI::Marian
