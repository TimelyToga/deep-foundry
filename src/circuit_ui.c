#include "kinetic_art.h"

// Each pinned tool stores its own settings. Changing a brush never rewrites
// a placed device or its running counter.
static const Id devices[]={M_DIODE,M_CELL,M_SOLAR,M_THERMAL,M_PUMP,M_SUNSTONE,M_MIRROR,M_COPY};
static const char *directions[]={"East","South","West","North"};
static bool has_side(int mode){
    return mode==GATE_AND||mode==GATE_XOR||mode==GATE_OR||mode==GATE_LATCH||
           mode==GATE_INHIBIT||mode==GATE_CROSS;
}
int circuit_facing(Cell v){
    if(circuit_turns(v.id)!=4||(v.id==M_SOLAR&&!circuit_setting(v)))return -1;
    return (circuit_turn(v)+(v.id==M_PUMP?3:0))&3;
}
static const char *bearing(Cell v){
    if(v.id==M_MIRROR)return circuit_turn(v)?"Backslash":"Slash";
    int face=circuit_facing(v);
    return face<0?"All sides":directions[face];
}
void circuit_caption(Cell v,char *buf,int size){
    int mode=circuit_setting(v);
    const char *tip=bearing(v);
    if(v.id==M_DIODE&&(mode==GATE_TOGGLE||mode==GATE_LATCH))
        snprintf(buf,size,"%s  /  %s  /  %s",circuit_mode(v.id,mode),tip,v.age?"On":"Off");
    else if(v.id==M_DIODE&&(mode==GATE_DIV2||mode==GATE_DIV4))
        snprintf(buf,size,"%s  /  %s  /  %d",circuit_mode(v.id,mode),tip,v.age);
    else if((v.id==M_PUMP||v.id==M_COPY)&&mode){
        const char *state=NULL;
        if(v.vy)state="Jam";
        else if(v.id==M_PUMP&&mode==PUMP_SHUTTLE)state=v.age&1?"Pull":"Push";
        if(state)snprintf(buf,size,"%s / %s / %s",circuit_mode(v.id,mode),tip,state);
        else snprintf(buf,size,"%s / %s / %u",circuit_mode(v.id,mode),tip,(unsigned)v.age);
    }else snprintf(buf,size,"%s  /  %s",circuit_mode(v.id,mode),tip);
}
void choose_circuit(App *a,Id id){
    open_panel(a,CIRCUITS);a->detail=circuit_modes(id)?id:M_DIODE;
}
static bool restricted(App *a,Id id,int mode){
    return !a->g->s.p.sandbox&&id==M_COPY&&mode==LOOM_PAIR;
}
static void step_mode(App *a,Id id,int step){
    int n=circuit_modes(id),next=mod(a->paint_mode[id]+step,n);
    if(restricted(a,id,next))next=mod(next+step,n);
    a->paint_mode[id]=next;
}
void circuit_tweak(App *a,Id id,bool mode){
    int n=circuit_modes(id),t=circuit_turns(id);
    if(!n)return;
    if(n>1&&(mode||t==1||(id==M_SOLAR&&!a->paint_mode[id])))step_mode(a,id,1);
    else a->paint_turn[id]=(a->paint_turn[id]+1)%t;
    if(id==a->material&&a->tool==PAINT)a->hotkey=-1;
}
void circuit_hud(App *a){
    bool lab=a->g->s.p.sandbox;
    Id id=a->material;
    if(a->tool!=PAINT||!circuit_modes(id))return;
    Cell v=brush_sample(a);
    bool sampled=circuit_samples(v)>0;
    Rect r={a->screen.w-239,lab?106:150,224,sampled?104:78};
    if(over(a,r))a->in.ui=true;
    panel_box(&a->screen,r,UI_BG,UI_EDGE);
    Rect mode={r.x+7,r.y+7,124,30},turn={r.x+136,r.y+7,81,30};
    if(button(a,mode,circuit_mode(id,circuit_setting(v)),CYAN,false))circuit_tweak(a,id,true);
    if(over(a,mode))tip(a,name_of(id),"%s",circuit_help(id,circuit_setting(v)));
    if(circuit_facing(v)<0&&id!=M_MIRROR)center(&a->screen,turn,BOLD,15,MUTED,"All sides");
    else if(button(a,turn,bearing(v),GOLD,false))circuit_tweak(a,id,false);
    if(over(a,turn))tip(a,"Direction","R rotates the output. Shift + R selects the next mode.");
    if(button(a,(Rect){r.x+7,r.y+42,210,29},"Z   Configure circuit",LILAC,false))choose_circuit(a,id);
    if(sampled){
        char label[80];snprintf(label,sizeof label,"Shift + %s    Edit nearby samples",binding(a,"Scan"));
        fit(&a->screen,r.x+10,r.y+79,203,BOLD,15,CYAN,label);
    }
}
// Pin positions rotate with the actual cell. Vertical and horizontal pins use
// separate spans so the diagram stays legible on a small display.
static void pin(Canvas *c,Rect r,int d,bool output,const char *name,Color ink){
    int x=r.x+r.w/2,y=r.y+r.h/2;
    int j=dx[d],k=dy[d],n=j?r.w/2-106:r.h/2-26;
    int len=max_i(10,n-26);
    int px=x+j*26,py=y+k*26;
    box(c,min_i(px,x+n*j)-1,min_i(py,y+n*k)-1,j?len+3:3,k?len+3:3,mix(UI_SHEET,ink,158));
    int ax=x+j*(25+len/2),ay=y+k*(25+len/2);
    for(int i=-5;i<=5;i++){
        int s=(output?1:-1)*i;
        int t=(6-i)/2;
        line(c,ax+j*s-k*t,ay+k*s-j*t,ax+j*s+k*t,ay+k*s+j*t,ink);
    }
    int u=x+j*(n+(j?51:13)),v=y+k*(n+13);
    center(c,(Rect){u-49,v-12,98,24},BOLD,16,ink,name);
}
static void diagram(App *a,Rect r,Cell v){
    Canvas *c=&a->screen;
    int mode=circuit_setting(v),d=circuit_facing(v);
    panel_box(c,r,0x0a1422,UI_EDGE);
    int x=r.x+r.w/2,y=r.y+r.h/2;
    for(int j=r.y+9;j<r.y+r.h-6;j+=13)
        for(int i=r.x+9;i<r.x+r.w-6;i+=13)px(c,i,j,0x29445a);
    Color ink=tint_of(v.id);
    glow(c,x,y,58,ink,60);
    if(v.id==M_MIRROR){
        pin(c,r,2,false,"Beam",GOLD);
        pin(c,r,circuit_turn(v)?1:3,true,"Reflected",CYAN);
    }else if(d<0){
        for(int i=0;i<4;i++)pin(c,r,i,true,v.id==M_SOLAR?"In / Out":"Pulse",CYAN);
    }else if(v.id==M_PUMP){
        pin(c,r,d,true,"Outlet",CYAN);
        pin(c,r,(d+2)&3,false,"Intake",BLUE);
        for(int i=1;i<=3;i+=2)pin(c,r,(d+i)&3,false,"Power",GOLD);
    }else{
        if(v.id!=M_SUNSTONE||mode)pin(c,r,(d+2)&3,false,v.id==M_DIODE?"A   In":v.id==M_SUNSTONE?"Trigger":mode==1?"Photon":"Sample",CYAN);
        pin(c,r,d,true,v.id==M_SUNSTONE?"Photon":v.id==M_DIODE&&mode==GATE_CROSS?"A   Out":"Out",GOLD);
        if(v.id==M_DIODE&&has_side(mode))pin(c,r,(d+3)&3,false,"B   In",LILAC);
        if(v.id==M_DIODE&&mode==GATE_CROSS)pin(c,r,(d+1)&3,true,"B   Out",GREEN);
    }
    panel_box(c,(Rect){x-25,y-25,51,51},mix(UI_DARK,ink,34),ink);
    if(v.id==M_MIRROR){
        int t=circuit_turn(v)?1:-1;
        for(int i=-2;i<=2;i++)line(c,x-16+i,y-16*t,x+16+i,y+16*t,WHITE);
    }else icon(c,v.id,x-20,y-20,40);
}

// Compute the scope using the same gate state machine as the real world.
// No inventory or simulation state is touched by this preview.
static void scope(App *a,Rect r,Cell probe){
    enum { N=96 };
    int m=circuit_setting(probe);
    bool b=has_side(m),cross=m==GATE_CROSS;
    int periods[]={circuit_period(circuit_cell(M_CELL,a->sub,0)),
                   circuit_period(circuit_cell(M_CELL,(a->filter+1)%5,0))};
    bool waves[4][N]={{0}};
    for(int i=0;i<N;i++){
        waves[0][i]=i%periods[0]==0;waves[1][i]=b&&i%periods[1]==0;
        int out=circuit_logic(&probe,waves[0][i]+waves[1][i]*2);
        if(i+1<N){waves[2][i+1]=out&1;waves[3][i+1]=out&2;}
    }
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,w=r.w;
    for(int i=0;i<1+b;i++){
        char s[40];snprintf(s,sizeof s,"%c   %d ticks",'A'+i,periods[i]);
        Rect pad={x+118*i,y,112,28};
        if(button(a,pad,s,i?LILAC:CYAN,false)){
            int *idx=i?&a->filter:&a->sub;*idx=(*idx+1)%circuit_modes(M_CELL);
        }
        if(over(a,pad))tip(a,"Test input","Click to change the period of this sample clock.");
    }
    right_text(c,x+w,y+5,MONO,14,MUTED,"96 TICKS");
    y+=36;
    int ticks=x+56,width_=w-59,rows=2+b+cross;
    int pitch=(r.h-38)/rows;
    for(int t=0;t<=N;t+=8)box(c,ticks+t*width_/N,y,1,rows*pitch,t%16?0x1d3043:UI_EDGE);
    int row=0;
    const char *names[]={"A","B",cross?"Out A":"Out","Out B"};
    const Color colors[]={CYAN,LILAC,GOLD,GREEN};
    for(int i=0;i<4;i++){
        if((i==1&&!b)||(i==3&&!cross))continue;
        int yy=y+row++*pitch,base=yy+pitch-4;
        text(c,x,yy+(pitch-16)/2,MONO,14,colors[i],names[i]);
        box(c,ticks,base,width_,1,mix(UI_SHEET,colors[i],151));
        for(int t=0;t<N;t++)if(waves[i][t]){
            int x1=ticks+t*width_/N,x2=ticks+(t+1)*width_/N;
            box(c,x1,base-min_i(14,pitch-5),max_i(2,x2-x1),min_i(15,pitch-4),colors[i]);
        }
    }
}
static void part_action(App *a,Id id){
    if(a->g->s.p.sandbox||inventory(a->g,id)){
        select_tool(a,PAINT,id);
        a->shape=ROUND;a->radius=0;
    }
    else{
        int q=recipe_for(a->g,id,false);
        if(q<0)for(int i=0;i<recipe_count;i++)if(recipes[i].out.id==id){q=i;break;}
        if(q>=0){
            if(unlocked(a->g,recipes[q].tech))pick_recipe(a,q);
            else pick_tech(a,recipes[q].tech);
        }else pick_item(a,id);
    }
}
void circuit_panel(App *a,Rect r){
    Canvas *c=&a->screen;
    int x=r.x,y=r.y,h=r.h,w=bound(r.w/4,225,264);
    int mw=bound(r.w/5,180,214);
    if(!circuit_modes(a->detail))a->detail=M_DIODE;
    if(key(a,SDL_SCANCODE_LEFT)||key(a,SDL_SCANCODE_RIGHT)){
        int index=0;
        for(int i=0;i<COUNT(devices);i++)if(a->detail==devices[i])index=i;
        a->detail=devices[mod(index+(key(a,SDL_SCANCODE_LEFT)?-1:1),COUNT(devices))];
    }
    text(c,x,y,BOLD,16,MUTED,"DEVICE");
    if(!a->g->s.p.sandbox)right_text(c,x+w,y,BOLD,16,MUTED,"HELD");
    int row=(h-101)/COUNT(devices);
    for(int i=0;i<COUNT(devices);i++){
        Id id=devices[i];
        Rect tile={x,y+29+i*row,w,row-6};
        bool on=a->detail==id;
        panel_box(c,tile,on?0x1f3843:over(a,tile)?UI_HOVER:UI_SHEET,on?CYAN:over(a,tile)?BLUE:UI_EDGE);
        int cy=tile.y+tile.h/2;
        icon(c,id,x+8,cy-17,34);
        fit(c,x+52,cy-11,w-(a->g->s.p.sandbox?63:106),BOLD,18,on?CYAN:WHITE,name_of(id));
        if(!a->g->s.p.sandbox){
            char count[24];count_text(count,sizeof(count),inventory(a->g,id));
            right_text(c,x+w-12,cy-9,MONO,16,inventory(a->g,id)?GREEN:DIM,count);
        }
        if(click(a,tile))a->detail=id;
    }
    text(c,x,y+h-69,BOLD,15,MUTED,"CONNECTIONS");
    for(int i=0;i<2;i++){
        Id id=i?M_LAMP:M_WIRE;
        Rect tile={x+(w+6)*i/2,y+h-40,(w-6)/2,40};
        if(button(a,tile,name_of(id),CYAN,false)){part_action(a,id);return;}
        if(over(a,tile))tip(a,name_of(id),"%s",behavior(id));
    }
    Id id=a->detail;
    int modes=circuit_modes(id);
    if(restricted(a,id,a->paint_mode[id]))a->paint_mode[id]=LOOM_COPY;
    if(key(a,SDL_SCANCODE_UP)||key(a,SDL_SCANCODE_DOWN))
        step_mode(a,id,key(a,SDL_SCANCODE_UP)?-1:1);
    x+=w+17;
    text(c,x,y,BOLD,16,MUTED,"MODE");
    right_text(c,x+mw,y,MONO,14,DIM,"Shift + R");
    int my=y+29,step=min_i(49,(h-27)/(GATE_CROSS+1));
    for(int i=0;i<modes;i++){
        Rect box_={x,my+i*step,mw,step-5};
        if(restricted(a,id,i)){
            panel_box(c,box_,UI_DARK,UI_EDGE);
            center(c,box_,BOLD,15,DIM,"Pair   /   Sandbox only");
            if(over(a,box_))tip(a,circuit_mode(id,i),"%s",circuit_help(id,i));
        }else if(button(a,box_,circuit_mode(id,i),LILAC,i==a->paint_mode[id]))a->paint_mode[id]=i;
    }
    bool kinetic=id==M_COPY||(id==M_PUMP&&a->paint_mode[id]!=PUMP_LIFT);
    int parts_y=my+modes*step+11;
    Rect parts={x,parts_y,mw,y+h-parts_y};
    if(!kinetic&&modes<=7){
        int t=my+modes*step+18;
        box(c,x,t,mw,1,UI_EDGE);
        wrap(c,x,t+14,mw,REG,16,MUTED,"Q copies a placed device. F opens its settings. Press Tab twice to see electric pulses.");
    }
    if(id==a->material&&a->tool==PAINT&&a->hotkey>=0){
        Shortcut b=a->bar[a->hotkey];
        if(b.mode!=a->paint_mode[id]||b.turn!=a->paint_turn[id])a->hotkey=-1;
    }
    x+=mw+18;
    w=r.x+r.w-x;
    int bottom=r.y+h;
    int mode=a->paint_mode[id];
    Cell v=circuit_cell(id,mode,a->paint_turn[id]);
    fit(c,x,y-2,w-145,BOLD,25,WHITE,circuit_mode(id,mode));
    if(circuit_facing(v)>=0||id==M_MIRROR){
        char rot[44];snprintf(rot,sizeof rot,"R    %s",bearing(v));
        if(button(a,(Rect){x+w-136,y,136,32},rot,GOLD,false))circuit_tweak(a,id,false);
    }else right_text(c,x+w,y+6,MONO,15,MUTED,"ALL SIDES");
    int lines=wrap(c,x,y+43,w,REG,h<550?17:18,WHITE,circuit_help(id,mode));
    int top=y+max_i(112,lines+53);
    int panel_h=bottom-top-89;
    if(kinetic){
        Id part=kinetic_example(a,(Rect){x,top,w,panel_h},parts,v);
        if(part){part_action(a,part);return;}
    }else if(id==M_DIODE){
        int graph_h=bound(panel_h*4/10,110,158);
        diagram(a,(Rect){x,top,w,panel_h-graph_h-13},v);
        scope(a,(Rect){x,top+panel_h-graph_h,w,graph_h},v);
    }else diagram(a,(Rect){x,top,w,panel_h},v);
    for(int i=0;i<POINTS;i++)if(key(a,SDL_SCANCODE_1+i)){
        assign_shortcut(a,i,PAINT,id);
        a->selected=i+1;
    }
    int at=-1;
    for(int i=0;i<POINTS;i++){
        Shortcut q=a->bar[i];
        if(q.tool==PAINT&&q.id==id&&q.mode==mode&&q.turn==a->paint_turn[id]){at=(i+1)%10;break;}
    }
    if(at<0)text(c,x,bottom-75,REG,16,MUTED,"Press 1 to 0 to pin this setting to the hotbar.");
    else textf(c,x,bottom-75,BOLD,16,CYAN,"Pinned to %d     /     Press 1 to 0 to pin another copy.",at);
    int left=(w-9)*4/10;
    Rect starter={x,bottom-43,left,43};
    if(kinetic){
        if(over(a,starter)){
            char summary[196]={0};
            CircuitPart kit[CIRCUIT_KIT];
            int n=circuit_kit(v,a->g->s.p.sandbox,kit);
            for(int i=0;i<n;i++)if(kit[i].id){
                int count=1;
                for(int j=i+1;j<n;j++)if(kit[i].id==kit[j].id){count++;kit[j].id=M_AIR;}
                int len=(int)strlen(summary);
                snprintf(summary+len,sizeof summary-len,"%s%d %s",len?", ":"",count,name_of(kit[i].id));
            }
            tip(a,a->g->s.p.sandbox?"Place a working example":"Cost per example","%s",summary);
        }
        if(button(a,starter,"Use example",CYAN,false)){
            select_tool(a,PASTE,0);
            a->kit=v;
            notice(a->g,CYAN,"Find open space. R rotates the example. Right-click cancels.");
            return;
        }
    }else if(button(a,starter,a->g->s.p.sandbox?"Matter library":"View in pack",CYAN,false)){
        open_panel(a,a->g->s.p.sandbox?PALETTE:PACK);a->detail=id;return;
    }
    bool stock=a->g->s.p.sandbox||inventory(a->g,id);
    const char *action_=stock?"Equip device":recipe_for(a->g,id,false)<0?"View research":"View recipe";
    if(action(a,(Rect){x+left+9,bottom-43,w-left-9,43},action_,GOLD,true)||key(a,SDL_SCANCODE_RETURN))
        part_action(a,id);
}
