#include "Workspace.h"
#include "storage/Session.h"
#include "lan/Channel.h"
#include <windows.h>
#include <algorithm>
using namespace std;
namespace trace {
namespace {
constexpr array<const wchar_t*, 3> accounts{L"lin", L"zhou", L"desk"};
constexpr array<const wchar_t*, 3> names{L"林同学", L"周同学", L"失物招领处"};

void fillExample(const filesystem::path& file, const array<wstring, 3>& passwords, const Bytes& sampleImage) {
    Session admin(file);
    admin.submit(SignUp{accounts[2], names[2], passwords[2]});
    Session student(file), finder(file);
    student.submit(SignUp{accounts[0], names[0], passwords[0]});
    finder.submit(SignUp{accounts[1], names[1], passwords[1]});
    auto posts = sampleRecords();
    struct Feature {
        int category;
        const wchar_t* color;
        const wchar_t* note;
    };
    constexpr array<Feature, 18> details{
        {{0, L"白色", L"在靠窗的座位下方找到，左右耳和充电盒都在。请说明耳机上的小标记。"},
         {6, L"深蓝", L"跑步后忘在看台上了，瓶盖带提环。"},
         {1, L"银灰", L"课后在教室后排发现，只拍了卡套，未公开卡面信息。"},
         {7, L"墨绿", L"收在一楼门厅的伞架旁。"},
         {4, L"米色", L"袋子里装着两本教材，可能落在湖边长椅上。"},
         {8, L"深灰", L"球场旁拾到一个单拍套，外侧有小口袋。"},
         {0, L"黑色", L"复习时放在期刊架旁的桌面上。"},
         {3, L"牛皮纸色", L"A5 大小，里面有几页校园建筑写生。"},
         {1, L"黑色", L"拾到一个带挂绳的门禁卡套。"},
         {6, L"银色", L"餐桌上留下的保温杯，杯底有标记。"},
         {8, L"黑色", L"在跑道外侧拾到一只运动护腕。"},
         {6, L"绿色", L"可能放在服务台附近，杯身有贴纸。"},
         {4, L"灰色", L"内有读卡器与几根转接线，外层是防水布。"},
         {0, L"白色", L"阅览区外拾到一条数据线，具体楼层不确定。"},
         {3, L"蓝色", L"笔袋正面有一块布标。"},
         {3, L"透明", L"里面有几页课程笔记，请说明笔记内容。"},
         {5, L"棕色", L"讲座结束后没在座位上找到。"},
         {2, L"黑色", L"校门内侧拾到，内装多把钥匙。"}}};
    if (posts.size() != details.size()) throw logic_error("sample catalog and map diverged");
    int day = today() - 1;
    for (size_t i = 0; i < posts.size(); ++i) {
        auto& p = posts[i];
        p.category = categories().at(details[i].category);
        p.color = details[i].color;
        p.description = details[i].note;
        p.day = day;
        p.question =
            p.kind == 1 ? L"请说明未公开的细节，如外观标记或内装物品。" : L"请问你在什么位置发现了它？";
        if (i == 0) {
            p.question = L"右耳背面贴着什么图案？";
            finder.submit(SavePost{p, sampleImage});
        } else {
            (p.kind == 2 ? student : i % 2 ? admin : finder).submit(SavePost{p});
        }
    }
    Record lost;
    lost.kind = 2;
    lost.place = placeIndex("t1");
    lost.route = {lost.place, placeIndex("library"), placeIndex("olympic_dining"), placeIndex("field_s")};
    lost.category = categories()[0];
    lost.item = L"白色蓝牙耳机";
    lost.color = L"白色";
    lost.day = day;
    lost.minutes = 15 * 60 + 55;
    lost.description = L"从一教出来后去过图书馆，白色充电盒和耳机一起不见了。";
    student.submit(SavePost{lost});
}
} // namespace

ScratchFile::ScratchFile() {
    wchar_t name[MAX_PATH]{};
    if (!GetTempFileNameW(filesystem::temp_directory_path().c_str(), L"bjt", 0, name))
        throw UserError(L"无法创建临时库，请检查临时目录与剩余磁盘空间");
    file = name;
}
ScratchFile::~ScratchFile() {
    for (auto suffix : {L"", L"-shm", L"-wal", L"-journal"}) {
        error_code ec;
        filesystem::remove(file.wstring() + suffix, ec);
        if (ec) OutputDebugStringW(L"拾迹临时文件清理失败\n");
    }
}
Workspace::Workspace(filesystem::path localFile)
    : file(std::move(localFile)), connection(make_unique<Session>(file)) {}
// 课堂启动参数直接进入临时库，直到明确退出体验才打开正式库。
Workspace::Workspace(filesystem::path localFile, const Bytes& demoImage) : file(std::move(localFile)) {
    demo(demoImage);
}
Snapshot Workspace::read(int64_t previous) {
    lock_guard guard(operation);
    return connection->snapshot(previous);
}
Update Workspace::submit(const Command& command) {
    lock_guard guard(operation);
    auto id = connection->submit(command);
    if (holds_alternative<SignOut>(command) && sharing) closeHost();
    auto view = connection->snapshot();
    if (active == ModeOfUse::Practice) {
        auto edit = get_if<ChangeProfile>(&command);
        if (edit && !edit->newPassword.empty()) {
            for (size_t i = 0; i < accounts.size(); ++i)
                if (view.me.login == accounts[i]) demoPasswords[i] = edit->newPassword;
        }
    }
    return {id, std::move(view)};
}
Bytes Workspace::photo(int id) {
    lock_guard guard(operation);
    return connection->photo(id);
}
Snapshot Workspace::demo(const Bytes& sampleImage) {
    lock_guard guard(operation);
    require(active == ModeOfUse::Local, L"请先结束当前会话并返回本机");
    auto scratch = make_unique<ScratchFile>();
    for (auto& password : demoPasswords)
        password = lan::randomCode();
    fillExample(scratch->path(), demoPasswords, sampleImage);
    auto member = make_unique<Session>(scratch->path());
    member->submit(SignIn{accounts[0], demoPasswords[0]});
    auto view = member->snapshot();
    temporary = std::move(scratch);
    connection = std::move(member);
    active = ModeOfUse::Practice;
    return view;
}
Snapshot Workspace::switchDemo(int account) {
    lock_guard guard(operation);
    require(temporary && active == ModeOfUse::Practice && account >= 0 && account < int(accounts.size()),
            L"请先进入体验模式");
    auto member = make_unique<Session>(temporary->path());
    member->submit(SignIn{accounts[account], demoPasswords[account]});
    auto view = member->snapshot();
    connection = std::move(member);
    return view;
}
Snapshot Workspace::local() {
    lock_guard guard(operation);
    require(!sharing, L"请先关闭共享");
    auto member = make_unique<Session>(file);
    auto view = member->snapshot();
    connection = std::move(member);
    temporary.reset();
    demoPasswords = {};
    active = ModeOfUse::Local;
    target.clear();
    return view;
}
wstring Workspace::host(const wstring& ip, int port) {
    lock_guard guard(operation);
    require(active == ModeOfUse::Local && connection->snapshot().me.admin, L"请用本机管理员账号开启共享");
    auto server = shareDatabase(file, ip, port);
    target = server->address();
    invite = target + L" " + server->invitation();
    sharing = std::move(server);
    active = ModeOfUse::Hosting;
    return invite;
}
Snapshot Workspace::join(const wstring& invitationText) {
    lock_guard guard(operation);
    require(active == ModeOfUse::Local, L"请先结束当前会话并返回本机");
    auto text = trim(invitationText);
    auto space = text.find_first_of(L" \t\n\r");
    require(space != wstring::npos, L"请粘贴从主机复制的完整邀请信息");
    auto remote = connectHost(text.substr(0, space), text.substr(space + 1));
    auto view = remote->snapshot();
    connection = std::move(remote);
    target = text.substr(0, space);
    active = ModeOfUse::Joined;
    return view;
}
void Workspace::closeHost() {
    sharing.reset();
    invite.clear();
    target.clear();
    active = ModeOfUse::Local;
}
void Workspace::stopSharing() {
    lock_guard guard(operation);
    require(sharing != nullptr, L"当前未开启共享");
    closeHost();
}
} // namespace trace
