#include "../src/layout.hpp"
#include <cassert>
#include <iostream>
using namespace desk;
int main(){
    std::vector<Rect> hosts={{-1920,0,0,1080},{0,0,1920,1080},{1920,-420,3000,1500}};
    for(int y=0;y<1080;y++){
        assert(neighbor(hosts,{1919,y},Edge::right)==2);
        assert(neighbor(hosts,{1920,y},Edge::left)==1);
        assert(neighbor(hosts,{0,y},Edge::left)==0);
    }
    for(int y=-420;y<1500;y++) if(y<0||y>=1080) assert(neighbor(hosts,{1920,y},Edge::left)==-1);
    for(auto &r:hosts) for(auto e:{Edge::left,Edge::right,Edge::top,Edge::bottom}){
        auto p=landing({r.left+17,r.top+9},r,e); assert(r.contains(p));
        assert(adjacent(adjacent({0,0},e),e)!=Point{});
    }
    std::vector<Rect> stack={{-300,-400,300,0},{-100,0,300,600},{-600,0,-100,600}};
    assert(neighbor(stack,{-101,-1},Edge::bottom)==2);
    assert(neighbor(stack,{-100,-1},Edge::bottom)==1);
    assert(outward(hosts[1],{0,0},{-2,-7})==Edge::top);
    assert(!outward(hosts[1],{0,0},{1,2}));
    const Rect virtualPage{1920,-1567,3840,-487};
    assert(homeCrossing(virtualPage,{0,-1},{2400,-488},{0,1})==Edge::bottom);
    assert(homeCrossing(virtualPage,{0,1},{2400,-1567},{0,-1})==Edge::top);
    assert(homeCrossing(virtualPage,{-1,0},{3839,-900},{1,0})==Edge::right);
    assert(homeCrossing(virtualPage,{1,0},{1920,-900},{-1,0})==Edge::left);
    assert(!homeCrossing(virtualPage,{0,-1},{2400,-488},{20,0}));
    assert(!homeCrossing(virtualPage,{0,-1},{2400,-488},{0,-1}));
    assert(!homeCrossing(virtualPage,{0,-1},{2400,-510},{0,8}));
    assert(!homeCrossing(virtualPage,{0,-1},{2400,-300},{0,8}));
    assert(!homeCrossing(virtualPage,{0,-2},{2400,-488},{0,8}));
    auto p=relocate({1980,-400},hosts[2],{9000,0,10080,1920}); assert((p==Point{9060,20}));
    const auto group=bounds(hosts);
    assert(group.left==-1920 && group.top==-420 && group.right==3000 && group.bottom==1500);
    assert(!intersects(group,{3000,0,4920,1080}));
    assert(intersects(group,{-500,-300,0,0}));
    // Translate, rotate and reflect the desk. Each shared pixel must still route to its neighbor.
    for(int flip:{-1,1}) for(int turn=0;turn<4;turn++){
        auto orient=[&](Point q){
            q.x*=flip;for(int i=0;i<turn;i++) q={-q.y,q.x};
            return q;
        };
        auto transform=[&](Point q){auto t=orient(q);return Point{t.x-513,t.y+771};};
        std::vector<Rect> moved;
        for(auto r:hosts){
            auto a=transform({r.left,r.top}),b=transform({r.right-1,r.bottom-1});
            moved.push_back({std::min(a.x,b.x),std::min(a.y,b.y),std::max(a.x,b.x)+1,std::max(a.y,b.y)+1});
        }
        auto dir=orient({1,0});
        Edge e=dir.x>0?Edge::right:dir.x<0?Edge::left:dir.y>0?Edge::bottom:Edge::top;
        for(int y=0;y<1080;y++) assert(neighbor(moved,transform({1919,y}),e)==2);
    }
    Pressure t;
    assert(!t.push(Edge::top,800,0,40)); assert(!t.push(Edge::top,15,10,40));
    assert(t.push(Edge::top,25,20,40)); assert(!t.push(Edge::left,40,30,40));
    assert(!t.push(Edge::left,40,500,40)); t.reset();
    assert(!t.push(Edge::bottom,200,510,40));
    std::cout<<"Layout, portrait seams, edge resistance and coordinate transfer passed.\n";
}
