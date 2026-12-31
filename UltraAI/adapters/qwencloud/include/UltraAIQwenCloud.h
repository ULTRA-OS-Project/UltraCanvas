// UltraAI/adapters/qwencloud/include/UltraAIQwenCloud.h
// Hosted Qwen adapters: the models Alibaba Cloud Model Studio serves through
// its DashScope API. ITextLLM and IEmbeddings go over the OpenAI-compatible
// surface ({host}/compatible-mode/v1/...), so they delegate the wire protocol
// to the OpenAI adapter; IImageGen (qwen-image), ITextToSpeech
// (qwen-audio-*-tts, qwen3-tts) and ISpeechToText (qwen-audio-*-asr) go over
// the native one ({host}/api/v1/services/...).
//
// Provider id "qwen-cloud". It is not "qwen", which is the adapter for Qwen
// models a server on this machine serves (UltraAIQwen.h): that one is local
// and needs no key, this one is a cloud provider and always needs one.
//
// config fields every factory here uses:
//   apiKey / apiKeyVaultRef — required, sent as "Authorization: Bearer
//       <key>". Resolved lazily on the first request; an unresolvable key
//       surfaces as ErrorCode::AuthenticationFailed before anything is sent.
//       With neither set the canonical vault reference
//       "ai.qwen-cloud.api_key" is used.
//   baseUrl — the service's host, "https://dashscope-intl.aliyuncs.com"
//       (Singapore) when empty. A key belongs to one region and is refused
//       in another: mainland-China keys use "https://dashscope.aliyuncs.com",
//       a workspace has "https://<workspace>.<region>.maas.aliyuncs.com".
//       An address copied from the documentation works as it stands: a
//       trailing "/compatible-mode/v1" or "/api/v1" is taken off.
//   defaultModel — used when a request names no model; each factory names
//       its own fallback below.
//   timeoutMs — per HTTP request.
//
// `transport` is the network seam. Pass nullptr to use the production
// UltraNetTransport (requires a build with ULTRAAI_USE_ULTRANET=ON;
// otherwise construction fails with ErrorCode::NetworkError).
// Version: 0.1.0
// Last Modified: 2026-12-31
// Author: UltraAI Module
#pragma once

#include "UltraAIEmbeddings.h"
#include "UltraAIImageGen.h"
#include "UltraAISpeechToText.h"
#include "UltraAITextLLM.h"
#include "UltraAITextToSpeech.h"
#include "UltraAITransport.h"

#include <memory>

namespace UltraAI {

// Chat (POST {host}/compatible-mode/v1/chat/completions). defaultModel falls
// back to "qwen3.8-flash". The current models read pictures (ImagePart), call
// tools and answer to a JSON schema.
//
// providerOptions / ChatRequest::options go out as top-level request fields,
// which is how the service's own switches are reached: "enable_thinking"
// (bool), "thinking_budget" (int), "enable_search" (bool).
//
// RawProvider() returns the underlying OpenAI-adapter instance, null until
// the first call that got as far as a key.
std::unique_ptr<ITextLLM> CreateQwenCloudTextLLM(
    const TextLLMConfig& config,
    Error* outError = nullptr,
    std::shared_ptr<ITransport> transport = nullptr);

// Embeddings (POST {host}/compatible-mode/v1/embeddings). defaultModel falls
// back to "text-embedding-v4". The service takes ten texts per request;
// Embed() splits a longer batch and returns one vector per input, or the
// first error and no vectors. EmbeddingRequest::taskType has no equivalent on
// this surface and is ignored.
std::unique_ptr<IEmbeddings> CreateQwenCloudEmbeddings(
    const EmbeddingsConfig& config,
    Error* outError = nullptr,
    std::shared_ptr<ITransport> transport = nullptr);

// Images (POST {host}/api/v1/services/aigc/multimodal-generation/generation).
// defaultModel falls back to "qwen-image-3.0".
//
// Modes: TextToImage; ImageToImage and Variation edit `sourceImage` as the
// prompt says. ControlImage entries of type Reference go along as further
// input pictures. A mask, the other modes and the other control types are
// refused with ErrorCode::UnsupportedFormat: the API has no equivalent.
// width/height, count, negativePrompt and seed are sent; steps,
// guidanceScale, scheduler, strength and outputFormat are ignored — the
// service chooses the format, and GeneratedImage::image.mimeType reports it.
//
// The service answers with addresses that expire after a day, so the pictures
// are downloaded; ImageGenRequest::returnAsUrl skips that and hands out the
// address.
//
// options go into the request's "parameters": "prompt_extend" (bool, the
// service rewrites a short prompt), "watermark" (bool).
//
// The request is answered when the pictures are finished, so an untouched
// timeoutMs counts as five minutes here; a value the caller sets stands.
std::unique_ptr<IImageGen> CreateQwenCloudImageGen(
    const ImageGenConfig& config,
    Error* outError = nullptr,
    std::shared_ptr<ITransport> transport = nullptr);

// Speech synthesis. defaultModel falls back to "qwen-audio-3.1-tts-flash".
// Two model families, told apart by the model's name:
//
//   qwen-audio-*, cosyvoice-*  (POST .../services/audio/tts/SpeechSynthesizer)
//       Mp3, Wav, Opus and PcmS16Le. speed becomes "rate" and pitch "pitch"
//       (both 0.5 .. 2 there; pitch's semitones are converted), volume 1.0 is
//       the service's own loudness and less is quieter, style becomes
//       "instruction" (a sentence such as "speak calmly"), language becomes
//       "language_hints".
//   qwen3-tts-*  (POST .../aigc/multimodal-generation/generation)
//       Wav from Speak(), 24 kHz PcmS16Le from SpeakStream(). language
//       becomes "language_type"; speed, pitch, volume and style are ignored.
//
// A format the family cannot answer in, and SSML, are refused with
// ErrorCode::UnsupportedFormat. An empty voiceId takes the first voice
// ListVoices() reports. The service has no call that lists its voices:
// ListVoices() returns the known ones of the configured model (their language
// is not published, so `language` does not filter), and any other id the
// service knows can be passed as SpeakRequest::voiceId.
//
// options go into the request's "input" object.
//
// CloneVoice() is not implemented and returns ErrorCode::UnsupportedFormat.
std::unique_ptr<ITextToSpeech> CreateQwenCloudTextToSpeech(
    const TextToSpeechConfig& config,
    Error* outError = nullptr,
    std::shared_ptr<ITransport> transport = nullptr);

// Speech recognition of a recording (POST .../aigc/multimodal-generation/
// generation). defaultModel falls back to "qwen-audio-3.1-asr-flash".
//
// TranscribeRequest::audio is sent inline, or by its url when it has no
// bytes. Raw PCM is refused: put it in a WAV container. language becomes a
// "language_hints" entry; empty lets the service recognise it.
//
// The answer is the text alone, so segments and word timings stay empty.
// `diarize` and `prompt` are ignored; the service's own switches are reached
// through options, which go into the request's "parameters":
// "speaker_diarization_enabled" (bool), "keep_dialect" (bool), "vocabulary"
// (a JSON object of words and weights). translateToEnglish is refused with
// ErrorCode::UnsupportedFormat, and StartLiveTranscribe() reports an error:
// live recognition is a separate WebSocket API.
std::unique_ptr<ISpeechToText> CreateQwenCloudSpeechToText(
    const SpeechToTextConfig& config,
    Error* outError = nullptr,
    std::shared_ptr<ITransport> transport = nullptr);

} // namespace UltraAI
