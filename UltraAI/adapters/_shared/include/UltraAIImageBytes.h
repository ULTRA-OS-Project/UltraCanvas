// UltraAI/adapters/_shared/include/UltraAIImageBytes.h
// What an image adapter needs of an encoded picture without decoding it: its
// kind, its size, and the note that AI made it.
//
// The note is the one the press and the web agreed on: an XMP packet with the
// IPTC "digital source type" (trainedAlgorithmicMedia), which picture
// programs, search engines and platforms read. It names the program and the
// model, never the prompt or a file of this computer. Cameras' and editors'
// own metadata is untouched; a program that decodes the picture and writes it
// anew drops the note like any other.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace UltraAI {

// "image/png", "image/jpeg", "image/webp", "image/gif" or "image/bmp" from
// the first bytes; "" for anything else.
std::string ImageMimeOf(const std::vector<uint8_t>& bytes);

// Width and height of a PNG or a JPEG, from its header. False for another
// kind or a damaged file.
bool ImageSizeOf(const std::vector<uint8_t>& bytes, int32_t& outWidth, int32_t& outHeight);

// How much of a picture is AI's.
enum class AIPictureOrigin {
    Made,           // all of it, from a description
    Changed         // a picture somebody gave, changed by a model
};

// Put the note into a PNG or a JPEG. `madeWith` is shown as the program the
// picture was made with ("UltraAI, FLUX.2 klein 4B"). False, and the bytes
// untouched, for another kind or a damaged file.
bool MarkAsMadeByAI(std::vector<uint8_t>& bytes, AIPictureOrigin origin, const std::string& madeWith);

} // namespace UltraAI
