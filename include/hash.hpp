#pragma once

#include <filesystem>
#include <string>

namespace meshcache {

    // Calculate the SHA-256 hash of a file.
    // Returns the hash as a 64-character hexadecimal string.
    std::string sha256_file(const std::filesystem::path& file_path);

}
