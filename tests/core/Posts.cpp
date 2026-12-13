#include "Test.h"
#include "domain/Photo.h"
#include "storage/Session.h"

using namespace trace;

void postTests() {
    TempDatabase data;
    Record draft;
    draft.kind = 2;
    draft.item = L"  白色蓝牙耳机  ";
    draft.category = L"电子数码";
    draft.color = L"白色";
    draft.description = L"充电盒一起丢失";
    draft.question = L"请说明在哪儿捡到";
    draft.place = placeIndex("library");
    draft.level = 2;
    draft.zone = zoneIndex("social4");
    draft.day = today() - 1;
    draft.minutes = 1080;
    draft.route = {placeIndex("t1"), draft.place, placeIndex("field_s")};
    int id = 0;
    {
        Session writer(data.path);
        rejected([&] { writer.submit(SavePost{draft}); }, "guest may not publish");
        writer.submit(SignUp{L"author", L"发布人", L"secret01"});
        id = writer.submit(SavePost{draft});
        auto snap = writer.snapshot();
        expect(snap.records.size() == 1 && snap.records[0].item == L"白色蓝牙耳机", "publish normalizes title");
        expect(writer.snapshot(snap.revision).revision == -1, "no payload when nothing changed");
    }
    Session member(data.path);
    member.submit(SignUp{L"member", L"路人", L"secret02"});
    auto publicPost = member.snapshot().records.at(0);
    expect(publicPost.id == id && publicPost.zone == draft.zone && publicPost.route.empty(),
           "publication persists but route is private");
    rejected([&] { member.submit(SavePost{publicPost}); }, "only author edits");
    member.submit(Bookmark{id, true});
    expect(member.snapshot().favorites.size() == 1, "save a favorite");
    Session writer(data.path);
    writer.submit(SignIn{L"author", L"secret01"});
    auto edit = writer.snapshot().records.at(0);
    expect(edit.route == draft.route && edit.day == draft.day, "private route and date survive restart");
    edit.brand = L"JBL";
    writer.submit(SavePost{edit});
    rejected([&] { writer.submit(SavePost{edit}); }, "stale revision cannot replace fresh content");
    auto cur = writer.snapshot().records.at(0);
    writer.submit(ChangePost{id, cur.version, PostAction::Withdraw});
    expect(member.snapshot().records.empty(), "withdrawn items no longer public");
    cur = writer.snapshot().records.at(0);
    writer.submit(ChangePost{id, cur.version, PostAction::Reopen});
    expect(member.snapshot().records.at(0).brand == L"JBL", "republish retains edited data");
    auto versioned = writer.snapshot().records.front();
    auto oldRevision = writer.snapshot().revision;
    rejected([&] { writer.submit(SavePost{versioned, {1, 2, 3}}); },
             "invalid photo rolls back the entire change");
    expect(writer.snapshot(oldRevision).revision == -1, "failed photo edit did not change the revision");
    // 1 × 1 的无压缩 BMP，验证经缩放、重编码后只存 JPEG。
    Bytes bmp(58);
    bmp[0] = 'B';
    bmp[1] = 'M';
    bmp[2] = 58;
    bmp[10] = 54;
    bmp[14] = 40;
    bmp[18] = 1;
    bmp[22] = 1;
    bmp[26] = 1;
    bmp[28] = 24;
    bmp[34] = 4;
    bmp[56] = 255;
    writer.submit(SavePost{versioned, bmp});
    const auto image = member.photo(id);
    expect(image.size() > 20 && image[0] == 255 && image[1] == 216,
           "compressed public photo stored separately");
    expect(decodeImage(image, 128).width == 1, "photo is decodable");
    cur = writer.snapshot().records.front();
    expect(cur.hasPhoto, "report index exposes a photo flag without loading the blob");
    writer.submit(SavePost{cur, {}, true});
    rejected([&] { member.photo(id); }, "removed image is no longer accessible");
    draft.level = 1;
    rejected([&] { writer.submit(SavePost{draft}); }, "inconsistent floor and zone rejected");
    draft.level = 2;
    draft.route.push_back(placeIndex("west"));
    rejected([&] { writer.submit(SavePost{draft}); }, "saved route cannot imply cross-street travel");
    draft.route.clear();
    draft.day = today() + 1;
    rejected([&] { writer.submit(SavePost{draft}); }, "future timestamp rejected");
    expect(parseDay(L"2024-02-29") > 0 && parseDay(L"2025-02-29") < 0, "leap day validation");
    expect(dateText(parseDay(L"2026-04-18")) == L"2026-04-18", "calendar round trip");
    expect(writer.snapshot().records.size() == 1, "unsuccessful changes leave no partial posts");
}
