// Tests/UltraDatabase/test_main.cpp
// Entry point for the UltraDatabase test binary.
//   UltraDatabaseTests [part of a name]...   only the tests so named; an
//   argument that names none is a failure, not a run of nothing
// Version: 0.2.0 - only the tests named on the command line
// Version: 0.1.0
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

#include <algorithm>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    auto& tests = ultradb_test::Registry();
    const std::vector<std::string> wanted(argv + 1, argv + argc);
    auto named = [](const ultradb_test::TestCase& test, const std::string& part) {
        return test.name.find(part) != std::string::npos;
    };
    for (const std::string& part : wanted)
        if (std::none_of(tests.begin(), tests.end(), [&](const auto& t) { return named(t, part); })) {
            std::printf("No UltraDatabase test is named like '%s'\n", part.c_str());
            return 2;
        }
    if (!wanted.empty())
        std::erase_if(tests, [&](const auto& t) {
            return std::none_of(wanted.begin(), wanted.end(), [&](const auto& part) { return named(t, part); });
        });
    std::printf("Running UltraDatabase test suite\n\n");
    return ultradb_test::RunAll();
}
