// Apps/FontFinder/core/FontFinderSettings.cpp
// See FontFinderSettings.h.
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "FontFinderSettings.h"

#include "DataFormats/UltraCanvasJSON.h"
#include "UltraCanvasPathUtf8.h"

#include <algorithm>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace FontFinder {

using UltraCanvas::JSONValue;

namespace {
const char* const kSettingsFile = "settings.json";
}

FontFinderSettings FontFinderSettings::Load(const std::string& folder) {
    FontFinderSettings settings;
    if (folder.empty()) return settings;
    const fs::path file = UltraCanvas::PathFromUtf8(folder) / kSettingsFile;
    std::error_code ec;
    if (!fs::exists(file, ec)) return settings;
    UltraCanvas::JSONParseResult parse;
    const JSONValue v = UltraCanvas::JSON::ParseFile(UltraCanvas::PathToUtf8(file), &parse);
    if (!parse.success || !v.IsObject()) return settings;
    settings.sampleText = v.Get("sampleText").GetString();
    settings.listShowsName = v.Get("listShows").GetString() == "name";
    settings.sampleSize = static_cast<int>(
        std::clamp<int64_t>(v.Get("sampleSize").GetInteger(settings.sampleSize), kMinSampleSize, kMaxSampleSize));
    settings.sort = v.Get("sort").GetString() == "newest" ? FontSort::Newest : FontSort::Name;
    settings.subset = v.Get("subset").GetString();
    settings.variableOnly = v.Get("variableOnly").GetBoolean(false);
    settings.hideInstalled = v.Get("hideInstalled").GetBoolean(false);
    for (const JSONValue& s : v.Get("sources").GetElements())
        if (s.IsString() && !s.GetString().empty()) settings.sources.push_back(s.GetString());
    return settings;
}

bool FontFinderSettings::Save(const std::string& folder) const {
    if (folder.empty()) return false;
    JSONValue v = JSONValue::MakeObject();
    v.Set("sampleText", sampleText);
    v.Set("listShows", listShowsName ? "name" : "text");
    v.Set("sampleSize", sampleSize);
    v.Set("sort", sort == FontSort::Newest ? "newest" : "name");
    v.Set("subset", subset);
    v.Set("variableOnly", variableOnly);
    v.Set("hideInstalled", hideInstalled);
    JSONValue list = JSONValue::MakeArray();
    for (const std::string& s : sources) list.Append(s);
    v.Set("sources", std::move(list));
    std::error_code ec;
    const fs::path dir = UltraCanvas::PathFromUtf8(folder);
    fs::create_directories(dir, ec);
    UltraCanvas::JSONSerializeOptions options;
    options.pretty = true;
    options.indentWidth = 2;
    return UltraCanvas::JSON::SerializeToFile(UltraCanvas::PathToUtf8(dir / kSettingsFile), v, options);
}

} // namespace FontFinder
