#pragma once

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using TestFunc = void (*)();

struct TestCase {
    const char* name;
    TestFunc func;
};

inline std::vector<TestCase>& test_registry() {
    static std::vector<TestCase> tests;
    return tests;
}

struct Registrar {
    Registrar(const char* name, TestFunc func) {
        test_registry().push_back({name, func});
    }
};

#define TEST(name) \
    void name(); \
    Registrar registrar_##name(#name, name); \
    void name()

#define ASSERT_TRUE(value) \
    do { \
        if (!(value)) { \
            throw std::runtime_error(std::string("assertion failed: ") + #value); \
        } \
    } while (0)

#define ASSERT_EQ(expected, actual) \
    do { \
        auto expected_value = (expected); \
        auto actual_value = (actual); \
        if (!(expected_value == actual_value)) { \
            throw std::runtime_error("assertion failed: expected equality"); \
        } \
    } while (0)
