// include/UltraScript/UltraScriptWriter.h
// Writes a program as the text of a script, in any of the three syntaxes:
// what an editor needs to show a script the way its reader prefers, and a
// recorder to write in it. Comments and blank lines come along.
//
// The script does the same in each. Natural names the object in every
// sentence (set fill of sun to "red"); Classic puts what goes to one object
// into a tell block. What a syntax has no words for - i++ inside an
// expression, in Natural - is refused with the line.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraScript/UltraScriptObject.h"
#include "UltraScript/UltraScriptParser.h"

#include <string>

namespace UltraCanvas {

struct UltraScriptWritten {
    bool success = false;
    std::string text;
    std::string errorMessage;
    int errorLine = 0;
};

class UltraScriptWriter {
public:
    // `names`: what the script finds when it runs. In Natural and Classic the
    // objects decide what a word means, so a program read from them needs
    // the environment it is written for.
    static UltraScriptWritten Write(const UltraScriptProgram& program, UltraScriptSyntax syntax, const UltraScriptEnvironment& names);
    // Reads and writes. A script with an error in it is not written: the
    // result has the error.
    static UltraScriptWritten Translate(const std::string& script, UltraScriptSyntax from, UltraScriptSyntax to, const UltraScriptEnvironment& names);
};

} // namespace UltraCanvas
