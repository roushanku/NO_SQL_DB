#include <iostream>
#include "KVStore.h"

int main() {
    std::string db_folder = "my_database";
    
    // Set limit to 64 bytes to force multiple flushes
    KVStore db(db_folder, 64); 

    // std::cout << "--- WRITING DATA ---" << std::endl;
    // for (int i = 0; i < 100; i++) {
    //     std::string key = "key_" + std::to_string(i);
    //     std::string val = "value_" + std::to_string(i);
    //     db.put(key, val);
    //     std::cout << "Put: " << key << std::endl;
    // }

    db.compact();

    // // 1. Insert enough data to trigger flushes
    // // "apple" to "grape"
    // db.put("apple", "pie");
    // db.put("banana", "bread");
    // db.put("cherry", "cake");   // Might flush here...
    // db.put("date", "smoothie");
    // db.put("eggplant", "parm"); 
    // db.put("fig", "jam");       // Might flush here...
    // db.put("grape", "juice");

    // std::cout << "\n--- READING DATA ---" << std::endl;
    // // Some keys are in RAM (grape), some are on Disk (apple)
    // // The DB hides this complexity from us.
    
    // std::vector<std::string> keys = {"apple", "banana", "date", "grape", "zebra"};
    
    // for (const auto& k : keys) {
    //     std::string val;
    //     if (db.get(k, &val)) {
    //         std::cout << "GET " << k << " -> " << val << std::endl;
    //     } else {
    //         std::cout << "GET " << k << " -> NOT FOUND" << std::endl;
    //     }
    // }

    return 0;
}