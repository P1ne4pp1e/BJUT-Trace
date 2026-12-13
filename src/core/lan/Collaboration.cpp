#include "Collaboration.h"
#include "Channel.h"
#include "Wire.h"
#include "storage/Session.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <algorithm>
#include <atomic>
#include <format>
#include <mutex>
#include <thread>
#include <list>
using namespace std;
namespace trace {
namespace {
struct WinSock {
    WinSock() {
        WSADATA config{};
        require(WSAStartup(MAKEWORD(2, 2), &config) == 0, L"无法初始化 Windows 网络服务");
    }
    ~WinSock() { WSACleanup(); }
};
void initSockets() {
    static WinSock startup;
}

class Connection {
public:
    const SOCKET handle;
    explicit Connection(SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP)) : handle(s) {
        require(handle != INVALID_SOCKET, L"无法创建网络连接");
    }
    Connection(const Connection&) = delete;
    ~Connection() { closesocket(handle); }
    void stop() const { shutdown(handle, SD_BOTH); }
    void options(DWORD timeout) const {
        BOOL yes = TRUE;
        require(setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&yes),
                           sizeof(yes)) == 0 &&
                    setsockopt(handle, SOL_SOCKET, SO_KEEPALIVE, reinterpret_cast<const char*>(&yes),
                               sizeof(yes)) == 0 &&
                    setsockopt(handle, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout),
                               sizeof(timeout)) == 0 &&
                    setsockopt(handle, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout),
                               sizeof(timeout)) == 0,
                L"无法设置连接超时");
    }
};

sockaddr_in endpoint(const wstring& ip, int port) {
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    require(port >= 0 && port <= 65535 && ip.find(L'\0') == wstring::npos &&
                InetPtonW(AF_INET, ip.c_str(), &addr.sin_addr) == 1 && addr.sin_addr.s_addr != INADDR_ANY &&
                addr.sin_addr.s_addr != INADDR_BROADCAST,
            L"请输入有效的 IPv4 地址和端口");
    addr.sin_port = htons(u_short(port));
    return addr;
}
sockaddr_in parseEndpoint(const wstring& address) {
    auto sep = address.find(L':');
    require(sep != wstring::npos && sep > 0 && sep + 1 < address.size() && address.size() - sep <= 6,
            L"请粘贴完整的主机地址与端口");
    int port = 0;
    for (wchar_t ch : address.substr(sep + 1)) {
        require(ch >= L'0' && ch <= L'9', L"端口必须是数字");
        port = port * 10 + ch - L'0';
    }
    require(port > 0, L"端口必须为 1 到 65535");
    return endpoint(address.substr(0, sep), port);
}

void dial(const Connection& client, sockaddr_in target) {
    constexpr auto failed = L"连接失败，请核对主机地址、共享状态及网络设置";
    u_long nonblocking = 1;
    require(ioctlsocket(client.handle, FIONBIO, &nonblocking) == 0, failed);
    if (connect(client.handle, reinterpret_cast<sockaddr*>(&target), sizeof(target)) != 0) {
        require(WSAGetLastError() == WSAEWOULDBLOCK, failed);
        fd_set success{}, failure{};
        FD_SET(client.handle, &success);
        FD_SET(client.handle, &failure);
        timeval wait{4, 0};
        require(select(0, nullptr, &success, &failure, &wait) > 0 && FD_ISSET(client.handle, &success), failed);
        int code = 0, len = sizeof(code);
        require(getsockopt(client.handle, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&code), &len) == 0 &&
                    code == 0,
                failed);
    }
    nonblocking = 0;
    require(ioctlsocket(client.handle, FIONBIO, &nonblocking) == 0, failed);
    client.options(10000);
}

wire::Writer failure(const wstring& message) {
    wire::Writer reply;
    reply(false, message);
    return reply;
}
wire::Writer perform(Session& user, const Bytes& data) {
    wire::Reader r(data);
    wire::Operation op{};
    r(op);
    wire::Writer reply;
    reply(true);
    switch (op) {
    case wire::Operation::Read: {
        int64_t previous = 0;
        r(previous);
        r.finish();
        reply(user.snapshot(previous));
        break;
    }
    case wire::Operation::Change: {
        Command cmd;
        r(cmd);
        r.finish();
        reply(user.submit(cmd));
        break;
    }
    case wire::Operation::Photo: {
        int id = 0;
        r(id);
        r.finish();
        reply(user.photo(id));
        break;
    }
    default: throw UserError(L"不支持的协作操作，请使用相同版本的软件");
    }
    return reply;
}

bool authenticate(lan::Channel& pipe, const wstring& secret) {
    Bytes data = pipe.receivePacket();
    wire::Reader r(data);
    wire::Operation op{};
    int version = 0;
    wstring input;
    r(op, version, input);
    r.finish();
    if (op != wire::Operation::Authenticate || version != wire::version || input != secret) {
        pipe.sendPacket(failure(L"邀请信息错误或已过期，请从主机重新复制").data);
        return false;
    }
    return true;
}

class Server final : public SharedHost {
    filesystem::path path;
    shared_ptr<lan::Credentials> keys = lan::serverKeys();
    wstring ipPort, secret = lan::randomCode();
    Connection listener;
    struct Client {
        Connection socket;
        atomic_bool finished = false;
        jthread worker;
        explicit Client(SOCKET s) : socket(s) {}
    };
    // 仅监听线程增删列表。停止时先唤醒所有阻塞的连接，再逐一等待工作线程退出。
    list<Client> clients;
    jthread acceptor;

public:
    Server(filesystem::path database, const wstring& ip, int port) : path(std::move(database)) {
        auto addr = endpoint(ip, port);
        BOOL exclusive = TRUE;
        int length = sizeof(addr);
        auto addressPtr = reinterpret_cast<sockaddr*>(&addr);
        require(setsockopt(listener.handle, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                           reinterpret_cast<const char*>(&exclusive), sizeof(exclusive)) == 0 &&
                    ::bind(listener.handle, addressPtr, length) == 0 && listen(listener.handle, 16) == 0 &&
                    getsockname(listener.handle, addressPtr, &length) == 0,
                L"无法在所选地址上共享，请检查网卡或更换端口");
        ipPort = ip + L":" + to_wstring(ntohs(addr.sin_port));
        acceptor = jthread([this](stop_token stop) { serve(stop); });
    }
    wstring address() const override { return ipPort; }
    wstring invitation() const override { return keys->pin() + L"-" + secret; }
    ~Server() override {
        acceptor.request_stop();
        acceptor.join();
        for (auto& c : clients) {
            c.worker.request_stop();
            c.socket.stop();
        }
        clients.clear();
    }

private:
    void serve(stop_token stop) {
        while (!stop.stop_requested()) {
            clients.remove_if([](const Client& c) { return c.finished.load(); });
            timeval wait{0, 120000};
            fd_set ready{};
            FD_SET(listener.handle, &ready);
            int n = select(0, &ready, nullptr, nullptr, &wait);
            if (n == SOCKET_ERROR) {
                OutputDebugStringW(L"拾迹共享监听已停止\n");
                return;
            }
            if (!n) continue;
            SOCKET s = accept(listener.handle, nullptr, nullptr);
            if (s == INVALID_SOCKET) continue;
            if (clients.size() >= 16) {
                closesocket(s);
                continue;
            }
            try {
                Client& c = clients.emplace_back(s);
                c.worker = jthread([this, &c](stop_token cancel) {
                    try {
                        interact(c.socket, cancel);
                    } catch (const exception& e) {
                        OutputDebugStringA(e.what());
                    }
                    c.socket.stop();
                    c.finished = true;
                });
            } catch (const exception& e) {
                if (!clients.empty() && clients.back().socket.handle == s)
                    clients.pop_back();
                else
                    closesocket(s);
                OutputDebugStringA(e.what());
            }
        }
    }
    void interact(const Connection& conn, stop_token cancel) {
        conn.options(10000);
        auto pipe = lan::acceptChannel(conn.handle, keys, cancel);
        if (!authenticate(*pipe, secret)) return;
        Session user(path, false);
        wire::Writer success;
        success(true, wire::version);
        pipe->sendPacket(success.data);
        for (;;) {
            auto request = pipe->receivePacket(true);
            wire::Writer reply;
            try {
                reply = perform(user, request);
            } catch (const UserError& e) {
                reply = failure(e.text);
            } catch (const exception& e) {
                OutputDebugStringA(e.what());
                reply = failure(L"主机处理失败，请检查共享状态后重试");
            }
            pipe->sendPacket(reply.data);
        }
    }
};

class Remote final : public Endpoint {
    Connection client;
    unique_ptr<lan::Channel> pipe;
    mutex io;
    template <class T, class... Args> T call(wire::Operation op, const Args&... args) {
        lock_guard guard(io);
        wire::Writer w;
        w(op, args...);
        pipe->sendPacket(w.data);
        auto data = pipe->receivePacket();
        wire::Reader r(data);
        bool ok = false;
        r(ok);
        if (!ok) {
            wstring error;
            r(error);
            r.finish();
            throw UserError(error);
        }
        T result{};
        r(result);
        r.finish();
        return result;
    }

public:
    Remote(const wstring& address, const wstring& invitation) {
        require(invitation.size() == 65 && invitation[32] == L'-', L"邀请信息不完整，请重新复制");
        dial(client, parseEndpoint(address));
        pipe = lan::openChannel(client.handle, invitation.substr(0, 32));
        require(call<int>(wire::Operation::Authenticate, wire::version, invitation.substr(33)) == wire::version,
                L"请与主机使用相同版本的软件");
    }
    int submit(const Command& command) override { return call<int>(wire::Operation::Change, command); }
    Bytes photo(int id) override { return call<Bytes>(wire::Operation::Photo, id); }
    Snapshot snapshot(int64_t previous) override {
        auto s = call<Snapshot>(wire::Operation::Read, previous);
        for (auto& p : s.records) {
            auto valid = [](int n) { return n >= 0 && size_t(n) < places.size(); };
            if (!valid(p.place) || p.zone < -1 || p.zone >= int(zones.size()) || p.kind < 1 || p.kind > 2 ||
                p.minutes < 0 || p.minutes >= 1440 || p.day < 0 || p.day > 1000000 || p.route.size() > 6 ||
                !ranges::all_of(p.route, valid))
                throw runtime_error("incompatible campus data");
        }
        return s;
    }
};
} // namespace

vector<wstring> localAddresses() {
    initSockets();
    vector<wstring> result;
    ULONG size = 16384;
    Bytes data(size);
    for (int i = 0; i < 3; ++i) {
        auto first = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(data.data());
        auto ret = GetAdaptersAddresses(
            AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr, first,
            &size);
        if (ret == ERROR_BUFFER_OVERFLOW) {
            data.resize(size);
            continue;
        }
        if (ret != NO_ERROR) break;
        for (auto p = first; p; p = p->Next) {
            if (p->OperStatus != IfOperStatusUp || p->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
            for (auto v = p->FirstUnicastAddress; v; v = v->Next) {
                auto a = reinterpret_cast<sockaddr_in*>(v->Address.lpSockaddr);
                wchar_t text[INET_ADDRSTRLEN]{};
                if (a && a->sin_family == AF_INET && InetNtopW(AF_INET, &a->sin_addr, text, INET_ADDRSTRLEN))
                    result.emplace_back(text);
            }
        }
        break;
    }
    result.emplace_back(L"127.0.0.1");
    return result;
}
unique_ptr<SharedHost> shareDatabase(const filesystem::path& path, const wstring& ip, int port) {
    initSockets();
    auto addresses = localAddresses();
    require(ranges::find(addresses, ip) != addresses.end(), L"请选择本机当前可用的网络地址");
    return make_unique<Server>(path, ip, port);
}
unique_ptr<Endpoint> connectHost(const wstring& address, const wstring& invitation) {
    initSockets();
    return make_unique<Remote>(trim(address), trim(invitation));
}
} // namespace trace
