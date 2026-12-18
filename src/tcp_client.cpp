#include "tcp_client.hpp"
#include "tcp_utils.hpp"
#include<cerrno>
#include <arpa/inet.h>
#include <iostream>
#include <stdexcept>
#include <system_error>

#include <netinet/in.h>
#include <sys/socket.h>

namespace meshcache {

    void run_tcp_client(
        const std::string& host,
        std::uint16_t port
    ) {

        // 1. Create a TCP socket.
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

        // 2. Configure the server address.
        sockaddr_in server_address{};

        server_address.sin_family = AF_INET;
        server_address.sin_port = htons(port);

        // Convert the textual IPv4 address to binary form.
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

        // 3. Connect to the server.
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

        // 4. Send a four-byte request.
        send_all(
            client_socket.get(),
            "PING",
            4
        );

        std::cout << "Sent: PING\n";

        // 5. Receive a four-byte response.
        char response[4]{};

        recv_exact(
            client_socket.get(),
            response,
            sizeof(response)
        );

        std::string message(
            response,
            sizeof(response)
        );

        std::cout << "Received: " << message << '\n';

        if (message != "PONG") {
            throw std::runtime_error(
                "Unexpected response from server"
            );
        }

        std::cout << "Communication successful!\n";
    }

}
