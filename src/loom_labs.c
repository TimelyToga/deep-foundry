#include "mechanisms.h"

const char *loom_names[3]={"Stardust Saucer","The Frozen Recipe","Salt and Steam"};
const char *loom_hints[3]={
    "Place a cell between the mint arrows to print purple dust. Each pulse makes one grain per nozzle.",
    "Tap the gap between the pink arrows with liquid light. Use Shift + F nearby to change the recipe.",
    "Pour acid into the right funnel. Each pulse mixes a drop with quicklime. Steam rises and salt falls."
};
const Id loom_materials[3]={M_CELL,M_LUMEN,M_ACID};

static void dot(World *w,int x,int y,Id m){put(w,x,y,cell(m));}
static void row(World *w,int x,int end,int y,Id m){rect_cells(w,x,y,end-x+1,1,m);}
static void col(World *w,int x,int y,int end,Id m){rect_cells(w,x,y,1,end-y+1,m);}
static void gem(World *w,int x,int y,int r,Id m){
    for(int j=-r;j<=r;j++)row(w,x-r+abs(j),x+r-abs(j),y+j,m);
}
static void lens(World *w,int x,int y,int rx,int ry,Id m){
    for(int j=-ry;j<=ry;j++){
        int r=(int)(rx*sqrt(1.-(double)(j*j)/(ry*ry)));
        row(w,x-r,x+r,y+j,m);
    }
}
static void star(World *w,int x,int y,int r,Id m){
    for(int j=-r;j<=r;j++){
        int a=(r-abs(j))*(r-abs(j))/r;
        row(w,x-a,x+a,y+j,m);
    }
    dot(w,x,y,M_CERAMIC);
}

/* A single lamp strip carries the clock to the left port of each
 * downward-facing printer. Three separate strips keep the centre off. */
static void saucer(World *w){
    for(int s=-1;s<=1;s+=2){
        star(w,132*s,-64,7,M_OPAL);
        star(w,155*s,-48,4,M_ECHO);
        star(w,82*s,-69,3,M_CRYSTAL);
        star(w,149*s,6,6,M_AMETHYST);
    }
    lens(w,0,-33,63,40,M_ECHO);
    lens(w,0,-34,60,37,M_GLIMMER);
    lens(w,0,-34,57,34,M_RIFTSTONE);
    for(int j=0;j<5;j++)row(w,-29+j*2,-15+j*2,-58-j,M_ECHO);
    rect_cells(w,-63,-8,127,16,M_AIR);
    /* The cabin has three pilots. */
    for(int i=-1;i<=1;i++){
        int x=i*31,y=-46+6*abs(i);
        lens(w,x,y,11,10,M_LEAF);
        lens(w,x,y-2,10,8,M_MOSS);
        for(int s=-1;s<=1;s+=2){
            line_cells(w,x+7*s,y-6,x+10*s,y-12,0,M_MOSS);
            gem(w,x+10*s,y-12,1,M_OPAL);
            lens(w,x+5*s,y-1,3,4,M_DEEPSTONE);
            dot(w,x+5*s-1,y-3,M_CERAMIC);
        }
        row(w,x-2,x+2,y+4,M_PINE);
    }
    for(int x=-149;x<=149;x++){
        int t=-34+x*x/1080,b=-8-x*x/3600;
        col(w,x,t,b,M_DEEPSTONE);
        col(w,x,t,t+3,M_PLASTEEL);
        dot(w,x,t,M_ECHO);
        col(w,x,b-3,b-1,M_AMETHYST);
    }
    for(int s=-1;s<=1;s+=2){
        for(int i=1;i<=7;i++){
            int x=s*i*18,y=-25+i*i/5;
            lens(w,x,y,7,4,M_GLIMMER);
            lens(w,x,y,5,2,i%2?M_CRYSTAL:M_CAP);
        }
    }
    for(int bank=-1;bank<=1;bank++){
        int x=bank*80;
        rect_cells(w,x-34,-17,69,11,M_GLIMMER);
        row(w,x-31,x+31,-7,M_ECHO);
        row(w,x-31,x+31,-16,M_LAMP);
        if(bank)dot(w,x,-16,M_CELL);
        for(int i=-4;i<=4;i++){
            int u=x+7*i;
            rect_cells(w,u-2,-11,5,7,M_PLASTEEL);
            row(w,u-2,u+2,-5,M_OPAL);
            col(w,u-1,-15,-6,M_LAMP);
            dot(w,u,-7,bank?M_STARDUST:M_DUSK);
            put(w,u,-6,circuit_cell(M_COPY,LOOM_PULSE,1));
            dot(w,u,-5,M_AIR);
        }
    }
    /* Every point in the recessed slot touches the clock line, even
     * with the one-pixel circuit brush at the default zoom. */
    for(int s=-1;s<=1;s+=2)
        for(int j=-1;j<=1;j+=2)line_cells(w,s*5,-24,s*9,-24+j*4,1,M_MOSS);
    rect_cells(w,-3,-26,7,4,M_LAMP);
    rect_cells(w,-2,-25,5,2,M_AIR);
    col(w,0,-22,-16,M_LAMP);
    /* A ridged landing pad catches the three banks separately. */
    for(int x=-158;x<=158;x++){
        int t=59-min_i(24,max_i(0,24-abs(abs(x)-40))) - max_i(0,abs(x)-125);
        int b=75-x*x/1800+(int)(hash2(x/5,0,8)%4);
        col(w,x,t,b,M_DEEPSTONE);
        col(w,x,t,t+4,M_GLIMMER);
        dot(w,x,t,M_ECHO);
        if(x%13==0)gem(w,x,t+5,1,M_AMETHYST);
        if(abs(x)>40){
            int h=max_i(0,14-abs(abs(x)-80)/2);
            col(w,x,t-h,t-1,M_STARDUST);
        }
    }
}

/* Two ordinary looms feed powder into the reaction sites. The membrane
 * holds the ingredients in place but lets both liquid products fall. */
static void pair(World *w,int x,int y,Id a,Id b){
    gem(w,x,y-7,14,M_RIFTSTONE);
    gem(w,x,y-7,11,M_GLIMMER);
    gem(w,x,y-7,8,M_ECHO);
    gem(w,x,y-7,6,M_DEEPSTONE);
    rect_cells(w,x-8,y-3,17,5,M_PLASTEEL);
    dot(w,x,y-8,M_STASIS);
    dot(w,x-2,y-7,M_SAND);
    dot(w,x-1,y-7,M_DUSK);
    dot(w,x+1,y-7,a);
    dot(w,x+2,y-7,b);
    for(int s=-1;s<=1;s+=2){
        Id m=s<0?M_SAND:M_DUSK;
        dot(w,x+3*s,y,m);
        put(w,x+2*s,y,circuit_cell(M_COPY,LOOM_COPY,s<0?0:2));
        dot(w,x+s,y,m);
        dot(w,x+s,y+1,M_MEMBRANE);
        col(w,x+s,y+2,y+7,M_AIR);
        for(int k=-1;k<=1;k+=2)
            line_cells(w,x+5*s,y-7,x+8*s,y-7+k*3,1,x?M_CRYSTAL:M_CAP);
    }
    put(w,x,y,circuit_cell(M_COPY,LOOM_PAIR,0));
    dot(w,x,y+1,M_CELL);
}
static void recipe(World *w){
    for(int s=-1;s<=1;s+=2){
        for(int k=-1;k<=1;k+=2){
            line_cells(w,40*s,10*k,65*s,42*k,2,M_GLIMMER);
            line_cells(w,40*s,10*k,65*s,42*k,0,M_ECHO);
            gem(w,55*s,29*k,5,M_AMETHYST);
            gem(w,55*s,29*k,2,M_CAP);
        }
        star(w,57*s,-61,6,M_CAP);
        star(w,158*s,-50,5,M_ECHO);
        star(w,163*s,56,7,M_CRYSTAL);
    }
    for(int i=-1;i<=1;i++){
        int x=i*110,y=i?14:6,r=i?43:49;
        /* Spherical vessels, with a neck cut through the glass. */
        lens(w,x,y,r+4,r+4,M_GLIMMER);
        lens(w,x,y,r+2,r+2,M_ECHO);
        lens(w,x,y,r+1,r+1,M_HULL_GLASS);
        lens(w,x,y,r-1,r-1,M_AIR);
        for(int j=15;i&&j<r;j++){
            int a=(int)sqrt((r-1)*(r-1)-j*j);
            row(w,x-a,x+a,y+j,i<0?M_PHOTON_GEL:M_LUMEN);
        }
        for(int s=-1;s<=1;s+=2){
            int u=x+s*(r+1);
            rect_cells(w,u-4,y-10,9,21,M_DEEPSTONE);
            col(w,u,y-9,y+9,M_LAMP);
            dot(w,u,y,M_CELL);
            for(int k=-1;k<=1;k+=2)gem(w,u,y+11*k,3,M_AMETHYST);
            col(w,x+10*s,y-r-12,y-r+2,M_AMETHYST);
            col(w,x+9*s,y-r-12,y-r+2,M_HULL_GLASS);
        }
        /* Two curls of light follow the rim. Leave the vertical path
         * through the centre clear for the drops. */
        for(int s=-1;s<=1;s+=2){
            for(int j=0;j<9;j++){
                double a=.3+.135*j;
                int u=x+s*(int)((r-8)*cos(a)),v=y-(int)((r-8)*sin(a));
                gem(w,u,v,j%3==0?2:1,i<0?M_OPAL:i?M_CRYSTAL:s<0?M_CRYSTAL:M_OPAL);
            }
        }
        rect_cells(w,x-8,y-r-12,17,17,M_AIR);
        int top=y-r-11;
        Id fill=i<0?M_PHOTON_GEL:M_LUMEN;
        pair(w,x,top,i?fill:M_AIR,i?fill:M_PHOTON_GEL);
        for(int k=0;k<9;k++){
            int a=21+min_i(k,8-k)*2;
            row(w,x-a,x+a,y+r-2+k,k==2?M_AMETHYST:M_DEEPSTONE);
        }
        for(int k=-2;k<=2;k++)gem(w,x+9*k,y+r+3,1,i<0?M_OPAL:i?M_CRYSTAL:M_CAP);
    }
}

static void refinery(World *w,int x,bool full){
    /* Funnel on the left, insulated steam stack on the right. */
    for(int j=1;j<=61;j++){
        int width=min_i(54,1+max_i(0,j-3));
        row(w,x-width-4,x-width-1,-j,M_GLIMMER);
        dot(w,x-width-1,-j,M_HULL_GLASS);
        if(j%8<3)dot(w,x-width-3,-j,M_MOSS);
        dot(w,x,-j,M_HULL_GLASS);
        if(full&&j<42)row(w,x-width,x-1,-j,M_ACID);
        int r=min_i(31,1+max_i(0,j-6));
        row(w,x+r+1,x+r+4,-j,M_DEEPSTONE);
        dot(w,x+r+1,-j,M_HULL_GLASS);
        if(j%8<3)dot(w,x+r+3,-j,M_PETAL);
    }
    for(int i=0;i<=3;i++)row(w,x-61+i,x+4-i,-62+i,M_MOSS);
    rect_cells(w,x-53,-64,52,7,M_AIR);
    row(w,x+1,x+32,-60,M_VOID);
    rect_cells(w,x+1,-64,39,4,M_PLASTEEL);
    for(int i=0;i<4;i++)row(w,x+4+i*9,x+8+i*9,-63,M_PETAL);
    for(int j=-1;j<=1;j+=2)line_cells(w,x-26,-57,x-26+6*j,-63,1,M_MOSS);
    /* Quicklime stays behind a gas vent. The powder sieve on the other
     * side retains acid and passes the salt made by the same pulse. */
    rect_cells(w,x-7,0,15,2,M_PLASTEEL);
    dot(w,x-1,0,full?M_ACID:M_AIR);
    dot(w,x-1,1,M_SIEVE);
    dot(w,x+1,-1,M_VENT);
    /* Reboil any condensate that runs back down to the vent. */
    col(w,x+2,-6,-2,M_HOT_ROCK);
    dot(w,x+1,0,M_LIME);
    put(w,x+2,0,circuit_cell(M_COPY,LOOM_COPY,2));
    dot(w,x+3,0,M_LIME);
    put(w,x,0,circuit_cell(M_COPY,LOOM_REACT,0));
    col(w,x,1,12,M_LAMP);
    for(int j=0;j<6;j++){
        int u=x+45+j*3;
        col(w,u,-26+4*j,58,M_GLIMMER);
        col(w,u,-24+4*j,58,j%2?M_RUBY:M_PETAL);
    }
    lens(w,x+54,12,18,18,M_DEEPSTONE);
    lens(w,x+54,12,16,16,M_OPAL);
    lens(w,x+54,12,14,14,M_GLIMMER);
    gem(w,x+54,12,11,M_LAMP);
    row(w,x,x+54,12,M_LAMP);
    dot(w,x+22,12,M_CELL);
    /* The ribs light up only while the sensor sees a drop of acid. */
    for(int j=0;j<4;j++){
        int u=x-57+9*j;
        col(w,u,-55+j*9,33,M_LAMP);
        col(w,u+1,-54+j*9,33,M_DEEPSTONE);
        gem(w,u,-30+j*10,2,M_LAMP);
    }
    row(w,x-57,x-3,0,M_LAMP);
    put(w,x-2,0,circuit_cell(M_SOLAR,2,2));
    rect_cells(w,x-66,31,50,4,M_GLIMMER);
    row(w,x-64,x-19,32,M_MOSS);
    rect_cells(w,x+23,31,17,4,M_GLIMMER);
    row(w,x+25,x+38,32,M_PETAL);
    for(int j=0;j<25;j++){
        int r=37+min_i(j,9);
        row(w,x-14-r-2,x-14-r,58-j,M_PLASTEEL);
        row(w,x-14+r,x-14+r+2,58-j,M_PLASTEEL);
        if(full&&j<=10)row(w,x-10+j,x+10-j,58-j,M_SALT);
    }
    rect_cells(w,x-65,59,135,6,M_GLIMMER);
    row(w,x-65,x+69,59,M_ECHO);
    for(int k=-5;k<=5;k++)gem(w,x+12*k,62,1,M_OPAL);
}
static void steam(World *w){
    refinery(w,-85,true);
    refinery(w,85,false);
}
void loom_lab(Game *g,int index){
    static void (*const scenes[])(World*)={saucer,recipe,steam};
    if(g&&g->s.p.sandbox&&index>=0&&index<COUNT(scenes))scenes[index](&g->w);
}
