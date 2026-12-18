#include "tcp_server.hpp"

#include "content_store.hpp"
#include "hash.hpp"
#include "protocol.hpp"
#include "tcp_utils.hpp"
#include<cerrno>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <system_error>

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace meshcache {

    namespace {

        constexpr std::size_t BUFFER_SIZE = 64 * 1024;

        bool is_valid_request(const std::string& request) {

            if (request.size() != 68) {
                return false;
            }

            if (request.compare(0, 4, "GET ") != 0) {
                return false;
            }

            const std::string hash = request.substr(4);

            try {
                normalize_sha256_hash(hash);
                return true;
            }
            catch (const std::invalid_argument&) {
                return false;
            }
        }


        void send_file(
            int socket_fd,
            const std::filesystem::path& file_path,
            std::uint64_t file_size
        ) {

            std::ifstream file(
                file_path,
                std::ios::binary
            );

            if (!file) {
                throw std::runtime_error(
                    "Could not open stored object"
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

                file.read(
                    buffer.data(),
                    static_cast<std::streamsize>(chunk_size)
                );

                const std::streamsize bytes_read = file.gcount();

                if (bytes_read !=
                    static_cast<std::streamsize>(chunk_size)) {

                    throw std::runtime_error(
                        "Could not read complete stored object"
                    );
                }

                send_all(
                    socket_fd,
                    buffer.data(),
                    static_cast<std::size_t>(bytes_read)
                );

                remaining -=
                    static_cast<std::uint64_t>(bytes_read);
            }
        }

    }


    void run_tcp_server(
        const std::filesystem::path& cache_dir,
        std::uint16_t port
    ) {

        // Initialize the local content store.
        ContentStore store(cache_dir);

        // 1. Create a TCP socket.
        UniqueSocket server_socket(
            ::socket(AF_INET, SOCK_STREAM, 0)
        );

        if (!server_socket) {
            throw std::system_error(
                errno,
                std::generic_category(),
                "socket creation failed"
            );
        }

        // 2. Configure address reuse.
        int reuse = 1;

        if (::setsockopt(
                server_socket.get(),
                SOL_SOCKET,
                SO_REUSEADDR,
                &reuse,
                sizeof(reuse)
            ) < 0) {

            throw std::system_error(
                errno,
                std::generic_category(),
                "setsockopt failed"
            );
        }

        // 3. Configure the listening address.
        sockaddr_in server_address{};

        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(port);
        server_address.sin_addr.s_addr =
            htonl(INADDR_LOOPBACK);

        // 4. Bind.
        if (::bind(
                server_socket.get(),
                reinterpret_cast<sockaddr*>(&server_address),
                sizeof(server_address)
            ) < 0) {

            throw std::system_error(
                errno,
                std::generic_category(),
                "bind failed"
            );
        }

        // 5. Listen.
        if (::listen(
                server_socket.get(),
                SOMAXCONN
            ) < 0) {

            throw std::system_error(
                errno,
                std::generic_category(),
                "listen failed"
            );
        }

        std::cout
            << "Mesh Cache server listening on 127.0.0.1:"
            << port << '\n';

        // 6. Accept one client.
        int client_fd;

        do {
            client_fd = ::accept(
                server_socket.get(),
                nullptr,
                nullptr
            );

        } while (client_fd < 0 && errno == EINTR);

        if (client_fd < 0) {
            throw std::system_error(
                errno,
                std::generic_category(),
                "accept failed"
            );
        }

        UniqueSocket client_socket(client_fd);

        std::cout << "Client connected!\n";

        // 7. Receive the request header.
        std::string request = recv_line(
            client_socket.get(),
            128
        );

        std::cout << "Request: " << request << '\n';

        // 8. Validate the request.
        if (!is_valid_request(request)) {

            send_line(
                client_socket.get(),
                "ERR BAD_REQUEST"
            );

            return;
        }

        std::string hash = normalize_sha256_hash(
            request.substr(4)
        );

        // 9. Check whether the requested object exists.
        if (!store.exists(hash)) {

            send_line(
                client_socket.get(),
                "ERR NOT_FOUND"
            );

            std::cout << "Requested object not found.\n";

            return;
        }

        std::filesystem::path object_path = store.get(hash);

        // Check the integrity of the stored object before serving it.
        if (sha256_file(object_path) != hash) {

            send_line(
                client_socket.get(),
                "ERR INTERNAL"
            );

            std::cerr << "Stored object failed integrity verification.\n";

            return;
        }

        // 10. Determine the file size.
        const std::uintmax_t actual_size =
            std::filesystem::file_size(object_path);

        if (actual_size >
            std::numeric_limits<std::uint64_t>::max()) {

            send_line(
                client_socket.get(),
                "ERR INTERNAL"
            );

            return;
        }

        const std::uint64_t file_size =
            static_cast<std::uint64_t>(actual_size);

        // 11. Send the successful response header.
        send_line(
            client_socket.get(),
            "OK " + std::to_string(file_size)
        );

        std::cout
            << "Sending object of "
            << file_size << " bytes...\n";

        // 12. Send the actual file.
        send_file(
            client_socket.get(),
            object_path,
            file_size
        );

        std::cout << "Transfer completed.\n";
    }

}
