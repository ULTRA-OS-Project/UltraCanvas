// Tests/UltraMail/test_main.cpp
// Entry point for the UltraMail engine test binary.
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

int main() {
    // Each line out as it is written, so the last one names where it stopped.
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::printf("Running UltraMail engine test suite\n\n");
    return ultramail_test::RunAll();
}
