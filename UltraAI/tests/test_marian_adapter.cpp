// UltraAI/tests/test_marian_adapter.cpp
// The offline translator. Most of it runs on a made-up model of a few hundred
// numbers that this file writes: its words mean nothing, but every step from
// the files to a translation is taken. The checks on Mozilla's real models
// run when ULTRAAI_TEST_MARIAN_MODELS names a folder that
// scripts/fetch_translation_models.py filled; else that part says SKIP.
//
// Uses plain asserts so the test suite has no third-party dependency.

#include "UltraAI.h"
#include "UltraAIMarianTranslator.h"
#include "UltraAIOwnUse.h"

#include "MarianClockTimes.h"
#include "MarianInt8Kernel.h"
#include "MarianLanguageGuess.h"
#include "MarianMessageText.h"
#include "MarianModelFile.h"
#include "MarianModels.h"
#include "MarianNetwork.h"
#include "MarianVocabulary.h"

#include "../../UltraCanvas/include/UltraCanvasPathUtf8.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using namespace UltraAI;
using namespace UltraAI::Marian;
namespace fs = std::filesystem;

namespace {

#define EXPECT_TRUE(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __FILE__ << ":" \
                  << __LINE__ << std::endl; std::abort(); } \
} while (0)

void ExpectText(const std::string& got, const std::string& want, int line) {
    if (got == want) return;
    std::cerr << "FAIL at line " << line << "\n  got  [" << got << "]\n  want [" << want << "]" << std::endl;
    std::abort();
}
#define EXPECT_TEXT(got, want) ExpectText((got), (want), __LINE__)

// ===== The made-up model =====

constexpr size_t kWidth = 8, kWide = 16;

template <typename T> void Put(std::vector<char>& out, T value) {
    const char* at = reinterpret_cast<const char*>(&value);
    out.insert(out.end(), at, at + sizeof(T));
}

struct MadeUpModel {
    struct Item { std::string name; uint64_t type; std::vector<int32_t> shape; std::vector<char> data; };
    std::vector<Item> items;
    std::mt19937 random{7};

    // Not std::uniform_*_distribution: each library has its own.
    int Whole(int lowest, int highest) {
        return lowest + static_cast<int>(random() % static_cast<unsigned>(highest - lowest + 1));
    }
    void Floats(const std::string& name, size_t count, float around, float spread) {
        Item item{name, 0x404, {1, static_cast<int32_t>(count)}, {}};
        for (size_t i = 0; i < count; ++i) {
            Put(item.data, around + spread * static_cast<float>(Whole(-100, 100)) / 100.0f);
        }
        items.push_back(std::move(item));
    }
    void Matrix(const std::string& name, size_t inputs, size_t outputs) {
        Item item{name, 0x4101, {static_cast<int32_t>(inputs), static_cast<int32_t>(outputs)}, {}};
        for (size_t i = 0; i < inputs * outputs; ++i) item.data.push_back(static_cast<char>(Whole(-127, 127)));
        Put(item.data, 100.0f);
        items.push_back(std::move(item));
        if (name.find("Wemb") == std::string::npos) Floats(name + "_QuantMultA", 1, 20.0f, 0.0f);
    }
    void Attention(const std::string& p) {
        for (const char* part : {"q", "k", "v", "o"}) {
            Matrix(p + "_W" + part, kWidth, kWidth);
            Floats(p + "_b" + part, kWidth, 0.0f, 0.1f);
        }
        Normalisation(p + "_Wo");
    }
    void FeedForward(const std::string& p) {
        Matrix(p + "_W1", kWidth, kWide);
        Floats(p + "_b1", kWide, 0.0f, 0.1f);
        Matrix(p + "_W2", kWide, kWidth);
        Floats(p + "_b2", kWidth, 0.0f, 0.1f);
        Normalisation(p + "_ffn");
    }
    void Normalisation(const std::string& p) {
        Floats(p + "_ln_scale", kWidth, 1.0f, 0.1f);
        Floats(p + "_ln_bias", kWidth, 0.0f, 0.1f);
    }

    std::vector<char> Bytes() const {
        std::vector<char> out;
        Put<uint64_t>(out, 1);
        Put<uint64_t>(out, items.size());
        for (const Item& i : items) {
            Put<uint64_t>(out, i.name.size() + 1);
            Put<uint64_t>(out, i.type);
            Put<uint64_t>(out, i.shape.size());
            Put<uint64_t>(out, i.data.size());
        }
        for (const Item& i : items) out.insert(out.end(), i.name.c_str(), i.name.c_str() + i.name.size() + 1);
        for (const Item& i : items) for (int32_t s : i.shape) Put(out, s);
        Put<uint64_t>(out, 5);
        out.insert(out.end(), 5, '\0');
        for (const Item& i : items) out.insert(out.end(), i.data.begin(), i.data.end());
        return out;
    }
};

// `source`: the size of the other vocabulary, where there is one for each language.
std::vector<char> MakeModel(size_t vocabulary, const std::string& cell = "ssru", size_t source = 0) {
    MadeUpModel m;
    const std::string config =
        "dec-cell: " + cell + "\ndec-depth: 1\ndim-emb: 8\ndim-vocabs:\n  - 9\nenc-depth: 1\n"
        "tied-embeddings-all: " + (source ? "false\ntied-embeddings: true" : "true") + "\ntransformer-decoder-autoreg: rnn\ntransformer-dim-ffn: 16\n"
        "transformer-ffn-activation: relu\ntransformer-ffn-depth: 2\ntransformer-heads: 2\n"
        "transformer-no-projection: false\ntransformer-postprocess: dan\n"
        "transformer-postprocess-top: \"\"\ntransformer-preprocess: \"\"\n"
        "transformer-rnn-projection: false\ntransformer-tied-layers:\n  []\n"
        "transformer-train-position-embeddings: false\ntype: transformer\n";
    // The list is written on the key's own line in real files.
    std::string fixed = config;
    fixed.replace(fixed.find("layers:\n  []"), 12, "layers: []");
    m.items.push_back({"special:model.yml", 0x101, {static_cast<int32_t>(fixed.size() + 1)},
                       std::vector<char>(fixed.c_str(), fixed.c_str() + fixed.size() + 1)});
    if (source) {
        m.Matrix("encoder_Wemb", source, kWidth);
        m.Matrix("decoder_Wemb", vocabulary, kWidth);
        m.items.push_back({"decoder_Wemb_QuantMultA", 0x4101, {1, 1}, {127}});
        Put(m.items.back().data, 6.35f);        // 20, in 8 bits
    } else {
        m.Matrix("Wemb", vocabulary, kWidth);
        m.Floats("none_QuantMultA", 1, 20.0f, 0.0f);
    }
    m.Floats("decoder_ff_logit_out_b", vocabulary, 0.0f, 0.5f);
    m.Attention("encoder_l1_self");
    m.FeedForward("encoder_l1_ffn");
    m.Matrix("decoder_l1_rnn_W", kWidth, kWidth);
    m.Matrix("decoder_l1_rnn_Wf", kWidth, kWidth);
    m.Floats("decoder_l1_rnn_bf", kWidth, 0.0f, 0.1f);
    m.Normalisation("decoder_l1_rnn_ffn");
    m.Attention("decoder_l1_context");
    m.FeedForward("decoder_l1_ffn");
    return m.Bytes();
}

void PutField(std::vector<char>& out, int field, const std::vector<char>& bytes) {
    EXPECT_TRUE(bytes.size() < 128);
    out.push_back(static_cast<char>(field << 3 | 2));
    out.push_back(static_cast<char>(bytes.size()));
    out.insert(out.end(), bytes.begin(), bytes.end());
}

// kinds: 1 a word, 2 unknown, 3 control, 4 a signal, 6 one byte
std::vector<char> MakeVocabulary(char modelType = 1) {
    const struct { const char* text; float score; char kind; } pieces[] = {
        {"</s>", 0, 3}, {"<unk>", 0, 2}, {"__start__", 0, 4}, {"<0xF0>", 0, 6}, {"<0x9F>", 0, 6},
        {"\xE2\x96\x81", -2, 1}, {"\xE2\x96\x81" "ab", -3, 1}, {"\xE2\x96\x81" "a", -2, 1},
        {"b", -2, 1}, {"bc", -4, 1}, {"c", -3, 1}, {"\xC3\xBC", -3, 1}};
    std::vector<char> out;
    for (const auto& p : pieces) {
        std::vector<char> piece;
        PutField(piece, 1, std::vector<char>(p.text, p.text + std::strlen(p.text)));
        piece.push_back(2 << 3 | 5);
        Put(piece, p.score);
        piece.push_back(3 << 3 | 0);
        piece.push_back(p.kind);
        PutField(out, 1, piece);
    }
    PutField(out, 2, {3 << 3 | 0, modelType});
    return out;
}
constexpr size_t kVocabularySize = 12;

void WriteFile(const fs::path& path, const std::vector<char>& bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary).write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
}

TranslateResponse Translate(ITranslator& translator, const std::string& source, const std::string& target,
                            const std::string& text) {
    TranslateRequest request;
    request.sourceLanguage = source;
    request.targetLanguage = target;
    request.texts = {text};
    return translator.Translate(request);
}

// ===== Which language a message is in =====

void TestLanguageGuess() {
    // Not the messages the figures in MarianLanguageGuess.cpp were tried on.
    struct Sample { const char* language; const char* text; };
    const Sample samples[] = {
        {"de", "Der Zug fällt aus"}, {"de", "Lass uns telefonieren"}, {"de", "Hast du den Schlüssel?"},
        {"de", "Vergiss nicht die Tickets"}, {"de", "Feierabend!"}, {"de", "WETTER IST MIES"},
        {"en", "The train is cancelled"}, {"en", "Can you bring milk?"}, {"en", "Mum arrives at eight"},
        {"en", "Don\u2019t forget the tickets"}, {"en", "Looking forward to it"},
        {"es", "¿Puedes traer leche?"}, {"es", "Nos vemos el sábado"}, {"es", "Qué tontería"},
        {"es", "Han cambiado la reunión"}, {"pt", "Podes trazer leite?"}, {"pt", "Está chovendo aí?"},
        {"pt", "A reunião foi adiada"}, {"pt", "Mal posso esperar"},
        {"fr", "Le train est annulé"}, {"fr", "On s'appelle"}, {"fr", "N'importe quoi"},
        {"fr", "Il pleut chez vous ?"}, {"ru", "Поезд отменили"}, {"ru", "Это было смешно"},
        {"ru", "НЕ ЗАБУДЬ БИЛЕТЫ"}, {"ru", "Погода ужасная"},
        {"ru", "Дорогая, я приеду завтра в восемь вечера"},      // "ь" at a word's end: not Bulgarian
        {"it", "Puoi portare il latte?"}, {"nl", "Heb je de sleutel?"}, {"uk", "Мама приїде о восьмій"},
        {"sv", "Vi ses på lördag"}, {"pl", "Dziękuję, wszystko dobrze"}, {"cs", "Přijdeš dneska večer?"},
        {"da", "Hvad laver du nu?"}, {"nb", "Hva skjer på fredag?"}, {"fi", "Tuletko tänään käymään?"},
        {"hu", "Mikor érsz haza?"}, {"ro", "Când ajungi acasă?"}, {"ca", "Quan arribes a casa?"},
        {"id", "Kapan kamu pulang?"}, {"el", "Πότε θα έρθεις;"}, {"vi", "Khi nào em về nhà?"},
        {"tr", "Eve ne zaman geliyorsun?"}, {"ar", "متى ستعود إلى البيت؟"}, {"he", "מתי אתה חוזר?"},
        {"hi", "तुम घर कब आओगे?"}, {"ko", "언제 집에 와?"}, {"th", "จะกลับบ้านเมื่อไหร่"},
        // Japanese and Chinese, by the characters they write with.
        {"ja", "もう家に着いた？"}, {"ja", "了解"}, {"ja", "大丈夫"}, {"ja", "電車遅延中"},
        {"zh-Hans", "你到家了吗"}, {"zh-Hans", "你好"}, {"zh-Hans", "我睡着了"}, {"zh-Hans", "明天去KTV吗"},
        {"zh-Hant", "你到家了嗎"}, {"zh-Hant", "謝謝"}, {"zh-Hant", "我睡著了"}, {"zh-Hant", "你喺邊度"},
        {"en", "Let's try the 寿司 place tonight"},
        // One word is enough of a language alone in its script.
        {"el", "Ναι"}, {"he", "כן"}, {"ko", "네"}, {"th", "ค่ะ"},
        // Languages without models are themselves, not their neighbours.
        {"sk", "Kedy prídeš domov?"}, {"hr", "Kada dolaziš kući?"}, {"fa", "کی میای خونه؟"},
        {"ur", "تم گھر کب آؤ گے؟"}, {"mr", "तू घरी कधी येणार आहेस?"}, {"bg", "Кога ще се прибереш вкъщи?"},
    };
    for (const Sample& sample : samples) EXPECT_TEXT(GuessLanguage(sample.text), std::string(sample.language));

    // Nothing to go by, or what several languages write.
    for (const char* text : {"", "ok", "\U0001F602\U0001F44D", "14:30", "https://www.example.com/das-ist-ein-haus",
                             "@anna", "hahaha", "jajajaja", "kkkkk", "\xFF\xFE", "გამარჯობა"})
        EXPECT_TEXT(GuessLanguage(text), std::string());
    // A link says nothing about the words beside it.
    EXPECT_TEXT(GuessLanguage("Hast du das gesehen? https://example.com/the-best-of-the-year"), std::string("de"));

    EXPECT_TRUE(HasWordsToTranslate("Ja!") && HasWordsToTranslate("\u0414\u0430") && HasWordsToTranslate("好") && HasWordsToTranslate("はい"));
    for (const char* text : {"", "14:30", "\U0001F602", "@anna", "https://example.com/haus", "、。"})
        EXPECT_TRUE(!HasWordsToTranslate(text));

    // The same person's other messages decide, unless this one is against it.
    EXPECT_TEXT(GuessLanguage("Hallo"), std::string());
    EXPECT_TEXT(GuessLanguage("Hallo", {"Wo bist du gerade?", "Ich komme gleich"}), std::string("de"));
    EXPECT_TEXT(GuessLanguage("Hallo", {"Waar ben je nu?", "Ik kom zo"}), std::string("nl"));
    EXPECT_TEXT(GuessLanguage("Не забудь билеты", {"Wo bist du gerade?"}), std::string("ru"));
    EXPECT_TEXT(GuessLanguage("ok", {"\U0001F602", ""}), std::string());
    EXPECT_TEXT(GuessLanguage("等我一下", {"你在哪裡？", "我到車站了"}), std::string("zh-Hant"));
    EXPECT_TEXT(GuessLanguage("公園前", {"今どこ？"}), std::string("ja"));
    EXPECT_TEXT(GuessLanguage("你好", {"Wo bist du gerade?"}), std::string("zh-Hans"));
    EXPECT_TEXT(GuessLanguage("Wo bist du gerade?", {"今どこ？"}), std::string("de"));

    EXPECT_TRUE(ScoreLanguages("今どこ？").size() == 3);      // no other writes with these
    const std::vector<LanguageScore> scores = ScoreLanguages("Der Zug fällt aus");
    EXPECT_TRUE(scores.size() == 41 && scores[0].language == "de" && scores[0].score > scores[1].score);
}

// ===== Fetching a language =====

void TestInstall() {
    const std::vector<std::string> languages = MarianLanguages();
    EXPECT_TRUE((languages == std::vector<std::string>{
        "ar", "ca", "cs", "da", "de", "el", "en", "es", "fi", "fr", "he", "hi", "hu", "id", "it", "ja", "ko", "nb", "nl", "pl",
        "pt", "ro", "ru", "sv", "th", "tr", "uk", "vi", "zh-Hans", "zh-Hant"}));
    for (const std::string& language : languages)
        EXPECT_TRUE((MarianLanguageBytes(language) > 30'000'000) == (language != "en"));
    EXPECT_TRUE(MarianLanguageBytes("en") == 0 && MarianLanguageBytes("sk") == 0);
    for (const auto& [tag, language] : std::vector<std::pair<const char*, const char*>>{
             {"de-AT", "de"}, {"pt-BR", "pt"}, {"ja", "ja"}, {"zh", "zh-Hans"}, {"zh-CN", "zh-Hans"}, {"zh-SG", "zh-Hans"},
             {"zh-Hans-CN", "zh-Hans"}, {"zh-TW", "zh-Hant"}, {"zh-HK", "zh-Hant"}, {"zh-Hant", "zh-Hant"}, {"zh-Hant-TW", "zh-Hant"}, {"", ""}})
        EXPECT_TEXT(MarianLanguageOf(tag), language);
    EXPECT_TRUE(MarianLanguageBytes("de") > 60'000'000 && MarianLanguageBytes("de") < 70'000'000);

    const fs::path folder = fs::temp_directory_path() / UltraCanvas::PathFromUtf8("ultraai-marian-modèles");
    fs::remove_all(folder);
    const std::string root = UltraCanvas::PathToUtf8(folder);
    EXPECT_TRUE(HasMarianLanguage(root, "en") && !HasMarianLanguage(root, "de") && !HasMarianLanguage(root, "sk"));
    EXPECT_TRUE(InstallMarianLanguage(root, "sk").code == ErrorCode::InvalidRequest);
    EXPECT_TRUE(InstallMarianLanguage(root, "en").IsOk());
    EXPECT_TRUE(!fs::exists(folder));           // English needs nothing

    MarianInstallOptions options;
    options.mirrors = {"https://models.example/translation//", "https://other.example"};
    EXPECT_TEXT(MarianDownloadHost(options), std::string("models.example, other.example"));
    if (UltraCanvas::GetEnvUtf8("ULTRAAI_MARIAN_MODEL_URL").empty())
        EXPECT_TEXT(MarianDownloadHost(), std::string("github.com, huggingface.co"));
    if (!CanInstallMarianLanguages()) {
        std::cout << "SKIP: fetching a language (no UltraNet or no UltraCrypt in this build)" << std::endl;
        return;
    }

    // A file of three letters whose SHA-256 is in every textbook.
    const ModelFileEntry entry{"de-en", "model.bin", "deen/model.bin", 3,
                               "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"};
    const fs::path part = folder / "downloads" / "ba7816bf8f01cfea414140de5dae2223.part";
    const fs::path target = folder / "de-en" / "model.bin";
    struct Call { std::string url; bool resume; };
    std::vector<Call> calls;
    std::vector<std::pair<std::string, Error>> answers;     // what each call appends, and its result
    const MarianFetchFn fetch = [&](const std::string& url, const std::string& path, bool resume,
                                    const std::function<bool(uint64_t)>& onProgress) {
        EXPECT_TRUE(calls.size() < answers.size());
        const auto& [text, error] = answers[calls.size()];
        calls.push_back({url, resume});
        std::ofstream out(UltraCanvas::PathFromUtf8(path), std::ios::binary | (resume ? std::ios::app : std::ios::trunc));
        out << text;
        out.close();
        if (error.IsOk() && !onProgress(text.size())) { Error e; e.code = ErrorCode::Cancelled; return e; }
        return error;
    };
    const auto failing = [](ErrorCode code) { Error e; e.code = code; return e; };
    MirrorList mirrors;
    mirrors.addresses = {"https://models.example"};
    mirrors.fetch = fetch;
    mirrors.patienceMs = 0;
    int sleptMs = 0;
    mirrors.sleep = [&](int ms) { sleptMs += ms; };
    const auto install = [&](bool goOn = true) {
        calls.clear();
        sleptMs = 0;
        return InstallModelFile(root, entry, mirrors, [goOn](uint64_t) { return goOn; });
    };

    // Whole in one go.
    answers = {{"abc", {}}};
    EXPECT_TRUE(install().IsOk() && calls.size() == 1 && !calls[0].resume);
    EXPECT_TEXT(calls[0].url, std::string("https://models.example/deen/model.bin"));
    EXPECT_TRUE(fs::file_size(target) == 3 && !fs::exists(part));
    fs::remove(target);

    // The line goes dead: what came is kept, and the next try goes on there.
    answers = {{"ab", failing(ErrorCode::NetworkError)}};
    EXPECT_TRUE(install().code == ErrorCode::NetworkError && fs::file_size(part) == 2 && !fs::exists(target));
    answers = {{"c", {}}};
    EXPECT_TRUE(install().IsOk() && calls[0].resume && fs::exists(target) && !fs::exists(part));
    fs::remove(target);

    // Stopped by the user: the same.
    answers = {{"a", {}}};
    EXPECT_TRUE(install(false).code == ErrorCode::Cancelled && fs::file_size(part) == 1 && !fs::exists(target));
    // What was kept does not fit what comes now: once more from the start.
    answers = {{"xx", {}}, {"abc", {}}};
    EXPECT_TRUE(install().IsOk() && calls.size() == 2 && calls[0].resume && !calls[1].resume && fs::exists(target));
    fs::remove(target);

    // Not the file it should be, and a page that says 404: neither is kept.
    answers = {{"abd", {}}};
    EXPECT_TRUE(install().code == ErrorCode::ProviderError && !fs::exists(part) && !fs::exists(target));
    answers = {{"not found", failing(ErrorCode::ProviderError)}};
    EXPECT_TRUE(install().code == ErrorCode::ProviderError && !fs::exists(part) && !fs::exists(target));

    // Asked to come back later (429): the answer's own words are not kept,
    // what was there before them is.
    answers = {{"later", failing(ErrorCode::RateLimited)}};
    EXPECT_TRUE(install().code == ErrorCode::RateLimited && !fs::exists(part));
    std::ofstream(part) << "ab";
    EXPECT_TRUE(install().code == ErrorCode::RateLimited && calls[0].resume && fs::file_size(part) == 2);
    answers = {{"c", {}}};
    EXPECT_TRUE(install().IsOk() && calls[0].resume && fs::exists(target) && !fs::exists(part));
    fs::remove(target);

    // Whole already, only not checked yet: nothing is asked for.
    std::ofstream(part) << "abc";
    answers = {};
    EXPECT_TRUE(install().IsOk() && calls.empty() && fs::exists(target));
    fs::remove(target);

    // Several addresses: the next one goes on where the one before stopped, and
    // the one that gave the file is asked first for the next.
    mirrors.addresses = {"https://one.example/a", "https://two.example/b", "https://three.example"};
    answers = {{"ab", failing(ErrorCode::NetworkError)}, {"no such file", failing(ErrorCode::ProviderError)}, {"c", {}}};
    EXPECT_TRUE(install().IsOk() && calls.size() == 3 && sleptMs == 0 && fs::file_size(target) == 3);
    EXPECT_TEXT(calls[0].url, std::string("https://one.example/a/deen/model.bin"));
    EXPECT_TEXT(calls[1].url, std::string("https://two.example/b/deen/model.bin"));
    EXPECT_TRUE(!calls[0].resume && calls[1].resume && calls[2].resume && mirrors.first == 2);
    fs::remove(target);
    answers = {{"abd", {}}, {"abc", {}}};
    EXPECT_TRUE(install().IsOk() && calls[0].url == "https://three.example/deen/model.bin" && mirrors.first == 0);
    fs::remove(target);

    // None has it: the error that passes tells more than the one that stays,
    // and says whose it is.
    const auto later = [&](const char* seconds) { Error e = failing(ErrorCode::RateLimited); e.providerCode = seconds; return e; };
    answers = {{"", failing(ErrorCode::ProviderError)}, {"", failing(ErrorCode::NetworkError)}, {"", failing(ErrorCode::ProviderError)}};
    Error error = install();
    EXPECT_TRUE(error.code == ErrorCode::NetworkError && calls.size() == 3 && sleptMs == 0);
    EXPECT_TEXT(error.providerCode, std::string("two.example"));
    answers = {{"", failing(ErrorCode::NetworkError)}, {"", failing(ErrorCode::NetworkError)}, {"", later("7")}};
    error = install();
    EXPECT_TRUE(error.code == ErrorCode::RateLimited && calls.size() == 3 && sleptMs == 0);
    EXPECT_TEXT(error.providerCode, std::string("three.example"));

    // "Too many requests": waits as long as the server that is ready first
    // says, and asks them all again.
    mirrors.patienceMs = 60000;
    answers = {{"", later("9")}, {"", later("4")}, {"", failing(ErrorCode::NetworkError)}, {"abc", {}}};
    EXPECT_TRUE(install().IsOk() && calls.size() == 4 && sleptMs == 4000 && mirrors.patienceMs == 56000);
    fs::remove(target);
    // Without a time, or with one that is none: longer each time, until the
    // patience is at its end.
    mirrors.addresses = {"https://one.example"};
    mirrors.patienceMs = 60000;
    answers = {{"", later("")}, {"", later("soon")}, {"", later("99999999")}, {"", later("-3")}, {"", later("")}};
    error = install();
    EXPECT_TRUE(error.code == ErrorCode::RateLimited && calls.size() == 5 && sleptMs == 45000);
    EXPECT_TRUE(mirrors.patienceMs == 15000);
    // Longer than that: told at once.
    answers = {{"", later("3600")}};
    EXPECT_TRUE(install().code == ErrorCode::RateLimited && calls.size() == 1 && sleptMs == 0);
    // The wait can be cancelled too.
    answers = {{"", later("5")}};
    EXPECT_TRUE(install(false).code == ErrorCode::Cancelled && calls.size() == 1 && sleptMs == 0 && !fs::exists(part));

    // Deleting a language takes its files, and leaves what is not its own.
    for (const char* direction : {"de-en", "en-de", "fr-en"}) {
        for (const char* name : {"model.bin", "vocab.spm"}) {
            fs::create_directories(folder / direction);
            std::ofstream(folder / direction / name) << "x";
        }
    }
    std::ofstream(folder / "en-de" / "note.txt") << "mine";
    EXPECT_TRUE(HasMarianLanguage(root, "de") && RemoveMarianLanguage(root, "de") && !HasMarianLanguage(root, "de"));
    EXPECT_TRUE(!fs::exists(folder / "de-en") && fs::exists(folder / "en-de" / "note.txt"));
    EXPECT_TRUE(fs::exists(folder / "fr-en" / "model.bin") && RemoveMarianLanguage(root, "de"));
    fs::remove_all(folder);
}

// ===== The parts =====

void TestKernel() {
    std::mt19937 random(1);
    for (size_t length : {1, 15, 16, 17, 31, 32, 33, 384, 512, 1536}) {
        for (size_t rows : {1, 3, 4, 5, 9}) {
            for (bool extreme : {false, true}) {
                std::vector<int8_t> vector(length), matrix(length * rows);
                const auto value = [&](int highest) {
                    return static_cast<int8_t>(extreme ? highest : static_cast<int>(random() % 255) - 127);
                };
                for (int8_t& v : vector) v = value(-127);
                for (int8_t& v : matrix) v = value(127);
                std::vector<int32_t> plain(rows), fast(rows);
                DotRowsPortable(vector.data(), matrix.data(), length, rows, plain.data());
                FastestDotRows()(vector.data(), matrix.data(), length, rows, fast.data());
                EXPECT_TRUE(plain == fast);
                if (extreme) EXPECT_TRUE(plain[0] == -127 * 127 * static_cast<int32_t>(length));
            }
        }
    }
    std::cout << "kernel: " << FastestDotRowsName() << " agrees with the plain one" << std::endl;
}

void TestVocabulary() {
    std::string error;
    Vocabulary v;
    EXPECT_TRUE(v.Parse(MakeVocabulary(), error));
    EXPECT_TRUE(v.Size() == kVocabularySize && v.EndOfSentence() == 0);
    using Ids = std::vector<int32_t>;
    EXPECT_TRUE(v.Encode("abc") == Ids({7, 9}));            // a + bc and ab + c tie; SentencePiece takes this
    EXPECT_TRUE(v.Encode("  ab   ab ") == Ids({6, 6}));     // spaces at the ends and runs of them
    EXPECT_TRUE(v.Encode("").empty() && v.Encode("  ").empty());
    EXPECT_TRUE(v.Encode("a\xF0\x9F\x98\x82") == Ids({7, 3, 4, 1}));    // bytes; one <unk> for the rest
    // A signal in a message is letters, and never printed.
    for (int32_t id : v.Encode("__start__")) EXPECT_TRUE(id != 2);
    EXPECT_TEXT(v.Decode({2, 6, 7, 8, 11, 0}), "ab ab\xC3\xBC");
    EXPECT_TRUE(v.StartsWord(6) && !v.StartsWord(8) && !v.IsText(1) && !v.IsText(2) && !v.IsText(99));

    EXPECT_TRUE(!v.Parse(MakeVocabulary(2), error) && error.find("unigram") != std::string::npos);
    const std::vector<char> whole = MakeVocabulary();
    for (size_t length = 0; length < whole.size(); ++length) {      // never past the end
        v.Parse(std::vector<char>(whole.begin(), whole.begin() + static_cast<long>(length)), error);
    }
}

void TestNetwork() {
    const std::vector<char> whole = MakeModel(kVocabularySize);
    std::string error;
    ModelFile file;
    Network network;
    if (!file.Parse(whole, error) || !network.Build(file, error)) {
        std::cerr << "FAIL: " << error << std::endl;
        std::abort();
    }
    EXPECT_TRUE(file.ConfigValue("dim-emb") == "8" && file.ConfigValue("transformer-preprocess").empty());
    EXPECT_TRUE(network.TargetSize() == kVocabularySize);
    network.ForbidPieces({1, 2});
    const Network::Output out = network.Translate({6, 7, 0}, 0, 20);
    EXPECT_TRUE(out.ids.size() <= 20 && out.averageLogProbability <= 0.0);
    for (int32_t id : out.ids) EXPECT_TRUE(id > 2 && id < static_cast<int32_t>(kVocabularySize));
    EXPECT_TRUE(network.Translate({6, 7, 0}, 0, 20).ids == out.ids);
    EXPECT_TRUE(network.Translate({6, 99, 0}, 0, 20).ids.empty());      // not a piece

    // A download that stopped anywhere is an error.
    for (size_t length = 0; length < whole.size(); length += length < 4000 ? 1 : 7) {
        ModelFile part;
        EXPECT_TRUE(!part.Parse(std::vector<char>(whole.begin(), whole.begin() + static_cast<long>(length)), error));
        EXPECT_TRUE(!error.empty());
    }
    // So is one with any byte of its tables changed, or it is still sound.
    for (size_t at = 0; at < 6000; ++at) {
        std::vector<char> damaged = whole;
        damaged[at] = static_cast<char>(damaged[at] ^ 0x81);
        ModelFile changed;
        Network n;
        if (changed.Parse(std::move(damaged), error)) n.Build(changed, error);
    }
    // A vocabulary to read and another to write.
    ModelFile two;
    EXPECT_TRUE(two.Parse(MakeModel(kVocabularySize, "ssru", 5), error) && network.Build(two, error));
    EXPECT_TRUE(network.SourceSize() == 5 && network.TargetSize() == kVocabularySize);
    EXPECT_TRUE(!network.Translate({4, 0}, 0, 20).ids.empty() && network.Translate({6, 0}, 0, 20).ids.empty());
    ModelFile other;
    EXPECT_TRUE(other.Parse(MakeModel(kVocabularySize, "gru"), error));
    EXPECT_TRUE(!network.Build(other, error) && error.find("dec-cell") != std::string::npos);
}

std::string Sentences(const std::string& text, const std::string& language) {
    std::string shown, joined;
    for (const MessagePart& p : SplitSentences(text, language)) {
        joined += p.text;
        if (p.translate) shown += "[" + p.text + "]";
    }
    EXPECT_TEXT(joined, text);
    return shown;
}

void TestSentences() {
    EXPECT_TEXT(Sentences("Are you coming? I miss you.", "en"), "[Are you coming?][I miss you.]");
    EXPECT_TEXT(Sentences("  Hallo!\n\nWie gehts  \r\nGut", "de"), "[Hallo!][Wie gehts][Gut]");
    EXPECT_TEXT(Sentences("hallo! wie gehts", "de"), "[hallo!][wie gehts]");
    EXPECT_TEXT(Sentences("Na ja... mal sehen. ok", "de"), "[Na ja... mal sehen. ok]");
    EXPECT_TEXT(Sentences("Am 3. Mai um 9 Uhr. Passt das?", "de"), "[Am 3. Mai um 9 Uhr.][Passt das?]");
    EXPECT_TEXT(Sentences("I was born in 1990. You?", "en"), "[I was born in 1990.][You?]");
    EXPECT_TEXT(Sentences("Nimm z.B. Brot, bzw. Dr. Meyer fragen. Danke!", "de"),
                "[Nimm z.B. Brot, bzw. Dr. Meyer fragen.][Danke!]");
    EXPECT_TEXT(Sentences("Mr. Smith is here. Say hi!", "en"), "[Mr. Smith is here.][Say hi!]");
    EXPECT_TEXT(Sentences("1. Milch\n2. Brot", "de"), "[1. Milch][2. Brot]");
    EXPECT_TEXT(Sentences("Kostet 3.50 Euro. Ok", "de"), "[Kostet 3.50 Euro.][Ok]");
    EXPECT_TEXT(Sentences("\"Wirklich?\" fragte er. (Ja!) Gut", "de"), "[\"Wirklich?\" fragte er.][(Ja!)][Gut]");
    // Привет! Ты где? Живу на ул. Ленина.
    EXPECT_TEXT(Sentences("\u041F\u0440\u0438\u0432\u0435\u0442! \u0422\u044B \u0433\u0434\u0435? "
                          "\u0416\u0438\u0432\u0443 \u043D\u0430 \u0443\u043B. \u041B\u0435\u043D\u0438\u043D\u0430.", "ru"),
                "[\u041F\u0440\u0438\u0432\u0435\u0442!][\u0422\u044B \u0433\u0434\u0435?]"
                "[\u0416\u0438\u0432\u0443 \u043D\u0430 \u0443\u043B. \u041B\u0435\u043D\u0438\u043D\u0430.]");
    EXPECT_TEXT(Sentences("See https://a.de/x?y=1. It works", "en"), "[See https://a.de/x?y=1.][It works]");
    EXPECT_TEXT(Sentences("\u00BFLa Sra. L\u00F3pez? S\u00ED. \u00A1Hola! \u00BFqu\u00E9 tal?", "es"),
                "[\u00BFLa Sra. L\u00F3pez?][S\u00ED.][\u00A1Hola!][\u00BFqu\u00E9 tal?]");
    EXPECT_TEXT(Sentences("O Dr. Silva vem \u00E0s 9. Tudo bem?", "pt"), "[O Dr. Silva vem \u00E0s 9.][Tudo bem?]");
    EXPECT_TEXT(Sentences("Mme. Petit est l\u00E0 ? Oui ! \u00C0 demain.", "fr"),
                "[Mme. Petit est l\u00E0 ?][Oui !][\u00C0 demain.]");
    // The marks and the abbreviations of the others.
    EXPECT_TEXT(Sentences("أين أنت؟ أنا أنتظر. تعال!", "ar"), "[أين أنت؟][أنا أنتظر.][تعال!]");
    EXPECT_TEXT(Sentences("तुम कहाँ हो? मैं दुकान पर हूँ।जल्दी आओ। ठीक है", "hi"),
                "[तुम कहाँ हो?][मैं दुकान पर हूँ।][जल्दी आओ।][ठीक है]");
    EXPECT_TEXT(Sentences("Πού είσαι; Περιμένω. Έλα!", "el"), "[Πού είσαι;][Περιμένω.][Έλα!]");
    EXPECT_TEXT(Sentences("One; Two", "en"), "[One; Two]");
    EXPECT_TEXT(Sentences("네. 알겠어요. 어디야?", "ko"), "[네.][알겠어요.][어디야?]");
    EXPECT_TEXT(Sentences("Přijdu 3. května. Dr. Novák, např. Petr. Jo?", "cs"),
                "[Přijdu 3. května.][Dr. Novák, např. Petr.][Jo?]");
    EXPECT_TEXT(Sentences("2026. május 3. napján. Jó?", "hu"), "[2026. május 3. napján.][Jó?]");
    EXPECT_TEXT(Sentences("Den är min. Ta med t.ex. Bröd kl. 8. Ok", "sv"), "[Den är min.][Ta med t.ex. Bröd kl. 8.][Ok]");
    EXPECT_TEXT(Sentences("Mieszkam na ul. Długiej. Powiedz im. Pa", "pl"),
                "[Mieszkam na ul. Długiej.][Powiedz im.][Pa]");
    // No spaces, and marks of their own.
    EXPECT_TEXT(Sentences("今夜来る？映画館の前で会おう。了解！", "ja"), "[今夜来る？][映画館の前で会おう。][了解！]");
    EXPECT_TEXT(Sentences("「本当？」と聞いた。来る?7時だよ", "ja"), "[「本当？」と聞いた。][来る?][7時だよ]");
    EXPECT_TEXT(Sentences("你来吗?我们在等你。快点!!", "zh-Hans"), "[你来吗?][我们在等你。][快点!!]");
    EXPECT_TEXT(Sentences("...\n12:30\n\xF0\x9F\x98\x82", "en"), "");
    EXPECT_TEXT(Sentences("", "en"), "");
    EXPECT_TEXT(Sentences("bad \xFF\xE2 bytes", "en"), "[bad \xFF\xE2 bytes]");
}

void TestProtected() {
    const auto kept = [](const std::string& text) {
        std::string shown, joined;
        for (const MessagePart& p : SplitProtected(text)) {
            joined += p.text;
            if (!p.translate) shown += "[" + p.text + "]";
        }
        EXPECT_TEXT(joined, text);
        return shown;
    };
    EXPECT_TEXT(kept("see https://a.de/x?b=1, ok"), "[https://a.de/x?b=1]");
    EXPECT_TEXT(kept("mail anna@web.de or @bob #party"), "[anna@web.de][@bob][#party]");
    EXPECT_TEXT(kept("I \u2764\uFE0F you \U0001F602\U0001F602"), "[\u2764\uFE0F][\U0001F602\U0001F602]");
    EXPECT_TEXT(kept("run `make -j` now, 5 @ 3 # 2"), "[`make -j`]");
    EXPECT_TEXT(kept("これ見てhttps://a.jp/x?b=1すごい"), "[https://a.jp/x?b=1]");
    EXPECT_TEXT(kept("看这个（https://a.cn/x）。"), "[https://a.cn/x]");

    EXPECT_TEXT(WriteWideMarks("来る? 7:30に,駅で!", true), "来る？7:30に、駅で！");
    EXPECT_TEXT(WriteWideMarks("从14:00到16:00,我在开会. OK, bye", false), "从14:00到16:00，我在开会. OK, bye");

    // A translator that shouts, and one that cannot copy a link.
    int calls = 0;
    const auto shout = [&](const std::string& text) {
        ++calls;
        std::string out = text;
        for (char& c : out) if (c >= 'a' && c <= 'z' && text.find("https") == std::string::npos) c = static_cast<char>(c - 32);
        return out;
    };
    EXPECT_TEXT(TranslateAroundProtected("\U0001F389 well done \U0001F389", shout), "\U0001F389 WELL DONE \U0001F389");
    EXPECT_TEXT(TranslateAroundProtected("\U0001F389", shout), "\U0001F389");
    EXPECT_TRUE(calls == 1);
    EXPECT_TEXT(TranslateAroundProtected("ok! \U0001F389", shout), "ok! \U0001F389");
    EXPECT_TEXT(TranslateAroundProtected("okra", shout), "OKRA");
    EXPECT_TEXT(TranslateAroundProtected("see https://a.de/x now", shout), "see https://a.de/x now");
    EXPECT_TRUE(calls == 3);        // "ok!" never reached it
    const auto mangle = [](const std::string& text) {
        std::string out = text;
        for (char& c : out) if (c == 'e') c = 'E';
        return out;
    };
    EXPECT_TEXT(TranslateAroundProtected("see https://e.de/x here", mangle), "sEE https://e.de/x hErE");
}

void TestClockTimes() {
    const auto german = [](const char* text) { return WriteClockTimes(text, "de"); };
    EXPECT_TEXT(german("Um halb acht?"), "Um 7:30?");
    EXPECT_TEXT(german("halb 1, HALB ZEHN"), "12:30, 9:30");
    EXPECT_TEXT(german("viertel vor acht, Viertel nach 7"), "7:45, 7:15");
    EXPECT_TEXT(german("um dreiviertel acht, um viertel acht"), "um 7:45, um 7:15");
    EXPECT_TEXT(german("f\u00FCnf vor halb zehn, zehn nach halb 7"), "9:25, 6:40");
    EXPECT_TEXT(german("zwanzig vor sechs, zwei Minuten nach eins"), "5:40, 1:02");
    EXPECT_TEXT(german("heute Abend um 8 Uhr. Um 7.45 Uhr!"), "heute Abend um 8:00. Um 7:45!");
    EXPECT_TEXT(german("acht Uhr drei\u00DFig, 19 Uhr 05, 19 Uhr"), "8:30, 19:05, 19 Uhr");
    EXPECT_TEXT(german("um 8 Uhr zehn Br\u00F6tchen"), "um 8:00 zehn Br\u00F6tchen");
    EXPECT_TEXT(german("von 8 bis 17 Uhr, zwischen 8 und 10 Uhr, 10-14 Uhr"),
                "von 8:00 bis 17:00, zwischen 8:00 und 10:00, 10:00-14:00");
    EXPECT_TEXT(german("Um eins, Bus kommt halb drei"), "Um 1:00, Bus kommt um 2:30");
    for (const char* same : {"Ich bin halb tot, ein Viertel acht Leute", "f\u00FCnf nach zehn Tagen",
                             "halb zwei Liter", "3:10 vor 8 Spielen", "um eins reicher", "8,30 Euro",
                             "Wie viel Uhr ist es?", "2-Uhr-Position", "https://a.de/halb-acht @halb acht",
                             "um 14:30", "halb", "vor", "zehn vor", "8 Uhr", ""}) {
        EXPECT_TEXT(german(same), std::string(same) == "8 Uhr" ? "8:00" : same);
    }

    const auto english = [](const char* text) { return WriteClockTimes(text, "en"); };
    EXPECT_TEXT(english("At half past seven, at half seven, half-past 9"), "At 7:30, at 7:30, 9:30");
    EXPECT_TEXT(english("a quarter to one, quarter past 12"), "12:45, 12:15");
    EXPECT_TEXT(english("ten past eight, twenty-five to six, it's ten to nine"),
                "8:10, twenty-five to six, it's 8:50");
    EXPECT_TEXT(english("2:30 pm, 7pm, 7.30PM, 12 pm, 12:15 am, 6 am"), "14:30, 19:00, 19:30, 12:00, 0:15, 6:00");
    EXPECT_TEXT(english("half past six p.m."), "18:30.");
    EXPECT_TEXT(english("8 p.m. on Friday, 8 p.m. Friday, 8 p.m."), "20:00 on Friday, 20:00 Friday, 20:00.");
    EXPECT_TEXT(english("At 8 p.m. We wait"), "At 20:00. We wait");
    EXPECT_TEXT(english("2-4 pm, 10 to 2 pm, between 3 and 5 pm, 7 or 8 pm"),
                "14:00-16:00, 10:00 to 14:00, between 15:00 and 17:00, 19:00 or 20:00");
    for (const char* same : {"five to six people", "a quarter to one of them", "we won five to two",
                             "I am 7", "half seven", "at 7:45", "13 or 14", "5 to 10 minutes late"}) {
        EXPECT_TEXT(english(same), same);
    }

    const auto russian = [](const char* text) { return WriteClockTimes(text, "ru"); };
    EXPECT_TEXT(russian("в полвосьмого, в пол девятого, Полпервого"), "в 7:30, в 8:30, 12:30");
    EXPECT_TEXT(russian("в половине третьего, к половине пятого"), "в 2:30, к 4:30");
    EXPECT_TEXT(russian("в половине четвёртого дня"), "в 15:30");
    EXPECT_TEXT(russian("Без четверти восемь. Буду без двадцати пяти час"), "7:45. Буду в 12:35");
    EXPECT_TEXT(russian("в четверть восьмого, десять минут девятого"), "в 7:15, 8:10");
    EXPECT_TEXT(russian("Приходи в 7. Завтра в час, в 1:30 дня"), "Приходи в 7:00. Завтра в 1:00, в 13:30");
    for (const char* same : {"пол второго этажа", "в половине второго тайма", "съел половину второго пирога",
                             "100 км в час", "в 7 классе", "без пяти минут тридцать", "через 2 дня",
                             "сбрасывает к 1.", "завтра в час пик", "Без тебя"}) {
        EXPECT_TEXT(russian(same), same);
    }

    const auto spanish = [](const char* text) { return WriteClockTimes(text, "es"); };
    EXPECT_TEXT(spanish("a las siete y media, a la una y cuarto"), "a las 7:30, a la 1:15");
    EXPECT_TEXT(spanish("a las ocho menos cuarto, las 6 menos veinte"), "a las 7:45, las 5:40");
    EXPECT_TEXT(spanish("Llego un cuarto para las ocho. Son diez para las 9"), "Llego a las 7:45. Son las 8:50");
    EXPECT_TEXT(spanish("Faltan cinco para la una"), "Son las 12:55");
    EXPECT_TEXT(spanish("a las 7:30 de la noche, a las doce y media de la noche"), "a las 19:30, a las 0:30");
    EXPECT_TEXT(spanish("a las tres y diez de la tarde, a las 19.30 h, de 9 a 17 h"), "a las 15:10, a las 19:30, de 9:00 a 17:00");
    EXPECT_TEXT(spanish("quedamos 9 y media? a la una."), "quedamos 9:30? a la 1:00.");
    for (const char* same : {"siete y media de pan", "entre las dos y cinco", "las dos y diez personas", "las 24 horas",
                             "una mesa para diez para las chicas", "las 3 y 4 plantas", "a las 3 hermanas", "7.30 euros",
                             "dos horas y media"}) {
        EXPECT_TEXT(spanish(same), same);
    }

    const auto portuguese = [](const char* text) { return WriteClockTimes(text, "pt"); };
    EXPECT_TEXT(portuguese("às sete e meia, à uma e meia, as 7 e meia"), "às 7:30, à 1:30, as 7:30");
    EXPECT_TEXT(portuguese("às oito menos um quarto, às seis e vinte e cinco"), "às 7:45, às 6:25");
    EXPECT_TEXT(portuguese("Chego quinze para as oito. São dez para as nove"), "Chego às 7:45. São 8:50");
    EXPECT_TEXT(portuguese("ao meio-dia e meia, à meia-noite e dez"), "às 12:30, às 0:10");
    EXPECT_TEXT(portuguese("às 7h da noite, às 7h45, às 19h30, às 8h"), "às 19:00, às 7:45, às 19:30, às 8:00");
    for (const char* same : {"duas horas e meia", "demorei 2h30", "sete e dez laranjas", "das 14h às 16h", "meia dúzia",
                             "são oito e dez crianças", "7,30 euros"}) {
        EXPECT_TEXT(portuguese(same), same);
    }

    const auto french = [](const char* text) { return WriteClockTimes(text, "fr"); };
    EXPECT_TEXT(french("à sept heures et demie, huit heures moins le quart"), "à 7:30, 7:45");
    EXPECT_TEXT(french("à 7h30, à 7 h 30, à 7\u202Fh\u00A030, 21h00"), "à 7:30, à 7:30, à 7:30, 21:00");
    EXPECT_TEXT(french("à vingt et une heures quinze, à dix-neuf heures trente-cinq"), "à 21:15, à 19:35");
    EXPECT_TEXT(french("à midi et demi, minuit et quart, minuit moins dix"), "à 12:30, 0:15, 23:50");
    EXPECT_TEXT(french("à 7h30 du soir, à trois heures et quart de l'après-midi"), "à 19:30, à 15:15");
    EXPECT_TEXT(french("ce soir à 8h, de 9h à 17h30, entre 8h et 10h"), "ce soir à 8:00, de 9:00 à 17:30, entre 8:00 et 10:00");
    for (const char* same : {"dure deux heures et demie", "Ça prend 2h30", "un film de 1h45", "à 2h30 de Paris",
                             "à une heure de Lyon", "dix et quinze", "à 19h", "à huit heures", "cet après-midi et demain"}) {
        EXPECT_TEXT(french(same), same);
    }

    EXPECT_TEXT(WriteClockTimes("halb acht", "nl"), "halb acht");
    EXPECT_TEXT(WriteClockTimes("See you at 8. At 19, or at 5, ok?", "en"), "See you at 8:00. At 19:00, or at 5:00, ok?");
    EXPECT_TEXT(WriteClockTimes("Look at 5. At 8 people, at 3.5.", "en"), "Look at 5. At 8 people, at 3.5.");
    EXPECT_TEXT(german("\xFF halb \xC3 acht \xE2\x82"), "\xFF halb \xC3 acht \xE2\x82");
}

// The languages of MarianClockPhrases.cpp. "" is a text that stays as it is:
// "half a litre", a range, a version.
void TestClockPhrases() {
    struct Sample { const char* language; const char* text; const char* written; };
    const Sample samples[] = {
        {"nl", "Zullen we om half zes eten?", "Zullen we om 5:30 eten?"},
        {"nl", "Het is nu tien over half drie.", "Het is nu 2:40."},
        {"nl", "De film begint om kwart over negen.", "De film begint om 9:15."},
        {"nl", "Ik bel je tussen 8 en 9 uur.", ""},
        {"nl", "Ik wacht al een half uur.", ""},
        {"nl", "We hebben half acht kilo appels nodig.", ""},
        {"nl", "Twee voor een is een goede deal.", ""},
        {"nl", "Het werk is half af.", ""},
        {"nl", "Om half acht, tot 9 uur", "Om 7:30, tot 9:00"},
        {"sv", "Middagen är halv sex.", "Middagen är 5:30."},
        {"sv", "Bussen går kl. 8.", "Bussen går kl 8:00."},
        {"sv", "Vi ses imorgon kväll klockan halv nio.", "Vi ses imorgon kväll kl 20:30."},
        {"sv", "Jag ringer tio i sju.", "Jag ringer kl 6:50."},
        {"sv", "Jag har köpt halv tolv kilo.", ""},
        {"sv", "Han bor i åtta dagar hos oss.", ""},
        {"sv", "Det är fem i laget.", ""},
        {"sv", "Den är klar kl 19.30?", "Den är klar kl 19:30?"},
        {"sv", "Klockan åtta. Kl. 20.15!", "Kl 8:00. Kl 20:15!"},
        {"da", "Skal vi spise klokken halv seks?", "Skal vi spise kl 5:30?"},
        {"da", "Bussen kører ti minutter over otte.", "Bussen kører kl 8:10."},
        {"da", "Kom kl. 9 i aften.", "Kom kl 21:00 i aften."},
        {"da", "Det tager halvanden time.", ""},
        {"da", "Vi er fem i bilen.", ""},
        {"da", "Jeg har ventet en halv time.", ""},
        {"da", "Vi ses kl. 8.30 i aften.", "Vi ses kl 20:30 i aften."},
        {"nb", "Skal vi spise halv seks?", "Skal vi spise kl 5:30?"},
        {"nb", "Bussen går ti på åtte.", "Bussen går kl 7:50."},
        {"nb", "Kampen starter kvart over ni.", "Kampen starter kl 9:15."},
        {"nb", "Vi er fem på laget.", ""},
        {"nb", "Jeg venter en halv time til.", ""},
        {"nb", "Kampen starter kl. 19.30.", "Kampen starter kl 19:30."},
        {"nb", "Versjon 2.30 er ute.", ""},
        {"fi", "Syödäänkö puoli kuudelta?", "Syödäänkö klo 5:30?"},
        {"fi", "Kello on kymmentä vaille seitsemän.", "Kello on klo 6:50."},
        {"fi", "Tulen vartin yli yhdeksän.", "Tulen klo 9:15."},
        {"fi", "Odotin puoli tuntia.", ""},
        {"fi", "Söin puoli kakkua.", ""},
        {"fi", "Yli viisi ihmistä tuli.", ""},
        {"fi", "Oletko vapaa klo 18?", "Oletko vapaa klo 18:00?"},
        {"pl", "Zjemy o wpół do szóstej?", "Zjemy o 5:30?"},
        {"pl", "Jest za dziesięć siódma.", "Jest 6:50."},
        {"pl", "Film zaczyna się kwadrans po dziewiątej.", "Film zaczyna się o 9:15."},
        {"pl", "Wracam o osiemnastej.", "Wracam o 18:00."},
        {"pl", "Spotkanie jest o piętnastej trzydzieści.", "Spotkanie jest o 15:30."},
        {"pl", "Czekam już pół godziny.", ""},
        {"pl", "Pięć po dziesięć złotych.", ""},
        {"pl", "Mecz zaczyna się o 19.30.", "Mecz zaczyna się o 19:30."},
        {"pl", "Jesteś wolny o 18?", "Jesteś wolny o 18:00?"},
        {"pl", "Rozszerzone o 18 pokoi.", ""},
        {"pl", "Cena od 1.50 do 2.50.", ""},
        {"pl", "To było o 18.12.2026.", ""},
        {"pl", "od 1 do 65535, rozszerzone o 10 px", ""},
        {"cs", "Dáme si večeři v půl šesté?", "Dáme si večeři v 5:30?"},
        {"cs", "Přijedu za pět minut osm.", "Přijedu v 7:55."},
        {"cs", "Film začíná ve čtvrt na deset.", "Film začíná ve 9:15."},
        {"cs", "Vstávám v šest třicet.", "Vstávám v 6:30."},
        {"cs", "Čekám už půl hodiny.", ""},
        {"cs", "Za pět minut jsem doma.", ""},
        {"cs", "Půl druhé hodiny jsme čekali.", ""},
        {"cs", "Jsi volný v 18?", "Jsi volný v 18:00?"},
        {"cs", "V 18 případech ano.", ""},
        {"cs", "Za deset jedna, v půl jedné", "V 12:50, v 12:30"},
        {"uk", "Повечеряємо о пів на шосту?", "Повечеряємо о 5:30?"},
        {"uk", "Зараз за десять сьома.", "Зараз 6:50."},
        {"uk", "Фільм починається о дев'ятій п'ятнадцять.", "Фільм починається о 9:15."},
        {"uk", "Прийду десять хвилин на восьму.", "Прийду о 7:10."},
        {"uk", "Чекаю вже пів години.", ""},
        {"uk", "Кімната 5 на 8 метрів.", ""},
        {"uk", "Розмір 15 на 20.", ""},
        {"uk", "Матч о 19.30, прийдеш?", "Матч о 19:30, прийдеш?"},
        {"uk", "П’ять по восьмій", "о 8:05"},
        {"hu", "Együnk fél hatkor?", "Együnk 5:30-kor?"},
        {"hu", "Tíz perc múlva hét.", "6:50."},
        {"hu", "A film negyed tízkor kezdődik.", "A film 9:15-kor kezdődik."},
        {"hu", "Fél kettőig dolgozom.", "1:30-ig dolgozom."},
        {"hu", "Hat óra harminckor kelek.", "6:30-kor kelek."},
        {"hu", "Fél órát vártam.", ""},
        {"hu", "Öt perc múlva ott vagyok.", ""},
        {"hu", "Vegyen fel egy képet", ""},
        {"it", "Ceniamo alle cinque e mezza?", "Ceniamo alle 5:30?"},
        {"it", "Sono le sette meno dieci.", "Sono le 6:50."},
        {"it", "Il film comincia alle nove e un quarto.", "Il film comincia alle 9:15."},
        {"it", "Pranziamo a mezzogiorno e mezzo.", "Pranziamo a 12:30."},
        {"it", "Vieni all'una e mezza.", "Vieni all'1:30."},
        {"it", "Ho aspettato due ore e mezza.", ""},
        {"it", "Siamo in cinque e mezza pizza basta.", ""},
        {"it", "La partita comincia alle 19.30.", "La partita comincia alle 19:30."},
        {"ro", "Mâncăm la cinci și jumătate?", "Mâncăm la 5:30?"},
        {"ro", "Filmul începe la nouă și un sfert.", "Filmul începe la 9:15."},
        {"ro", "Vin la sapte fara zece.", "Vin la 6:50."},
        {"ro", "Am așteptat două ore și jumătate.", ""},
        {"ro", "Am cumpărat doi și jumătate.", ""},
        {"ro", "Ne vedem la 19.30!", "Ne vedem la 19:30!"},
        {"ro", "Ești liber la 18?", "Ești liber la 18:00?"},
        {"ro", "Linii la 1 și 2 sigma", ""},
        {"ca", "Sopem a dos quarts de sis?", "Sopem a les 5:30?"},
        {"ca", "La pel·lícula comença a un quart de deu.", "La pel·lícula comença a les 9:15."},
        {"ca", "Vinc a les set menys deu.", "Vinc a les 6:50."},
        {"ca", "Dinem a la una i mitja.", "Dinem a la 1:30."},
        {"ca", "He esperat mitja hora.", ""},
        {"id", "Makan jam setengah enam, yuk?", "Makan pukul 5:30, yuk?"},
        {"id", "Filmnya mulai jam sembilan lewat seperempat.", "Filmnya mulai pukul 9:15."},
        {"id", "Aku datang jam tujuh kurang sepuluh.", "Aku datang pukul 6:50."},
        {"id", "Aku sudah menunggu setengah jam.", ""},
        {"id", "Saya beli setengah kilo.", ""},
        {"id", "Jam 8 malam di Desain jam - satu", ""},
        {"el", "Να φάμε στις πεντέμισι;", "Να φάμε στις 5:30;"},
        {"el", "Η ταινία αρχίζει στις εννιά και τέταρτο.", "Η ταινία αρχίζει στις 9:15."},
        {"el", "Έρχομαι στις εφτά παρά δέκα.", "Έρχομαι στις 6:50."},
        {"el", "Στη μία και μισή.", "Στη 1:30."},
        {"el", "Περίμενα δύο ώρες και μισή.", ""},
        {"el", "Πήρα δυόμισι κιλά.", ""},
        {"el", "Είσαι ελεύθερος στις 18;", "Είσαι ελεύθερος στις 18:00;"},
        {"el", "Στις 18.12.2026 φεύγω.", ""},
        {"el", "1024 GB είναι 1 TB", ""},
        {"vi", "Ăn tối lúc năm giờ rưỡi nhé?", "Ăn tối lúc 5:30 nhé?"},
        {"vi", "Phim bắt đầu lúc chín giờ mười lăm.", "Phim bắt đầu lúc 9:15."},
        {"vi", "Tôi đến lúc bảy giờ kém mười.", "Tôi đến lúc 6:50."},
        {"vi", "Hẹn 6h30 nhé.", "Hẹn 6:30 nhé."},
        {"vi", "Tôi đợi nửa tiếng rồi.", ""},
        {"vi", "Token mỗi giây, 24 giờ qua", ""},
        {"vi", "Mua hai cân rưỡi.", ""},
        {"vi", "Bạn rảnh lúc 18h không?", "Bạn rảnh lúc 18:00 không?"},
        {"vi", "12h30 hoặc 7 giờ rưỡi", "12:30 hoặc 7:30"},
        {"tr", "Beş buçukta yiyelim mi?", "5:30'da yiyelim mi?"},
        {"tr", "Film dokuzu çeyrek geçe başlıyor.", "Film 9:15'te başlıyor."},
        {"tr", "Yediye on kala gelirim.", "6:50'te gelirim."},
        {"tr", "Saat 8'e 10 var.", "Saat 7:50."},
        {"tr", "İki buçuk saat bekledim.", ""},
        {"tr", "Üç buçuk kilo elma aldım.", ""},
        {"tr", "Saat 8'e 10 var, on buçukta", "Saat 7:50, 10:30'da"},
        {"ar", "هل نأكل الساعة الخامسة والنصف؟", "هل نأكل الساعة 5:30؟"},
        {"ar", "يبدأ الفيلم الساعة التاسعة والربع.", "يبدأ الفيلم الساعة 9:15."},
        {"ar", "سآتي الساعة سبعة إلا عشرة.", "سآتي الساعة 6:50."},
        {"ar", "الساعة ثنتين ونص.", "الساعة 2:30."},
        {"ar", "انتظرت ساعتين ونصف.", ""},
        {"ar", "اشتريت ثلاثة ونصف كيلو.", ""},
        {"ar", "الساعة واحدة إلا ربع", "الساعة 12:45"},
        {"he", "נאכל בחמש וחצי?", "נאכל ב-5:30?"},
        {"he", "הסרט מתחיל בתשע ורבע.", "הסרט מתחיל ב-9:15."},
        {"he", "אבוא בעשרה לשבע.", "אבוא ב-6:50."},
        {"he", "חיכיתי שעתיים וחצי.", ""},
        {"he", "קניתי שלוש וחצי קילו.", ""},
        {"he", "בגילי 16-20", ""},
        {"hi", "साढ़े पाँच बजे खाना खाएँ?", "5:30 बजे खाना खाएँ?"},
        {"hi", "फ़िल्म सवा नौ बजे शुरू होगी।", "फ़िल्म 9:15 बजे शुरू होगी।"},
        {"hi", "मैं पौने सात बजे आऊँगा।", "मैं 6:45 बजे आऊँगा।"},
        {"hi", "डेढ़ बजे मिलते हैं।", "1:30 बजे मिलते हैं।"},
        {"hi", "मैंने ढाई घंटे इंतज़ार किया।", ""},
        {"hi", "साढ़े तीन किलो आलू लाना।", ""},
        {"ko", "다섯 시 반에 먹을까?", "5:30에 먹을까?"},
        {"ko", "영화는 아홉시 십오분에 시작해.", "영화는 9:15에 시작해."},
        {"ko", "일곱 시 십 분 전에 갈게.", "6:50에 갈게."},
        {"ko", "한시 반에 보자.", "1:30에 보자."},
        {"ko", "두 시간 반 기다렸어.", ""},
        {"ko", "다시 반복해 줘.", ""},
        {"ko", "18시에 시간 있어?", "18:00에 시간 있어?"},
        {"ko", "24시간 열어요.", ""},
        {"th", "กินข้าวตอนห้าโมงครึ่งเย็นไหม", "กินข้าวตอน 17:30 ไหม"},
        {"th", "หนังเริ่มสามทุ่ม", "หนังเริ่ม 21:00"},
        {"th", "เจอกันบ่ายสองโมงครึ่ง", "เจอกัน 14:30"},
        {"th", "เจอกันเที่ยงครึ่ง", "เจอกัน 12:30"},
        {"th", "ฉันรอครึ่งชั่วโมงแล้ว", ""},
        {"th", "ซื้อสองกิโลครึ่ง", ""},
        {"th", "ว่างตอน 18.00 น. ไหม", "ว่างตอน 18:00 น. ไหม"},
        {"th", "เอนทิตี 3DFACE", ""},
        {"ja", "14時に会議がある", "14:00に会議がある"},
        {"ja", "16時まで仕事", "16:00まで仕事"},
        {"ja", "19時に駅で会おう", "19:00に駅で会おう"},
        {"ja", "１９時に駅で会おう", "19:00に駅で会おう"},
        {"ja", "14時~16時は空いてる", "14:00~16:00は空いてる"},
        {"ja", "7時45分に出る", "7:45に出る"},
        {"ja", "午後3時15分に始まる", "午後3:15に始まる"},
        {"ja", "8時10分前に集合", "7:50に集合"},
        {"ja", "8時5分前に来て", "7:55に来て"},
        {"ja", "20時半に着く", "20:30に着く"},
        {"ja", "9時5分に起きた", "9:05に起きた"},
        {"ja", "七時四十五分に出る", "7:45に出る"},
        {"ja", "0時10分のバス", "0:10のバス"},
        {"ja", "7時半に着く", ""},
        {"ja", "3時間待った", ""},
        {"ja", "14時間寝た", ""},
        {"ja", "1時間30分かかる", ""},
        {"ja", "2時間15分の映画", ""},
        {"ja", "何時に来る？", ""},
        {"ja", "3人で行く", ""},
        {"ja", "7時に行くね", ""},
        {"zh-Hans", "晚上十一点半到家", "晚上11:30到家"},
        {"zh-Hans", "八点二十到", "8:20到"},
        {"zh-Hans", "七点四十五分出发", "7:45出发"},
        {"zh-Hans", "八点零五分的车", "8:05的车"},
        {"zh-Hans", "八点差五分", "7:55"},
        {"zh-Hans", "差五分八点来", "7:55来"},
        {"zh-Hans", "差一刻八点", "7:45"},
        {"zh-Hans", "六点一刻起床", "6:15起床"},
        {"zh-Hans", "八点三刻开门", "8:45开门"},
        {"zh-Hans", "两点半开会", "2:30开会"},
        {"zh-Hans", "3点15分", "3:15"},
        {"zh-Hans", "坐19点30分的火车", "坐19:30的火车"},
        {"zh-Hans", "8点5分见", "8:05见"},
        {"zh-Hans", "这一点十分重要", ""},
        {"zh-Hans", "以下两点十分重要", ""},
        {"zh-Hans", "三点五公里", ""},
        {"zh-Hans", "快一点", ""},
        {"zh-Hans", "我有两点建议", ""},
        {"zh-Hans", "等了三个半小时", ""},
        {"zh-Hans", "七点见", ""},
        {"zh-Hans", "有一点累", ""},
        {"zh-Hant", "晚上十一點半到家", "晚上11:30到家"},
        {"zh-Hant", "六點一刻起床", "6:15起床"},
        {"zh-Hant", "差五分八點來", "7:55來"},
        {"zh-Hant", "八點三刻開門", "8:45開門"},
        {"zh-Hant", "七點四十五分出發", "7:45出發"},
        {"zh-Hant", "兩點半開會", "2:30開會"},
        {"zh-Hant", "八點二十到", "8:20到"},
        {"zh-Hant", "這一點十分重要", ""},
        {"zh-Hant", "我有兩點建議", ""},
        {"zh-Hant", "兩點鐘見", ""},
        {"zh-Hans", "零点十分关门", "0:10关门"},
        {"ja", "0時半に寝た", "0:30に寝た"},
    };
    for (const Sample& s : samples) EXPECT_TEXT(WriteClockTimes(s.text, s.language), *s.written ? s.written : s.text);
    EXPECT_TEXT(WriteClockTimes("https://a.nl/half-acht @half acht", "nl"), "https://a.nl/half-acht @half acht");
    EXPECT_TEXT(WriteClockTimes("half \xFF acht", "nl"), "half \xFF acht");
    EXPECT_TEXT(WriteClockTimes("half acht", "sk"), "half acht");       // not in the table

    // Halves of the day that only the model says.
    EXPECT_TEXT(DropInventedDayHalf("See you at 7:30am. Or at 8 p.m.", "7:30に会おう。8時でも"), "See you at 7:30. Or at 8.");
    EXPECT_TEXT(DropInventedDayHalf("See you at 7:30 p.m. tomorrow", "明晚七点半见"), "See you at 7:30 p.m. tomorrow");
    EXPECT_TEXT(DropInventedDayHalf("At 19:00am, tonight", "今夜19時に"), "At 19:00, tonight");
    EXPECT_TEXT(DropInventedDayHalf("The 3 amps, 2026 am", "3"), "The 3 amps, 2026 am");
    EXPECT_TEXT(DropInventedEvening("晚上八點見。", "See you at 8:00."), "八點見。");
    EXPECT_TEXT(DropInventedEvening("晚上7點30分見。", "See you at 19:30."), "晚上7點30分見。");
    EXPECT_TEXT(DropInventedEvening("晚上八點見。", "See you tonight at 8:00."), "晚上八點見。");
    EXPECT_TEXT(DropInventedEvening("我晚上有空。", "I have time."), "我晚上有空。");
}

void TestTranslator() {
    const fs::path folder = fs::temp_directory_path() / "ultraai_marian_test";
    std::error_code ec;
    fs::remove_all(folder, ec);
    const std::string root = UltraCanvas::PathToUtf8(folder);
    for (const char* direction : {"de-en", "en-ru"}) {
        WriteFile(folder / direction / "model.bin", MakeModel(kVocabularySize));
        WriteFile(folder / direction / "vocab.spm", MakeVocabulary());
    }
    fs::create_directories(folder / "ru-en");       // no files in it
    EXPECT_TRUE(ListMarianModels(root).size() == 2);
    EXPECT_TRUE(ListMarianModels(root + "/nowhere").empty());

    Error error;
    TranslatorConfig config;
    config.providerOptions["modelRoot"] = root;
    const std::unique_ptr<ITranslator> translator = CreateMarianTranslator(config, &error);
    EXPECT_TRUE(translator && error.IsOk());
    const TranslatorProviderCapabilities caps = translator->GetCapabilities();
    EXPECT_TRUE(caps.providerId == "marian" && caps.models.size() == 1);
    EXPECT_TRUE(caps.models[0].runsLocally && caps.models[0].pairs.size() == 3);     // de-ru through English

    // An Ultra AI Pool gets nothing while the owner's messages are translated:
    // not for a text that needs no model, nor for what is not the owner's.
    OwnUse::SetFolder(root + "/use");
    EXPECT_TEXT(Translate(*translator, "de", "de", "ab").results.at(0).text, "ab");
    EXPECT_TRUE(!OwnUse::Blocks());
    {
        const OwnUse::LentScope lent;
        EXPECT_TRUE(Translate(*translator, "de", "en", "ab").error.IsOk());
    }
    EXPECT_TRUE(!OwnUse::Blocks());

    TranslateResponse r = Translate(*translator, "de-AT", "RU", "ab\n\n\U0001F602");
    EXPECT_TRUE(r.error.IsOk() && r.results.size() == 1);
    EXPECT_TRUE(OwnUse::Blocks() && !OwnUse::Look().now);
    const std::string& text = r.results[0].text;
    EXPECT_TRUE(text.size() >= 6 && text.substr(text.size() - 6) == "\n\n\U0001F602");
    EXPECT_TRUE(r.results[0].detectedSourceLanguage == "de");
    EXPECT_TRUE(r.results[0].confidence >= 0.0 && r.results[0].confidence <= 1.0);
    EXPECT_TEXT(Translate(*translator, "en", "en-US", "ab c").results.at(0).text, "ab c");

    r = Translate(*translator, "ru", "de", "ab");
    EXPECT_TRUE(r.error.code == ErrorCode::ModelNotFound && r.error.providerCode == "ru-en");
    // No source language: found out, or an answer that says it is not clear.
    r = Translate(*translator, "", "en", "Wo bist du gerade?");
    EXPECT_TRUE(r.error.IsOk() && r.results.at(0).detectedSourceLanguage == "de");
    r = Translate(*translator, "", "en", "Hallo");
    EXPECT_TRUE(r.error.code == ErrorCode::InvalidRequest && r.error.providerCode == "unknown-language");
    r = Translate(*translator, "", "en", "Dove sei?");
    EXPECT_TRUE(r.error.code == ErrorCode::ModelNotFound && r.error.providerCode == "it-en");
    EXPECT_TEXT(Translate(*translator, "", "en", "\U0001F602 14:30").results.at(0).text, "\U0001F602 14:30");
    TranslateRequest mixed;
    mixed.targetLanguage = "en";
    mixed.texts = {"Hallo", "Wo bist du gerade?"};
    EXPECT_TEXT(translator->Translate(mixed).results.at(0).detectedSourceLanguage, "de");
    DetectLanguageRequest detect;
    detect.texts = {"Wo bist du gerade?", "\U0001F602"};
    detect.topN = 3;
    const DetectLanguageResponse detected = translator->DetectLanguage(detect);
    EXPECT_TRUE(detected.error.IsOk() && detected.guesses.size() == 2 && detected.guesses[1].empty());
    EXPECT_TRUE(detected.guesses[0].size() == 3 && detected.guesses[0][0].language == "de");
    EXPECT_TRUE(detected.guesses[0][0].confidence > 0.9 && detected.guesses[0][0].confidence <= 1.0);
    EXPECT_TRUE(Translate(*translator, "de", "../x", "ab").error.code == ErrorCode::InvalidRequest);
    TranslateRequest many;
    many.sourceLanguage = "de";
    many.targetLanguage = "en";
    many.texts = {"ab", "ab c", "\xC3\xBC"};
    auto first = translator->TranslateAsync(many);
    auto second = translator->TranslateAsync(many);
    const TranslateResponse a = first.get(), b = second.get();
    EXPECT_TRUE(a.results.size() == 3 && b.results.size() == 3);
    for (size_t i = 0; i < 3; ++i) EXPECT_TEXT(a.results[i].text, b.results[i].text);

    // One vocabulary to read, one to write, and a language with a dash in it.
    WriteFile(folder / "zh-Hant-en" / "model.bin", MakeModel(kVocabularySize, "ssru", kVocabularySize));
    WriteFile(folder / "zh-Hant-en" / "srcvocab.spm", MakeVocabulary());
    EXPECT_TRUE(ListMarianModels(root).size() == 2);        // half of it is not there yet
    WriteFile(folder / "zh-Hant-en" / "trgvocab.spm", MakeVocabulary());
    EXPECT_TRUE(ListMarianModels(root).size() == 3);
    EXPECT_TRUE(Translate(*translator, "zh-TW", "en", "ab").error.IsOk());
    r = Translate(*translator, "zh", "en", "ab");
    EXPECT_TRUE(r.error.code == ErrorCode::ModelNotFound && r.error.providerCode == "zh-Hans-en");

    // A model with another's vocabulary.
    WriteFile(folder / "ru-en" / "model.bin", MakeModel(kVocabularySize + 1));
    WriteFile(folder / "ru-en" / "vocab.spm", MakeVocabulary());
    EXPECT_TRUE(Translate(*translator, "ru", "en", "ab").error.code == ErrorCode::ProviderError);
    fs::remove_all(folder, ec);

#ifdef ULTRAAI_TEST_MARIAN_REGISTERED
    config.providerId = "marian";
    EXPECT_TRUE(CreateTranslator(config, &error) != nullptr);
#endif
}

void TestRealModels(const std::string& root) {
    // The numbers the SentencePiece library gives for these.
    Vocabulary v;
    std::string error;
    EXPECT_TRUE(v.Read(root + "/de-en/vocab.spm", error));
    using Ids = std::vector<int32_t>;
    EXPECT_TRUE(v.Encode("Ich \u2764\uFE0F dich") == Ids({401, 271, 233, 164, 171, 246, 191, 150, 794}));
    EXPECT_TRUE(v.Encode("lol ok\u2026  \u201EHallo\u201C \u00BD") ==
                Ids({3039, 1179, 15714, 394, 389, 612, 21593, 471, 382, 233, 136, 139, 474}));

    TranslatorConfig config;
    config.providerOptions["modelRoot"] = root;
    const std::unique_ptr<ITranslator> translator = CreateMarianTranslator(config);
    EXPECT_TRUE(translator != nullptr);
    const auto translate = [&](const char* from, const char* to, const std::string& text) {
        const TranslateResponse r = Translate(*translator, from, to, text);
        if (!r.error.IsOk()) { std::cerr << "FAIL: " << r.error.message << std::endl; std::abort(); }
        return r.results.at(0).text;
    };
    EXPECT_TEXT(translate("de", "en", "Kommst du heute Abend? Alles Gute zum Geburtstag! \U0001F389"),
                "Are you coming tonight? Happy birthday! \U0001F389");
    EXPECT_TEXT(translate("en", "de", "My phone is broken, I'll call you tomorrow."),
                "Mein Handy ist kaputt, ich rufe dich morgen an.");
    // С днем рождения!
    EXPECT_TEXT(translate("de", "ru", "Alles Gute zum Geburtstag!"),
                "\u0421 \u0434\u043D\u0435\u043C \u0440\u043E\u0436\u0434\u0435\u043D\u0438\u044F!");
    // Ты придёшь сегодня вечером?
    EXPECT_TEXT(translate("ru", "de", "\u0422\u044B \u043F\u0440\u0438\u0434\u0451\u0448\u044C "
                          "\u0441\u0435\u0433\u043E\u0434\u043D\u044F \u0432\u0435\u0447\u0435\u0440\u043E\u043C?"),
                "Kommst du heute Abend?");
    EXPECT_TEXT(translate("de", "en", "Ich komme um halb drei."), "I'm coming at 2:30.");
    // Встретимся ли мы в 7:30?
    EXPECT_TEXT(translate("de", "ru", "Treffen wir uns um halb acht?"),
                "\u0412\u0441\u0442\u0440\u0435\u0442\u0438\u043C\u0441\u044F \u043B\u0438 \u043C\u044B \u0432 7:30?");
    EXPECT_TEXT(translate("en", "de", "Can we move the meeting to 2:30 pm tomorrow?"),
                "K\u00F6nnen wir das Treffen morgen auf 14:30 Uhr verschieben?");
    // The languages that came later, where their models are there too.
    std::error_code ec;
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "es-en", ec)) {
        EXPECT_TEXT(translate("es", "de", "Nos vemos a las siete y media."), "Wir sehen uns um 7:30 Uhr.");
        EXPECT_TEXT(translate("en", "es", "Are you kidding me?"), "\u00BFMe est\u00E1s tomando el pelo?");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "pt-en", ec)) {
        EXPECT_TEXT(translate("pt", "en", "O filme come\u00E7a \u00E0s oito e dez."), "The film begins at 8:10.");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "fr-en", ec)) {
        EXPECT_TEXT(translate("fr", "de", "Le train part \u00E0 huit heures moins le quart."), "Der Zug f\u00E4hrt um 7:45 Uhr ab.");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "nl-en", ec)) {
        EXPECT_TEXT(translate("nl", "de", "De trein gaat om kwart voor acht."), "Der Zug fährt um 7:45 Uhr.");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "fi-en", ec)) {
        EXPECT_TEXT(translate("en", "fi", "See you at 8."), "Nähdään klo 8.00.");
    }
    // The models of an older generation, and other scripts.
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "uk-en", ec)) {
        EXPECT_TEXT(translate("uk", "en", "Я заснула на дивані."), "I fell asleep on the couch.");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "ko-en", ec)) {
        EXPECT_TEXT(translate("ko", "en", "소파에서 잠들었어"), "I fell asleep on the couch.");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "hi-en", ec)) {
        EXPECT_TEXT(translate("hi", "en", "मैं सवा नौ बजे आऊंगा। जन्मदिन मुबारक हो!"), "I will come at 9:15. Happy birthday!");
    }
    // No spaces between words, and a vocabulary for each language.
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "en-ja", ec)) {
        EXPECT_TEXT(translate("ja", "en", "今夜来る？19時に駅で会おう。"), "Are you coming tonight? See you at the station at 19:00.");
        EXPECT_TEXT(translate("en", "ja", "Wow, great! See you at half past seven."), "わあ、いいね！7時30分にまた会いましょう。");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "zh-Hans-en", ec)) {
        EXPECT_TEXT(translate("zh-CN", "en", "我们八点三刻见。"), "See you at 8:45.");
        EXPECT_TEXT(translate("en", "zh", "Hello, how are you? See you at 8."), "你好，你好吗？8点见。");
    }
    if (fs::exists(UltraCanvas::PathFromUtf8(root) / "zh-Hant-en", ec)) {
        EXPECT_TEXT(translate("zh-TW", "en", "你今晚來嗎？"), "Are you coming tonight?");
        EXPECT_TEXT(translate("en", "zh-TW", "See you at 8."), "八點見。");
    }
    std::cout << "real models: translated" << std::endl;
}

} // namespace

int main() {
    TestKernel();
    TestVocabulary();
    TestNetwork();
    TestSentences();
    TestProtected();
    TestClockTimes();
    TestClockPhrases();
    TestLanguageGuess();
    TestTranslator();
    TestInstall();
    const std::string models = UltraCanvas::GetEnvUtf8("ULTRAAI_TEST_MARIAN_MODELS");
    if (models.empty()) {
        std::cout << "SKIP: the checks on real models (ULTRAAI_TEST_MARIAN_MODELS is not set)" << std::endl;
    } else {
        TestRealModels(models);
    }
    std::cout << "test_marian_adapter: all checks passed" << std::endl;
    return 0;
}
