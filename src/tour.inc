void tourError(const std::wstring& reason){
    homes();
    problem=reason;
    notify(reason);
}

// Find the midpoint of the widest exposed section of the panel's top edge.
int exposedTopAnchor(desk::Rect host){
    int run=0,longest=0,anchor=-1;
    for(int x=host.left;x<host.right;++x){
        if(desk::neighbor(geometry,{x,host.top},Edge::top)>=0){run=0;continue;}
        ++run;
        if(run>longest){longest=run;anchor=x-host.left-run/2;}
    }
    return anchor;
}

void startTour(){
    if(tour) return;
    if(suspended || probe || hosts.empty() || hosts.size()>3 || virtuals.empty()){
        notify(L"The demo needs one to three physical panels, an extended virtual display and an idle video test.");
        return;
    }
    try{
        homes();
        auto host=std::find_if(hosts.begin(),hosts.end(),[](const Host& h){return h.d.primary;});
        if(host==hosts.end()) host=hosts.begin();
        if(exposedTopAnchor(host->d.rect)<0)
            host=std::find_if(hosts.begin(),hosts.end(),[](const Host& h){return exposedTopAnchor(h.d.rect)>=0;});
        if(host==hosts.end()){notify(L"The demo needs a panel with an exposed top edge.");return;}
        const int anchor=exposedTopAnchor(host->d.rect);
        tour=std::make_unique<Tour>(instance);
        tour->host=host->d.key;
        tour->anchor=anchor;
        auto area=host->d.rect;
        tour->homeDesk.showDesk(area,L"Hold the title bar and drag up.");
        tour->workspace.prepareNotes(area);
        tour->workspace.slide(area,anchor,tour->workspace.centerY(area));
        tour->wait(TourStage::introduction,300);
        if(!SetTimer(controller,tourTimer,16,nullptr)) throw std::runtime_error("Cannot start the demo clock");
    }catch(const std::exception& e){tourError(wide(e.what()));}
}

// Wall-clock interpolation avoids accumulating displacement when Windows coalesces timers.
void slideNote(desk::Rect area,int from,int to,double t){
    double ease=t*t*(3-2*t);
    tour->workspace.slide(area,tour->anchor,int(std::lround(from+(to-from)*ease)));
}

void advanceTour(){
    if(!tour) return;
    try{
        if(tour->workspace.cancelled() || tour->homeDesk.cancelled() || tour->pageDesk.cancelled()){
            homes();return;
        }
        auto it=std::find_if(hosts.begin(),hosts.end(),[](const Host& h){return h.d.key==tour->host;});
        if(it==hosts.end() || !enabled()){tourError(L"The demo display became unavailable.");return;}
        const int index=static_cast<int>(it-hosts.begin());
        const auto physical=it->d.rect;
        const auto page=effective(*it).rect;
        const auto now=GetTickCount64();
        const bool elapsed=now>=tour->deadline;
        const double progress=std::min(1.0,double(now-tour->started)/(tour->deadline-tour->started));
        auto& note=tour->workspace;
        const int nearTop=-note.noteHeight()+note.lip();
        const int nearBottom=page.height()-note.lip();
        // Preserve the pointer's panel-local position when the normal controller switches
        // its confinement from the physical monitor to the displayed virtual monitor.
        auto panelPoint=physical.clamp(onPanel(*it,cursor()));
        Point local{panelPoint.x-physical.left,panelPoint.y-physical.top};
        switch(tour->stage){
        case TourStage::introduction:
            if(!elapsed) return;
            tour->homeDesk.caption(L"Drag through the top edge.");
            note.grab(true);
            tour->wait(TourStage::ascent,1100);
            return;
        case TourStage::ascent:
            slideNote(physical,note.centerY(physical),nearTop,progress);
            if(!elapsed) return;
            tour->wait(TourStage::opening,6500);
            activate(index,tour->cell,local);
            return;
        case TourStage::opening:
        case TourStage::reopening:{
            if(!it->shown){
                if(!it->pending || elapsed) tourError(problem.empty()?L"The virtual page did not open.":problem);
                return;
            }
            if(tour->stage==TourStage::reopening){
                if(tour->source!=it->shown->source ||
                   MonitorFromWindow(note.handle(),MONITOR_DEFAULTTONULL)!=effective(*it).monitor){
                    tourError(L"The demo window moved away from its virtual page.");return;
                }
                tour->pageDesk.caption(L"Revisited. The note is still here.");
                tour->wait(TourStage::revisit,2400);
            }else{
                tour->source=it->shown->source;
                note.slide(page,tour->anchor,nearBottom);
                tour->wait(TourStage::arrival,1000);
            }
            return;
        }
        case TourStage::arrival:
            if(!it->shown){tourError(L"The virtual page closed during the crossing.");return;}
            slideNote(page,nearBottom,note.centerY(page),progress);
            if(!elapsed) return;
            if(tour->firstTrip){
                tour->pageDesk.caption(L"Keep holding. Drag down through the lower edge.");
                tour->wait(TourStage::leavePage,1200);
                return;
            }
            note.grab(false);
            tour->pageDesk.caption(L"Writing on the virtual desktop.");
            tour->wait(TourStage::writing,1100);
            return;
        case TourStage::writing:{
            const std::wstring line=L"Keep this window on the page above.";
            size_t length=static_cast<size_t>(progress*line.size());
            if(length!=tour->typed){
                tour->typed=length;
                note.writeNote(L"Display check\r\n\r\n"+line.substr(0,length));
            }
            if(elapsed) tour->wait(TourStage::workspace,1550);
            return;
        }
        case TourStage::workspace:
            if(!elapsed) return;
            tour->homeDesk.caption(L"Home again. The note stays on the page above.");
            back(index,local); // Leave the same HWND visible at its virtual coordinates.
            tour->wait(TourStage::home,2250);
            return;
        case TourStage::home:
            if(!elapsed) return;
            if(!source(tour->source)){tourError(L"The demo workspace was disconnected.");return;}
            tour->wait(TourStage::reopening,6500);
            activate(index,tour->cell,local);
            return;
        case TourStage::revisit:
            if(!elapsed) return;
            tour->pageDesk.caption(L"Starting the five-second video test.");
            tour->wait(TourStage::videoIntro,1250);
            return;
        case TourStage::videoIntro:
            if(!elapsed) return;
            if(!it->shown){tourError(L"The virtual page closed before the video test.");return;}
            startProbe(*it);
            tour->wait(TourStage::measuring,10500);
            return;
        case TourStage::measuring:
            if(tour->measurement.empty()){
                if(!probe || elapsed) tourError(problem.empty()?L"The video test did not finish.":problem);
                return;
            }
            if(!it->shown){tourError(L"The virtual page closed after the video test.");return;}
            tour->pageDesk.caption(L"Bringing the window back through the lower edge.");
            note.grab(true);
            tour->wait(TourStage::leavePage,2000);
            return;
        case TourStage::leavePage:
            slideNote(page,note.centerY(page),nearBottom,progress);
            if(!elapsed) return;
            tour->homeDesk.caption(L"Back home with the same window. Mouse only.");
            back(index,local);
            note.slide(physical,tour->anchor,nearTop);
            tour->wait(TourStage::enterHome,1050);
            return;
        case TourStage::enterHome:
            slideNote(physical,nearTop,note.centerY(physical),progress);
            if(!elapsed) return;
            note.grab(false);
            if(tour->firstTrip){
                tour->firstTrip=false;
                tour->pageDesk.caption(L"The same window enters from below.");
                tour->wait(TourStage::introduction,1400);
                return;
            }
            note.writeNote(tour->measurement);
            tour->homeDesk.caption(L"Live video test results. All panels are home.");
            tour->wait(TourStage::results,5500);
            return;
        case TourStage::results:
            if(elapsed) homes();
            return;
        }
    }catch(const std::exception& e){tourError(wide(e.what()));}
}
