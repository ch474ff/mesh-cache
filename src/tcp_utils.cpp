#include "tcp_utils.hpp"

#include <cerrno>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <sys/socket.h>
#include <unistd.h>

namespace meshcache {

    UniqueSocket::UniqueSocket(int fd) noexcept
        : fd_(fd)
    {
    }

    UniqueSocket::~UniqueSocket() {

        if (fd_ >= 0) {
            ::close(fd_);
        }
    }

    UniqueSocket::UniqueSocket(UniqueSocket&& other) noexcept
        : fd_(std::exchange(other.fd_, -1))
    {
    }

    UniqueSocket& UniqueSocket::operator=(
        UniqueSocket&& other
    ) noexcept {

        if (this != &other) {

            if (fd_ >= 0) {
                ::close(fd_);
            }

            fd_ = std::exchange(other.fd_, -1);
        }

        return *this;
    }

    int UniqueSocket::get() const noexcept {
        return fd_;
    }

    UniqueSocket::operator bool() const noexcept {
        return fd_ >= 0;
    }


    void send_all(
        int socket_fd,
        const char* data,
        std::size_t length
    ) {

        std::size_t total_sent = 0;

        while (total_sent < length) {

            ssize_t sent = ::send(
                socket_fd,
                data + total_sent,
                length - total_sent,
                MSG_NOSIGNAL
            );

            if (sent < 0) {

                if (errno == EINTR) {
                    continue;
                }

                throw std::system_error(
                    errno,
                    std::generic_category(),
                    "send failed"
                );
            }

            if (sent == 0) {
                throw std::runtime_error(
                    "Socket connection closed during send"
                );
            }

            total_sent += static_cast<std::size_t>(sent);
        }
    }


    void recv_exact(
        int socket_fd,
        char* buffer,
        std::size_t length
    ) {

        std::size_t total_received = 0;

        while (total_received < length) {

            ssize_t received = ::recv(
                socket_fd,
                buffer + total_received,
                length - total_received,
                0
            );

            if (received < 0) {

                if (errno == EINTR) {
                    continue;
                }

                throw std::system_error(
                    errno,
                    std::generic_category(),
                    "recv failed"
                );
            }

            if (received == 0) {
                throw std::runtime_error(
                    "Peer closed connection before all bytes arrived"
                );
            }

            total_received +=
                static_cast<std::size_t>(received);
        }
    }

}
