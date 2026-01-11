#ifndef SSTABLE_BUILDER_H
#define SSTABLE_BUILDER_H

#include <fstream>
#include <iostream>
#include "BlockBuilder.h"
#include "Formats.h"

class SSTableBuilder {
public:
    SSTableBuilder(const std::string& filename) 
        : file_(filename, std::ios::binary), 
          data_block_(4096),   // Data blocks are 4KB
          index_block_(4096) { // Index blocks are also 4KB
    }

    ~SSTableBuilder() {
        if (file_.is_open()) file_.close();
    }

    // Main API: Add a sorted key-value pair
    void add(const std::string& key, const std::string& value) {
        // 1. Check if we need to flush the current Data Block
        if (data_block_.should_flush(key.size(), value.size())) {
            flush_data_block();
        }

        // 2. Track the first key of the new block (for the Index)
        if (data_block_.is_empty()) {
            first_key_in_block_ = key;
        }

        // 3. Add data
        data_block_.add(key, value);
    }

    // Finalize the file (Flush last block, write Index, write Footer)
    void finish() {
        // 1. Flush any remaining data
        if (!data_block_.is_empty()) {
            flush_data_block();
        }

        // 2. Write the Index Block
        std::string raw_index = index_block_.finish();
        uint64_t index_offset = file_.tellp();
        uint64_t index_size = raw_index.size();
        file_.write(raw_index.data(), index_size);

        // 3. Write the Footer
        Footer footer;
        footer.index_handle = {index_offset, index_size};
        std::string raw_footer = footer.encode();
        file_.write(raw_footer.data(), raw_footer.size());

        // 4. Sync to disk
        file_.flush();
        file_.close();
    }

private:
    std::ofstream file_;
    BlockBuilder data_block_;
    BlockBuilder index_block_;
    std::string first_key_in_block_;

    void flush_data_block() {
        // A. Get Data
        std::string raw_block = data_block_.finish();
        uint64_t offset = file_.tellp();
        uint64_t size = raw_block.size();

        // B. Write to Disk
        file_.write(raw_block.data(), size);

        // C. Add entry to Index: "Key 'X' starts at Offset 'Y'"
        BlockHandle handle = {offset, size};
        index_block_.add(first_key_in_block_, handle.encode());

        // D. Reset
        data_block_.reset();
    }
};

#endif