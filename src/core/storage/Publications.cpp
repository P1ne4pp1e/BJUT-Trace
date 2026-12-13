#include "Session.h"
#include "domain/Photo.h"
#include <algorithm>
#include <sstream>

using namespace std;
namespace trace {
namespace {
// 只保存稳定的英文地点键，后续调整地图绘制顺序不会让旧线索漂移。
wstring placeKey(int id) {
    return wide(places.at(id).key);
}
wstring zoneKey(int id) {
    return id < 0 ? L"" : wide(zones.at(id).key);
}

wstring encodeRoute(const Record& p) {
    if (p.route.empty()) return {};
    require(p.kind == 2 && p.route.size() >= 2 && p.route.size() <= 6, L"寻物路线应含 2 至 6 个地点");
    wstring result;
    int previous = -1;
    for (int stop : p.route) {
        require(stop >= 0 && stop < int(places.size()) && stop != previous, L"路线含无效地点或连续的重复站点");
        require((places[stop].center.x < 334) == (places[p.place].center.x < 334),
                L"请为道路两侧的地点分别登记路线");
        if (!result.empty()) result += L' ';
        result += placeKey(stop);
        previous = stop;
    }
    return result;
}

void validate(Record& p) {
    require(p.kind == 1 || p.kind == 2, L"请选择招领或寻物");
    p.item = checked(p.item, 1, 32, L"请填写 1 至 32 字的物品名称");
    require(find(categories().begin(), categories().end(), p.category) != categories().end(),
            L"请选择物品分类");
    p.color = checked(p.color, 0, 16, L"颜色最多 16 字");
    p.brand = checked(p.brand, 0, 32, L"品牌型号最多 32 字");
    p.description = checked(p.description, 0, 400, L"公开描述最多 400 字");
    p.question = checked(p.question, 0, 96, L"核验问题最多 96 字");
    require(p.place >= 0 && p.place < int(places.size()), L"请在校内选择地点");
    if (p.place == placeIndex("library")) {
        if (p.level == 0) p.level = -2;
        require(p.level >= -2 && p.level <= 5, L"请选择有效的图书馆楼层");
        require(p.zone == -1 || (p.zone >= 0 && p.zone < int(zones.size()) && zones[p.zone].level == p.level),
                L"馆内分区与楼层不符");
    } else
        require(!p.level && p.zone == -1, L"仅逸夫图书馆提供楼层和分区");
    require(p.day >= 0 && p.day <= today() && p.minutes >= 0 && p.minutes < 1440 && p.at() <= nowMinutes(),
            L"发生时间不能晚于现在，请检查日期和时间");
}

const string projection = R"sql(
    SELECT p.id,p.owner,u.name,p.kind,p.title,p.category,p.color,p.brand,p.description,p.question,
           p.location,p.floor,p.zone,p.at,p.status,p.version,
           EXISTS(SELECT 1 FROM photos WHERE post=p.id), CASE WHEN p.owner=? THEN p.route ELSE '' END, u.disabled
    FROM posts p JOIN users u ON u.id=p.owner
)sql";

Record decode(Statement& s) {
    Record p;
    p.id = s.integer(0);
    p.owner = s.integer(1);
    p.author = s.text(2);
    p.kind = s.integer(3);
    p.item = s.text(4);
    p.category = s.text(5);
    p.color = s.text(6);
    p.brand = s.text(7);
    p.description = s.text(8);
    p.question = s.text(9);
    p.place = placeIndex(utf8(s.text(10)));
    p.level = s.integer(11);
    auto zone = s.text(12);
    p.zone = zone.empty() ? -1 : zoneIndex(utf8(zone));
    p.day = s.integer(13) / 1440;
    p.minutes = s.integer(13) % 1440;
    p.state = PostState(s.integer(14));
    p.version = s.integer(15);
    p.hasPhoto = s.integer(16) != 0;
    p.authorDisabled = s.integer(18) != 0;
    wistringstream route(s.text(17));
    wstring key;
    while (route >> key)
        p.route.push_back(placeIndex(utf8(key)));
    return p;
}
} // namespace

void Session::loadRecords(Snapshot& view) {
    Statement query(db, (projection + R"sql(
        WHERE (p.status=0 AND u.disabled=0) OR p.owner=? OR ?
        ORDER BY p.at DESC,p.id DESC
    )sql")
                            .c_str());
    query.bind(user, user, int(view.me.admin));
    while (query.next())
        view.records.push_back(decode(query));
    if (!user) return;
    Statement favorites(db, "SELECT post FROM favorites WHERE user=?");
    favorites.bind(user);
    while (favorites.next())
        view.favorites.push_back(favorites.integer(0));
}
vector<Record> Session::candidatesFor(const Record& source) {
    // 只比较时间兼容、类型相反的公开线索，一次读取避免逐条重新 Prepare。
    Statement q(db, (projection + R"sql(
        WHERE p.status=0 AND p.kind<>? AND p.owner<>? AND u.disabled=0
          AND p.at BETWEEN ? AND ? AND (p.category=? OR p.category='其他' OR ?='其他')
    )sql")
                        .c_str());
    int past = source.kind == 1 ? 43200 : 30, future = source.kind == 1 ? 30 : 43200;
    q.bind(user, source.kind, user, source.at() - past, source.at() + future, source.category, source.category);
    vector<Record> list;
    while (q.next())
        list.push_back(decode(q));
    return list;
}
Record Session::readPost(int id) {
    Statement query(db, (projection + " WHERE p.id=?").c_str());
    query.bind(user, id);
    require(query.next(), L"线索不存在或已删除");
    return decode(query);
}
Bytes Session::photo(int id) {
    Transaction tx(db, false);
    auto who = current();
    Statement q(db, R"sql(SELECT f.jpeg FROM photos f JOIN posts p ON f.post=p.id JOIN users u ON u.id=p.owner
                       WHERE p.id=? AND ((p.status=0 AND u.disabled=0) OR p.owner=? OR ?))sql");
    q.bind(id, user, int(who.admin));
    require(q.next(), L"照片不可用");
    auto result = q.blob(0);
    tx.commit();
    return result;
}
int Session::execute(const SavePost& cmd) {
    Record p = cmd.post;
    validate(p);
    auto route = encodeRoute(p);
    int id = p.id;
    if (id) {
        auto old = readPost(id);
        require(old.owner == user && old.state == PostState::Open, L"只能修改自己进行中的线索");
        require(old.version == p.version, L"线索已更新，请刷新后再修改");
        require(old.kind == p.kind, L"发布后不能更改寻物与招领类型");
        require(!Statement(db, "SELECT 1 FROM claims WHERE status=0 AND (target=? OR linked=?)")
                     .bind(id, id)
                     .next(),
                L"已有待处理的申请，请先处理申请再编辑");
        Statement(db, R"sql(UPDATE posts SET title=?,category=?,color=?,brand=?,description=?,question=?,
            location=?,floor=?,zone=?,at=?,route=?,updated=?,version=version+1 WHERE id=?)sql")
            .bind(p.item, p.category, p.color, p.brand, p.description, p.question, placeKey(p.place), p.level,
                  zoneKey(p.zone), p.at(), route, nowMinutes(), id)
            .run();
    } else {
        Statement(db, R"sql(INSERT INTO posts(owner,kind,title,category,color,brand,description,question,
            location,floor,zone,at,route,updated) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?))sql")
            .bind(user, p.kind, p.item, p.category, p.color, p.brand, p.description, p.question,
                  placeKey(p.place), p.level, zoneKey(p.zone), p.at(), route, nowMinutes())
            .run();
        id = db.lastId();
    }
    if (cmd.removePhoto) Statement(db, "DELETE FROM photos WHERE post=?").bind(id).run();
    if (!cmd.image.empty()) {
        auto jpeg = normalizePhoto(cmd.image);
        Statement(db, "INSERT OR REPLACE INTO photos(post,jpeg) VALUES(?,?)").bind(id, jpeg).run();
    }
    if (!cmd.post.id) suggest(id);
    return id;
}
int Session::execute(const ChangePost& cmd) {
    auto p = readPost(cmd.id);
    require(p.owner == user, L"只能操作自己发布的线索");
    require(cmd.version == p.version, L"线索状态已变化，请刷新后重试");
    PostState next;
    if (cmd.action == PostAction::Reopen) {
        require(p.state == PostState::Withdrawn, L"仅已撤下的线索可重新发布");
        next = PostState::Open;
    } else {
        require(cmd.action == PostAction::Withdraw || cmd.action == PostAction::Finish, L"无效的操作");
        require(p.state == PostState::Open, L"已有交接时请先在申请中处理");
        next = cmd.action == PostAction::Finish ? PostState::Returned : PostState::Withdrawn;
    }
    if (next != PostState::Open) releasePending(cmd.id, 0, ClaimState::Cancelled);
    setState(cmd.id, next);
    return cmd.id;
}
int Session::execute(const Bookmark& cmd) {
    if (cmd.enable) {
        auto p = readPost(cmd.id);
        require(p.state == PostState::Open, L"该线索已结束");
        Statement(db, "INSERT OR IGNORE INTO favorites(user,post) VALUES(?,?)").bind(user, cmd.id).run();
    } else
        Statement(db, "DELETE FROM favorites WHERE user=? AND post=?").bind(user, cmd.id).run();
    return cmd.id;
}
} // namespace trace
