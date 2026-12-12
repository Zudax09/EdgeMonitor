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
// A window follows its title-bar grab point. Inset only the edges where the
// overhang would reach another physical display in Windows coordinates.
inline Rect dragBounds(Rect page,Rect window,Point grab,const std::vector<Rect>& panels,int host){
    Rect allowed=page;
    for(size_t i=0;i<panels.size();++i){
        if(int(i)==host) continue;
        const auto other=panels[i];
        // Cursor positions that put at least one window pixel on this panel.
        const Rect blocked{other.left-(window.right-grab.x)+1,other.top-(window.bottom-grab.y)+1,
                           other.right+(grab.x-window.left),other.bottom+(grab.y-window.top)};
        if(!intersects(allowed,blocked)) continue;
        Rect horizontal=allowed,vertical=allowed;
        if(other.left>=page.right) horizontal.right=blocked.left;
        else if(other.right<=page.left) horizontal.left=blocked.right;
        else horizontal.right=horizontal.left;
        if(other.top>=page.bottom) vertical.bottom=blocked.top;
        else if(other.bottom<=page.top) vertical.top=blocked.bottom;
        else vertical.bottom=vertical.top;
        // At a diagonal corner either cut works. Keep the larger usable area.
        auto area=[](Rect r){return r.width()<32 || r.height()<32?0:std::int64_t(r.width())*r.height();};
        allowed=area(horizontal)>area(vertical)?horizontal:vertical;
        if(!area(allowed)) return page;
    }
    return allowed;
}
inline Rect excludeOutput(Rect region,Rect host,Rect output){
    if(!intersects(region,output)) return region;
    Rect best=host;
    auto area=[](Rect r){return std::int64_t(r.width())*r.height();};
    auto consider=[&](Rect r){if(area(r)>area(best)) best=r;};
    if(host.right<=output.left) consider({region.left,region.top,output.left,region.bottom});
    if(host.left>=output.right) consider({output.right,region.top,region.right,region.bottom});
    if(host.bottom<=output.top) consider({region.left,region.top,region.right,output.top});
    if(host.top>=output.bottom) consider({region.left,output.bottom,region.right,region.bottom});
    return best;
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
    p=a.clamp(p);
    auto scale=[](int n,int from,int to){
        return from<=1?0:int((std::int64_t(n)*(to-1)+(from-1)/2)/(from-1));
    };
    return {b.left+scale(p.x-a.left,a.width(),b.width()),b.top+scale(p.y-a.top,a.height(),b.height())};
}
inline Rect fit(Rect src,Rect dst){
    int w=dst.width(),h=dst.height();
    if(std::int64_t(w)*src.height()>std::int64_t(h)*src.width())
        w=std::max(1,int(std::int64_t(h)*src.width()/src.height()));
    else h=std::max(1,int(std::int64_t(w)*src.height()/src.width()));
    int x=dst.left+(dst.width()-w)/2,y=dst.top+(dst.height()-h)/2;
    return {x,y,x+w,y+h};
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
// Raw movement and GetCursorPos may describe opposite sides of the same
// contact. Honor a homeward push at the seam, including a small overshoot
// if Windows released the clip. Tangential motion is never a return.
inline std::optional<Edge> homeCrossing(Rect r,Point cell,Point p,Point motion){
    auto crosses=[](int remaining,int outwardMotion){
        return outwardMotion>0 && remaining<=1 && remaining>=-outwardMotion;
    };
    if(p.x>=r.left && p.x<r.right){
        if(cell==Point{0,-1} && crosses(r.bottom-1-p.y,motion.y)) return Edge::bottom;
        if(cell==Point{0,1} && crosses(p.y-r.top,-motion.y)) return Edge::top;
    }
    if(p.y>=r.top && p.y<r.bottom){
        if(cell==Point{-1,0} && crosses(r.right-1-p.x,motion.x)) return Edge::right;
        if(cell==Point{1,0} && crosses(p.x-r.left,-motion.x)) return Edge::left;
    }
    return {};
}
inline int neighbor(const std::vector<Rect>& hosts, Point p, Edge e) {
    auto next=adjacent(p,e);
    for (size_t i=0; i<hosts.size(); ++i) if(hosts[i].contains(next)) return static_cast<int>(i);
    return -1;
}
inline bool vertical(Edge e){return e==Edge::left || e==Edge::right;}
struct Segment {
    Edge edge;
    int start,end;
    bool operator==(const Segment&) const = default;
    int size() const {return end-start;}
    bool hits(Edge e,Point p) const {
        int n=vertical(e)?p.y:p.x;
        return e==edge && start<=n && n<end;
    }
};
// Only the fitted page is reachable. Neighbor checks still use the actual
// physical seam, even if the image has black margins or a drag is inset.
inline std::vector<Segment> openSegments(const std::vector<Rect>& panels,Rect panel,Rect area,Edge e){
    const bool v=vertical(e);
    int first=v?area.top:area.left,limit=v?area.bottom:area.right;
    std::vector<Segment> open;
    for(int n=first;n<limit;++n){
        Point p=v?Point{e==Edge::left?panel.left:panel.right-1,n}
                 :Point{n,e==Edge::top?panel.top:panel.bottom-1};
        if(neighbor(panels,p,e)<0){
            if(open.empty() || open.back().end!=n) open.push_back({e,n,n+1});
            else ++open.back().end;
        }
    }
    return open;
}
struct HomeRoute {
    std::vector<Segment> hints;
    std::optional<Segment> alternate;
};
inline HomeRoute homeRoute(const std::vector<Rect>& panels,Rect panel,Rect area,Point cell){
    HomeRoute route;
    if(cell==Point{}) return route;
    constexpr Edge edges[]={Edge::top,Edge::bottom,Edge::left,Edge::right};
    // The ordinary reverse gesture stays immediate, even on a tiny strip.
    // Add a larger target when no comfortably reachable strip exists.
    constexpr int minimum=80;
    for(auto e:edges) if(adjacent(cell,e)==Point{}){
        for(auto s:openSegments(panels,panel,area,e)){
            if(s.size()==(vertical(e)?area.height():area.width())) return route;
            if(s.size()>=minimum) route.hints.push_back(s);
        }
        if(!route.hints.empty()) return route;
    }
    // Prefer continuing in the original direction. If both sides are
    // shared, pick the longest free run, with top first for equal lengths.
    Segment best{Edge::top,0,0},forward=best;
    for(auto e:edges) for(auto s:openSegments(panels,panel,area,e)){
        if(s.size()>best.size()) best=s;
        if(step(e)==cell && s.size()>forward.size()) forward=s;
    }
    if(forward.size()>=2*minimum) best=forward;
    if(!best.size()) return route;
    int inset=best.size()/4;
    route.alternate=Segment{best.edge,best.start+inset,best.end-inset};
    route.hints.push_back(*route.alternate);
    return route;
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
