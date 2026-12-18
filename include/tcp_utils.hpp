#pragma once

#include <cstddef>

namespace meshcache {

    class UniqueSocket {

    public:

        explicit UniqueSocket(int fd = -1) noexcept;

        ~UniqueSocket();

        // A socket should not be copied.
        UniqueSocket(const UniqueSocket&) = delete;
        UniqueSocket& operator=(const UniqueSocket&) = delete;

        // But ownership can be transferred.
        UniqueSocket(UniqueSocket&& other) noexcept;
        UniqueSocket& operator=(UniqueSocket&& other) noexcept;

        int get() const noexcept;

        explicit operator bool() const noexcept;

    private:

        int fd_;
    };

    // Send exactly 'length' bytes.
    void send_all(
        int socket_fd,
        const char* data,
        std::size_t length
    );

    // Receive exactly 'length' bytes.
    void recv_exact(
        int socket_fd,
        char* buffer,
        std::size_t length
    );

}
