#pragma once
#include <cmath>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace trace {
struct Point {
    double x = 0, y = 0;
    Point operator+(Point b) const { return {x + b.x, y + b.y}; }
    Point operator-(Point b) const { return {x - b.x, y - b.y}; }
    Point operator*(double s) const { return {x * s, y * s}; }
};

double distance(Point a, Point b);
double distanceTo(Point p, Point a, Point b);
bool onCampus(Point p);

struct Place {
    std::string key;
    std::wstring name;
    Point center;
    int height;
    int rank;
    std::wstring group, aliases;
    std::vector<int> access;
};
struct Zone {
    std::string key;
    int level;
    std::wstring name;
    Point anchor;
};
extern const std::vector<Place> places;
extern const std::vector<Zone> zones;
extern const std::vector<Point> nodes;

int placeIndex(const std::string& key);
int zoneIndex(const std::string& key);
std::wstring levelName(int floor);

struct Location {
    int place = -1;
    int level = 0; // 0 表示全部，-1 为 B1，-2 表示记录未注明楼层。
    int zone = -1;
};
struct Result : Location {
    std::wstring label;
    int record = -1;
};
std::vector<Result> search(const std::wstring& input);

struct Camera {
    Point center;
    double z = 0, yaw = -27, pitch = 47, scale = 1;
    Point screen(Point p, double height) const;
    Point ground(Point screenPoint) const;
};

class Network {
public:
    Network();
    std::vector<bool> corridor(const std::vector<int>& stops, double radius) const;
    std::vector<Point> route(int start, int end) const;

private:
    std::vector<std::vector<std::pair<int, double>>> graph;
};

struct Playback {
    Point point{};
    int stop = -1;
    bool moving = false;
};
Playback playback(const std::vector<std::vector<Point>>& legs, double progress);
int readTime(const std::wstring& time);

enum class PostState { Open, Handoff, Returned, Withdrawn, Hidden };

struct Record : Location {
    int kind = 1; // 1 招领、2 寻物
    std::wstring item;
    int minutes = 0;
    int id = 0, owner = 0, day = 0, version = 0;
    PostState state = PostState::Open;
    std::wstring author, category, color, brand, description, question;
    std::vector<int> route;
    bool hasPhoto = false;
    bool authorDisabled = false;
    bool isPublic() const { return !authorDisabled && state == PostState::Open; }
    int at() const { return day * 1440 + minutes; }
};
struct Filter : Location {
    int kind = 0, radius = 65, after = 0, before = 24 * 60;
    bool along = false;
    int fromDay = 0, toDay = 999999;
    std::wstring category;
    std::wstring item;
};
std::vector<Record> sampleRecords();
std::vector<int> visibleRecords(const std::vector<Record>& records, const Filter& filter,
                                const std::vector<int>& stops, const Network& net);
std::wstring positionText(Location location);
std::wstring clockText(int minutes);
} // namespace trace
