#pragma once
#include "lan/Collaboration.h"
#include <array>
#include <atomic>
#include <mutex>
namespace trace {
class ScratchFile final {
public:
    ScratchFile();
    ~ScratchFile();
    ScratchFile(const ScratchFile&) = delete;
    const std::filesystem::path& path() const { return file; }

private:
    std::filesystem::path file;
};

enum class ModeOfUse { Local, Practice, Hosting, Joined };
struct Update {
    int id;
    Snapshot view;
};

// 用户每次只操作一个数据源。切换时先打开目标库，成功后再放下旧连接。
class Workspace final {
public:
    explicit Workspace(std::filesystem::path file);
    Workspace(std::filesystem::path localFile, const Bytes& demoImage);
    ModeOfUse mode() const { return active; }
    const std::wstring& address() const { return target; }
    const std::wstring& invitation() const { return invite; }
    Snapshot read(int64_t previous = -1);
    Update submit(const Command& command);
    Bytes photo(int id);

    Snapshot demo(const Bytes& sampleImage = {});
    Snapshot switchDemo(int account);
    Snapshot local();
    std::wstring host(const std::wstring& ip, int port = 0);
    Snapshot join(const std::wstring& invitation);
    void stopSharing();

private:
    std::mutex operation;
    std::filesystem::path file;
    std::unique_ptr<ScratchFile> temporary;
    std::unique_ptr<Endpoint> connection;
    std::unique_ptr<SharedHost> sharing;
    std::array<std::wstring, 3> demoPasswords;
    std::atomic<ModeOfUse> active = ModeOfUse::Local;
    std::wstring target, invite;
    void closeHost();
};
} // namespace trace
