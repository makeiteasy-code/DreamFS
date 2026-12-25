#include <iostream>
#include "binary_format.hpp"

int main() {
    std::cout << "DreamFS boot check ok\n";
    std::cout << "UserRecord: " << sizeof(dreamfs::UserRecord) << "B\n";
    std::cout << "InodeRecord: " << sizeof(dreamfs::InodeRecord) << "B\n";
    std::cout << "BlockRecord: " << sizeof(dreamfs::BlockRecord) << "B\n";
    return 0;
}

/*
 * SIMPLE EXPLANATION OF THIS FILE:
 * - What it does: Right now it's just a tiny smoke test to prove our structs
 *   compile and have the exact byte sizes we expect. Later it will start the
 *   binary storage, data structures, and server.
 * - #include <iostream>: Brings in std::cout for printing to the terminal.
 * - #include "binary_format.hpp": Pulls in our record structs.
 * - sizeof(...): Prints how many bytes each struct takes in memory.
 * - return 0: Tells Linux the program exited with no errors.
*/