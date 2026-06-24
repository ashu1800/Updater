#include "hash.h"

#include <windows.h>
#include <bcrypt.h>

#include <array>
#include <stdexcept>
#include <vector>

namespace {

struct AlgHandle {
    BCRYPT_ALG_HANDLE value = nullptr;
    ~AlgHandle() {
        if (value) {
            BCryptCloseAlgorithmProvider(value, 0);
        }
    }
};

struct HashHandle {
    BCRYPT_HASH_HANDLE value = nullptr;
    ~HashHandle() {
        if (value) {
            BCryptDestroyHash(value);
        }
    }
};

struct FileHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~FileHandle() {
        if (value != INVALID_HANDLE_VALUE) {
            CloseHandle(value);
        }
    }
};

void check_status(NTSTATUS status, const char* message) {
    if (status < 0) {
        throw std::runtime_error(message);
    }
}

std::wstring to_hex(const unsigned char* bytes, size_t size) {
    static constexpr wchar_t digits[] = L"0123456789abcdef";
    std::wstring output;
    output.reserve(size * 2);
    for (size_t index = 0; index < size; ++index) {
        output.push_back(digits[(bytes[index] >> 4) & 0x0f]);
        output.push_back(digits[bytes[index] & 0x0f]);
    }
    return output;
}

std::wstring hash_file_hex(const std::wstring& path,
                           const wchar_t* algorithm_name,
                           size_t digest_size) {
    FileHandle file{CreateFileW(path.c_str(), GENERIC_READ,
                                FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if (file.value == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("failed to open file for hashing");
    }

    AlgHandle algorithm;
    check_status(BCryptOpenAlgorithmProvider(&algorithm.value, algorithm_name, nullptr, 0),
                 "failed to open hash provider");

    DWORD object_size = 0;
    DWORD result_size = 0;
    check_status(BCryptGetProperty(algorithm.value, BCRYPT_OBJECT_LENGTH,
                                   reinterpret_cast<PUCHAR>(&object_size),
                                   sizeof(object_size), &result_size, 0),
                 "failed to read hash object size");

    std::vector<unsigned char> object_buffer(object_size);
    HashHandle hash;
    check_status(BCryptCreateHash(algorithm.value, &hash.value, object_buffer.data(),
                                  object_size, nullptr, 0, 0),
                 "failed to create hash");

    std::array<char, 64 * 1024> buffer{};
    while (true) {
        DWORD read = 0;
        if (!ReadFile(file.value, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr)) {
            throw std::runtime_error("failed to read file for hashing");
        }
        if (read == 0) {
            break;
        }
        if (read > 0) {
            check_status(BCryptHashData(hash.value, reinterpret_cast<PUCHAR>(buffer.data()),
                                        read, 0),
                         "failed to hash data");
        }
    }

    std::vector<unsigned char> digest(digest_size);
    check_status(BCryptFinishHash(hash.value, digest.data(), static_cast<ULONG>(digest.size()), 0),
                 "failed to finish hash");

    return to_hex(digest.data(), digest.size());
}

}  // namespace

std::wstring sha256_file_hex(const std::wstring& path) {
    return hash_file_hex(path, BCRYPT_SHA256_ALGORITHM, 32);
}

std::wstring md5_file_hex(const std::wstring& path) {
    return hash_file_hex(path, BCRYPT_MD5_ALGORITHM, 16);
}
