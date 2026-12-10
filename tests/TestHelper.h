// TestHelper.h - tiny test framework (no external libraries)
#pragma once
#include <iostream>
static int g_failed = 0, g_total = 0;
#define CHECK(name, cond) do { ++g_total; if (cond) std::cout << "[PASS] " << name << "\n"; \
    else { ++g_failed; std::cout << "[FAIL] " << name << "  (line " << __LINE__ << ")\n"; } } while (0)
#define TEST_SUMMARY() (std::cout << "\n" << (g_total - g_failed) << "/" << g_total << " tests passed\n", g_failed == 0 ? 0 : 1)
