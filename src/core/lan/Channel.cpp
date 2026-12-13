#define SECURITY_WIN32
#include "Channel.h"
#include "Wire.h"
#include <winsock2.h>
#include <windows.h>
#include <security.h>
#include <schannel.h>
#include <wincrypt.h>
#include <bcrypt.h>
#include <ncrypt.h>
#include <array>
#include <format>
#include <chrono>

using namespace std;
namespace trace::lan {
namespace {
wstring hexText(const uint8_t* data, size_t n) {
    static constexpr wchar_t digits[] = L"0123456789ABCDEF";
    wstring result;
    for (size_t i = 0; i < n; ++i) {
        result += digits[data[i] >> 4];
        result += digits[data[i] & 15];
    }
    return result;
}
void tlsCheck(SECURITY_STATUS result, const char* context) {
    if (result != SEC_E_OK)
        throw runtime_error(format("TLS {} ({:08X})", context, static_cast<unsigned long>(result)));
}
void crypto(BOOL ok, const char* step = "crypto") {
    if (!ok) throw runtime_error(format("certificate error {} {:08X}", step, GetLastError()));
}
wstring fingerprint(PCCERT_CONTEXT certificate) {
    array<BYTE, 32> hash{};
    DWORD length = DWORD(hash.size());
    crypto(CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0, nullptr, certificate->pbCertEncoded,
                                 certificate->cbCertEncoded, hash.data(), &length));
    return hexText(hash.data(), 16);
}

class Keys final : public Credentials {
public:
    CredHandle cred{};
    NCRYPT_PROV_HANDLE provider = 0;
    NCRYPT_KEY_HANDLE key = 0;
    PCCERT_CONTEXT certificate = nullptr;
    Keys() { SecInvalidateHandle(&cred); }
    ~Keys() override {
        if (SecIsValidHandle(&cred)) FreeCredentialsHandle(&cred);
        if (certificate) CertFreeCertificateContext(certificate);
        if (key && NCryptDeleteKey(key, 0) != ERROR_SUCCESS) {
            OutputDebugStringW(L"无法清理本次共享的 CNG 密钥\n");
            NCryptFreeObject(key);
        }
        if (provider) NCryptFreeObject(provider);
    }
    wstring pin() const override { return fingerprint(certificate); }
    void init(bool server) {
        SCHANNEL_CRED config{};
        config.dwVersion = SCHANNEL_CRED_VERSION;
        config.grbitEnabledProtocols = server ? SP_PROT_TLS1_2_SERVER : SP_PROT_TLS1_2_CLIENT;
        config.dwFlags = SCH_USE_STRONG_CRYPTO;
        if (server) {
            // Schannel 要求可重新打开的密钥。每次共享使用独立名称，结束时显式删除。
            wstring container = L"BJUT-Trace-" + randomCode();
            tlsCheck(NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0), "provider");
            tlsCheck(NCryptCreatePersistedKey(provider, &key, NCRYPT_RSA_ALGORITHM, container.c_str(), 0, 0),
                     "session key");
            DWORD bits = 2048;
            tlsCheck(
                NCryptSetProperty(key, NCRYPT_LENGTH_PROPERTY, reinterpret_cast<BYTE*>(&bits), sizeof(bits), 0),
                "length");
            tlsCheck(NCryptFinalizeKey(key, 0), "key generation");
            BYTE name[256];
            DWORD length = sizeof(name);
            crypto(CertStrToNameW(X509_ASN_ENCODING, L"CN=BJUT-Trace", CERT_X500_NAME_STR, nullptr, name,
                                  &length, nullptr));
            CERT_NAME_BLOB subject{length, name};
            CRYPT_ALGORITHM_IDENTIFIER sign{};
            sign.pszObjId = const_cast<LPSTR>(szOID_RSA_SHA256RSA);
            CRYPT_KEY_PROV_INFO info{};
            info.pwszContainerName = container.data();
            info.pwszProvName = const_cast<LPWSTR>(MS_KEY_STORAGE_PROVIDER);
            info.dwKeySpec = 0; // NCryptOpenKey 的 dwLegacyKeySpec 与创建时一致
            certificate =
                CertCreateSelfSignCertificate(key, &subject, 0, &info, &sign, nullptr, nullptr, nullptr);
            crypto(certificate != nullptr, "create");
            config.cCreds = 1;
            config.paCred = &certificate;
        } else {
            // 非公有域名的局域网主机，握手后比对通过邀请传递的证书指纹。
            config.dwFlags |= SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS;
        }
        auto package = const_cast<LPWSTR>(UNISP_NAME_W);
        tlsCheck(AcquireCredentialsHandleW(nullptr, package,
                                           server ? SECPKG_CRED_INBOUND : SECPKG_CRED_OUTBOUND, nullptr,
                                           &config, nullptr, nullptr, &cred, nullptr),
                 "credentials");
    }
};

class Stream final : public Channel {
public:
    explicit Stream(SOCKET value, stop_token cancellation = {}) : socket(value), stop(cancellation) {
        SecInvalidateHandle(&ctx);
    }
    ~Stream() override {
        if (SecIsValidHandle(&ctx)) DeleteSecurityContext(&ctx);
    }
    void handshake(const shared_ptr<Keys>& selected, bool server, const wstring& expected) {
        keys = selected;
        bool first = true, needInput = server;
        for (int rounds = 0; rounds < 100; ++rounds) {
            if (needInput) receiveMore();
            SecBuffer input[2] = {{ULONG(buffer.size()), SECBUFFER_TOKEN, buffer.data()},
                                  {0, SECBUFFER_EMPTY, nullptr}};
            SecBufferDesc incoming{SECBUFFER_VERSION, 2, input};
            SecBuffer token{0, SECBUFFER_TOKEN, nullptr};
            SecBufferDesc outgoing{SECBUFFER_VERSION, 1, &token};
            ULONG flags = 0;
            SECURITY_STATUS status;
            if (server) {
                status =
                    AcceptSecurityContext(&keys->cred, first ? nullptr : &ctx, &incoming,
                                          ASC_REQ_STREAM | ASC_REQ_CONFIDENTIALITY | ASC_REQ_ALLOCATE_MEMORY |
                                              ASC_REQ_REPLAY_DETECT | ASC_REQ_SEQUENCE_DETECT,
                                          SECURITY_NATIVE_DREP, &ctx, &outgoing, &flags, nullptr);
            } else {
                status = InitializeSecurityContextW(
                    &keys->cred, first ? nullptr : &ctx, const_cast<LPWSTR>(L"BJUT-Trace"),
                    ISC_REQ_STREAM | ISC_REQ_CONFIDENTIALITY | ISC_REQ_ALLOCATE_MEMORY |
                        ISC_REQ_MANUAL_CRED_VALIDATION | ISC_REQ_REPLAY_DETECT | ISC_REQ_SEQUENCE_DETECT,
                    0, SECURITY_NATIVE_DREP, first ? nullptr : &incoming, 0, &ctx, &outgoing, &flags, nullptr);
            }
            Bytes outgoingData;
            if (token.pvBuffer) {
                auto ptr = static_cast<BYTE*>(token.pvBuffer);
                outgoingData.assign(ptr, ptr + token.cbBuffer);
                FreeContextBuffer(token.pvBuffer);
            }
            if (status == SEC_E_INCOMPLETE_MESSAGE) {
                needInput = true;
                continue;
            }
            if (status != SEC_I_CONTINUE_NEEDED) tlsCheck(status, server ? "accept" : "connect");
            if (!outgoingData.empty()) sendAll(outgoingData.data(), outgoingData.size());
            keepExtra(input[1].BufferType == SECBUFFER_EXTRA ? input[1].cbBuffer : 0);
            if (status == SEC_E_OK) {
                if (!server) {
                    PCCERT_CONTEXT remote = nullptr;
                    tlsCheck(QueryContextAttributesW(&ctx, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &remote), "peer");
                    unique_ptr<const CERT_CONTEXT, decltype(&CertFreeCertificateContext)> peer(
                        remote, CertFreeCertificateContext);
                    require(remote && fingerprint(remote) == expected, L"邀请信息与当前主机不匹配");
                }
                tlsCheck(QueryContextAttributesW(&ctx, SECPKG_ATTR_STREAM_SIZES, &sizes), "stream sizes");
                return;
            }
            first = false;
            needInput = buffer.empty();
        }
        throw runtime_error("TLS handshake incomplete");
    }
    void sendPacket(const Bytes& data) override {
        if (data.empty() || data.size() > wire::maxPacket) throw runtime_error("invalid packet size");
        uint32_t size = uint32_t(data.size());
        Bytes frame(sizeof(size) + data.size());
        memcpy(frame.data(), &size, sizeof(size));
        memcpy(frame.data() + sizeof(size), data.data(), data.size());
        size_t position = 0;
        Bytes block(sizes.cbHeader + sizes.cbMaximumMessage + sizes.cbTrailer);
        while (position < frame.size()) {
            auto length = ULONG(min<size_t>(frame.size() - position, sizes.cbMaximumMessage));
            auto content = block.data() + sizes.cbHeader;
            memcpy(content, frame.data() + position, length);
            SecBuffer parts[4] = {{sizes.cbHeader, SECBUFFER_STREAM_HEADER, block.data()},
                                  {length, SECBUFFER_DATA, content},
                                  {sizes.cbTrailer, SECBUFFER_STREAM_TRAILER, content + length},
                                  {}};
            SecBufferDesc message{SECBUFFER_VERSION, 4, parts};
            tlsCheck(EncryptMessage(&ctx, 0, &message, 0), "encrypt");
            sendAll(block.data(), parts[0].cbBuffer + parts[1].cbBuffer + parts[2].cbBuffer);
            position += length;
        }
    }
    Bytes receivePacket(bool allowIdle) override {
        Bytes result;
        size_t length = 0;
        do {
            if (buffer.empty()) receiveMore(allowIdle && result.empty());
            SecBuffer parts[4] = {{ULONG(buffer.size()), SECBUFFER_DATA, buffer.data()}, {}, {}, {}};
            SecBufferDesc message{SECBUFFER_VERSION, 4, parts};
            auto status = DecryptMessage(&ctx, &message, 0, nullptr);
            if (status == SEC_E_INCOMPLETE_MESSAGE) {
                receiveMore();
                continue;
            }
            tlsCheck(status, "decrypt");
            size_t extra = 0;
            for (auto& part : parts) {
                if (part.BufferType == SECBUFFER_EXTRA) extra = part.cbBuffer;
                if (part.BufferType != SECBUFFER_DATA) continue;
                auto data = static_cast<const BYTE*>(part.pvBuffer);
                result.insert(result.end(), data, data + part.cbBuffer);
            }
            keepExtra(extra);
            if (!length && result.size() >= 4) {
                uint32_t n = 0;
                memcpy(&n, result.data(), 4);
                if (!n || n > wire::maxPacket) throw runtime_error("bad message length");
                length = 4 + size_t(n);
                result.reserve(length);
            }
        } while (!length || result.size() < length);
        if (result.size() != length) throw runtime_error("overlapping requests");
        result.erase(result.begin(), result.begin() + 4);
        return result;
    }

private:
    SOCKET socket;
    stop_token stop;
    CtxtHandle ctx{};
    SecPkgContext_StreamSizes sizes{};
    shared_ptr<Keys> keys;
    Bytes buffer;
    void sendAll(const BYTE* data, size_t size) {
        while (size) {
            int n = send(socket, reinterpret_cast<const char*>(data), int(size), 0);
            if (n <= 0) throw runtime_error("connection lost while sending");
            data += n;
            size -= n;
        }
    }
    void receiveMore(bool idle = false) {
        // Windows 上 shutdown 不一定会唤醒已有的阻塞 recv。先短等待，以便立即响应关闭共享。
        if (stop.stop_possible()) {
            auto until = chrono::steady_clock::now() + chrono::seconds(10);
            for (;;) {
                // 认证通过后允许对方一直停留在编辑界面。握手和传输到一半的报文仍需按时完成。
                if (stop.stop_requested() || (!idle && chrono::steady_clock::now() >= until))
                    throw runtime_error("session ended");
                fd_set read{};
                FD_SET(socket, &read);
                timeval timeout{0, 150000};
                int ready = select(0, &read, nullptr, nullptr, &timeout);
                if (ready == SOCKET_ERROR) throw runtime_error("connection unavailable");
                if (ready) break;
            }
        }
        auto start = buffer.size();
        if (start > 128 * 1024) throw runtime_error("TLS record too large");
        buffer.resize(start + 32768);
        int n = recv(socket, reinterpret_cast<char*>(buffer.data()) + start, 32768, 0);
        if (n <= 0) throw runtime_error("connection closed");
        buffer.resize(start + n);
    }
    void keepExtra(size_t size) {
        if (size > buffer.size()) throw runtime_error("invalid TLS record");
        if (size) memmove(buffer.data(), buffer.data() + buffer.size() - size, size);
        buffer.resize(size);
    }
};
} // namespace

wstring randomCode() {
    BYTE bytes[16]{};
    if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
        throw runtime_error("random generator unavailable");
    return hexText(bytes, sizeof(bytes));
}
shared_ptr<Credentials> serverKeys() {
    auto result = make_shared<Keys>();
    result->init(true);
    return result;
}
unique_ptr<Channel> acceptChannel(uintptr_t socket, const shared_ptr<Credentials>& keys, stop_token stop) {
    auto result = make_unique<Stream>(socket, stop);
    result->handshake(static_pointer_cast<Keys>(keys), true, {});
    return result;
}
unique_ptr<Channel> openChannel(uintptr_t socket, const wstring& expected) {
    auto result = make_unique<Stream>(socket);
    auto keys = make_shared<Keys>();
    keys->init(false);
    result->handshake(keys, false, expected);
    return result;
}
} // namespace trace::lan
