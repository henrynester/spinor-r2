#include <iostream>
#include <fstream>

#include "maths.hpp"
#include "person.pb.h"

int main() {
    // std::cout << "Hello, world!" << std::endl;

    // std::cout << add(2, 5) << std::endl;

    pb::Person person;
    person.set_first("Henry");
    person.set_last("Nester");
    person.set_age(24);

    // Serialize Protobuf message to a binary file
    std::ofstream output("person.bin", std::ios::binary);

    if (!output.is_open()) {
        std::cerr << "Failed to open output file." << std::endl;
        return 1;
    }

    if (!person.SerializeToOstream(&output)) {
        std::cerr << "Failed to serialize." << std::endl;
        return 1;
    }

    output.close();

    std::cout << "Protobuf message written successfully."
              << std::endl;
    
    return 0;
}