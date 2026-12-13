#include "app.h"

// The only state stored outside the world is the uncommitted edit. Nothing
// references the editor once the panel closes, even on a rotated blueprint.
typedef struct {
    Point to[8];
    Cell cells[8];
    int count, ice, samples;
    const char *blocked;
} Rack;

static Cell read_at(World *w,Point p){return read_cell(w,p.x,p.y);}
static Point slot(const Stencil *s,int i){return circuit_slot(s->device,s->center,i);}
static Point inlet(const Stencil *s,int i){return circuit_offset(s->device,s->center,i?1:-1,0);}
static bool on_ice(World *w,Point p){
    for(int j=-5;j<=5;j++)for(int i=-5;i<=5;i++){
        if(i*i+j*j>25)continue;
        Pos x=p.x+i,y=p.y+j;
        if(matter(w,x,y)==M_STASIS&&(matter(w,x+1,y)!=M_STASIS||matter(w,x-1,y)!=M_STASIS||
            matter(w,x,y+1)!=M_STASIS||matter(w,x,y-1)!=M_STASIS))return true;
    }
    return false;
}
void open_stencil(App *a,Point center,Cell device){
    int n=circuit_samples(device);
    if(!n||(n>1&&!a->g->s.p.sandbox))return;
    Stencil *s=&a->stencil;
    *s=(Stencil){.center=center,.device=device};
    open_panel(a,STENCIL);
    const Id recipe[4]={M_SAND,M_WATER,M_AMETHYST,M_LUMEN};
    for(int i=0;i<n;i++){
        Cell v=read_at(&a->g->w,slot(s,i));
        if(!circuit_specimen(v.id)){
            v=read_at(&a->g->w,inlet(s,i));
            if(i>=2||!circuit_specimen(v.id))v=cell(recipe[i]);
            if(n==1&&circuit_setting(device)==PUMP_FAMILY)v=cell(M_CU_DUST);
            if(n==1&&circuit_setting(device)==PUMP_HEAT)v=heated(M_GLASS,100);
            if(!a->g->s.p.sandbox){
                v=cell(v.id);
                if(!inventory(a->g,v.id))for(Id id=M_FRAME+1;id<MAT_COUNT;id++)
                    if(circuit_specimen(id)&&inventory(a->g,id)){v=cell(id);break;}
            }
        }
        s->samples[i]=v;
    }
}
static void append(Rack *r,Point pos,Cell v){
    r->to[r->count]=pos;
    r->cells[r->count++]=v;
}
static Rack quote(App *a,bool fire){
    Stencil *s=&a->stencil;
    Game *g=a->g;
    World *w=&g->w;
    Rack r={0};
    bool lab=g->s.p.sandbox;
    Cell v=read_at(w,s->center);
    int n=circuit_samples(v);
    if(!n||v.id!=s->device.id||v.vx!=s->device.vx||(!lab&&(n!=1||fire)))
        return (Rack){.blocked="Scan the device again"};
    if(!lab&&!check_range(a,s->center.x,s->center.y))return (Rack){.blocked="Move closer to the sorter"};
    if(on_ice(w,s->center))return (Rack){.blocked="This device is frozen. Clear the nearby time ice."};
    for(int i=0;i<n;i++){
        Point p=slot(s,i);
        Cell old=read_at(w,p),next=s->samples[i];
        if(!circuit_specimen(next.id))return (Rack){.blocked="Choose a sample for every slot"};
        bool frozen=on_ice(w,p);
        if(!frozen)r.ice=1;
        if(!memcmp(&old,&next,sizeof old))continue;
        if(old.id==M_FRAME||old.id==M_STASIS||old.id==M_COPY)
            return (Rack){.blocked="A device or time ice blocks a sample slot"};
        if(!lab){
            if(!check_range(a,p.x,p.y))return (Rack){.blocked="Move closer to the samples"};
            if(old.id)return (Rack){.blocked="Remove the old sample before replacing it"};
            if(inventory(g,next.id)<1)return (Rack){.blocked="Collect the selected sample first"};
            next=deposited(cell(next.id));
        }else if(old.id&&!frozen)return (Rack){.blocked="Clear the occupied slot before adding a sample"};
        append(&r,p,next);
        r.samples++;
    }
    if(r.ice){
        Point p=slot(s,-1);
        if(read_at(w,p).id)return (Rack){.blocked="Clear the time ice socket marked with a diamond"};
        if(!lab&&!check_range(a,p.x,p.y))return (Rack){.blocked="Move closer to the time ice socket"};
        if(!lab&&inventory(g,M_STASIS)<1)return (Rack){.blocked="Collect 1 time ice for the sample rack"};
        append(&r,p,cell(M_STASIS));
    }
    if(fire){
        if(v.aux)return (Rack){.blocked="Wait for the device to cool"};
        int inputs=n==4?2:1;
        for(int i=0;i<inputs;i++){
            Point p=inlet(s,i);
            Cell old=read_at(w,p);
            if(on_ice(w,p))return (Rack){.blocked="Thaw the inlet first"};
            if(old.id){
                if(n==4&&old.id!=s->samples[i].id)return (Rack){.blocked="An input contains the wrong material"};
                if(n==1&&rigid(old.id))return (Rack){.blocked="Remove the solid at the inlet"};
                append(&r,p,old);
                continue;
            }
            Cell test=s->samples[i];
            if(n==1&&rigid(test.id)){
                int mode=circuit_setting(v);
                if(mode==PUMP_SORT)return (Rack){.blocked="Choose a loose sample or add a grain to the inlet"};
                Id base=mat[test.id].base;
                test=mode==PUMP_FAMILY&&base?cell(base-1):heated(M_SAND,test.t);
            }
            append(&r,p,test);
        }
        if(n==1){
            // Include the empty outlet in the edit so undo removes the
            // routed particle as well as restoring the original inlet.
            Cell input=r.cells[r.count-1],sample=s->samples[0];
            int mode=circuit_setting(v);
            bool match=input.id==sample.id;
            if(mode==PUMP_FAMILY&&mat[sample.id].base)match=mat[input.id].base==mat[sample.id].base;
            if(mode==PUMP_HEAT)match=input.t>=sample.t;
            Point out=circuit_offset(v,s->center,match,!match);
            if(read_at(w,out).id)return (Rack){.blocked="Clear the selected outlet first"};
            append(&r,out,cell(M_AIR));
        }
        v.aux=12;v.vy=0;
        append(&r,s->center,v);
    }
    if(!r.count)return (Rack){.blocked="Samples match the rack"};
    return r;
}
static void apply_stencil(App *a,bool fire){
    Game *g=a->g;
    Rack r=quote(a,fire);
    if(r.blocked)return;
    if(g->s.p.sandbox){
        if(!edit_stencil(a,a->stencil.center,r.to,r.cells,r.count))return;
    }else{
        // A field rack can only install a missing sample and a single ice
        // support. Check the whole bill and all pages before paying either.
        for(int i=0;i<r.count;i++){
            Point p=r.to[i];
            if(!at(&g->w,p.x,p.y)||matter(&g->w,p.x,p.y)||inventory(g,r.cells[i].id)<1)return;
        }
        for(int i=0;i<r.count;i++){
            put(&g->w,r.to[i].x,r.to[i].y,r.cells[i]);
            --g->s.p.amount[r.cells[i].id];
        }
    }
    open_panel(a,CLOSED);
    if(fire){
        a->paused=true;a->step=true;
        notice(g,CYAN,"One pulse. Press P to run or undo the test.");
    }else notice(g,CYAN,g->s.p.sandbox?"Samples set. F edits the rack.":"Samples installed from your pack");
    chime(g,SND_CLICK);
}
static void palette(App *a,Rect r){
    Canvas *c=&a->screen;
    Stencil *s=&a->stencil;
    Cell *sample=&s->samples[s->slot];
    bool lab=a->g->s.p.sandbox;
    char title[64];
    if(lab)snprintf(title,sizeof title,"Find a material for %c",'A'+s->slot);
    else snprintf(title,sizeof title,"Search your pack");
    search_field(a,(Rect){r.x,r.y,r.w,36},title);
    int step=(r.w+4)/6;
    for(int i=0;i<=STATE_COUNT;i++){
        if(button(a,(Rect){r.x+step*i,r.y+44,step-4,30},i?states[i-1]:"All",CYAN,a->tab==i)){
            a->tab=i;a->scroll=0;
        }
    }
    Id list[MAT_COUNT];
    int count=0;
    for(Id id=M_FRAME+1;id<MAT_COUNT;id++){
        if(!circuit_specimen(id)||(a->tab&&a->tab!=mat[id].state+1))continue;
        if(!lab&&!inventory(a->g,id)&&id!=sample->id)continue;
        if(matches(mat[id].name,a->search))list[count++]=id;
    }
    int rows=(r.h-113)/44;
    int columns=2,rh=(r.h-113)/rows,rw=(r.w-8)/columns;
    Rect view={r.x,r.y+84,r.w,rh*rows};
    scroll_bar(a,view,(count+columns-1)/columns,rows,&a->scroll);
    for(int n=0;n<rows*columns;n++){
        int j=n+a->scroll*columns;
        if(j>=count)break;
        Id id=list[j];
        Rect row={view.x+n%columns*rw,view.y+n/columns*rh,rw-5,rh-4};
        bool sel=sample->id==id;
        panel_box(c,row,sel?0x194149:over(a,row)?UI_HOVER:UI_SHEET,sel?CYAN:UI_EDGE);
        icon(c,id,row.x+7,row.y+(row.h-28)/2,28);
        fit(c,row.x+42,row.y+(row.h-19)/2,row.w-51,BOLD,16,sel?CYAN:WHITE,mat[id].name);
        if(over(a,row)){
            if(lab)tip(a,mat[id].name,"%s   /   %d C",states[mat[id].state],mat[id].temp);
            else tip(a,mat[id].name,"%d held   /   %d C",inventory(a->g,id),mat[id].temp);
        }
        if(click(a,row))*sample=cell(id);
    }
    if(!count)center(c,view,BOLD,18,MUTED,lab?"No match. Try another search.":"No matching samples in your pack");
    textf(c,r.x,r.y+r.h-21,MONO,14,MUTED,"%d materials    /    %d - %d",count,
        count?1+a->scroll*columns:0,min_i(count,(a->scroll+rows)*columns));
    if(button(a,(Rect){r.x+r.w-94,r.y+r.h-27,94,27},"Clear",CYAN,false)){
        a->tab=a->scroll=0;a->editing=false;a->search[0]=0;
    }
}
static void samples(App *a,Rect r){
    Stencil *s=&a->stencil;
    Canvas *c=&a->screen;
    int n=circuit_samples(s->device);
    if(!a->editing){
        if(key(a,SDL_SCANCODE_TAB))s->slot=mod(s->slot+(a->in.shift?-1:1),n);
        for(int i=0;i<n;i++)if(key(a,SDL_SCANCODE_1+i))s->slot=i;
    }
    int gap=n==1?0:28,step=(r.w-gap+6)/n;
    for(int i=0;i<n;i++){
        Rect q={r.x+i*step+(i>=2?gap:0),r.y,step-6,r.h};
        if(n==1)q.w=r.w;
        Cell v=s->samples[i];
        Color accent=i<2?CYAN:LILAC;
        bool sel=i==s->slot;
        panel_box(c,q,sel?mix(UI_SHEET,accent,40):over(a,q)?UI_HOVER:UI_SHEET,sel?accent:UI_EDGE);
        if(sel)box(c,q.x+1,q.y+1,q.w-2,3,accent);
        int dx=q.x+10;
        if(n==1){
            icon(c,v.id,dx+1,q.y+15,55);
            text(c,dx+68,q.y+12,MONO,15,accent,"REFERENCE");
            fit(c,dx+68,q.y+38,q.w-174,BOLD,22,WHITE,mat[v.id].name);
            char t[24];snprintf(t,sizeof t,"%d C",v.t);
            right_text(c,q.x+q.w-14,q.y+33,MONO,19,GOLD,t);
        }else{
            icon(c,v.id,dx,q.y+12,32);
            textf(c,dx+40,q.y+10,MONO,15,accent,"%c  %s",'A'+i,i<2?"IN":"OUT");
            char value[20];snprintf(value,sizeof value,"%d C",v.t);
            fit(c,dx+40,q.y+29,q.w-56,MONO,14,MUTED,value);
            fit(c,dx,q.y+54,q.w-18,BOLD,16,WHITE,mat[v.id].name);
        }
        if(click(a,q))s->slot=i;
    }
    if(n==4)center(c,(Rect){r.x+r.w/2-16,r.y,32,r.h},BOLD,26,GOLD,">");
}
static void temperature(App *a,Rect r){
    Stencil *s=&a->stencil;
    Cell *v=&s->samples[s->slot];
    Canvas *c=&a->screen;
    if(!a->g->s.p.sandbox){
        fit(c,r.x,r.y+6,r.w,REG,17,MUTED,"Field samples use their own temperature. Remove a sample to swap it.");
        return;
    }
    int end=r.x+r.w;
    textf(c,r.x,r.y+7,BOLD,17,WHITE,"Sample %c    %d C",'A'+s->slot,v->t);
    const char *label[]={"-100","-10","-1","+1","+10","+100"};
    static const int delta[]={-100,-10,-1,1,10,100};
    int step=(r.w-229)/6;
    for(int i=0;i<6;i++)
        if(button(a,(Rect){end-75-(6-i)*step,r.y,step-4,32},label[i],i<3?BLUE:GOLD,false))
            v->t=bound(v->t+delta[i],-273,9000);
    if(button(a,(Rect){end-74,r.y,74,32},"Reset",MUTED,false))v->t=mat[v->id].temp;
}
static void map(App *a,Rect r){
    Stencil *s=&a->stencil;
    Canvas *c=&a->screen;
    int n=circuit_samples(s->device);
    Point ice=slot(s,-1),mid={(ice.x+s->center.x)/2,(ice.y+s->center.y)/2};
    bool horizontal=ice.y==s->center.y;
    int cols=horizontal?13:9,rows=horizontal?9:13;
    int z=min_i((r.w-14)/cols,(r.h-14)/rows);
    int x0=r.x+(r.w-z*cols)/2,y0=r.y+(r.h-z*rows)/2;
    panel_box(c,r,UI_DARK,UI_EDGE);
    for(int j=0;j<rows;j++)for(int i=0;i<cols;i++){
        int x=x0+i*z,y=y0+j*z;
        Point at={mid.x+i-cols/2,mid.y+j-rows/2};
        Cell cell=read_at(&a->g->w,at);
        Color bg=cell.id?mix(UI_DARK,mat[cell.id].color,160):0x132132;
        box(c,x,y,z-1,z-1,bg);
        if(at.x==ice.x&&at.y==ice.y){
            int u=x+z/2,v=y+z/2,d=z/2-1;
            line(c,u-d,v,u,v-d,CYAN);line(c,u,v-d,u+d,v,CYAN);
            line(c,u+d,v,u,v+d,CYAN);line(c,u,v+d,u-d,v,CYAN);
        }
        for(int k=0;k<n;k++){
            Point p=slot(s,k);
            if(at.x!=p.x||at.y!=p.y)continue;
            Color ink=k<2?CYAN:LILAC;
            box(c,x,y,z-1,z-1,mix(UI_DARK,mat[s->samples[k].id].color,96));
            border(c,x,y,z-1,z-1,s->slot==k?WHITE:ink);
            char t[2]={(char)('A'+k),0};
            Rect q={x,y,z-1,z-1};
            center(c,q,MONO,min_i(16,z-3),WHITE,t);
            if(click(a,q))s->slot=k;
        }
        if(at.x==s->center.x&&at.y==s->center.y){
            box(c,x,y,z-1,z-1,mat[s->device.id].color);
            int u=x+z/2,v=y+z/2,d=z/3;
            Point f=circuit_offset(s->device,(Point){0,0},1,0);
            int dx=f.x,dy=f.y;
            line(c,u-d*dx,v-d*dy,u+d*dx,v+d*dy,UI_DARK);
            for(int k=-1;k<=1;k+=2)line(c,u+k*d*dy,v-k*d*dx,u+d*dx,v+d*dy,UI_DARK);
        }
        Point signal=circuit_offset(s->device,s->center,0,n==4?1:-1);
        if(at.x==signal.x&&at.y==signal.y)border(c,x,y,z-1,z-1,GOLD);
        if(over(a,(Rect){x,y,z,z})){
            if(at.x==signal.x&&at.y==signal.y)tip(a,"Pulse here","Feed a signal from this side.");
            else tip(a,mat[cell.id].name,"%d C   /   World %lld, %lld",cell.t,(long long)at.x,(long long)at.y);
        }
    }
}
static void instructions(App *a,Rect r){
    Stencil *s=&a->stencil;
    Canvas *c=&a->screen;
    bool pair=circuit_samples(s->device)==4;
    int mode=circuit_setting(s->device);
    const char *guide=pair?"A and B must touch the two sides. A pulse replaces them with C and D at their sample temperatures.":
        mode==PUMP_SORT?"A matching grain goes straight ahead. Other grains turn right. Feed material from behind.":
        mode==PUMP_FAMILY?"Every form of this metal goes straight ahead. Other grains turn right. Nonmetal samples match by name.":
        "Grains at or above the reference temperature go straight ahead. Cooler grains turn right.";
    int x=r.x,y=r.y+6;
    text(c,x,y,MONO,15,CYAN,"TIME ICE");
    y+=23;
    wrap(c,x,y,r.w,REG,17,WHITE,guide);
    const Color ink[]={CYAN,GOLD,LILAC};
    const char *legend[]={"Diamond    Ice socket","Gold edge   Pulse here","Arrow         Device direction"};
    for(int i=0;i<3;i++){
        int yy=r.y+r.h-75+i*24;
        box(c,x,yy+6,7,7,ink[i]);
        fit(c,x+14,yy,r.w-14,BOLD,16,i==1?GOLD:MUTED,legend[i]);
    }
}
void stencil_panel(App *a,Rect r){
    Stencil *s=&a->stencil;
    Canvas *c=&a->screen;
    bool lab=a->g->s.p.sandbox;
    int n=circuit_samples(s->device);
    if(!n){open_panel(a,CLOSED);return;}
    int w=(r.w*44)/100;
    palette(a,(Rect){r.x,r.y,w,r.h});
    box(c,r.x+w+12,r.y,1,r.h,UI_EDGE);
    r.x+=w+26;r.w-=w+26;
    const char *bearing[]={"East","South","West","North"};
    int x=r.x,y=r.y,end=x+r.w,bottom=y+r.h;
    textf(c,x,y+1,BOLD,23,WHITE,"%s    /    %s",circuit_mode(s->device.id,circuit_setting(s->device)),bearing[circuit_facing(s->device)]);
    right_text(c,end,y+6,MONO,14,MUTED,n==4?"1 - 4    SELECT SLOT":"SORTER");
    samples(a,(Rect){x,y+42,r.w,86});
    temperature(a,(Rect){x,y+139,r.w,32});
    int size=bottom-87-(y+185),map_width=min_i(r.w/2,max_i(220,size));
    map(a,(Rect){x,y+185,map_width,size});
    instructions(a,(Rect){x+map_width+16,y+185,r.w-map_width-16,size});
    Rack q=quote(a,false);
    char text_[142];
    if(q.blocked)snprintf(text_,sizeof text_,"%s",q.blocked);
    else if(lab)snprintf(text_,sizeof text_,"%s   /   Apply changes as one edit",q.ice?"Add time ice":"Time ice in place");
    else if(q.samples)snprintf(text_,sizeof text_,"Cost    1 %s%s",mat[s->samples[0].id].name,q.ice?"    +    1 time ice":"");
    else snprintf(text_,sizeof text_,"Cost    1 time ice");
    fit(c,x,bottom-76,r.w,REG,17,q.blocked?MUTED:CYAN,text_);
    int bx=x;
    if(button(a,(Rect){bx,bottom-44,104,43},"Circuits",MUTED,false)){
        choose_circuit(a,s->device.id);return;
    }
    bx+=113;
    if(lab){
        Rack probe=quote(a,true);
        Rect test={bx,bottom-44,(r.w-122)/2,43};
        if(action(a,test,"One pulse",LILAC,!probe.blocked)){apply_stencil(a,true);return;}
        if(over(a,test))tip(a,"Test one tick","%s",probe.blocked?probe.blocked:"Insert missing inputs, apply the samples and pause after one pulse.");
        bx+=test.w+9;
    }
    if(action(a,(Rect){bx,bottom-44,end-bx,43},lab?"Apply samples":"Pay & install",CYAN,!q.blocked))
        apply_stencil(a,false);
}

// The template spends actual pack stock. The same positions drive preview
// and placement, including the free space a piston or grain must move into.
void place_example(App *a,bool commit){
    Game *g=a->g;
    Cell v=circuit_rotate(a->kit,a->dir);
    CircuitPart kit[CIRCUIT_KIT];
    int n=circuit_kit(v,g->s.p.sandbox,kit);
    if(!n)return;
    Point origin={a->wx,a->wy},dest[CIRCUIT_KIT];
    Cell cells[CIRCUIT_KIT];
    int cost[MAT_COUNT]={0},total=0;
    int z=a->cam.zoom;
    char message[112]={0};
    for(int i=0;i<n;i++){
        Point p=circuit_offset(v,origin,kit[i].forward,kit[i].right);
        Id id=kit[i].id;
        cells[i]=i?cell(id):v;
        dest[i]=p;
        bool occupied=!at(&g->w,p.x,p.y)||matter(&g->w,p.x,p.y);
        bool close=check_range(a,p.x,p.y);
        if(id){cost[id]++;total++;}
        if(!message[0]){
            if(occupied)snprintf(message,sizeof message,"Find clear space for this example");
            else if(!close)snprintf(message,sizeof message,"Move closer to build");
        }
        if(!commit){
            int x=sx(a,p.x),y=sy(a,p.y);
            Color ink=occupied||!close?RED:id?mat[id].color:CYAN;
            if(id)shade(&a->screen,x,y,z,z,ink,212);
            if(!id||occupied||i==0)border(&a->screen,x,y,z,z,i==0&&!occupied?WHITE:ink);
        }
    }
    if(!message[0]&&on_ice(&g->w,origin))snprintf(message,sizeof message,"Find a site outside the time ice field");
    if(!g->s.p.sandbox)for(Id id=M_FRAME+1;id<MAT_COUNT&&!message[0];id++){
        if(inventory(g,id)<cost[id])
            snprintf(message,sizeof message,"Need %d more %s",cost[id]-inventory(g,id),name_of(id));
    }
    if(!commit){
        if(a->in.ui)return;
        if(!message[0])snprintf(message,sizeof message,"%d pixels   /   %s",total,
            g->s.p.sandbox?"R to rotate":"Click to pay from pack");
        tip(a,circuit_mode(v.id,circuit_setting(v)),"%s",message);
        return;
    }
    if(message[0]){notice(g,GOLD,"%s",message);return;}
    if(g->s.p.sandbox){
        if(!edit_stencil(a,origin,dest,cells,n))return;
    }else{
        for(int i=0;i<n;i++)if(cells[i].id){
            put(&g->w,dest[i].x,dest[i].y,deposited(cells[i]));
            --g->s.p.amount[cells[i].id];
        }
    }
    chime(g,SND_CLICK);
    if(circuit_samples(v))notice(g,CYAN,"Shift + %s near the device to edit its samples",binding(a,"Scan"));
    else notice(g,CYAN,"%s   /   %d pixels placed",circuit_mode(v.id,circuit_setting(v)),total);
}
