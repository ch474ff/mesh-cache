#include "content_store.hpp"
#include "hash.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <vector>
#include <string>
#include <stdexcept>

int main() {
    namespace fs = std::filesystem;

    fs::path test_dir = "test_cache";
    fs::remove_all(test_dir);

    meshcache::ContentStore store(test_dir);

    const int thread_count = 4;

    std::vector<fs::path> source_files;
    std::vector<std::string> hashes(thread_count);
    std::vector<std::thread> threads;

    // Create four different source files.
    for (int i = 0; i < thread_count; i++) {
        fs::path source = "source_" + std::to_string(i) + ".txt";

        std::ofstream file(source);
        file << "Content from thread " << i << '\n';
        file.close();

        source_files.push_back(source);
    }

    // Launch four concurrent writes.
    for (int i = 0; i < thread_count; i++) {
        threads.emplace_back([&, i]() {
            hashes[i] = store.put(source_files[i]);
        });
    }

    // Wait for all threads.
    for (auto& thread : threads) {
        thread.join();
    }

    // Verify all stored objects.
    for (int i = 0; i < thread_count; i++) {
        if (!store.exists(hashes[i])) {
            throw std::runtime_error(
                "Stored object missing"
            );
        }

        if (meshcache::sha256_file(store.get(hashes[i])) != hashes[i]) {
            throw std::runtime_error(
                "Stored object hash mismatch"
            );
        }
    }

    std::cout << "Concurrent different-object test passed!\n";

    // Cleanup.
    fs::remove_all(test_dir);

    for (const auto& source : source_files) {
        fs::remove(source);
    }

    return 0;
}
