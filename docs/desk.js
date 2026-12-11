"use strict";
(() => {
  const canvas = document.querySelector("#desk-drawing");
  const ctx = canvas.getContext("2d");
  const panel = canvas.closest(".desk");
  const reduced = matchMedia("(prefers-reduced-motion: reduce)");
  const pause = document.querySelector("#tour-pause");
  const title = document.querySelector("#stage-title");
  const copy = document.querySelector("#stage-copy");

  const pages = {
    home: { name: "Home", accent: "#c6cbea", bg: "#353b54", dark: "#252b42" },
    left: { name: "Mixer", accent: "#8be0d0", bg: "#285850", dark: "#153a36" },
    top: { name: "Notes", accent: "#c2b5ff", bg: "#554882", dark: "#353058" },
    right: { name: "Palette", accent: "#ffbd90", bg: "#804f40", dark: "#513429" }
  };
  const chapters = [
    [0, "Start at home", "One physical screen, three virtual pages."],
    [2, "Push left", "Mixer fills the physical screen. Follow the two matching pointers."],
    [7, "Push right", "Back through home, then into the orange Palette page."],
    [13, "Drag the note up", "Watch the title bar cross the top edge with the pointer."],
    [20, "Return home", "The note stays open on the purple Notes page."],
    [23.5, "Revisit the note", "The same window is waiting where you left it."]
  ];
  const duration = 29;
  const clamp = n => Math.max(0, Math.min(1, n));
  const ease = n => { n = clamp(n); return n*n*(3-2*n); };
  function path(t, points) {
    let [last, x, y] = points[0];
    for (const [at, tx, ty] of points.slice(1)) {
      if (t <= at) { const p = ease((t-last)/(at-last)); return [x+(tx-x)*p,y+(ty-y)*p]; }
      [last,x,y] = [at,tx,ty];
    }
    return [x,y];
  }
  // A switch wraps the logical cursor to the entering edge of the new desktop.
  // The same normalized position draws both pointers, including while dragging.
  const routes = [
    [0, "home", [[0,.60,.64],[2,.52,.50],[3.3,.01,.48],[3.65,.01,.48]]],
    [3.65, "left", [[3.65,.99,.48],[4.8,.44,.56],[5.8,.36,.68],[6.65,.99,.50]]],
    [6.65, "home", [[6.65,.01,.50],[7.5,.50,.49],[8.8,.99,.46],[9.1,.99,.46]]],
    [9.1, "right", [[9.1,.01,.46],[10.1,.44,.47],[10.9,.74,.66],[12.1,.01,.48]]],
    [12.1, "home", [[12.1,.99,.48],[13.6,.47,.46],[14.35,.47,.46],[16.2,.52,.01],[16.5,.52,.01]]],
    [16.5, "top", [[16.5,.52,.99],[18.15,.49,.50],[18.6,.49,.50],[19.65,.77,.70],[20,.77,.70]]],
    [20, "home", [[20,.64,.62],[21.5,.60,.56],[23.5,.50,.42],[24.5,.49,.01],[24.8,.49,.01]]],
    [24.8, "top", [[24.8,.49,.99],[26.4,.53,.63],[27.8,.60,.64]]],
    [28.3, "home", [[28.3,.60,.64]]]
  ];
  function state(t) {
    const [_,page,points] = routes.findLast(r => r[0]<=t);
    const pointer = path(t,points), held = t>=14.35 && t<18.6;
    const notePage = t<16.5?"home":"top";
    const note = held ? [pointer[0]-.21,pointer[1]-.04] :
      notePage==="home"?[.26,.42]:[.28,.46];
    return {page,pointer,held,notePage,note,t};
  }

  const W=720, H=437;
  const slots = {
    left:[24,158,181,101],top:[274,27,172,97],right:[515,158,181,101],
    main:[247,146,226,127]
  };
  function rect(x,y,w,h,fill){ctx.fillStyle=fill;ctx.fillRect(x,y,w,h);}
  function line(x,y,xx,yy,color,width=1,dash=[]){
    ctx.beginPath();ctx.setLineDash(dash);ctx.moveTo(x,y);ctx.lineTo(xx,yy);
    ctx.lineWidth=width;ctx.strokeStyle=color;ctx.stroke();ctx.setLineDash([]);
  }
  let small=false;
  function label(t,x,y,color,size=13,align="center"){
    ctx.fillStyle=color;ctx.textAlign=align;ctx.textBaseline="middle";
    ctx.font="550 "+(small?size*1.55:size)+"px Consolas, monospace";ctx.fillText(t,x,y);
  }
  // Render the four desktop artworks once. A physical screen copies precisely
  // the same artwork as its selected page, including its app and wallpaper.
  const wallpapers = new Map();
  function artwork(key) {
    if(wallpapers.has(key)) return wallpapers.get(key);
    const c=document.createElement("canvas");c.width=400;c.height=224;
    const g=c.getContext("2d"), p=pages[key];g.scale(2,2);
    g.fillStyle=p.dark;g.fillRect(0,0,200,112);
    const grad=g.createLinearGradient(0,0,194,112);
    grad.addColorStop(0,p.bg);grad.addColorStop(1,p.dark);g.fillStyle=grad;g.fillRect(0,0,200,112);
    g.strokeStyle=p.accent;g.globalAlpha=.28;g.lineWidth=.65;
    for(let j=-10;j<35;j++){
      g.beginPath();for(let x=0;x<=202;x+=3){let y=j*4+17*Math.sin(x/50+j*.045)+8*Math.sin(x/22-j*.05);if(!x)g.moveTo(x,y);else g.lineTo(x,y);}g.stroke();
    }
    g.globalAlpha=1;
    if(key!=="home"){
      g.fillStyle=p.dark;g.fillRect(30,21,139,73);
      g.strokeStyle=p.accent;g.lineWidth=.8;g.strokeRect(30.5,21.5,138,72);
      g.fillStyle=p.accent;g.font="bold 13px Segoe UI";g.textAlign="left";g.fillText(p.name,39,38);
      if(key==="left"){
        for(let i=0;i<25;i++){let h=8+Math.abs(Math.sin(i*.67)*Math.cos(i*.15))*31;
          g.fillRect(40+i*4.65,65-h/2,2.8,h);}
      }else if(key==="right"){
        ["#f1b380","#e79379","#c76f79","#996d84","#746782"].forEach((color,i)=>{
          g.fillStyle=color;g.fillRect(40+i*24,48,22,29);});
      }else{
        for(let i=0;i<3;i++){g.fillStyle=i===0?"#c2b5ff":"#9188ae";g.fillRect(41,49+i*12,5,5);g.fillRect(53,50+i*12,76-i*12,2);}
      }
    }
    wallpapers.set(key,c);return c;
  }
  function cursor(x,y,k,held) {
    ctx.save();ctx.translate(x,y);ctx.scale(k,k);
    if(held){ctx.beginPath();ctx.arc(0,0,10,0,2*Math.PI);ctx.fillStyle="#ffffff48";ctx.fill();}
    ctx.beginPath();ctx.moveTo(0,0);for(const [a,b] of [[2,19],[7,14],[11,22],[15,20],[11,12],[18,11]])ctx.lineTo(a,b);
    ctx.closePath();ctx.fillStyle="#fff";ctx.fill();ctx.strokeStyle="#171926";ctx.lineWidth=1.4;ctx.stroke();ctx.restore();
  }
  function desktop(box,key,s,showCursor,showNote=true) {
    const [x,y,w,h]=box;
    ctx.save();ctx.beginPath();ctx.rect(x,y,w,h);ctx.clip();
    ctx.drawImage(artwork(key),x,y,w,h);
    if(showNote && key===s.notePage){
      const nx=x+s.note[0]*w,ny=y+s.note[1]*h,nw=w*.55,nh=h*.43;
      rect(nx+1,ny+2,nw,nh,"#15162580");rect(nx,ny,nw,nh,"#f4eedf");
      rect(nx,ny,nw,nh*.29,"#dad1bc");rect(nx+nw*.07,ny+nh*.10,nw*.25,nh*.05,"#736552");
      ctx.fillStyle="#403d36";ctx.textAlign="left";ctx.textBaseline="middle";ctx.font="650 "+Math.max(6,w*.053)+"px Segoe UI";
      ctx.fillText("Field note",nx+nw*.08,ny+nh*.53);
      rect(nx+nw*.08,ny+nh*.76,nw*.60,Math.max(1,h*.013),"#b5aa90");
    }
    if(showCursor)cursor(x+s.pointer[0]*w,y+s.pointer[1]*h,Math.max(.36,w/191),s.held);
    ctx.restore();
  }
  function physical(box,key,s,active,showNote=true) {
    const [x,y,w,h]=box;
    rect(x+w*.46,y+h,w*.08,9,"#717787");rect(x+w*.34,y+h+8,w*.32,3,"#9499a7");
    rect(x-4,y-4,w+8,h+8,"#a3a7b3");rect(x-2,y-2,w+4,h+4,"#13151d");
    desktop(box,key,s,active,showNote);
  }
  function virtual(key,s) {
    const box=slots[key], [x,y,w,h]=box,p=pages[key],active=s.page===key;
    ctx.strokeStyle=active?p.accent:"#858796";ctx.lineWidth=active?2.5:1.3;ctx.setLineDash([5,4]);
    ctx.strokeRect(x-4,y-4,w+8,h+8);ctx.setLineDash([]);
    desktop(box,key,s,active);
    label("Virtual · "+p.name,x+w/2,key==="top"?y-13:y+h+17,active?"#fff":p.accent,13);
  }
  function draw(t) {
    const bounds=canvas.getBoundingClientRect(),ratio=Math.min(devicePixelRatio||1,2);
    small=bounds.width<460;
    const width=Math.round(bounds.width*ratio),height=Math.round(width*H/W);
    if(canvas.width!==width || canvas.height!==height){canvas.width=width;canvas.height=height;}
    ctx.setTransform(width/W,0,0,height/H,0,0);
    const s=state(t);
    rect(0,0,W,H,"#1a1c26");
    for(let i=0;i<W;i+=24)line(i,0,i,303,"#242630",.6);
    for(let j=0;j<303;j+=24)line(0,j,W,j,"#242630",.6);
    const source=pages[s.page].accent;
    line(207,209,243,209,s.page==="left"?source:"#626779",1.5,[3,4]);
    line(477,209,511,209,s.page==="right"?source:"#626779",1.5,[3,4]);
    line(360,128,360,141,s.page==="top"?source:"#626779",1.5,[3,4]);
    virtual("left",s);virtual("right",s);virtual("top",s);
    physical(slots.main,s.page,s,true);
    label("Physical · "+pages[s.page].name,360,300,"#eff0fa",15);
    line(0,318,W,318,"#414452");
    label("Three-monitor desk",20,348,"#edeefa",15,"left");
    label(s.page==="left"?"Left shows Mixer":s.page==="right"?"Right shows Palette":s.page==="top"?"Center shows Notes":"All panels home",20,374,"#b6bbce",13,"left");
    const mini=[[266,347,126,71],[403,347,126,71],[541,334,48,85]];
    // On a three-panel desk the outside left/right edge belongs to the outer
    // physical panel. The top edge and the carried note belong to the center.
    let host=s.page==="left"?0:s.page==="right"?2:1;
    let miniPointer=s.pointer;
    if(s.page==="home" && t<13.6){
      // Travel across the real shared borders before reaching an exposed edge.
      let x;
      if(t<3.65) x=path(t,[[0,1.60,.5],[2,1.52,.5],[3.3,.01,.5]])[0];
      else if(t<9.1) x=path(t,[[6.65,.01,.5],[7.5,1.50,.5],[8.8,2.99,.5]])[0];
      else x=path(t,[[12.1,2.99,.5],[13.6,1.47,.5]])[0];
      host=Math.min(2,Math.floor(x));miniPointer=[x-host,s.pointer[1]];
    }
    mini.forEach((box,i)=>physical(box,i===host?s.page:"home",{...s,pointer:miniPointer},i===host,i===1));
    panel.dataset.page=s.page;
    panel.dataset.drag=s.held?"held":"released";
  }

  let t=0, playing=!reduced.matches, frame=0,last=0,inView=true,chapter=-1;
  const scrub=document.querySelector("#tour-time");
  function paint(){
    const idx=chapters.findLastIndex(x=>x[0]<=t);
    if(chapter!==idx){
      chapter=idx;title.textContent=chapters[idx][1];copy.textContent=chapters[idx][2];
      canvas.setAttribute("aria-label",title.textContent+". "+copy.textContent);
    }
    draw(t);scrub.value=String(t);scrub.setAttribute("aria-valuetext",chapters[idx][1]);
    pause.textContent=playing?"Pause":"Play";
    pause.setAttribute("aria-label",playing?"Pause desk animation":"Play desk animation");
  }
  function tick(now){
    if(last)t=(t+Math.min((now-last)/1000,.12))%duration;
    last=now;paint();frame=requestAnimationFrame(tick);
  }
  function schedule(){
    cancelAnimationFrame(frame);last=0;paint();
    if(playing && inView && !document.hidden)frame=requestAnimationFrame(tick);
  }
  pause.onclick=()=>{playing=!playing;schedule();};
  scrub.oninput=()=>{t=Number(scrub.value);playing=false;schedule();};
  document.querySelector("#tour-next").onclick=()=>{
    t=chapters[(chapter+1)%chapters.length][0];playing=false;
    // Jump to a settled representative frame when stepping through the tour.
    t=[.5,5,10.5,17.5,21,26][chapters.findLastIndex(x=>x[0]<=t)];schedule();
  };
  reduced.addEventListener("change",()=>{playing=!reduced.matches;schedule();});
  document.addEventListener("visibilitychange",schedule);
  new ResizeObserver(()=>paint()).observe(canvas.parentElement);
  new IntersectionObserver(([entry])=>{inView=entry.isIntersecting;schedule();}).observe(panel);
  schedule();
})();