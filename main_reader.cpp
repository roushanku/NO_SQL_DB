#include <iostream>
#include "SSTableReader.h"

int main() {
    // 1. Create Reader
    SSTableReader reader("data/db_final.sst");

    // 2. Initialize (Load Index & Footer)
    if (!reader.open()) {
        std::cerr << "Failed to open SSTable!" << std::endl;
        return 1;
    }
    std::cout << "Database opened successfully. Index loaded." << std::endl;

    // 3. Test Cases
    std::vector<std::string> keys_to_find = {
        "apple", 
        "banana", 
        "fig", 
        "zebra",    // Should not exist
        "alien" ,    // Should not exist (smaller than first key)
        "apple1",
        "Apple"     // Case sensitivity test
    };

    std::string value;
    for (const auto& key : keys_to_find) {
        std::cout << "Searching for '" << key << "'... ";
        
        if (reader.get(key, &value)) {
            std::cout << "FOUND! Value: " << value << std::endl;
        } else {
            std::cout << "NOT FOUND." << std::endl;
        }
    }

    return 0;
}