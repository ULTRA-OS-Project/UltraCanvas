// core/UltraScript/UltraScriptObject.cpp
// UltraScript classes, the environment and the dictionary: see
// UltraScriptObject.h.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptObject.h"
#include "UltraScriptReading.h"
#include "UltraCanvasTextUtils.h"

#include <algorithm>

namespace UltraCanvas {

// ===== CALL =====

const UltraScriptValue& UltraScriptCall::operator[](size_t index) const {
    static const UltraScriptValue nothing;
    return index < arguments.size() ? arguments[index] : nothing;
}

UltraScriptValue UltraScriptCall::Fail(const std::string& text) {
    if (!failed) message = text;             // the first reason is the reason
    failed = true;
    return UltraScriptValue();
}

// ===== DECLARED TYPES =====

std::string UltraScriptTypeRef::Describe() const {
    std::string out = UltraScriptTypeName(type);
    if (!className.empty()) out = type == UltraScriptType::List ? "list of " + className : className;
    return orNull ? out + " or null" : out;
}

bool UltraScriptTypeRef::Accept(const UltraScriptValue& value, UltraScriptValue& out) const {
    if (value.IsNull()) {
        if (!orNull && type != UltraScriptType::Any && type != UltraScriptType::Void) return false;
        out = value;
        return true;
    }
    UltraScriptValue converted;
    if (!UltraScriptConvert(value, type, converted)) return false;
    if (!className.empty()) {
        const auto fits = [this](const UltraScriptValue& v) {
            return v.IsObject() && v.TypeName() == className && v.ObjectValue()->GetScriptOrigin() == origin;
        };
        if (type == UltraScriptType::Object && !fits(converted)) return false;
        if (type == UltraScriptType::List)
            for (const auto& item : converted.ListValue()->items) if (!fits(item)) return false;
    }
    out = std::move(converted);
    return true;
}

std::string UltraScriptDescribe(const UltraScriptValue& value) {
    if (value.IsObject() && value.ObjectValue()->GetScriptOrigin()) return value.ToText() + " of another application";
    if (value.IsNull() || value.IsObject()) return value.ToText();
    std::string text = value.ToText();
    if (UltraScriptTextLength(text) > 40) text = UltraScriptTextPart(text, 0, 40) + "...";
    return value.IsList() ? "the list " + text : value.IsString() ? "the text \"" + text + "\"" : value.TypeName() + " " + text;
}

bool UltraScriptAcceptArguments(const std::string& name, const std::vector<UltraScriptParameter>& parameters, bool anyNumber,
                                std::vector<UltraScriptValue>& arguments, std::string& error) {
    const size_t required = static_cast<size_t>(std::count_if(parameters.begin(), parameters.end(), [](const auto& p) { return !p.optional; }));
    if (arguments.size() < required || (!anyNumber && arguments.size() > parameters.size())) {
        std::string need;
        if (parameters.empty()) need = "takes no values";
        else if (required == parameters.size() && !anyNumber) need = "takes " + std::to_string(required) + (required == 1 ? " value" : " values");
        else if (arguments.size() < required) need = "takes at least " + std::to_string(required) + (required == 1 ? " value" : " values");
        else need = "takes at most " + std::to_string(parameters.size()) + (parameters.size() == 1 ? " value" : " values");
        error = UltraScriptSignature(name, parameters, anyNumber) + " " + need + ", not " + std::to_string(arguments.size());
        return false;
    }
    for (size_t i = 0; i < arguments.size(); ++i) {
        const UltraScriptParameter& p = parameters[std::min(i, parameters.size() - 1)];
        if (p.optional && arguments[i].IsNull()) continue;
        UltraScriptValue converted;
        if (!p.type.Accept(arguments[i], converted)) {
            error = p.name + " of " + UltraScriptSignature(name, parameters, anyNumber) + " must be " + p.type.Describe() + ", not " + UltraScriptDescribe(arguments[i]);
            return false;
        }
        arguments[i] = std::move(converted);
    }
    return true;
}

// ===== CLASSES =====

const UltraScriptProperty* UltraScriptClass::FindProperty(const std::string& propertyName) const {
    for (const auto& p : properties) if (p.name == propertyName) return &p;
    return nullptr;
}

const UltraScriptCommand* UltraScriptClass::FindCommand(const std::string& commandName) const {
    for (const auto& c : commands) if (c.name == commandName) return &c;
    return nullptr;
}

std::vector<std::string> UltraScriptClass::MemberNames() const {
    std::vector<std::string> names;
    for (const auto& p : properties) names.push_back(p.name);
    for (const auto& c : commands) names.push_back(c.name);
    return names;
}

// ===== ENVIRONMENT =====

UltraScriptEnvironment::UltraScriptEnvironment() {
    for (auto& f : UltraScriptStandardLibrary()) AddFunction(std::move(f));
    librarySize = functions.size();
    globals.push_back({ "pi", "3.14159..., the half circle in radians", UltraScriptValue(3.14159265358979323846) });
}

void UltraScriptEnvironment::SetGlobal(const std::string& name, UltraScriptValue value, const std::string& description) {
    for (auto& g : globals) {
        if (g.name != name) continue;
        g.value = std::move(value);
        g.description = description;
        return;
    }
    globals.insert(globals.end() - 1, { name, description, std::move(value) });   // pi stays last in the dictionary
}

void UltraScriptEnvironment::AddFunction(UltraScriptFunction function) {
    const auto it = functionIndex.find(function.name);
    if (it != functionIndex.end()) { functions[it->second] = std::move(function); return; }
    functionIndex[function.name] = functions.size();
    functions.push_back(std::move(function));
}

void UltraScriptEnvironment::AddClass(const UltraScriptClass& scriptClass) {
    if (std::find(classes.begin(), classes.end(), &scriptClass) == classes.end()) classes.push_back(&scriptClass);
}

const UltraScriptEnvironment::Global* UltraScriptEnvironment::FindGlobal(const std::string& name) const {
    for (const auto& g : globals) if (g.name == name) return &g;
    return nullptr;
}

const UltraScriptFunction* UltraScriptEnvironment::FindFunction(const std::string& name) const {
    const auto it = functionIndex.find(name);
    return it == functionIndex.end() ? nullptr : &functions[it->second];
}

// ===== DICTIONARY =====

namespace {
    std::string Xml(const std::string& text) {
        std::string out;
        for (char c : text) {
            switch (c) {
                case '&': out += "&amp;"; break;
                case '<': out += "&lt;"; break;
                case '>': out += "&gt;"; break;
                case '"': out += "&quot;"; break;
                default: out += c;
            }
        }
        return out;
    }

    void AddCommandXml(std::string& out, const std::string& indent, const std::string& name, const std::string& description,
                       const std::vector<UltraScriptParameter>& parameters, const UltraScriptTypeRef& result, bool anyNumber) {
        out += indent + "<command name=\"" + Xml(name) + "\" description=\"" + Xml(description) + "\"" +
               (anyNumber ? " repeat-last=\"true\"" : "") + ">\n";
        for (const auto& p : parameters)
            out += indent + "    <parameter name=\"" + Xml(p.name) + "\" type=\"" + Xml(p.type.Describe()) + "\"" +
                   (p.optional ? " optional=\"true\"" : "") + " description=\"" + Xml(p.description) + "\"/>\n";
        out += indent + "    <result type=\"" + Xml(result.Describe() == "null" ? "void" : result.Describe()) + "\"/>\n";
        out += indent + "</command>\n";
    }

    std::string ResultText(const UltraScriptTypeRef& result) {
        return result.type == UltraScriptType::Void ? std::string() : " -> " + result.Describe();
    }

    // lineWidth: line width.
    std::string SpokenName(const std::string& name) {
        std::string out;
        for (const auto& w : UltraScriptReading::SplitWords(name)) out += (out.empty() ? "" : " ") + w;
        return out;
    }

    // How a command is said in a sentence, as UltraScriptWriter writes it:
    // move ... by dx, dy; make circle at centerX, centerY, radius.
    std::string SentenceOf(const UltraScriptCommand& c) {
        const auto words = UltraScriptReading::SplitWords(c.name);
        const auto values = [&c](size_t from) {
            std::string out;
            for (size_t i = from; i < c.parameters.size(); ++i)
                out += (i > from ? ", " : "") + (c.parameters[i].optional ? "[" + c.parameters[i].name + "]" : c.parameters[i].name);
            return out;
        };
        const std::string word = c.word.empty() ? std::string() : " " + c.word + " ";
        if (c.makes) {
            const size_t first = !c.parameters.empty() && (c.word.empty() || c.parameters.front().type.type == UltraScriptType::String) ? 1 : 0;
            return "make " + SpokenName(c.name) + (first ? " " + c.parameters.front().name : std::string()) + (c.parameters.size() > first ? word + values(first) : std::string());
        }
        if (c.parameters.empty()) {
            if (words.size() == 2 && words[0] == "to") return (words[1] == "back" ? "send ... to " : "bring ... to ") + words[1];
            if (words.size() == 3 && words[1] == "to") return words[0] + " ... to " + words[2];
            return SpokenName(c.name) + (words.size() == 1 ? " ..." : " of ...");
        }
        if (!c.word.empty() && words.size() == 1) return c.name + " ..." + word + values(0);
        if (words.size() > 1 && words[1] == "to") return words[0] + " ... to " + values(0);
        if (words.size() == 1 && c.parameters.size() == 1) return c.name + " " + values(0) + " of ...";
        return c.name + "(" + values(0) + ") of ...";
    }

    void AddFunctionsText(std::string& out, const std::vector<UltraScriptFunction>& functions, size_t from, size_t to) {
        for (size_t i = from; i < to; ++i) {
            const auto& f = functions[i];
            out += "    " + UltraScriptSignature(f.name, f.parameters, f.anyNumber) + ResultText(f.result) + "\n        " + f.description + "\n";
        }
    }
}

std::string UltraScriptSignature(const std::string& name, const std::vector<UltraScriptParameter>& parameters, bool anyNumber) {
    std::string out = name + "(";
    for (size_t i = 0; i < parameters.size(); ++i) {
        if (i > 0) out += ", ";
        out += parameters[i].optional ? "[" + parameters[i].name + "]" : parameters[i].name;
    }
    return out + (anyNumber ? ", ...)" : ")");
}

std::string UltraScriptEnvironment::DictionaryXml(const std::string& applicationName) const {
    std::string out = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<dictionary>\n";
    out += "    <suite name=\"Standard Suite\" description=\"The functions every script has\">\n";
    for (size_t i = 0; i < librarySize; ++i) {
        const auto& f = functions[i];
        AddCommandXml(out, "        ", f.name, f.description, f.parameters, f.result, f.anyNumber);
    }
    out += "    </suite>\n    <suite name=\"" + Xml(applicationName) + " Suite\" description=\"What " + Xml(applicationName) + " adds\">\n";
    for (const auto& g : globals)
        out += "        <global name=\"" + Xml(g.name) + "\" type=\"" + Xml(g.value.TypeName()) + "\" description=\"" + Xml(g.description) + "\"/>\n";
    for (size_t i = librarySize; i < functions.size(); ++i) {
        const auto& f = functions[i];
        AddCommandXml(out, "        ", f.name, f.description, f.parameters, f.result, f.anyNumber);
    }
    for (const auto* c : classes) {
        out += "        <class name=\"" + Xml(c->Name()) + "\" description=\"" + Xml(c->Description()) + "\">\n";
        for (const auto& p : c->Properties()) {
            out += "            <property name=\"" + Xml(p.name) + "\" type=\"" + Xml(p.type.Describe()) + "\" access=\"" + (p.set ? "rw" : "r") + "\">\n";
            out += "                <description>" + Xml(p.description) + "</description>\n            </property>\n";
        }
        for (const auto& command : c->Commands())
            AddCommandXml(out, "            ", command.name, command.description, command.parameters, command.result, false);
        out += "        </class>\n";
    }
    return out + "    </suite>\n</dictionary>\n";
}

std::string UltraScriptEnvironment::DictionaryText(UltraScriptSyntax syntax) const {
    const bool english = syntax != UltraScriptSyntax::Modern;
    std::string out;
    if (!globals.empty()) {
        out += "NAMES\n";
        for (const auto& g : globals) out += "    " + g.name + ": " + g.value.TypeName() + "\n        " + g.description + "\n";
        out += "\n";
    }
    for (const auto* c : classes) {
        std::string title = c->Name();
        std::transform(title.begin(), title.end(), title.begin(), [](char ch) { return ch >= 'a' && ch <= 'z' ? static_cast<char>(ch - 32) : ch; });
        out += title + "\n    " + c->Description() + "\n\n";
        for (const auto& p : c->Properties())
            out += "    " + (english ? SpokenName(p.name) : p.name) + ": " + p.type.Describe() + (p.set ? "" : ", read only") + "\n        " + p.description + "\n";
        for (const auto& command : c->Commands())
            out += "    " + (english ? SentenceOf(command) : UltraScriptSignature(command.name, command.parameters)) + ResultText(command.result) + "\n        " + command.description + "\n";
        out += "\n";
    }
    if (functions.size() > librarySize) {
        out += "FUNCTIONS OF THE APPLICATION\n";
        AddFunctionsText(out, functions, librarySize, functions.size());
        out += "\n";
    }
    out += "FUNCTIONS OF EVERY SCRIPT\n";
    AddFunctionsText(out, functions, 0, librarySize);
    return out;
}

// ===== DID YOU MEAN =====

std::string UltraScriptNearestName(const std::string& wrong, const std::vector<std::string>& known) {
    const std::string word = ToLowerCase(wrong);
    if (word.empty() || word.size() > 64) return std::string();
    std::string best;
    size_t bestDistance = std::max<size_t>(1, word.size() / 3) + 1;      // a third of the letters may be wrong
    for (const auto& name : known) {
        const std::string candidate = ToLowerCase(name);
        if (candidate.size() > 64) continue;
        // Letters wrong, missing, too many, or two of them swapped.
        std::vector<std::vector<size_t>> d(word.size() + 1, std::vector<size_t>(candidate.size() + 1));
        for (size_t i = 0; i <= word.size(); ++i) {
            for (size_t j = 0; j <= candidate.size(); ++j) {
                if (i == 0 || j == 0) { d[i][j] = i + j; continue; }
                const size_t same = word[i - 1] == candidate[j - 1] ? 0 : 1;
                d[i][j] = std::min({ d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + same });
                if (i > 1 && j > 1 && word[i - 1] == candidate[j - 2] && word[i - 2] == candidate[j - 1])
                    d[i][j] = std::min(d[i][j], d[i - 2][j - 2] + 1);
            }
        }
        if (d.back().back() < bestDistance) { bestDistance = d.back().back(); best = name; }
    }
    return best;
}

} // namespace UltraCanvas
