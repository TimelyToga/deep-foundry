#include "workshop.h"
#include "circuit.h"

const char *workshop_names[WORKSHOP_COUNT]={
    "Bucket Brigade", "The Dust Exchange", "Rain on Demand", "Clockwork Falls", "Kiln Repair",
    "Cloud Chambers", "Daylight Mine", "Iron Harvest", "Two Moons", "The Solar Crown"
};
const char *workshop_hints[WORKSHOP_COUNT]={
    "Drop purple dust into the left funnel. Follow it along the belt and up the lift to the bowl.",
    "Add stardust to the left funnel. The sorter turns gold grains down and sends purple grains straight.",
    "Pour water into the blue cup. The sensor sends pulses to open the liquid light outlet.",
    "Place a cell against the lower wire under the cyan diamond. Compare the two flow rates.",
    "Seal the gap in the right kiln with brick. Watch the loose clay inside turn into solid brick.",
    "Pour water into the right tower. Heat makes steam at the floor. Cold plates turn it back into rain.",
    "Block the beam at the arrows to stop mining. Right-click to erase the block. A lab loom refills the ore.",
    "Drop iron dust in the funnel. The magnet sends iron left on the upper belt. Sand goes right.",
    "Feed sand into the left moon. Two powered fold gates deliver it to the far side of the right moon.",
    "Connect the cyan tips with wire. Watch the second bank of emitters light the other half of the crown."
};
const Id workshop_materials[WORKSHOP_COUNT]={
    M_DUSK,M_STARDUST,M_WATER,M_CELL,M_BRICK,M_WATER,M_PLASTEEL,M_FE_DUST,M_SAND,M_WIRE
};

/* Machine positions are tile coordinates. Everything between them is
 * ordinary matter, drawn in pixels after placing the machines. */
static Building *site(Game *g,int x,int y,int kind,int dir,Id filter){
    Building *b=place(g,kind,x*TILE,y*TILE,dir,false);
    if(b)b->filter=filter;
    return b;
}
static void power(Game *g,int x,int y){
    stock_add(site(g,x,y,B_REACTOR,0,0),M_TA_DUST,16);
}
static void dot(World *w,int x,int y,Id m){put(w,x,y,cell(m));}
static void row(World *w,int x,int u,int y,Id m){rect_cells(w,x,y,u-x+1,1,m);}
static void col(World *w,int x,int y,int v,Id m){rect_cells(w,x,y,1,v-y+1,m);}
static void diamond(World *w,int x,int y,int r,Id m){
    for(int j=-r;j<=r;j++)row(w,x-r+abs(j),x+r-abs(j),y+j,m);
}
static void ring(World *w,int x,int y,int r,Id m){
    for(int i=0;i<512;i++){
        double a=i*6.2831853/512;
        dot(w,x+(int)round(r*cos(a)),y+(int)round(r*sin(a)),m);
    }
}
static void deck(World *w,int x,int u,int y,Id m){
    rect_cells(w,x,y,u-x+1,6,M_GLIMMER);
    for(int j=0;j<6;j++)row(w,x+2*j,u-2*j,y+6+j,M_DEEPSTONE);
    row(w,x,u,y,M_PLASTEEL);
    for(int j=x+5;j<=u-4;j+=10)diamond(w,j,y+3,1,m);
}
static void bowl(World *w,int x,int y,int r,int depth,Id m){
    for(int j=0;j<depth;j++){
        int span=r-max_i(0,11-j);
        for(int s=-1;s<=1;s+=2){
            int u=x+s*span;
            row(w,u-2,u+2,y-j,M_HULL_GLASS);
            dot(w,u+2*s,y-j,j%6==1?m:M_GLIMMER);
        }
    }
    row(w,x-r+10,x+r-10,y,M_HULL_GLASS);
    for(int s=-1;s<=1;s+=2)diamond(w,x+s*r,y-depth,3,m);
    deck(w,x-r+5,x+r-5,y+1,m);
}
static void funnel(World *w,int x,int y,int h,Id m){
    for(int j=1;j<=h;j++){
        int r=9+min_i(j/2,28);
        for(int s=-1;s<=1;s+=2){
            int u=x+s*r;
            row(w,u-1,u+1,y-j,M_PLASTEEL);
            dot(w,u+2*s,y-j,j%8<3?m:M_GLIMMER);
        }
    }
    for(int s=-1;s<=1;s+=2)diamond(w,x+s*(9+min_i(h/2,28)),y-h,3,m);
}
static void brigade(Game *g){
    World *w=&g->w;
    site(g,-8,0,B_HOPPER,0,0);
    for(int x=-7;x<2;x++)site(g,x,0,B_BELT,0,0);
    for(int y=0;y>=-3;y--)site(g,2,y,B_LIFT,y==-3?0:3,0);
    for(int x=3;x<6;x++)site(g,x,-3,B_BELT,0,0);
    site(g,6,-3,B_OUTLET,1,0);
    funnel(w,-120,0,61,M_AMETHYST);
    rect_cells(w,-130,-24,21,18,M_SAND);
    for(int i=-1;i<=1;i++)rect_cells(w,-128+6*(i+1),-24,4,8,M_DUSK);
    deck(w,-135,50,16,M_AMETHYST);
    for(int x=-121;x<=26;x+=45){
        rect_cells(w,x-4,28,9,34,M_GLIMMER);
        col(w,x,28,61,M_ECHO);
        for(int s=-1;s<=1;s+=2)line_cells(w,x,47,x+s*17,28,2,M_GLIMMER);
    }
    deck(w,-151,55,61,M_ECHO);
    for(int i=0;i<4;i++){
        int x=-63+i*20;
        for(int s=-1;s<=1;s+=2)line_cells(w,x,-32,x-10,-32+s*10,1,i%2?M_OPAL:M_AMETHYST);
    }
    bowl(w,113,60,49,50,M_AMETHYST);
}
static void exchange(Game *g){
    World *w=&g->w;
    site(g,-7,-1,B_HOPPER,0,0);
    for(int x=-6;x<7;x++)
        site(g,x,-1,x?B_BELT:B_SORTER,0,x?0:M_STARDUST);
    site(g,0,0,B_OUTLET,1,0);
    site(g,7,-1,B_OUTLET,1,0);
    funnel(w,-104,-16,50,M_OPAL);
    for(int i=-2;i<=2;i++)rect_cells(w,-106+6*i,-48,5,11,i%2?M_STARDUST:M_DUSK);
    deck(w,-134,-10,0,M_OPAL);
    for(int i=0;i<3;i++){
        int x=-120+33*i;
        diamond(w,x,40,17,M_GLIMMER);
        diamond(w,x,40,12,M_RIFTSTONE);
        diamond(w,x,40,8,i%2?M_AMETHYST:M_OPAL);
    }
    bowl(w,8,63,41,41,M_OPAL);
    bowl(w,120,63,42,55,M_AMETHYST);
    for(int s=-1;s<=1;s+=2){
        line_cells(w,5,-23,5+10*s,-33,2,M_OPAL);
        line_cells(w,35,-35,25,-35+10*s,2,M_AMETHYST);
    }
    for(int i=0;i<3;i++)diamond(w,69+24*i,-35,7-i,M_AMETHYST);
}
static void rain(Game *g){
    World *w=&g->w;
    site(g,-6,-1,B_SENSOR,3,M_WATER);
    site(g,4,0,B_SWITCH,0,0);
    stock_add(site(g,5,0,B_OUTLET,1,0),M_LUMEN,3000);
    funnel(w,-88,-16,48,M_SAPPHIRE);
    col(w,-88,0,8,M_WIRE);
    row(w,-88,63,8,M_LAMP);
    for(int i=0;i<5;i++){
        int x=-67+i*26;
        col(w,x,-7,7,M_WIRE);
        diamond(w,x,-11,5,M_LAMP);
        line_cells(w,x,-20,x+5,-25,1,M_CRYSTAL);
        line_cells(w,x,-20,x-5,-25,1,M_CRYSTAL);
    }
    deck(w,-126,63,12,M_CRYSTAL);
    for(int i=0;i<4;i++){
        int x=-113+i*35;
        col(w,x,24,56,M_GLIMMER);
        ring(w,x,40,10,M_ECHO);
        diamond(w,x,40,5,M_CRYSTAL);
    }
    deck(w,-126,13,56,M_CRYSTAL);
    for(int j=-3;j<=3;j++){
        int h=18-2*j*j;
        rect_cells(w,80+13*j,-24-h,14,h+8,M_ECHO);
        rect_cells(w,80+13*j,-22-h,14,h+4,M_GLIMMER);
    }
    for(int i=-2;i<=2;i++){
        int x=88+i*14;
        diamond(w,x,-31+3*abs(i),3,M_CRYSTAL);
        col(w,x,-31+3*abs(i),-19+3*abs(i),M_CRYSTAL);
    }
    rect_cells(w,86,-14,4,14,M_ECHO);
    for(int i=0;i<3;i++){
        int x=88+9*(i%2?1:-1);
        rect_cells(w,x-12,26+i*11,25,2,M_ECHO);
    }
    bowl(w,92,62,68,40,M_CRYSTAL);
    rect_cells(w,43,55,98,7,M_WATER);
}
static void clocks(Game *g){
    World *w=&g->w;
    for(int i=0;i<2;i++){
        int t=i?1:-4,y=16*t+8;
        site(g,1,t,B_SWITCH,0,0);
        stock_add(site(g,2,t,B_OUTLET,1,0),M_LUMEN,2000);
        Id m=i?M_CRYSTAL:M_OPAL;
        for(int k=0;k<5;k++){
            int x=-121+27*k;
            ring(w,x,y,11,M_GLIMMER);
            col(w,x,y-7,y+7,M_LAMP);
            row(w,x-5,x+5,y-4,M_LAMP);
            row(w,x-5,x+5,y+4,M_LAMP);
        }
        row(w,-147,15,y,M_LAMP);
        put(w,-53,y,circuit_cell(M_CELL,4,0));
        diamond(w,-157,y,5,m);
        diamond(w,4,y-9,6,i?M_MOSS:M_OPAL);
        col(w,4,y-2,y,M_WIRE);
        bowl(w,99,y+37,66,26,m);
        rect_cells(w,47,y+32,104,5,M_LUMEN);
        deck(w,-155,8,y+15,m);
    }
}
static void kilns(Game *g){
    World *w=&g->w;
    for(int i=0;i<2;i++){
        int t=i?4:-6,x=(t+1)*16;
        Building *b=site(g,t,0,B_KILN_ROOM,0,0);
        stock_add(b,M_CLAY,320);stock_add(b,M_COAL,32);
        site(g,t-1,0,B_BELT,2,M_BRICK);
        site(g,t-2,0,B_CRATE,2,0);
        rect_cells(w,x,-4,33,24,M_BRICK);
        rect_cells(w,x,0,28,16,M_AIR);
        rect_cells(w,x+2,9,24,7,M_CLAY);
        for(int j=0;j<6;j++)row(w,x-9+5*j,x+41-5*j,-5-j,M_FIREBRICK);
        rect_cells(w,x+19,-52,9,42,M_FIREBRICK);
        for(int j=0;j<5;j++)row(w,x+18,x+28,-14-j*9,M_OPAL);
        for(int j=0;j<3;j++)diamond(w,x+23-j*j,-57-j*8,3-j,M_ECHO);
        if(i){
            rect_cells(w,x+28,5,5,6,M_AIR);
            for(int s=-1;s<=1;s+=2)line_cells(w,x+39,8,x+49,8+s*9,1,M_MOSS);
        }
        rect_cells(w,x-48,16,48,4,M_FIREBRICK);
        deck(w,x-55,x+46,20,M_OPAL);
        for(int j=-3;j<=3;j++){
            int v=x-5+13*j;
            rect_cells(w,v-5,32,11,28,M_FIREBRICK);
            col(w,v,34,57,j%2?M_RUBY:M_OPAL);
        }
        deck(w,x-55,x+46,60,M_RUBY);
    }
}

/* The chiller filters only steam. A drop condenses and falls away before
 * the next cycle can freeze it. Paint through the sealed glass roof. */
static void chambers(Game *g){
    World *w=&g->w;
    for(int i=0;i<2;i++){
        int t=i?4:-6,x=t*16;
        for(int j=0;j<2;j++){
            Building *hot=site(g,t+j,3,B_HEATER,3,M_WATER);
            Building *cold=site(g,t+j,-4,B_CHILLER,1,M_STEAM);
            if(hot)hot->level=2;
            if(cold)cold->level=2;
        }
        power(g,t-3,2);
        for(int s=-1;s<=1;s+=2){
            int a=x+16+17*s;
            rect_cells(w,a-1,-48,3,96,M_HULL_GLASS);
            for(int j=-3;j<=3;j++){
                int v=a+s*(6+abs(j)*3);
                line_cells(w,a+s*3,13*j,v,15*j,1,j<0?M_SAPPHIRE:M_RUBY);
                diamond(w,v,15*j,2,j<0?M_CRYSTAL:M_OPAL);
            }
        }
        if(!i){
            rect_cells(w,x,41,32,7,M_WATER);
            for(int j=0;j<56;j++)dot(w,x+1+(7*j)%30,30-j,M_STEAM);
        }
        rect_cells(w,x-5,-68,42,4,M_SAPPHIRE);
        rect_cells(w,x-5,64,42,4,M_RUBY);
        rect_cells(w,x-48,48,16,20,M_GLIMMER);
        for(int j=0;j<3;j++)row(w,x-45,x-36,52+j*5,M_CRYSTAL);
        deck(w,x-51,x+50,68,M_OPAL);
    }
}
static void mine(Game *g){
    World *w=&g->w;
    site(g,-8,-2,B_EMITTER,0,0);
    power(g,-7,0);
    site(g,-2,0,B_POLE,0,0);
    site(g,1,-2,B_SWITCH,0,0);
    Building *drill=site(g,2,-2,B_DRILL,1,M_CU_ORE);
    if(drill)drill->level=1;
    for(int x=3;x<=7;x++)site(g,x,-2,B_BELT,0,0);
    site(g,8,-2,B_CRATE,0,0);
    put(w,0,-24,circuit_cell(M_SOLAR,1,0));
    row(w,1,15,-24,M_LAMP);
    for(int s=-1;s<=1;s+=2)
        for(int j=-1;j<=1;j+=2)
            line_cells(w,-55,-24+8*s,-55+7*j,-24+15*s,1,M_OPAL);
    for(int i=-2;i<=2;i++){
        if(!i)continue;
        int x=-55+i*19;
        for(int s=-1;s<=1;s+=2)diamond(w,x,-24+s*(11+abs(i)*4),3,M_CRYSTAL);
    }
    for(int i=0;i<6;i++){
        int x=53+17*i;
        col(w,x,-16,36,M_PLASTEEL);
        if(i<5)line_cells(w,x,-15,x+17,15,1,M_GLIMMER);
    }
    deck(w,-155,-112,-16,M_CRYSTAL);
    for(int i=0;i<3;i++)rect_cells(w,-150+13*i,-4,5,40,M_GLIMMER);
    rect_cells(w,-112,16,16,20,M_GLIMMER);
    rect_cells(w,-32,16,16,20,M_GLIMMER);
    for(int x=-155;x<=155;x++){
        int y=25+(int)(9*sin(.06*x));
        for(int j=y;j<72;j++){
            int r=abs(x-40-(int)(7*cos(j*.08)));
            Id id=r<14?M_CU_ORE:(j+(int)(8*sin(.04*x)))%21<6?M_GLIMMER:M_DEEPSTONE;
            dot(w,x,j,id);
        }
    }
    /* The sandbox loom samples copper on the left and replaces one
     * cell at the exposed edge of the shaft on the right. */
    for(int s=-1;s<=1;s+=2)
        line_cells(w,34,60,28,60+6*s,1,M_AMETHYST);
    dot(w,36,60,M_CU_ORE);
    dot(w,37,60,M_COPY);
}
static void harvest(Game *g){
    World *w=&g->w;
    Building *magnet=site(g,-1,-1,B_MAGNET,0,0);
    if(magnet)magnet->level=3;
    power(g,-2,1);
    for(int x=-2;x>=-7;x--)site(g,x,-1,B_BELT,2,0);
    site(g,-8,-1,B_OUTLET,1,0);
    site(g,0,1,B_HOPPER,0,0);
    for(int x=1;x<=6;x++)site(g,x,1,B_BELT,0,0);
    site(g,7,1,B_OUTLET,1,0);
    funnel(w,8,-16,53,M_OPAL);
    /* A four-cell throat keeps a dense pour within the magnet's
     * 32 grains per tick even at six cells of fall per tick. */
    for(int j=0;j<12;j++){
        row(w,-1-j/2,5-j,-17-j,M_PLASTEEL);
        row(w,10+j,16+j/2,-17-j,M_PLASTEEL);
    }
    col(w,-1,0,15,M_HULL_GLASS);
    col(w,16,-16,15,M_HULL_GLASS);
    rect_cells(w,-2,-56,20,22,M_SAND);
    for(int j=0;j<5;j++)row(w,0,15,-53+4*j,M_FE_DUST);
    for(int i=0;i<2;i++){
        int x=-95+32*i;
        rect_cells(w,x-5,-62,11,28,i?M_RUBY:M_SAPPHIRE);
        rect_cells(w,x-5,-37,11,7,M_PLASTEEL);
    }
    rect_cells(w,-100,-68,43,11,M_ECHO);
    for(int i=0;i<3;i++){
        int x=34+16*i;
        for(int s=-1;s<=1;s+=2){
            line_cells(w,-x,8,-x+6,8+6*s,1,M_ECHO);
            line_cells(w,x,8,x-6,8+6*s,1,M_OPAL);
        }
    }
    bowl(w,-118,61,43,53,M_ECHO);
    bowl(w,118,61,43,25,M_OPAL);
    deck(w,-45,62,32,M_ECHO);
    for(int j=0;j<3;j++){
        int x=-30+36*j;
        diamond(w,x,57,10,M_GLIMMER);
        diamond(w,x,57,6,j%2?M_OPAL:M_ECHO);
    }
}
static void moons(Game *g){
    World *w=&g->w;
    site(g,-7,0,B_HOPPER,0,0);
    site(g,-6,0,B_BELT,0,0);
    site(g,-5,0,B_WARP,0,0);
    site(g,4,0,B_WARP,0,0);
    site(g,5,0,B_LIFT,0,0);
    site(g,6,0,B_OUTLET,1,0);
    for(int s=-1;s<=1;s+=2){
        int x=96*s;
        Id m=s<0?M_AMETHYST:M_CRYSTAL;
        power(g,s<0?-9:5,-1);
        ring(w,x,0,68,m);ring(w,x,0,65,M_ECHO);
        for(int i=0;i<12;i++){
            double a=i*3.14159265/6;
            diamond(w,x+(int)(67*cos(a)),(int)(67*sin(a)),3,i%3?m:M_OPAL);
        }
        for(int j=-3;j<=3;j++){
            int y=j*9;
            line_cells(w,46*s,y,52*s,y-4,1,m);
            line_cells(w,46*s,y,52*s,y+4,1,m);
        }
    }
    funnel(w,-104,0,52,M_AMETHYST);
    rect_cells(w,-115,-32,23,8,M_DUSK);
    bowl(w,104,51,35,30,M_CRYSTAL);
    deck(w,-138,-57,16,M_AMETHYST);
    for(int j=0;j<8;j++)row(w,-148+j,-125-j,j,M_GLIMMER);
    for(int i=-2;i<=2;i++)diamond(w,0,i*26,8-2*abs(i),i%2?M_ECHO:M_OPAL);
}

/* A single clock drives each bank from the middle. The wire on the
 * right is broken. Each beam has a separate receiver on the disk. */
static void crown(Game *g){
    World *w=&g->w;
    for(int y=-65;y<=65;y++){
        int r=(int)sqrt(65*65-y*y);
        row(w,-r,r,y,M_RIFTSTONE);
        if(r>6)row(w,-r+5,r-5,y,M_GLIMMER);
    }
    for(int r=0;r<3;r++)ring(w,0,0,69+3*r,r%2?M_RUBY:M_OPAL);
    for(int j=0;j<20;j++){
        double a=j*3.14159265/10;
        diamond(w,(int)(72*cos(a)),(int)(72*sin(a)),4,j%2?M_CAP:M_OPAL);
    }
    for(int s=-1;s<=1;s+=2){
        int t=s<0?-7:6;
        power(g,t,0);
        for(int j=-4;j<4;j++){
            if(j==0)continue;
            int y=j*TILE+8;
            int d=s<0?0:2;
            site(g,t,j,B_EMITTER,d,0);
            site(g,t+s,j,B_SWITCH,d,0);
            row(w,s<0?-151:128,s<0?-129:151,y,M_LAMP);
            int r=(int)sqrt(65*65-y*y);
            int u=s*r;
            row(w,s<0?-94:u+1,s<0?u-1:94,y,M_AIR);
            put(w,u,y,circuit_cell(M_SOLAR,1,d));
            for(int k=1;k<r-6;k++){
                int a=u-s*k,h=min_i(5,min_i(k/2,(r-6-k)/2));
                col(w,a,y-h,y+h,M_LAMP);
                dot(w,a,y-h-1,M_RUBY);
                dot(w,a,y+h+1,M_OPAL);
            }
        }
        col(w,s*151,-56,56,M_LAMP);
        /* The upper and lower arms carry pulses away from the clock. */
        for(int j=-1;j<=1;j+=2)
            put(w,s*151,16*j,circuit_cell(M_DIODE,GATE_DELAY8,j<0?3:1));
        if(s<0)dot(w,-151,0,M_CELL);
        for(int j=-3;j<=3;j++)diamond(w,s*161,j*16,4,j%2?M_OPAL:M_RUBY);
    }
    diamond(w,119,8,4,M_MOSS);
    diamond(w,143,8,4,M_MOSS);
    dot(w,113,8,M_CELL);
    row(w,114,123,8,M_WIRE);
    row(w,139,151,8,M_WIRE);
    diamond(w,0,0,12,M_RUBY);
    diamond(w,0,0,8,M_OPAL);
    diamond(w,0,0,4,M_CRYSTAL);
}
void workshop(Game *g,int index){
    static void (*const scenes[])(Game*)={
        brigade,exchange,rain,clocks,kilns,chambers,mine,harvest,moons,crown
    };
    _Static_assert(COUNT(scenes)==WORKSHOP_COUNT,"Missing workshop");
    if(!g||g->s.used||!g->s.p.sandbox||index<0||index>=WORKSHOP_COUNT)return;
    scenes[index](g);
}
