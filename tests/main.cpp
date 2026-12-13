#include <iostream>
#include <string>

void accountTests();
void postTests();
void rankingTests();
void claimTests();
void adminTests();
void collaborationTests();
void longIdleTest();
void measureData();
void workspaceTests();
int mapTests();
int sceneTests(bool forceCpu);

int peerTest(const wchar_t* path);
int wmain(int argc, wchar_t** argv) try {
    if (argc == 3 && std::wstring(argv[1]) == L"--peer") return peerTest(argv[2]);
    if (argc == 2 && std::wstring(argv[1]) == L"--long-idle") {
        longIdleTest();
        return 0;
    }
    if (argc == 2 && std::wstring(argv[1]) == L"--measure") {
        measureData();
        return 0;
    }
    accountTests();
    postTests();
    rankingTests();
    claimTests();
    adminTests();
    collaborationTests();
    workspaceTests();
    if (mapTests() != 0) return 1;
    if (sceneTests(false) != 0 || sceneTests(true) != 0) return 1;
    std::cout << "All tests passed.\n";
    return 0;
} catch (const std::exception& ex) {
    std::cerr << "FAIL  " << ex.what() << '\n';
    return 1;
}
