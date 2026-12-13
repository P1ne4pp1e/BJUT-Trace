#include <iostream>

void accountTests();
void postTests();
void rankingTests();
void claimTests();
void adminTests();
int mapTests();
int sceneTests();

int main() try {
    accountTests();
    postTests();
    rankingTests();
    claimTests();
    adminTests();
    if (mapTests() != 0) return 1;
    if (sceneTests() != 0) return 1;
    std::cout << "All tests passed.\n";
    return 0;
} catch (const std::exception& ex) {
    std::cerr << "FAIL  " << ex.what() << '\n';
    return 1;
}
