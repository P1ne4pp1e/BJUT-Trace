#include <iostream>

int mapTests();
int sceneTests();

int main() {
    if (mapTests() != 0) return 1;
    if (sceneTests() != 0) return 1;
    std::cout << "All tests passed.\n";
    return 0;
}
