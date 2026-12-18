#include <iostream>
#include <string>

#include "hash.hpp"

int main(int argc, char* argv[]) {

    // Command: mesh-cache hash <file-path>
    if (argc == 3 && std::string(argv[1]) == "hash") {

        try {

            std::string hash = meshcache::sha256_file(argv[2]);

            std::cout << hash << '\n';

            return 0;
        }
        catch (const std::exception& e) {

            std::cerr << "Error: " << e.what() << '\n';

            return 1;
        }
    }

    std::cout << "================================\n";
    std::cout << "       MESH CACHE v1.0          \n";
    std::cout << "================================\n";

    std::cout << "Usage:\n";
    std::cout << "  ./build/mesh-cache hash <file>\n";

    return argc == 1 ? 0 : 2;
}
