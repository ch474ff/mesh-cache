
#include "content_store.hpp"
#include "hash.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <stdexcept>
#include <utility>
#include <string>

namespace meshcache {

// Generate unique temporary filenames within this process.
namespace {
    std::atomic<unsigned long long> temp_counter{0};

    std::filesystem::path make_temp_path(
        const std::filesystem::path& destination
    ) {
        auto id = temp_counter.fetch_add(1);

        std::filesystem::path temporary = destination;
        temporary += ".tmp." + std::to_string(id);

        return temporary;
    }
}

// Validate and normalize a SHA-256 hash.
std::string ContentStore::normalize_hash(
    const std::string& hash
) {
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

        ch = static_cast<char>(std::tolower(c));
    }

    return normalized;
}

// Initialize the content store.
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

    std::filesystem::create_directories(objects_dir_);
}

// Generate the storage path corresponding to a hash.
std::filesystem::path ContentStore::object_path_for(
    const std::string& hash
) const {
    std::string normalized = normalize_hash(hash);

    return objects_dir_ / normalized;
}

// Get or create the mutex associated with a content hash.
std::shared_ptr<std::mutex> ContentStore::mutex_for_hash(
    const std::string& hash
) {
    std::lock_guard<std::mutex> lock(mutex_registry_mutex_);

    auto it = object_mutexes_.find(hash);

    if (it != object_mutexes_.end()) {
        return it->second;
    }

    auto new_mutex = std::make_shared<std::mutex>();

    object_mutexes_[hash] = new_mutex;

    return new_mutex;
}

// Check whether an object exists.
bool ContentStore::exists(
    const std::string& hash
) const {
    std::filesystem::path object_path = object_path_for(hash);

    return std::filesystem::is_regular_file(object_path);
}

// Retrieve the storage path of an object.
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

// Store a file and return its SHA-256 hash.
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

    // 2. Calculate the content hash.
    std::string hash = sha256_file(source_file);

    // 3. Acquire the mutex dedicated to this hash.
    auto object_mutex = mutex_for_hash(hash);

    std::lock_guard<std::mutex> lock(*object_mutex);

    // 4. Determine the destination path.
    std::filesystem::path destination = object_path_for(hash);

    // 5. Check whether the object already exists.
    if (std::filesystem::exists(destination)) {
        if (!std::filesystem::is_regular_file(destination)) {
            throw std::runtime_error(
                "Object path exists but is not a regular file"
            );
        }

        // Verify the existing object.
        if (sha256_file(destination) == hash) {
            return hash;
        }

        // Existing object is corrupted. Remove it.
        std::filesystem::remove(destination);
    }

    // 6. Generate a unique temporary filename.
    std::filesystem::path temporary = make_temp_path(destination);

    try {
        // 7. Copy source into the temporary file.
        std::filesystem::copy_file(
            source_file,
            temporary
        );

        // 8. Verify copied contents.
        std::string copied_hash = sha256_file(temporary);

        if (copied_hash != hash) {
            throw std::runtime_error(
                "File integrity check failed during storage"
            );
        }

        // 9. Publish the verified object.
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

} // namespace meshcache
