#include <iostream>
#include <vector>
#include "SSTableBuilder.h"

// Mock MemTable Entry
struct MemEntry {
    std::string key;
    std::string value;
};

int main() {
    // 1. Prepare Mock Data (Must be sorted!)
    std::vector<MemEntry> memtable = {
        {"apple", "fruit_1"},
        {"apricot", "fruit_2"},
        {"banana", "fruit_3"},
        {"blueberry", "fruit_4"},
        {"carrot", "veg_1"},
        {"cherry", "fruit_5"},
        {"date", "fruit_6"},
        {"elderberry", "fruit_7"},
        {"fig", "fruit_8"},
        {"grape", "fruit_9"}
    };

    // 2. Initialize Builder
    SSTableBuilder builder("data/db_final.sst");

    std::cout << "Writing SSTable..." << std::endl;

    // 3. Push data
    for (const auto& entry : memtable) {
        builder.add(entry.key, entry.value);
    }

    // 4. Finish file
    builder.finish();

    std::cout << "SSTable 'data/db_final.sst' written successfully." << std::endl;

    return 0;
}