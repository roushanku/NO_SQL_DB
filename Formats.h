#ifndef FORMATS_H
#define FORMATS_H

#include <string>
#include <cstring>
#include <cstdint>

// Pointer to a block on disk (Offset + Size)
struct BlockHandle {
    uint64_t offset;
    uint64_t size;

    // Fixed size: 16 bytes
    std::string encode() const {
        std::string dst(16, 0);
        char* ptr = &dst[0];
        std::memcpy(ptr, &offset, sizeof(uint64_t));
        std::memcpy(ptr + 8, &size, sizeof(uint64_t));
        return dst;
    }
};

// Fixed-size Footer located at the very end of the file
struct Footer {
    BlockHandle index_handle; 
    uint64_t magic_number = 0xDBE1D00; // Random Hex ID

    // Fixed size: 24 bytes
    std::string encode() const {
        std::string dst(24, 0);
        char* ptr = &dst[0];
        std::memcpy(ptr, &index_handle.offset, sizeof(uint64_t));
        std::memcpy(ptr + 8, &index_handle.size, sizeof(uint64_t));
        std::memcpy(ptr + 16, &magic_number, sizeof(uint64_t));
        return dst;
    }
};

#endif