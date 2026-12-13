#include "annex.h"
#include "circuit.h"

const char *annex_names[ANNEX_COUNT]={
    "Midnight Express", "The Binary Choir", "Aurora Moth", "The Orrery", "Memory Palace",
    "Neon Crossroads", "The Water Organ", "Polar Inversion", "The Glass Comet", "Opal Caldera"
};
const char *annex_hints[ANNEX_COUNT]={
    "Join the two green signals with wire. The lower train will run all the way across the bridge.",
    "The center bell rings fastest. Place a cell on an outer bell rim to bypass its divider.",
    "Draw light pixels out from a wing tip. Each stripe carries its own delayed pulse.",
    "Block the beam with plasteel. Erase it to restart the planet lights. Try turning the mirror.",
    "Fill a gold cup with sand. Its tower stays lit after you empty it. Water in the blue cup resets it.",
    "Cut the wires on the left. The vertical signals still pass through every crossing.",
    "Pour water into the empty top tank. Watch the pumps pass it down the stairs.",
    "Pour water into the rising purple streams. Watch the two seas turn to mist.",
    "Pour cryogel into the comet's bright core. The contact surface turns to time ice.",
    "Pour water into the crater. Watch lava harden into obsidian under the steam."
};
const Id annex_materials[ANNEX_COUNT]={
    M_WIRE,M_CELL,M_LAMP,M_PLASTEEL,M_SAND,M_PLASTEEL,M_WATER,M_WATER,M_CRYO,M_WATER
};

static void dot(World *w,int x,int y,Id m){put(w,x,y,cell(m));}
static void part(World *w,int x,int y,Id m,int mode,int turn){put(w,x,y,circuit_cell(m,mode,turn));}
static void row(World *w,int x,int end,int y,Id m){rect_cells(w,x,y,end-x+1,1,m);}
static void col(World *w,int x,int y,int end,Id m){rect_cells(w,x,y,1,end-y+1,m);}
static void oval(World *w,int x,int y,int r,int h,Id m){
    for(int j=-h;j<=h;j++){
        int a=(int)round(r*sqrt(1.-(double)(j*j)/(h*h)));
        row(w,x-a,x+a,y+j,m);
    }
}
static void gem(World *w,int x,int y,int r,Id m){
    for(int j=-r;j<=r;j++)row(w,x-r+abs(j),x+r-abs(j),y+j,m);
}
static void glint(World *w,int x,int y,int r,Id m){
    gem(w,x,y,r/2,m);
    row(w,x-r,x+r,y,m);col(w,x,y-r,y+r,m);
}
static void feed(World *w,int x,int y,Id sample){
    rect_cells(w,x-3,y-2,4,5,M_HULL_GLASS);
    dot(w,x-1,y,sample);dot(w,x,y,M_COPY);
}
static void stars(World *w){
    for(int i=0;i<42;i++){
        uint32_t v=hash2(i,43,703);
        glint(w,(int)(v%337)-168,(int)((v>>9)%145)-76,1+(v>>23)%5,i%3?M_ECHO:M_OPAL);
    }
}

/* A pair of independent tracks. The lower one has an open circuit. */
static void express(World *w){
    oval(w,-12,-40,32,32,M_PETAL);
    for(int j=0;j<=58;j+=4){
        int r=(int)sqrt(32*32-(30-j)*(30-j));
        row(w,-12-r,-12+r,j-70,j<24?M_OPAL:M_RUBY);
        if(j>30)row(w,-12-r,-12+r,j-69,M_AIR);
    }
    for(int i=-7;i<=7;i++){
        int x=i*22,y=-9-(int)(hash2(i,4,11)%39);
        if(abs(i)<2)y=3;
        rect_cells(w,x-10,y,21,25-y,i%2?M_GLIMMER:M_RIFTSTONE);
        rect_cells(w,x-6,y-6,13,6,M_DEEPSTONE);
        col(w,x,y-18,y-7,M_PLASTEEL);
        gem(w,x,y-18,1,M_RUBY);
        for(int u=-7;u<=7;u+=4)for(int v=y+3;v<23;v+=6){
            int c=hash2(x+u,v,32)%6;
            rect_cells(w,x+u,v,2,3,c>3?M_DEEPSTONE:c==3?M_OPAL:c==2?M_CAP:M_ECHO);
        }
    }
    rect_cells(w,-165,24,331,20,M_DEEPSTONE);
    for(int y=24;y<=44;y+=10)row(w,-166,166,y,M_PLASTEEL);
    for(int i=-3;i<=3;i++){
        int x=48*i;
        for(int s=-1;s<=1;s+=2)
            line_cells(w,x,60,x+s*17,45,2,M_GLIMMER);
        rect_cells(w,x-4,53,9,15,M_GLIMMER);
        col(w,x,53,66,M_ECHO);
    }
    rect_cells(w,-167,68,335,6,M_HULL_GLASS);
    rect_cells(w,-165,64,331,4,M_WATER);
    for(int s=-1;s<=1;s+=2){
        col(w,166*s,55,68,M_HULL_GLASS);
        for(int i=0;i<3;i++)dot(w,s*(76+i*16),62,M_GEYSER);
        col(w,166*s,54,60,M_VOID);
        int y=34+5*s;
        rect_cells(w,-162,y-1,325,3,M_LAMP);
        part(w,-163*s,y,M_CELL,3,0);
    }
    rect_cells(w,-11,37,23,5,M_AIR);
    for(int s=-1;s<=1;s+=2)gem(w,s*12,39,4,M_MOSS);
    for(int s=-1;s<=1;s+=2)row(w,s*12-4,s*12+4,39,M_WIRE);
}

static void choir(World *w){
    const Id enamel[]={M_RUBY,M_AMETHYST,M_CRYSTAL};
    for(int i=-2;i<=2;i++){
        int x=i*67,y=4-abs(i)*18,r=29-abs(i)*3;
        int d=abs(i);
        Id m=enamel[d];
        for(int j=-r;j<=r;j++){
            int u=j+r;
            int a=4+(int)(.64*sqrt(u*(2*r-u)))+max_i(0,j-r/3);
            row(w,x-a,x+a,y+j,M_RIFTSTONE);
            for(int s=-1;s<=1;s+=2){
                rect_cells(w,x+s*a-1,y+j,3,1,m);
                dot(w,x+s*(a-3),y+j,M_ECHO);
            }
            if(j%6==0)row(w,x-a+5,x+a-5,y+j,M_LAMP);
        }
        int top=y-r-10;
        gem(w,x,top,7,m);gem(w,x,top,4,M_DEEPSTONE);
        part(w,x,top,M_CELL,0,0);
        col(w,x,top+1,y+r+8,M_WIRE);
        part(w,x,top+5,M_DIODE,d==2?GATE_DIV4:d?GATE_DIV2:GATE_PASS,1);
        rect_cells(w,x-r,y+r,2*r+1,3,M_LAMP);
        oval(w,x,y+r+10,6,5,M_LAMP);
        for(int s=-1;s<=1;s+=2){
            for(int j=1;j<=3;j++)glint(w,x+s*(6+j*5),y+r+13+7*j,j,m);
            line_cells(w,x+s*8,top+2,x+s*21,top-5,1,M_PLASTEEL);
        }
    }
}

/* Pulses travel out from the thorax. Each rib has its own delay chain. */
static void moth(World *w){
    for(int s=-1;s<=1;s+=2){
        for(int j=-68;j<=66;j++){
            int a=j<8?154-(j+48)*(j+48)/32:113-(j-40)*(j-40)/23;
            int b=j<8?max_i(7,-2*j-6):max_i(8,2*j-52);
            if(b>a)continue;
            for(int i=b;i<=a;i++){
                int d=min_i(a-i,i-b);
                Id m=d<3?M_AMETHYST:d<6?M_ECHO:d<11?M_GLIMMER:M_RIFTSTONE;
                if(j%8==0&&i<a-3)m=M_LAMP;
                dot(w,s*i,j,m);
            }
            if(j%8==0){
                for(int i=5;i<=b;i++)dot(w,s*i,j,M_LAMP);
                part(w,s*5,j,M_CELL,3,0);
                for(int i=0;i<mod(j/8,6);i++)part(w,s*(8+3*i),j,M_DIODE,GATE_DELAY8,s<0?2:0);
                gem(w,s*(a-4),j,2,M_LAMP);
            }
        }
        for(int j=0;j<=35;j++){
            if((-41-j)%8==0)continue;
            int u=3+j*j/26;
            dot(w,s*u,-41-j,M_OPAL);
            dot(w,s*(u+1),-41-j,M_OPAL);
        }
        gem(w,s*50,-76,4,M_CAP);
        for(int i=0;i<2;i++){
            int x=s*(i?81:109),y=i?27:-29;
            int r=i?11:19;
            for(int j=-r;j<=r;j++){
                int a=(int)sqrt(r*r-j*j);
                if((y+j)%8==0)continue;
                for(int k=-a;k<=a;k++){
                    double q=hypot(k,j)/r;
                    dot(w,x+k,y+j,q>.83?M_OPAL:q>.53?M_RUBY:q>.38?M_CRYSTAL:M_DEEPSTONE);
                }
            }
        }
    }
    oval(w,0,3,4,63,M_GLIMMER);
    for(int i=-5;i<=6;i++)gem(w,0,8*i,3,i%2?M_CRYSTAL:M_CAP);
    gem(w,0,-48,4,M_AMETHYST);
    for(int s=-1;s<=1;s+=2)gem(w,s*3,-49,1,M_OPAL);
}

static void orrery(World *w){
    stars(w);
    /* The mirror sits one step beyond the bend. Both receivers face
     * the central gap, leaving either route available after a turn. */
    for(int s=-1;s<=1;s+=2){
        int x=79,y=45*s;
        Id m=s<0?M_AMETHYST:M_SAPPHIRE;
        for(int j=-29;j<=29;j++){
            int r=(int)sqrt(29*29-j*j);
            row(w,x-r,x+r,y+j,m);
            if(j%5==0)row(w,x-r,x+r,y+j,M_LAMP);
        }
        for(int k=-66;k<=66;k++){
            int r=(int)(12*sqrt(1.-(k*k)/(66.*66)));
            if(abs(k)>28)dot(w,x+k,y-r-k/5,M_ECHO);
            dot(w,x+k,y+r-k/5,M_OPAL);
        }
        col(w,x,y-25,y+25,M_WIRE);
        int a=s*19;
        part(w,x,a,M_SOLAR,1,s<0?3:1);
        col(w,x,min_i(0,a-s),max_i(0,a-s),M_AIR);
        glint(w,x+s*51,y-3*s,6,m);
    }
    for(int j=-54;j<=54;j++){
        int r=(int)(sqrt(54*54-j*j)*.83);
        row(w,-106-r,-106+r,j,M_GLIMMER);
        if(r>5)row(w,-101-r,-111+r,j,M_DEEPSTONE);
    }
    for(int i=-2;i<=2;i++){
        int y=i*17;
        row(w,-158+abs(i)*6,-87,y,M_LAMP);
        gem(w,-158+abs(i)*6,y,4,M_CAP);
    }
    for(int j=-5;j<=5;j++){
        int a=abs(j);
        row(w,-84-a,-58+a,j,M_OPAL);
    }
    col(w,-92,-35,35,M_LAMP);
    row(w,-92,-57,0,M_WIRE);
    part(w,-93,0,M_CELL,1,0);
    /* Four side beams end at the aperture. The central ray goes
     * through it and reaches the mirror. */
    for(int s=-1;s<=1;s+=2){
        int y=8*s;
        gem(w,32,y,7,M_AMETHYST);
        gem(w,32,y,5,M_LAMP);
        for(int j=0;j<2;j++){
            int v=(6+4*j)*s;
            row(w,-89,-57,v,M_LAMP);
            part(w,-56,v,M_SUNSTONE,0,0);
            row(w,-55,25,v,M_AIR);
            part(w,26,v,M_SOLAR,1,0);
            row(w,27,32,v,M_LAMP);
        }
    }
    part(w,-56,0,M_SUNSTONE,0,0);
    row(w,-55,79,0,M_AIR);
    for(int i=0;i<=6;i++)part(w,80+i,-i,M_MIRROR,0,0);
}

static void palace(World *w){
    for(int i=-1;i<=1;i++){
        int x=i*109;
        int t=i?-40:-62;
        rect_cells(w,x-49,47,99,9,M_GLIMMER);
        for(int j=0;j<=16;j++)row(w,x-46+2*j,x+46-2*j,56+j,M_DEEPSTONE);
        for(int k=-3;k<=3;k++)gem(w,x+k*13,51,2,M_AMETHYST);
        /* Two extra clock periods on the sand path make the inputs
         * coincide when both cups are full. The reset port wins ties. */
        for(int j=0;j<2;j++){
            int u=x-32+32*j;
            Id m=j?M_SAPPHIRE:M_OPAL;
            rect_cells(w,u-11,-28,23,17,M_HULL_GLASS);
            rect_cells(w,u-9,-28,19,15,!i&&!j?M_SAND:M_AIR);
            for(int s=-1;s<=1;s+=2)gem(w,u+s*10,-28,3,m);
            row(w,u-11,u+11,-11,m);
            part(w,u,-13,M_SOLAR,j?2:3,1);
            col(w,u,-12,-1,M_WIRE);
        }
        row(w,x-32,x,0,M_WIRE);
        part(w,x,0,M_DIODE,GATE_LATCH,0);
        rect_cells(w,x+15,t,29,47-t,M_RIFTSTONE);
        for(int j=0;j<=16;j++){
            row(w,x+14+j,x+45-j,t-j,M_AMETHYST);
            dot(w,x+14+j,t-j,M_QUARTZ);
        }
        gem(w,x+30,t-16,3,M_OPAL);
        rect_cells(w,x+15,t,29,4,M_PLASTEEL);
        for(int j=-1;j<=1;j++){
            int u=x+29+j*10;
            col(w,u,t+4,44,M_WIRE);
            for(int y=t+6;y<39;y+=11){
                rect_cells(w,u-2,y,5,6,M_LAMP);
                row(w,u-1,u+1,y-1,M_LAMP);
            }
        }
        row(w,x+1,x+39,0,M_WIRE);
        for(int j=-2;j<=2;j++){
            int u=x-19+j*10;
            rect_cells(w,u-3,40,7,7,M_PLASTEEL);
            col(w,u,20+abs(j)*4,40,M_CRYSTAL);
            gem(w,u,20+abs(j)*4,4,M_CAP);
        }
    }
}

static void crossroads(World *w){
    /* Each intersection is two independent channels in one cell.
     * Keep the lamp arrows clear of adjacent lanes. */
    for(int i=-4;i<=4;i++){
        int x=25*i;
        col(w,x,-72,69,M_LAMP);
        part(w,x,-73,M_CELL,1+abs(i)%3,0);
        gem(w,x,-78,3,M_CRYSTAL);
        gem(w,x,69,5,M_LAMP);
        for(int s=-1;s<=1;s+=2)line_cells(w,x,68,x+s*6,62,1,M_SAPPHIRE);
        if(i<4)for(int j=-4;j<=3;j++){
            int u=x+12,v=j*13+6;
            rect_cells(w,u-9,v-3,19,8,(i+j)%2?M_RIFTSTONE:M_DEEPSTONE);
            row(w,u-6,u+6,v,M_LAMP);
            col(w,u,v-5,v,M_WIRE);
            gem(w,u,v,2,M_LAMP);
        }
        col(w,x,61,69,M_LAMP);
    }
    for(int i=-4;i<=4;i++){
        int y=13*i;
        row(w,-157,157,y,M_LAMP);
        part(w,-158,y,M_CELL,4-abs(i)%3,0);
        gem(w,-164,y,4,M_CAP);
        gem(w,155,y,5,M_LAMP);
        for(int s=-1;s<=1;s+=2)line_cells(w,154,y,148,y+5*s,1,M_RUBY);
        row(w,151,155,y,M_LAMP);
        for(int j=-4;j<=4;j++)part(w,j*25,y,M_DIODE,GATE_CROSS,0);
    }
}


/* Each pump is both a solid tank wall and a launch nozzle. */
static void pipes(World *w,int x,int floor,int s,int period){
    part(w,x,floor,M_CELL,period,0);
    for(int j=1;j<=10;j++)part(w,x,floor-j,M_PUMP,0,s>0?1:3);
    col(w,x,floor-23,floor-11,M_LAMP);
    gem(w,x,floor-24,3,M_OPAL);
}
static void organ(World *w){
    rect_cells(w,-27,-40,55,3,M_HULL_GLASS);
    for(int s=-1;s<=1;s+=2){
        pipes(w,s*27,-40,s,0);
        for(int i=1;i<=3;i++){
            int a=27+40*(i-1),b=a+40,x=s*b,y=35*i-40;
            int left=s<0?-b:a;
            rect_cells(w,left,y,41,4,M_GLIMMER);
            col(w,s*a,y-24,y,M_HULL_GLASS);
            rect_cells(w,left+1,y-12,39,12,M_WATER);
            col(w,x,y-24,y,M_HULL_GLASS);
            if(i<3)pipes(w,x,y,s,i);
            else col(w,x,y-23,y-16,M_VOID);
            for(int k=0;k<5;k++)gem(w,s*(a+6+k*7),y+2,1,M_CRYSTAL);
            if(i==1)feed(w,left+18,y-21,M_WATER);
        }
        for(int i=1;i<=4;i++){
            int x=s*(i*15-9),y=-24+17*i;
            rect_cells(w,x-4,y,9,68-y,M_RIFTSTONE);
            rect_cells(w,x-2,y,5,68-y,M_LAMP);
            part(w,x,68,M_CELL,i,0);
            gem(w,x,y-4,4,i%2?M_CAP:M_AMETHYST);
        }
    }
    for(int j=0;j<5;j++)row(w,-153+j*3,153-j*3,69+j,j?M_GLIMMER:M_ECHO);
}

static void polar(World *w){
    /* Central jets meet in open air. Pools and overflow sinks are
     * reversed as well as the two forests. */
    for(int s=-1;s<=1;s+=2){
        Id liquid=s>0?M_WATER:M_ANTIFLUID;
        for(int x=-165;x<=165;x++){
            int h=abs(x)>91?44+(int)(4*cos(x*.12)):64;
            int bottom=72+(int)(5*cos(x*.16));
            for(int j=h;j<=bottom;j++){
                Id m=s>0?M_GLIMMER:M_RIFTSTONE;
                if(j<=h+3)m=s>0?M_LEAF:M_AMETHYST;
                if(j==h+10)m=M_ECHO;
                dot(w,x,s*j,m);
            }
            if(abs(x)<92)for(int j=54;j<64;j++)dot(w,x,j*s,liquid);
        }
        for(int k=-3;k<=3;k++){
            int x=k*12+3*s;
            feed(w,x,s*49,s>0?M_ANTIFLUID:M_WATER);
            for(int i=0;i<12;i++)dot(w,x+3,s*(44-i*7),s>0?M_ANTIFLUID:M_WATER);
        }
        for(int side=-1;side<=1;side+=2){
            for(int j=0;j<4;j++){
                int x=side*(100+18*j),t=11+(j*3)%7;
                for(int h=0;h<40;h++){
                    int y=s*(t+h);
                    row(w,x-1,x+1,y,M_BARK);
                    if(h<23){
                        int a=h/3+h%7;
                        row(w,x-a,x+a,y,s>0?M_PINE:M_GLIMMER);
                        dot(w,x+a,y,s>0?M_MOSS:M_CAP);
                    }
                }
                gem(w,x,s*t,2,s>0?M_OPAL:M_CAP);
            }
            for(int j=48;j<55;j++)dot(w,91*side,j*s,M_VOID);
        }
    }
}

/* The tail has independently timed jets of light. The head is an open
 * glass reservoir, so a player can freeze a moving liquid surface. */
static void comet(World *w){
    stars(w);
    for(int y=-42;y<=42;y+=7){
        int d=abs(y/7),x=26+d*3,u=-163+24*d;
        row(w,u,x,y,M_AIR);
        part(w,x,y,M_SUNSTONE,1,2);
        part(w,x+1,y,M_CELL,d%3,0);
        part(w,u,y,M_SOLAR,1,2);
        row(w,u-10,u-1,y,M_LAMP);
        for(int k=0;k<4;k++){
            int a=x-16-7*k*k;
            if(a>u)row(w,a-4,a+5,y+3,k%2?M_ECHO:M_AMETHYST);
        }
        row(w,x-6,x+2,y+2,M_CRYSTAL);
    }
    for(int i=-52;i<=52;i++){
        int a=(int)sqrt(52*52-i*i),b=max_i(0,a-5);
        row(w,98-a,98+a,i,M_ECHO);
        row(w,98-b-2,98+b+2,i,M_HULL_GLASS);
        if(i<47)row(w,98-b,98+b,i,i>=-13?M_LUMEN:M_AIR);
    }
    rect_cells(w,77,-54,43,18,M_AIR);
    for(int s=-1;s<=1;s+=2){
        gem(w,98+21*s,-46,5,M_CRYSTAL);
        for(int j=0;j<6;j++)glint(w,12+23*j,s*(54+j%3*7),j%4+2,j%2?M_AMETHYST:M_OPAL);
    }
    for(int i=-1;i<=1;i++)feed(w,95+i*8,-66,M_LUMEN);
    for(int s=-1;s<=1;s+=2)col(w,98+s*42,-24,-16,M_VOID);
}

static void caldera(World *w){
    for(int x=-170;x<=170;x++){
        int a=abs(x);
        int y=-21+max_i(0,a-42)*2/3+(int)(hash2(x/5,1,55)%6);
        int bottom=74-(int)(hash2(x/6,2,11)%4);
        col(w,x,y,bottom,M_DEEPSTONE);
        for(int i=0;i<4;i++){
            int h=y+5+i*19+(int)(4*sin(.12*x+i));
            col(w,x,h,min_i(h+7,bottom),i%2?M_GLIMMER:M_CORESTONE);
        }
        if(a<46){
            int depth=39-a*a/42;
            col(w,x,-26,depth+8,M_FIREBRICK);
            col(w,x,-26,depth+5,M_HULL_GLASS);
            col(w,x,-26,depth+2,M_HOT_ROCK);
            if(a<43){
                col(w,x,-26,-9,M_AIR);
                col(w,x,-8,depth,M_LAVA);
            }
        }
    }
    for(int s=-1;s<=1;s+=2){
        for(int i=0;i<6;i++){
            int x=s*(64+17*i),y=2+i*12,h=32-i*2;
            line_cells(w,x,y,x+s*8,y-h,4,M_RUBY);
            line_cells(w,x,y,x+s*8,y-h,2,M_OPAL);
            gem(w,x+s*8,y-h,3,M_PETAL);
        }
        for(int j=0;j<3;j++){
            int x=s*(22+10*j);
            rect_cells(w,x-4,-63-j*4,9,6,M_GLIMMER);
            gem(w,x,-63-j*4,3,M_SAPPHIRE);
            feed(w,x,-56-j*4,M_WATER);
        }
        for(int i=0;i<4;i++){
            int x=s*(56+i*25),y=51+i*4;
            oval(w,x,y,8,6,M_RUBY);
            oval(w,x,y,6,4,M_OPAL);
            oval(w,x,y,3,2,M_CORESTONE);
        }
    }
    col(w,-44,-24,-15,M_VOID);
    col(w,44,-24,-15,M_VOID);
}
void annex(Game *g,int n){
    static void (*const show[])(World*)={
        express,choir,moth,orrery,palace,crossroads,organ,polar,comet,caldera
    };
    _Static_assert(COUNT(show)==ANNEX_COUNT,"Missing exhibit");
    if(g&&n>=0&&n<ANNEX_COUNT)show[n](&g->w);
}
