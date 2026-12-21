#include "tcp_client.hpp"

#include "content_store.hpp"
#include "hash.hpp"
#include "protocol.hpp"
#include "tcp_utils.hpp"
#include<cerrno>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <system_error>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace meshcache {

    namespace {

        constexpr std::size_t BUFFER_SIZE = 64 * 1024;

        std::atomic<std::uint64_t> temp_counter{0};


        // Automatically remove the temporary file when done.
        class TemporaryFile {

        public:

            explicit TemporaryFile(
                const std::filesystem::path& path
            )
                : path_(path)
            {
            }

            ~TemporaryFile() {

                std::error_code ignored;

                std::filesystem::remove(
                    path_,
                    ignored
                );
            }

            const std::filesystem::path& path() const {
                return path_;
            }

            TemporaryFile(const TemporaryFile&) = delete;
            TemporaryFile& operator=(const TemporaryFile&) = delete;

        private:

            std::filesystem::path path_;
        };


        // Parse the file size from an OK response.
        std::uint64_t parse_file_size(
            const std::string& response
        ) {

            if (response.compare(0, 3, "OK ") != 0) {
                throw std::runtime_error(
                    "Invalid server response: " + response
                );
            }

            std::string value = response.substr(3);

            if (value.empty()) {
                throw std::runtime_error(
                    "Server did not provide a file size"
                );
            }

            for (char ch : value) {

                if (ch < '0' || ch > '9') {
                    throw std::runtime_error(
                        "Invalid file size in server response"
                    );
                }
            }

            std::size_t parsed_chars = 0;

            unsigned long long parsed_size =
                std::stoull(value, &parsed_chars);

            if (parsed_chars != value.size()) {
                throw std::runtime_error(
                    "Could not parse complete file size"
                );
            }

            return static_cast<std::uint64_t>(parsed_size);
        }


        // Receive exactly file_size bytes into a temporary file.
        void receive_file(
            int socket_fd,
            const std::filesystem::path& destination,
            std::uint64_t file_size
        ) {

            std::ofstream output(
                destination,
                std::ios::binary | std::ios::trunc
            );

            if (!output) {
                throw std::runtime_error(
                    "Could not create temporary download file"
                );
            }

            std::array<char, BUFFER_SIZE> buffer{};

            std::uint64_t remaining = file_size;

            while (remaining > 0) {

                const std::size_t chunk_size =
                    static_cast<std::size_t>(
                        std::min<std::uint64_t>(
                            remaining,
                            buffer.size()
                        )
                    );

                // Read exactly the requested number of bytes.
                recv_exact(
                    socket_fd,
                    buffer.data(),
                    chunk_size
                );

                // Write the received bytes to disk.
                output.write(
                    buffer.data(),
                    static_cast<std::streamsize>(chunk_size)
                );

                if (!output) {
                    throw std::runtime_error(
                        "Failed to write received file data"
                    );
                }

                remaining -=
                    static_cast<std::uint64_t>(chunk_size);
            }

            output.close();

            if (!output) {
                throw std::runtime_error(
                    "Failed to close temporary download file"
                );
            }
        }

    }


    void fetch_object(
        const std::filesystem::path& cache_dir,
        const std::string& host,
        std::uint16_t port,
        const std::string& requested_hash
    ) {

        // 1. Validate the requested hash.
        const std::string hash =
            normalize_sha256_hash(requested_hash);

        // 2. Initialize the local content store.
        ContentStore store(cache_dir);

        // Avoid downloading an already verified local object.
        if (store.exists(hash)) {

            if (sha256_file(store.get(hash)) == hash) {

                std::cout
                    << "Object already exists and is verified locally.\n";

                return;
            }

            std::cout
                << "Local object is corrupted. Fetching a fresh copy...\n";
        }

        // 3. Create a TCP socket.
        UniqueSocket client_socket(
            ::socket(AF_INET, SOCK_STREAM, 0)
        );

        if (!client_socket) {
            throw std::system_error(
                errno,
                std::generic_category(),
                "socket creation failed"
            );
        }

        // 4. Configure the server address.
        sockaddr_in server_address{};

        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(port);

        int result = ::inet_pton(
            AF_INET,
            host.c_str(),
            &server_address.sin_addr
        );

        if (result == 0) {
            throw std::invalid_argument(
                "Invalid IPv4 address: " + host
            );
        }

        if (result < 0) {
            throw std::system_error(
                errno,
                std::generic_category(),
                "inet_pton failed"
            );
        }

        // 5. Connect to Peer A.
        if (::connect(
                client_socket.get(),
                reinterpret_cast<sockaddr*>(&server_address),
                sizeof(server_address)
            ) < 0) {

            throw std::system_error(
                errno,
                std::generic_category(),
                "connect failed"
            );
        }

        std::cout
            << "Connected to "
            << host << ':' << port << '\n';

        // 6. Request the object.
        send_line(
            client_socket.get(),
            "GET " + hash
        );

        std::cout
            << "Requested object: " << hash << '\n';

        // 7. Receive the response header.
        std::string response = recv_line(
            client_socket.get(),
            128
        );

        std::cout
            << "Server response: " << response << '\n';

        if (response.rfind("ERR ", 0) == 0) {

            throw std::runtime_error(
                "Peer rejected request: " + response
            );
        }

        // 8. Extract the expected file size.
        const std::uint64_t file_size =
            parse_file_size(response);

        std::cout
            << "Expected file size: "
            << file_size << " bytes\n";

        // 9. Generate a unique temporary filename.
        const std::uint64_t counter =
            temp_counter.fetch_add(1);

        const std::filesystem::path temp_path =
            cache_dir /
            (
                "incoming-" +
                hash + "-" +
                std::to_string(::getpid()) + "-" +
                std::to_string(counter) +
                ".tmp"
            );

        TemporaryFile temporary(temp_path);

        // 10. Receive the file.
        receive_file(
            client_socket.get(),
            temporary.path(),
            file_size
        );

        std::cout << "File received successfully.\n";

        // 11. Verify the downloaded contents.
        const std::string actual_hash =
            sha256_file(temporary.path());

        if (actual_hash != hash) {

            throw std::runtime_error(
                "Integrity verification failed! "
                "Downloaded file does not match requested hash."
            );
        }

        std::cout << "SHA-256 verification successful.\n";

        // 12. Store the verified object in our local cache.
        const std::string stored_hash =
            store.put(temporary.path());

        if (stored_hash != hash) {
            throw std::runtime_error(
                "Unexpected hash returned by local content store"
            );
        }

        std::cout
            << "Object stored in local cache!\n";

        std::cout
            << "Hash: " << stored_hash << '\n';

        std::cout
            << "Path: " << store.get(stored_hash).string() << '\n';
    }
	void fetch_from_peers(
    const std::filesystem::path& cache_dir,
    const std::vector<PeerEndpoint>& peers,
    const std::string& hash
) {
    if (peers.empty()) {
        throw std::invalid_argument(
            "No peers available for lookup"
        );
    }

    std::string failures;

    // Try each peer in the order provided.
    for (const auto& peer : peers) {

        std::cout << "\nTrying peer "
                  << peer.host << ":" << peer.port
                  << "...\n";

        try {
            // Reuse our existing single-peer fetch function.
            fetch_object(
                cache_dir,
                peer.host,
                peer.port,
                hash
            );

            // Fetch succeeded. No need to contact other peers.
            std::cout << "\nObject successfully retrieved!\n";
            return;
        }
        catch (const std::exception& e) {

            std::cerr << "Peer "
                      << peer.host << ":" << peer.port
                      << " failed: " << e.what() << '\n';

            failures += peer.host + ":" +
                        std::to_string(peer.port) +
                        " -> " + e.what() + "\n";
        }
    }

    // Every peer failed.
    throw std::runtime_error(
        "Object could not be retrieved from any peer.\n"
        + failures
    );
}

}
