// include/UltraScript/UltraScriptRecorder.h
// Writes down what a person does in an application as an UltraScript. The
// application says what each action came to - a step of statements about its
// objects - and the recorder makes a script of the steps: it names what they
// make, keeps the list of steps in line with Undo and Redo, says a thing once
// for several objects, and switches page, layer or selection only when a
// step needs another one.
//
//     UltraScriptRecorder recorder;
//     UltraScriptRecorder::Step step("Rectangle");
//     step.Make("el_7", "rectangle", "document.rectangle(10, 10, 50, 30)");
//     step.Edit({ "el_7" }, { ".fill = \"#FF0000\"" });
//     recorder.Add(step);
//     recorder.Script();   // const rectangle1 = document.rectangle(10, 10, 50, 30);
//                          // rectangle1.fill = "#FF0000";
//
// An object goes by a key of the application's, in most cases its id. What
// it is called in the script is settled when the script is written.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraCanvasCommonTypes.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace UltraCanvas {

class UltraScriptRecorder {
public:
    using Keys = std::vector<std::string>;

    // ===== WORDS OF A STATEMENT =====
    static std::string Text(const std::string& text);               // "Say \"hello\"", in quotes
    static std::string Number(double value, int decimals = 4);      // 12.5: no zeros nobody needs
    static std::string Colour(const Color& colour);                 // "#FF0000", in quotes
    // An object, and a list of objects, inside a statement. `anyOrder`: the
    // order means nothing, so a list the script has by another order will do.
    static std::string Object(const std::string& key);
    static std::string Objects(const Keys& keys, bool anyOrder = false);

    // ===== STEP =====
    // What one action came to. Its parts are written in the order given.
    class Step {
    public:
        // `actionLabel`: what the person knows the action as, "Move".
        explicit Step(std::string actionLabel = std::string()) : label(std::move(actionLabel)) {}

        // A statement as it is: "app.run(\"align.left\")". No semicolon.
        void Say(std::string statement);
        // The same said to each of the objects; a line begins with what
        // follows the object's name: ".move(10, 0)", ".fill = null".
        void Edit(Keys objects, std::vector<std::string> lines);
        // A statement that makes an object, called `word` and a number.
        void Make(const std::string& key, const std::string& word, std::string expression);
        // How to reach an object that is there after this step, and the
        // objects of a list. Written when a later statement speaks of them.
        void Name(const std::string& key, const std::string& word, std::string expression);
        void NameList(Keys keys, const std::string& word, std::string expression);
        // What the script cannot say: a comment.
        void Note(std::string text);
        // What must be set for the statements that follow ("document.pageNumber",
        // "2"): written when the script has it otherwise. `scope` tells the
        // same property of several things apart - the active layer of each page.
        void Need(const std::string& property, std::string value, const std::string& scope = std::string());
        // What the statements before left it at, without saying so.
        void Leave(const std::string& property, std::string value, const std::string& scope = std::string());

        // The parts of another step behind this one's.
        void Append(const Step& other) { parts.insert(parts.end(), other.parts.begin(), other.parts.end()); }

        bool IsEmpty() const;       // nothing to write
        std::string label;

    private:
        friend class UltraScriptRecorder;
        enum class Kind { Say, Edit, Make, Name, NameList, Note, Need, Leave };
        struct Part {
            Kind kind = Kind::Say;
            Keys keys;
            std::vector<std::string> lines;     // Say, Note: one; Make, Name, NameList: the expression; Need, Leave: the value
            std::string word;                   // Make, Name, NameList; Need, Leave: the property
            std::string scope;
        };
        void Put(Kind kind, Keys keys, std::vector<std::string> lines, std::string word = std::string(), std::string scope = std::string());
        std::vector<Part> parts;
    };

    // ===== RECORDING =====
    // What the script finds when it starts, for the first step to build on:
    // the list of what is selected, the page shown. Its Name and NameList are
    // written when used, like a step's; a NameList is called by its word alone.
    Step beginning;

    // How a script reaches an object no step has named: "document.shape(\"el_4\")"
    // and the word for a name of its own when it is spoken of more than once.
    // An empty expression: it cannot, and what is said about it is left out
    // with a note.
    struct Reach { std::string expression; std::string word; };
    std::function<Reach(const std::string& key)> onReach;

    // The comment for a step or a part of one that is left out; {0} is the
    // step's label. An application sets it in the user's language.
    std::string notRecorded = "Not recorded: {0}";
    // The variable of a loop over several objects.
    std::string loopWord = "shape";

    // `track`: which of the application's undo histories the action is in.
    // `replacesLast`: this step says what the last one says as well - a shape
    // moved twice, as one move; the last comes back when this one is undone.
    void Add(Step step, const std::string& track = std::string(), bool replacesLast = false);
    // Undo and Redo of a history: its last step is taken out, or comes back at
    // the end. False when the recording has none.
    bool TakeBack(const std::string& track = std::string());
    bool BringBack(const std::string& track = std::string());
    void Clear();

    size_t StepCount() const;       // that say something
    // The script of all steps. `heading`: comment lines above it.
    std::string Script(const std::vector<std::string>& heading = {}) const;

private:
    struct Entry {
        Step step;
        std::string track;
        bool replacesLast = false;
    };
    struct Writer;
    std::vector<const Entry*> Standing() const;     // without those a later one replaces
    std::vector<Entry> entries;
    std::map<std::string, std::vector<Entry>> undone;
};

} // namespace UltraCanvas
