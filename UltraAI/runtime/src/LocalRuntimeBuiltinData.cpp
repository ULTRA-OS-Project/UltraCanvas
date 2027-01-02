// UltraAI/runtime/src/LocalRuntimeBuiltinData.cpp
// The gallery index and the model catalogue shipped with the framework, so
// a machine that has never been online knows what exists. RefreshGallery()
// replaces them with the published copies when those verify.
//
// The engine bundles are llama.cpp's own release archives for build b13171
// (https://github.com/ggml-org/llama.cpp/releases/tag/b13171), hashed on
// 2026-12-31, and whisper.cpp v1.9.0's server: upstream's CPU builds for
// Linux and Windows x64, hashed on 2026-11-10, and the rest built by this
// repository's .github/workflows/whisper-server.yml (release
// whisper-server-v1.9.0-r1, 2026-11-13). Its Linux Vulkan builds need glibc
// 2.39, so they are optional: offered, never chosen by Auto. There is no
// default gallery address: a model server (Server/UltraAIModelServer) the
// settings name replaces these copies, in the same format, and the wider
// list of models comes from the catalogue sources (LocalRuntimeSources.cpp).
//
// The catalogue's files are Hugging Face "resolve" URLs. A file whose
// sha256 is empty here is verified against the hash Hugging Face reports
// for it (the LFS oid from the tree API) when it is installed, and the
// hash is recorded in the model's model.json. Pinning the hashes here is
// the curation step the proposal describes (§6.3); sizes are approximate
// until then and are corrected from the host at install time.
//
// b13171 is the last build with an archive for Intel Macs (upstream stopped
// making them on 2026-12-11): a newer one has to do without, or with a build
// of our own, as whisper-server's are.
//
// sd-server is built by this repository for every platform
// (.github/workflows/sd-server.yml, releases sd-server-master-1352-400a530-r1
// and -r2); its bundles are entries of those releases' sd-server.gallery.json.
// r2 has our fixes to ggml's Vulkan part, which the CPU and Metal programs do
// not run, so only the Vulkan bundles are of r2, with a "version" of their own:
// a computer that has r1 is offered them. The Vulkan build for Linux on ARM
// needs glibc 2.38, so it is optional.
//
// Nine weights of FLUX.2 klein's file are BF16. Every Mac with Apple silicon
// computes with them; on a Metal device that does not (the virtual one of
// GitHub's runners) sd-server aborts, and its --tensor-type-rules is no way
// out: the loader never converts six of the nine, whatever a rule says.
//
// Try a new entry on the pinned engine before it goes in: a GGUF newer than
// the engine may not load on it, as Qwen4's did not on b11669.
// Author: UltraAI Module

#include "LocalRuntimeInternal.h"

namespace UltraAI {
namespace local_detail {

const char* BuiltinGalleryJson() {
    return R"json({
  "formatVersion": 1,
  "published": "2027-01-02",
  "engines": [
    {
      "id": "llama-server",
      "version": "b13171",
      "license": "MIT",
      "executable": "llama-server",
      "serves": ["textllm", "embeddings"],
      "defaultArgs": ["--jinja"],
      "bundles": [
        {"platform": "linux-x64",   "accel": "cpu",    "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-ubuntu-x64.tar.gz",        "sha256": "9dfd06783e12d2d03db426fa77497f380acea847b8b3ce1c24b9d6b11b401e9b", "size": 23947989},
        {"platform": "linux-x64",   "accel": "vulkan", "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-ubuntu-vulkan-x64.tar.gz", "sha256": "40233e459624654c2d05cc4e43df51c3072be4ac255e3d83e69380fe1a2708b0", "size": 36947787},
        {"platform": "linux-arm64", "accel": "cpu",    "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-ubuntu-arm64.tar.gz",        "sha256": "3e4742f96a224d3e28f5eddb9e35dbe69927e63f9abde50fd42231038c4e237d", "size": 19460825},
        {"platform": "linux-arm64", "accel": "vulkan", "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-ubuntu-vulkan-arm64.tar.gz", "sha256": "ca976ee4314b0555021d4592864b46f0529731bb13defbcd88d3b035d03c139f", "size": 29674076},
        {"platform": "macos-arm64", "accel": "metal",  "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-macos-arm64.tar.gz",        "sha256": "2aabc6be47f7287c30c734c6af2118a765b8e1db17bde84af3a34c134561d84b", "size": 17281988, "minOs": "13.3"},
        {"platform": "macos-x64",   "accel": "cpu",    "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-macos-x64.tar.gz",          "sha256": "bae9cd399cb4d676a85c736edbc7c0ef4e186a5be615efd0b8d17bdaaff04b86", "size": 12864698, "minOs": "13.3"},
        {"platform": "win-x64",     "accel": "cpu",    "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-win-cpu-x64.zip",            "sha256": "5d91f747a77f5418ba825ec7f6b7a51c31fdbada720a51ad6ba3c3982525fbef", "size": 25741203},
        {"platform": "win-x64",     "accel": "vulkan", "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-win-vulkan-x64.zip",         "sha256": "71436f810fce3195ce5f90603184cc14da31f5401c60d1624ef8c723ff74a0cd", "size": 39010051},
        {"platform": "win-arm64",   "accel": "cpu",    "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-win-cpu-arm64.zip",          "sha256": "ce9979d10ef19cda45ffcec16fe32ccb390ab25b3316ddf2ccf4246cbbd12c98", "size": 13681975},
        {"platform": "win-arm64",   "accel": "vulkan", "url": "https://github.com/ggml-org/llama.cpp/releases/download/b13171/llama-b13171-bin-win-vulkan-arm64.zip",       "sha256": "4c2ad3b5f810514ab27c8ff7de22aa9d43df7abda6717867481056d79605c225", "size": 26506542}
      ]
    },
    {
      "id": "whisper-server",
      "version": "v1.9.0",
      "license": "MIT",
      "executable": "whisper-server",
      "serves": ["speechtotext"],
      "defaultArgs": [],
      "bundles": [
        {"platform": "linux-x64",     "accel": "cpu",    "url": "https://github.com/ggml-org/whisper.cpp/releases/download/v1.9.0/whisper-bin-ubuntu-x64.tar.gz", "sha256": "478ccaeb4fac4c57aa841763473760d7636e68aabedc9efc853db0b60d3e6150", "size": 13194601},
        {"platform": "linux-x64",     "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/whisper-server-v1.9.0-r1/whisper-server-v1.9.0-r1-linux-x64-vulkan.tar.gz", "sha256": "aeb6cf06f5314fcd6714d1fee09aa103737b0f2beccde88585d600659d1adc06", "size": 20498403, "optional": true},
        {"platform": "linux-arm64",   "accel": "cpu",    "url": "https://github.com/ggml-org/whisper.cpp/releases/download/v1.9.0/whisper-bin-ubuntu-arm64.tar.gz", "sha256": "4cff5dca013b99573d61fc7b654f376eb87d05a2fdb1ec22bd270cf434ccf1f2", "size": 12641400},
        {"platform": "linux-arm64",   "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/whisper-server-v1.9.0-r1/whisper-server-v1.9.0-r1-linux-arm64-vulkan.tar.gz", "sha256": "53f65d47b6d238b98493168fa866cfdcf7ba2f032efe474df27d26ed3db75420", "size": 20401622, "optional": true},
        {"platform": "macos-arm64",   "accel": "metal",  "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/whisper-server-v1.9.0-r1/whisper-server-v1.9.0-r1-macos-arm64-metal.tar.gz", "sha256": "bf2a25c11242f4d3c2c147474a336f5f59e88cb45366477d19070ade34a8aa6e", "size": 1308641, "minOs": "13.3"},
        {"platform": "macos-x64",     "accel": "cpu",    "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/whisper-server-v1.9.0-r1/whisper-server-v1.9.0-r1-macos-x64-cpu.tar.gz", "sha256": "46645fbedbb4dc46f40da0b76261ce6bc74457d16af61197a5bf22254d4e332d", "size": 1340497, "minOs": "13.3"},
        {"platform": "win-x64",       "accel": "cpu",    "url": "https://github.com/ggml-org/whisper.cpp/releases/download/v1.9.0/whisper-bin-x64.zip", "sha256": "00c4304b6be363a224a4b69829df49009f74131df8c3ce6a5878b89a11cd26ef", "size": 5410599},
        {"platform": "win-x64",       "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/whisper-server-v1.9.0-r1/whisper-server-v1.9.0-r1-win-x64-vulkan.zip", "sha256": "6aace61b933c95d0b1bdb9c21c7ffc2d3f987e16df4b860949602b0d30f8bf8d", "size": 22295450},
        {"platform": "win-arm64",     "accel": "cpu",    "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/whisper-server-v1.9.0-r1/whisper-server-v1.9.0-r1-win-arm64-cpu.zip", "sha256": "a449f73c91990bafd93d0de97a656a0ce4ef9109a9bd0a1346f4a2542f8226d0", "size": 1137529},
        {"platform": "win-arm64",     "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/whisper-server-v1.9.0-r1/whisper-server-v1.9.0-r1-win-arm64-vulkan.zip", "sha256": "8ad9b32011440f7b62e6ec2e3881bffa9e1dc861f7891369143820fb2fe6c7cc", "size": 22215283}
      ]
    },
    {
      "id": "sd-server",
      "version": "master-1352-400a530",
      "license": "MIT",
      "executable": "sd-server",
      "serves": ["imagegen"],
      "defaultArgs": ["--weight-residency-ttl", "120"],
      "bundles": [
        {"platform": "linux-x64",   "accel": "cpu",    "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-linux-x64-cpu.tar.gz", "sha256": "93343b4f9ce1c012f4bf761c1dd8c35d461df7c64fa6d91d66bf97440ab8bdd6", "size": 26544804},
        {"platform": "linux-x64",   "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-linux-x64-vulkan.tar.gz", "sha256": "9f50e9bb353676f87dfe7160587e088940be4d845ac23a8a53975dc3367aeeb8", "size": 31292487},
        {"platform": "linux-arm64", "accel": "cpu",    "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-linux-arm64-cpu.tar.gz", "sha256": "046a84d104104af030685bdce3a455af7a2f293af0fcc91ba0ecc565a2a97e54", "size": 19119862},
        {"platform": "linux-arm64", "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-linux-arm64-vulkan.tar.gz", "sha256": "db11ef8abd59bf3304d6cd48eee5ccc9c49863598ba3e79da3a97ce59aad5b24", "size": 23972897, "optional": true},
        {"platform": "macos-arm64", "accel": "metal",  "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-macos-arm64-metal.tar.gz", "sha256": "e7dc1041d0fdd2b504ea90132ec1d21cb0435cac020a5550a6aeba0a26fa9a7b", "size": 20208056, "minOs": "13.3"},
        {"platform": "macos-x64",   "accel": "cpu",    "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-macos-x64-cpu.tar.gz", "sha256": "935332b80d4a63f9b7adb86ea89ebad89351ff7ac6047bb8362d65bfc37cdb25", "size": 20419531, "minOs": "13.3"},
        {"platform": "win-x64",     "accel": "cpu",    "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-win-x64-cpu.zip", "sha256": "bfda85b4c576d5d08b417331949d94c71e212427390d83fdc85f56caecea6822", "size": 19047208},
        {"platform": "win-x64",     "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-win-x64-vulkan.zip", "sha256": "6916ef0fa6f65d62ca80c878cc8d9416e48ee823c1a527994222af47d77b428e", "size": 21984174},
        {"platform": "win-arm64",   "accel": "cpu",    "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-win-arm64-cpu.zip", "sha256": "06d682a12d0dc8ab994a9d50b1ce9e02cae5c898f03a10cf463396c93c2d7c27", "size": 19799570},
        {"platform": "win-arm64",   "accel": "vulkan", "url": "https://github.com/ULTRA-OS-Project/UltraCanvas/releases/download/sd-server-master-1352-400a530-r1/sd-server-master-1352-400a530-r1-win-arm64-vulkan.zip", "sha256": "b3feaedc82f75537ec792c81e97578cf40eb5cd218b9c82056fb808f2fce54d5", "size": 23245107}
      ]
    }
  ]
})json";
}

// The file names and sizes were checked against the Hugging Face repositories
// on 2026-10-21 (sizes to the repositories' figure where it was published, the
// nearest 10 MB otherwise); the hashes are still taken from the tree API at
// install time.
const char* BuiltinCatalogueJson() {
    return R"json({
  "formatVersion": 1,
  "published": "2027-01-02",
  "models": [
    {
      "id": "qwen3-4b-q4",
      "displayName": "Qwen3 4B (Q4_K_M)",
      "description": "A capable general chat model that answers in many languages, follows instructions and calls tools. The recommended first model for a computer with 8 GB or more.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "Qwen3-4B-Q4_K_M.gguf", "url": "https://huggingface.co/Qwen/Qwen3-4B-GGUF/resolve/main/Qwen3-4B-Q4_K_M.gguf", "sha256": "7485fe6f11af29433bc51cab58009521f205840f5b4ae3a32fa7f92e8534fdf5", "size": 2497280256}],
      "requires": {"memoryBytes": 4000000000, "gpuMemoryBytes": 3500000000},
      "features": {"contextWindow": 32768, "tools": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "tools", "multilingual", "recommended"]
    },
    {
      "id": "qwen3-1.7b-q8",
      "displayName": "Qwen3 1.7B (Q8_0)",
      "description": "A small, fast chat model for a laptop or a computer without a GPU. Good for short answers, summaries and translation of simple text.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "Qwen3-1.7B-Q8_0.gguf", "url": "https://huggingface.co/Qwen/Qwen3-1.7B-GGUF/resolve/main/Qwen3-1.7B-Q8_0.gguf", "size": 2170000000}],
      "requires": {"memoryBytes": 3000000000, "gpuMemoryBytes": 2600000000},
      "features": {"contextWindow": 32768, "tools": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "small", "multilingual"]
    },
    {
      "id": "qwen3-8b-q4",
      "displayName": "Qwen3 8B (Q4_K_M)",
      "description": "A stronger chat model for a computer with 16 GB of memory or a GPU with 8 GB. Better reasoning and writing than the 4B model.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "Qwen3-8B-Q4_K_M.gguf", "url": "https://huggingface.co/Qwen/Qwen3-8B-GGUF/resolve/main/Qwen3-8B-Q4_K_M.gguf", "size": 5027784384}],
      "requires": {"memoryBytes": 7500000000, "gpuMemoryBytes": 6500000000},
      "features": {"contextWindow": 32768, "tools": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "tools", "multilingual"]
    },
    {
      "id": "qwen3-14b-q4",
      "displayName": "Qwen3 14B (Q4_K_M)",
      "description": "A larger chat model for a computer with 16 GB of memory or a GPU with 16 GB. More careful reasoning and writing than the 8B model.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "Qwen3-14B-Q4_K_M.gguf", "url": "https://huggingface.co/Qwen/Qwen3-14B-GGUF/resolve/main/Qwen3-14B-Q4_K_M.gguf", "sha256": "500a8806e85ee9c83f3ae08420295592451379b4f8cf2d0f41c15dffeb6b81f0", "size": 9001752960}],
      "requires": {"memoryBytes": 11500000000, "gpuMemoryBytes": 11000000000},
      "features": {"contextWindow": 40960, "tools": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "tools", "multilingual"]
    },
    {
      "id": "qwen3.6-35b-a3b-q4",
      "displayName": "Qwen3.6 35B A3B (Q4_K_M, vision)",
      "description": "A large model that uses only a part of itself for each word, so it stays quick without a big GPU. Reasons well and looks at pictures; for a computer with 32 GB of memory.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [
        {"name": "Qwen3.6-35B-A3B-Q4_K_M.gguf", "url": "https://huggingface.co/ggml-org/Qwen3.6-35B-A3B-GGUF/resolve/main/Qwen3.6-35B-A3B-Q4_K_M.gguf", "sha256": "f4ffe03c9139e6a905a5d346f77d9fabdd179367c3280dfd005d1e75ca5ed8c8", "size": 20542732576},
        {"name": "mmproj-Qwen3.6-35B-A3B-Q8_0.gguf", "url": "https://huggingface.co/ggml-org/Qwen3.6-35B-A3B-GGUF/resolve/main/mmproj-Qwen3.6-35B-A3B-Q8_0.gguf", "sha256": "904cbf8c8e876220066ab3bf676c7efa40f3da372276fdaf8b01d2fb2a37a51d", "size": 614194304}
      ],
      "requires": {"memoryBytes": 23000000000, "gpuMemoryBytes": 22500000000},
      "features": {"contextWindow": 262144, "tools": true, "vision": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "tools", "multilingual", "vision", "large"]
    },
    {
      "id": "qwen4-35b-a3b-q4",
      "displayName": "Qwen4 35B A3B (Q4_K_M, vision)",
      "description": "The newest and largest Qwen here. It uses only a part of itself for each word, so it stays quick without a big GPU. Reasons well, calls tools and looks at pictures; for a computer with 64 GB of memory.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [
        {"name": "Qwen4-35B-A3B-Q4_K_M-00001-of-00003.gguf", "url": "https://huggingface.co/ggml-org/Qwen4-35B-A3B-GGUF/resolve/main/Qwen4-35B-A3B-Q4_K_M-00001-of-00003.gguf", "sha256": "3541f3a49fa532033534566924d059f408365636fb0bb7e43743e3a1868e972c", "size": 10948032},
        {"name": "Qwen4-35B-A3B-Q4_K_M-00002-of-00003.gguf", "url": "https://huggingface.co/ggml-org/Qwen4-35B-A3B-GGUF/resolve/main/Qwen4-35B-A3B-Q4_K_M-00002-of-00003.gguf", "sha256": "5adee87dac6970b651dae0221d822f8ffbe99f3dbd49b9f654c750ae091a0634", "size": 27989660224},
        {"name": "Qwen4-35B-A3B-Q4_K_M-00003-of-00003.gguf", "url": "https://huggingface.co/ggml-org/Qwen4-35B-A3B-GGUF/resolve/main/Qwen4-35B-A3B-Q4_K_M-00003-of-00003.gguf", "sha256": "70d8ede707bb6c36bdd91c3d728b76378e61a991177cdcc7b65bee70dde5f5e7", "size": 4897230240},
        {"name": "mmproj-Qwen4-35B-A3B-Q8_0.gguf", "url": "https://huggingface.co/ggml-org/Qwen4-35B-A3B-GGUF/resolve/main/mmproj-Qwen4-35B-A3B-Q8_0.gguf", "sha256": "a9a7a9f782a7865bf7df063814d0c7914d4c726979c397f9bcad7bd8a79cc491", "size": 614194208}
      ],
      "requires": {"memoryBytes": 37000000000, "gpuMemoryBytes": 36500000000},
      "features": {"contextWindow": 1048576, "tools": true, "vision": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "tools", "multilingual", "vision", "large"]
    },
    {
      "id": "qwen3.8-27b-q4",
      "displayName": "Qwen3.8 27B (Q4_K_M, vision)",
      "description": "The strongest Qwen model here, for hard questions and long texts. It also looks at pictures. Best on a GPU with 24 GB or more; slow on a computer without one.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [
        {"name": "Qwen3.8-27B-Q4_K_M.gguf", "url": "https://huggingface.co/lmstudio-community/Qwen3.8-27B-GGUF/resolve/main/Qwen3.8-27B-Q4_K_M.gguf", "sha256": "e00082f779fa385cee8c68a3ec8833a75778cc87272240b942f74e0b8243e520", "size": 16810714336},
        {"name": "mmproj-Qwen3.8-27B-BF16.gguf", "url": "https://huggingface.co/lmstudio-community/Qwen3.8-27B-GGUF/resolve/main/mmproj-Qwen3.8-27B-BF16.gguf", "sha256": "97ba9d70e7407f08c880def231fd360a312c76d0053387733f10dcf6affd75a1", "size": 931145856}
      ],
      "requires": {"memoryBytes": 20500000000, "gpuMemoryBytes": 20000000000},
      "features": {"contextWindow": 262144, "tools": true, "vision": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "tools", "multilingual", "vision", "large"]
    },
    {
      "id": "muse-glimmer-1.5-30b-q4",
      "displayName": "Muse Glimmer 1.5 30B (Q4_K)",
      "description": "Meta's model for programming and for work in many steps with tools. Thinks briefly before it answers. Best on a GPU with 24 GB; slow on a computer without one. Text only here.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "Muse-Glimmer-1.5-30B-INT4-Q4_K.gguf", "url": "https://huggingface.co/meta-models/Muse-Glimmer-1.5-30B-GGUF/resolve/main/Muse-Glimmer-1.5-30B-INT4-Q4_K.gguf", "sha256": "ded20b3bb3e98b9872a53e6e4c59b4b2e4c77d793c9559ac5c534d415addeb91", "size": 15686273440}],
      "requires": {"memoryBytes": 18000000000, "gpuMemoryBytes": 17500000000},
      "features": {"contextWindow": 1048576, "tools": true},
      "engineArgs": ["--ctx-size", "8192", "--reasoning-effort", "low"],
      "tags": ["chat", "code", "tools", "large"]
    },
    {
      "id": "qwen3-coder-30b-a3b-q4",
      "displayName": "Qwen3 Coder 30B A3B Instruct (Q4_K_M)",
      "description": "Made for writing, explaining and changing source code, and for calling tools. Quick for its size; for a computer with 32 GB of memory.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "Qwen3-Coder-30B-A3B-Instruct-Q4_K_M.gguf", "url": "https://huggingface.co/ggml-org/Qwen3-Coder-30B-A3B-Instruct-GGUF/resolve/main/Qwen3-Coder-30B-A3B-Instruct-Q4_K_M.gguf", "sha256": "f6050b4da22869aa3fb9d94bb3314e9fc5a027d4741c1f97761c387d6b2b2335", "size": 17988419552}],
      "requires": {"memoryBytes": 21000000000, "gpuMemoryBytes": 19500000000},
      "features": {"contextWindow": 262144, "tools": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["code", "tools", "large"]
    },
    {
      "id": "qwen3-vl-4b-q4",
      "displayName": "Qwen3-VL 4B Instruct (Q4_K_M, vision)",
      "description": "Looks at pictures and answers questions about them: photos, scanned pages, tables and screenshots, in many languages. Also a general chat model.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [
        {"name": "Qwen3VL-4B-Instruct-Q4_K_M.gguf", "url": "https://huggingface.co/Qwen/Qwen3-VL-4B-Instruct-GGUF/resolve/main/Qwen3VL-4B-Instruct-Q4_K_M.gguf", "sha256": "66358cb18bb6b3b1b6675aa412c7a88ef01d228f481184d13668e5201c730a0a", "size": 2497281664},
        {"name": "mmproj-Qwen3VL-4B-Instruct-Q8_0.gguf", "url": "https://huggingface.co/Qwen/Qwen3-VL-4B-Instruct-GGUF/resolve/main/mmproj-Qwen3VL-4B-Instruct-Q8_0.gguf", "sha256": "30ba2c7dd3127a4561b6cba9d13d0f711c91bdb38742e2f56d73c8cb596bd06d", "size": 453974304}
      ],
      "requires": {"memoryBytes": 5500000000, "gpuMemoryBytes": 4800000000},
      "features": {"contextWindow": 262144, "tools": true, "vision": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "vision", "tools", "multilingual"]
    },
    {
      "id": "qwen3-vl-2b-q4",
      "displayName": "Qwen3-VL 2B Instruct (Q4_K_M, vision)",
      "description": "The smallest model here that looks at pictures. For a laptop or a computer with 8 GB of memory.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [
        {"name": "Qwen3VL-2B-Instruct-Q4_K_M.gguf", "url": "https://huggingface.co/Qwen/Qwen3-VL-2B-Instruct-GGUF/resolve/main/Qwen3VL-2B-Instruct-Q4_K_M.gguf", "sha256": "089d75c52f4b7ffc56ba998ffc50aae89fcafc755f9e7208aacca281dca6c2ae", "size": 1107409952},
        {"name": "mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf", "url": "https://huggingface.co/Qwen/Qwen3-VL-2B-Instruct-GGUF/resolve/main/mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf", "sha256": "f9a68fabba69c3b81e153367b2c7521030b0fa8bb0de400c9599c8e6725f9c82", "size": 445053216}
      ],
      "requires": {"memoryBytes": 3500000000, "gpuMemoryBytes": 3000000000},
      "features": {"contextWindow": 262144, "tools": true, "vision": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "vision", "small", "multilingual"]
    },
    {
      "id": "qwen3-vl-8b-q4",
      "displayName": "Qwen3-VL 8B Instruct (Q4_K_M, vision)",
      "description": "A larger model for pictures than the 4B one, for small print and dense tables. For a computer with 16 GB of memory or a GPU with 12 GB.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [
        {"name": "Qwen3VL-8B-Instruct-Q4_K_M.gguf", "url": "https://huggingface.co/Qwen/Qwen3-VL-8B-Instruct-GGUF/resolve/main/Qwen3VL-8B-Instruct-Q4_K_M.gguf", "sha256": "67d1659bfe71b89d50b45a4ad1a9e5b997e5bb16ce5da66a6a6167abd569e9e2", "size": 5027784800},
        {"name": "mmproj-Qwen3VL-8B-Instruct-Q8_0.gguf", "url": "https://huggingface.co/Qwen/Qwen3-VL-8B-Instruct-GGUF/resolve/main/mmproj-Qwen3VL-8B-Instruct-Q8_0.gguf", "sha256": "c6ba85508d82f42590e6eb77d5340369ab6fecf107a7561d809523d8aa5f3bfd", "size": 752289728}
      ],
      "requires": {"memoryBytes": 8500000000, "gpuMemoryBytes": 7700000000},
      "features": {"contextWindow": 262144, "tools": true, "vision": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "vision", "tools", "multilingual"]
    },
    {
      "id": "gemma-3-4b-it-q4",
      "displayName": "Gemma 3 4B Instruct (Q4_K_M, vision)",
      "description": "A chat model that also looks at images. Google's Gemma terms apply.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Gemma Terms of Use",
      "files": [
        {"name": "gemma-3-4b-it-Q4_K_M.gguf", "url": "https://huggingface.co/ggml-org/gemma-3-4b-it-GGUF/resolve/main/gemma-3-4b-it-Q4_K_M.gguf", "size": 2490000000},
        {"name": "mmproj-model-f16.gguf", "url": "https://huggingface.co/ggml-org/gemma-3-4b-it-GGUF/resolve/main/mmproj-model-f16.gguf", "size": 851000000}
      ],
      "requires": {"memoryBytes": 5000000000, "gpuMemoryBytes": 4500000000},
      "features": {"contextWindow": 32768, "vision": true},
      "engineArgs": ["--ctx-size", "8192"],
      "tags": ["chat", "vision"]
    },
    {
      "id": "gemma-4-e4b-it-q4",
      "displayName": "Gemma 4 E4B Instruct (Q4_0)",
      "description": "Google's small multilingual model, answering at once (its thinking step is off). Good translation between the major languages on a laptop; about 8 GB of memory.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "gemma-4-E4B-it-Q4_0.gguf", "url": "https://huggingface.co/ggml-org/gemma-4-E4B-it-GGUF/resolve/main/gemma-4-E4B-it-Q4_0.gguf", "sha256": "a555b900214b477d8880e7832e0b8925e139b0159640036b09fe472b6f2097f2", "size": 4590807392}],
      "requires": {"memoryBytes": 8000000000, "gpuMemoryBytes": 6000000000},
      "features": {"contextWindow": 131072},
      "engineArgs": ["--ctx-size", "8192", "--reasoning", "off"],
      "tags": ["chat", "multilingual", "translation"]
    },
    {
      "id": "gemma-4-e2b-it-q4",
      "displayName": "Gemma 4 E2B Instruct (Q4_0)",
      "description": "The smallest Gemma 4, answering at once (its thinking step is off). The fastest translation, for live conversation or a computer with 8 GB.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "gemma-4-E2B-it-Q4_0.gguf", "url": "https://huggingface.co/ggml-org/gemma-4-E2B-it-GGUF/resolve/main/gemma-4-E2B-it-Q4_0.gguf", "sha256": "8e30dff3ac4c8434c49a7036fa15564bdbb6044e42bf04550bf1a096ad7e6a52", "size": 2841481184}],
      "requires": {"memoryBytes": 5000000000, "gpuMemoryBytes": 4000000000},
      "features": {"contextWindow": 131072},
      "engineArgs": ["--ctx-size", "8192", "--reasoning", "off"],
      "tags": ["chat", "small", "multilingual", "translation"]
    },
    {
      "id": "gemma-4-12b-it-q4",
      "displayName": "Gemma 4 12B Instruct (Q4_0)",
      "description": "A larger Gemma 4, answering at once (its thinking step is off). More careful translation and writing; for a computer with 24 GB of memory or a GPU with 12 GB.",
      "capability": "textllm",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "gemma-4-12B-it-Q4_0.gguf", "url": "https://huggingface.co/ggml-org/gemma-4-12B-it-GGUF/resolve/main/gemma-4-12B-it-Q4_0.gguf", "sha256": "3712b9bd32cae83a22f67ee7a4466d8d7a4f21646ac8a07d19bf9418e8767a70", "size": 7219673216}],
      "requires": {"memoryBytes": 14000000000, "gpuMemoryBytes": 9500000000},
      "features": {"contextWindow": 262144},
      "engineArgs": ["--ctx-size", "8192", "--reasoning", "off"],
      "tags": ["chat", "multilingual", "translation"]
    },
    {
      "id": "qwen3-embedding-0.6b-q8",
      "displayName": "Qwen3 Embedding 0.6B (Q8_0)",
      "description": "Text embeddings for search and similarity, in many languages. 1024 dimensions.",
      "capability": "embeddings",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "Qwen3-Embedding-0.6B-Q8_0.gguf", "url": "https://huggingface.co/Qwen/Qwen3-Embedding-0.6B-GGUF/resolve/main/Qwen3-Embedding-0.6B-Q8_0.gguf", "size": 640000000}],
      "requires": {"memoryBytes": 1500000000, "gpuMemoryBytes": 1000000000},
      "features": {"contextWindow": 32768, "embeddingDimensions": 1024},
      "engineArgs": ["--ctx-size", "8192", "--pooling", "last"],
      "tags": ["embeddings", "multilingual", "recommended"]
    },
    {
      "id": "nomic-embed-text-v1.5-q8",
      "displayName": "Nomic Embed Text v1.5 (Q8_0)",
      "description": "A small, fast English embedding model. 768 dimensions, truncatable.",
      "capability": "embeddings",
      "engine": "llama-server",
      "license": "Apache-2.0",
      "files": [{"name": "nomic-embed-text-v1.5.Q8_0.gguf", "url": "https://huggingface.co/nomic-ai/nomic-embed-text-v1.5-GGUF/resolve/main/nomic-embed-text-v1.5.Q8_0.gguf", "size": 146000000}],
      "requires": {"memoryBytes": 600000000, "gpuMemoryBytes": 300000000},
      "features": {"contextWindow": 8192, "embeddingDimensions": 768},
      "engineArgs": ["--ctx-size", "8192", "--pooling", "mean"],
      "tags": ["embeddings", "small"]
    },
    {
      "id": "whisper-small",
      "displayName": "Whisper Small",
      "description": "Speech to text in about 100 languages, for recordings and the sound of videos. A good balance of accuracy and speed on a computer without a GPU.",
      "capability": "speechtotext",
      "engine": "whisper-server",
      "license": "MIT",
      "files": [{"name": "ggml-small.bin", "url": "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.bin", "size": 488636416}],
      "requires": {"memoryBytes": 1000000000},
      "tags": ["speech", "multilingual", "recommended"]
    },
    {
      "id": "whisper-base",
      "displayName": "Whisper Base",
      "description": "Small and fast speech to text in about 100 languages. Less accurate than Whisper Small; for an older or smaller computer.",
      "capability": "speechtotext",
      "engine": "whisper-server",
      "license": "MIT",
      "files": [{"name": "ggml-base.bin", "url": "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base.bin", "size": 148897792}],
      "requires": {"memoryBytes": 500000000},
      "tags": ["speech", "multilingual", "small"]
    },
    {
      "id": "whisper-large-v3-turbo-q5",
      "displayName": "Whisper Large v3 Turbo (Q5_0)",
      "description": "The most accurate local speech to text, in about 100 languages. Slower: best on a computer with 8 cores or more.",
      "capability": "speechtotext",
      "engine": "whisper-server",
      "license": "MIT",
      "files": [{"name": "ggml-large-v3-turbo-q5_0.bin", "url": "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin", "size": 573571072}],
      "requires": {"memoryBytes": 1600000000},
      "tags": ["speech", "multilingual"]
    },
    {
      "id": "flux2-klein-4b-q4",
      "displayName": "FLUX.2 klein 4B (Q4_K_M)",
      "description": "Makes pictures from a description and changes pictures you give it. For a computer with 16 GB of memory; a graphics card makes it many times faster. It shares a file with Qwen3 4B, so with that installed 2.7 GB are downloaded.",
      "capability": "imagegen",
      "engine": "sd-server",
      "license": "Apache-2.0",
      "files": [
        {"name": "flux-2-klein-4b-Q4_K_M.gguf", "url": "https://huggingface.co/unsloth/FLUX.2-klein-4B-GGUF/resolve/main/flux-2-klein-4b-Q4_K_M.gguf", "sha256": "0b25d143c8469b342bc5af3bce92b783bf6b0636d285f7b2f75e38af63af9a15", "size": 2604311104},
        {"name": "Qwen3-4B-Q4_K_M.gguf", "url": "https://huggingface.co/Qwen/Qwen3-4B-GGUF/resolve/main/Qwen3-4B-Q4_K_M.gguf", "sha256": "7485fe6f11af29433bc51cab58009521f205840f5b4ae3a32fa7f92e8534fdf5", "size": 2497280256, "role": "textencoder"},
        {"name": "full_encoder_small_decoder.safetensors", "url": "https://huggingface.co/black-forest-labs/FLUX.2-small-decoder/resolve/main/full_encoder_small_decoder.safetensors", "sha256": "ea4273f02d1fafbf8e1d1c2cf6018ed8748652eb0bf34f2dd91171f16f15ab62", "size": 249519092, "role": "vae"}
      ],
      "requires": {"memoryBytes": 8000000000, "gpuMemoryBytes": 5500000000},
      "engineArgs": ["--cfg-scale", "1.0", "--steps", "4"],
      "tags": ["images", "editing", "recommended"]
    }
  ]
})json";
}

// The topics shipped with the framework: the same document the model server
// (Server/UltraAIModelServer) is seeded with - its tests compare the two.
const char* BuiltinTopicsJson() {
    return R"json({
  "formatVersion": 1,
  "published": "2027-01-01",
  "topics": [
    {
      "id": "chat",
      "name": "General chat",
      "description": "Conversations, questions and answers, writing help.",
      "capability": "textllm",
      "models": [{"id": "qwen3-4b-q4", "default": true}, {"id": "qwen3-8b-q4"}, {"id": "qwen3-14b-q4"}, {"id": "qwen3.6-35b-a3b-q4"}, {"id": "qwen4-35b-a3b-q4"}, {"id": "qwen3.8-27b-q4"}, {"id": "muse-glimmer-1.5-30b-q4"}, {"id": "qwen3-1.7b-q8"}, {"id": "gemma-3-4b-it-q4"}]
    },
    {
      "id": "code",
      "name": "Programming",
      "description": "Writing, explaining and fixing source code.",
      "capability": "textllm",
      "models": [{"id": "qwen3-8b-q4", "default": true}, {"id": "qwen3-coder-30b-a3b-q4"}, {"id": "muse-glimmer-1.5-30b-q4"}, {"id": "qwen3.8-27b-q4"}, {"id": "qwen3-14b-q4"}, {"id": "qwen3-4b-q4"}]
    },
    {
      "id": "translation",
      "name": "Translation",
      "description": "Translating text between languages.",
      "capability": "textllm",
      "models": [{"id": "qwen3-4b-q4", "default": true}, {"id": "gemma-4-e4b-it-q4"}, {"id": "gemma-4-12b-it-q4"}, {"id": "gemma-4-e2b-it-q4"}, {"id": "qwen3-8b-q4"}, {"id": "qwen3-1.7b-q8"}]
    },
    {
      "id": "summary",
      "name": "Summaries",
      "description": "Shortening documents, mails and web pages.",
      "capability": "textllm",
      "models": [{"id": "qwen3-1.7b-q8", "default": true}, {"id": "qwen3-4b-q4"}]
    },
    {
      "id": "vision",
      "name": "Pictures and documents",
      "description": "Describing pictures and reading scanned pages.",
      "capability": "textllm",
      "models": [{"id": "gemma-3-4b-it-q4", "default": true}, {"id": "qwen3-vl-4b-q4"}, {"id": "qwen3-vl-8b-q4"}, {"id": "qwen3-vl-2b-q4"}, {"id": "qwen3.6-35b-a3b-q4"}, {"id": "qwen4-35b-a3b-q4"}, {"id": "qwen3.8-27b-q4"}]
    },
    {
      "id": "search",
      "name": "Search and similarity",
      "description": "Embeddings for finding related text.",
      "capability": "embeddings",
      "models": [{"id": "qwen3-embedding-0.6b-q8", "default": true}, {"id": "nomic-embed-text-v1.5-q8"}]
    },
    {
      "id": "transcription",
      "name": "Transcription",
      "description": "Turning recordings and the sound of videos into text.",
      "capability": "speechtotext",
      "models": [{"id": "whisper-small", "default": true}, {"id": "whisper-base"}, {"id": "whisper-large-v3-turbo-q5"}]
    },
    {
      "id": "images",
      "name": "Making pictures",
      "description": "Pictures from a description, and changes to pictures you have.",
      "capability": "imagegen",
      "models": [{"id": "flux2-klein-4b-q4", "default": true}]
    }
  ]
})json";
}

} // namespace local_detail
} // namespace UltraAI
