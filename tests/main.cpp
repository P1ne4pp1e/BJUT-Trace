#include <iostream>

void accountTests();
void postTests();
int mapTests();
int sceneTests();

int main() try {
    accountTests();
    postTests();
    if (mapTests() != 0) return 1;
    if (sceneTests() != 0) return 1;
    std::cout << "All tests passed.\n";
    return 0;
} catch (const std::exception& ex) {
    std::cerr << "FAIL  " << ex.what() << '\n';
    return 1;
}
