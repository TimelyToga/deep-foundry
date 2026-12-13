#include "mechanisms.h"

#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s tick %u, line %d: %s\n",piston_names[i],w->tick,__LINE__,#expr); \
    return false; \
} } while(0)

static void run(Game *g,int ticks){
    while(ticks--)tick_game(g,0,0,false);
}
static int count(World *w,int x,int y,int u,int v,Id m){
    int n=0;
    for(int a=x;a<=u;a++)for(int b=y;b<=v;b++){
        Cell c=read_cell(w,a,b);
        if(c.id==m&&(m!=M_LAMP||c.aux))n++;
    }
    return n;
}
static bool exercise(Game *g,int i){
    World *w=&g->w;
    piston_lab(g,i);
    Id brush=piston_materials[i];
    CHECK(brush&&piston_names[i]&&piston_hints[i]);
    switch(i){
    case 0:{
        run(g,177);
        CHECK(read_cell(w,-127,-34).age);
        CHECK(!read_cell(w,-127,34).age);
        CHECK(!count(w,-125,16,-115,26,M_LAMP));
        for(int x=-152;x<=-142;x++)CHECK(spray(g,x,30,0,brush));
        run(g,530);
        for(int s=-1;s<=1;s+=2)for(int x=-120;x<=136;x+=32){
            for(int y=34*s-3;y<=34*s+3;y++){
                CHECK(read_cell(w,x-7,y).age>=2&&read_cell(w,x+7,y).age>=2);
                CHECK(count(w,x-6,y,x+6,y,M_INSULATOR)==6);
                CHECK(count(w,x-6,y,x+6,y,M_PLASTEEL)==6);
            }
        }
        int bright=0,dark=0;
        for(int t=0;t<96;t++){
            int n=count(w,131,16,141,26,M_LAMP);
            bright+=n>=30;dark+=!n;
            run(g,1);
        }
        CHECK(bright&&dark);
        break;
    }
    case 1:{
        run(g,213);
        int left=0,right=0;
        for(int t=0;t<128;t++){
            left+=count(w,-139,-4,-120,6,M_LAMP);
            right+=count(w,120,-6,139,4,M_LAMP);
            CHECK(!count(w,18,32,42,45,M_LAMP));
            run(g,1);
        }
        CHECK(left&&right&&read_cell(w,-8,0).age>=5);
        for(int x=-5;x<=15;x++)CHECK(spray(g,x,36,0,brush));
        run(g,170);
        CHECK(count(w,18,32,42,45,M_LAMP)>70);
        CHECK(!count(w,-140,-8,-60,8,M_LAMP)&&!count(w,60,-8,140,8,M_LAMP));
        for(int x=-5;x<=15;x++)CHECK(dig(g,x,36,0));
        run(g,190);
        CHECK(!count(w,18,32,42,45,M_LAMP));
        CHECK(count(w,-140,-8,-60,8,M_LAMP)+count(w,60,-8,140,8,M_LAMP)>100);
        break;
    }
    case 2:{
        run(g,390);
        CHECK(!count(w,-5,-64,5,40,M_WATER));
        CHECK(spray(g,0,-38,2,brush));
        int rain[11]={0},dry[11]={0};
        for(int t=0;t<142;t++){
            for(int j=-5;j<=5;j++){
                int x=28*j,y=-5+5*abs(j);
                int n=count(w,x-1,y+3,x+1,40,M_WATER);
                rain[j+5]+=n>0;dry[j+5]+=!n;
            }
            run(g,1);
        }
        for(int j=-5;j<=5;j++){
            CHECK(read_cell(w,28*j-6,-5+5*abs(j)).age>=10);
            CHECK(dry[j+5]&&((rain[j+5]>0)==(abs(j)!=1)));
        }
        CHECK(!count(w,-5,-64,5,40,M_WATER));
        break;
    }
    case 3:{
        run(g,251);
        CHECK(read_cell(w,-27,12).age>5&&!read_cell(w,27,12).age);
        CHECK(!count(w,19,16,23,55,M_SAND));
        CHECK(spray(g,124,-19,2,brush));
        CHECK(dig(g,-124,6,2));
        run(g,200);
        int old=read_cell(w,-27,12).age,falling=0;
        for(int j=0;j<110;j++){
            CHECK((matter(w,-21,12)==M_SIEVE)==(old%2==1));
            falling+=count(w,19,16,23,55,M_SAND);
            run(g,1);
        }
        CHECK(read_cell(w,-27,12).age==old&&read_cell(w,27,12).age>=10&&falling);
        break;
    }
    }
    return true;
}
int test_piston_labs(void){
    Game *g=calloc(1,sizeof(*g));
    if(!g)return 1;
    int failed=0;
    for(int i=0;i<4;i++){
        game_init(g,2177,EMPTY,true);
        g->silent=true;
        failed+=!exercise(g,i);
        game_free(g);
    }
    free(g);
    return failed!=0;
}
