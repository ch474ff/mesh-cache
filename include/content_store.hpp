#pragma once
#include <memory>
#include <unordered_map>
#include <filesystem>
#include <string>
#include <mutex>
namespace meshcache {

    class ContentStore {

    public:

        // Initialize a content store at the given directory.
        explicit ContentStore(const std::filesystem::path& root);

        // Store a file and return its SHA-256 hash.
        std::string put(const std::filesystem::path& source_file);

        // Retrieve the storage path of an object using its hash.
        std::filesystem::path get(const std::string& hash) const;

        // Check whether an object exists.
        bool exists(const std::string& hash) const;

    private:

        std::filesystem::path root_;
        std::filesystem::path objects_dir_;
	std::mutex mutex_registry_mutex_;

	std::unordered_map<std::string,std::shared_ptr<std::mutex>>
		object_mutexes_;
        // Validate and normalize a SHA-256 hash.
        static std::string normalize_hash(const std::string& hash);

        // Generate the storage path corresponding to a hash.
        std::filesystem::path object_path_for(
            const std::string& hash
        ) const;
	// Get the mutex associated with a content hash.
std::shared_ptr<std::mutex> mutex_for_hash(
    const std::string& hash
);

    };

}
