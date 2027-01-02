// UltraAI/tests/test_sdcpp_adapter.cpp
// The stable-diffusion.cpp adapter offline, through ScriptedTransport: how a
// request becomes sd-server's job, how the job is followed to its end, what
// is refused before anything is sent, and the note that AI made the picture
// (UltraAIImageBytes.h). The adapter on a running engine is in
// test_local_runtime.cpp.

#include "UltraAIBase64.h"
#include "UltraAIImageBytes.h"
#include "UltraAIStableDiffusionCpp.h"
#include "UltraAI.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace UltraAI;
using nlohmann::json;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::abort(); } \
} while (0)

#define EXPECT_EQ(a, b) do { \
    if (!((a) == (b))) { std::cerr << "FAIL: " #a " == " #b " at " \
                  << __FILE__ << ":" << __LINE__ << std::endl; std::abort(); } \
} while (0)

using Bytes = std::vector<uint8_t>;

const char* const kPng = "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAQAAAC1HAwCAAAAC0lEQVR42mNk+A8AAQUBAScY42YAAAAASUVORK5CYII=";

Bytes Png() { return Base64Decode(kPng); }

// The start of a JPEG of 640 x 480: JFIF header, a table, the frame header.
Bytes Jpeg() {
    return {0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x04, 'J', 'F', 0xFF, 0xDB, 0x00, 0x03, 0x01,
            0xFF, 0xC0, 0x00, 0x0B, 0x08, 0x01, 0xE0, 0x02, 0x80, 0x01, 0x01, 0x11, 0x00, 0xFF, 0xD9};
}

// A PNG that is only a header of the given size: enough to read the size of.
Bytes PngOf(uint32_t width, uint32_t height) {
    Bytes b = Png();
    for (int i = 0; i < 4; ++i) {
        b[16 + i] = static_cast<uint8_t>(width >> (24 - 8 * i));
        b[20 + i] = static_cast<uint8_t>(height >> (24 - 8 * i));
    }
    return b;
}

MediaBlob Blob(Bytes bytes) {
    MediaBlob blob;
    blob.bytes = std::move(bytes);
    return blob;
}

TransportResponse Json(int status, const json& body) {
    TransportResponse r;
    r.statusCode = status;
    r.body       = body.dump();
    return r;
}

json Accepted() { return json{{"id", "job_A1"}, {"status", "queued"}, {"poll_url", "/sdcpp/v1/jobs/job_A1"}}; }

json Running(const std::string& stage, int pass, int completed, int total) {
    return json{{"status", "generating"},
                {"progress", {{"stage", stage}, {"pass", pass}, {"completed", completed}, {"total", total}}}};
}

json Done(int pictures = 1) {
    json images = json::array();
    for (int i = 0; i < pictures; ++i) images.push_back({{"index", i}, {"b64_json", kPng}, {"generation_info", "/home/me"}});
    return json{{"status", "completed"}, {"result", {{"images", images}}}, {"error", nullptr}};
}

ImageGenConfig Config() {
    ImageGenConfig config;
    config.baseUrl = "http://127.0.0.1:4711/";
    config.apiKey  = "secret";
    config.providerOptions["poll_interval_ms"] = int64_t(1);
    return config;
}

uint32_t Big32(const Bytes& b, size_t at) {
    return (uint32_t(b[at]) << 24) | (uint32_t(b[at + 1]) << 16) | (uint32_t(b[at + 2]) << 8) | b[at + 3];
}

void TestImageBytes() {
    EXPECT_EQ(ImageMimeOf(Png()), std::string("image/png"));
    EXPECT_EQ(ImageMimeOf(Jpeg()), std::string("image/jpeg"));
    EXPECT_EQ(ImageMimeOf({'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'E', 'B', 'P'}), std::string("image/webp"));
    EXPECT_EQ(ImageMimeOf({'R', 'I', 'F', 'F'}), std::string());
    EXPECT_EQ(ImageMimeOf({}), std::string());
    int32_t w = 0, h = 0;
    EXPECT_TRUE(ImageSizeOf(PngOf(1920, 1080), w, h) && w == 1920 && h == 1080);
    EXPECT_TRUE(ImageSizeOf(Jpeg(), w, h) && w == 640 && h == 480);
    Bytes cut = Jpeg();
    cut.resize(16);
    EXPECT_TRUE(!ImageSizeOf(cut, w, h));
    EXPECT_TRUE(!ImageSizeOf({'G', 'I', 'F', '8'}, w, h));

    // PNG: one chunk more, right after the header, its length and checksum
    // right; everything else as it was.
    const Bytes plain = Png();
    Bytes marked = plain;
    EXPECT_TRUE(MarkAsMadeByAI(marked, AIPictureOrigin::Made, "UltraAI, \"A\" <&B>"));
    const size_t at = 33;
    const uint32_t length = Big32(marked, at);
    EXPECT_EQ(marked.size(), plain.size() + 12 + length);
    EXPECT_EQ(std::string(marked.begin() + at + 4, marked.begin() + at + 8), std::string("iTXt"));
    EXPECT_TRUE(std::equal(plain.begin(), plain.begin() + at, marked.begin()));
    EXPECT_TRUE(std::equal(plain.begin() + at, plain.end(), marked.begin() + at + 12 + length));
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = at + 4; i < at + 8 + length; ++i) {
        crc ^= marked[i];
        for (int bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ ((crc & 1) ? 0xEDB88320u : 0u);
    }
    EXPECT_EQ(Big32(marked, at + 8 + length), crc ^ 0xFFFFFFFFu);
    const std::string data(marked.begin() + at + 8, marked.begin() + at + 8 + length);
    EXPECT_EQ(data.substr(0, 22), std::string("XML:com.adobe.xmp\0\0\0\0\0", 22));
    EXPECT_EQ(data.substr(22, 9), std::string("<?xpacket"));
    EXPECT_TRUE(data.find("digitalsourcetype/trainedAlgorithmicMedia\"") != std::string::npos);
    EXPECT_TRUE(data.find("\"UltraAI, &quot;A&quot; &lt;&amp;B&gt;\"") != std::string::npos);

    // JPEG: a segment of its own after the JFIF header.
    Bytes jpeg = Jpeg();
    EXPECT_TRUE(MarkAsMadeByAI(jpeg, AIPictureOrigin::Changed, "UltraAI"));
    EXPECT_TRUE(jpeg[8] == 0xFF && jpeg[9] == 0xE1);
    const size_t segment = (size_t(jpeg[10]) << 8) | jpeg[11];
    EXPECT_EQ(jpeg.size(), Jpeg().size() + 2 + segment);
    EXPECT_TRUE(jpeg[8 + 2 + segment] == 0xFF && jpeg[8 + 3 + segment] == 0xDB);
    EXPECT_TRUE(std::string(jpeg.begin(), jpeg.end()).find("compositeWithTrainedAlgorithmicMedia") != std::string::npos);
    EXPECT_TRUE(ImageSizeOf(jpeg, w, h) && w == 640 && h == 480);

    // Another kind is left alone.
    Bytes other = {'G', 'I', 'F', '8', '9', 'a'};
    EXPECT_TRUE(!MarkAsMadeByAI(other, AIPictureOrigin::Made, "x") && other.size() == 6);
}

void TestTextToImage() {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(Json(202, Accepted()));
    transport->ScriptResponse(Json(200, Running("sampling", 1, 1, 4)));
    transport->ScriptResponse(Json(200, Done(2)));
    Error error;
    auto images = CreateStableDiffusionCppImageGen(Config(), &error, transport);
    EXPECT_TRUE(images && error.IsOk());

    ImageGenRequest request;
    request.model          = "klein";
    request.prompt         = "a kettle \xFF on a stove";       // broken UTF-8 must not throw
    request.negativePrompt = "blurry";
    request.width          = 777;
    request.height         = 500;
    request.count          = 2;
    request.seed           = 7;
    request.steps          = 6;
    request.guidanceScale  = 1.5;
    request.scheduler      = "simple";
    request.options["sample_method"] = std::string("euler");
    const ImageGenResponse made = images->Generate(request);
    EXPECT_TRUE(made.error.IsOk());
    EXPECT_EQ(made.images.size(), size_t(2));
    EXPECT_EQ(made.usage.units, 2);
    EXPECT_TRUE(made.images[0].seed == 7 && made.images[1].seed == 8);
    EXPECT_EQ(made.images[0].image.mimeType, std::string("image/png"));
    const std::string bytes(made.images[0].image.bytes.begin(), made.images[0].image.bytes.end());
    EXPECT_TRUE(bytes.find("digitalsourcetype/trainedAlgorithmicMedia") != std::string::npos);
    EXPECT_TRUE(bytes.find("kettle") == std::string::npos && bytes.find("/home/me") == std::string::npos);

    const auto& sent = transport->Requests();
    EXPECT_EQ(sent.size(), size_t(3));
    EXPECT_EQ(sent[0].url, std::string("http://127.0.0.1:4711/sdcpp/v1/img_gen"));
    EXPECT_EQ(sent[1].url, std::string("http://127.0.0.1:4711/sdcpp/v1/jobs/job_A1"));
    EXPECT_EQ(sent[1].method, std::string("GET"));
    for (const auto& r : sent) EXPECT_EQ(r.headers.back().second, std::string("Bearer secret"));
    const json body = json::parse(sent[0].body);
    EXPECT_TRUE(body["width"] == 784 && body["height"] == 496);     // multiples of 16
    EXPECT_TRUE(body["seed"] == 7 && body["batch_count"] == 2);
    EXPECT_EQ(body["negative_prompt"], "blurry");
    EXPECT_EQ(body["output_format"], "png");
    EXPECT_EQ(body["embed_image_metadata"], false);
    EXPECT_EQ(body["preview"], "none");                             // nobody sees one in the blocking call
    EXPECT_TRUE(body["sample_params"]["sample_steps"] == 6 && body["sample_params"]["scheduler"] == "simple" &&
                body["sample_params"]["sample_method"] == "euler" && body["sample_params"]["guidance"]["txt_cfg"] == 1.5);
    EXPECT_TRUE(!body.contains("ref_images") && !body.contains("init_image"));
}

// What a request becomes, without an answer.
json BodyOf(const ImageGenRequest& request) {
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(Json(202, Accepted()));
    transport->ScriptResponse(Json(200, Done()));
    auto images = CreateStableDiffusionCppImageGen(Config(), nullptr, transport);
    const ImageGenResponse made = images->Generate(request);
    EXPECT_TRUE(made.error.IsOk());
    const std::string bytes(made.images[0].image.bytes.begin(), made.images[0].image.bytes.end());
    const bool changed = bytes.find("compositeWithTrainedAlgorithmicMedia") != std::string::npos;
    json body = json::parse(transport->Requests()[0].body);
    body["test_changed"] = changed;
    return body;
}

void TestLargePictures() {
    // Whole up to two megapixels, in tiles above, or where the caller says.
    ImageGenRequest request;
    request.prompt = "a kettle";
    request.width  = 1920;
    request.height = 1088;
    EXPECT_TRUE(!BodyOf(request).contains("vae_tiling_params"));
    request.options["tiles_above"] = int64_t(1024 * 1024);
    EXPECT_EQ(BodyOf(request)["vae_tiling_params"]["enabled"], true);
    request.options.clear();
    request.height = 1408;
    EXPECT_EQ(BodyOf(request)["vae_tiling_params"]["enabled"], true);

    // The tiles move the progress on, and never back.
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(Json(202, Accepted()));
    transport->ScriptResponse(Json(200, Running("tiling", 1, 2, 4)));       // a picture read
    transport->ScriptResponse(Json(200, Running("sampling", 1, 4, 4)));
    transport->ScriptResponse(Json(200, Running("tiling", 1, 1, 4)));       // the picture written
    transport->ScriptResponse(Json(200, Running("tiling", 1, 3, 4)));
    transport->ScriptResponse(Json(200, Done()));
    auto images = CreateStableDiffusionCppImageGen(Config(), nullptr, transport);
    std::mutex mutex;
    std::vector<double> steps;
    std::atomic<bool> ended{false};
    images->GenerateJob(request, [&](const ImageJobEvent& event) {
        std::lock_guard<std::mutex> lock(mutex);
        steps.push_back(event.progress);
        if (event.kind == ImageJobEventKind::Completed || event.kind == ImageJobEventKind::Error) ended = true;
    });
    for (int i = 0; i < 1000 && !ended; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    EXPECT_TRUE(ended.load());
    std::lock_guard<std::mutex> lock(mutex);
    EXPECT_TRUE(std::is_sorted(steps.begin(), steps.end()));
    EXPECT_TRUE(std::any_of(steps.begin(), steps.end(), [](double s) { return s > 0.86 && s < 0.90; }));
    EXPECT_TRUE(std::any_of(steps.begin(), steps.end(), [](double s) { return s > 0.92 && s < 0.97; }));
}

void TestEditing() {
    ImageGenRequest request;
    request.prompt = "make it winter";
    json body = BodyOf(request);
    EXPECT_TRUE(body["width"] == 1024 && body["height"] == 1024 && body["test_changed"] == false);
    EXPECT_TRUE(body["seed"].get<int64_t>() >= 0 && !body.contains("sample_params"));

    // Changing a picture: it is the first reference, and its shape is kept,
    // brought down to what the models make.
    request.mode        = ImageGenMode::ImageToImage;
    request.sourceImage = Blob(PngOf(4000, 3000));
    ControlImage reference;
    reference.image = Blob(Jpeg());
    request.controlImages.push_back(reference);
    body = BodyOf(request);
    EXPECT_TRUE(body["width"] == 1184 && body["height"] == 880 && body["test_changed"] == true);
    EXPECT_EQ(body["ref_images"].size(), size_t(2));
    EXPECT_EQ(body["ref_images"][0], Base64Encode(PngOf(4000, 3000)));
    EXPECT_TRUE(!body.contains("init_image"));
    request.sourceImage = Blob(PngOf(500, 300));
    body = BodyOf(request);
    EXPECT_TRUE(body["width"] == 496 && body["height"] == 304);

    // A part made anew.
    request.controlImages.clear();
    request.mode      = ImageGenMode::Inpaint;
    request.maskImage = Blob(PngOf(500, 300));
    request.strength  = 0.8;
    body = BodyOf(request);
    EXPECT_TRUE(body.contains("init_image") && body.contains("mask_image") && !body.contains("ref_images"));
    EXPECT_TRUE(body["strength"] == 0.8 && body["test_changed"] == true);
}

void TestRefusals() {
    auto transport = std::make_shared<ScriptedTransport>();
    auto images = CreateStableDiffusionCppImageGen(Config(), nullptr, transport);
    auto code = [&](const ImageGenRequest& request) { return images->Generate(request).error.code; };
    ImageGenRequest request;
    EXPECT_TRUE(code(request) == ErrorCode::InvalidRequest);                // no prompt
    request.prompt = "x";
    request.count  = 9;
    EXPECT_TRUE(code(request) == ErrorCode::InvalidRequest);
    request.count  = 1;
    request.width  = 4096;
    request.height = 4096;
    EXPECT_TRUE(code(request) == ErrorCode::InvalidRequest);
    request.width  = request.height = 0;
    request.outputFormat = ImageFormat::Webp;
    EXPECT_TRUE(code(request) == ErrorCode::UnsupportedFormat);
    request.outputFormat = ImageFormat::Png;
    request.mode = ImageGenMode::Upscale;
    EXPECT_TRUE(code(request) == ErrorCode::UnsupportedFormat);
    request.mode = ImageGenMode::ImageToImage;
    EXPECT_TRUE(code(request) == ErrorCode::InvalidRequest);                // no picture
    request.sourceImage = MediaBlob{};
    request.sourceImage->url = "https://example.com/a.png";
    EXPECT_TRUE(code(request) == ErrorCode::InvalidRequest);
    request.sourceImage = Blob({'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'E', 'B', 'P'});
    EXPECT_TRUE(code(request) == ErrorCode::UnsupportedFormat);
    request.mode = ImageGenMode::Inpaint;
    request.sourceImage = Blob(Png());
    EXPECT_TRUE(code(request) == ErrorCode::InvalidRequest);                // no mask
    request.mode = ImageGenMode::TextToImage;
    ControlImage depth;
    depth.image = Blob(Png());
    depth.type  = ControlType::Depth;
    request.controlImages.push_back(depth);
    EXPECT_TRUE(code(request) == ErrorCode::UnsupportedFormat);
    EXPECT_EQ(transport->Requests().size(), size_t(0));                     // nothing was sent
}

void TestFailures() {
    ImageGenRequest request;
    request.prompt = "x";
    auto answer = [&](const std::vector<TransportResponse>& responses, int lost = 0) {
        auto transport = std::make_shared<ScriptedTransport>();
        for (const auto& r : responses) transport->ScriptResponse(r);
        Error gone;
        gone.code    = ErrorCode::NetworkError;
        gone.message = "connection refused";
        for (int i = 0; i < lost; ++i) transport->ScriptError(gone);
        if (lost && lost < 5) transport->ScriptResponse(Json(200, Done()));
        return CreateStableDiffusionCppImageGen(Config(), nullptr, transport)->Generate(request).error;
    };
    Error error = answer({Json(400, json{{"error", "width must be a multiple of 16"}})});
    EXPECT_TRUE(error.code == ErrorCode::InvalidRequest);
    EXPECT_TRUE(error.message.find("multiple of 16") != std::string::npos);
    EXPECT_TRUE(answer({Json(401, json::object())}).code == ErrorCode::AuthenticationFailed);
    EXPECT_TRUE(answer({Json(202, json{{"id", "../../x"}})}).code == ErrorCode::ProviderError);
    error = answer({Json(202, Accepted()),
                    Json(200, json{{"status", "failed"}, {"error", {{"code", "generation_failed"}, {"message", "no memory"}}}})});
    EXPECT_TRUE(error.code == ErrorCode::ProviderError && error.message == "no memory");
    // The engine was started anew and has no such job.
    EXPECT_TRUE(answer({Json(202, Accepted()), Json(404, json{{"error", "job not found"}})}).code == ErrorCode::ProviderError);
    // An answer that gets lost is asked for again; an engine that is gone is not waited for.
    EXPECT_TRUE(answer({Json(202, Accepted())}, 3).IsOk());
    EXPECT_TRUE(answer({Json(202, Accepted())}, 5).code == ErrorCode::NetworkError);
    EXPECT_TRUE(answer({Json(202, Accepted()), Json(200, Done(0))}).code == ErrorCode::ProviderError);

    // Too long: the engine is told to stop.
    auto transport = std::make_shared<ScriptedTransport>();
    transport->ScriptResponse(Json(202, Accepted()));
    for (int i = 0; i < 200; ++i) transport->ScriptResponse(Json(200, Running("sampling", 1, 1, 4)));
    ImageGenConfig config = Config();
    config.timeoutMs = 20;
    error = CreateStableDiffusionCppImageGen(config, nullptr, transport)->Generate(request).error;
    EXPECT_TRUE(error.code == ErrorCode::Timeout);
    EXPECT_EQ(transport->Requests().back().url, std::string("http://127.0.0.1:4711/sdcpp/v1/jobs/job_A1/cancel"));
}

} // namespace

int main() {
    TestImageBytes();
    TestTextToImage();
    TestLargePictures();
    TestEditing();
    TestRefusals();
    TestFailures();
    std::cout << "test_sdcpp_adapter: all passed\n";
    return 0;
}
