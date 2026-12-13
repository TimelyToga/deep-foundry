#include "mechanisms.h"

#define CHECK(expr) do { if(!(expr)){ \
    fprintf(stderr,"%s tick %u, line %d: %s\n",sorter_names[i],w->tick,__LINE__,#expr); \
    return false; \
} } while(0)

static int collected(World *w,int x,Id m){
    int n=0;
    for(int j=32;j<=55;j++)for(int u=x-19;u<=x+19;u++)
        n+=matter(w,u,j)==m;
    return n;
}

static bool exercise(Game *g,int i){
    World *w=&g->w;
    sorter_lab(g,i);
    CHECK(sorter_materials[i]&&sorter_names[i]&&sorter_hints[i]);
    const Id metals[]={M_AU,M_CU,M_CO};
    int towers=i==1?3:1;
    int strokes=(int[]){27,24,31}[i]+13; /* Includes one radius-two tap. */
    bool lamps[3][2]={{false}};
    for(int t=1;t<=16*(strokes+1)+100;t++){
        tick_game(g,0,0,false);
        for(int j=0;j<towers;j++){
            int x=i==1?(j-1)*108:0;
            if(t==76)CHECK(spray(g,x+1,-54,2,sorter_materials[i]));
            if(t>=32&&t%16==0&&t<=16*(strokes+1)){
                Cell p=read_cell(w,x+1,-10);
                CHECK(p.id==M_PUMP&&circuit_setting(p)==PUMP_SORT+i);
                CHECK(p.age==t/16-1&&!p.vy);
                Cell a=read_cell(w,x,-10),b=read_cell(w,x+1,-9);
                CHECK((!a.id)!=(!b.id));
                CHECK(!!read_cell(w,x,-11).aux==!!a.id);
                CHECK(!!read_cell(w,x+2,-9).aux==!!b.id);
                if(i==2){
                    CHECK((p.age%2)?(a.id==M_SAND&&a.t<300):(b.id==M_SAND&&b.t>=300));
                }
            }
            int r=(int[]){102,44,113}[i];
            lamps[j][0]|=read_cell(w,x-r,-16).aux!=0;
            lamps[j][1]|=read_cell(w,x+r,-6).aux!=0;
        }
    }
    for(int j=0;j<towers;j++){
        int x=i==1?(j-1)*108:0;
        CHECK(lamps[j][0]&&lamps[j][1]);
        Cell sample=read_cell(w,x+8,-9);
        CHECK(read_cell(w,x+1,-10).age==strokes);
        if(i==0){
            CHECK(sample.id==M_STARDUST&&sample.t==mat[M_STARDUST].temp);
            CHECK(collected(w,-27,M_DUSK)==14&&collected(w,27,M_STARDUST)==26);
            CHECK(!collected(w,27,M_DUSK)&&!collected(w,-27,M_STARDUST));
            CHECK(matter(w,22,-62)==M_STASIS&&matter(w,-22,-62)==M_STASIS);
            CHECK(dig(g,-22,-61,2));
            for(int t=0;t<180;t++)tick_game(g,0,0,false);
            CHECK(collected(w,-27,M_DUSK)>14&&collected(w,27,M_STARDUST)==26);
            CHECK(matter(w,22,-62)==M_STASIS&&matter(w,22,-63)==M_STARDUST);
        }else if(i==1){
            CHECK(sample.id==metals[j]);
            for(int k=0;k<3;k++)for(int part=1;part<=3;part+=2){
                Id m=metals[k]-part;
                int side=j==k?26:-26;
                CHECK(collected(w,x+side,m)==4+(m==M_CU_DUST?13:0));
                CHECK(!collected(w,x-side,m));
            }
        }else{
            CHECK(sample.id==M_SAND&&sample.t==300);
            CHECK(collected(w,-27,M_SAND)==22&&collected(w,27,M_SAND)==22);
        }
    }
    return true;
}
int test_sorter_labs(void){
    Game *g=calloc(1,sizeof(*g));
    if(!g)return 1;
    int failed=0;
    for(int i=0;i<3;i++){
        game_init(g,2177,EMPTY,true);
        g->silent=true;
        failed+=!exercise(g,i);
        game_free(g);
    }
    free(g);
    return failed!=0;
}
