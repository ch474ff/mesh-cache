#pragma once

#include <cstdint>
#include <filesystem>

namespace meshcache {

    void run_tcp_server(
        const std::filesystem::path& cache_dir,
        std::uint16_t port
    );

}
