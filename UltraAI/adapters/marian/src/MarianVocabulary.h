// UltraAI/adapters/marian/src/MarianVocabulary.h
// A SentencePiece vocabulary (.spm, a protobuf): text to the numbers a model
// reads, and back. Reads the "unigram" kind, which the Bergamot / Firefox
// models use: the text is normalised with the character map the file carries,
// then split into the pieces whose scores add up highest.
//
// The pieces a vocabulary marks as user-defined ("__source__", "__start__")
// are signals for the model, not words: text that contains them is read as
// ordinary letters, and a translation never prints them.
// Version: 0.2.0 - EndsClause
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace UltraAI::Marian {

class Vocabulary {
public:
    bool Read(const std::string& utf8Path, std::string& error);
    bool Parse(const std::vector<char>& bytes, std::string& error);

    // Without the end-of-sentence number.
    std::vector<int32_t> Encode(const std::string& text) const;
    std::string Decode(const std::vector<int32_t>& ids) const;

    size_t Size() const { return pieces_.size(); }
    int32_t EndOfSentence() const { return endOfSentence_; }

    // The piece starts a word (its text begins with a space).
    bool StartsWord(int32_t id) const;

    // The piece ends in a Chinese or Japanese comma, or is one.
    bool EndsClause(int32_t id) const;

    // The piece may appear in a translation: not a signal, not "unknown".
    bool IsText(int32_t id) const;

private:
    enum class PieceKind : uint8_t { Normal = 1, Unknown, Control, UserDefined, Unused, Byte };
    struct Piece {
        std::string text;
        float score = 0.0f;
        PieceKind kind = PieceKind::Normal;
    };
    // Lets the map be searched with a piece of the text, without a copy.
    struct TextHash {
        using is_transparent = void;
        size_t operator()(std::string_view s) const { return std::hash<std::string_view>{}(s); }
    };

    std::string Normalise(const std::string& text) const;
    // The replacement for the characters at the start of `text`, and how many
    // bytes of it they are.
    std::string_view NormaliseStart(std::string_view text, size_t& used) const;

    std::vector<Piece> pieces_;
    std::unordered_map<std::string, int32_t, TextHash, std::equal_to<>> idOfText_;
    int32_t byteIds_[256];
    size_t longestPiece_ = 0;
    int32_t unknown_ = -1;
    int32_t endOfSentence_ = -1;
    float unknownScore_ = 0.0f;

    // The character map: a double-array trie and the texts it points to.
    std::vector<uint32_t> trie_;
    std::string replacements_;
    bool addPrefixSpace_ = true;
    bool removeExtraSpaces_ = true;
    bool escapeSpaces_ = true;
};

} // namespace UltraAI::Marian
