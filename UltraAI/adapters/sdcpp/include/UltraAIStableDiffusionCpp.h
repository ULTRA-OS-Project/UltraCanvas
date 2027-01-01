// UltraAI/adapters/sdcpp/include/UltraAIStableDiffusionCpp.h
// IImageGen on a stable-diffusion.cpp server (sd-server): a picture from a
// description, a picture changed by a description, and a part of a picture
// made anew. The `local` provider builds on it with an engine of the local
// runtime; provider id "stable-diffusion-cpp" speaks to a server the user
// runs.
//
// What a request does:
//   TextToImage    prompt; 1024 x 1024 unless a size is given. Reference
//                  pictures (controlImages, ControlType::Reference) guide it.
//   ImageToImage   `sourceImage` and the prompt, which says what to change
//   Variation      ("make it winter"); needs a model that edits, such as
//                  FLUX.2 klein. The result has the source's shape.
//   Inpaint        `sourceImage` and `maskImage`: the white part of the mask
//                  is made anew, the black part kept. `strength` 0..1.
//   Other modes and control types are refused with UnsupportedFormat.
//
//   width, height  rounded to a multiple of 16, at most 4 megapixels.
//   count          up to 8, one after the other.
//   outputFormat   Png (also for Auto) or Jpeg.
//   steps, guidanceScale, scheduler — the model's own unless set.
//   Pictures go in as bytes, PNG or JPEG: what the engine decodes. Their size
//   does not matter, the engine fits them to the picture it makes.
//
// Config:
//   baseUrl      — http://127.0.0.1:1234 by default, sd-server's own port.
//   apiKey       — sd-server's --api-key; none is needed for a server without.
//   timeoutMs    — for the whole picture. The general default of a minute
//                  becomes half an hour for each picture: a CPU needs minutes.
//   providerOptions / request.options:
//     "preview"          — bool, default true: rough pictures while it is made
//                          (PreviewImage events of GenerateJob; cost nothing).
//     "sample_method"    — the engine's sampler ("euler", ...).
//     "tiles_above"      — int64, default 2097152: a picture of more pixels is
//                          decoded in tiles. That spares the 2 to 5 GB each
//                          megapixel otherwise takes at the end, but the tiles
//                          can show as faint lines.
//     "poll_interval_ms" — default 500.
//
// Progress (GenerateJob): InProgress events carry the whole work's fraction,
// which only grows, and the step of the picture in work. Cancel() ends the
// work in the engine too (within a step); the job then ends with an Error
// event, ErrorCode::Cancelled.
//
// Every picture is marked as made or changed by AI (UltraAIImageBytes.h).
// The engine has no filter for what is shown; GeneratedImage::flaggedUnsafe
// is never set.
// Version: 0.1.0
// Last Modified: 2027-01-01
// Author: UltraAI Module
#pragma once

#include "UltraAIImageGen.h"
#include "UltraAITransport.h"

#include <memory>

namespace UltraAI {

// Passing a null transport selects UltraNetTransport when the build has
// UltraNet, and fails with NetworkError otherwise (outError is set).
std::unique_ptr<IImageGen> CreateStableDiffusionCppImageGen(
    const ImageGenConfig& config,
    Error* outError = nullptr,
    std::shared_ptr<ITransport> transport = nullptr);

} // namespace UltraAI
