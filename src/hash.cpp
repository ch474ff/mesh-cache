#include "hash.hpp"

#include <array>
#include <cstddef>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>

#include <openssl/evp.h>

namespace meshcache {

    std::string sha256_file(const std::filesystem::path& file_path) {

        // 1. Open the file in binary mode.
        std::ifstream file(file_path, std::ios::binary);

        if (!file) {
            throw std::runtime_error(
                "Could not open file: " + file_path.string()
            );
        }

        // 2. Create an OpenSSL hashing context.
        using EVPContext = std::unique_ptr<
            EVP_MD_CTX,
            decltype(&EVP_MD_CTX_free)
        >;

        EVPContext context(
            EVP_MD_CTX_new(),
            EVP_MD_CTX_free
        );

        if (!context) {
            throw std::runtime_error(
                "Failed to create SHA-256 context"
            );
        }

        // 3. Initialize the context with SHA-256.
        if (EVP_DigestInit_ex(
                context.get(),
                EVP_sha256(),
                nullptr
            ) != 1) {

            throw std::runtime_error(
                "Failed to initialize SHA-256"
            );
        }

        // 4. Read the file in chunks of 64 KB.
        std::array<char, 64 * 1024> buffer{};

        while (file) {

            file.read(
                buffer.data(),
                static_cast<std::streamsize>(buffer.size())
            );

            std::streamsize bytes_read = file.gcount();

            if (bytes_read > 0) {

                // Feed this chunk into the hashing context.
                if (EVP_DigestUpdate(
                        context.get(),
                        buffer.data(),
                        static_cast<std::size_t>(bytes_read)
                    ) != 1) {

                    throw std::runtime_error(
                        "Failed to update SHA-256"
                    );
                }
            }
        }

        // Check whether the file ended normally.
        if (!file.eof()) {
            throw std::runtime_error(
                "Error while reading file: " + file_path.string()
            );
        }

        // 5. Finalize the hash.
        std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};

        unsigned int digest_length = 0;

        if (EVP_DigestFinal_ex(
                context.get(),
                digest.data(),
                &digest_length
            ) != 1) {

            throw std::runtime_error(
                "Failed to finalize SHA-256"
            );
        }

        // 6. Convert the raw digest into hexadecimal.
        std::ostringstream hex_hash;

        hex_hash << std::hex << std::setfill('0');

        for (unsigned int i = 0; i < digest_length; i++) {

            hex_hash
                << std::setw(2)
                << static_cast<unsigned int>(digest[i]);
        }

        return hex_hash.str();
    }

}
