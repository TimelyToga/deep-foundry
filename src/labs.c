#include "labs.h"

/* Nothing here runs after setup. Even the jets, filters, and moving lights
 * use ordinary editable cells, so the same designs work on a blank canvas. */
const char *lab_names[8]={
    "The Lumen Garden", "Sun and Moon", "The Copper Twins", "The Hanging Reef",
    "Fire and Frost", "The Magnetic Circus", "The Gold Wash", "Gravity's Hourglass"
};
const Id lab_materials[8]={
    M_CRYSTAL_SEED,M_MIRROR,M_WATER,M_SALT,M_WATER,M_FE_DUST,M_AU_DUST,M_STARDUST
};
const char *lab_hints[8]={
    "Sprinkle crystal seeds into both lower pools. Brine grows cyan crystals and tailwater grows amethyst.",
    "Draw a vertical mirror across all five sunbeams. Watch the moon go dark. Erase the mirror to restore power.",
    "Watch copper pour into dry and wet molds. Add water to the left mold to quench the metal.",
    "Dust the turquoise plankton with salt to grow pink coral. Try kelp on the seabed.",
    "Pour water onto the orange and blue terraces. Watch for steam on the left and ice on the right.",
    "Drop iron dust above each ring. Red pulls, blue pushes and purple lifts. Try sand next.",
    "Sprinkle gold dust into both towers. The left filter keeps gold. The right filter keeps water.",
    "Feed stardust to the pink gravity well. Erase the turquoise time ice to release the side chambers."
};

static void dotm(World *w,int x,int y,Id id){put(w,x,y,cell(id));}
static void stroke(World *w,int x,int y,int u,int v,int radius,Id id){line_cells(w,x,y,u,v,radius,id);}
static void row(World *w,int x,int end,int y,Id id){
    if(end>=x)rect_cells(w,x,y,end-x+1,1,id);
}
static void column(World *w,int x,int y,int end,Id id){
    if(end>=y)rect_cells(w,x,y,1,end-y+1,id);
}
static void oval(World *w,int x,int y,int rx,int ry,Id id){
    for(int i=-ry;i<=ry;i++){
        int span=(int)(rx*sqrt(1.-(double)(i*i)/(ry*ry)));
        row(w,x-span,x+span,y+i,id);
    }
}
static void diamond(World *w,int x,int y,int r,Id id){
    for(int j=-r;j<=r;j++)row(w,x-r+abs(j),x+r-abs(j),y+j,id);
}
static void basin(World *w,int x,int y,int r,int depth,Id wall){
    row(w,x-r,x+r,y,wall);
    for(int s=-1;s<=1;s+=2)column(w,x+s*r,y-depth,y,wall);
}
/* A loom holds a sample in a three-sided pocket and ejects copies to
 * the right. The nozzle stays open underneath for falling samples. */
static void loom(World *w,int x,int y,Id sample){
    rect_cells(w,x-3,y-2,4,5,M_PLASTEEL);
    row(w,x-3,x,y-2,M_RELIC);
    row(w,x-3,x,y+2,M_RELIC);
    dotm(w,x-1,y,sample);
    dotm(w,x,y,M_COPY);
}

/* The two fruits are hanging test tubes. The much larger pools below
 * them start unseeded, leaving the experiment available at any speed. */
static void fruit(World *w,int x,int y,Id liquid){
    for(int j=0;j<=40;j++){
        int span=min_i(21,min_i(j+10,42-j));
        row(w,x-span-1,x+span+1,y+j,M_GLASS);
        row(w,x-span+1,x+span-1,y+j,j>=9?liquid:M_AIR);
    }
    row(w,x-2,x+2,y+40,M_QUARTZ);
    for(int s=-1;s<=1;s+=2){
        rect_cells(w,x+s*11-2,y-1,5,3,M_BRONZE);
        stroke(w,x+s*15,y-19,x+s*11,y-2,0,M_RELIC);
    }
    for(int i=-2;i<=2;i++)dotm(w,x+i*4,y-5-abs(i)*2,M_CRYSTAL_SEED);
}
static void garden(World *w){
    for(int j=-15;j<105;j++){
        int x=(int)(4*sin(j*.097)), r=5+max_i(0,j-83)/2+max_i(0,14-j)/3;
        row(w,x-r,x+r,j-43,M_BARK);
        row(w,x-r+2,x+1,j-43,M_WOOD);
        dotm(w,x+(int)(3*sin(j*.25)),j-43,M_RESIN_WOOD);
    }
    for(int s=-1;s<=1;s+=2){
        stroke(w,0,27,s*23,4,4,M_BARK);
        stroke(w,s*23,4,s*42,-33,3,M_WOOD);
        stroke(w,s*42,-33,s*104,-47,2,M_WOOD);
        stroke(w,0,-8,s*30,-43,3,M_WOOD);
        stroke(w,s*5,49,s*37,61,4,M_WOOD);
        for(int i=0;i<11;i++){
            int x=s*(12+i*11), y=-57+i*i/4;
            oval(w,x,y,21,10+(i*3)%7,M_PINE);
            oval(w,x,y-5,17,9,M_LEAF);
            for(int j=0;j<5;j++){
                uint32_t h=hash2(x,j,71);
                diamond(w,x+(int)(h%23)-11,y-7+(int)(h%9)-4,j%2,j%2?M_PETAL:M_MOSS);
            }
        }
        for(int i=0;i<11;i++){
            int x=s*(12+i*11), y=-57+i*i/4;
            if(i==1||i==2||i>=8)column(w,x,y+6,y+13+i%4*4,M_VINE);
            if(i%3==0)diamond(w,x,y-4,2,M_PETAL);
            for(int k=0;k<6;k++){
                uint32_t h=hash2(i,k,73);
                int u=x+s*(int)(h%11), v=y-9+(int)(h%17);
                dotm(w,u,v,h%5?M_GRASS:M_PETAL);
            }
        }
        fruit(w,67*s,-25,s<0?M_BRINE:M_DIRTY);
        int x=96*s;
        basin(w,x,60,51,24,M_GLASS);
        rect_cells(w,x-50,45,101,15,s<0?M_BRINE:M_DIRTY);
        for(int j=-51;j<=51;j+=102)rect_cells(w,x+j-2,35,5,3,M_BRONZE);
    }
    oval(w,0,-66,31,13,M_LEAF);
    for(int i=-4;i<=4;i++)diamond(w,i*6,-73+(i*i)%8,1,M_PETAL);
    for(int x=-171;x<=171;x++){
        int bottom=75-abs(x)/18+(int)(hash2(x/5,22,7)%4);
        column(w,x,61,bottom,M_DEEPSTONE);
        column(w,x,61,63+(int)(hash2(x/4,21,7)%4),M_SOIL);
        if(abs(x)<43||abs(x)>149){
            column(w,x,58+(int)(hash2(x,0,70)%3),60,M_GRASS);
            if(x%11==0)dotm(w,x,57,M_FUNGUS);
        }
    }
    for(int s=-1;s<=1;s+=2){
        for(int j=0;j<4;j++){
            int x=(149+j*5)*s, h=7+(j*7)%16;
            stroke(w,x,58,x+s*(j-1)*2,58-h,2,s<0?M_CRYSTAL:M_AMETHYST);
            stroke(w,x-1,58,x+s*(j-1)*2-1,58-h,0,M_QUARTZ);
        }
    }
}

static void star(World *w,int x,int y,int size,Id id){
    for(int i=-size;i<=size;i++){
        int r=(size-abs(i))*(size-abs(i))/size;
        row(w,x-r,x+r,y+i,id);
    }
}
static void optics(World *w){
    /* A central prism splits the middle ray. Both mirrors turn the
     * outgoing rays back toward independent strings of light pixels. */
    for(int i=0;i<12;i++){
        double a=(i+.5)*3.14159265/6;
        stroke(w,-116+(int)(34*cos(a)),(int)(34*sin(a)),
               -116+(int)(43*cos(a)),(int)(43*sin(a)),1,M_OPAL);
    }
    oval(w,-116,0,29,29,M_RUBY);
    oval(w,-116,0,27,27,M_RESIN_WOOD);
    oval(w,-116,0,24,24,M_OPAL);
    for(int i=-2;i<=2;i++){
        int y=i*7;
        row(w,-94,-70,y,M_AIR);
        dotm(w,-95,y,M_SUNSTONE);
        for(int x=-90;x<(i?84:0);x+=12)dotm(w,x,y,M_BEAM);
    }
    diamond(w,3,0,4,M_ECHO);
    column(w,0,-5,5,M_AIR);
    dotm(w,1,0,M_PRISM);
    for(int s=-1;s<=1;s+=2){
        int y=52*s;
        stroke(w,-5,y+s+5,5,y+s-5,0,M_MIRROR);
        for(int j=8;j<=48;j+=12){
            Cell ray=cell(M_BEAM);ray.vy=s;put(w,0,j*s,ray);
        }
        int x=-s*80;
        rect_cells(w,x-1,y-3,3,7,M_SOLAR);
        row(w,min_i(x,2*x),max_i(x,2*x),y,M_WIRE);
        for(int k=0;k<3;k++){
            int a=x-s*(17+k*27),b=y+s*(k%2?13:6);
            column(w,a,min_i(b,y),max_i(b,y),M_WIRE);
            star(w,a,b,k==1?10:6,M_LAMP);
        }
    }
    /* Feed every other row from a common curved spine. A solid crescent
     * traps circulating pulses even after the player blocks the light. */
    for(int y=-33;y<=33;y++){
        int left=118-(int)sqrt(33*33-y*y);
        int right=118+(int)sqrt(33*33-y*y);
        if(abs(y+6)<=28)right=min_i(right,129-(int)sqrt(28*28-(y+6)*(y+6)));
        row(w,left,right,y,y%2?M_PLASTEEL:M_LAMP);
        int prev=left;
        if(y)prev=118-(int)sqrt(33*33-(abs(y)-1)*(abs(y)-1));
        row(w,prev,left,y,M_LAMP);
        if(y && y%7==0 && abs(y)<=14){
            row(w,83,left-1,y,M_WIRE);
            dotm(w,83,y,M_SOLAR);
        }
    }
    star(w,133,-4,10,M_CRYSTAL);
    star(w,151,11,5,M_AMETHYST);
    star(w,56,30,6,M_ECHO);
    star(w,-65,-37,5,M_OPAL);
}

/* A narrow hot throat meters the melt. Shield glass insulates the copper
 * charge and the two otherwise identical molds from their surroundings. */
static void foundry(World *w){
    for(int s=-1;s<=1;s+=2){
        int x=82*s;
        for(int j=0;j<=50;j++){
            int r=min_i(43,52-j);
            int y=j-64;
            row(w,x-r-5,x+r+5,y,M_BRICK);
            row(w,x-r-2,x+r+2,y,M_HULL_GLASS);
            for(int i=-r;i<=r;i++)put(w,x+i,y,j<14?cell(M_AIR):heated(M_CU_MELT,2060));
            if(j%7==3)for(int d=-1;d<=1;d+=2)dotm(w,x+d*(r+4),y,M_OPAL);
        }
        for(int d=-1;d<=1;d+=2){
            rect_cells(w,x+d*46-5,-68,11,6,M_FIREBRICK);
            rect_cells(w,x+d*5-2,-16,5,10,M_HOT_ROCK);
            rect_cells(w,x+d*51-3,-49,7,112,M_GRAPHITE);
            rect_cells(w,x+d*51-1,-49,3,112,M_RELIC);
            rect_cells(w,x+d*51-5,-53,11,7,M_FIREBRICK);
            rect_cells(w,x+d*51-6,56,13,9,M_FIREBRICK);
            stroke(w,x+d*51,-11,x+d*27,-36,1,M_RELIC);
            stroke(w,x+d*51,14,x+d*44,24,1,M_RELIC);
            for(int i=-1;i<=1;i++){
                int u=x+d*51,v=i*37;
                oval(w,u,v,6,6,M_BRICK);
                oval(w,u,v,4,4,M_GRAPHITE);
                diamond(w,u,v,2,M_OPAL);
            }
        }
        for(int j=-12;j<=5;j+=3)put(w,x,j,heated(M_CU_MELT,1850));
        rect_cells(w,x-45,21,91,44,M_FIREBRICK);
        rect_cells(w,x-41,21,83,40,M_HULL_GLASS);
        rect_cells(w,x-39,21,79,38,M_AIR);
        if(s>0)rect_cells(w,x-39,52,79,7,M_WATER);
        for(int i=-36;i<=36;i+=12)diamond(w,x+i,63,1,M_GRAPHITE);
        rect_cells(w,x-63,65,127,5,M_GRAPHITE);
    }
}

static void fan(World *w,int x,int y,int length,int lean){
    if(length<3)return;
    int u=x+lean*length/3,v=y-length;
    stroke(w,x,y,u,v,length>6,M_CORAL);
    if(length<=4){diamond(w,u,v,1,M_CAP);return;}
    fan(w,u,v,length*2/3,lean-1);
    fan(w,u,v,length*2/3,lean+1);
}
static void jelly(World *w,int x,int y,int r){
    /* The open bell feeds a fringe of growing vines. */
    for(int j=0;j<r;j++){
        int h=(int)sqrt(r*r-j*j)*2/3;
        for(int s=-1;s<=1;s+=2){
            column(w,x+s*j,y-h,y,M_AMETHYST);
            column(w,x+s*j,y-h,y-h+1,M_CAP);
            if(j%6<2)column(w,x+s*j,y-h+2,y-1,M_ECHO);
            if(j%6==0)column(w,x+s*j,y+1,y+5+(int)(hash2(j,x,32)%14),M_VINE);
        }
    }
}
static void reef(World *w){
    basin(w,0,65,158,79,M_GLASS);
    rect_cells(w,-157,6,315,59,M_WATER);
    for(int x=-157;x<=157;x++){
        int y=53+(int)(5*sin(x*.07)+3*cos(x*.15));
        column(w,x,y,64,M_GLIMMER);
        column(w,x,y,y+3,M_SANDSTONE);
        if(x%8==0)column(w,x,y-(int)(hash2(x,1,17)%12)-2,y-1,M_KELP);
        if(x%3==0)dotm(w,x,6,M_PLANKTON);
        if(x%11==0)dotm(w,x,7,M_PLANKTON);
        if(x%9==0)dotm(w,x,22+(int)(hash2(x,3,7)%16),M_BUBBLE);
    }
    for(int i=-3;i<=3;i++){
        int x=i*46;
        fan(w,x,51,9+(i*i)%7,i%2);
        if(i%2==0)loom(w,x-5,-16,M_PLANKTON);
    }
    for(int i=-1;i<=1;i++)jelly(w,91*i,i?-44:-55,i?19:32);
    /* Little opal fish inlaid in the glass. Leave room above the reef
     * for players to grow a second coral shelf from the surface. */
    for(int i=-2;i<=2;i++){
        int x=i*54+14,y=17+i*i*2,s=i%2?1:-1;
        oval(w,x,y,6,3,M_OPAL);
        rect_cells(w,x-8*s-1,y-3,3,7,M_CAP);
        diamond(w,x-6*s,y,1,M_CAP);
        dotm(w,x+3*s,y-1,M_GRAPHITE);
        column(w,x-2*s,y-2,y+2,M_PETAL);
    }
    for(int s=-1;s<=1;s+=2){
        for(int k=0;k<5;k++)diamond(w,158*s,2+k*13,2,M_ECHO);
        column(w,158*s,-9,-5,M_VOID);
        rect_cells(w,158*s-5,-14,11,4,M_QUARTZ);
        rect_cells(w,158*s-6,65,13,5,M_QUARTZ);
    }
}

/* A spring-fed cascade with a heated and a refrigerated landing. */
static void fountain(World *w){
    for(int tier=0;tier<3;tier++){
        int y=-38+32*tier, r=24+tier*34;
        rect_cells(w,-4,y,9,64-y,M_GLIMMER);
        column(w,0,y,64,M_QUARTZ);
        rect_cells(w,-r+3,y-3,r*2-5,3,M_WATER);
        for(int x=-r;x<=r;x++){
            int d=(r-abs(x))/4;
            column(w,x,y,y+3+d,M_STONE);
            dotm(w,x,y,M_MARBLE);
            dotm(w,x,y+3+d,M_GLASS);
            dotm(w,x,y+2+d,M_GLIMMER);
            if(x%10==0)dotm(w,x,y+2,x<0?M_OPAL:M_CRYSTAL);
        }
        for(int s=-1;s<=1;s+=2){
            for(int a=r-20;a<=r-6;a+=7){
                column(w,s*a,y-8,y-1,M_GLASS);
                diamond(w,s*a,y-8,2,M_ECHO);
                dotm(w,s*a,y-10,M_GEYSER);
                column(w,s*a,y-20,y-12,M_WATER);
            }
            rect_cells(w,s*r-2,y,5,3,M_ECHO);
        }
    }
    for(int s=-1;s<=1;s+=2){
        int x=95*s;
        basin(w,x,64,68,23,M_HULL_GLASS);
        rect_cells(w,x-67,59,135,5,M_WATER);
        rect_cells(w,x-54,62,109,3,s<0?M_HOT_ROCK:M_COLD_ROCK);
        for(int j=0;j<3;j++){
            int a=(112+16*j)*s;
            rect_cells(w,a-9,23+j*10,19,4,s<0?M_HOT_ROCK:M_COLD_ROCK);
            rect_cells(w,a-7,20+j*10,15,3,M_WATER);
        }
        rect_cells(w,x-74,65,149,5,M_GLIMMER);
        for(int k=-6;k<=6;k++)dotm(w,x+k*10,67,s<0?M_RUBY:M_SAPPHIRE);
    }
    rect_cells(w,-28,63,57,7,M_MARBLE);
    /* Ice closes the bottom of the pool. Keep a separate overflow
     * drain above the ice line, away from the cold rock. */
    column(w,162,23,54,M_VOID);
    column(w,163,23,54,M_GLASS);
    rect_cells(w,160,21,6,2,M_ECHO);
}

static void arc(World *w,int x,int y,int rx,int ry,double start,double end,Id id){
    for(int i=0;i<=480;i++){
        double a=start+(end-start)*i/480.;
        dotm(w,x+(int)round(rx*cos(a)),y+(int)round(ry*sin(a)),id);
    }
}
static void magnets(World *w){
    const Id fields[]={M_MAGNET,M_FLOAT,M_REPULSOR};
    const Id trim[]={M_RUBY,M_AMETHYST,M_SAPPHIRE};
    for(int i=0;i<3;i++){
        int x=(i-1)*114;
        for(int r=42;r<=44;r+=2)arc(w,x,6,r,r,0,6.283186,M_PLASTEEL);
        /* Open the top and base of each hoop so the stream can cross. */
        rect_cells(w,x-21,-42,43,25,M_AIR);
        rect_cells(w,x-21,31,43,22,M_AIR);
        for(int s=-1;s<=1;s+=2){
            for(int j=-1;j<=1;j+=2)
                diamond(w,x+s*22,6+j*37,3,trim[i]);
            stroke(w,x+s*26,41,x+s*38,66,1,M_RELIC);
            int u=x+27*s;
            for(int j=-1;j<=1;j+=2){
                if(i==1)stroke(w,u,2,u+4*j,7,1,trim[i]);
                else stroke(w,u,6,u+5*s*(1-i),6+4*j,1,trim[i]);
            }
            row(w,x+s*24-4,x+s*24+4,52,M_VOID);
        }
        diamond(w,x,6,3,fields[i]);
        basin(w,x,66,51,19,M_GLASS);
        rect_cells(w,x-52,67,105,4,M_PLASTEEL);
        for(int j=0;j<18;j++){
            int r=22-j;
            row(w,x-r,x+r,-71+j,j<6?M_SAND:M_FE_DUST);
            for(int s=-1;s<=1;s+=2)rect_cells(w,x+s*(r+2)-1,-71+j,3,1,trim[i]);
        }
        for(int j=0;j<9;j++)dotm(w,x+2-j%5,-50+4*j,M_FE_DUST);
        loom(w,x-8,-43,M_FE_DUST);
        loom(w,x,-43,M_FE_DUST);
    }
}

static void wash(World *w){
    for(int s=-1;s<=1;s+=2){
        int x=85*s;
        basin(w,x,63,60,103,M_GLASS);
        row(w,x-59,x+59,0,s<0?M_MEMBRANE:M_SIEVE);
        for(int j=-1;j<=1;j+=2){
            rect_cells(w,x+j*61-1,-41,3,104,M_PLASTEEL);
            for(int i=-38;i<=60;i+=19)diamond(w,x+j*61,i,2,M_RELIC);
            rect_cells(w,x+j*61-4,-3,9,7,M_BRONZE);
            rect_cells(w,x+j*61-4,-43,9,5,M_PLATING);
        }
        rect_cells(w,x-65,64,131,5,M_GRAPHITE);
        rect_cells(w,x-54,-30,109,5,M_WATER);
        for(int j=-1;j<=1;j+=2)rect_cells(w,x+j*21-9,-23,18,9,M_AU_DUST);
        /* Separate overflow outlets leave both results visible while
         * the looms continue to run. */
        for(int j=-1;j<=1;j+=2){
            int u=x+j*21;
            row(w,u+4,u+8,s<0?-28:32,M_VOID);
            column(w,x+j*59,s<0?34:-30,s<0?37:-27,M_VOID);
        }
        for(int i=-2;i<=2;i++){
            int a=x+21*i;
            rect_cells(w,a-8,-72,9,8,M_PLASTEEL);
            rect_cells(w,a-6,-70,5,4,i%2?M_OPAL:M_SAPPHIRE);
            loom(w,a-4,-62,i%2?M_AU_DUST:M_WATER);
            for(int j=0;j<7;j++)dotm(w,a,-56+7*j,i%2?M_AU_DUST:M_WATER);
        }
        for(int i=-4;i<=4;i++)diamond(w,x+13*i,66,1,s<0?M_CRYSTAL:M_OPAL);
    }
}

static void galaxy(World *w){
    for(int i=0;i<4;i++){
        double a=.49-i*.06;
        arc(w,0,12,87+i*5,35+i*5,a,3.141593-a,i%2?M_GLIMMER:M_ECHO);
        arc(w,0,12,87+i*5,35+i*5,3.141593+a,6.283186-a,M_GLIMMER);
    }
    /* Cut a shaft in the orbits right above the well. */
    rect_cells(w,-22,-55,45,40,M_AIR);
    for(int i=-2;i<=2;i++){
        loom(w,i*5-4,-69,i%2?M_STARDUST:M_DUSK);
        for(int j=0;j<7;j++)dotm(w,i*5,-58+j*8,i%2?M_STARDUST:M_DUSK);
    }
    for(int s=-1;s<=1;s+=2){
        int x=132*s;
        for(int j=0;j<=48;j++){
            int r=min_i(30,52-j);
            row(w,x-r-2,x+r+2,j-54,M_GLASS);
            row(w,x-r,x+r,j-54,j<11?M_AIR:j<25?M_DUSK:M_STARDUST);
        }
        rect_cells(w,x-5,-8,11,4,M_AIR);
        rect_cells(w,x-5,-8,11,3,M_STASIS);
        dotm(w,x,27,M_SINGULARITY);
        arc(w,x,27,30,30,-.93,4.07,M_RIFTSTONE);
        arc(w,x,27,31,31,-.93,4.07,M_ECHO);
        star(w,s*67,-56,8,M_OPAL);
        star(w,s*48,-70,4,M_ECHO);
        star(w,s*92,53,5,M_AMETHYST);
        star(w,s*155,-68,3,M_QUARTZ);
        for(int j=0;j<12;j++){
            double a=(j-5.5)*.175;
            diamond(w,s*(int)(26*cos(a)),12+(int)(26*sin(a)),j%3==1?2:1,
                    j%3==1?M_AMETHYST:M_ECHO);
        }
    }
    for(int j=0;j<180;j++){
        double a=j*2.4;
        int r=7+j%10;
        dotm(w,(int)(r*cos(a)),12+(int)(r*sin(a)),j%3?M_STARDUST:M_DUSK);
    }
    dotm(w,0,12,M_SINGULARITY);
}

const char *lab_title(int index){
    if(index<0||index>=LAB_COUNT)return "Sandbox";
    if(index>=FIRST_PROCESS)return processes[index-FIRST_PROCESS].name;
    if(index>=37)return loom_names[index-37];
    if(index>=34)return sorter_names[index-34];
    if(index>=30)return piston_names[index-30];
    if(index>=20)return workshop_names[index-20];
    if(index>=10)return annex_names[index-10];
    return index<8?lab_names[index]:index==8?"Copper line":"Solar mine";
}
const char *lab_note(int index){
    if(index<0||index>=LAB_COUNT)return "";
    if(index>=FIRST_PROCESS)return processes[index-FIRST_PROCESS].task;
    if(index>=37)return loom_hints[index-37];
    if(index>=34)return sorter_hints[index-34];
    if(index>=30)return piston_hints[index-30];
    if(index>=20)return workshop_hints[index-20];
    if(index>=10)return annex_hints[index-10];
    if(index==8)return "Follow copper from the crusher to the drawbench. Select the drill and click a station.";
    if(index==9)return "Sixteen bores feed two wire lines. Open Fleet to track ore, power and stalled machines.";
    return lab_hints[index];
}
int lab_terrain(int index){
    if(index<0||index>=LAB_COUNT)return PLANET;
    return index==8||index==9?FLAT:EMPTY;
}
Id lab_brush(int index){
    if(index<0||index>=LAB_COUNT)return M_SAND;
    if(index>=FIRST_PROCESS)return processes[index-FIRST_PROCESS].brush;
    if(index>=37)return loom_materials[index-37];
    if(index>=34)return sorter_materials[index-34];
    if(index>=30)return piston_materials[index-30];
    if(index>=20)return workshop_materials[index-20];
    if(index>=10)return annex_materials[index-10];
    return index<8?lab_materials[index]:M_SAND;
}
void lab(Game *g,int index){
    if(!g||index<0||index>=LAB_COUNT)return;
    if(index>=FIRST_PROCESS){process_lab(g,index-FIRST_PROCESS);return;}
    if(index>=37){loom_lab(g,index-37);return;}
    if(index>=34){sorter_lab(g,index-34);return;}
    if(index>=30){piston_lab(g,index-30);return;}
    if(index>=20){workshop(g,index-20);return;}
    if(index>=10){annex(g,index-10);return;}
    static void (*const scenes[])(World*)={
        garden,optics,foundry,reef,fountain,magnets,wash,galaxy
    };
    if(index<COUNT(scenes))scenes[index](&g->w);
}
