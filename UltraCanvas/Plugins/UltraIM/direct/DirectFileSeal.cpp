// Plugins/UltraIM/direct/DirectFileSeal.cpp
// ChatCube Direct - a large file encrypted from the disk to the disk
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework

#include "DirectFileSeal.h"

#include "UltraCanvasPathUtf8.h"

#include <cstdio>
#include <filesystem>
#include <system_error>
#include <vector>

namespace UltraIMDirect {

namespace {

constexpr size_t kTagBytes = 16;
constexpr size_t kNonceBytes = 24;

// Closed on every way out; Close says whether all of it was written.
class FileOnDisk {
public:
    FileOnDisk(const std::string& path, const char* mode) : file_(UltraCanvas::OpenFileUtf8(path, mode)) {}
    ~FileOnDisk() { Close(); }
    FileOnDisk(const FileOnDisk&) = delete;
    FileOnDisk& operator=(const FileOnDisk&) = delete;

    explicit operator bool() const { return file_ != nullptr; }
    bool Failed() const { return !file_ || std::ferror(file_) != 0; }
    size_t Read(std::vector<uint8_t>& into) { return std::fread(into.data(), 1, into.size(), file_); }
    bool Write(const uint8_t* data, size_t size) { return size == 0 || std::fwrite(data, 1, size, file_) == size; }
    bool Close() {
        if (!file_) return true;
        const bool ok = std::fclose(file_) == 0;
        file_ = nullptr;
        return ok;
    }

private:
    std::FILE* file_;
};

void Remove(const std::string& path) {
    std::error_code ec;
    std::filesystem::remove(UltraCanvas::PathFromUtf8(path), ec);
}

// The segment's place, and whether it ends the file.
std::vector<uint8_t> NonceOf(uint64_t number, bool last) {
    std::vector<uint8_t> nonce(kNonceBytes, 0);
    for (int i = 0; i < 8; ++i) nonce[static_cast<size_t>(i)] = static_cast<uint8_t>(number >> (56 - 8 * i));
    nonce[8] = last ? 1 : 0;
    return nonce;
}

// Reads `from` a segment ahead, so that each is known to be the last or not
// when its turn comes; `each` seals or opens it, and writes. Every file has a
// last segment - an empty file one of nothing.
FileSealOutcome InSegments(FileOnDisk& from, size_t segmentBytes,
                           const std::function<FileSealOutcome(const std::vector<uint8_t>& segment, size_t size,
                                                               uint64_t number, bool last)>& each) {
    std::vector<uint8_t> now(segmentBytes), next(segmentBytes);
    size_t size = from.Read(now);
    for (uint64_t number = 0;; ++number) {
        const size_t following = size == segmentBytes ? from.Read(next) : 0;
        if (from.Failed()) return FileSealOutcome::CannotRead;
        const FileSealOutcome outcome = each(now, size, number, following == 0);
        if (outcome != FileSealOutcome::Done || following == 0) return outcome;
        now.swap(next);
        size = following;
    }
}

} // namespace

int64_t SealedFileSize(int64_t fileBytes) {
    if (fileBytes < 0) return 0;
    const int64_t segments = fileBytes == 0 ? 1 : (fileBytes + kSealSegmentBytes - 1) / kSealSegmentBytes;
    return fileBytes + segments * static_cast<int64_t>(kTagBytes);
}

FileSealOutcome SealFile(const std::string& fromPath, const std::string& toPath, UltraCryptSecureBuffer& key,
                         int64_t& fileBytes, const std::function<bool(int64_t done)>& onBytes) {
    fileBytes = 0;
    key = UltraCryptSecureBuffer();
    FileOnDisk from(fromPath, "rb");
    if (!from) return FileSealOutcome::CannotRead;
    UltraCryptSecureBuffer fresh;
    if (!UltraCrypt_RandomSecureBuffer(kFileKeyBytes, fresh)) return FileSealOutcome::CannotRead;
    FileOnDisk to(toPath, "wb");
    if (!to) return FileSealOutcome::CannotWrite;

    std::vector<uint8_t> sealed;
    FileSealOutcome outcome = InSegments(
        from, static_cast<size_t>(kSealSegmentBytes),
        [&](const std::vector<uint8_t>& segment, size_t size, uint64_t number, bool last) {
            UltraCryptAeadParams params;
            params.nonce = NonceOf(number, last);
            if (!UltraCrypt_AeadSeal(fresh, params, segment.data(), size, sealed)) return FileSealOutcome::CannotRead;
            if (!to.Write(sealed.data(), sealed.size())) return FileSealOutcome::CannotWrite;
            fileBytes += static_cast<int64_t>(size);
            return onBytes && !onBytes(fileBytes) ? FileSealOutcome::Stopped : FileSealOutcome::Done;
        });
    if (!to.Close() && outcome == FileSealOutcome::Done) outcome = FileSealOutcome::CannotWrite;
    if (outcome == FileSealOutcome::Done) key = std::move(fresh);
    else Remove(toPath);
    return outcome;
}

FileSealOutcome OpenSealedFile(const std::string& fromPath, const std::string& toPath,
                               const UltraCryptSecureBuffer& key, int64_t& fileBytes,
                               const std::function<bool(int64_t done)>& onBytes) {
    fileBytes = 0;
    if (key.GetSize() != kFileKeyBytes) return FileSealOutcome::NotIt;
    FileOnDisk from(fromPath, "rb");
    if (!from) return FileSealOutcome::CannotRead;
    // Written beside its place and named once all of it has opened: a file
    // at `toPath` is a whole one, whatever stops the program meanwhile.
    const std::string opening = toPath + ".opening";
    FileOnDisk to(opening, "wb");
    if (!to) return FileSealOutcome::CannotWrite;

    UltraCryptSecureBuffer plain;
    FileSealOutcome outcome = InSegments(
        from, static_cast<size_t>(kSealSegmentBytes) + kTagBytes,
        [&](const std::vector<uint8_t>& segment, size_t size, uint64_t number, bool last) {
            UltraCryptAeadParams params;
            params.nonce = NonceOf(number, last);
            if (!UltraCrypt_AeadOpen(key, params, segment.data(), size, plain)) return FileSealOutcome::NotIt;
            if (!to.Write(plain.Data(), plain.GetSize())) return FileSealOutcome::CannotWrite;
            fileBytes += static_cast<int64_t>(plain.GetSize());
            return onBytes && !onBytes(fileBytes) ? FileSealOutcome::Stopped : FileSealOutcome::Done;
        });
    if (!to.Close() && outcome == FileSealOutcome::Done) outcome = FileSealOutcome::CannotWrite;
    if (outcome == FileSealOutcome::Done) {
        std::error_code ec;
        std::filesystem::rename(UltraCanvas::PathFromUtf8(opening), UltraCanvas::PathFromUtf8(toPath), ec);
        if (ec) outcome = FileSealOutcome::CannotWrite;
    }
    if (outcome != FileSealOutcome::Done) Remove(opening);
    return outcome;
}

} // namespace UltraIMDirect
