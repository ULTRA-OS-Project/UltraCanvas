// include/UltraScript/UltraScriptParser.h
// Reads the text of an UltraScript into a program the executor runs. The
// syntax is the specification's Modern style (JavaScript-like, dots and
// brackets); Natural and Classic are named here and refused with a message
// until their readers are written.
//
// What the Modern reader takes: let / var / const, assignment (= += -= *= /=
// %= ++ --), if / else, while, for (;;), for (x in list), break, continue,
// functions with return, ( ) [ ] { } . and the usual operators, // and
// /* */ comments, "text" and 'text'. A semicolon ends a statement; so does a
// new line. A line that begins with ( or [ is a statement of its own, not the
// call or index of the line above; one that begins with . goes on from it.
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
    Several       // `let a = 1, b = 2`: declarations in the scope they stand in
};

struct UltraScriptNode {
    UltraScriptNodeKind kind = UltraScriptNodeKind::Literal;
    int line = 0, column = 0;                // from 1
    bool flag = false;
    int depth = 1;                           // of the tree below, this node included
    std::string text;
    UltraScriptValue value;
    std::vector<std::string> names;
    std::vector<std::unique_ptr<UltraScriptNode>> children;
};

struct UltraScriptProgram {
    bool success = false;
    std::string errorMessage;                // of the first thing not understood
    int errorLine = 0, errorColumn = 0;
    std::unique_ptr<UltraScriptNode> body;   // a Block; null when !success
};

// ===== PARSER =====
class UltraScriptParser {
public:
    static UltraScriptProgram Parse(const std::string& script, UltraScriptSyntax syntax = UltraScriptSyntax::Modern);
    // The words a script cannot use for its own names.
    static const std::vector<std::string>& Keywords();
};

} // namespace UltraCanvas
