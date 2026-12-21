#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace meshcache {

    // Represents a peer in the network.
    struct PeerEndpoint {
        std::string host;
        std::uint16_t port;
    };

    // Fetch an object from one specific peer.
    void fetch_object(
        const std::filesystem::path& cache_dir,
        const std::string& host,
        std::uint16_t port,
        const std::string& hash
    );

    // Try multiple peers until the requested object is found.
    void fetch_from_peers(
        const std::filesystem::path& cache_dir,
        const std::vector<PeerEndpoint>& peers,
        const std::string& hash
    );

}
