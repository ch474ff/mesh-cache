#include "content_store.hpp"
#include "hash.hpp"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

namespace meshcache {
std::string ContentStore::normalize_hash(
    const std::string& hash
) {

    // SHA-256 must contain exactly 64 hexadecimal characters.
    if (hash.size() != 64) {
        throw std::invalid_argument(
            "Invalid SHA-256 hash length"
        );
    }

    std::string normalized = hash;

    for (char& ch : normalized) {

        unsigned char c = static_cast<unsigned char>(ch);

        if (!std::isxdigit(c)) {
            throw std::invalid_argument(
                "Hash must contain only hexadecimal characters"
            );
        }

        // Convert uppercase hexadecimal characters to lowercase.
        ch = static_cast<char>(std::tolower(c));
    }

    return normalized;
}
    ContentStore::ContentStore(
        const std::filesystem::path& root
    )
        : root_(root),
          objects_dir_(root_ / "objects")
    {
        if (root_.empty()) {
            throw std::invalid_argument(
                "Cache directory cannot be empty"
            );
        }

        // Create the objects directory if it doesn't exist.
        std::filesystem::create_directories(objects_dir_);
    }
std::filesystem::path ContentStore::object_path_for(
    const std::string& hash
) const {

    std::string normalized = normalize_hash(hash);

    return objects_dir_ / normalized;
}
bool ContentStore::exists(const std::string& hash) const {

    std::filesystem::path object_path = object_path_for(hash);

    return std::filesystem::is_regular_file(object_path);
}
std::filesystem::path ContentStore::get(
    const std::string& hash
) const {

    std::filesystem::path object_path = object_path_for(hash);

    if (!std::filesystem::is_regular_file(object_path)) {

        throw std::runtime_error(
            "Object not found: " + hash
        );
    }

    return object_path;
}
std::string ContentStore::put(
    const std::filesystem::path& source_file
) {

    // 1. Validate the source file.
    if (!std::filesystem::is_regular_file(source_file)) {

        throw std::runtime_error(
            "Source file does not exist or is not a regular file: "
            + source_file.string()
        );
    }

    // 2. Calculate the SHA-256 hash.
    std::string hash = sha256_file(source_file);

    // 3. Determine the destination path.
    std::filesystem::path destination = object_path_for(hash);

    // 4. Check whether the object already exists.
    if (std::filesystem::exists(destination)) {

        if (!std::filesystem::is_regular_file(destination)) {
            throw std::runtime_error(
                "Object path exists but is not a regular file"
            );
        }

        // Verify that the existing object is correct.
        if (sha256_file(destination) == hash) {

            // Already stored. No need to create another copy.
            return hash;
        }

        // Existing object is corrupted. Remove it.
        std::filesystem::remove(destination);
    }

    // 5. Create a temporary filename.
    std::filesystem::path temporary = destination;
    temporary += ".tmp";

    // Remove any stale temporary file from an earlier failed attempt.
    if (std::filesystem::exists(temporary)) {
        std::filesystem::remove(temporary);
    }

    try {

        // 6. Copy the source into the temporary file.
        std::filesystem::copy_file(
            source_file,
            temporary
        );

        // 7. Verify the copied contents.
        std::string copied_hash = sha256_file(temporary);

        if (copied_hash != hash) {

            throw std::runtime_error(
                "File integrity check failed during storage"
            );
        }

        // 8. Move the temporary file into its final location.
        std::filesystem::rename(
            temporary,
            destination
        );

    }
    catch (...) {

        // Clean up temporary file if anything fails.
        std::error_code ignored;

        std::filesystem::remove(
            temporary,
            ignored
        );

        throw;
    }

    return hash;
}
}
