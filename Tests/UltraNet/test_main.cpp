// Tests/UltraNet/test_main.cpp
// Entry point for the UltraNet test binary. All TEST() bodies in the other
// translation units self-register; main() just runs them.
// Author: UltraCanvas Framework / ULTRA OS

#include "test_framework.h"

int main(int, char**) {
    return ultranet_test::RunAllTests();
}
