#include "app.h"
#include "experiment.h"
#include "solar.h"
#include "studies.h"
#include "crown.h"
#include "port.h"
#include "dawn.h"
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
    int r=bound(a->cam.zoom*5,14,34);
    int x=(int)clamp((p.x-a->cam.x)*a->cam.zoom+a->cam.center_x,-1,c->w+1);
    int y=(int)clamp((p.y-a->cam.y)*a->cam.zoom+c->h*.5,-1,c->h+1);
    if(x<r+5||x>c->w-r-5||y<r+62||y>c->h-r-80){
        // Leave a direction cue if zoom, a long trip or a deep seam puts
        // the marked cell outside the viewport. Don't cover menu buttons.
        if(a->cam.detached)return;
        double dx=p.x-a->cam.x,dy=p.y-a->cam.y;
        double t=fmin((c->w*.5-25)/fmax(.01,fabs(dx)),(c->h*.5-157)/fmax(.01,fabs(dy)));
        x=(int)(c->w*.5+dx*t);y=(int)(c->h*.5+dy*t);
        double d=hypot(dx,dy);
        if(d<1)return;
        dx/=d;dy/=d;
        disk(c,x,y,15,UI_BG);ring(c,x,y,15,GOLD);
        for(int i=0;i<=12;i++){
            int h=(12-i)*2/3;
            int u=x+(int)round((i-5)*dx),v=y+(int)round((i-5)*dy);
            line(c,u-(int)round(dy*h),v+(int)round(dx*h),u+(int)round(dy*h),v-(int)round(dx*h),GOLD);
        }
        return;
    }
    x=sx(a,p.x)+a->cam.zoom/2;y=sy(a,p.y)+a->cam.zoom/2;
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
    int site=belt_at(g->w.seed,(Pos)b->x,(Pos)b->y,NULL);
    int land=land_at(g->w.seed,(Pos)b->x,(Pos)b->y,NULL);
    const char *location=land>=0?lands[land].name:site>=0?asteroids[site].name:b->y< -3800?"High orbit":
        b->y>125?strata[layer((Pos)b->y)]:biomes[biome(g->w.seed,(Pos)b->x)];
    snprintf(line1,sizeof(line1),"%s   /   X %lld   Y %lld",location,(long long)floor(b->x),(long long)floor(b->y));
    fit(c,x,y+43,209,BOLD,15,MUTED,line1);
    if(click(a,r))open_panel(a,SURVEY);
    if(over(a,r))tip(a,"M   Survey","Robot at %lld, %lld. Hold W or Space for thrust. Land to recharge.",(long long)b->x,(long long)b->y);
}
static void orbit_hint(App *a){
    Game *g=a->g;Progress *p=&g->s.p;Canvas *c=&a->screen;
    Pos sector=0;
    Pos system=0;
    int world=land_at(g->w.seed,(Pos)a->cam.x,(Pos)a->cam.y,&system);
    int site=belt_at(g->w.seed,(Pos)a->cam.x,(Pos)a->cam.y,&sector),active=p->crown_project-1;
    int i=site>=0?site:active>=0?active:p->belt_target;
    char title[96],hint[164];
    Color ink=asteroids[i].tint;
    if(world>=0||p->dawn.active){
        int k=world>=0?world:p->dawn.active-1;
        Dawn *d=&p->dawn;
        if(world<0)system=d->system;
        ink=lands[k].tint;
        snprintf(title,sizeof title,"%s   /   %s",lands[k].name,nurseries[k].name);
        if(dawn_restored(g,k,system))snprintf(hint,sizeof hint,"Restored. %s",dawn_sites[k].reward);
        else if(system!=d->system||!dawn_open(g,k))snprintf(hint,sizeof hint,"Open the star chart to check ships and destination worlds.");
        else if(d->active==k+1)snprintf(hint,sizeof hint,"Restoring   /   %.1f s of power still needed at %d W.",d->left[k]/3000.,dawn_watts(g,k));
        else if(d->paid&(1<<k))snprintf(hint,sizeof hint,"Cargo committed. Open Colony to resume.");
        else if(d->primed&(1<<k))snprintf(hint,sizeof hint,"Sample recorded. Open Colony to mine %s and power the depot.",name_of(lands[k].ore));
        else snprintf(hint,sizeof hint,"%s",nurseries[k].hint);
    }else if(!belt_unlocked(g)){
        snprintf(title,sizeof title,"Launch a satellite");
        snprintf(hint,sizeof hint,"Open the shipyard. Your first module reveals eight mines in the asteroid belt.");
    }else if(active>=0){
        snprintf(title,sizeof title,"%s   /   %d%%",crown[active].name,100-p->crown_left/(crown[active].seconds*30));
        snprintf(hint,sizeof hint,"The depot on %s needs %d W for construction. Open the ring and select the depot.",asteroids[active].name,crown[active].watts);
        ink=asteroids[active].tint;
    }else if(crown_count(g)==BELT_COUNT){
        int ship=p->port.flight?p->port.flight-1:p->port.active-1;
        if(ship>=0){
            ink=ships[ship].color;
            snprintf(title,sizeof title,"%s   /   %s",ships[ship].name,p->port.flight?"Departing":ship_loaded(g,ship)?"Building":"Loading");
            snprintf(hint,sizeof hint,"Starport   /   %d W from depots. Click to inspect the ship.",g->port_watts);
        }else{
            snprintf(title,sizeof title,"Starport   /   %d launched",ship_serial(g));
            snprintf(hint,sizeof hint,"The Crown is online. Click to build ships or press O to launch more satellites.");
        }
    }else if(installed(g,i)){
        snprintf(title,sizeof title,"%s online",crown[i].name);
        snprintf(hint,sizeof hint,"Select the next section in Orbit. Other sectors contain fresh deposits.");
    }else{
        snprintf(title,sizeof title,"%s   /   %s",asteroids[i].name,crown[i].name);
        if(p->belt_ore[i]<(uint64_t)crown[i].ore)
            snprintf(hint,sizeof hint,"Mine %s with bores or drones.  %" PRIu64 " / %d extracted.",name_of(asteroids[i].ore),p->belt_ore[i],crown[i].ore);
        else snprintf(hint,sizeof hint,"Mining target met. Fit a local depot and ship the cargo to orbit.");
    }
    int w=bound(c->w/4,302,370);
    int h=a->prefs.tips?wrap(NULL,0,0,w-28,REG,16,MUTED,hint):0;
    Rect r={c->w-w-16,16,w,63+h};pane(a,r);
    if(world>=0||p->dawn.active)textf(c,r.x+14,24,BOLD,15,ink,"WORLDS   /   SYSTEM %lld",(long long)system+1);
    else textf(c,r.x+14,24,BOLD,15,ink,"ORBIT    /    CROWN  %d OF 8",crown_count(g));
    right_text(c,c->w-30,24,MONO,14,MUTED,"O");
    fit(c,r.x+14,43,w-28,BOLD,20,WHITE,title);
    if(h)wrap(c,r.x+14,68,w-28,REG,16,MUTED,hint);
    if(click(a,r)){
        if(world>=0||p->dawn.active){
            dawn_view(a,world);
            if(system>=0&&system<p->dawn.system)a->selected=(int)system;
        }
        else if(port_open(g))port_view(a,-1);
        else if(!belt_unlocked(g))open_panel(a,ORBIT);
        else{
            if(site>=0)p->belt_sector=sector;
            crown_view(a,active>=0?-1:i);
        }
    }
}
static void storage_alert(App *a,Id id){
    Canvas *c=&a->screen;Game *g=a->g;
    int w=bound(c->w/4,302,370);
    Rect r={c->w-w-16,16,w,121};
    pane(a,r);
    int x=r.x+13,y=r.y+9;
    icon(c,id,x,y+1,34);
    char label[128];
    snprintf(label,sizeof label,"%s storage full",name_of(id));
    fit(c,x+45,y,w-68,BOLD,19,GOLD,label);
    snprintf(label,sizeof label,"%d / %d held    /    Drill stopped",inventory(g,id),storage_capacity(g,id));
    fit(c,x+45,y+23,w-68,REG,16,WHITE,label);
    fit(c,x,y+47,w-26,REG,16,MUTED,"Choose Discard excess or build a crate.");
    snprintf(label,sizeof label,"%s   Pack",binding(a,"Inventory"));
    if(action(a,(Rect){x,y+72,(w-35)/2,31},label,GOLD,true)){pick_item(a,id);return;}
    if(button(a,(Rect){x+(w-35)/2+8,y+72,(w-35)/2,31},"Build crate",CYAN,false))pick_building(a,B_CRATE);
}
static void guide(App *a){
    Canvas *c=&a->screen;Game *g=a->g;
    Id blocked=a->tool==DRILL?blocked_drill(g):0;
    if(blocked){storage_alert(a,blocked);return;}
    if(g->s.p.won&&!g->s.target_item){orbit_hint(a);return;}
    char line1[128],line2[248];Point target={LIMIT,LIMIT};
    guide_hint(a,line1,sizeof(line1),line2,sizeof(line2),&target);
    int w=bound(c->w/4,302,370),h=min_i(60,wrap(NULL,0,0,w-28,REG,16,MUTED,line2));
    Rect r={c->w-w-16,16,w,66+h};
    if(!a->prefs.tips)r.h=58;
    pane(a,r);
    int x=r.x+14,y=r.y+9;
    if(g->s.target_item)text(c,x,y,BOLD,15,CYAN,"TRACKING");
    else if(a->trip_item)textf(c,x,y,BOLD,15,CYAN,"SUPPLY TRIP    /    %s",ages[rank_of(g)]);
    else textf(c,x,y,BOLD,15,GOLD,"HUB  %02d    /    %s",rank_of(g)+1,ages[rank_of(g)]);
    right_text(c,r.x+w-14,y,BOLD,14,MUTED,"Hub log  >");
    fit(c,x,y+18,w-24,BOLD,21,WHITE,line1);
    if(a->prefs.tips){
        Rect old=c->clip;clip(c,(Rect){x,y+45,w-28,h});
        wrap(c,x,y+44,w-28,REG,16,MUTED,line2);clip(c,old);
    }
    if(a->trip_item||g->s.target_item)mark_target(a,target);
    if(a->trip_item&&a->trip_goal>0)bar(c,(Rect){r.x+1,r.y+r.h-4,w-2,3},
        inventory(g,a->trip_item)/(float)a->trip_goal,CYAN);
    if(over(a,r))border(c,r.x,r.y,r.w,r.h,GOLD);
    if(click(a,r))hub_log(a);
}
// Show the same bindings that the Guide teaches, including remapped keys.
static bool nav_button(App *a,Rect r,Panel panel,Color color,bool active){
    static const struct {const char *action,*label;} links[]={
        [PACK]={"Inventory","Pack"},[FABRICATE]={"Craft","Craft"},[CONSTRUCT]={"Build","Build"},
        [RESEARCH]={"Research","Tech"},[GUIDE]={"Guide","Guide"},[SURVEY]={"Survey","Map"},
        [FLEET]={"Fleet","Fleet"},[SCHEMATICS]={"Blueprints","Plans"},[DISPATCHER]={"Dispatch","Dispatch"},
        [ORBIT]={"Orbital link","Orbit"},[PALETTE]={"Materials","Matter"},[CIRCUITS]={"Circuits","Circuits"}
    };
    char title[80];
    const char *key=binding(a,links[panel].action);
    snprintf(title,sizeof title,"%s  %s",key,links[panel].label);
    bool abbreviated=width(BOLD,13,title)>r.w-6;
    if(abbreviated&&over(a,r))tip(a,links[panel].label,"Open with %s.",key);
    return button(a,r,abbreviated?links[panel].label:title,color,active);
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
            if(s.tool==PAINT&&circuit_modes(s.id)){
                char desc[112];circuit_caption(circuit_cell(s.id,s.mode,s.turn),desc,sizeof(desc));
                tip(a,name,"%s. Open Circuits with Z to change settings.",desc);
            }
            else if(s.tool==DRILL&&!a->g->s.p.sandbox)
                tip(a,"Drill","Shift + wheel changes width. Aim at your feet for a straight shaft. Hold Descend while drilling to keep the shaft aligned.");
            else if(lock)tip(a,name,"Research %s to unlock.",techs[machines[s.id].tech].name);
            else tip(a,name,"%s",s.tool==BUILD?machines[s.id].help:s.tool==PAINT?behavior(s.id):"Select this tool.");
        }
        if(click(a,r))activate_shortcut(a,i);
    }
    if(a->tool==BUILD||a->tool==PAINT||a->tool==SELECT||a->tool==PASTE||
       (a->tool==DRILL&&!a->g->s.p.sandbox&&(a->g->s.p.tier||a->radius!=3))){
        char label_[160];
        const char *t=a->tool==BUILD?machines[a->kind].name:a->tool==PAINT?name_of(a->material):tool_name(a->tool);
        if(a->tool==PAINT)snprintf(label_,sizeof(label_),"%s     /     %d px",t,2*a->radius+1);
        else if(a->tool==DRILL)snprintf(label_,sizeof(label_),"Drill   %d px    /    Shift + wheel    /    %s",2*a->radius+1,
            a->radius<3?"Precision":"Aim at feet for shaft");
        else snprintf(label_,sizeof(label_),"%s     /     %s",t,a->tool==SELECT?"Drag to copy":"R  rotate");
        int ww=width(BOLD,16,label_)+30,xx=(c->w-ww)/2;
        shade(c,xx,y-31,ww,27,UI_BG,221);center(c,(Rect){xx,y-31,ww,27},BOLD,16,GOLD,label_);
    }
    int bw=min_i((x-35)/3,114);
    Panel links[]={PACK,FABRICATE,CONSTRUCT,RESEARCH,SURVEY,FLEET};
    if(a->g->s.p.sandbox){links[0]=PALETTE;links[3]=SCHEMATICS;links[4]=CIRCUITS;}
    for(int i=0;i<6;i++){
        Rect r={(i<3?x-bw*3-8:x+w+11)+(i%3)*bw,y+(size-38)/2+4,bw-5,38};
        if(nav_button(a,r,links[i],i==2?GOLD:WHITE,false))open_panel(a,links[i]);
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
    Rect r={14,14,scope_width(a),a->lab>=0?117:77};
    if(a->lab>=0)r.h=82+wrap(NULL,0,0,r.w-28,REG,16,WHITE,lab_note(a->lab));
    r.h+=35;
    if(a->lab>=FIRST_PROCESS)r.h+=34;
    pane(a,r);
    const char *title=lab_title(a->lab);
    text(c,r.x+12,r.y+6,BOLD,21,WHITE,title);
    if(a->lab>=0&&button(a,(Rect){r.x+r.w-76,r.y+6,66,25},"Restart",GOLD,false))restart_lab(a);
    if(a->lab>=0){
        const char *s=lab_note(a->lab);
        wrap(c,r.x+12,r.y+33,r.w-28,REG,16,MUTED,s);
    }
    int y=r.y+r.h-71;
    if(a->lab>=FIRST_PROCESS){
        int n=a->lab-FIRST_PROCESS;
        const ProcessLab *p=processes+n;
        int count=process_output(a->g,n);
        Color ink=count>=p->goal?GREEN:CYAN;
        icon(c,p->product,r.x+11,y-35,23);
        fit(c,r.x+42,y-34,r.w-150,BOLD,16,ink,count>=p->goal?"Crate filled":name_of(p->product));
        char units[40];snprintf(units,sizeof units,"%d / %d",count,p->goal);
        right_text(c,r.x+r.w-14,y-34,MONO,16,ink,units);
        bar(c,(Rect){r.x+12,y-10,r.w-24,3},min_i(count,p->goal)/(float)p->goal,ink);
    }
    const char *gravity[]={"Gravity up","Zero G","Gravity down","Heavy G"};
    if(button(a,(Rect){r.x+9,y,112,28},gravity[bound(w->gravity+1,0,3)],CYAN,false)){
        w->gravity=w->gravity==2?-1:w->gravity+1;
        for(Chunk *ch=w->head;ch;ch=ch->next)ch->pending=UINT64_MAX;
    }
    if(button(a,(Rect){r.x+126,y,94,28},"Palette",GOLD,false))open_panel(a,PALETTE);
    if(button(a,(Rect){r.x+225,y,r.w-234,28},"Experiments",WHITE,false))push_page(a,EXPERIMENTS);
    experiment_bar(a,(Rect){r.x+9,y+35,r.w-18,28});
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
    if(!idle_pointer(a)&&!a->in.ui&&!a->in.middle&&a->in.mx>=0&&a->in.my>=0){
        Cell v=read_cell(&g->w,a->wx,a->wy);Building *b=building_at(g,a->wx,a->wy);
        char s[128]={0};Color co=WHITE;
        if(b){
            snprintf(s,sizeof(s),"%s #%d  /  %s",machines[b->kind].name,(int)(b-g->s.buildings)+1,
                     b->ghost?"Plan":b->kind==B_SOLAR?solar_condition(g,b):
                     b->status==NO_INPUT&&processor(b->kind)?"Click to load":status_name[b->status]);
            co=b->status==WORKING?CYAN:b->status>1?GOLD:WHITE;
            if(!b->ghost&&processor(b->kind)){
                int index=(int)(b-g->s.buildings)+1;
                int ri=b->recipe>=0?b->recipe:b->counter-1;
                if(station_ready(b)){
                    int n=0;
                    for(int j=STATION_INPUTS_END;j<STOCK;j++)n+=b->slots[j].n;
                    snprintf(s,sizeof s,"%s #%d    /    Shift-click to take %d",machines[b->kind].name,index,n);
                    co=b->status==FULL?GOLD:CYAN;
                }else if(b->recipe==STATION_DISPATCH&&b->status==IDLE){
                    snprintf(s,sizeof s,"%s #%d   /   Dispatch linked",machines[b->kind].name,index);
                    co=CYAN;
                }else if(ri>=0&&ri<recipe_count&&b->status==WORKING){
                    snprintf(s,sizeof s,"%s #%d   /   %s  %d%%",machines[b->kind].name,index,
                        name_of(recipes[ri].out.id),100*b->progress/max_i(1,b->target));
                }else if(ri>=0&&ri<recipe_count&&b->status==NO_INPUT){
                    const Recipe *q=recipes+ri;
                    for(int j=0;j<COUNT(q->in);j++){
                        int n=station_shortfall(b,q->in[j].id);
                        if(!n)continue;
                        snprintf(s,sizeof s,"%s #%d   /   Needs %d %s",machines[b->kind].name,index,n,name_of(q->in[j].id));break;
                    }
                }
            }
        }else if(v.id){
            int held=inventory(g,mined(v.id));
            if(circuit_modes(v.id)){
                char desc[88];circuit_caption(v,desc,sizeof(desc));
                if(circuit_samples(v))snprintf(s,sizeof(s),"%s  /  F  Samples",desc);
                else snprintf(s,sizeof(s),"%s  /  %s",mat[v.id].name,desc);
                co=CYAN;
            }
            else if(a->overlay==ELECTRIC)snprintf(s,sizeof(s),"%s    /    %s",mat[v.id].name,has(v.id,WIRE)?v.aux?"Charged":"Conductive":"Insulating");
            else if(!g->s.p.sandbox&&!diggable(v.id,rank_of(g)))snprintf(s,sizeof(s),"%s   /   Drill grade %d needed",mat[v.id].name,mat[v.id].hardness);
            else if(g->s.p.sandbox)snprintf(s,sizeof(s),"%s    /    %s    /    %d C",mat[v.id].name,states[mat[v.id].state],v.t);
            else if(has(v.id,VEIN)&&unlocked(g,T_CELLS)&&a->tool==DRILL)
                snprintf(s,sizeof(s),"%s   /   %d held   /   Shift boost %d",name_of(v.id),held,g->s.p.drill_charge);
            else snprintf(s,sizeof(s),"%s   /   %d C   /   %d held",mat[v.id].name,v.t,held);
        }
        if(*s){
            int w=min_i(width(BOLD,17,s)+46,min_i(338,c->w/2-246));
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
        bool stalled=p->studies.managed&&!studies_speed(g);
        fit(c,r.x+9,r.y+6,245,BOLD,17,stalled?GOLD:BLUE,stalled?"Research needs power":techs[p->research].name);
        bar(c,(Rect){r.x+9,r.y+29,248,4},1.f-(float)p->research_left/max_i(1,research_cost(g,p->research)),BLUE);
        if(click(a,r)){
            if(p->studies.managed)study_view(a,p->research);
            else pick_tech(a,p->research);
        }
        yy-=47;
    }else if(p->studies.running){
        Rect r={c->w-282,yy,266,41};pane(a,r);
        fit(c,r.x+9,r.y+10,248,BOLD,16,GOLD,studies_status(g));
        if(over(a,r))tip(a,"Research program","Open the mainframe to check the study order and missing supplies.");
        if(click(a,r))study_view(a,studies_next(g));
        yy-=47;
    }
    if(g->s.job_count){
        Job *j=&g->s.jobs[0];
        if(j->recipe>=0&&j->recipe<recipe_count){
            Rect r={c->w-282,yy,266,41};pane(a,r);
            Id id=recipes[j->recipe].out.id;
            icon(c,id,r.x+7,yy+8,24);
            fit(c,r.x+40,yy+10,157,BOLD,17,CYAN,name_of(id));
            textf(c,r.x+203,yy+10,BOLD,16,MUTED,"%d jobs",g->s.job_count);
            if(click(a,r)){pick_recipe(a,j->recipe);a->tab=4;}
            yy-=47;
        }
    }
    if(!p->sandbox&&g->network_count){
        int low=0,count=0;
        for(int i=1;i<=g->network_count;i++){
            Network *net=&g->networks[i];
            if(net->demand&&net->percent<100){
                count++;
                if(!low||net->percent<g->networks[low].percent)low=i;
            }
        }
        if(low){
            Rect r={c->w-282,yy,266,38};pane(a,r);
            int percent=g->networks[low].percent;
            char label_[80];
            if(count==1)snprintf(label_,sizeof label_,"Grid %d   /   %d%% power",low,percent);
            else snprintf(label_,sizeof label_,"%d grids short   /   Low %d%%",count,percent);
            fit(c,r.x+10,r.y+9,r.w-46,BOLD,17,percent<25?RED:GOLD,label_);
            right_text(c,r.x+r.w-13,r.y+10,MONO,15,MUTED,"N");
            int backup=unlocked(g,T_FUSION)?B_FUSION:unlocked(g,T_ORGANIC)?B_GENERATOR:B_TURBINE;
            if(over(a,r))tip(a,"Power shortfall","Click for affected grids. Shift-click to build a %s. %s",machines[backup].name,machines[backup].help);
            if(click(a,r)){
                if(a->in.shift)pick_building(a,backup);
                else {open_panel(a,FLEET);a->tab=2;a->filter=1;}
            }
            yy-=45;
        }
    }
    if(a->g->saving||a->notify>0){right_text(c,c->w-22,yy+6,BOLD,17,CYAN,a->g->saving?"Saving world":"World saved");yy-=26;}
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
static void locator(App *a){
    Canvas *c=&a->screen;Game *g=a->g;
    int site=a->find_site-1,ri=a->find_recipe-1;
    if(site<0||site>=g->s.used){a->find_site=0;return;}
    Building *b=g->s.buildings+site;
    int k=b->kind;
    if(!k||b->ghost||ri>=recipe_count||(ri>=0&&recipes[ri].machine!=k)){a->find_site=0;return;}
    int x=sx(a,b->x),y=sy(a,b->y),n=TILE*a->cam.zoom;
    border(c,x-2,y-2,n+4,n+4,GOLD);border(c,x-3,y-3,n+6,n+6,UI_DARK);
    char s[160];
    if(ri>=0)snprintf(s,sizeof s,"Click %s #%d   /   %s",machines[k].name,site+1,name_of(recipes[ri].out.id));
    else snprintf(s,sizeof s,"Click %s #%d",machines[k].name,site+1);
    int w=width(BOLD,17,s)+72;
    int bx=bound(x+n/2-w/2,6,c->w-w-6),by=bound(y-45,65,c->h-160);
    panel_box(c,(Rect){bx,by,w,36},UI_DARK,GOLD);
    text(c,bx+12,by+7,BOLD,17,GOLD,s);
    right_text(c,bx+w-10,by+9,MONO,14,MUTED,"Esc");
}

void hud(App *a){
    Canvas *c=&a->screen;
    if(a->g->s.p.sandbox)sandbox(a);else{relay_hud(a);health(a);if(!a->find_site)guide(a);}
    if(a->find_site)locator(a);
    clock_controls(a);
    circuit_hud(a);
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
    if(!a->find_site&&!a->g->s.p.sandbox && a->g->s.p.elapsed<460&&a->prefs.tips&&!a->g->s.p.harvested[M_CLAY]){
        Rect r={c->w/2-221,c->h-126,442,32};
        shade(c,r.x,r.y,r.w,r.h,UI_BG,200);
        char moves[120];
        snprintf(moves,sizeof moves,"%s %s   walk      /      %s   fly      /      Hold left mouse   dig",
                 binding(a,"Move left"),binding(a,"Move right"),binding(a,"Jetpack"));
        if(width(BOLD,16,moves)<=r.w-20)center(c,r,BOLD,16,WHITE,moves);
        else fit(c,r.x+10,r.y+6,r.w-20,BOLD,16,WHITE,moves);
    }
}
static void help(App *a,Rect r){
    Canvas *c=&a->screen;
    const char *labels[]={"Robot & camera","Build & automate","Tools & time"};
    static const char *keys[][9]={
        {"A   D","W   Space","S","Left mouse","Right mouse","V + drag","Wheel","Home","M"},
        {"B","R","Q","Shift + drag","Backspace","Ctrl + C   /   V","Ctrl + Z   /   Y","L","Alt"},
        {"[    ]","F","X","Tab","P   /   .","-    +","F5   /   F9","F2   /   F3","F11"}
    };
    static const char *meaning[][9]={
        {"Walk or pan","Thrust or rise","Descend or align shaft","Use tool or open station","Spray or erase","Pan or middle drag","Zoom","Recall to Hub","Find ores and mark sites"},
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
        "X opens Matter and Z opens Circuits. R rotates a device. Shift + R changes its mode. Q copies a pixel. F6 sets a start. F7 resets. Shift + F7 undoes a reset. F8 opens the scope to compare two runs.":
        "G opens the Guide. C opens Craft. Press / or Cmd/Ctrl+F to search. Shift-click a hand recipe. Click a machine to load it. T opens Research. J manages orders and mining drones. U lists plan costs. Z opens Circuits. O opens the shipyard.");
    if(r.h>526&&button(a,(Rect){r.x,r.y+r.h-45,223,42},"Settings & key bindings",CYAN,false)){
        open_panel(a,CLOSED);push_page(a,SETTINGS);
    }
}
void panels(App *a){
    Canvas *c=&a->screen;
    const char *names[]={"","Pack","Fabrication","Construction","Matter lab","Research","Field guide","Station","Survey","Controls","Fleet","Blueprints","Orbital link","Dispatch","Circuits","Supplies","Samples"};
    if(a->panel<=CLOSED||a->panel>STENCIL){open_panel(a,CLOSED);return;}
    Panel panel=a->panel;
    int w=bound(c->w-92,984,1184),h=bound(c->h-80,616,812);
    int x=(c->w-w)/2,y=(c->h-h)/2;
    Rect r={x,y,w,h};
    a->in.ui=true;shade(c,0,0,c->w,c->h,0x040b15,148);
    panel_box(c,r,UI_BG,0x526579);
    box(c,x+2,y+2,w-4,53,UI_SHEET);
    box(c,x+22,y+16,4,24,GOLD);
    text(c,x+38,y+10,BOLD,28,WHITE,names[panel]);
    Panel links[]={PACK,FABRICATE,CONSTRUCT,RESEARCH,GUIDE,SURVEY,FLEET,SCHEMATICS,DISPATCHER,ORBIT};
    if(a->g->s.p.sandbox){links[4]=PALETTE;links[5]=CIRCUITS;}
    int nw=(w-290)/COUNT(links);
    for(int i=0;i<COUNT(links);i++){
        if(nav_button(a,(Rect){x+214+i*nw,y+12,nw-4,31},links[i],CYAN,panel==links[i])){
            open_panel(a,links[i]);return;
        }
    }
    if(button(a,(Rect){x+w-57,y+12,43,31},"Esc",MUTED,false)){leave_panel(a);return;}
    if(a->in.lc&&!over(a,r)&&!a->in.consumed){open_panel(a,CLOSED);return;}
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
    case CIRCUITS:circuit_panel(a,area);break;
    case SUPPLIES:supply_panel(a,area);break;
    case STENCIL:stencil_panel(a,area);break;
    default:break;
    }
    box(c,x+22,y+h-33,w-44,1,UI_EDGE);
    Log *log=&a->g->log[0];
    const char *s=panel==STENCIL?"Time held while editing. Esc cancels. Z opens Circuits.":log->ticks?log->text:a->paused?"Time paused. Press P to resume.":"Time is running. Press P to pause.";
    fit(c,x+22,y+h-26,w-390,BOLD,15,log->ticks?log->color:MUTED,s);
    char summary[90];
    int orders=a->g->s.job_count,sites=a->g->s.used;
    snprintf(summary,sizeof(summary),"%d %s    /    %d %s    /    %s",sites,sites==1?"machine":"machines",
             orders,orders==1?"order":"orders",a->paused?"Paused":a->g->s.p.sandbox?"Sandbox":ages[rank_of(a->g)]);
    right_text(c,x+w-22,y+h-26,BOLD,15,CYAN,summary);
}
