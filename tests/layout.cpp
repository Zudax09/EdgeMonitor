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
    auto portrait=homeRoute(hosts,hosts[2],hosts[2],{1,0});
    assert(!portrait.alternate && portrait.hints.size()==2);
    assert((portrait.hints[0]==Segment{Edge::left,-420,0}));
    assert((portrait.hints[1]==Segment{Edge::left,1080,1500}));
    auto pairs=availablePairs(hosts);
    assert(pairs.size()==2);
    auto link=pairs[1];
    assert(link.a==1 && link.b==2);
    link.first[1]=178;link.second[1]=901;
    for(int y=0;y<1080;++y){
        auto next=crossing(hosts,{link},{1919,y},Edge::right);
        assert(next.index==2 && next.dest.x==1920);
        auto reverse=crossing(hosts,{link},next.dest,Edge::left);
        assert(reverse.index==1 && reverse.dest.y==y);
    }
    auto adjusted=homeRoute(hosts,hosts[2],hosts[2],{1,0},{link});
    assert(adjusted.hints.size()==2 && adjusted.hints[0].end==-63 && adjusted.hints[1].start==1143);
    assert(availablePairs({{0,0,500,500},{500,500,1000,1000}}).empty());
    for(bool stack:{false,true}) for(bool reverse:{false,true}){
        auto turn=[&](Rect r){
            if(reverse) r={-r.right,r.top,-r.left,r.bottom};
            return stack?Rect{r.top,r.left,r.bottom,r.right}:r;
        };
        std::vector<Rect> split={turn({-1000,-800,0,800}),turn({0,-800,1200,0}),turn({0,0,1200,800})};
        auto links=availablePairs(split);
        assert(links.size()==3); // The two smaller displays also meet.
        Edge e=stack?Edge::bottom:Edge::right;
        if(reverse) e=opposite(e);
        for(auto& l:links) if(l.a==0 || l.b==0){
            l.first[reverse?0:1]+=30;l.second[reverse?0:1]-=30;
            assert(l.valid(split));
        }
        for(int n=-800;n<800;++n){
            int x=reverse?0:-1;
            auto hit=crossing(split,links,stack?Point{n,x}:Point{x,n},e);
            assert(hit.index==(n<0?1:2));
            auto back=crossing(split,links,hit.dest,opposite(e));
            assert(back.index==0 && std::abs(along(e,back.dest)-n)<=1);
        }
    }
    for(int top:{0,-840}){
        auto flush=hosts;flush[2]={1920,top,3000,top+1920};
        auto route=homeRoute(flush,flush[2],flush[2],{1,0});
        assert(!route.alternate && route.hints.size()==1 && route.hints.front().size()==840);
    }
    // Letterboxing can make both exposed strips unreachable.
    auto narrow=homeRoute(hosts,hosts[2],{1920,200,3000,880},{1,0});
    assert(narrow.alternate && narrow.alternate->hits(Edge::right,{2999,540}));
    auto sliver=homeRoute(hosts,hosts[2],{1920,-2,3000,1082},{1,0});
    assert(sliver.alternate && sliver.alternate->edge==Edge::right);
    for(auto edge:{Edge::left,Edge::right,Edge::top,Edge::bottom}){
        auto d=step(edge);
        auto tile=[d](int i){
            int x=1920*i*d.x,y=1080*i*d.y;
            return Rect{x,y,x+1920,y+1080};
        };
        std::vector<Rect> row{tile(-1),tile(0),tile(1)};
        auto outer=homeRoute(row,row[2],row[2],d);
        assert(outer.alternate && outer.alternate->edge==edge);
        assert(outer.alternate->hits(edge,{row[2].left+960,row[2].top+540}));
        assert(!outer.alternate->hits(edge,{row[2].left+10,row[2].top+10}));
        auto middle=homeRoute(row,row[1],row[1],d);
        assert(middle.alternate && vertical(middle.alternate->edge)!=vertical(edge));
        assert(homeRoute({row[1]},row[1],row[1],d).hints.empty());
    }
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
    // A center-page drag lands above the neighboring portrait monitor.
    const Rect upper{1080,-1500,3000,-420};
    const Rect held{500,-20,1180,355};
    auto safe=dragBounds(upper,held,{1000,0},hosts,1);
    assert(safe.bottom-1+355==hosts[2].top && safe.top==upper.top);
    assert(safe.left==upper.left && safe.right==upper.right);
    // A window may extend onto its own host, but never across the diagonal
    // corner onto the center monitor. A tall overhang favors a horizontal cut.
    auto corner=dragBounds({-1920,-1080,0,0},held,{1000,0},hosts,0);
    assert(corner.bottom==0 && corner.right==-179);
    assert(homeCrossing(safe,{0,-1},{2080,safe.bottom-1},{0,4})==Edge::bottom);
    assert(!homeCrossing(upper,{0,-1},{2080,safe.bottom-1},{0,4}));
    for(auto region:{safe,corner,dragBounds({0,-2211,1080,-291},held,{1000,0},hosts,2)}){
        for(int x:{region.left,region.right-1}) for(int y:{region.top,region.bottom-1}){
            Rect placed{x-500,y-20,x+180,y+355};
            assert(!intersects(placed,hosts[1]) && !intersects(placed,hosts[2]));
        }
    }
    assert(dragBounds(upper,{500,-20,1180,1700},{1000,0},hosts,1).bottom==upper.bottom);
    auto side=dragBounds({3000,0,4920,1080},held,{1000,0},hosts,0);
    assert(side.left==3500 && side.right==4920);
    assert(dragBounds({-3840,0,-1920,1080},held,{1000,0},hosts,1).right==-2099);
    assert(dragBounds({0,1080,1920,2160},held,{1000,0},hosts,0).top==1100);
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
