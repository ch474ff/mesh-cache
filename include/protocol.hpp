#pragma once

#include <cstddef>
#include <string>

namespace meshcache {

    // Validate a SHA-256 hexadecimal string and normalize it.
    std::string normalize_sha256_hash(const std::string& hash);

    // Send a newline-terminated header.
    void send_line(
        int socket_fd,
        const std::string& line
    );

    // Receive a newline-terminated header with a maximum length.
    std::string recv_line(
        int socket_fd,
        std::size_t max_length = 128
    );

}
