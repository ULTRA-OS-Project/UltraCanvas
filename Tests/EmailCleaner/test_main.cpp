// Tests/EmailCleaner/test_main.cpp
// Entry point for the EmailCleaner engine test binary.
// Author: UltraCanvas Framework / ULTRA OS
#include "test_framework.h"

int main() {
    std::printf("Running EmailCleaner engine test suite\n\n");
    return emailcleaner_test::RunAll();
}
