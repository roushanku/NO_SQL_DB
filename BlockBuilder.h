#ifndef BLOCK_BUILDER_H
#define BLOCK_BUILDER_H

#include <string>
#include <vector>
#include <cstring>

class BlockBuilder {
public:
    explicit BlockBuilder(size_t block_size = 4096) 
        : block_limit_(block_size) {
        buffer_.reserve(block_size);
    }

    void add(const std::string& key, const std::string& value) {
        put_uint64(key.size());
        buffer_.append(key);
        put_uint64(value.size());
        buffer_.append(value);
    }

    std::string finish() {
        return buffer_;
    }

    void reset() {
        buffer_.clear();
    }

    // Returns true if adding the NEXT key would overflow the limit
    bool should_flush(size_t next_key_size, size_t next_val_size) const {
        size_t estimated_addition = 8 + next_key_size + 8 + next_val_size;
        return (buffer_.size() + estimated_addition) >= block_limit_;
    }

    bool is_empty() const {
        return buffer_.empty();
    }

private:
    std::string buffer_;
    size_t block_limit_;

    void put_uint64(uint64_t val) {
        char buf[8];
        std::memcpy(buf, &val, sizeof(val));
        buffer_.append(buf, sizeof(buf));
    }
};

#endif