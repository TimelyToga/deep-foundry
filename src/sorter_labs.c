#include "mechanisms.h"

const char *sorter_names[3]={"Twin Comets","The Metal Vaults","Solar Furnace"};
const char *sorter_hints[3]={
    "Add stardust or erase the cyan plugs under the jars. Gold flashes for stardust, violet for other grains.",
    "Try copper dust in all three towers. Only the middle tower sends both copper dust and crushed malachite right.",
    "Add sand. A slower clock heats every other grain. Sand at 300 C or hotter slides right, cooler sand left."
};
const Id sorter_materials[3]={M_STARDUST,M_CU_DUST,M_SAND};

static void dot(World *w,int x,int y,Id m){put(w,x,y,cell(m));}
static void row(World *w,int x,int u,int y,Id m){rect_cells(w,x,y,u-x+1,1,m);}
static void col(World *w,int x,int y,int v,Id m){rect_cells(w,x,y,1,v-y+1,m);}
static void gem(World *w,int x,int y,int r,Id m){
    for(int i=-r;i<=r;i++)row(w,x-r+abs(i),x+r-abs(i),y+i,m);
}
static void star(World *w,int x,int y,int r,Id m){
    for(int i=-r;i<=r;i++){
        int a=(r-abs(i))*(r-abs(i))/r;
        row(w,x-a,x+a,y+i,m);
    }
}
static void disk(World *w,int x,int y,int r,Id m){
    for(int i=-r;i<=r;i++){
        int a=(int)sqrt(r*r-i*i);
        row(w,x-a,x+a,y+i,m);
    }
}

/* The clock travels sixteen cells to the pump. At the next clock edge
 * the routed grain is still in its outlet, so a pair of powder sensors
 * can show each decision before gravity takes the grain down the ramp. */
static void sorter(World *w,int x,int y,int mode,Cell sample,Id trim){
    rect_cells(w,x-13,y-8,32,14,M_DEEPSTONE);
    rect_cells(w,x-11,y-4,29,8,M_GLIMMER);
    gem(w,x+11,y-2,4,M_ECHO);
    gem(w,x+11,y-2,3,M_RIFTSTONE);
    dot(w,x+11,y-2,M_STASIS);
    put(w,x+8,y+1,sample);
    col(w,x+1,y-9,y-1,M_AIR);
    col(w,x+1,y+1,y+6,M_AIR);
    col(w,x-1,y,y+6,M_AIR);
    dot(w,x,y,M_AIR);
    row(w,x+2,x+4,y,M_LAMP);
    col(w,x+4,y-8,y,M_LAMP);
    row(w,x+4,x+8,y-8,M_LAMP);
    put(w,x+2,y,circuit_cell(M_DIODE,GATE_PASS,2));
    dot(w,x+9,y-8,M_CELL);
    put(w,x+1,y,circuit_cell(M_PUMP,mode,2));
    put(w,x,y-1,circuit_cell(M_SOLAR,3,3));
    col(w,x,y-6,y-2,M_LAMP);
    row(w,x-14,x,y-6,M_LAMP);
    put(w,x+2,y+1,circuit_cell(M_SOLAR,3,0));
    put(w,x+3,y+1,circuit_cell(M_DIODE,GATE_PASS,0));
    /* Turn the right-hand signal down without letting the clock into it. */
    put(w,x+4,y+1,circuit_cell(M_DIODE,GATE_PASS,0));
    col(w,x+5,y+1,y+4,M_LAMP);
    row(w,x+5,x+18,y+4,M_LAMP);
    for(int i=1;i<=3;i++)gem(w,x-i*4,y-2,1,trim);
    if(mode==PUMP_HEAT){
        dot(w,x+2,y-1,M_HEATER);
        put(w,x+2,y-2,circuit_cell(M_DIODE,GATE_DELAY8,1));
        col(w,x+2,y-7,y-3,M_LAMP);
        put(w,x+2,y-8,circuit_cell(M_CELL,2,0));
    }
}

/* Keep the inlet narrow for the last few pixels so loose grains cannot
 * land in the time ice. A one-pixel partition separates the exit chutes. */
static void funnel(World *w,int x,int y,int width,Id a,Id b){
    for(int j=0;j<48;j++){
        int span=min_i(j,width);
        for(int s=-1;s<=1;s+=2){
            int u=x+1+s*(span+3),v=y-9-j;
            row(w,u-2,u+2,v,M_GLIMMER);
            dot(w,u-2*s,v,M_HULL_GLASS);
            dot(w,u+2*s,v,j%6<4?(s<0?a:b):M_PLASTEEL);
        }
    }
    for(int s=-1;s<=1;s+=2){
        int u=x+1+s*(width+3);
        gem(w,u,y-56,5,M_DEEPSTONE);
        gem(w,u,y-56,3,s<0?a:b);
        dot(w,u,y-56,M_ECHO);
    }
}
static void ramps(World *w,int x,int y,Id left,Id right){
    for(int i=0;i<26;i++){
        int v=y+6+i;
        row(w,x-i,x+i,v,M_DEEPSTONE);
        for(int s=-1;s<=1;s+=2){
            int u=x+s*i;
            if(i>4)dot(w,u-3*s,v,i%5==0?M_ECHO:M_GLIMMER);
            dot(w,u,v,s<0?left:right);
        }
    }
    gem(w,x,y+24,6,M_GLIMMER);
    gem(w,x,y+24,4,M_RIFTSTONE);
    for(int j=0;j<3;j++)for(int s=-1;s<=1;s+=2)
        line_cells(w,x,y+25+j*5,x+6*s,y+19+j*5,0,s<0?left:right);
}
static void catcher(World *w,int x,int y,int r,Id trim){
    for(int i=0;i<23;i++){
        int a=r-max_i(0,9-i);
        for(int s=-1;s<=1;s+=2){
            int u=x+s*a;
            row(w,u-1,u+1,y-i,M_HULL_GLASS);
            dot(w,u+s*2,y-i,i%6==2?trim:M_GLIMMER);
        }
    }
    row(w,x-r+8,x+r-8,y,M_HULL_GLASS);
    for(int i=0;i<7;i++)row(w,x-r+4+i,x+r-4-i,y+1+i,M_GLIMMER);
    row(w,x-r+5,x+r-5,y+2,trim);
    for(int j=-1;j<=1;j++)gem(w,x+j*7,y+5,1,trim);
    for(int s=-1;s<=1;s+=2)gem(w,x+r*s,y-22,2,trim);
}

/* The cyan plugs hold a second charge above the funnel. Erase one to
 * release that dust without touching the other jar or the pump sample. */
static void jar(World *w,int x,Id rim,Id powder){
    for(int j=1;j<=18;j++){
        int y=-62-j,r=min_i(10,min_i(j+1,25-j));
        row(w,x-r-2,x+r+2,y,M_GLIMMER);
        row(w,x-r,x+r,y,M_HULL_GLASS);
        row(w,x-r+1,x+r-1,y,j<16?powder:M_AIR);
        if(j%5==3)for(int s=-1;s<=1;s+=2)dot(w,x+s*(r+1),y,rim);
    }
    rect_cells(w,x-9,-82,19,2,M_GLIMMER);
    row(w,x-6,x+6,-82,rim);
    rect_cells(w,x-1,-62,3,3,M_STASIS);
    row(w,x-2,x+2,-61,M_STASIS);
}
static void comets(World *w){
    for(int s=-1;s<=1;s+=2){
        Id m=s<0?M_AMETHYST:M_OPAL;
        int y=s<0?-16:-6,x=102*s;
        for(int j=-2;j<=2;j++){
            int h=j*7;
            for(int k=0;k<60-7*abs(j);k++){
                int u=x+k*s,v=y+h-k*k/64;
                int r=(58-7*abs(j)-k)/15;
                col(w,u,v-r,v+r,j%2?M_GLIMMER:m);
            }
        }
        disk(w,x,y,28,M_GLIMMER);
        disk(w,x,y,25,m);
        disk(w,x,y,22,M_RIFTSTONE);
        star(w,x,y,27,m);
        star(w,x,y,15,M_ECHO);
        row(w,min_i(x,10*s),max_i(x,10*s),y,M_LAMP);
        col(w,x,y-15,y+15,M_LAMP);
        gem(w,x,y,7,M_LAMP);
        jar(w,22*s,m,s<0?M_DUSK:M_STARDUST);
        catcher(w,27*s,56,21,m);
        for(int j=0;j<5;j++){
            int u=65+j*22;
            star(w,u*s,33+(17*j)%33,3+j%3,j%2?M_ECHO:m);
            star(w,u*s,-55-(13*j)%18,3+(j+1)%4,j%2?m:M_ECHO);
        }
    }
    funnel(w,0,-10,41,M_AMETHYST,M_OPAL);
    sorter(w,0,-10,PUMP_SORT,cell(M_STARDUST),M_OPAL);
    ramps(w,0,-10,M_AMETHYST,M_OPAL);
    for(int i=0;i<8;i++)dot(w,1,-12-3*i,i%2?M_STARDUST:M_DUSK);
    for(int i=0;i<19;i++)dot(w,2*i-17,-46-abs(i-9),i%2?M_STARDUST:M_DUSK);
}

/* Each tower compares the same mixture with a different solid ingot.
 * Every family is represented by both a crushed ore and a refined dust. */
static void vaults(World *w){
    const Id metal[]={M_AU,M_CU,M_CO};
    const Id trim[]={M_OPAL,M_MOSS,M_SAPPHIRE};
    const int symbols[3][5]={
        {0x40,0xa5,0xe5,0xa5,0xa7}, /* Au */
        {0x70,0x85,0x85,0x85,0x77}, /* Cu */
        {0x70,0x87,0x85,0x85,0x77}  /* Co */
    };
    for(int i=0;i<3;i++){
        int x=(i-1)*108;
        Id m=trim[i];
        for(int s=-1;s<=1;s+=2){
            int u=x+44*s,y=s<0?-16:-6;
            for(int j=-53;j<=58;j++){
                int r=min_i(6,min_i(1+(j+53)/3,3+abs(j+12)/7));
                row(w,u-r,u+r,j,M_DEEPSTONE);
                dot(w,u-r,j,M_PLASTEEL);
                dot(w,u+r,j,M_PLASTEEL);
                if(j%7==0)row(w,u-r+1,u+r-1,j,M_GLIMMER);
            }
            gem(w,u,-55,6,M_RIFTSTONE);
            gem(w,u,-55,4,m);
            col(w,u,-68,-57,m);
            for(int j=-1;j<=1;j++)gem(w,u,y+j*16,6,m);
            for(int j=-1;j<=1;j++)gem(w,u,y+j*16,4,M_GLIMMER);
            row(w,min_i(u,x+10*s),max_i(u,x+10*s),y,M_LAMP);
            col(w,u,y-16,y+16,M_LAMP);
            for(int j=-1;j<=1;j++)gem(w,u,y+j*16,2,M_LAMP);
            catcher(w,x+s*26,55,16,s<0?M_ECHO:m);
        }
        rect_cells(w,x-49,63,99,5,M_GLIMMER);
        row(w,x-49,x+49,64,m);
        gem(w,x,47,12,M_ECHO);
        gem(w,x,47,10,M_DEEPSTONE);
        gem(w,x,47,8,metal[i]);
        for(int j=0;j<5;j++)for(int k=0;k<8;k++)
            if(symbols[i][j]&(0x80>>k))dot(w,x-4+k,45+j,M_DEEPSTONE);
        funnel(w,x,-10,23,M_ECHO,m);
        sorter(w,x,-10,PUMP_FAMILY,cell(metal[i]),m);
        ramps(w,x,-10,M_ECHO,m);
        for(int j=0;j<24;j++){
            Id id=metal[j%3]-(j%2?1:3);
            dot(w,x+1+(j<6?0:(j-15)*2),j<6?-11-4*j:-47-abs(j-15),id);
        }
    }
}

/* The heater fires once for every two pump strokes. Time ice holds a
 * real sand pixel at the threshold temperature next to the pump. */
static void furnace(World *w){
    for(int s=-1;s<=1;s+=2){
        int x=113*s,y=s<0?-16:-6;
        Id a=s<0?M_SAPPHIRE:M_RUBY,b=s<0?M_CRYSTAL:M_OPAL;
        for(int k=0;k<12;k++){
            double angle=k*3.14159265/6;
            int dx=(int)round(48*cos(angle)),dy=(int)round(48*sin(angle));
            line_cells(w,x+dx*2/3,y+dy*2/3,x+dx,y+dy,1,a);
            if(s<0){
                for(int d=-1;d<=1;d+=2){
                    int u=x+(dx*8+dy*d)/10,v=y+(dy*8-dx*d)/10;
                    line_cells(w,x+dx*7/10,y+dy*7/10,u,v,1,b);
                }
            }else gem(w,x+dx,y+dy,k%2?2:4,b);
        }
        disk(w,x,y,34,a);
        disk(w,x,y,31,M_GLIMMER);
        disk(w,x,y,27,b);
        disk(w,x,y,24,a);
        disk(w,x,y,19,M_RIFTSTONE);
        for(int j=-3;j<=3;j++){
            int r=17-abs(j)*2;
            row(w,x-r,x+r,y+4*j,M_LAMP);
        }
        col(w,x,y-14,y+14,M_LAMP);
        row(w,min_i(x,s*10),max_i(x,s*10),y,M_LAMP);
        catcher(w,s*27,56,22,b);
        for(int i=0;i<6;i++){
            int u=(68+18*i)*s;
            rect_cells(w,u-7,54,15,13,M_DEEPSTONE);
            rect_cells(w,u-5,56,11,4,a);
            row(w,u-5,u+5,63,M_LAMP);
        }
        col(w,x,y,63,M_LAMP);
        row(w,min_i(68*s,158*s),max_i(68*s,158*s),63,M_LAMP);
    }
    funnel(w,0,-10,31,M_SAPPHIRE,M_RUBY);
    sorter(w,0,-10,PUMP_HEAT,heated(M_SAND,300),M_RUBY);
    ramps(w,0,-10,M_CRYSTAL,M_OPAL);
    for(int j=0;j<8;j++)dot(w,1,-11-j*3,M_SAND);
    for(int j=-11;j<=11;j++)dot(w,1+2*j,-49+abs(j)/2,M_SAND);
}
void sorter_lab(Game *g,int index){
    static void (*const scenes[])(World*)={comets,vaults,furnace};
    if(!g||!g->s.p.sandbox||g->s.used||index<0||index>=COUNT(scenes))return;
    scenes[index](&g->w);
}
