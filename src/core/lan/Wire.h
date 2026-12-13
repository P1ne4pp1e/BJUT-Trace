#pragma once
#include "domain/Commands.h"
#include "domain/Photo.h"
#include <bit>
#include <cstring>
#include <span>

namespace trace::wire {
// 使用固定字宽、小端和长度前缀。协议里的字段顺序独立于 C++ 布局与指针大小。
constexpr int version = 2;
constexpr size_t maxPacket = 32 * 1024 * 1024;
enum class Operation { Authenticate, Read, Change, Photo };

template <class IO> void fields(IO& io, Record& r) {
    io(r.place, r.level, r.zone, r.kind, r.item, r.minutes, r.id, r.owner, r.day, r.version, r.state, r.author,
       r.category, r.color, r.brand, r.description, r.question, r.route, r.hasPhoto, r.authorDisabled);
}
template <class IO> void fields(IO& io, Account& a) {
    io(a.id, a.login, a.name, a.admin, a.disabled);
}
template <class IO> void fields(IO& io, Message& m) {
    io(m.sender, m.at, m.text);
}
template <class IO> void fields(IO& io, Claim& c) {
    io(c.id, c.target, c.linked, c.owner, c.applicant, c.updated, c.title, c.proof, c.publisher, c.requester,
       c.state, c.ownerOK, c.applicantOK, c.messages);
}
template <class IO> void fields(IO& io, Notice& n) {
    io(n.id, n.at, n.post, n.claim, n.read, n.text);
}
template <class IO> void fields(IO& io, Ticket& t) {
    io(t.id, t.post, t.reporter, t.at, t.reason, t.conclusion, t.resolved);
}
template <class IO> void fields(IO& io, Snapshot& v) {
    io(v.revision, v.me, v.initialized, v.records, v.favorites, v.claims, v.notices, v.accounts, v.reports);
}
template <class IO> void fields(IO& io, SignUp& c) {
    io(c.login, c.name, c.password);
}
template <class IO> void fields(IO& io, SignIn& c) {
    io(c.login, c.password);
}
template <class IO> void fields(IO&, SignOut&) {}
template <class IO> void fields(IO& io, ChangeProfile& c) {
    io(c.name, c.currentPassword, c.newPassword);
}
template <class IO> void fields(IO& io, SavePost& c) {
    io(c.post, c.image, c.removePhoto);
}
template <class IO> void fields(IO& io, ChangePost& c) {
    io(c.id, c.version, c.action);
}
template <class IO> void fields(IO& io, Bookmark& c) {
    io(c.id, c.enable);
}
template <class IO> void fields(IO& io, Apply& c) {
    io(c.target, c.linked, c.proof);
}
template <class IO> void fields(IO& io, Decide& c) {
    io(c.claim, c.action);
}
template <class IO> void fields(IO& io, Say& c) {
    io(c.claim, c.message);
}
template <class IO> void fields(IO& io, ReadNotices& c) {
    io(c.id);
}
template <class IO> void fields(IO& io, Report& c) {
    io(c.post, c.reason);
}
template <class IO> void fields(IO& io, Moderate& c) {
    io(c.ticket, c.hide, c.reason);
}
template <class IO> void fields(IO& io, SetVisibility& c) {
    io(c.post, c.hide, c.reason);
}
template <class IO> void fields(IO& io, Suspend& c) {
    io(c.account, c.disabled);
}

// 写入和读取共用字段清单。写入器不改动任何对象。
class Writer {
public:
    Bytes data;
    template <class... T> void operator()(const T&... values) { (put(values), ...); }

private:
    void append(const void* bytes, size_t n) {
        if (n > maxPacket - data.size()) throw UserError(L"协作数据过大，请减少附件大小或使用本地模式");
        if (!n) return;
        auto p = static_cast<const uint8_t*>(bytes);
        data.insert(data.end(), p, p + n);
    }
    void put(int v) {
        static_assert(sizeof(int) == 4 && std::endian::native == std::endian::little);
        append(&v, 4);
    }
    void put(int64_t v) { append(&v, 8); }
    void put(bool v) { put(int(v)); }
    void put(const std::wstring& s) {
        auto value = utf8(s);
        put(int(value.size()));
        append(value.data(), value.size());
    }
    void put(const Bytes& v) {
        put(int(v.size()));
        append(v.data(), v.size());
    }
    template <class T> void put(const std::vector<T>& v) {
        put(int(v.size()));
        for (const auto& e : v)
            put(e);
    }
    void put(const Command& c) {
        put(int(c.index()));
        std::visit([this](const auto& cmd) { put(cmd); }, c);
    }
    template <class T> void put(const T& v) {
        if constexpr (std::is_enum_v<T>)
            put(static_cast<int>(v));
        else
            fields(*this, const_cast<T&>(v));
    }
};

class Reader {
public:
    explicit Reader(const Bytes& b) : remaining(b) {}
    template <class... T> void operator()(T&... values) { (get(values), ...); }
    void finish() const { require(remaining.empty(), L"协作协议版本不一致"); }

private:
    std::span<const uint8_t> remaining;
    std::span<const uint8_t> take(size_t size) {
        require(size <= remaining.size(), L"协作数据不完整");
        auto value = remaining.first(size);
        remaining = remaining.subspan(size);
        return value;
    }
    size_t count(size_t limit) {
        int n = 0;
        get(n);
        require(n >= 0 && size_t(n) <= limit && size_t(n) <= remaining.size(), L"协作数据长度无效");
        return n;
    }
    void get(int& v) { memcpy(&v, take(4).data(), 4); }
    void get(int64_t& v) { memcpy(&v, take(8).data(), 8); }
    void get(bool& v) {
        int value;
        get(value);
        require(value == 0 || value == 1, L"无效的逻辑值");
        v = value != 0;
    }
    void get(std::wstring& s) {
        auto bytes = take(count(4096));
        if (bytes.empty()) {
            s.clear();
            return;
        }
        s = wide(std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
        require(s.find(L'\0') == std::wstring::npos, L"文本不可包含空字符");
    }
    void get(Bytes& b) {
        auto bytes = take(count(maxImageBytes));
        b.assign(bytes.begin(), bytes.end());
    }
    template <class T> void get(std::vector<T>& v) {
        size_t n = count(100000);
        v.clear();
        v.reserve(n);
        for (size_t i = 0; i < n; ++i) {
            T t{};
            get(t);
            v.push_back(std::move(t));
        }
    }
    template <size_t I = 0> void choose(Command& c, int index) {
        if constexpr (I < std::variant_size_v<Command>) {
            if (index == int(I))
                get(c.emplace<I>());
            else
                choose<I + 1>(c, index);
        } else
            throw UserError(L"未知的协作指令");
    }
    void get(Command& c) {
        int index;
        get(index);
        choose(c, index);
    }
    template <class T> void get(T& v) {
        if constexpr (std::is_enum_v<T>) {
            int n;
            get(n);
            v = static_cast<T>(n);
        } else
            fields(*this, v);
    }
};
} // namespace trace::wire
