#include "protocol.hpp"
#include "tcp_utils.hpp"

#include <cctype>
#include <stdexcept>

namespace meshcache {

    std::string normalize_sha256_hash(
        const std::string& hash
    ) {

        if (hash.size() != 64) {
            throw std::invalid_argument(
                "SHA-256 hash must contain exactly 64 characters"
            );
        }

        std::string normalized = hash;

        for (char& ch : normalized) {

            unsigned char c = static_cast<unsigned char>(ch);

            if (!std::isxdigit(c)) {
                throw std::invalid_argument(
                    "SHA-256 hash contains invalid characters"
                );
            }

            ch = static_cast<char>(std::tolower(c));
        }

        return normalized;
    }


    void send_line(
        int socket_fd,
        const std::string& line
    ) {

        // Headers must not contain embedded line breaks.
        if (line.find('\n') != std::string::npos ||
            line.find('\r') != std::string::npos) {

            throw std::invalid_argument(
                "Protocol header contains an invalid newline"
            );
        }

        std::string message = line + '\n';

        send_all(
            socket_fd,
            message.data(),
            message.size()
        );
    }


    std::string recv_line(
        int socket_fd,
        std::size_t max_length
    ) {

        std::string line;

        while (true) {

            char ch;

            // Receive one byte.
            recv_exact(
                socket_fd,
                &ch,
                1
            );

            if (ch == '\n') {
                return line;
            }

            if (ch == '\r') {
                throw std::runtime_error(
                    "Unexpected carriage return in protocol header"
                );
            }

            if (line.size() >= max_length) {
                throw std::runtime_error(
                    "Protocol header exceeds maximum length"
                );
            }

            line.push_back(ch);
        }
    }

}
