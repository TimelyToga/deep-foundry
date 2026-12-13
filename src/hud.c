#include "app.h"
#include <inttypes.h>

const char *tool_name(int t){
    static const char *names[]={"Excavate","Spray","Build","Dismantle","Scan","Heat","Cool","Push","Copy area","Paste"};
    return names[bound(t,0,COUNT(names)-1)];
}
void tool_icon(Canvas *c,int tool,int x,int y,int size,Color color){
    int s=max_i(1,size/16),r=8*s;
    x+=(size-16*s)/2;y+=(size-16*s)/2;
    switch(tool){
    case DRILL:
        for(int i=0;i<7;i++){
            box(c,x+(2+i)*s,y+(13-i)*s,(2+i/3)*s,s,i%2?0x6e8ca1:0xc0e3e9);
            if(i<5)box(c,x+(2+i)*s,y+(12-i)*s,2*s,s,0x7897a2);
        }
        for(int i=0;i<5;i++){
            box(c,x+(5+i)*s,y+(5-i)*s,5*s,4*s,i<3?GOLD:0xe38a51);
            box(c,x+(8+i)*s,y+(6-i)*s,3*s,3*s,i<3?0x995746:0x674455);
        }
        box(c,x+8*s,y+4*s,s*4,s,CYAN);box(c,x+3*s,y+5*s,2*s,2*s,GOLD);
        break;
    case SCAN:
        ring(c,x+r,y+r,r*3/4,color);ring(c,x+r,y+r,r/2,mix(UI_EDGE,color,100));
        for(int i=0;i<4;i++)line(c,x+r+dx[i]*r,y+r+dy[i]*r,x+r+dx[i]*r/2,y+r+dy[i]*r/2,color);
        disk(c,x+r,y+r,s,color);break;
    case REMOVE:
        for(int i=-s;i<=s;i++){
            line(c,x+3*s+i,y+3*s,x+13*s+i,y+13*s,RED);line(c,x+3*s+i,y+13*s,x+13*s+i,y+3*s,RED);
        }break;
    case HEAT:icon(c,M_FIRE,x,y,size);break;
    case CHILL:icon(c,M_ICE,x,y,size);break;
    case WIND:
        for(int j=0;j<3;j++){
            int oy=y+(5+3*j)*s,ox=x+(j==1?3:1)*s;
            box(c,ox,oy,9*s,s,CYAN);ring(c,ox+9*s,oy-2*s,2*s,CYAN);
        }break;
    case SELECT:case PASTE:
        border(c,x+2*s,y+2*s,10*s,10*s,MUTED);box(c,x+5*s,y+5*s,10*s,10*s,UI_SHEET);
        border(c,x+5*s,y+5*s,10*s,10*s,CYAN);
        if(tool==PASTE){box(c,x+7*s,y+10*s,6*s,s,CYAN);box(c,x+10*s,y+7*s,s,6*s,CYAN);}
        break;
    default:disk(c,x+r,y+r,r-2,color);break;
    }
}
static void pane(App *a,Rect r){
    if(over(a,r))a->in.ui=true;
    shade(&a->screen,r.x+3,r.y+4,r.w,r.h,0x030a15,94);
    panel_box(&a->screen,r,0x101c2b,0x526379);
}
static void mark_target(App *a,Point p){
    if(p.x>=LIMIT||p.y>=LIMIT||a->tool!=DRILL||a->g->s.p.sandbox)return;
    Canvas *c=&a->screen;
    if(fabs(p.x-a->cam.x)>c->w||fabs(p.y-a->cam.y)>c->h)return;
    int x=sx(a,p.x),y=sy(a,p.y),r=bound(a->cam.zoom*5,14,34);
    if(x<20||x>c->w-20||y<50||y>c->h-90)return;
    int wait=a->prefs.reduced?0:(int)(sin(a->time*3)*2.1);
    r+=wait;
    for(int i=-1;i<=1;i+=2)for(int j=-1;j<=1;j+=2){
        box(c,x+i*r-(i>0?7:0)-1,y+j*r-1,11,4,UI_BG);
        box(c,x+i*r-1,y+j*r-(j>0?7:0)-1,4,11,UI_BG);
        box(c,x+i*r-(i>0?7:0),y+j*r,9,2,GOLD);
        box(c,x+i*r,y+j*r-(j>0?7:0),2,9,GOLD);
    }
    y-=r+11;
    for(int i=0;i<6;i++)box(c,x+i-5,y+i,11-i*2,1,GOLD);
}
static void health(App *a){
    Game *g=a->g;Canvas *c=&a->screen;Robot *b=&g->s.bot;
    Rect r={16,16,235,80};pane(a,r);
    int x=r.x+13,y=r.y+9;
    Color accent=b->hp>30?GREEN:RED;
    text(c,x,y,BOLD,15,accent,"HULL");bar(c,(Rect){x+47,y+5,105,7},b->hp/100,accent);
    textf(c,x+163,y-1,MONO,15,WHITE,"%3d%%",(int)ceil(b->hp));
    text(c,x,y+21,BOLD,15,CYAN,"JET");bar(c,(Rect){x+47,y+26,105,7},b->jet/100,CYAN);
    textf(c,x+163,y+20,MONO,15,WHITE,"%3d%%",(int)ceil(b->jet));
    if(unlocked(g,T_SHIELDS))bar(c,(Rect){x+47,y+13,105,2},b->shield/100,BLUE);
    char line1[96];
    snprintf(line1,sizeof(line1),"%s   /   %lld m",b->y>125?strata[layer((Pos)b->y)]:biomes[biome(g->w.seed,(Pos)b->x)],(long long)b->y);
    fit(c,x,y+43,209,BOLD,15,MUTED,line1);
    if(click(a,r))open_panel(a,SURVEY);
    if(over(a,r))tip(a,"M   Survey","Robot at %lld, %lld. Hold W or Space for thrust. Land to recharge.",(long long)b->x,(long long)b->y);
}
static void guide(App *a){
    Canvas *c=&a->screen;Game *g=a->g;
    char line1[128],line2[248];Point target={LIMIT,LIMIT};
    guide_hint(a,line1,sizeof(line1),line2,sizeof(line2),&target);
    int w=bound(c->w/4,302,370),h=min_i(60,wrap(NULL,0,0,w-28,REG,16,MUTED,line2));
    Rect r={c->w-w-16,16,w,66+h};
    if(!a->prefs.tips)r.h=58;
    pane(a,r);
    int x=r.x+14,y=r.y+9;
    textf(c,x,y,BOLD,15,GOLD,"HUB  %02d    /    %s",rank_of(g)+1,ages[rank_of(g)]);
    right_text(c,r.x+w-14,y,MONO,14,MUTED,"G");
    fit(c,x,y+18,w-24,BOLD,21,WHITE,line1);
    if(a->prefs.tips){
        Rect old=c->clip;clip(c,(Rect){x,y+45,w-28,h});
        wrap(c,x,y+44,w-28,REG,16,MUTED,line2);clip(c,old);
        mark_target(a,target);
    }
    if(over(a,r))border(c,r.x,r.y,r.w,r.h,GOLD);
    if(click(a,r))open_panel(a,GUIDE);
}
static void tools(App *a){
    Canvas *c=&a->screen;int size=c->w>=1290?55:48;
    int w=size*10+16,y=c->h-size-20,x=(c->w-w)/2;
    pane(a,(Rect){x,y,w,size+9});
    for(int i=0;i<POINTS;i++){
        Shortcut s=a->bar[i];bool active=a->hotkey==i;
        Rect r={x+8+i*size,y+6,size-3,size-3};
        bool lock=s.tool==BUILD&&!unlocked(a->g,machines[s.id].tech);
        if(active||over(a,r)){
            box(c,r.x,r.y,r.w,r.h,active?0x44372d:0x283c51);
            border(c,r.x,r.y,r.w,r.h,active?GOLD:BLUE);
        }else box(c,r.x,r.y,r.w,r.h,0x1c2d40);
        int n=size-20,ix=r.x+(r.w-n)/2+1,iy=r.y+(r.h-n)/2+1;
        if(s.tool==PAINT)icon(c,s.id,ix,iy,n);
        else if(s.tool==BUILD)machine_art(c,s.id,ix,iy,n,active?a->dir:0,0,0,false,0);
        else tool_icon(c,s.tool,ix,iy,n,CYAN);
        if(lock)shade(c,r.x,r.y,r.w,r.h,UI_DARK,142);
        textf(c,r.x+4,r.y+1,BOLD,13,active?GOLD:MUTED,"%d",(i+1)%10);
        if(s.tool==PAINT&&!a->g->s.p.sandbox){
            char amount[16];count_text(amount,sizeof(amount),inventory(a->g,s.id));
            int width_=width(BOLD,13,amount);shade(c,r.x+r.w-width_-6,r.y+r.h-15,width_+4,14,UI_DARK,180);
            right_text(c,r.x+r.w-4,r.y+r.h-15,BOLD,13,WHITE,amount);
        }
        if(over(a,r)){
            const char *name=s.tool==BUILD?machines[s.id].name:s.tool==PAINT?name_of(s.id):tool_name(s.tool);
            if(lock)tip(a,name,"Research %s to unlock.",techs[machines[s.id].tech].name);
            else tip(a,name,"%s",s.tool==BUILD?machines[s.id].help:s.tool==PAINT?behavior(s.id):"Select this tool.");
        }
        if(click(a,r))select_tool(a,s.tool,s.id);
    }
    if(a->tool==BUILD||a->tool==PAINT||a->tool==SELECT||a->tool==PASTE){
        char label_[160];
        const char *t=a->tool==BUILD?machines[a->kind].name:a->tool==PAINT?name_of(a->material):tool_name(a->tool);
        if(a->tool==PAINT)snprintf(label_,sizeof(label_),"%s     /     %d px",t,2*a->radius+1);
        else snprintf(label_,sizeof(label_),"%s     /     %s",t,a->tool==SELECT?"Drag to copy":"R  rotate");
        int ww=width(BOLD,16,label_)+30,xx=(c->w-ww)/2;
        shade(c,xx,y-31,ww,27,UI_BG,221);center(c,(Rect){xx,y-31,ww,27},BOLD,16,GOLD,label_);
    }
    int bw=min_i((x-35)/3,114);
    const char *titles[]={"E  Pack","C  Craft","B  Build","T  Tech","M  Map","N  Fleet"};
    Panel links[]={PACK,FABRICATE,CONSTRUCT,RESEARCH,SURVEY,FLEET};
    if(a->g->s.p.sandbox){titles[0]="X  Matter";links[0]=PALETTE;titles[3]="L  Plans";links[3]=SCHEMATICS;}
    for(int i=0;i<6;i++){
        Rect r={(i<3?x-bw*3-8:x+w+11)+(i%3)*bw,y+(size-38)/2+4,bw-5,38};
        if(button(a,r,titles[i],i==2?GOLD:WHITE,false))open_panel(a,links[i]);
    }
}
static void clock_controls(App *a){
    Canvas *c=&a->screen;int x=c->w/2-106;
    pane(a,(Rect){x,15,212,37});
    if(button(a,(Rect){x+4,19,50,29},a->paused?"Play":"Pause",GOLD,a->paused))a->paused=!a->paused;
    static const char *rates[]={"1/4x","1x","2x","4x"};
    Rect r={x+58,19,42,29};
    if(button(a,r,rates[a->speed],CYAN,a->speed!=1))a->speed=(a->speed+1)%4;
    if(over(a,r))tip(a,"Simulation rate","Use - and + to change speed. Period advances one tick when paused.");
    if(button(a,(Rect){x+104,19,44,29},"F1",MUTED,false))open_panel(a,HELP);
    if(button(a,(Rect){x+152,19,56,29},"Menu",WHITE,false))push_page(a,PAUSE);
}
static void sandbox(App *a){
    Canvas *c=&a->screen;World *w=&a->g->w;
    Rect r={14,14,clamp(c->w/3-20,328,430),a->lab>=0?117:77};
    if(a->lab>=0&&a->lab<8)r.h=82+wrap(NULL,0,0,r.w-28,REG,16,WHITE,lab_hints[a->lab]);
    pane(a,r);
    const char *title=a->lab<0?"Sandbox":a->lab<8?lab_names[a->lab]:a->lab==8?"Copper line":"Solar mine";
    text(c,r.x+12,r.y+6,BOLD,21,WHITE,title);
    if(a->lab>=0&&button(a,(Rect){r.x+r.w-76,r.y+6,66,25},"Restart",GOLD,false))restart_lab(a);
    if(a->lab>=0){
        const char *s=a->lab<8?lab_hints[a->lab]:a->lab==8?"Follow the copper from the crusher to the wire drawbench. Click a station with the drill selected.":"Sixteen bores feed two wire lines. Open Fleet to track ore, power and stalled machines.";
        wrap(c,r.x+12,r.y+33,r.w-28,REG,16,MUTED,s);
    }
    int y=r.y+r.h-36;
    const char *gravity[]={"Gravity up","Zero G","Gravity down","Heavy G"};
    if(button(a,(Rect){r.x+9,y,112,28},gravity[bound(w->gravity+1,0,3)],CYAN,false)){
        w->gravity=w->gravity==2?-1:w->gravity+1;
        for(Chunk *ch=w->head;ch;ch=ch->next)ch->pending=UINT64_MAX;
    }
    if(button(a,(Rect){r.x+126,y,94,28},"Palette",GOLD,false))open_panel(a,PALETTE);
    if(button(a,(Rect){r.x+225,y,r.w-234,28},"Experiments",WHITE,false))push_page(a,EXPERIMENTS);
    int b=34,xx=c->w-239;
    pane(a,(Rect){xx,14,224,84});
    int list[]={PAINT,DRILL,HEAT,CHILL,WIND,SCAN};
    for(int i=0;i<6;i++){
        Rect q={xx+8+i*35,20,b-1,b-1};int t=list[i];
        bool selected=a->tool==(Tool)t;
        if(selected||over(a,q))border(c,q.x,q.y,q.w,q.h,selected?GOLD:MUTED);
        if(t==PAINT)icon(c,a->material,q.x+4,q.y+4,24);
        else tool_icon(c,t,q.x+5,q.y+5,24,CYAN);
        if(over(a,q))tip(a,tool_name(t),"%s",t==DRILL?"Erase matter or open a station":"Choose this brush. Hold right to erase.");
        if(click(a,q))select_tool(a,t,t==PAINT?a->material:0);
    }
    const char *shapes[]={"Dot","Line","Box","Rim","Fill"};
    int shape=tab_buttons(a,(Rect){xx+7,59,211,31},shapes,5,a->shape);
    if(shape!=a->shape){a->shape=shape;a->dragging=false;}
}
static void runner(App *a){
    Canvas *c=&a->screen;Game *g=a->g;
    int x=16,y=c->h-129;
    if(!a->in.ui&&a->in.mx>=0&&a->in.my>=0){
        Cell v=read_cell(&g->w,a->wx,a->wy);Building *b=building_at(g,a->wx,a->wy);
        char s[128]={0};Color co=WHITE;
        if(b){
            snprintf(s,sizeof(s),"%s   /   %s",machines[b->kind].name,b->ghost?"Plan":status_name[b->status]);
            co=b->status==WORKING?CYAN:b->status>1?GOLD:WHITE;
        }else if(v.id){
            int held=inventory(g,mined(v.id));
            if(a->overlay==ELECTRIC)snprintf(s,sizeof(s),"%s    /    %s",mat[v.id].name,has(v.id,WIRE)?v.aux?"Charged":"Conductive":"Insulating");
            else if(!g->s.p.sandbox&&!diggable(v.id,rank_of(g)))snprintf(s,sizeof(s),"%s   /   Drill grade %d needed",mat[v.id].name,mat[v.id].hardness);
            else if(g->s.p.sandbox)snprintf(s,sizeof(s),"%s    /    %s    /    %d C",mat[v.id].name,states[mat[v.id].state],v.t);
            else if(has(v.id,VEIN)&&unlocked(g,T_CELLS)&&a->tool==DRILL)
                snprintf(s,sizeof(s),"%s   /   %d held   /   Shift boost %d",name_of(v.id),held,g->s.p.drill_charge);
            else snprintf(s,sizeof(s),"%s   /   %d C   /   %d held",mat[v.id].name,v.t,held);
        }
        if(*s){
            int w=min_i(width(BOLD,17,s)+46,338);
            shade(c,x,y,w,33,UI_DARK,230);
            if(b)machine_art(c,b->kind,x+7,y+6,20,b->dir,b->level,0,false,0);
            else icon(c,v.id,x+7,y+6,20);
            fit(c,x+34,y+7,w-42,BOLD,17,co,s);
        }
    }
    for(int i=0;i<3;i++)if(g->log[i].ticks){
        Log *e=&g->log[i];int yy=y-34*(i+1);
        int w=min_i(372,width(BOLD,16,e->text)+25);
        shade(c,x,yy,w,30,UI_DARK,201);fit(c,x+10,yy+6,w-19,BOLD,16,e->color,e->text);
    }
    int yy=c->h-135;
    Progress *p=&g->s.p;
    if(p->research){
        Rect r={c->w-282,yy,266,41};pane(a,r);
        fit(c,r.x+9,r.y+6,245,BOLD,17,BLUE,techs[p->research].name);
        bar(c,(Rect){r.x+9,r.y+29,248,4},1.f-(float)p->research_left/max_i(1,research_cost(g,p->research)),BLUE);
        if(click(a,r))pick_tech(a,p->research);yy-=47;
    }
    if(g->s.job_count){
        Job *j=&g->s.jobs[0];
        if(j->recipe>=0&&j->recipe<recipe_count){
            Rect r={c->w-282,yy,266,41};pane(a,r);
            Id id=recipes[j->recipe].out.id;
            icon(c,id,r.x+7,yy+8,24);
            fit(c,r.x+40,yy+10,157,BOLD,17,CYAN,name_of(id));
            textf(c,r.x+203,yy+10,BOLD,16,MUTED,"%d jobs",g->s.job_count);
            if(click(a,r))open_panel(a,FABRICATE);
            yy-=47;
        }
    }
    if(a->notify>0){right_text(c,c->w-22,yy+6,BOLD,17,CYAN,"World saved");yy-=26;}
    if(a->prefs.fps){
        char fps[128];
        snprintf(fps,sizeof(fps),"%.0f fps    %.1f ms   /   %d active   %d pages",a->fps,a->ms,g->w.active_cells,g->w.resident);
        int w=width(MONO,14,fps)+20;
        shade(c,c->w-16-w,yy,w,29,UI_DARK,216);
        right_text(c,c->w-26,yy+7,MONO,14,WHITE,fps);
    }
    if(a->transition>0){
        int w=436;Rect r={(c->w-w)/2,71,w,65};pane(a,r);
        center(c,(Rect){r.x,r.y+4,w,22},MONO,15,GOLD,"H U B   R E S T O R E D");
        center(c,(Rect){r.x,r.y+21,w,38},BOLD,28,WHITE,ages[p->tier]);
    }
}
void hud(App *a){
    Canvas *c=&a->screen;
    if(a->g->s.p.sandbox)sandbox(a);else{relay_hud(a);health(a);guide(a);}
    clock_controls(a);
    tools(a);
    runner(a);
    int y=58;
    if(a->overlay||(a->cam.detached&&!a->g->s.p.sandbox)||a->paused){
        const char *vis[]={"Normal","Temperature","Charge","Ore survey","Chunk grid"};
        const char *s=a->paused?"Paused   /   P to play":a->overlay?vis[a->overlay]:"Remote view   /   Esc to return";
        int w=width(BOLD,16,s)+32;
        shade(c,(c->w-w)/2,y,w,29,UI_BG,213);
        center(c,(Rect){(c->w-w)/2,y,w,29},BOLD,16,GOLD,s);
    }
    if(!a->g->s.p.sandbox && a->g->s.p.elapsed<460&&a->prefs.tips&&!a->g->s.p.harvested[M_CLAY]){
        Rect r={c->w/2-221,c->h-126,442,32};
        shade(c,r.x,r.y,r.w,r.h,UI_BG,200);
        center(c,r,BOLD,16,WHITE,"A D   walk      /      Space   fly      /      Hold left mouse   dig");
    }
}
static void help(App *a,Rect r){
    Canvas *c=&a->screen;
    const char *labels[]={"Robot & camera","Build & automate","Tools & time"};
    static const char *keys[][9]={
        {"A   D","W   Space","S","Left mouse","Right mouse","Middle drag","Wheel","Home","M"},
        {"B","R","Q","Shift + drag","Backspace","Ctrl + C   /   V","Ctrl + Z   /   Y","L","Alt"},
        {"[    ]","F","X","Tab","P   /   .","-    +","F5   /   F9","F2   /   F3","F11"}
    };
    static const char *meaning[][9]={
        {"Walk or pan","Thrust or rise","Descend","Use tool or open station","Spray or erase","Pan camera","Zoom","Recall to Hub","Find ores and mark sites"},
        {"Choose machine","Rotate","Copy under pointer","Lock belt direction","Dismantle tool","Copy or stamp an area","Undo or redo","Blueprint archive","Show directions and recipes"},
        {"Change brush size","Inspect material","Materials","Cycle overlays","Pause or step","Game speed","Save or load","Hide UI or show performance","Fullscreen"}
    };
    int w=(r.w-32)/3;
    for(int col=0;col<3;col++){
        int x=r.x+col*(w+16);
        text(c,x,r.y,BOLD,22,GOLD,labels[col]);
        for(int j=0;j<9;j++){
            int y=r.y+41+j*38;
            box(c,x,y,w,1,UI_EDGE);
            fit(c,x,y+9,103,BOLD,16,CYAN,keys[col][j]);
            fit(c,x+106,y+9,w-108,REG,17,WHITE,meaning[col][j]);
        }
    }
    int y=r.y+405;
    wrap(c,r.x,y,r.w,REG,18,MUTED,a->g->s.p.sandbox?
        "X opens the matter library. Select a material, then assign it to a numbered slot. Draw a one-pixel membrane to filter liquids. Press P to freeze motion while you build.":
        "G tracks your Hub repair. J opens automatic stock orders and factory projects. With Charge storage, hold Shift while mining to spend a cell pack for 128 extra ore cuts. O opens the orbital shipyard.");
    if(r.h>526&&button(a,(Rect){r.x,r.y+r.h-45,223,42},"Settings & key bindings",CYAN,false)){
        open_panel(a,CLOSED);push_page(a,SETTINGS);
    }
}
void panels(App *a){
    Canvas *c=&a->screen;
    const char *names[]={"","Pack","Fabrication","Construction","Matter lab","Research","Field guide","Station","Survey","Controls","Fleet","Blueprints","Orbital link","Dispatch"};
    if(a->panel<=CLOSED||a->panel>DISPATCHER){open_panel(a,CLOSED);return;}
    Panel panel=a->panel;
    int w=bound(c->w-92,984,1184),h=bound(c->h-80,616,812);
    int x=(c->w-w)/2,y=(c->h-h)/2;
    Rect r={x,y,w,h};
    a->in.ui=true;shade(c,0,0,c->w,c->h,0x040b15,148);
    panel_box(c,r,UI_BG,0x526579);
    box(c,x+2,y+2,w-4,53,UI_SHEET);
    box(c,x+22,y+16,4,24,GOLD);
    text(c,x+38,y+10,BOLD,28,WHITE,names[panel]);
    const char *nav[]={"E  Pack","C  Craft","B  Build","T  Tech","G  Guide","M  Map","N  Fleet","L  Plans","J  Dispatch","O  Orbit"};
    Panel links[]={PACK,FABRICATE,CONSTRUCT,RESEARCH,GUIDE,SURVEY,FLEET,SCHEMATICS,DISPATCHER,ORBIT};
    if(a->g->s.p.sandbox){nav[4]="X  Matter";links[4]=PALETTE;}
    int nw=(w-290)/COUNT(nav);
    for(int i=0;i<COUNT(nav);i++){
        if(button(a,(Rect){x+214+i*nw,y+12,nw-4,31},nav[i],CYAN,panel==links[i])){
            open_panel(a,links[i]);return;
        }
    }
    if(button(a,(Rect){x+w-57,y+12,43,31},"Esc",MUTED,false) || (a->in.lc&&!over(a,r)&&!a->in.consumed)){
        open_panel(a,CLOSED);return;
    }
    Rect area={x+22,y+74,w-44,h-119};
    switch(panel){
    case PACK:case PALETTE:case FABRICATE:case CONSTRUCT:industry_panel(a,area);break;
    case STATION:station_panel(a,area);break;
    case RESEARCH:research_panel(a,area);break;
    case GUIDE:guide_panel(a,area);break;
    case SURVEY:survey_panel(a,area);break;
    case HELP:help(a,area);break;
    case FLEET:fleet_panel(a,area);break;
    case SCHEMATICS:schematic_panel(a,area);break;
    case ORBIT:orbit_panel(a,area);break;
    case DISPATCHER:dispatch_panel(a,area);break;
    default:break;
    }
    box(c,x+22,y+h-33,w-44,1,UI_EDGE);
    Log *log=&a->g->log[0];
    const char *s=log->ticks?log->text:a->paused?"Time paused. Press P to resume.":"Time is running. Press P to pause.";
    fit(c,x+22,y+h-26,w-390,BOLD,15,log->ticks?log->color:MUTED,s);
    char summary[90];
    snprintf(summary,sizeof(summary),"%d machines    /    %d orders    /    %s",a->g->s.used,a->g->s.job_count,a->paused?"Paused":a->g->s.p.sandbox?"Sandbox":ages[rank_of(a->g)]);
    right_text(c,x+w-22,y+h-26,BOLD,15,CYAN,summary);
}
