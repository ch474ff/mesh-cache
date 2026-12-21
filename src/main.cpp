#include <cstdint>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include "hash.hpp"
#include "content_store.hpp"
#include "tcp_server.hpp"
#include "tcp_client.hpp"

namespace {

    std::uint16_t parse_port(const char* text) {

        std::string value(text);

        std::size_t parsed_chars = 0;

        unsigned long port = std::stoul(
            value,
            &parsed_chars
        );

        if (parsed_chars != value.size()
            || port == 0
            || port > 65535) {

            throw std::invalid_argument(
                "Port must be between 1 and 65535"
            );
        }

        return static_cast<std::uint16_t>(port);
    }

}


int main(int argc, char* argv[]) {

    try {

        // HASH
        if (argc == 3 && std::string(argv[1]) == "hash") {

            std::string hash =
                meshcache::sha256_file(argv[2]);

            std::cout << hash << '\n';

            return 0;
        }

        // PUT
        if (argc == 4 && std::string(argv[1]) == "put") {

            meshcache::ContentStore store(argv[2]);

            std::string hash = store.put(argv[3]);

            std::cout << "Object stored successfully!\n";
            std::cout << "Hash: " << hash << '\n';

            return 0;
        }

        // GET
        if (argc == 4 && std::string(argv[1]) == "get") {

            meshcache::ContentStore store(argv[2]);

            std::cout
                << store.get(argv[3]).string() << '\n';

            return 0;
        }

        // EXISTS
        if (argc == 4 && std::string(argv[1]) == "exists") {

            meshcache::ContentStore store(argv[2]);

            std::cout
                << (store.exists(argv[3])
                    ? "Object exists.\n"
                    : "Object does not exist.\n");

            return 0;
        }

        // SERVER
        // mesh-cache server <cache-dir> <port>
        if (argc == 4 && std::string(argv[1]) == "server") {

            std::uint16_t port = parse_port(argv[3]);

            meshcache::run_tcp_server(
                argv[2],
                port
            );

            return 0;
        }

        // FETCH
        // mesh-cache fetch <cache-dir> <host> <port> <hash>
        if (argc == 6 && std::string(argv[1]) == "fetch") {

            std::uint16_t port = parse_port(argv[4]);

            meshcache::fetch_object(
                argv[2],
                argv[3],
                port,
                argv[5]
            );

            return 0;
        }
	// FETCH FROM MULTIPLE PEERS
// mesh-cache fetch-many <cache-dir> <hash>
//     <host1> <port1> [<host2> <port2> ...]

if (argc >= 2 && std::string(argv[1]) == "fetch-many") {

    if (argc < 6 || (argc - 4) % 2 != 0) {
        throw std::invalid_argument(
            "Usage: fetch-many <cache-dir> <hash> "
            "<host1> <port1> [<host2> <port2> ...]"
        );
    }

    std::vector<meshcache::PeerEndpoint> peers;

    // Read peer addresses and ports.
    for (int i = 4; i < argc; i += 2) {

        meshcache::PeerEndpoint peer {
            argv[i],
            parse_port(argv[i + 1])
        };

        peers.push_back(peer);
    }

    // Try peers until the object is retrieved.
    meshcache::fetch_from_peers(
        argv[2],
        peers,
        argv[3]
    );

    return 0;
}
        // HELP
        std::cout << "Mesh Cache v1.0\n\n";

        std::cout << "Available commands:\n\n";

        std::cout << "  hash <file>\n";
        std::cout << "  put <cache-dir> <file>\n";
        std::cout << "  get <cache-dir> <hash>\n";
        std::cout << "  exists <cache-dir> <hash>\n";
        std::cout << "  server <cache-dir> <port>\n";
        std::cout << "  fetch <cache-dir> <host> <port> <hash>\n";
	std::cout << "  fetch-many <cache-dir> <hash> <host1> <port1> [<host2> <port2> ...]\n";
        return argc == 1 ? 0 : 2;
    }
    catch (const std::exception& e) {

        std::cerr << "Error: " << e.what() << '\n';

        return 1;
    }
}
