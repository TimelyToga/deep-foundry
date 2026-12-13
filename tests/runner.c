#include "game.h"

int test_campaign(void);
int test_opening(void);
int report_balance(void);
int test_factory(void);
int test_jobs(void);
int test_sim(void);
int test_labs(void);
int test_terrain(void);
int test_expedition(void);
int test_dispatch(void);
int test_cache(void);
int test_reserves(void);
int test_relays(void);
int test_industrial(void);
int test_worksites(void);
int test_drones(void);

int main(int argc,char **argv){
    define_matter();define_catalog();
    if(argc>1&&!strcmp(argv[1],"--balance"))return report_balance();
    struct {const char *name;int(*run)(void);} suites[]={
        {"Terrain",test_terrain},{"Matter",test_sim},{"Experiments",test_labs},
        {"Manufacturing",test_jobs},{"Logistics",test_factory},{"Dispatch",test_dispatch},
        {"Expedition",test_expedition},{"Cache",test_cache},{"Reserves",test_reserves},
        {"Signals",test_relays},{"Worksites",test_worksites},{"Drones",test_drones},{"Industrial",test_industrial},
        {"Opening",test_opening},{"Campaign",test_campaign}
    };
    int n=0;
    for(int i=0;i<COUNT(suites);i++){
        if(argc>1&&strcmp(suites[i].name,argv[1]))continue;
        printf("\n---- %s ----\n",suites[i].name);fflush(stdout);
        if(suites[i].run())return 1;
        n++;
    }
    printf("\n%d suites passed. %d material slots, %d parts, %d recipes, %d machine types, %d technologies.\n",
           n,MAT_COUNT,ITEM_COUNT-MAT_COUNT,recipe_count,B_COUNT-1,TECH_COUNT);
    return n<1;
}
