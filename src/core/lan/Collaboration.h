#pragma once
#include "domain/Commands.h"
#include <filesystem>
#include <memory>

namespace trace {
struct SharedHost {
    virtual ~SharedHost() = default;
    virtual std::wstring address() const = 0;
    virtual std::wstring invitation() const = 0;
};
std::vector<std::wstring> localAddresses();
std::unique_ptr<SharedHost> shareDatabase(const std::filesystem::path& path, const std::wstring& ip, int port);
std::unique_ptr<Endpoint> connectHost(const std::wstring& address, const std::wstring& invitation);
} // namespace trace
