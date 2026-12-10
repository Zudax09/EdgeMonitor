#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <vector>

namespace desk {
struct Point {
    int x{}, y{};
    bool operator==(const Point&) const = default;
};
struct Rect {
    int left, top, right, bottom;
    int width() const { return right - left; }
    int height() const { return bottom - top; }
    bool contains(Point p) const { return p.x >= left && p.x < right && p.y >= top && p.y < bottom; }
    Point clamp(Point p) const {
        return {std::clamp(p.x,left,right-1), std::clamp(p.y,top,bottom-1)};
    }
};
inline Rect bounds(const std::vector<Rect>& screens){
    auto r=screens.front();
    for(auto s:screens){
        r.left=std::min(r.left,s.left);r.top=std::min(r.top,s.top);
        r.right=std::max(r.right,s.right);r.bottom=std::max(r.bottom,s.bottom);
    }
    return r;
}
inline bool intersects(Rect a,Rect b){
    return std::max(a.left,b.left)<std::min(a.right,b.right) && std::max(a.top,b.top)<std::min(a.bottom,b.bottom);
}
enum class Edge { left, right, top, bottom };
inline Point step(Edge e) {
    switch(e) {
        case Edge::left: return {-1,0}; case Edge::right: return {1,0};
        case Edge::top: return {0,-1}; default: return {0,1};
    }
}
inline Point adjacent(Point p, Edge e) { auto d=step(e); return {p.x+d.x,p.y+d.y}; }
inline Point relocate(Point p, Rect a, Rect b) {
    return b.clamp({b.left+p.x-a.left,b.top+p.y-a.top});
}
inline Point landing(Point p, Rect r, Edge direction) {
    switch(direction) {
        case Edge::left: p.x=r.right-2; break; case Edge::right: p.x=r.left+1; break;
        case Edge::top: p.y=r.bottom-2; break; case Edge::bottom: p.y=r.top+1; break;
    }
    return r.clamp(p);
}
inline std::optional<Edge> outward(Rect r, Point p, Point motion) {
    bool x=(p.x==r.left && motion.x<0)||(p.x==r.right-1 && motion.x>0);
    bool y=(p.y==r.top && motion.y<0)||(p.y==r.bottom-1 && motion.y>0);
    if (x && (!y || std::abs(motion.x)>=std::abs(motion.y))) return motion.x<0?Edge::left:Edge::right;
    if (y) return motion.y<0?Edge::top:Edge::bottom;
    return {};
}
inline int neighbor(const std::vector<Rect>& hosts, Point p, Edge e) {
    auto next=adjacent(p,e);
    for (size_t i=0; i<hosts.size(); ++i) if(hosts[i].contains(next)) return static_cast<int>(i);
    return -1;
}
struct Pressure {
    std::optional<Edge> edge;
    int distance=0;
    std::uint64_t last=0;
    void reset() { edge.reset(); distance=0; }
    bool push(Edge e, int amount, std::uint64_t now, int threshold) {
        // The packet that first hits an edge may represent a long trip across the screen.
        if(edge!=e || now-last>220) { edge=e; last=now; distance=0; return false; }
        last=now;
        distance+=std::min(amount,threshold);
        if(distance<threshold) return false;
        reset(); return true;
    }
};
}
