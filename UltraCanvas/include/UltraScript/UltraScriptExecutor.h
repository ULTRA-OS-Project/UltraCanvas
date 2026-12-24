// include/UltraScript/UltraScriptExecutor.h
// Runs an UltraScript in an environment (UltraScriptObject.h) and reports
// what came of it. A script can do what the environment offers and nothing
// else: there is no way from it to files, the network, other programs or
// native code unless the application adds one.
//
//     UltraScriptEnvironment names;
//     names.SetGlobal("document", UltraScriptValue(documentObject), "The drawing");
//     UltraScriptExecutor executor(names);
//     executor.onLog = [&](const std::string& line) { output += line + "\n"; };
//     const UltraScriptResult result = executor.Execute(script);
//     if (!result.success) ShowError(result.ErrorText());
//
// It runs on the calling thread and returns when the script has ended, which
// the limits see to: a script that would run for ever is stopped.
// Version: 1.0.0
// Last Modified: 2026-12-23
// Author: UltraCanvas Framework
#pragma once

#include "UltraScript/UltraScriptObject.h"
#include "UltraScript/UltraScriptParser.h"

#include <functional>
#include <string>

namespace UltraCanvas {

struct UltraScriptLimits {
    double seconds = 30.0;                         // of running; 0: no limit
    int callDepth = 200;                           // functions called by functions
    size_t textBytes = 8u * 1024u * 1024u;         // of one text
    size_t logLines = 10000;                       // written by log(); one more line says it stopped
};

class UltraScriptExecutor {
public:
    explicit UltraScriptExecutor(const UltraScriptEnvironment& environment) : names(environment) {}

    UltraScriptLimits limits;
    std::function<void(const std::string&)> onLog;
    // Asked now and then while the script runs; false stops it ("Stopped").
    std::function<bool()> onKeepRunning;

    UltraScriptResult Execute(const std::string& script, UltraScriptSyntax syntax = UltraScriptSyntax::Modern) const;
    UltraScriptResult Execute(const UltraScriptProgram& program) const;

private:
    const UltraScriptEnvironment& names;
};

} // namespace UltraCanvas
