#include "Test.h"
#include <numeric>
#include "domain/Matching.h"
#include <algorithm>

using namespace std;
using namespace trace;

void rankingTests() {
    Network net;
    Record lost;
    lost.item = L"白色蓝牙耳机";
    lost.category = L"电子数码";
    lost.color = L"白色";
    lost.brand = L"苹果";
    lost.owner = 1;
    lost.id = 1;
    lost.kind = 2;
    lost.day = 20500;
    lost.minutes = 1395;
    lost.place = placeIndex("library");
    lost.level = 2;
    lost.zone = zoneIndex("social4");
    Record good = lost;
    good.id = 2;
    good.kind = 1;
    good.owner = 2;
    good.day++;
    good.minutes = 8;
    good.item = L"AirPods";
    good.color = L"象牙白";
    good.brand = L"Apple";
    Record far = good;
    far.id = 3;
    far.place = placeIndex("field_n");
    far.level = 0;
    far.zone = -1;
    Record another = good;
    another.id = 4;
    another.level = 3;
    another.zone = zoneIndex("periodical");
    Record old = good;
    old.id = 5;
    old.day -= 2;
    Record same = good;
    same.id = 6;
    same.owner = 1;
    Record wrong = good;
    wrong.id = 7;
    wrong.item = L"计算器";
    Record ended = good;
    ended.id = 8;
    ended.state = PostState::Returned;
    auto result = rankMatches(lost, {far, another, old, same, good, wrong, lost, ended}, net);
    expect(result.size() == 3, "exclude invalid chronology, incompatible objects, own and finished posts");
    expect(result[0].id == 2 && result[0].score >= 90, "synonyms and location identify a cross-midnight match");
    for (const auto& item : result)
        expect(accumulate(item.points.begin(), item.points.end(), 0) == item.score,
               "all six components add up to displayed score");
    expect(result[0].points == array<int, 6>{18, 25, 10, 9, 23, 15}, "full match shows all six contributions");
    Record conflicting = good;
    conflicting.color = L"黑色";
    conflicting.brand = L"华为";
    auto scored = rankMatches(lost, {conflicting}, net).at(0);
    expect(scored.points[2] == -9 && scored.points[3] == -10 && scored.score == 62,
           "color and brand conflicts deduct displayed points");
    expect(result[0].reasons.size() >= 4, "ranked results explain their evidence");
    expect(result[1].id == 4 && result[1].score < result[0].score,
           "same building lower score on different floor");
    lost.route = {placeIndex("t1"), far.place};
    expect(rankMatches(lost, {far}, net)[0].score > result[2].score, "user-entered route improves relevance");
    expect(rankMatches(lost, {another, good}, net, 1).front().id == 2, "limit preserves best candidate");
    expect(rankMatches(good, {lost}, net).front().id == 1, "both sides get suggestions");
    expect(textMatches(good, L"蓝牙耳机") && textMatches(good, L"苹果"),
           "search understands brand and item aliases");
    expect(!textMatches(wrong, L"蓝牙耳机"), "brand does not imply object type");
    expect(!textMatches(good, L"黑色耳机") && textMatches(good, L"白色耳机"), "color narrows an alias search");
    expect(!textMatches(good, L"华为蓝牙耳机") && !textMatches(wrong, L"苹果耳机"),
           "brand and object must both match");
    expect(textMatches(good, L"苹果 白色 耳机"), "compound query resolves item, color and brand");
    expect(textMatches(good, L"蓝牙耳机"), "Bluetooth is not a blue color request");
    auto named = good;
    named.description = L"塞在眼镜盒内";
    expect(textMatches(named, L"眼镜盒"), "literal description still searchable");
    expect(!textMatches(good, L"AirPods 3"), "model numbers narrow an alias search");
    Record card = good;
    card.category = L"证件卡片";
    card.item = L"校园卡套";
    Record studentCard = card;
    studentCard.kind = 2;
    studentCard.item = L"一卡通";
    studentCard.id = 9;
    studentCard.owner = 9;
    expect(rankMatches(studentCard, {card}, net).empty(), "distinguish a card from its holder");
    Filter f;
    f.category = L"电子数码";
    f.fromDay = lost.day + 1;
    f.item = L"耳机";
    auto list = visibleRecords({old, lost, good, ended, card}, f, {}, net);
    expect(list == vector<int>{2}, "compound filter uses calendar, state, category and aliases");
}
