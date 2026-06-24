#include "hash.h"
#include "test_framework.h"

#include <cstdio>
#include <fstream>
#include <string>

TEST(sha256_hashes_file) {
    const std::wstring path = L"hash_test_input.txt";
    {
        std::ofstream file("hash_test_input.txt", std::ios::binary);
        file << "abc";
    }

    auto hash = sha256_file_hex(path);
    std::remove("hash_test_input.txt");

    ASSERT_EQ(std::wstring(L"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"), hash);
}

TEST(md5_hashes_file) {
    const std::wstring path = L"hash_test_input.txt";
    {
        std::ofstream file("hash_test_input.txt", std::ios::binary);
        file << "abc";
    }

    auto hash = md5_file_hex(path);
    std::remove("hash_test_input.txt");

    ASSERT_EQ(std::wstring(L"900150983cd24fb0d6963f7d28e17f72"), hash);
}
