#include <iostream>
#include <string>

#include "hash.hpp"
#include "content_store.hpp"

int main(int argc, char* argv[]) {

    try {

        // HASH command
        // mesh-cache hash <file>
        if (argc == 3 && std::string(argv[1]) == "hash") {

            std::string hash =
                meshcache::sha256_file(argv[2]);

            std::cout << hash << '\n';

            return 0;
        }

        // PUT command
        // mesh-cache put <cache-dir> <file>
        if (argc == 4 && std::string(argv[1]) == "put") {

            meshcache::ContentStore store(argv[2]);

            std::string hash = store.put(argv[3]);

            std::cout << "Object stored successfully!\n";
            std::cout << "Hash: " << hash << '\n';
            std::cout << "Path: "
                      << store.get(hash).string() << '\n';

            return 0;
        }

        // GET command
        // mesh-cache get <cache-dir> <hash>
        if (argc == 4 && std::string(argv[1]) == "get") {

            meshcache::ContentStore store(argv[2]);

            std::filesystem::path path = store.get(argv[3]);

            std::cout << "Object found!\n";
            std::cout << "Path: " << path.string() << '\n';

            return 0;
        }

        // EXISTS command
        // mesh-cache exists <cache-dir> <hash>
        if (argc == 4 && std::string(argv[1]) == "exists") {

            meshcache::ContentStore store(argv[2]);

            bool found = store.exists(argv[3]);

            if (found) {
                std::cout << "Object exists in cache.\n";
            }
            else {
                std::cout << "Object does not exist.\n";
            }

            return 0;
        }

        // Help / usage
        std::cout << "Mesh Cache v1.0\n\n";

        std::cout << "Available commands:\n";

        std::cout << "  hash <file>\n";
        std::cout << "  put <cache-dir> <file>\n";
        std::cout << "  get <cache-dir> <hash>\n";
        std::cout << "  exists <cache-dir> <hash>\n";

        return argc == 1 ? 0 : 2;
    }
    catch (const std::exception& e) {

        std::cerr << "Error: " << e.what() << '\n';

        return 1;
    }
}
