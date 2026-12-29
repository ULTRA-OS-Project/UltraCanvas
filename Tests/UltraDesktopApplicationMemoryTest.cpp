// Tests/UltraDesktopApplicationMemoryTest.cpp
// The order of the Task Manager's Memory page (SortApplicationMemory): by
// name, by processes and by memory, either way round, with a fixed order for
// what is equal, so rows do not change places from reading to reading.
// Headless.
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#include "UltraDesktopApplicationMemory.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

using namespace UltraDesktop;

static int testCount = 0, failCount = 0;
static void Check(const std::string& got, const std::string& wanted, const std::string& what) {
    ++testCount;
    if (got != wanted) { ++failCount; std::printf("FAIL: %s: %s, not %s\n", what.c_str(), got.c_str(), wanted.c_str()); }
}

int main() {
    const auto row = [](const std::string& id, const std::string& name, int processes, uint64_t memory) {
        ApplicationMemoryRow r;
        r.id = id;
        r.name = name;
        r.processes = processes;
        r.memoryBytes = memory;
        return r;
    };
    // e and f are two programs of one name and size.
    const std::vector<ApplicationMemoryRow> rows = {
        row("a", "Mail", 1, 400), row("b", "browser", 12, 900),   row("c", "Tool 10", 1, 50),
        row("d", "Tool 2", 1, 50), row("e", "Agent", 2, 50),      row("f", "Agent", 2, 50),
        row("g", "Office", 2, 5000000000ull)};                    // more than 32 bits
    // Every order of the reading leads to the same one of the page.
    const auto sorted = [&rows](ApplicationMemoryOrder order, bool ascending) {
        std::vector<ApplicationMemoryRow> given = rows;
        std::string first;
        const auto byId = [](const auto& a, const auto& b) { return a.id < b.id; };
        do {
            std::vector<ApplicationMemoryRow> now = given;
            SortApplicationMemory(now, order, ascending);
            std::string ids;
            for (const auto& r : now) ids += r.id;
            if (first.empty()) first = ids;
            if (ids != first) return "either " + first + " or " + ids;
        } while (std::next_permutation(given.begin(), given.end(), byId));
        return first;
    };
    Check(sorted(ApplicationMemoryOrder::Memory, false), "gbaefdc", "the largest first");
    Check(sorted(ApplicationMemoryOrder::Memory, true), "efdcabg", "the smallest first");
    Check(sorted(ApplicationMemoryOrder::Name, true), "efbagdc", "from A, small and capital letters alike, 2 before 10");
    Check(sorted(ApplicationMemoryOrder::Name, false), "cdgabef", "from Z");
    Check(sorted(ApplicationMemoryOrder::Processes, false), "bgefadc", "the most processes first, then the largest");
    Check(sorted(ApplicationMemoryOrder::Processes, true), "adcgefb", "the fewest first, then still the largest");

    std::vector<ApplicationMemoryRow> none;
    SortApplicationMemory(none, ApplicationMemoryOrder::Name, true);
    Check(std::to_string(none.size()), "0", "nothing to sort");

    std::printf("UltraDesktopApplicationMemoryTest: %d checks, %d failed\n", testCount, failCount);
    return failCount == 0 ? 0 : 1;
}
