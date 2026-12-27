// UltraAI/adapters/_shared/include/UltraAIOwnUse.h
// Whether this computer's user is using AI right now, told between all the
// programs that use UltraAI (the dashboard, ChatCube, Texter, ...). Who asks
// it is the part that lends the computer to an Ultra AI Pool
// (UltraAIPool.h): the owner's own AI always comes first, so the pool gets
// nothing while it works and for kQuietSeconds after it.
//
// Marked where every request passes, so an adapter has nothing to do:
//  - UltraNetTransport, for every POST and WebSocket of an adapter - a
//    question to a service or to an engine on this computer;
//  - LocalRuntime::Ensure, while a model is loaded for one.
// An adapter that computes inside the process (llama.cpp, Moonshine, Marian) holds a
// Begin() of its own for as long as it computes.
//
// What the pool asks through the same adapters is not the owner's: the pool's
// worker makes its models and asks them inside a LentScope, and nothing is
// marked there.
//
// Between processes it is a file, <local data folder>/UltraAI/in-use, locked
// (shared) while a request runs and dated when the last one began or ended.
// The system drops the lock when a program ends, however it ends, so a crash
// blocks nothing for longer than kQuietSeconds. The file is empty: it says
// when, never what or by which program.
// Version: 0.1.0
// Last Modified: 2026-12-26
// Author: UltraAI Module
#pragma once

#include <memory>
#include <string>

namespace UltraAI {

class OwnUse {
public:
    // The owner thinks, reads the answer and types the next question: the
    // time after a request that still counts as use.
    static constexpr double kQuietSeconds = 300.0;

    // The owner's AI works for as long as the result lives. Null (and
    // nothing marked) inside a LentScope. Never waits, never fails: where
    // the file cannot be written, this process alone knows.
    static std::shared_ptr<void> Begin();

    // While one lives on a thread, what that thread asks is asked for
    // somebody else.
    class LentScope {
    public:
        LentScope();
        ~LentScope();
        LentScope(const LentScope&) = delete;
        LentScope& operator=(const LentScope&) = delete;
    };
    static bool Lent();

    // What any program of this user does or did.
    struct Seen {
        bool   now = false;             // a request runs
        double secondsAgo = -1.0;       // since the last one began or ended; -1 = none on record
    };
    static Seen Look();
    // Whether the owner's AI comes first now: a request runs, or the last
    // one was less than kQuietSeconds ago.
    static bool Blocks();

    // Where the file is, UTF-8; "" = the place above. What was before is
    // forgotten. For tests, while nothing runs.
    static void SetFolder(const std::string& folder);
};

} // namespace UltraAI
