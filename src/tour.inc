// Runs on the controller thread. Each timed caption follows the actual display
// transition. A page is visible only after the projector submits its first frame.
std::wstring panelReading(const Display& d){
    std::wostringstream out;
    out<<d.name<<L"    "<<d.rect.width()<<L" × "<<d.rect.height()<<L"    "
       <<std::fixed<<std::setprecision(2)<<d.hz<<L" Hz";
    return out.str();
}

void tourError(const std::wstring& reason){
    homes();
    problem=reason;
    notify(reason);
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
        // Reuse a route recorded for this panel, preferring its top edge. If all
        // outputs belong to other panels, use one of those panels and its route.
        auto assigned=[&](const Host& h){
            return std::find_if(pages.begin(),pages.end(),[&](const Page& p){return p.host==h.d.key;});
        };
        if(assigned(*host)==pages.end() && pages.size()>=virtuals.size()){
            host=std::find_if(hosts.begin(),hosts.end(),[&](const Host& h){return assigned(h)!=pages.end();});
            if(host==hosts.end()){notify(L"No virtual page is available for the demo.");return;}
        }
        tour=std::make_unique<Tour>(instance);
        tour->host=host->d.key;
        auto prior=assigned(*host);
        if(!forCell(*host,tour->cell) && prior!=pages.end()) tour->cell=prior->cell;
        std::wstring setup=std::to_wstring(hosts.size())+L" physical displays  ·  "+
            std::to_wstring(virtuals.size())+L" virtual displays";
        tour->workspace.show(host->d.rect,L"Your home desktop",
            L"Watch this window move to a virtual page. The other panels keep their desktops.",setup,0);
        tour->wait(TourStage::introduction,3500);
    }catch(const std::exception& e){tourError(wide(e.what()));}
}

void advanceTour(){
    if(!tour) return;
    try{
        if(tour->workspace.cancelled() || (tour->homeCard && tour->homeCard->cancelled())){
            homes();return;
        }
        auto it=std::find_if(hosts.begin(),hosts.end(),[](const Host& h){return h.d.key==tour->host;});
        if(it==hosts.end() || !enabled()){tourError(L"The demo display became unavailable.");return;}
        const int index=static_cast<int>(it-hosts.begin());
        const Point center{it->d.rect.width()/2,it->d.rect.height()/2};
        const bool elapsed=GetTickCount64()>=tour->deadline;
        // The first switch can change a virtual mode and rebuild the hosts vector.
        // Use only the host index/key across activate(), never the old iterator.
        switch(tour->stage){
        case TourStage::introduction:
        case TourStage::home:{
            if(!elapsed) return;
            const bool revisit=tour->stage==TourStage::home;
            if(revisit && !source(tour->source)){tourError(L"The demo workspace was disconnected.");return;}
            tour->homeCard.reset();
            place(index,{it->d.rect.left+center.x,it->d.rect.top+center.y});
            tour->wait(revisit?TourStage::reopening:TourStage::opening,6500);
            activate(index,tour->cell,center);
            return;
        }
        case TourStage::opening:
        case TourStage::reopening:{
            if(!it->shown){
                if(!it->pending || elapsed) tourError(problem.empty()?L"The virtual page did not open.":problem);
                return;
            }
            const bool revisit=tour->stage==TourStage::reopening;
            if(revisit && tour->source!=it->shown->source){tourError(L"The saved demo page changed.");return;}
            const auto& page=effective(*it);
            if(revisit){
                // The original HWND is still on its original virtual monitor.
                if(MonitorFromWindow(tour->workspace.handle(),MONITOR_DEFAULTTONULL)!=page.monitor){
                    tourError(L"The demo window moved away from its virtual page.");return;
                }
                tour->workspace.show(page.rect,L"The window is still here",
                    L"Reopening the page reveals the same window on the same Windows display.",
                    page.device+L"    Page "+location(tour->cell),3);
                tour->wait(TourStage::revisit,3500);
            }else{
                tour->source=it->shown->source;
                tour->workspace.show(page.rect,L"A workspace on its own display",
                    L"This window now lives on the virtual desktop. EdgeMonitor is showing it on the physical panel.",
                    panelReading(page),1);
                tour->wait(TourStage::workspace,4000);
            }
            return;
        }
        case TourStage::workspace:
            if(!elapsed) return;
            back(index,center); // Keep the demo window open on its virtual Windows desktop.
            tour->homeCard=std::make_unique<Showcase>(instance);
            tour->homeCard->show(it->d.rect,L"Back on the home desktop",
                L"The workspace is still open on its virtual display. The demo will revisit it in a moment.",
                panelReading(it->d),2);
            tour->wait(TourStage::home,3500);
            return;
        case TourStage::revisit:
            if(!elapsed) return;
            if(!it->shown){tourError(L"The virtual page closed during the demo.");return;}
            tour->workspace.show(effective(*it).rect,L"Measuring the live picture",
                L"The built-in five-second test draws moving color bars and measures the frames reaching this panel.",
                panelReading(it->d),4);
            tour->wait(TourStage::videoIntro,3000);
            return;
        case TourStage::videoIntro:
            if(!elapsed) return;
            if(!it->shown){tourError(L"The virtual page closed before the video test.");return;}
            tour->workspace.hide();
            startProbe(*it);
            tour->wait(TourStage::measuring,10500);
            return;
        case TourStage::measuring:
            if(tour->measurement.empty()){
                if(!probe || elapsed) tourError(problem.empty()?L"The video test did not finish.":problem);
                return;
            }
            back(index,center);
            tour->workspace.show(it->d.rect,L"Video test results",
                L"The panel is home. These readings came from the virtual page you just saw.",
                tour->measurement,5);
            tour->wait(TourStage::results,7500);
            return;
        case TourStage::results:
            if(elapsed) homes();
            return;
        }
    }catch(const std::exception& e){tourError(wide(e.what()));}
}
