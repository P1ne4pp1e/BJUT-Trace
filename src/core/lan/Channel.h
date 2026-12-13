#pragma once
#include "domain/Commands.h"
#include <memory>
#include <stop_token>

namespace trace::lan {
// 主机在内存里生成临时证书，邀请信息包含证书指纹和独立随机入场码。
struct Credentials {
    virtual ~Credentials() = default;
    virtual std::wstring pin() const = 0;
};
std::wstring randomCode();
std::shared_ptr<Credentials> serverKeys();
struct Channel {
    virtual ~Channel() = default;
    virtual void sendPacket(const Bytes& data) = 0;
    virtual Bytes receivePacket(bool allowIdle = false) = 0;
};
std::unique_ptr<Channel> acceptChannel(uintptr_t socket, const std::shared_ptr<Credentials>& keys,
                                       std::stop_token stop);
std::unique_ptr<Channel> openChannel(uintptr_t socket, const std::wstring& expected);
} // namespace trace::lan
