#include "game.h"

int test_campaign(void);
int test_journey(void);
int test_opening(void);
int report_balance(void);
int test_factory(void);
int test_refuel(void);
int test_outpost(void);
int test_settlement(void);
int test_jobs(void);
int test_sim(void);
int test_casting(void);
int test_labs(void);
int test_process_labs(void);
int test_circuit(void);
int test_annex(void);
int test_workshop(void);
int test_kinetics(void);
int test_piston_labs(void);
int test_sorter_labs(void);
int test_loom_labs(void);
int test_bridge(void);
int test_procure(void);
int test_bench_order(void);
int test_sourcing(void);
int test_belt_world(void);
int test_lands(void);
int test_nursery(void);
int test_dawn(void);
int test_crown(void);
int test_starport(void);
int test_lift(void);
int test_convoy(void);
int test_yard(void);
int test_probe(void);
int test_service(void);
int test_helios(void);
int test_gridwatch(void);
int test_boreline(void);
int test_freight(void);
int test_fuel_guard(void);
int test_studies(void);
int test_armada(void);
int test_routes(void);
int test_terrain(void);
int test_expedition(void);
int test_landmark(void);
int test_foundry(void);
int test_ground(void);
int test_jam(void);
int test_mill(void);
int test_contracts(void);
int test_refinery(void);
int test_dispatch(void);
int test_cache(void);
int test_autosave(void);
int test_reserves(void);
int test_relays(void);
int test_industrial(void);
int test_worksites(void);
int test_fieldwork(void);
int test_drones(void);

int main(int argc,char **argv){
    define_matter();define_catalog();
    if(argc>1&&!strcmp(argv[1],"--balance"))return report_balance();
    if(argc>1&&!strcmp(argv[1],"Journey"))return test_journey();
    struct {const char *name;int(*run)(void);} suites[]={
        {"Terrain",test_terrain},{"Lands",test_lands},{"Nursery",test_nursery},{"Dawn",test_dawn},{"Helios",test_helios},{"Belt",test_belt_world},{"Crown",test_crown},{"Starport",test_starport},{"Lift",test_lift},{"Convoy",test_convoy},{"Yard",test_yard},{"Probe",test_probe},{"Service",test_service},{"Power",test_gridwatch},{"Boreline",test_boreline},{"Freight",test_freight},{"FuelGuard",test_fuel_guard},{"Studies",test_studies},{"Armada",test_armada},{"Routes",test_routes},{"Matter",test_sim},{"Casting",test_casting},{"Experiments",test_labs},{"ProductionTrials",test_process_labs},
        {"Circuits",test_circuit},{"Kinetics",test_kinetics},{"Pistons",test_piston_labs},{"Sorters",test_sorter_labs},{"Looms",test_loom_labs},{"Annex",test_annex},{"Workshop",test_workshop},{"Bridge",test_bridge},{"Supplies",test_procure},{"Sourcing",test_sourcing},{"Bench",test_bench_order},
        {"Manufacturing",test_jobs},{"Logistics",test_factory},{"Refuel",test_refuel},{"Outposts",test_outpost},
        {"Settlement",test_settlement},{"Foundry",test_foundry},{"Ground",test_ground},{"Jam",test_jam},{"Dispatch",test_dispatch},
        {"Mill",test_mill},{"Refinery",test_refinery},{"Contracts",test_contracts},
        {"Expedition",test_expedition},{"Landmarks",test_landmark},{"Cache",test_cache},{"Autosave",test_autosave},{"Reserves",test_reserves},
        {"Signals",test_relays},{"Worksites",test_worksites},{"Fieldwork",test_fieldwork},{"Drones",test_drones},{"Industrial",test_industrial},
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
