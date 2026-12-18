#include "tcp_server.hpp"
#include "tcp_utils.hpp"
#include<string>
#include <cerrno>
#include <iostream>
#include <stdexcept>
#include <system_error>

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

namespace meshcache {

    void run_tcp_server(std::uint16_t port) {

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

        // 2. Allow quick reuse of the local address.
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

        // 3. Configure the server address.
        sockaddr_in server_address{};

        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(port);
        server_address.sin_addr.s_addr =
            htonl(INADDR_LOOPBACK);

        // 4. Bind the socket to the address.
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

        // 5. Start listening for connections.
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
            << "TCP server listening on 127.0.0.1:"
            << port << '\n';

        // 6. Wait for a client connection.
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

        // Manage the connected socket using RAII.
        UniqueSocket client_socket(client_fd);

        std::cout << "Client connected!\n";

        // 7. Receive exactly four bytes.
        char request[4]{};

        recv_exact(
            client_socket.get(),
            request,
            sizeof(request)
        );

        std::string message(
            request,
            sizeof(request)
        );

        std::cout << "Received: " << message << '\n';

        // 8. Check the request.
        if (message != "PING") {
            throw std::runtime_error(
                "Unexpected request received"
            );
        }

        // 9. Send the response.
        send_all(
            client_socket.get(),
            "PONG",
            4
        );

        std::cout << "Sent: PONG\n";
    }

}
