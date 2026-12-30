// UltraCloud/include/UltraCloud/UltraCloudAwsSignature.h
// AWS Signature Version 4, the way a request to an S3 API says who sends it:
// in the request's headers (AwsSignRequest), or in the URL itself, for a link
// that works on its own until it expires (AwsPresignUrl). The secret key
// never travels; what does is an HMAC over the request made with it.
// https://docs.aws.amazon.com/AmazonS3/latest/API/sig-v4-authenticating-requests.html
// Version: 0.1.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <UltraNet/UltraNetHttp.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace UltraCloud {

struct AwsKey {
    std::string accessKeyId;
    std::string secretAccessKey;
    std::string region = "auto";   // Cloudflare R2's one region
};

// The hash that stands for "the body is not part of the signature".
inline constexpr const char* kAwsUnsignedPayload = "UNSIGNED-PAYLOAD";

// The query of an S3 request, without its "?": percent-encoded and in the
// order the signature counts it in. A parameter without a value ("uploads")
// is written "uploads=".
std::string AwsQuery(std::vector<std::pair<std::string, std::string>> params);

// SHA-256 as the signature writes it, lower-case hex: of bytes, and of a
// range of a file, read in pieces. Empty when it cannot be made - the file
// cannot be read to the end of the range, the thread's transfers are called
// off (UltraNet_ThreadAbortRequested), or this build has no cryptography.
std::string AwsHash(const void* data, std::size_t size);
std::string AwsHashFile(const std::string& path, int64_t offset, int64_t length);

// Signs `request` as it stands at `now` (epoch seconds): sets x-amz-date,
// x-amz-content-sha256 (`payloadHash`) and Authorization. The host and every
// header the request carries are signed, so one the transport or a proxy may
// change is set after this; the URL's query comes from AwsQuery. The service
// accepts the signature for 15 minutes, longer than a throttled request waits
// before it is sent again. False when this build has no cryptography.
bool AwsSignRequest(UltraNetHttpRequest& request, const AwsKey& key,
                    const std::string& payloadHash, int64_t now);

// `url` (no query of its own) as a link anyone can GET for `seconds` from
// `now`. Empty when this build has no cryptography.
std::string AwsPresignUrl(const std::string& url, const AwsKey& key, int64_t seconds, int64_t now);

} // namespace UltraCloud
