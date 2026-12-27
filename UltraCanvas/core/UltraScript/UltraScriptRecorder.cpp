// core/UltraScript/UltraScriptRecorder.cpp
// Writes down what a person does as an UltraScript: see UltraScriptRecorder.h.
//
// The steps are kept, not the text: Undo takes one out, and the script is
// written anew from those left. In a statement an object is a mark round its
// key (Object, Objects); the writer puts in its place what the script calls
// it by then.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework

#include "UltraScript/UltraScriptRecorder.h"
#include "UltraScript/UltraScriptValue.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace UltraCanvas {

namespace {

// Round a key, round a list of keys, between the keys of a list, in front of
// a list whose order means nothing: characters no text of a statement holds,
// as Text() writes them another way.
constexpr char kObject = '\x01';
constexpr char kList = '\x02';
constexpr char kNext = '\x03';
constexpr char kAnyOrder = '\x04';

std::string Replaced(std::string text, const std::string& what, const std::string& by) {
    const size_t at = text.find(what);
    if (at != std::string::npos) text.replace(at, what.size(), by);
    return text;
}

UltraScriptRecorder::Keys KeysOf(const std::string& list) {
    UltraScriptRecorder::Keys keys;
    size_t from = 0;
    while (from < list.size()) {
        const size_t to = std::min(list.find(kNext, from), list.size());
        keys.push_back(list.substr(from, to - from));
        from = to + 1;
    }
    return keys;
}

// The marks of a statement one by one: `object` for a key, `list` for the
// keys of a list; what each returns stands in the mark's place.
template <class ObjectText, class ListText>
std::string Filled(const std::string& statement, ObjectText object, ListText list) {
    std::string out;
    for (size_t at = 0; at < statement.size(); ++at) {
        const char c = statement[at];
        if (c != kObject && c != kList) { out += c; continue; }
        const size_t end = std::min(statement.find(c, at + 1), statement.size());
        const std::string inside = statement.substr(at + 1, end - at - 1);
        const bool anyOrder = !inside.empty() && inside.front() == kAnyOrder;
        out += c == kObject ? object(inside) : list(KeysOf(anyOrder ? inside.substr(1) : inside), anyOrder);
        at = end;
    }
    return out;
}

} // namespace

// ===========================================================================
// WORDS
// ===========================================================================

std::string UltraScriptRecorder::Text(const std::string& text) {
    std::string out = "\"";
    for (const char c : text) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (static_cast<unsigned char>(c) >= 0x20) { out += c; break; }
                const char* hex = "0123456789ABCDEF";
                out += std::string("\\u00") + hex[(c >> 4) & 15] + hex[c & 15];
        }
    }
    return out + "\"";
}

std::string UltraScriptRecorder::Number(double value, int decimals) {
    const double unit = std::pow(10.0, decimals);
    const double rounded = std::round(value * unit) / unit;
    return UltraScriptNumberText(rounded == 0 ? 0.0 : rounded);      // never -0
}

std::string UltraScriptRecorder::Colour(const Color& colour) { return "\"" + UltraScriptValue(colour).ToText() + "\""; }

std::string UltraScriptRecorder::Object(const std::string& key) { return kObject + key + kObject; }

std::string UltraScriptRecorder::Objects(const Keys& keys, bool anyOrder) {
    std::string out(1, kList);
    if (anyOrder) out += kAnyOrder;
    for (size_t i = 0; i < keys.size(); ++i) out += (i ? std::string(1, kNext) : std::string()) + keys[i];
    return out + kList;
}

// ===========================================================================
// A STEP
// ===========================================================================

void UltraScriptRecorder::Step::Put(Kind kind, Keys keys, std::vector<std::string> lines, std::string word, std::string scope) {
    Part p;
    p.kind = kind;
    p.keys = std::move(keys);
    p.lines = std::move(lines);
    p.word = std::move(word);
    p.scope = std::move(scope);
    parts.push_back(std::move(p));
}

void UltraScriptRecorder::Step::Say(std::string statement) { Put(Kind::Say, {}, { std::move(statement) }); }
void UltraScriptRecorder::Step::Edit(Keys objects, std::vector<std::string> lines) {
    if (!objects.empty() && !lines.empty()) Put(Kind::Edit, std::move(objects), std::move(lines));
}
void UltraScriptRecorder::Step::Make(const std::string& key, const std::string& word, std::string expression) { Put(Kind::Make, { key }, { std::move(expression) }, word); }
void UltraScriptRecorder::Step::Name(const std::string& key, const std::string& word, std::string expression) { Put(Kind::Name, { key }, { std::move(expression) }, word); }
void UltraScriptRecorder::Step::NameList(Keys keys, const std::string& word, std::string expression) { Put(Kind::NameList, std::move(keys), { std::move(expression) }, word); }
void UltraScriptRecorder::Step::Note(std::string text) { Put(Kind::Note, {}, { std::move(text) }); }
void UltraScriptRecorder::Step::Need(const std::string& property, std::string value, const std::string& scope) { Put(Kind::Need, {}, { std::move(value) }, property, scope); }
void UltraScriptRecorder::Step::Leave(const std::string& property, std::string value, const std::string& scope) { Put(Kind::Leave, {}, { std::move(value) }, property, scope); }

bool UltraScriptRecorder::Step::IsEmpty() const {
    return std::none_of(parts.begin(), parts.end(), [](const Part& p) { return p.kind == Kind::Say || p.kind == Kind::Edit || p.kind == Kind::Make || p.kind == Kind::Note; });
}

// ===========================================================================
// THE STEPS
// ===========================================================================

void UltraScriptRecorder::Add(Step step, const std::string& track, bool replacesLast) {
    undone[track].clear();
    entries.push_back({ std::move(step), track, replacesLast && !entries.empty() });
}

bool UltraScriptRecorder::TakeBack(const std::string& track) {
    for (size_t i = entries.size(); i-- > 0; ) {
        if (entries[i].track != track) continue;
        // One that stood for this one as well cannot stand without it.
        if (i + 1 < entries.size()) entries[i + 1].replacesLast = false;
        undone[track].push_back(std::move(entries[i]));
        entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(i));
        return true;
    }
    return false;
}

bool UltraScriptRecorder::BringBack(const std::string& track) {
    auto& back = undone[track];
    if (back.empty()) return false;
    entries.push_back(std::move(back.back()));
    back.pop_back();
    if (entries.size() < 2 || entries[entries.size() - 2].track != track) entries.back().replacesLast = false;
    return true;
}

void UltraScriptRecorder::Clear() {
    beginning = Step();
    entries.clear();
    undone.clear();
}

std::vector<const UltraScriptRecorder::Entry*> UltraScriptRecorder::Standing() const {
    std::vector<const Entry*> standing;
    for (const auto& e : entries) {
        if (e.replacesLast && !standing.empty()) standing.pop_back();
        standing.push_back(&e);
    }
    return standing;
}

size_t UltraScriptRecorder::StepCount() const {
    const auto standing = Standing();
    return static_cast<size_t>(std::count_if(standing.begin(), standing.end(), [](const Entry* e) { return !e->step.IsEmpty(); }));
}

// ===========================================================================
// WRITING THE SCRIPT
// ===========================================================================

struct UltraScriptRecorder::Writer {
    using Part = Step::Part;
    using Kind = Step::Kind;

    const UltraScriptRecorder& recorder;
    // How often each name was spoken of in the writing before this one; a
    // name nothing speaks of is not written, and an object reached the long
    // way more than once gets a name.
    const std::map<std::string, int>* before = nullptr;
    std::map<std::string, int> spoken;

    std::string out;
    std::map<std::string, std::string> names;           // of objects, by their key; "" for one that is out of reach
    struct List { Keys keys; std::set<std::string> members; std::string name; std::string id; };
    std::vector<List> lists;
    std::map<std::string, int> numbers;                 // the last number behind each word
    std::map<std::string, std::string> settings;        // what the script has left where, by scope and property
    std::string pending;                                // names to write before the statement in hand

    explicit Writer(const UltraScriptRecorder& r) : recorder(r) {}

    int SpokenBefore(const std::string& what) const {
        if (!before) return 1;
        const auto it = before->find(what);
        return it == before->end() ? 0 : it->second;
    }

    std::string NewName(const std::string& word) { return word + std::to_string(++numbers[word]); }

    void Line(const std::string& text) {
        set.clear();
        out += pending + text + "\n";
        pending.clear();
    }

    // `who.property = value`: when nothing but properties of the same object
    // was set since its last value, that one is no longer worth a line.
    // A property set to null can take others with it, so it ends the row.
    struct Setting { std::string who, property; size_t at = 0, length = 0; };
    std::vector<Setting> set;
    void Say(const std::string& who, const std::string& what) {
        const size_t equals = what.find(" = ");
        const bool sets = !what.empty() && what.front() == '.' && equals != std::string::npos && what.find_first_of("([ ") == equals &&
                          what.substr(equals + 3) != "null";
        if (!sets || !pending.empty() || (!set.empty() && set.front().who != who)) set.clear();
        const std::string line = who + what + ";\n";
        if (!sets) { Line(who + what + ";"); return; }
        const std::string property = what.substr(1, equals - 1);
        const auto old = std::find_if(set.begin(), set.end(), [&property](const Setting& s) { return s.property == property; });
        if (old != set.end()) {
            const Setting gone = *old;
            out.erase(gone.at, gone.length);
            set.erase(old);
            for (auto& s : set) if (s.at > gone.at) s.at -= gone.length;
        }
        out += pending;
        pending.clear();
        set.push_back({ who, property, out.size(), line.size() });
        out += line;
    }

    // ----- objects -----
    const List* ListOfJust(const Keys& keys, bool sameOrder) const {
        for (auto it = lists.rbegin(); it != lists.rend(); ++it) {
            if (it->keys.size() != keys.size()) continue;
            if (sameOrder ? it->keys == keys : it->members == std::set<std::string>(keys.begin(), keys.end())) return &*it;
        }
        return nullptr;
    }

    bool InReach(const std::string& key, const std::set<std::string>& madeHere) const {
        if (madeHere.count(key)) return true;
        const auto it = names.find(key);
        if (it != names.end()) return !it->second.empty();
        for (const auto& l : lists) if (l.members.count(key)) return true;
        return recorder.onReach && !recorder.onReach(key).expression.empty();
    }

    std::string NameOf(const std::string& key) {
        const auto it = names.find(key);
        if (it != names.end()) { ++spoken["object " + key]; return it->second; }
        for (auto l = lists.rbegin(); l != lists.rend(); ++l) {
            const auto at = std::find(l->keys.begin(), l->keys.end(), key);
            if (at == l->keys.end()) continue;
            ++spoken[l->id];
            return l->name + "[" + std::to_string(at - l->keys.begin()) + "]";
        }
        const std::string what = "reached " + key;
        ++spoken[what];
        const Reach reach = recorder.onReach ? recorder.onReach(key) : Reach();
        if (!before || SpokenBefore(what) < 2) return reach.expression;
        const std::string name = NewName(reach.word.empty() ? recorder.loopWord : reach.word);
        pending += "const " + name + " = " + reach.expression + ";\n";
        // Each further use counts on, so that the next writing decides as this one did.
        names[key] = name;
        reached.insert(key);
        return name;
    }
    std::set<std::string> reached;

    std::string NamesOf(const Keys& keys, bool anyOrder) {
        if (const List* l = ListOfJust(keys, !anyOrder)) { ++spoken[l->id]; return l->name; }
        std::string text = "[";
        for (const auto& k : keys) text += (text.size() > 1 ? ", " : "") + NameOf(k);
        return text + "]";
    }

    std::string Written(const std::string& statement) {
        return Filled(statement, [this](const std::string& key) { return NameOf(key); }, [this](const Keys& keys, bool anyOrder) { return NamesOf(keys, anyOrder); });
    }

    // Every object the statement speaks of can be reached.
    bool CanSay(const std::string& statement, const std::set<std::string>& madeHere) const {
        bool all = true;
        Filled(statement, [&](const std::string& key) { all = all && InReach(key, madeHere); return std::string(); },
               [&](const Keys& keys, bool) { for (const auto& k : keys) all = all && InReach(k, madeHere); return std::string(); });
        return all;
    }

    // ----- a step -----
    void WriteEdit(const Part& p) {
        Keys keys;
        for (const auto& k : p.keys) if (InReach(k, {})) keys.push_back(k);
        if (keys.empty()) return;
        const bool named = names.count(keys.front()) != 0;
        const List* list = keys.size() > 1 || !named ? ListOfJust(keys, false) : nullptr;
        if (keys.size() == 1 && !list) {
            for (const auto& line : p.lines) {
                const std::string statement = Written(line);
                const std::string name = NameOf(keys.front());
                Say(name, statement);
            }
            return;
        }
        std::vector<std::string> body;
        for (const auto& line : p.lines) body.push_back(recorder.loopWord + Written(line) + ";");
        std::string over;
        if (list) { ++spoken[list->id]; over = list->name; }
        else over = NamesOf(keys, true);
        const std::string head = "for (" + recorder.loopWord + " in " + over + ")";
        if (body.size() == 1) { Say(head + " " + recorder.loopWord, body.front().substr(recorder.loopWord.size(), body.front().size() - recorder.loopWord.size() - 1)); return; }
        Line(head + " {");
        for (const auto& b : body) Line("    " + b);
        Line("}");
    }

    void Write(const Step& step, const std::string& stepId) {
        // Whether everything it speaks of is there: a statement that cannot
        // be said takes the step with it, as the ones after build on it.
        std::set<std::string> madeHere;
        bool sayable = true, left = false;
        for (const auto& p : step.parts) {
            switch (p.kind) {
                case Kind::Edit:
                    for (const auto& k : p.keys) if (!InReach(k, madeHere)) left = true;
                    for (const auto& line : p.lines) sayable = sayable && CanSay(line, madeHere);
                    break;
                case Kind::Name: case Kind::NameList: case Kind::Leave: break;
                default: for (const auto& line : p.lines) sayable = sayable && CanSay(line, madeHere);
            }
            if (p.kind == Kind::Make || p.kind == Kind::Name || p.kind == Kind::NameList) madeHere.insert(p.keys.begin(), p.keys.end());
        }
        if (!sayable) {
            Line("// " + Replaced(recorder.notRecorded, "{0}", step.label));
            for (const auto& p : step.parts)
                if (p.kind == Kind::Make || p.kind == Kind::Name || p.kind == Kind::NameList) for (const auto& k : p.keys) names[k] = std::string();
            return;
        }
        if (left) Line("// " + Replaced(recorder.notRecorded, "{0}", step.label));
        size_t number = 0;
        for (const auto& p : step.parts) {
            ++number;
            switch (p.kind) {
                case Kind::Say: Line(Written(p.lines.front()) + ";"); break;
                case Kind::Note: Line("// " + p.lines.front()); break;
                case Kind::Edit: WriteEdit(p); break;
                case Kind::Make: {
                    const std::string statement = Written(p.lines.front()) + ";";
                    if (SpokenBefore("object " + p.keys.front()) == 0) { Line(statement); names[p.keys.front()] = p.word; break; }
                    const std::string name = NewName(p.word);
                    Line("const " + name + " = " + statement);
                    names[p.keys.front()] = name;
                    break;
                }
                case Kind::Name: {
                    if (SpokenBefore("object " + p.keys.front()) == 0 || !CanSay(p.lines.front(), {})) break;
                    const std::string statement = Written(p.lines.front()) + ";";
                    const std::string name = NewName(p.word);
                    Line("const " + name + " = " + statement);
                    names[p.keys.front()] = name;
                    break;
                }
                case Kind::NameList: {
                    List l;
                    l.id = "list " + stepId + " " + std::to_string(number);
                    if (SpokenBefore(l.id) == 0 || p.keys.empty()) break;
                    l.keys = p.keys;
                    l.members.insert(p.keys.begin(), p.keys.end());
                    l.name = stepId.empty() ? p.word : NewName(p.word);
                    Line("const " + l.name + " = " + Written(p.lines.front()) + ";");
                    lists.push_back(std::move(l));
                    break;
                }
                case Kind::Need: {
                    std::string& now = settings[p.scope + "\n" + p.word];
                    if (now == p.lines.front()) break;
                    now = p.lines.front();
                    Line(p.word + " = " + Written(now) + ";");
                    break;
                }
                case Kind::Leave: settings[p.scope + "\n" + p.word] = p.lines.front(); break;
            }
        }
    }

    void WriteAll(const std::vector<const Entry*>& steps) {
        Write(recorder.beginning, std::string());
        for (size_t i = 0; i < steps.size(); ++i) Write(steps[i]->step, std::to_string(i + 1));
    }
};

std::string UltraScriptRecorder::Script(const std::vector<std::string>& heading) const {
    const auto steps = Standing();
    // The first writing names everything and counts what is spoken of; each
    // one after leaves out what nothing spoke of in the one before, until
    // nothing more goes. A name needs another one at most as deep as groups
    // are nested, so this ends soon; the bound is for safety.
    std::map<std::string, int> spoken;
    std::string text;
    for (int round = 0; round < 64; ++round) {
        Writer writer(*this);
        if (round > 0) writer.before = &spoken;
        writer.WriteAll(steps);
        // An object that got a name for being reached twice stays so.
        for (const auto& key : writer.reached) writer.spoken["reached " + key] = std::max(2, writer.spoken["reached " + key]);
        text = std::move(writer.out);
        if (round > 0 && writer.spoken == spoken) break;
        spoken = std::move(writer.spoken);
    }
    std::string top;
    for (const auto& line : heading) top += "// " + line + "\n";
    return top.empty() || text.empty() ? top + text : top + "\n" + text;
}

} // namespace UltraCanvas
