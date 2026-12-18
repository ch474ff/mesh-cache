#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace meshcache {

    void fetch_object(
        const std::filesystem::path& cache_dir,
        const std::string& host,
        std::uint16_t port,
        const std::string& hash
    );

}
