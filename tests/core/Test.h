#pragma once
#include "domain/Commands.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>

inline void expect(bool condition, const char* label) {
    if (!condition) throw std::runtime_error(label);
    std::cout << "PASS  " << label << std::endl;
}
template <class F> void rejected(F run, const char* label) {
    try {
        run();
    } catch (const trace::UserError&) {
        expect(true, label);
        return;
    }
    throw std::runtime_error(label);
}

struct TempDatabase {
    std::filesystem::path path;
    TempDatabase();
    ~TempDatabase();
};
