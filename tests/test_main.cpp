#include "test_framework.h"

int main() {
    int failed = 0;
    for (const auto& test : test_registry()) {
        try {
            test.func();
            std::cout << "PASS " << test.name << "\n";
        } catch (const std::exception& error) {
            ++failed;
            std::cerr << "FAIL " << test.name << ": " << error.what() << "\n";
        }
    }
    return failed == 0 ? 0 : 1;
}
