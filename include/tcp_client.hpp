#pragma once

#include <cstdint>
#include <string>

namespace meshcache {

    void run_tcp_client(
        const std::string& host,
        std::uint16_t port
    );

}
