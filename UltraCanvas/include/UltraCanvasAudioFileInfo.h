// UltraCanvas/include/UltraCanvasAudioFileInfo.h
// The facts of a sound file - its format and codec, length, sample rate,
// channels, bit depth and bit rate - and its tags (title, artist, album,
// track, year, genre, cover art ...), read from the file's own headers
// without a decoder and without starting playback. The audio twin of
// UltraCanvasVideoFileInfo.h, for the media viewer's Details panel and info
// bar.
//
// Read:
//   MP3        ID3v2.2 / 2.3 / 2.4 and ID3v1 tags; the first frame's header,
//              the Xing / Info / VBRI header for a VBR file's length and the
//              LAME encoder tag
//   AAC (ADTS) the frame headers (profile, rate, channels, length)
//   FLAC       STREAMINFO, Vorbis comments, the picture block
//   Ogg        Vorbis, Opus and FLAC streams: their identification and
//              comment headers, the length from the last page
//   WAVE       fmt (PCM, float, A-law, mu-law, extensible ...), the RIFF INFO
//              list and an embedded ID3 chunk; RF64 / BW64 too
//   AIFF/AIFC  COMM, the NAME / AUTH / (c) / ANNO chunks, an ID3 chunk
//   MPEG-4     (M4A, M4B, AAC in MP4) through ReadVideoFileInfo, plus the
//              iTunes item list (ilst) for the tags and the cover
//   Matroska   (MKA) through ReadVideoFileInfo
//   ASF        (WMA) file and stream properties, the content description and
//              the extended content description (WM/AlbumTitle ...)
// Any other file returns false. The reader is bounded - headers and tags
// only, never sample data except the ADTS frame headers it counts - and a
// damaged or truncated file yields whatever was readable.
//
// Version: 1.0.0
// Last Modified: 2026-12-02
// Author: UltraCanvas Framework
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace UltraCanvas {

// One file's facts. A number the file does not state is 0, a text it does
// not state is empty - say nothing rather than guess.
struct AudioFileInfo {
    // ----- the sound -----
    std::string format;            // "MP3", "FLAC", "WAVE", "Ogg", "AIFF", "MPEG-4", "Matroska", "ASF", "AAC (ADTS)"
    std::string codec;             // "MPEG-1 Layer III", "FLAC", "Vorbis", "Opus", "PCM", "AAC LC", "WMA 2" ...
    double  duration      = 0.0;   // seconds
    int     sampleRate    = 0;     // Hz
    int     channels      = 0;
    std::string channelMode;       // MP3: "Joint stereo", "Dual channel" ... (empty otherwise)
    int     bitsPerSample = 0;     // lossless and PCM-like formats only
    int64_t bitRate       = 0;     // bits per second, the average over the file
    bool    variableBitRate = false;   // an MP3 with a Xing / VBRI header
    std::string encoder;           // "LAME 3.100", "reference libFLAC 1.4.3", "Lavf60.16.100" ...

    // ----- the tags -----
    // As a person reads them, in a fixed order - Title, Artist, Album, Album
    // artist, Track ("3 of 12"), Disc, Date, Genre, Composer, ... Comment -
    // then any other tag the file carries under its own name. Empty when the
    // file has none.
    std::vector<std::pair<std::string, std::string>> tags;
    std::string tagFormat;         // "ID3v2.3", "ID3v2.4 + ID3v1", "Vorbis comments", "RIFF INFO", "iTunes", "ASF"
    // An embedded picture (the cover): its type ("JPEG", "PNG") and size in
    // bytes; empty / 0 when there is none.
    std::string coverArtType;
    uint64_t coverArtBytes = 0;
    int coverArtWidth = 0, coverArtHeight = 0;   // when the file states them (FLAC, Vorbis)

    // The value of the tag named `label` ("Title", "Artist"), or "".
    std::string Tag(const std::string& label) const;
};

// Reads `utf8Path`'s headers into `out` (reset first). True when the file is
// one of the formats above and was recognised as such; false for any other
// file or one that cannot be opened.
bool ReadAudioFileInfo(const std::string& utf8Path, AudioFileInfo& out);

// The ID3v1 genre `index` names ("Blues", "Classic Rock" ... the Winamp
// extensions up to 191); empty when there is no such genre.
std::string Id3GenreName(int index);

} // namespace UltraCanvas
