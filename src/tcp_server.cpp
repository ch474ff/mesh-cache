#include "tcp_server.hpp"

#include "content_store.hpp"
#include "hash.hpp"
#include "protocol.hpp"
#include "tcp_utils.hpp"
#include<functional>
#include<cerrno>
#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>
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

                const std::streamsize bytes_read =
                    file.gcount();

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


        // Each worker handles exactly one connected client.
        void handle_client(
            int client_fd,
            ContentStore& store
        ) {

            // The worker owns this socket.
            UniqueSocket client_socket(client_fd);

            std::cout
                << "[Worker "
                << std::this_thread::get_id()
                << "] Client connected\n";

            // Receive request.
            std::string request = recv_line(
                client_socket.get(),
                128
            );

            std::cout
                << "[Worker "
                << std::this_thread::get_id()
                << "] Request: "
                << request << '\n';

            // Validate request.
            if (!is_valid_request(request)) {

                send_line(
                    client_socket.get(),
                    "ERR BAD_REQUEST"
                );

                return;
            }

            // Extract requested hash.
            std::string hash = normalize_sha256_hash(
                request.substr(4)
            );

            // Check object existence.
            if (!store.exists(hash)) {

                send_line(
                    client_socket.get(),
                    "ERR NOT_FOUND"
                );

                return;
            }

            // Find object.
            std::filesystem::path object_path =
                store.get(hash);

            // Verify object integrity.
            if (sha256_file(object_path) != hash) {

                send_line(
                    client_socket.get(),
                    "ERR INTERNAL"
                );

                return;
            }

            // Determine object size.
            std::uintmax_t actual_size =
                std::filesystem::file_size(object_path);

            const std::uint64_t file_size =
                static_cast<std::uint64_t>(actual_size);

            // Send response header.
            send_line(
                client_socket.get(),
                "OK " + std::to_string(file_size)
            );

            std::cout
                << "[Worker "
                << std::this_thread::get_id()
                << "] Sending "
                << file_size << " bytes\n";

            // Send file.
            send_file(
                client_socket.get(),
                object_path,
                file_size
            );

            std::cout
                << "[Worker "
                << std::this_thread::get_id()
                << "] Transfer completed\n";
        }


        // Wrapper that prevents worker exceptions from escaping.
        void client_worker(
            int client_fd,
            ContentStore& store
        ) {

            try {

                handle_client(
                    client_fd,
                    store
                );

            }
            catch (const std::exception& e) {

                std::cerr
                    << "[Worker "
                    << std::this_thread::get_id()
                    << "] Error: "
                    << e.what() << '\n';

                // handle_client's UniqueSocket closes the
                // descriptor during stack unwinding.
            }
        }

    }


    void run_tcp_server(
        const std::filesystem::path& cache_dir,
        std::uint16_t port
    ) {

        // Shared content store.
        ContentStore store(cache_dir);

        // Create listening socket.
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

        // Allow address reuse.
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

        // Configure address.
        sockaddr_in server_address{};

        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(port);
        server_address.sin_addr.s_addr =
            htonl(INADDR_LOOPBACK);

        // Bind.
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

        // Listen.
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

        std::cout
            << "Server is ready for multiple clients.\n";

        // Accept clients continuously.
        while (true) {

            int client_fd;

            do {

                client_fd = ::accept(
                    server_socket.get(),
                    nullptr,
                    nullptr
                );

            } while (
                client_fd < 0 &&
                errno == EINTR
            );

            if (client_fd < 0) {

                std::cerr
                    << "accept failed: "
                    << std::error_code(
                        errno,
                        std::generic_category()
                    )
                    << '\n';

                continue;
            }

            try {

                // Launch a worker thread.
                std::thread worker(
                    client_worker,
                    client_fd,
                    std::ref(store)
                );

                // Worker handles its own lifetime.
                worker.detach();

            }
            catch (...) {

                // If thread creation fails, the main
                // thread still owns the accepted socket.
                ::close(client_fd);

                std::cerr
                    << "Failed to create client worker\n";
            }
        }
    }

}
