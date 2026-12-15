#include "process_labs.h"

static const ProcessSite lamp[]={
    {0,0,B_CRATE},{1,0,B_BELT},{2,0,B_KILN,0,0,M_PHOSPHOR,M_SLAG},
    {3,0,B_BELT,0,M_PHOSPHOR},{4,0,B_CRATE}
};
static const ProcessSite amber[]={
    {0,0,B_CRATE},{0,1,B_OUTLET,1,M_RESIN},
    {2,4,B_PUMP,0,M_PHOTON_GEL},{3,4,B_PIPE,0,M_PHOTON_GEL},
    {4,4,B_PIPE,0,M_PHOTON_GEL},{5,4,B_CRATE}
};
static const ProcessSite reef[]={
    {0,1,B_PUMP,0,M_PLANKTON},{1,1,B_PIPE,0,M_PLANKTON},{2,1,B_PIPE,0,M_PLANKTON},
    {3,0,B_HOPPER,1,M_SALT},{3,1,B_WASHER,0,0,M_CORAL,M_PLANKTON},
    {4,1,B_BELT,0,M_CORAL},{5,1,B_BELT,0,M_CORAL},{6,1,B_CRATE}
};
static const ProcessSite logic[]={
    {0,2,B_CRATE},{1,2,B_BELT},{2,2,B_ASSEMBLER,0,0,M_ELECTRUM_GEL,M_ELECTRUM},
    {3,2,B_PIPE,0,M_ELECTRUM_GEL},{4,2,B_PIPE,0,M_ELECTRUM_GEL},{5,2,B_PIPE,0,M_ELECTRUM_GEL},
    {6,2,B_ASSEMBLER,0,0,P_CIRCUIT,M_ELECTRUM_GEL},{6,1,B_BELT,1},{6,0,B_CRATE,1},
    {7,2,B_BELT,0,P_CIRCUIT},{8,2,B_CRATE}
};
static const ProcessSite archive[]={
    {0,2,B_CRATE},{1,2,B_BELT},{2,2,B_CHEM,0,0,M_BIOGEL,M_NECTAR},
    {3,2,B_PIPE,0,M_BIOGEL},{4,2,B_PIPE,0,M_BIOGEL},{5,2,B_PIPE,0,M_BIOGEL},
    {6,2,B_SYNTH,0,0,M_SHARD,M_STARDUST},{6,1,B_BELT,1,M_STARDUST},{6,0,B_CRATE,1},
    {7,2,B_BELT,0,M_SHARD},{8,2,B_CRATE},{6,3,B_BELT,1,M_HIVE},{6,4,B_CRATE},
    {4,0,B_FUSION}
};

const ProcessLab processes[PROCESS_COUNT]={
    {"Ash to light",
     "Place a right-facing wooden belt in the gap after the left crate. Watch the kiln turn slag, ash and glass into phosphor.",
     "Load the left crate with 2 Slag, 1 Ash and 1 Glass per batch. The clay kiln makes 6 Phosphor. Collect it in the right crate.",
     M_PHOSPHOR,M_PHOSPHOR,24,B_KILN,lamp,COUNT(lamp),-3,1},
    {"Amber spill",
     "Sprinkle phosphor over the orange pool near the pump. It takes only Sun jelly. Try water after the crate fills.",
     "Build a shallow tank below the outlet, against the pump's left edge. Load Amber resin in the upper crate. Add Phosphor to the pool.",
     M_PHOSPHOR,M_PHOTON_GEL,48,B_PUMP,amber,COUNT(amber),-2,-3},
    {"Coral nursery",
     "Drop Rock salt into the funnel over the hopper. The pump supplies live plankton. Try a pinch of salt directly in the pond.",
     "Put the left pump against Starlight plankton. Drop Rock salt into the hopper above the sluice. Collect Glass coral at the right.",
     M_SALT,M_CORAL,24,B_WASHER,reef,COUNT(reef),-2,0},
    {"Wet logic",
     "Click the right steam assembler. Choose the Logic board recipe that uses Flux gel. The top crate supplies the other parts.",
     "Feed 2 Electrum, 2 Sun jelly, 1 Brine and 1 Steam on the left. Feed 2 wafers, 2 wire and 1 Steam per batch above.",
     M_ELECTRUM_GEL,P_CIRCUIT,24,B_ASSEMBLER,logic,COUNT(logic),-4,-1},
    {"Living memory",
     "Click the stellar ring above the pipes. In Load, add Heavy water. The two belts on the right separate shards from amber.",
     "Fuel the stellar ring with Heavy water. Put equal amounts of Nectar and Starlight plankton on the left, Stardust on top. Amber leaves below.",
     M_STARDUST,M_SHARD,16,B_SYNTH,archive,COUNT(archive),-4,-1}
};
int process_recipe(const ProcessSite *s){
    if(s->product)for(int i=0;i<recipe_count;i++){
        const Recipe *q=&recipes[i];
        if(q->machine==s->kind&&q->out.id==s->product&&q->in[0].id==s->first)return i;
    }
    return STATION_INPUTS;
}
static Building *site(Game *g,const ProcessLab *p,int x,int y){
    return building_at(g,(p->x+x)*TILE,(p->y+y)*TILE);
}
int process_output(Game *g,int n){
    if(n<0||n>=PROCESS_COUNT)return 0;
    const ProcessLab *p=processes+n;
    int result=0;
    for(int i=0;i<p->count;i++){
        const ProcessSite *s=p->sites+i;
        if(s->kind!=B_CRATE)continue;
        Building *b=site(g,p,s->x,s->y);
        if(b&&b->kind==B_CRATE)result+=stock_count(b,p->product);
    }
    return result;
}

// Every detail is ordinary editable matter. A running lab has no special
// tick callback, hidden refill or simulated result.
static void deck(World *w,int x,int x2,int y,Id light){
    int span=x2-x+1;
    rect_cells(w,x,y,span,6,M_OBSIDIAN);
    rect_cells(w,x,y,span,2,M_PLATING);
    for(int i=x+4;i<x2-6;i+=16){
        rect_cells(w,i,y+3,9,1,M_PLASTEEL);
        rect_cells(w,i,y+3,3,1,light);
        rect_cells(w,i+4,y+5,2,3,M_STONE);
    }
    for(int i=0;i<5;i++)rect_cells(w,x+3*i,y+6+i,15-i*2,1,M_PLASTEEL);
    for(int i=0;i<5;i++)rect_cells(w,x2-14-i,y+6+i,15-i*2,1,M_PLASTEEL);
}
static void vial(World *w,int x,int y,int width,int height,Id fill,int depth){
    rect_cells(w,x,y,width,height,M_PLATING);
    rect_cells(w,x+1,y+1,width-2,height-2,M_HULL_GLASS);
    rect_cells(w,x+2,y+2,width-4,height-4,M_AIR);
    rect_cells(w,x+2,y+height-depth-2,width-4,depth,fill);
    for(int i=0;i<2;i++){
        int end=y+i*(height-3);
        rect_cells(w,x-3,end,width+6,3,M_PLASTEEL);
        rect_cells(w,x-1,end+1,width+2,1,M_OBSIDIAN);
        rect_cells(w,x+width/2-3,end+1,6,1,M_CRYSTAL);
    }
    for(int i=7;i<height-3;i+=6)rect_cells(w,x-1,y+i,3,1,M_CERAMIC);
}
static void funnel(World *w,int x,int y,int height,Id trim){
    for(int sign=-1;sign<=1;sign+=2){
        int edge=x+(sign<0?-1:16);
        line_cells(w,edge,y-1,edge+sign*height,y-height-1,1,M_HULL_GLASS);
        line_cells(w,edge+2*sign,y-1,edge+sign*(height+2),y-height-1,0,trim);
        rect_cells(w,edge+sign*(height+1)-3,y-height-2,7,2,trim);
    }
}
static void panel(World *w,int x,int y,int radius,Id rim){
    for(int j=-radius;j<=radius;j++){
        int span=(int)sqrt(radius*radius-j*j);
        rect_cells(w,x-span,y+j,2*span+1,1,M_PLASTEEL);
        if(span>2&&abs(j)<radius-1)rect_cells(w,x-span+2,y+j,2*span-3,1,M_OBSIDIAN);
        if(span>5&&abs(j)<radius-4)rect_cells(w,x-span+4,y+j,2*span-7,1,M_AIR);
    }
    for(int i=0;i<12;i++){
        double a=i*3.141592653589793/6;
        rect_cells(w,x+(int)round((radius-2)*cos(a))-1,y+(int)round((radius-2)*sin(a))-1,3,3,rim);
    }
}
static void wire(World *w,int x,int end,int y){
    rect_cells(w,x,y,end-x+1,1,M_WIRE);
    for(int i=x+8;i<=end;i+=9)rect_cells(w,i,y-1,2,3,M_LAMP);
    put(w,x,y,cell(M_CELL));
}
static void gantry(World *w,int x,int end,int y){
    rect_cells(w,x-3,y-5,end-x+7,11,M_OBSIDIAN);
    rect_cells(w,x-2,y-4,end-x+5,9,M_STONE);
    rect_cells(w,x-1,y-2,end-x+3,5,M_OBSIDIAN);
    for(int i=x;i<=end-5;i+=28) {
        rect_cells(w,i,y-10,5,7,M_PLATING);
        rect_cells(w,i+2,y-10,1,6,M_OBSIDIAN);
    }
    wire(w,x,end,y);
}
static void post(World *w,int x,int y,int end,Id light){
    rect_cells(w,x-2,y,5,end-y,M_OBSIDIAN);
    rect_cells(w,x-1,y,3,end-y,M_PLATING);
    for(int j=y+3;j<end-2;j+=9)rect_cells(w,x-1,j,3,1,light);
}
static void crystal(World *w,int x,int y,int h,Id stone){
    for(int j=0;j<h;j++){
        int r=min_i(h/5,min_i(j+2,h-j));
        rect_cells(w,x-r,y-j,2*r+1,1,stone);
        if(r>1)rect_cells(w,x-r+1,y-j,1,1,M_GLASS);
    }
}
static void load(Game *g,const ProcessLab *p,int x,int y,Id id,int n){
    Building *b=site(g,p,x,y);
    if(b)stock_add(b,id,n);
}

void process_lab(Game *g,int n){
    if(n<0||n>=PROCESS_COUNT||!g->s.p.sandbox)return;
    const ProcessLab *p=processes+n;
    World *w=&g->w;
    for(int i=0;i<p->count;i++){
        const ProcessSite *s=p->sites+i;
        if(n==ASH_LIGHT&&i==1)continue;
        Building *b=place(g,s->kind,(p->x+s->x)*TILE,(p->y+s->y)*TILE,s->dir,false);
        if(!b)continue;
        b->filter=s->filter;
        b->recipe=process_recipe(s);
        if(n==WET_LOGIC&&s->product==P_CIRCUIT)
            b->recipe=process_recipe(&(ProcessSite){.kind=B_ASSEMBLER,.product=P_CIRCUIT,.first=P_WAFER});
    }
    switch(n){
    case ASH_LIGHT:
        load(g,p,0,0,M_SLAG,16);load(g,p,0,0,M_ASH,8);load(g,p,0,0,M_GLASS,8);
        deck(w,-125,109,32,M_CRYSTAL);
        vial(w,-111,-20,21,52,M_SLAG,31);
        vial(w,-81,-8,17,40,M_ASH,23);
        vial(w,54,-20,31,52,M_PHOSPHOR,21);
        post(w,-42,-16,16,M_HIVE);
        post(w,26,-16,16,M_HIVE);
        rect_cells(w,-44,-17,73,4,M_PLATING);
        panel(w,-8,-27,29,M_HIVE);
        for(int sign=-1;sign<=1;sign+=2){
            line_cells(w,-8+sign*19,-42,-8+sign*2,-27,1,M_HULL_GLASS);
            line_cells(w,-8+sign*2,-27,-8+sign*19,-12,1,M_HULL_GLASS);
        }
        for(int j=-10;j<=10;j++){
            int r=10-abs(j);
            rect_cells(w,-8-r,-43+j/2,2*r+1,1,M_PHOSPHOR);
        }
        rect_cells(w,-32,32,16,2,M_HIVE);
        for(int i=-31;i<=-19;i+=5)rect_cells(w,i,32,2,2,M_OBSIDIAN);
        gantry(w,-104,89,48);
        break;
    case AMBER_SPILL:
        load(g,p,0,0,M_RESIN,96);
        deck(w,-123,121,32,M_HIVE);
        rect_cells(w,-95,-13,3,45,M_HULL_GLASS);
        rect_cells(w,0,-13,3,29,M_HULL_GLASS);
        for(int x=-92;x<0;x++){
            int floor=32-max_i(0,(-x-12)/2);
            if(floor<32)rect_cells(w,x,floor,1,32-floor,M_OBSIDIAN);
            if(floor<32)rect_cells(w,x,floor,1,2,M_HULL_GLASS);
            if(floor>24)rect_cells(w,x,24,1,floor-24,M_RESIN);
        }
        post(w,10,-38,16,M_HIVE);
        rect_cells(w,-16,-40,28,5,M_PLATING);
        rect_cells(w,-16,-39,27,2,M_OBSIDIAN);
        post(w,84,12,32,M_HIVE);
        deck(w,23,96,5,M_HIVE);
        rect_cells(w,-98,-15,9,3,M_RELIC);
        rect_cells(w,-3,-15,9,3,M_RELIC);
        vial(w,29,-42,16,47,M_LUMEN,17);
        vial(w,50,-56,21,61,M_PHOTON_GEL,41);
        vial(w,77,-31,14,36,M_LUMEN,18);
        gantry(w,-82,80,48);
        break;
    case CORAL_NURSERY:
        deck(w,-140,103,32,M_CORAL);
        rect_cells(w,-137,-8,3,40,M_HULL_GLASS);
        rect_cells(w,-32,-8,3,24,M_HULL_GLASS);
        rect_cells(w,-134,24,102,8,M_WATER);
        rect_cells(w,-134,12,102,12,M_PLANKTON);
        for(int i=0;i<8;i++){
            int x=-128+11*i;
            rect_cells(w,x,29,6,3,M_STONE);
            if(i%2)rect_cells(w,x+2,22,2,7,M_KELP);
        }
        funnel(w,16,0,24,M_CORAL);
        post(w,93,9,32,M_CORAL);
        deck(w,62,103,5,M_CORAL);
        for(int i=0;i<4;i++)crystal(w,68+9*i,4,10+i*4,M_AMETHYST);
        gantry(w,-119,75,49);
        break;
    case WET_LOGIC:
        load(g,p,0,2,M_ELECTRUM,16);load(g,p,0,2,M_PHOTON_GEL,16);
        load(g,p,0,2,M_BRINE,8);load(g,p,0,2,M_STEAM,8);
        load(g,p,6,0,P_WAFER,24);load(g,p,6,0,P_WIRE,24);load(g,p,6,0,M_STEAM,12);
        deck(w,-133,130,32,M_AMETHYST);
        vial(w,-116,-24,28,56,M_PHOTON_GEL,34);
        vial(w,94,-24,23,56,M_ELECTRUM_GEL,28);
        post(w,-75,-28,32,M_AMETHYST);
        post(w,25,-28,16,M_AMETHYST);
        rect_cells(w,-78,-45,107,35,M_PLATING);
        rect_cells(w,-76,-43,103,31,M_OBSIDIAN);
        for(int j=0;j<3;j++){
            rect_cells(w,-72,-41+j*10,95,7,M_PLASTEEL);
            rect_cells(w,-71,-40+j*10,93,5,M_OBSIDIAN);
            wire(w,-69,20,-38+j*10);
        }
        for(int i=-69;i<75;i+=21)post(w,i,38,45,M_AMETHYST);
        rect_cells(w,-76,45,161,14,M_HULL_GLASS);
        rect_cells(w,-74,47,157,10,M_ELECTRUM_GEL);
        put(w,-75,53,cell(M_CELL));
        for(int j=0;j<8;j++)rect_cells(w,-64+19*j,57,4,4,M_LAMP);
        break;
    case LIVING_MEMORY:
        load(g,p,0,2,M_NECTAR,30);load(g,p,0,2,M_PLANKTON,30);load(g,p,6,0,M_STARDUST,60);
        deck(w,-124,27,32,M_CRYSTAL);deck(w,48,113,32,M_HIVE);
        deck(w,16,64,64,M_HIVE);
        vial(w,-105,-35,25,67,M_BIOGEL,37);
        vial(w,88,-35,20,67,M_STARDUST,39);
        post(w,-13,-17,16,M_SHARD);
        post(w,28,-17,16,M_SHARD);
        rect_cells(w,-15,-20,46,4,M_PLATING);
        panel(w,8,-40,22,M_SHARD);
        for(int j=0;j<3;j++)crystal(w,-4+12*j,-32,10+(j%2)*9,M_SHARD);
        rect_cells(w,-10,-31,37,2,M_PLASTEEL);
        deck(w,-107,-20,60,M_AMETHYST);
        deck(w,69,111,60,M_CRYSTAL);
        post(w,-101,38,60,M_AMETHYST);post(w,108,38,60,M_CRYSTAL);
        for(int j=0;j<5;j++)crystal(w,-91+13*j,59,9+(3*j%5)*3,M_AMETHYST);
        for(int j=0;j<3;j++)crystal(w,77+11*j,59,11+(3*j%5)*3,M_CRYSTAL);
        break;
    default:break;
    }
}
