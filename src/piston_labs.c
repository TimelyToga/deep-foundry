#include "mechanisms.h"

const char *piston_names[4]={
    "Piston Arcade","Masks of Janus","Rain Harp","The Sandwyrm"
};
const char *piston_hints[4]={
    "The top pistons push in pairs. Bridge the gap at bottom left with wire to start the pull pistons.",
    "A moving mirror lights each mask in turn. Draw a line of mirrors from the arrow to the star to light it.",
    "Pour water into the empty middle pipes. Watch each sliding membrane release a burst of rain.",
    "Drop sand in the right cup. Cut the wire below the left cup to hold that sieve open or closed."
};
const Id piston_materials[4]={M_WIRE,M_MIRROR,M_WATER,M_SAND};

static void part(World *w,int x,int y,Id m,int mode,int turn){put(w,x,y,circuit_cell(m,mode,turn));}
static void dot(World *w,int x,int y,Id m){put(w,x,y,cell(m));}
static void row(World *w,int x,int u,int y,Id m){rect_cells(w,x,y,u-x+1,1,m);}
static void col(World *w,int x,int y,int v,Id m){rect_cells(w,x,y,1,v-y+1,m);}
static void gem(World *w,int x,int y,int r,Id m){
    for(int j=-r;j<=r;j++)row(w,x-r+abs(j),x+r-abs(j),y+j,m);
}
static void star(World *w,int x,int y,int r,Id m){
    for(int j=-r;j<=r;j++){
        int a=(r-abs(j))*(r-abs(j))/r;
        row(w,x-a,x+a,y+j,m);
    }
}

/* The clock sits four pixels above the fork midpoint. The paths
 * to a cylinder differ by half a period. Each end takes a turn moving
 * the same twelve pieces. The striped shutters pass light on one stroke. */
static void arcade(World *w){
    for(int bank=0;bank<2;bank++){
        int y=bank?34:-34;
        Id trim=bank?M_CRYSTAL:M_PETAL;
        for(int j=-27;j<=27;j++){
            int cut=max_i(0,abs(j)-18);
            row(w,-163+cut,159-cut,y+j,M_DEEPSTONE);
            if(abs(j)==26)row(w,-163+cut,159-cut,y+j,M_GLIMMER);
        }
        for(int s=-1;s<=1;s+=2){
            row(w,-134,144,y+20*s,M_LAMP);
            row(w,-134,144,y+22*s,M_GLIMMER);
            for(int i=-4;i<=4;i++){
                int x=i*32+8;
                row(w,x-9,x+9,y+24*s,trim);
                gem(w,x+15,y+24*s,1,M_ECHO);
            }
        }
        col(w,-134,y-20,y+20,M_LAMP);
        row(w,-159,-134,y-4,M_WIRE);
        part(w,-159,y-4,M_CELL,3,0);
        if(bank)row(w,-152,-142,y-4,M_AIR);
        for(int s=-1;s<=1;s+=2){
            gem(w,-147+9*s,y-9,3,bank?M_MOSS:trim);
            gem(w,-147+9*s,y+1,3,bank?M_MOSS:trim);
        }
        for(int i=-4;i<=4;i++){
            int x=i*32+8;
            for(int j=-17;j<=17;j++){
                int r=12-max_i(0,abs(j)-11);
                row(w,x-r,x+r,y+j,M_GLIMMER);
                row(w,x-r+2,x+r-2,y+j,M_RIFTSTONE);
            }
            for(int s=-1;s<=1;s+=2){
                int a=x+s*8;
                row(w,x-9,x+9,y+7*s,M_HULL_GLASS);
                row(w,x-7,x+7,y+8*s,trim);
                rect_cells(w,a-1,y-3,3,7,M_LAMP);
            }
            rect_cells(w,x-6,y-3,13,7,M_AIR);
            for(int j=-3;j<=3;j++){
                part(w,x-7,y+j,M_PUMP,bank?PUMP_PULL:PUMP_PUSH,1);
                part(w,x+7,y+j,M_PUMP,bank?PUMP_PULL:PUMP_PUSH,3);
                for(int k=-6+bank;k<=5+bank;k++)dot(w,x+k,y+j,(k+bank)%2?M_PLASTEEL:M_INSULATOR);
            }
            rect_cells(w,x-9,y-19,3,16,M_LAMP);
            rect_cells(w,x+7,y-19,3,16,M_GLIMMER);
            rect_cells(w,x-9,y+4,3,16,M_GLIMMER);
            rect_cells(w,x+7,y+4,3,16,M_LAMP);
            rect_cells(w,x-5,y-12,11,9,M_AIR);
            rect_cells(w,x-5,y+4,11,9,M_AIR);
            gem(w,x,y-13,5,M_LAMP);
            for(int k=-4;k<=4;k+=2)part(w,x+k,y+13,M_SUNSTONE,0,3);
            row(w,x-5,x+5,y+14,trim);
        }
    }
}

static void mask(World *w,int x,int y,Id rim,Id brow){
    for(int j=-39;j<=49;j++){
        int r=min_i(49,min_i(77+j,62-j));
        row(w,x-r,x+r,y+j,rim);
        row(w,x-r+3,x+r-3,y+j,M_DEEPSTONE);
        if(j>-32&&j<36)row(w,x-r+8,x+r-8,y+j,M_GLIMMER);
    }
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<=40;j++){
            int u=x+s*(50-j/2);
            row(w,u-j/2,u+j/2,y-69+j,rim);
            if(j>=8)row(w,u-j/2+4,u+j/2-4,y-69+j,M_RIFTSTONE);
            if(j>=18)row(w,u-j/2+9,u+j/2-9,y-69+j,brow);
        }
        for(int j=0;j<3;j++){
            int v=y+10+j*11;
            line_cells(w,x+24*s,v+16,x+53*s,v-6,3,M_DEEPSTONE);
            line_cells(w,x+26*s,v+14,x+54*s,v-7,1,rim);
        }
        for(int i=7;i<=39;i++){
            int u=x+s*i,v=y+8-i/3,r=min_i(8,min_i(i-7,39-i));
            col(w,u,v-r-6,v+r+4,M_RIFTSTONE);
            col(w,u,v-r-6,v-r-3,brow);
            col(w,u,v-r,v+r,M_LAMP);
            if(abs(i-23)<3)col(w,u,v-r+2,v+r-2,M_DEEPSTONE);
        }
        line_cells(w,x,y+23,x+12*s,y+30,1,M_DEEPSTONE);
        line_cells(w,x+12*s,y+30,x+18*s,y+24,1,M_DEEPSTONE);
        line_cells(w,x+9*s,y+35,x+9*s,y+42,1,rim);
    }
    row(w,x-15,x+15,y,M_LAMP);
    gem(w,x,y-23,11,rim);gem(w,x,y-23,8,M_RIFTSTONE);gem(w,x,y-23,5,brow);
    for(int j=0;j<8;j++)row(w,x-8+j,x+8-j,y+15+j,M_DEEPSTONE);
}
/* A photon turns one pixel before the mirror. The two eyes therefore
 * need separate return paths, one above the slide and one below it. */
static void janus(World *w){
    for(int s=-1;s<=1;s+=2){
        mask(w,s*103,-s,s<0?M_RUBY:M_CRYSTAL,s<0?M_OPAL:M_MOSS);
        row(w,s<0?-74:54,s<0?-54:74,-s,M_LAMP);
        part(w,53*s,-s,M_SOLAR,1,s<0?2:0);
        for(int j=0;j<3;j++)star(w,s*(138+j*12),49+j*7,6-j,M_ECHO);
        line_cells(w,-7,36,-13,36+6*s,1,M_OPAL);
        line_cells(w,2*s,-17,23*s,-38,1,M_ECHO);
        line_cells(w,23*s,-38,2*s,-59,1,M_ECHO);
    }
    star(w,0,-38,15,M_AMETHYST);star(w,0,-38,8,M_CAP);
    star(w,32,38,14,M_LAMP);
    for(int j=32;j<=44;j++)part(w,17,j,M_SOLAR,1,0);
    rect_cells(w,18,32,3,13,M_LAMP);row(w,20,32,38,M_LAMP);
    for(int j=0;j<12;j++)row(w,-13+j,13-j,58+j,j%4?M_RIFTSTONE:M_OPAL);
    part(w,0,56,M_SUNSTONE,0,3);
    part(w,0,-2,M_MIRROR,0,0);
    part(w,-8,0,M_PUMP,PUMP_SHUTTLE,1);
    row(w,-7,-2,0,M_HULL_GLASS);
    part(w,-1,0,M_MIRROR,0,1);
    row(w,-37,-9,0,M_LAMP);
    part(w,-38,0,M_CELL,3,0);
}

/* A dry slot both above and below the slide keeps droplets out of the
 * two end gaps. Only the middle pixel of the gate touches the stream. */
static void valve(World *w,int x,int y,int side,Id filter){
    rect_cells(w,x-7,y-2,15,5,M_GLIMMER);
    col(w,x,y-2,y+2,M_AIR);
    row(w,x-5,x+5,y,M_PLASTEEL);
    dot(w,x+5*side,y,M_AIR);
    dot(w,x-side,y,filter);
    part(w,x-6*side,y,M_PUMP,PUMP_SHUTTLE,side==1?1:3);
}
static void supply(World *w,int x,int y,Id m){
    rect_cells(w,x-4,y-1,4,3,M_HULL_GLASS);
    dot(w,x-2,y,m);dot(w,x-1,y,M_COPY);
}
static void harp(World *w){
    for(int i=-5;i<=5;i++){
        int x=i*28,top=-67+abs(i)*4,y=-5+abs(i)*5;
        bool manual=abs(i)<=1;
        Id trim=manual?M_OPAL:i%2?M_CAP:M_CRYSTAL;
        for(int j=top;j<=y-3;j++){
            int r=min_i(8,y-2-j);
            row(w,x-r-2,x+r+2,j,M_HULL_GLASS);
            row(w,x-r+1,x+r-1,j,manual||j<top+12?M_AIR:M_WATER);
            if(j%5)dot(w,x+r+1,j,M_GLIMMER);
            dot(w,x-r-2,j,trim);
        }
        for(int s=-1;s<=1;s+=2){
            gem(w,x+9*s,top,3,trim);
            rect_cells(w,x+9*s-1,top+4,3,3,M_GLIMMER);
        }
        if(!manual){
            row(w,x-8,x+8,top,M_HULL_GLASS);
            supply(w,x-3,top+4,M_WATER);supply(w,x+4,top+4,M_WATER);
            dot(w,x+8,top+8,M_VOID);
        }else{
            for(int s=-1;s<=1;s+=2)line_cells(w,x,top+10,x+s*4,top+6,0,trim);
        }
        valve(w,x,y,1,M_MEMBRANE);
        row(w,x-11,x-7,y,M_LAMP);
        part(w,x-12,y,M_CELL,abs(i)%4,0);
        for(int s=-1;s<=1;s+=2){
            gem(w,x+8*s,y+6,2,trim);
            line_cells(w,x+8*s,y+10,x+12*s,45,0,M_ECHO);
        }
        for(int j=0;j<14;j++){
            int r=min_i(13,16-j);
            row(w,x-r,x+r,45+j,M_RIFTSTONE);
            row(w,x-r+2,x+r-2,45+j,j>5?M_WATER:M_AIR);
            dot(w,x-r,45+j,trim);dot(w,x+r,45+j,trim);
        }
        row(w,x-3,x+3,59,M_VOID);
        col(w,x+11,46,49,M_VOID);
        gem(w,x,64,5,M_GLIMMER);gem(w,x,64,2,trim);
    }
    row(w,-160,160,71,M_GLIMMER);
    row(w,-154,154,73,M_ECHO);
}

/* Each jaw runs directly off a powder sensor. The cups end in a single
 * square so that even a small brush stroke can close the switch. */
static void wyrm(World *w){
    for(int j=-47;j<=28;j++){
        int r=min_i(86,75-j);
        row(w,-r,r,j,M_DEEPSTONE);
        row(w,-r+5,r-5,j,M_RIFTSTONE);
    }
    rect_cells(w,-50,10,101,20,M_AIR);
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<40;j++){
            int x=s*(75+j*2),y=-39-j/2;
            int r=(40-j)/2;
            col(w,x,y-r,y+r,M_RUBY);
            col(w,x+s,y-r,y+r,M_PETAL);
            if(j<35)rect_cells(w,min_i(x,x+s),y-r+2,2,2*r-3,M_CORESTONE);
        }
        for(int i=0;i<5;i++){
            int x=s*(39+i*12);
            for(int j=0;j<13;j++){
                int a=6-j/2;
                row(w,x-a,x+a,-47-j,M_GLIMMER);
            }
            gem(w,x,-58,2,M_RUBY);
        }
        for(int i=0;i<42;i++){
            int x=s*(36+i),y=-8-i/3,r=min_i(11,min_i(i,41-i));
            col(w,x,y-r-6,y+r+3,M_DEEPSTONE);
            col(w,x,y-r-6,y-r-3,M_RUBY);
            col(w,x,y-r,y+r,M_OPAL);
            if(abs(i-19)<5)col(w,x,y-r+6-abs(i-19),y+r-6+abs(i-19),M_DEEPSTONE);
        }
        gem(w,54*s,-17,2,M_CERAMIC);
        for(int i=0;i<4;i++){
            int x=s*(7+12*i),h=i==3?17:9;
            for(int j=0;j<h;j++){
                int r=5-5*j/h;
                row(w,x-r,x+r,j+10,M_POLYMER);
            }
        }
        int x=s*21;
        for(int j=-56;j<=9;j++){
            int r=min_i(10,10-j);
            row(w,x-r-2,x+r+2,j,M_GLIMMER);
            row(w,x-r,x+r,j,M_HULL_GLASS);
            row(w,x-r+1,x+r-1,j,j<-46?M_AIR:M_SAND);
        }
        row(w,x-10,x+10,-56,M_HULL_GLASS);
        supply(w,x-3,-52,M_SAND);supply(w,x+4,-52,M_SAND);
        valve(w,x,12,-s,M_SIEVE);
        col(w,x,15,29,M_AIR);
        int u=s*124;
        for(int j=-28;j<=-1;j++){
            int r=min_i(18,-j);
            row(w,u-r-2,u+r+2,j,M_OPAL);
            row(w,u-r+1,u+r-1,j,s<0&&j>=-7?M_SAND:M_AIR);
        }
        for(int a=-1;a<=1;a+=2)gem(w,u+a*19,-29,4,M_PETAL);
        part(w,u,0,M_SOLAR,3,1);
        col(w,u,1,12,M_LAMP);
        row(w,min_i(143*s,28*s),max_i(143*s,28*s),12,M_LAMP);
        for(int i=0;i<4;i++){
            int a=(92+i*17)*s;
            col(w,a,13,21+4*i,M_LAMP);
            gem(w,a,24+4*i,5,M_LAMP);
        }
    }
    for(int j=0;j<33;j++){
        int r=74-j;
        row(w,-r,r,36+j,M_GLIMMER);
        row(w,-r+5,r-5,36+j,M_DEEPSTONE);
        if(j<24)row(w,-r+9,r-9,36+j,M_AIR);
    }
    row(w,-42,42,60,M_VOID);
    for(int i=-4;i<=4;i++)gem(w,i*10,64,2,i%2?M_RUBY:M_OPAL);
    gem(w,0,-42,10,M_PETAL);gem(w,0,-42,7,M_RUBY);gem(w,0,-42,3,M_OPAL);
}
void piston_lab(Game *g,int index){
    static void (*const scenes[])(World*)={arcade,janus,harp,wyrm};
    if(g&&g->s.p.sandbox&&index>=0&&index<COUNT(scenes))scenes[index](&g->w);
}
