// include/UltraCanvasAudioFXBridge.h
// UltraCanvasAudioFXBridge - the framework's sound (UCAudio, FileLoader) as
// buffers the AudioFX module works on, and back.
// Version: 1.0.0
// Last Modified: 2026-12-26
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include "AudioFX/AudioFX.h"
#include "UltraCanvasAudio.h"

#include <memory>
#include <string>

namespace UltraCanvas {

// `audio` decoded to float samples: what a player, a recorder or
// UltraCanvasFileLoader::OpenAudio hands over.
AudioFXResult AudioFX_FromAudio(const UCAudio& audio, AudioFXBuffer& buffer);

// The buffer as sound for a player or a file, null when it holds none. The
// three integer types clip what is louder than full scale; PCM_F32 keeps it.
std::shared_ptr<UCAudio> AudioFX_ToAudio(const AudioFXBuffer& buffer,
                                         AudioSampleType sampleType = AudioSampleType::PCM_S16);

// A sound file read into the buffer: every audio type this build decodes. An
// application asks the user for a file with UltraCanvasFileLoader::OpenAudio
// and hands the result to AudioFX_FromAudio. `path` is UTF-8.
AudioFXResult AudioFX_Load(const std::string& path, AudioFXBuffer& buffer);

// Written with UltraCanvasFileLoader::SaveAudio, in the format the name ends
// in: .wav always, the others as this build encodes them.
AudioFXResult AudioFX_Save(const AudioFXBuffer& buffer, const std::string& path);

} // namespace UltraCanvas
