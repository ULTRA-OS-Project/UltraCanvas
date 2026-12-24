// include/UltraScript/UltraScriptParser.h
// Reads the text of an UltraScript into a program the executor runs, in one
// of its three syntaxes (Docs/Modules/UltraScript/README.md):
//
// Modern, like JavaScript: let / var / const, assignment (= += -= *= /= %= ++
// --), if / else, while, for (;;), for (x in list), break, continue, functions
// with return, ( ) [ ] { } . and the usual operators, // and /* */ comments,
// "text" and 'text'. A semicolon ends a statement; so does a new line. A line
// that begins with ( or [ is a statement of its own, not the call or index of
// the line above; one that begins with . goes on from it.
//
// Natural and Classic, English sentences like AppleScript's: set x to 5, move
// sun by 10, 20, fill of shape "Sun" of document, if ... then / end if, repeat
// / end repeat, tell ... / end tell, on name(...) / end name, -- comments. A
// line is a statement. One reader takes both: they differ in how a script is
// written (UltraScriptWriter.h) - Natural says of what in every sentence,
// Classic in tell blocks.
// Version: 1.1.0 - Natural and Classic; the comments of a script; SyntaxOf
// Version: 1.0.0 - the Modern syntax
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraScript/UltraScriptValue.h"

#include <memory>
#include <string>
#include <vector>

namespace UltraCanvas {

enum class UltraScriptSyntax { Modern, Natural, Classic };

// "Modern", "Natural", "Classic".
const char* UltraScriptSyntaxName(UltraScriptSyntax syntax);

// ===== THE PROGRAM =====
// One kind of node for everything; `text` and `children` mean what the kind
// says. A child that may be left out is a null pointer.
enum class UltraScriptNodeKind {
    // Expressions
    Literal,      // value
    Name,         // text
    ListOf,       // children: the items
    Unary,        // text: - + !           children: operand
    Binary,       // text: + - * / % == != < <= > >=     children: left, right
    Logical,      // text: && ||           children: left, right
    Choice,       // a ? b : c             children: condition, then, else
    Member,       // text: the name        children: object
    Index,        // children: list, index
    Call,         // text: function        children: arguments
    MemberCall,   // text: command         children: object, arguments
    Assign,       // text: = += -= *= /= %=              children: target, value
    Step,         // text: ++ --; prefix when `flag`     children: target
    // Statements
    Block,        // children: statements
    Declare,      // text: the name; names: let, var or const; constant when `flag`   children: value or null
    If,           // children: condition, then, else or null
    While,        // children: condition, body
    For,          // children: start, condition, step (each or null), body
    ForEach,      // text: the variable    children: list, body
    Break,
    Continue,
    Return,       // children: value or null
    Function,     // text: the name; names: the parameters   children: body
    Several,      // `let a = 1, b = 2`: declarations in the scope they stand in
    // Of Natural and Classic only
    Tell,         // tell x ... end tell        children: object, body
    IsWhat,       // x is visible: the property, or what is called so   text: the word    children: object
    Make          // make circle at 1, 2, 3 in page   text: circle      children: object or null, arguments
};

// What `flag` and `names` say in a program of Natural or Classic, where only
// the objects a script meets decide what a word means:
//   Name        flag: inside a tell - a word of the object told comes first
//   Call        flag: the same; names: the "to" of `move to 5, 5`
//   Member      flag: also a command without values, and of every object of a list
//   MemberCall  flag: a sentence, `move sun to 5, 5` - `text` the verb,
//               names: the "to"; a command of the object, else of the object
//               told with it, else a function
//   Make        flag: "make new ...", which finds newLayer before layer
//   Assign      flag: a variable set in a function is the function's own
// `names` of a Name or Member are the words it was written in, two or more.

struct UltraScriptNode {
    UltraScriptNodeKind kind = UltraScriptNodeKind::Literal;
    int line = 0, column = 0;                // from 1
    int endLine = 0;                         // of a statement: its last
    bool flag = false;
    int depth = 1;                           // of the tree below, this node included
    std::string text;                        // of a Literal: a number as written
    UltraScriptValue value;
    std::vector<std::string> names;
    std::vector<std::unique_ptr<UltraScriptNode>> children;
};

// Kept for writing the script in another syntax.
struct UltraScriptComment {
    int line = 0;
    bool alone = false;                      // nothing stands in front of it on its line
    std::string text;                        // behind the marker, one line
};

struct UltraScriptProgram {
    bool success = false;
    UltraScriptSyntax syntax = UltraScriptSyntax::Modern;
    std::string errorMessage;                // of the first thing not understood
    int errorLine = 0, errorColumn = 0;
    std::unique_ptr<UltraScriptNode> body;   // a Block; null when !success
    std::vector<UltraScriptComment> comments;
    std::vector<int> emptyLines;             // their numbers, for the same
};

// ===== PARSER =====
class UltraScriptParser {
public:
    static UltraScriptProgram Parse(const std::string& script, UltraScriptSyntax syntax = UltraScriptSyntax::Modern);
    // The words a script cannot use for its own names (in Natural and Classic
    // it can, as |end|).
    static const std::vector<std::string>& Keywords(UltraScriptSyntax syntax = UltraScriptSyntax::Modern);
    // Which syntax a script is written in, by its lines. An empty one, or one
    // that would read the same in each, is `otherwise`.
    static UltraScriptSyntax SyntaxOf(const std::string& script, UltraScriptSyntax otherwise = UltraScriptSyntax::Modern);
};

} // namespace UltraCanvas
