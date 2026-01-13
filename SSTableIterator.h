#ifndef SSTABLE_ITERATOR_H
#define SSTABLE_ITERATOR_H

#include <memory>
#include <vector>
#include "SSTableReader.h"
#include "BlockReader.h"

class SSTableIterator {
public:
    // We pass the Reader (which holds the file handle and index)
    SSTableIterator(std::shared_ptr<SSTableReader> reader) 
        : reader_(reader), current_block_index_(-1) {
        
        // Start at the first block
        load_next_block();
    }

    // Is the iterator valid? (False if we reached end of file)
    bool valid() const {
        return valid_;
    }

    // Advance to next key
    void next() {
        if (!valid_) return;

        // Try to advance inside current block
        if (block_iter_->next()) {
            return; // Success
        }

        // If block is finished, load the next block
        load_next_block();
    }

    // Getters
    std::string key() const { return block_iter_->key(); }
    std::string value() const { return block_iter_->value(); }

private:
    std::shared_ptr<SSTableReader> reader_;
    int current_block_index_;
    std::unique_ptr<BlockReader> block_iter_;
    bool valid_ = false;

    void load_next_block() {
        current_block_index_++;
        
        // Check if we ran out of blocks (using the index size from reader)
        // Note: You need to add a public getter `index_size()` to your SSTableReader class!
        if (current_block_index_ >= reader_->index_size()) {
            valid_ = false;
            return;
        }

        // Get the handle for the next block
        // Note: You need to add `get_block_handle(i)` to SSTableReader
        BlockHandle handle = reader_->get_block_handle(current_block_index_);

        // Read raw bytes
        std::string raw_block = reader_->read_block(handle);
        
        // Create parser
        block_iter_ = std::make_unique<BlockReader>(raw_block);
        
        // Prime the new block (read first entry)
        if (block_iter_->next()) {
            valid_ = true;
        } else {
            valid_ = false; // Empty block?
        }
    }
};

#endif