#include "app.h"
#include "solar.h"
#include "drones.h"
#include "studies.h"
#include "procure.h"
#include "sourcing.h"
#include "landmark.h"

// The HUD and the field guide use the same instruction. Recompute it from
// stock on hand, so trade, refunds, automation and different build orders
// all move the guide forward without a second save-game quest log.
enum Task { GATHER, MAKE, BUILD_STATION, STUDY, DISPATCH, WAIT_JOB, WAIT_TECH, INSPECT, LOOKUP, ORBITAL };
typedef struct {
    enum Task kind;
    int index, amount, chain, batches, focus, build, trip;
    bool recursive,scout,wood_recipe;
    Id item;
    Point site,mine;
    Stack supply;
    bool drones;
    char title[72], hint[128], context[128];
} Step;

static int unmet(Game *g, const int req[3]) {
    for (int i = 0; i < 3; i++)
        if (req[i] > 0 && !unlocked(g, req[i])) return req[i];
    return 0;
}

static int next_tech(Game *g, int age) {
    const Progress *p=&g->s.p;
    // Respect an explicit goal, even when its dependency is an optional
    // study from an earlier chapter. A future wish cannot block this Hub.
    int selected=0;
    if(age==p->tier){
        selected=studies_next(g);
        if(!selected&&p->manifest_kind==MAN_STUDY&&p->manifest_id>0&&
           p->manifest_id<TECH_COUNT&&!unlocked(g,p->manifest_id))selected=p->manifest_id;
        if(tech_tier(selected)>age)selected=0;
    }
    int t=selected?selected:unmet(g,stages[age].requires);
    if(!selected&&age==0&&t&&!unlocked(g,T_STUDY))t=T_STUDY;
    // The first crew can gather the deep ores for the shield branch.
    if(!selected&&age==tech_tier(T_DRONES)&&!unlocked(g,T_DRONES)&&!unmet(g,techs[T_DRONES].requires))
        t=T_DRONES;
    for(int n=0;t&&n<TECH_COUNT;n++){
        int dep=unmet(g,techs[t].requires);
        if(!dep)break;
        t=dep;
    }
    return t;
}

static int research_seconds(Game *g){
    const Progress *p=&g->s.p;
    int rate=p->studies.managed?studies_speed(g):100;
    if(!rate)return 0;
    int64_t work=(int64_t)p->research_left*100-p->studies.credit;
    return (int)((work+30*rate-1)/(30*rate));
}

static Stack missing(Game *g, const Stack *cost, int count, int batches) {
    for (int i = 0; i < count; i++) {
        Stack s = cost[i];
        if (!s.id) continue;
        for (int j = 0; j < i; j++)
            if (cost[j].id == s.id) s.n += cost[j].n;
        s.n *= batches;
        if (inventory(g, s.id) < s.n) return s;
    }
    return (Stack){0};
}

static int pending(Game *g, Id id) {
    return order_pending(g,id);
}

// Prefer a standard recipe with a station already on the ground. Check
// byproducts too, e.g. tailings from the ore washing line.
static int route(Game *g, Id id) {
    int choice = -1, best = 0;
    for (int i = 0; i < recipe_count; i++) {
        const Recipe *r = &recipes[i];
        if (r->out.id != id && (r->by.id != id || !r->by.n)) continue;
        bool ready = unlocked(g, r->tech) && unlocked(g, machines[r->machine].tech);
        int score = 1 + ready * 16 + (r->out.id == id) * 8 +
                    (!r->machine || g->placed[r->machine]) * 4 +
                    (r->machine < B_KILN_ROOM) * 2 + afford(g, r->in, 4, 1);
        // Deep deposits are lean. Leach washed ore in a pressure reactor
        // before the mantle extractor, tripling the output per deposit.
        if (ready && r->machine==B_TAP && r->out.id==id && id<MAT_COUNT &&
            has(id,METAL) && r->in[0].id+1==id && g->placed[B_CHEM]) score+=2;
        if (score > best) { choice = i; best = score; }
    }
    return choice;
}

const char *binding(App *a,const char *action) {
    for (int i=0;i<settings_key_count();i++) if (!strcmp(action_name(i),action)) {
        const char *key=key_name(a,i);
        if (key && *key) return key;
    }
    return action;
}

static void shaft_hint(App *a,Step *s) {
    const Robot *bot=&a->g->s.bot;
    long long dx=s->site.x-(Pos)floor(bot->x);
    long long dy=s->site.y-(Pos)floor(bot->y);
    if(llabs(dx)>18)
        snprintf(s->hint,sizeof s->hint,"Move %lld %s (%s) to X %lld. Then drill down %lld.",
                 llabs(dx),dx<0?"left":"right",binding(a,dx<0?"Move left":"Move right"),
                 (long long)s->site.x,dy);
    else
        snprintf(s->hint,sizeof s->hint,"%lld below you. Hold %s and drill at your feet. Aim for X %lld, Y %lld.",
                 dy,binding(a,"Descend"),(long long)s->site.x,(long long)s->site.y);
}
static void gather(App *a, Step *s, Point origin) {
    Game *g=a->g;
    Point site;
    s->scout=!drill_site(g,s->item,origin,&site);
    s->mine=ground_origin(g,s->item,s->scout?origin:site);
    bool nearby=llabs(site.x-origin.x)<=36&&llabs(site.y-origin.y)<=36;
    s->wood_recipe=s->item==M_WOOD&&(s->scout||!nearby)&&!g->s.p.sandbox;
    s->kind = GATHER;
    s->site = site;
    snprintf(s->title, sizeof s->title, "Gather %d %s", s->amount, name_of(s->item));
    if(s->scout){
        const char *search=NULL;
        switch(s->item){
        case M_WOOD: search="Look for tree trunks on the surface or craft 2 Heartwood from 3 Amberwood.";break;
        case M_RESIN_WOOD: search="Look for orange wood in tall trees on the surface or on floating islands.";break;
        case M_BARK: case M_LEAF: case M_PETAL: case M_MOSS:
            search="Search the surface for trees in The Garden or The Murk.";break;
        case M_WATER: search="Check cave pools below the pond or look for water in Aster Reef.";break;
        case M_SHARD: search="Look for the broken domes underground or on floating islands.";break;
        default: break;
        }
        if(search)snprintf(s->hint,sizeof s->hint,"No site in view. %s",search);
        else snprintf(s->hint,sizeof s->hint,"No site in view. Explore sideways near Y %lld. Watch for a new marker.",(long long)site.y);
        return;
    }
    if(s->wood_recipe){
        snprintf(s->hint,sizeof s->hint,"Drill at X %lld, Y %lld or craft 2 Heartwood from 3 Amberwood.",
                 (long long)site.x,(long long)site.y);
        return;
    }
    const char *line = NULL;
    switch (s->item) {
    case M_CLAY:
        if (nearby && !g->s.target_item && !unlocked(g,T_POTTERY)) {
            snprintf(s->title,sizeof s->title,"Dig %d red clay",s->amount);
            if (!check_range(a,site.x,site.y)){
                bool left=site.x<g->s.bot.x;
                snprintf(s->hint,sizeof s->hint,"Walk %s with %s to the gold marker under the tree. Hold the left mouse button to dig.",
                         left?"left":"right",binding(a,left?"Move left":"Move right"));
            }else snprintf(s->hint,sizeof s->hint,"Hold the left mouse button on the marked clay. Collect 8 extra for a kiln.");
            return;
        }
        line="Hold left click on the marked red clay left of the Hub.";
        break;
    case M_WOOD: line = "Hold left click on the marked wood left of the Hub."; break;
    case M_WATER: line = "Use the drill to collect water from the pond right of the Hub."; break;
    case M_SAND: line = "Drill the gold layer just below the grass, right of the Hub."; break;
    case M_SOIL: line = "Drill the brown soil just under the grass at the Hub."; break;
    case M_CU_ORE: line = "Drill the green copper ore between the Hub and the clay."; break;
    case M_SN_ORE: line = "Look for pale blue tin ore below the left leg of the Hub."; break;
    case M_COAL: line = "Drill the dark coal seam under the grass right of the Hub."; break;
    default: break;
    }
    if (!nearby) line=NULL;
    if (unlocked(g,T_DRONES)&&!g->s.p.sandbox&&wing_material(g,s->item))
        snprintf(s->hint,sizeof s->hint,"Drill at X %lld, Y %lld or send drones from the Guide. They need a depot and cell packs.",
                 (long long)site.x,(long long)site.y);
    else if (line) snprintf(s->hint, sizeof s->hint, "%s", line);
    else if(site.y>g->s.bot.y+reach(g)/2&&a->radius>=3)
        shaft_hint(a,s);
    else if (!g->s.target_item && unlocked(g,T_BORE) && s->amount>=24)
        snprintf(s->hint,sizeof s->hint,"Mine at X %lld, Y %lld. Press %s to plan supplies or use a bore.",
                 (long long)site.x,(long long)site.y,binding(a,"Dispatch"));
    else snprintf(s->hint, sizeof s->hint, "Use the drill near X %lld, Y %lld. Hold %s to fly.",
                  (long long)site.x, (long long)site.y,binding(a,"Jetpack"));
}

// Estimate a shopping list when the real planner cannot yet pay a whole
// order. Share leftovers across ingredients and combine repeated trips to
// the same seam. Never spend from this estimate. can_plan is authoritative.
typedef struct {
    int stock[ITEM_COUNT], choice[ITEM_COUNT], visits;
    bool visiting[ITEM_COUNT];
    Stack gather;
} Shopping;

static bool supplies(Game *g, Shopping *list, const Stack *in, int count, int batches, int depth) {
    if (depth>24 || ++list->visits>512) return false;
    for (int i=0;i<count;i++) {
        Id id=in[i].id;
        if (!id) continue;
        int amount=in[i].n*batches;
        int take=min_i(amount,list->stock[id]);
        list->stock[id]-=take;
        amount-=take;
        if (!amount) continue;
        Point site;
        if (guide_source(id,&site) && diggable(id,g->s.p.tier)) {
            if (!list->gather.id) list->gather.id=id;
            if (list->gather.id==id) list->gather.n+=amount;
            continue;
        }
        if (list->visiting[id]) return false;
        if (!list->choice[id]) list->choice[id]=route(g,id)+1;
        int choice=list->choice[id]-1;
        if (choice<0) return false;
        const Recipe *r=&recipes[choice];
        if (!unlocked(g,r->tech) || (r->machine && !g->placed[r->machine])) return false;
        int yield=r->out.id==id?r->out.n:r->by.n;
        int n=1+(amount-1)/yield;
        if (n>BATCH) return false;
        list->visiting[id]=true;
        bool ready=supplies(g,list,r->in,4,n,depth+1);
        list->visiting[id]=false;
        if (!ready) return false;
        list->stock[r->out.id]+=n*r->out.n;
        list->stock[r->by.id]+=n*r->by.n;
        list->stock[id]-=amount;
    }
    return true;
}

// Once the drill is at a seam, include nearby goals in this age that
// need the same material. Never hold up a job that can already be paid for.
static int for_age(Game *g, Id id, int amount) {
    int tier=g->s.p.tier;
    Shopping list={.gather={id,0}};
    memcpy(list.stock,g->s.p.amount,sizeof list.stock);
    for (int i=tier*8;i<tier*8+8;i++) {
        if(unlocked(g,i)||g->s.p.research==i)continue;
        if((i==T_HARVEST||i==T_JETS)&&!g->s.p.studies.running&&
           !(g->s.p.manifest_kind==MAN_STUDY&&g->s.p.manifest_id==i))continue;
        for (int j=0;j<3;j++) supplies(g,&list,&techs[i].cost[j],1,1,0);
    }
    for (int j=0;j<4;j++) supplies(g,&list,&stages[tier].cost[j],1,1,0);
    return max_i(amount,min_i(free_space(g,id),list.gather.n));
}

static bool generator(int k) {
    return k==B_SOLAR || k==B_TURBINE || k==B_GENERATOR ||
           k==B_GEO || k==B_REACTOR || k==B_FUSION;
}

// Scale the grid as heavier stations come online. Aim for at least
// half speed at peak daylight. A brownout slows every powered order.
static bool expand_grid(Game *g, int station) {
    int demand=machines[station].watts, peak=0;
    for (int k=1;k<B_COUNT;k++) {
        int w=g->placed[k]*machines[k].watts;
        if (generator(k)) peak+=w;
        else if (k!=B_BATTERY) demand+=w;
    }
    return peak*2<demand;
}

// Find the affected network. An array elsewhere on the planet is no
// help here. For a paid order the current step may use a different station.
static void inspect(App *a,Step *s,int kind,Building *b) {
    Game *g=a->g;
    if (!b) b=first_machine(g,kind);
    if (!b) for (int i=0;i<g->s.used;i++) {
        Building *candidate=&g->s.buildings[i];
        if (candidate->kind==kind && !candidate->ghost) { b=candidate; break; }
    }
    s->kind=INSPECT;
    s->index=kind;
    s->focus=b?(int)(b-g->s.buildings):-1;
    snprintf(s->title,sizeof s->title,"Check %s",machines[kind].name);
    const char *hint;
    if (!b) {
        hint="Rebuild this station to continue the order.";
        s->build=kind;
    }
    else if (b->disabled) hint="Open the station and select Resume.";
    else if (a->paused) {
        snprintf(s->hint,sizeof s->hint,"Time is paused. Press %s to start the machines.",binding(a,"Pause time"));
        return;
    } else if (b->status==NEED_ROOM || b->status==WRONG_MATERIAL)
        hint="Check the walls and seal the room in front of this controller.";
    else if (b->status==PAUSED || !machines[kind].watts || b->fraction)
        hint="Check nearby signal switches and the station controls.";
    else {
        Building *solar=NULL,*fuel=NULL,*paused=NULL;
        for (int i=0;i<g->s.used;i++) {
            Building *other=&g->s.buildings[i];
            if (!b->network || other->network!=b->network || other->ghost || !generator(other->kind)) continue;
            if (other->disabled) paused=other;
            else if (other->kind==B_SOLAR) solar=other;
            else fuel=other;
        }
        if (fuel) {
            s->focus=(int)(fuel-g->s.buildings);
            snprintf(s->title,sizeof s->title,"Feed %s",machines[fuel->kind].name);
            hint=machines[fuel->kind].help;
            if (fuel->kind==B_TURBINE) hint="Load steam into the turbine. Pipe more from a boiler.";
        } else if (paused && !solar) {
            s->focus=(int)(paused-g->s.buildings);
            snprintf(s->title,sizeof s->title,"Resume %s",machines[paused->kind].name);
            hint="Open the generator and select Resume to restore power.";
        } else if (solar && !solar_output(solar,solar_light(g),SOLAR_STRIPS) && solar->y<=64) {
            int backup=unlocked(g,T_FUSION)?B_FUSION:unlocked(g,T_ORGANIC)?B_GENERATOR:B_TURBINE;
            const char *fuel=backup==B_FUSION?"heavy water":backup==B_GENERATOR?"crude oil":"steam";
            snprintf(s->title,sizeof s->title,"Restore night power");
            snprintf(s->hint,sizeof s->hint,"Build a %s within 6 tiles. Load %s. Press %s to speed up time.",
                     machines[backup].name,fuel,binding(a,"Faster"));
            s->build=backup;
            return;
        } else if (solar) {
            s->focus=(int)(solar-g->s.buildings);
            snprintf(s->title,sizeof s->title,"Check %s",machines[B_SOLAR].name);
            if(solar->y<=64){
                SolarScan scan=solar_scan(&g->w,solar);
                for(int i=0;i<SOLAR_STRIPS;i++)if(scan.shade[i]){
                    Id id=scan.shade[i];
                    snprintf(s->title,sizeof s->title,"%s blocks the array",name_of(id));
                    snprintf(s->hint,sizeof s->hint,"%s",mat[id].state==LIQUID?
                        "Drill the liquid above the panel. Fit a glass cover at the station to keep rain out.":
                        "Open the station and select View roof. Clear the material above the panel.");
                    return;
                }
            }
            hint=solar->y>64 ? "Build a surface array and connect it with grid poles." :
                "Keep 32 cells clear above the array. Add a turbine to cover the night shift.";
            s->build=B_SOLAR;
        } else {
            hint="Place an array within 6 tiles or link to one with grid poles.";
            s->build=B_SOLAR;
        }
    }
    snprintf(s->hint,sizeof s->hint,"%s",hint);
}

// Only quote work the player can start here. The forecast already subtracts
// paid jobs and deliveries. Leave room in the pack for their future outputs.
// Keep this separate from s->site: the HUD has no target until the player opts in.
static bool supply_during_wait(App *a,Step *s) {
    Game *g=a->g;
    if(a->panel!=GUIDE||!g->s.p.tier||a->age!=rank_of(g)||g->w.terrain!=PLANET)return false;
    Sourcing forecast;
    age_sourcing(g,&forecast);
    bool crews=unlocked(g,T_DRONES)&&g->placed[B_DEPOT]&&inventory(g,P_DRONE);
    int64_t cuts=(int64_t)automation_stock(g,P_BATTERY)*wing_pack(g);
    for(int i=0;i<forecast.count;i++){
        const SourceRow *row=&forecast.rows[i];
        Id id=row->id;
        if(row->missing<=s->supply.n)continue;
        int room=free_space(g,id)-pending(g,id);
        if(room<=row->incoming)continue;
        int n=min_i(row->missing,room-row->incoming);
        Point site;
        if(n<=s->supply.n||!drill_site(g,id,row->site,&site))continue;
        Point mine=ground_origin(g,id,site);
        bool drones=false;
        if(crews&&row->drone){
            int mark=guide_mine(g,mine,id,false);
            if(mark>=0&&!g->s.p.wings[mark].drones&&cuts+g->s.p.wings[mark].charge>=n){
                int dock=depot_for_site(g,mine);
                drones=dock>=0&&depot_powered(g,&g->s.buildings[dock]);
            }
        }
        if(!drones&&!check_range(a,site.x,site.y))continue;
        s->supply=(Stack){id,n};
        s->mine=drones?mine:site;
        s->drones=drones;
    }
    return s->supply.id!=0;
}

static const char *supply_hint(const Step *s){
    return s->drones?"Preview a drone order for this age.":"Gather supplies within drill range.";
}

static void wait_job(App *a,Step *s) {
    Game *g=a->g;
    s->kind=WAIT_JOB;
    snprintf(s->title,sizeof s->title,"%s in progress",name_of(s->item));
    snprintf(s->hint,sizeof s->hint,"The order is queued. Check production for details.");
    for (int i=0;i<g->s.job_count;i++) {
        Job *j=&g->s.jobs[i];
        bool pending=false;
        for(int k=j->step;k<j->count;k++){
            const Recipe *out=&recipes[j->steps[k].recipe];
            int n=j->steps[k].batches;
            if ((out->out.id==s->item && out->out.n*n>j->steps[k].keep_out) ||
                (out->by.id==s->item && out->by.n*n>j->steps[k].keep_by)){pending=true;break;}
        }
        if(!pending)continue;
        const Recipe *r=&recipes[j->steps[j->step].recipe];
        Building *b=j->station>=0?&g->s.buildings[j->station]:
                    r->machine?first_machine(g,r->machine):NULL;
        if (r->machine && (!b || b->disabled || !b->fraction ||
            b->status==NEED_ROOM || b->status==WRONG_MATERIAL)) {
            inspect(a,s,r->machine,b);
            return;
        }
        Id full=j->ticks==1?blocked_output(g,r):0;
        if(full){
            snprintf(s->title,sizeof s->title,"%s storage full",name_of(full));
            snprintf(s->hint,sizeof s->hint,"Use the excess or build another crate. This order will resume when the output fits.");
            s->build=B_CRATE;
        }else if (a->paused) snprintf(s->hint,sizeof s->hint,"Press %s to resume production.",binding(a,"Pause time"));
        else if (b && b->fraction<80) {
            snprintf(s->hint,sizeof s->hint,"Power at %d%%. Place more arrays within 6 tiles or run a turbine.",b->fraction);
            s->build=B_SOLAR;
        } else if (supply_during_wait(a,s)) {
            if(j->count>1)
                snprintf(s->hint,sizeof s->hint,"Step %d of %d. Making %s.\n%s",j->step+1,j->count,
                         name_of(r->out.id),supply_hint(s));
            else snprintf(s->hint,sizeof s->hint,"Finished goods go into your pack.\n%s",supply_hint(s));
        } else if (j->count>1)
            snprintf(s->hint,sizeof s->hint,"Step %d of %d. Making %s. Press %s to speed up.",j->step+1,j->count,
                     name_of(r->out.id),binding(a,"Faster"));
        else snprintf(s->hint,sizeof s->hint,"Press %s to speed up. Finished goods go into your pack.",binding(a,"Faster"));
        return;
    }
}

static void construction_hint(App *a,Step *s,int k) {
    s->kind=BUILD_STATION;
    s->index=k;
    snprintf(s->title,sizeof s->title,"Build %s",machines[k].name);
    if (k==B_DRILL) {
        snprintf(s->hint,sizeof s->hint,"Point down over ore. Press %s, filter by ore, then load steam.",binding(a,"Scan"));
        return;
    }
    const char *hint="Place on a clear tile beside the Hub, outside the landing legs.";
    if (k==B_SOLAR) hint=a->g->placed[k] ?
        "Add power for heavier machines. Keep 32 cells clear above the array." :
        "Place at the surface with 32 clear cells above it. Works by day.";
    else if (k==B_CRUSHER) hint="Load 16 Malachite on Automatic for the First shift project.";
    else if (k==B_BOILER) hint="Place on clear ground. Water and coal make steam for the assembler and bore.";
    else if (k==B_ASSEMBLER) hint="Open Dispatch and set a target of 32 steam. Prepare steam to start shipping.";
    else if (k==B_BELT) hint="Place to the right of the bore. Point the arrow right.";
    else if (k==B_CRATE) hint="Place just right of the belt. Use Take all to collect the ore.";
    else if (machines[k].watts) hint="Place within 6 tiles of the array or a connected grid pole.";
    snprintf(s->hint,sizeof s->hint,"%s",hint);
}

void plan_trip(App *a, Id item, int more, Point site) {
    Game *g=a->g;
    if(!item||item>=MAT_COUNT||more<=0||!diggable(item,rank_of(g)))return;
    int extra=min_i(free_space(g,item),more);
    if(extra<=0){notice(g,GOLD,"Make room for %s first.",name_of(item));return;}
    g->s.target_item=0;
    a->trip_goal=inventory(g,item)+extra;
    a->trip_item=item;
    select_tool(a,DRILL,0);
    drill_site(g,item,site,&site);
    focus_camera(a,site.x,site.y);
    notice(g,CYAN,"Gather %d more %s   /   Guide to stop tracking",extra,name_of(item));
}

static int extra_for_trip(Game *g, const Step *s) {
    if(!g->s.p.tier||g->s.p.won||g->s.p.sandbox||g->s.target_item||
       s->kind!=GATHER||g->w.terrain!=PLANET||unlocked(g,T_DRONES))return 0;
    Sourcing forecast;
    age_sourcing(g,&forecast);
    for(int i=0;i<forecast.count;i++){
        SourceRow *row=&forecast.rows[i];
        if(row->id!=s->item)continue;
        int more=min_i(max_i(row->missing,s->trip),free_space(g,s->item));
        return more>s->amount?more:0;
    }
    return s->trip;
}

static Step instruction(App *a) {
    Game *g=a->g;
    Progress *p = &g->s.p;
    Step s = {.site = {LIMIT, LIMIT},.chain=-1};
    int target = g->s.target_item;
    if(a->trip_item&&!target) {
        Point pt;
        if(guide_source(a->trip_item,&pt)){
            s.item=a->trip_item;
            s.amount=max_i(0,a->trip_goal-inventory(g,s.item));
            gather(a,&s,pt);
            snprintf(s.context,sizeof s.context,"Supply trip   /   %s",ages[rank_of(g)]);
            snprintf(s.title,sizeof s.title,"%s   /   %d of %d",name_of(s.item),inventory(g,s.item),a->trip_goal);
            if(!free_space(g,s.item))snprintf(s.hint,sizeof s.hint,"Pack full. Build a crate or stop this trip in the Guide.");
            else if(s.scout||s.wood_recipe)return s;
            else if(s.site.y>g->s.bot.y+reach(g)/2&&a->radius>=3&&!unlocked(g,T_DRONES))
                shaft_hint(a,&s);
            else snprintf(s.hint,sizeof s.hint,"Gather %d more near X %lld, Y %lld. Press %s to end the trip early.",s.amount,
                         (long long)s.site.x,(long long)s.site.y,binding(a,"Guide"));
            return s;
        }
    }
    if (target) {
        s.item = target==M_COAL_SEAM?M_COAL:(Id)target;
        Point pt;
        if (guide_source(s.item, &pt) && g->w.terrain == PLANET) {
            s.amount = 1;
            gather(a, &s, pt);
        } else {
            s.kind = LOOKUP;
            snprintf(s.hint, sizeof s.hint, "Open the item record to see sources and uses.");
        }
        snprintf(s.title, sizeof s.title, "%s  /  %d held", name_of(s.item), inventory(g,s.item));
        snprintf(s.context, sizeof s.context, "Tracked item");
        return s;
    }
    if (p->sandbox || p->won) {
        s.kind = ORBITAL;
        s.item = P_BEACON;
        snprintf(s.title, sizeof s.title, "%s", p->sandbox ? "Free construction" : "The signal reached orbit");
        snprintf(s.hint, sizeof s.hint, "%s", p->sandbox ?
            "Open the palette to paint matter or use Build for machines." :
            "Open the orbital program to launch more cargo.");
        return s;
    }
    const Stage *stage = &stages[p->tier];
    int tech = p->research ? p->research : next_tech(g, p->tier);
    bool preparing_drones=tech==T_DRONES;
    int station = 0;
    // Put Dispatch to work as soon as the steam assembler is available.
    // Never delay a ready Hub payment or interrupt a running study.
    if(p->tier==1&&!p->research&&unlocked(g,T_LOGISTICS)&&!g->placed[B_ASSEMBLER]&&
       (tech||!afford(g,stage->cost,4,1)))station=g->placed[B_BOILER]?B_ASSEMBLER:B_BOILER;
    // Boreshops are optional. A free-standing belt somewhere else in
    // the world says nothing about ore production at the delivery site.
    if(p->tier==1&&!station&&!tech&&!afford(g,stage->cost,4,1)&&!unlocked(g,T_BORE))tech=T_BORE;
    if(p->studies.running&&(!p->research||p->studies.managed)){
        if(!g->placed[B_COMPUTER])station=B_COMPUTER;
        else if(!studies_speed(g)){
            inspect(a,&s,B_COMPUTER,NULL);
            snprintf(s.context,sizeof s.context,"Research program  /  %s",techs[tech].name);
            return s;
        }
    }
    Stack need = {0};
    const char *goal = stage->name;
    // Follow only the first unfinished dependency. The depth bound prevents
    // circular alternate recipes from turning into an unbounded search.
    for (int depth = 0; depth < 40; ++depth) {
        if (station) {
            if (machines[station].watts && !generator(station) && unlocked(g,T_SOLAR) && expand_grid(g,station))
                station=B_SOLAR;
            const Machine *m = &machines[station];
            goal = m->name;
            need = missing(g, m->cost, 3, 1);
            if (!need.id) {
                if ((station==B_DRILL||station==B_ASSEMBLER) && !inventory(g,M_STEAM)) need=(Stack){M_STEAM,8};
                else { construction_hint(a,&s,station); break; }
            }
            station = 0;
        } else if (!need.id && tech) {
            int pre = unmet(g, techs[tech].requires);
            if (pre) { tech = pre; continue; }
            bool bench=tech_tier(tech)>0||p->studies.managed||(p->studies.running&&!p->research);
            if (bench && !g->placed[B_LAB]) {
                if (!unlocked(g, T_STUDY)) tech = T_STUDY;
                else station = B_LAB;
                continue;
            }
            if (bench && !first_machine(g,B_LAB)) {
                s.item=P_KIT0;
                inspect(a,&s,B_LAB,NULL);
                break;
            }
            const Tech *t = &techs[tech];
            bool busy = p->research == tech;
            goal = t->name;
            if(!busy){
                need=missing(g,t->cost,3,1);
                if(p->studies.running&&(!need.id||need.id==P_BATTERY)){
                    for(int i=0;i<3;i++){
                        Stack part=t->cost[i];
                        if(part.id==P_BATTERY&&automation_stock(g,P_BATTERY)<part.n)
                            need=(Stack){P_BATTERY,part.n+p->reserve_packs};
                    }
                }
            }
            if (!need.id) {
                s.kind = busy ? WAIT_TECH : STUDY;
                s.index = tech;
                s.item = t->cost[0].id;
                snprintf(s.title, sizeof s.title, "%s", t->name);
                int seconds=research_seconds(g);
                if(!busy&&p->studies.running)
                    snprintf(s.hint,sizeof s.hint,"%s",a->paused?"Resume time to start the next study.":"The mainframe starts this study when a bench is free.");
                else if (busy && a->paused)
                    snprintf(s.hint,sizeof s.hint,"Press %s to resume research.",binding(a,"Pause time"));
                else if (busy && supply_during_wait(a,&s))
                    snprintf(s.hint,sizeof s.hint,"%d seconds left. %s",seconds,supply_hint(&s));
                else if (busy && unlocked(g,T_LOGISTICS))
                    snprintf(s.hint,sizeof s.hint,"%d seconds left. Press %s to set stock targets while you wait.",
                             seconds,binding(a,"Dispatch"));
                else if (busy)
                    snprintf(s.hint,sizeof s.hint,"%d seconds left. Press %s to speed up research.",
                             seconds,binding(a,"Faster"));
                else snprintf(s.hint,sizeof s.hint,"Press %s for Research. Check the cost, then choose Start research.",
                              binding(a,"Research"));
                break;
            }
        } else if (!need.id) {
            need = missing(g, stage->cost, 4, 1);
            if (!need.id) {
                s.kind = DISPATCH;
                s.item = P_BEACON;
                snprintf(s.title, sizeof s.title, "%s", stage->name);
                if (a->panel==GUIDE)
                    snprintf(s.hint,sizeof s.hint,"Choose Deliver cargo to Hub to complete this age.");
                else snprintf(s.hint,sizeof s.hint,"Press %s to deliver the cargo to the Hub from anywhere.",binding(a,"Guide"));
                break;
            }
        }
        s.item = need.id;
        s.amount = need.n - inventory(g, need.id);
        int queued = pending(g, need.id);
        if (queued >= s.amount) {
            wait_job(a,&s);
            break;
        }
        s.amount -= queued;
        Point pt;
        if (guide_source(need.id, &pt) && diggable(need.id, p->tier)) { gather(a, &s, pt); break; }
        int id = route(g, need.id);
        if (id < 0) break;
        const Recipe *r = &recipes[id];
        int locked = !unlocked(g, r->tech) ? r->tech : machines[r->machine].tech;
        if (!unlocked(g, locked)) {
            if (tech_tier(locked) > p->tier || locked == tech) break;
            tech = locked;
            need = (Stack){0};
            continue;
        }
        if (r->machine && !g->placed[r->machine]) {
            station = r->machine;
            continue;
        }
        int yield = r->out.id == need.id ? r->out.n : r->by.n;
        int batches = bound((s.amount + yield - 1) / yield, 1, BATCH);
        if (s.chain<0) { s.chain=id; s.batches=batches; }
        if (g->s.job_count>=MAX_TASKS) {
            s.kind=WAIT_JOB;
            snprintf(s.title,sizeof s.title,"Production queue full");
            snprintf(s.hint,sizeof s.hint,"Finish or cancel an order to free a slot.");
            break;
        }
        if (can_plan(g,id,batches*r->out.n)) {
            s.kind=MAKE;
            s.index=id;
            s.amount=batches;
            s.recursive=!afford(g,r->in,4,batches);
            snprintf(s.title,sizeof s.title,"Make %d %s",batches*r->out.n,name_of(r->out.id));
            if(s.recursive)
                snprintf(s.hint,sizeof s.hint,"Press %s for Craft. Open a missing part or use Review chain to check all costs.",binding(a,"Craft"));
            else if(r->machine)
                snprintf(s.hint,sizeof s.hint,"Press %s for Craft. A free %s uses your pack. Press %s over it for manual loading.",
                         binding(a,"Craft"),machines[r->machine].name,binding(a,"Scan"));
            else if(batches==1)
                snprintf(s.hint,sizeof s.hint,"Press %s for Craft. Shift-click the product to make one batch from your pack.",binding(a,"Craft"));
            else snprintf(s.hint,sizeof s.hint,"Press %s for Craft. Check the %d batches, then choose Craft %d.",
                          binding(a,"Craft"),batches,batches*r->out.n);
            break;
        }
        need=missing(g,r->in,4,batches);
        if (!need.id) {
            inspect(a,&s,r->machine,NULL);
            break;
        }
        if (s.chain==id && !g->s.job_count) {
            Shopping list={0};
            memcpy(list.stock,p->amount,sizeof list.stock);
            if (supplies(g,&list,r->in,4,batches,0) && list.gather.id &&
                list.gather.n<=free_space(g,list.gather.id) && guide_source(list.gather.id,&pt)) {
                s.item=list.gather.id;
                s.amount=list.gather.n;
                gather(a,&s,pt);
                goal=name_of(r->out.id);
                break;
            }
        }
        goal = name_of(r->out.id);
    }
    if (!s.title[0]) {
        s.kind = LOOKUP;
        snprintf(s.title, sizeof s.title, "Find %s", name_of(s.item));
        snprintf(s.hint, sizeof s.hint, "Check the material record for other ways to obtain it.");
    }
    // Leave the rest of this age's ore for the crews once the study finishes.
    if (s.kind==GATHER && !preparing_drones && unlocked(g,T_POTTERY) && !g->s.job_count) {
        int n=for_age(g,s.item,s.amount);
        if (n>s.amount&&p->tier&&!unlocked(g,T_DRONES)) {
            // The HUD can advance as soon as the current job is paid.
            // Offer the longer trip separately so opting in pins its total.
            s.trip=n;
        } else if (n>s.amount) {
            s.amount=n;
            snprintf(s.title,sizeof s.title,"Gather %d %s",n,name_of(s.item));
            goal=ages[p->tier];
        }
    }
    if (s.kind==BUILD_STATION || s.kind==STUDY || s.kind==WAIT_TECH || s.kind==DISPATCH)
        goal=ages[p->tier];
    snprintf(s.context, sizeof s.context, "Next step  /  %s", goal);
    return s;
}

void guide_hint(App *a, char *label, int llen, char *hint, int hlen, Point *target) {
    Step s = instruction(a);
    if (llen > 0) snprintf(label, (size_t)llen, "%s", s.title);
    if (hlen > 0) {
        if (s.kind==BUILD_STATION && (a->tool!=BUILD || a->kind!=s.index))
            snprintf(hint,(size_t)hlen,"Press %s for Build. Choose Place building, then click a clear tile.",binding(a,"Build"));
        else if (s.kind==GATHER && !s.scout && a->tool!=DRILL && !a->g->s.p.sandbox) {
            int slot=0;
            while (slot<POINTS && a->bar[slot].tool!=DRILL) slot++;
            if (slot<POINTS) snprintf(hint,(size_t)hlen,"Press %d for the drill. %s",(slot+1)%10,s.hint);
            else snprintf(hint,(size_t)hlen,"Press %s and select the site to equip your drill.",binding(a,"Guide"));
        } else snprintf(hint, (size_t)hlen, "%s", s.hint);
    }
    if (target) *target = s.scout?(Point){LIMIT,LIMIT}:s.site;
}

// Both the menu key and the Guide link land on the same choice. Only
// the destination can charge for research, submit orders or equip a tool.
static Panel destination(const Step *s) {
    switch(s->kind){
    case STUDY: case WAIT_TECH:return RESEARCH;
    case MAKE: case WAIT_JOB:return FABRICATE;
    case BUILD_STATION:return CONSTRUCT;
    default:return CLOSED;
    }
}

static void open_step(App *a,const Step *s) {
    switch(s->kind){
    case STUDY: case WAIT_TECH:
        if(a->g->s.p.studies.running&&(a->panel==CLOSED||a->age==rank_of(a->g))){
            study_view(a,s->index);
            return;
        }
        pick_tech(a,s->index);
        break;
    case MAKE:
        pick_recipe(a,s->index);
        a->qty=s->amount;
        break;
    case BUILD_STATION:pick_building(a,s->index);break;
    case WAIT_JOB:
        open_panel(a,FABRICATE);a->tab=4;
        for(int i=0;i<a->g->s.job_count;i++){
            int ri=a->g->s.jobs[i].recipe;
            if(recipes[ri].out.id==s->item){a->selected=i;a->recipe=ri;break;}
        }
        return;
    default:return;
    }
    a->guided=s->index+1;
}

void navigate_panel(App *a,Panel panel) {
    bool hud=a->panel==CLOSED&&a->prefs.tips;
    bool guide=a->panel==GUIDE&&!a->sub&&a->age==rank_of(a->g);
    if((hud||guide)&&!a->g->s.p.sandbox&&(panel==RESEARCH||panel==FABRICATE||panel==CONSTRUCT)){
        Step s=instruction(a);
        if(panel==destination(&s)&&(guide||s.kind!=WAIT_JOB)){
            open_step(a,&s);return;
        }
    }
    open_panel(a,panel);
}

bool guide_lesson(App *a,char *out,size_t size) {
    int id=a->guided-1;
    if(id<0)return false;
    const char *back=binding(a,"Guide");
    if(a->panel==RESEARCH&&id==a->detail&&!a->sub){
        if(unlocked(a->g,id))snprintf(out,size,"Study complete. Press %s for the next step.",back);
        else if(a->g->s.p.research==id)snprintf(out,size,"Research started. Press %s to see what you can do while you wait.",back);
        else snprintf(out,size,"Guide    /    Start research pays the listed cost. Press %s to return to Guide.",back);
    }else if(a->panel==CONSTRUCT&&id==a->detail&&!a->modal)
        snprintf(out,size,"Guide    /    Choose Place building, then click a clear tile to spend the parts.");
    else if(a->panel==STATION&&a->selected>=0&&a->selected<a->g->s.used){
        Building *b=&a->g->s.buildings[a->selected];
        if(reserved(a->g,b))snprintf(out,size,"Craft is using this station. The local recipe resumes when the order finishes.");
        else if(a->tab==0&&b->recipe!=id)snprintf(out,size,"Choose a recipe here to run the machine with local inputs. Then open Load.");
        else snprintf(out,size,"Load each ingredient. Use Take output to move finished goods into your pack.");
    }else if(a->panel==FABRICATE&&id==a->recipe&&a->tab!=4){
        if(a->modal==CRAFT_CHAIN)snprintf(out,size,"Guide    /    Queue chain pays for every step. Back lets you make parts separately.");
        else if(a->modal)return false;
        else if(order_pending(a->g,recipes[id].out.id))
            snprintf(out,size,"Order in progress. Open Queue to see each step or press %s to return to Guide.",back);
        else if(recipes[id].machine)
            snprintf(out,size,"Guide    /    Inspect the station to load it yourself. Press %s to return to Guide.",back);
        else snprintf(out,size,"Guide    /    Press %s to search. Shift-click makes one batch. %s returns to Guide.",slash_search(a)?"/":"Cmd/Ctrl+F",back);
    }else return false;
    return true;
}

// Age selector, shared between the Hub log and the research tree. The small
// cells below the age name record the eight individual technology unlocks.
static Rect chapters(App *a, Rect r) {
    Game *g = a->g;
    Canvas *c = &a->screen;
    int h = r.h < 525 ? 45 : 53;
    for (int i = 0; i < TIERS; i++) {
        int x = r.x + i*(r.w+5)/TIERS;
        Rect slot = {x, r.y, r.x+(i+1)*(r.w+5)/TIERS-x-5, h};
        bool on = a->age == i, hot = over(a, slot);
        Color tint = on ? GOLD : i <= rank_of(g) ? CYAN : MUTED;
        panel_box(c, slot, hot ? UI_HOVER : on ? 0x2c3036 : UI_SHEET, on ? GOLD : UI_EDGE);
        int size = 17;
        while (size > 13 && width(BOLD,size,ages[i]) > slot.w-8) size--;
        center(c, (Rect){x,r.y,slot.w,h-9}, BOLD, size, tint, ages[i]);
        for (int t = 0; t < 8; t++) {
            int p = x+7+t*(slot.w-12)/8;
            box(c, p, r.y+h-9, x+5+(t+1)*(slot.w-12)/8-p, 3, unlocked(g,i*8+t) ? CYAN : 0x425568);
        }
        if (hot) tip(a,ages[i],"Age %d  /  %s. %s",i+1,stages[i].name,
                     i>rank_of(g) ? "Complete earlier Hub deliveries to enter this age." : "Select to inspect this age.");
        if (click(a,slot)) { a->age = i; a->detail = -1; a->scroll = 0; }
    }
    r.y += h+10;
    r.h -= h+10;
    return r;
}

static void check(Canvas *c,int x,int y,bool done,Color tint) {
    ring(c,x,y,8,tint);
    if (done) for (int d=0;d<=1;d++) {
        line(c,x-4,y+d,x-1,y+3+d,tint);
        line(c,x-1,y+3+d,x+4,y-3+d,tint);
    }
}

static void tech_link(App *a, Rect r, int t) {
    Canvas *c = &a->screen;
    bool ok = unlocked(a->g,t), hot = over(a,r);
    Color accent = ok ? CYAN : hot ? GOLD : MUTED;
    box(c,r.x,r.y,r.w,r.h,hot ? UI_HOVER : UI_DARK);
    bool compact=r.w<190;
    check(c,r.x+(compact?13:18),r.y+r.h/2,ok,accent);
    fit(c,r.x+(compact?26:35),r.y+(r.h-18)/2,r.w-(compact?30:57),BOLD,18,ok ? CYAN : WHITE,techs[t].name);
    if (!compact) text(c,r.x+r.w-18,r.y+(r.h-18)/2,BOLD,18,accent,">");
    if (hot) tip(a,techs[t].name,"%s",techs[t].info);
    if (click(a,r)) pick_tech(a,t);
}

static void delivery(App *a,Rect r,int age) {
    Canvas *c = &a->screen;
    Game *g = a->g;
    const Stage *m = &stages[age];
    bool past = g->s.p.won || age < rank_of(g);
    bool now = age == rank_of(g) && !past && !g->s.p.sandbox;
    bool ready = now && !unmet(g,m->requires) && afford(g,m->cost,4,1);
    int count = 0;
    for (int i=0;i<3;i++) count += m->requires[i] <= 0 || unlocked(g,m->requires[i]);
    for (int i=0;i<4;i++) count += past || afford(g,m->cost+i,1,1);
    panel_box(c,r,UI_SHEET,UI_EDGE);
    int x=r.x+15,w=r.w-30,y=r.y+11;
    text(c,x,y,BOLD,24,WHITE,"Hub delivery");
    char sum[32];
    snprintf(sum,sizeof sum,"%d / 7 ready",count);
    right_text(c,x+w,y+4,MONO,15,ready ? CYAN : MUTED,sum);
    bar(c,(Rect){x,y+34,w,4},count/7.f,CYAN);
    int bottom=r.y+r.h-13;
    int bh=bound(r.h/11,36,46);
    int row=(r.h-171-bh)/7;
    y+=48;
    text(c,x,y,BOLD,15,MUTED,"RESEARCH");
    if(now&&!g->s.p.research&&!g->s.target_item&&!a->trip_item&&next_tech(g,age)==T_DRONES)
        right_text(c,x+w,y,BOLD,15,GOLD,"Remote construction unlocks mining drones");
    y+=21;
    for (int i=0;i<3;i++,y+=row) {
        tech_link(a,(Rect){x,y,w,row-3},m->requires[i]);
        if (a->panel!=GUIDE) return;
    }
    y+=6;
    text(c,x,y,BOLD,15,MUTED,"CARGO");
    right_text(c,x+w,y,BOLD,15,MUTED,past?"DELIVERED":"HELD / NEEDED");
    y+=21;
    for (int i=0;i<4;i++,y+=row) {
        Rect slot={x,y,w,row-3};
        Stack cargo=m->cost[i];
        if (past) {
            int n=min_i(32,row-5);
            icon(c,cargo.id,x+4,y+1,n);
            textf(c,x+n+14,y+(slot.h-18)/2,REG,18,WHITE,"%d  %s",cargo.n,name_of(cargo.id));
            check(c,x+w-15,y+slot.h/2,true,CYAN);
            if (click(a,slot)) pick_item(a,cargo.id);
        } else stack_row(a,slot,cargo,true);
        if (a->panel!=GUIDE) return;
    }
    const char *reward=age<TIERS-1?ages[age+1]:"Orbital program";
    int spend=0;
    for(int i=0;i<4;i++)if(m->cost[i].id==P_BATTERY)spend+=m->cost[i].n;
    int remaining=inventory(g,P_BATTERY)-spend;
    bool reserve=ready&&spend&&remaining<g->s.p.reserve_packs;
    if(reserve){
        char s[104];snprintf(s,sizeof s,"After delivery   /   %d left   /   Reserve set to %d packs",remaining,g->s.p.reserve_packs);
        fit(c,x,bottom-bh-32,w,BOLD,18,GOLD,s);
    }else textf(c,x,bottom-bh-32,BOLD,18,CYAN,"%s  /  %s",past?"Unlocked":"Unlocks",reward);
    Rect submit={x,bottom-bh,w,bh};
    if(now&&!ready){
        Rect prepare={x,submit.y,w*44/100,bh};
        submit.x+=prepare.w+7;submit.w-=prepare.w+7;
        if(button(a,prepare,"Prepare cargo",CYAN,false)){prepare_manifest(a,MAN_HUB,age);return;}
        if(over(a,prepare))tip(a,"Supplies","Review the bill and order missing cargo. Delivery stays manual.");
    }
    const char *caption=g->s.p.sandbox?"Sandbox  /  all ages open":past?"Delivered":
                        now?"Deliver cargo to Hub":"Complete earlier deliveries";
    if (over(a,submit) && reserve) tip(a,"This uses your reserve","This manual payment unlocks %s. Automatic orders wait until you have more than %d cell packs.",reward,g->s.p.reserve_packs);
    else if (over(a,submit) && now) tip(a,"Hub delivery","%s",ready ?
        "Spend the listed cargo to complete this age." :
        "Complete the research and gather all four cargo stacks. Click a row to inspect it.");
    if (action(a,submit,caption,GOLD,ready) && deliver(g)) a->age=rank_of(g);
}

// Small landscape behind the ship. Clip the beacon so its vertical signal
// stops at the edge of the log illustration, even after the last delivery.
static void landscape(App *a,Rect r,int age) {
    Canvas *c=&a->screen;
    Rect old=c->clip;
    clip(c,r);
    Color sky=mix(0x254155,LILAC,age*10);
    for (int y=0;y<r.h;y++)
        box(c,r.x,r.y+y,r.w,1,mix(UI_BG,sky,200*y/r.h));
    for (int i=0;i<96;i++) {
        uint32_t h=hash2(i,age,17);
        int px=r.x+(int)(h%r.w),py=r.y+(int)((h>>12)%r.h);
        dot(c,px,py,WHITE,60+h%136);
    }
    int base=r.y+r.h-10;
    int hub=r.x+r.w-64;
    glow(c,hub-36,base-51,57,BLUE,80);
    disk(c,hub-36,base-51,24,0x55738f);
    disk(c,hub-31,base-55,22,0x2d4966);
    for (int i=0;i<r.w;i++) {
        int h=(int)(6+5*sin(i*.124)+3*sin(i*.05));
        box(c,r.x+i,base-h,1,h+10,0x172b40);
        box(c,r.x+i,base+1,1,9,UI_DARK);
    }
    draw_hub(c,hub,base,age,a->prefs.reduced?0:a->time,age==TIERS-1&&a->g->s.p.won);
    for (int i=0;i<r.w-124;i++) shade(c,r.x+i,r.y,1,r.h,UI_BG,245-85*i/(r.w-124));
    for (int i=0;i<36;i++) shade(c,r.x+r.w-124+i,r.y,1,r.h,UI_BG,160-160*i/36);
    clip(c,old);
}

static void next_action(App *a,Rect r,int age) {
    Canvas *c=&a->screen;
    Game *g=a->g;
    bool current=age==rank_of(g);
    Step s=instruction(a);
    if (!current) {
        s=(Step){.kind=STUDY,.index=age*8,.item=P_KIT0+age};
        snprintf(s.context,sizeof s.context,"Age %02d  /  Depth %d",age+1,depths[age]);
        snprintf(s.title,sizeof s.title,"%s",strata[age]);
        snprintf(s.hint,sizeof s.hint,"%s",techs[age*8].info);
    }
    int x=r.x+15,w=r.w-30,y=r.y+12+max_i(0,(r.h-160)/3);
    panel_box(c,r,0x172939,0x42596c);
    box(c,r.x,r.y,3,r.h,GOLD);
    int size=min_i(72,r.h-83);
    int centerY=y+size/2+8;
    glow(c,x+43,centerY,54,GOLD,45);
    ring(c,x+43,centerY,size/2+6,0x516175);
    if (s.kind==BUILD_STATION || s.kind==INSPECT) machine_art(c,s.index,x+43-size/2,centerY-size/2,size,0,0,a->time,false,0);
    else if (s.item) icon(c,s.item,x+43-size/2,centerY-size/2,size);
    int left=x+101;
    fit(c,left,y,w-101,BOLD,16,GOLD,s.context[0]?s.context:ages[age]);
    fit(c,left,y+21,w-101,BOLD,25,WHITE,s.title);
    int font=18;
    while (font>15 && wrap(NULL,0,0,w-101,REG,font,0,s.hint)>2*(font+4)) font--;
    wrap(c,left,y+53,w-101,REG,font,MUTED,s.hint);
    int bh=bound(r.h/5,32,42);
    Rect first={x,r.y+r.h-bh-13,(w-8)/2,bh};
    Rect second={x+first.w+8,first.y,w-8-first.w,bh};
    bool tracked=current && g->s.target_item;
    char name[80];
    if(s.wood_recipe){
        // Open the usual recipe preview. The player chooses how much to
        // convert and confirms the normal paid, timed handcraft order.
        first.w=(w-16)*38/100;
        Rect recipe={x+first.w+8,first.y,(w-16)*31/100,bh};
        second.x=recipe.x+recipe.w+8;
        second.w=x+w-second.x;
        if(button(a,recipe,"Wood recipe",CYAN,false)){
            int i=recipe_for(g,M_WOOD,false);
            if(i>=0){
                pick_recipe(a,i);
                a->qty=bound(1+(s.amount-1)/recipes[i].out.n,1,BATCH);
            }
            return;
        }
    }
    switch (s.kind) {
    case GATHER: {
        bool remote=g->s.p.sandbox || unlocked(g,T_SONAR) ||
                    (fabs(g->s.bot.x-s.site.x)<=190 && fabs(g->s.bot.y-s.site.y)<=140);
        snprintf(name,sizeof name,"%s  %lld, %lld",s.scout?"Scout":remote?"View site":"Look toward",
                 (long long)s.site.x,(long long)s.site.y);
        if (action(a,first,name,GOLD,true)) {
            select_tool(a,DRILL,0);
            focus_camera(a,s.site.x,s.site.y);
        }
        if (over(a,first)) tip(a,"Survey mark","%s",s.scout?
            "Search this area. The drill marker appears when the Guide finds a source.":remote?
            "Walk into drill range to collect this material.":
            "Travel closer to see this deposit, or research Echo mapping for a longer view.");
        break;
    }
    case STUDY: case WAIT_TECH: case MAKE: case BUILD_STATION: case WAIT_JOB: {
        Panel panel=destination(&s);
        const char *key=panel==RESEARCH?"Research":panel==CONSTRUCT?"Build":"Craft";
        const char *where=s.kind==WAIT_JOB?"Queue":panel==RESEARCH&&current&&g->s.p.studies.running?"Program":key;
        if(current)snprintf(name,sizeof name,"%s    Open %s",binding(a,key),where);
        else snprintf(name,sizeof name,"Open %s",where);
        if(action(a,first,name,GOLD,true))open_step(a,&s);
        if(over(a,first))tip(a,s.title,"Open %s to review this step. Nothing is spent here.",where);
        break;
    }
    case INSPECT:
        if (s.focus>=0) {
            if (action(a,first,"Open station",GOLD,true)) { open_panel(a,STATION); a->selected=s.focus; }
        } else if (action(a,first,"View fleet",GOLD,true)) open_panel(a,FLEET);
        break;
    case ORBITAL:
        if (action(a,first,g->s.p.sandbox?"Palette":"Orbital program",GOLD,true))
            open_panel(a,g->s.p.sandbox?PALETTE:ORBIT);
        break;
    case DISPATCH:
        center(c,first,BOLD,19,CYAN,"Cargo ready");
        break;
    case LOOKUP:
        if (action(a,first,"Item record",GOLD,true)) pick_item(a,s.item);
        break;
    }
    if (a->panel!=GUIDE) return;
    int trip=current&&!a->trip_item?extra_for_trip(g,&s):0;
    if (current&&a->trip_item) {
        if(button(a,second,"End trip",MUTED,false))a->trip_item=0;
    } else if(trip) {
        snprintf(name,sizeof name,"Trip for %d",trip);
        if(over(a,second))tip(a,"One trip","Track %d more units for studies, machines and cargo in this age. The target stays pinned until you collect enough or end the trip.",trip);
        if(button(a,second,name,CYAN,false))plan_trip(a,s.item,trip,s.site);
    } else if (tracked) {
        if (button(a,second,"Stop tracking",MUTED,false)) g->s.target_item=0;
    } else if (!current) {
        if (button(a,second,"Current age",CYAN,false)) a->age=rank_of(g);
    } else if (s.kind==GATHER&&unlocked(g,T_DRONES)&&!g->s.p.sandbox&&wing_material(g,s.item)) {
        int m=guide_mine(g,s.mine,s.item,false);
        bool active=m>=0&&g->s.p.wings[m].drones;
        snprintf(name,sizeof name,"%s",m<0?"Manage waypoints":active?"View mining crew":"Send drones");
        if(over(a,second))tip(a,"Mine once","Preview a batch of %d %s. Inactive Guide waypoints are reused. Rename one in Survey to keep it.",s.amount,name_of(s.item));
        if(button(a,second,name,CYAN,false)){
            if(m<0)open_panel(a,SURVEY);
            else mine_lot(a,guide_mine(g,s.mine,s.item,true),s.item,s.amount);
        }
    } else if (s.kind==INSPECT&&s.focus>=0&&g->s.buildings[s.focus].network&&!g->s.buildings[s.focus].fraction) {
        if(button(a,second,"Power forecast",CYAN,false))grid_view(a,s.focus);
    } else if(s.kind==GATHER&&unlocked(g,T_BORE)&&bore_item(s.item)){
        if(button(a,second,"Plan steam bore",CYAN,false))bore_view(a,s.item);
    } else if (s.build&&s.kind!=BUILD_STATION) {
        if (button(a,second,machines[s.build].name,CYAN,false)) pick_building(a,s.build);
    } else if (s.kind==MAKE && recipes[s.index].machine && unlocked(g,T_LOGISTICS) &&
               g->placed[B_ASSEMBLER] && (!s.recursive || unlocked(g,T_DRONES))) {
        Stack out=recipes[s.index].out;
        int64_t total=(int64_t)inventory(g,out.id)+order_pending(g,out.id)+s.amount*out.n;
        int units=(int)clamp(total,1,storage_capacity(g,out.id));
        snprintf(name,sizeof name,"Maintain %d",units);
        if (over(a,second)) tip(a,"Dispatch","Set a target for %s. Each shipment uses parts and %s.",
            name_of(recipes[s.index].out.id),unlocked(g,T_NETWORK)?"cell pack charge":"steam");
        if (button(a,second,name,CYAN,false)) pick_order(a,s.index,units);
    } else if (s.kind==MAKE && recipes[s.index].machine) {
        Building *b=first_machine(g,recipes[s.index].machine);
        if (b && (check_range(a,b->x+8,b->y+8)||unlocked(g,T_DRONES))) {
            if(over(a,second))tip(a,"Local production","Set the recipe, open Load, then collect the output at the machine.");
            if(button(a,second,"Open station",CYAN,false)){
                open_panel(a,STATION);a->selected=(int)(b-g->s.buildings);
                highlight_station_recipe(a,s.index);
            }
        }else if(button(a,second,"View fleet",CYAN,false))open_panel(a,FLEET);
    } else if (s.supply.id) {
        Id id=s.supply.id;
        int n=s.supply.n;
        snprintf(name,sizeof name,"%s %d %s",s.drones?"Drones for":"Track",n,name_of(id));
        if(over(a,second))tip(a,"While you wait",s.drones?
            "Review a one-time order for %d %s in Dispatch. This can reuse an idle Guide waypoint. Confirm there to send drones.":
            "Equip the drill and track %d more %s for this age. You can end the trip in the Guide.",n,name_of(id));
        if(button(a,second,name,CYAN,false)){
            if(s.drones)mine_lot(a,guide_mine(g,s.mine,id,true),id,n);
            else plan_trip(a,id,n,s.mine);
        }
    } else if ((s.kind==WAIT_JOB || s.kind==WAIT_TECH || (s.kind==GATHER && s.amount>=24)) && g->s.p.tier>0) {
        if (button(a,second,"Dispatch",CYAN,false)) open_panel(a,DISPATCHER);
    } else if (s.kind==STUDY && s.item) {
        if (button(a,second,"View materials",CYAN,false)) pick_item(a,s.item);
    } else if (s.chain>=0 && (s.kind==GATHER||s.kind==WAIT_JOB)) {
        const Recipe *order=&recipes[s.chain];
        snprintf(name,sizeof name,"Recipe  /  %s",name_of(order->out.id));
        if (over(a,second)) tip(a,"View recipe","Click an ingredient to make it yourself. Review chain shows the total cost of all steps.");
        if (button(a,second,name,CYAN,false)) { pick_recipe(a,s.chain); a->qty=s.batches; }
    } else if (s.kind==GATHER||s.kind==MAKE||s.kind==WAIT_JOB) {
        if (button(a,second,"Item record",CYAN,false)) pick_item(a,s.item);
    } else if (button(a,second,"Survey map",CYAN,false)) open_panel(a,SURVEY);
}

void guide_panel(App *a,Rect area) {
    if(a->sub==8){descent_panel(a,area);return;}
    // Share the workshop lineup with the trip forecast.
    Rect r=chapters(a,area);
    Canvas *c=&a->screen;
    int age=a->age;
    int w=r.w*54/100;
    int hero=bound(r.h*31/100,128,178),task=bound(r.h*39/100,154,222);
    const Stage *m=&stages[age];
    landscape(a,(Rect){r.x,r.y,w,hero},age);
    border(c,r.x,r.y,w,hero,UI_EDGE);
    int x=r.x+15,y=r.y+(hero-114)/2;
    textf(c,x,y,BOLD,15,CYAN,"HUB LOG   /   %02d",age+1);
    fit(c,x,y+20,w-142,BOLD,29,WHITE,m->name);
    int font=18;
    while (font>15 && wrap(NULL,0,0,w-142,REG,font,0,m->story)>3*(font+4)) font--;
    wrap(c,x,y+55,w-142,REG,font,MUTED,m->story);
    next_action(a,(Rect){r.x,r.y+hero+10,w,task},age);
    if (a->panel!=GUIDE) return;
    y=r.y+hero+task+22;
    if(age==rank_of(a->g)&&!a->g->s.p.sandbox&&!a->g->s.p.won&&age>0){
        Rect trips={r.x,y-4,117,25};
        if(over(a,trips))tip(a,"Plan trips","Estimate the materials for the rest of this age. Choose a deposit to track.");
        if(button(a,trips,"Plan trips",CYAN,false)){
            open_panel(a,SUPPLIES);a->focus=2;return;
        }
    }else text(c,r.x,y,BOLD,16,MUTED,"WORKSHOP");
    int edge=r.x+w;
    if(age==rank_of(a->g)&&!a->g->s.p.sandbox){
        Game *g=a->g;
        Rect kit={edge-95,y-4,95,25};
        if(button(a,kit,"Field kit",BLUE,g->rubble_trip)){a->sub=8;a->scroll=0;return;}
        if(over(a,kit))tip(a,"Prepare to descend","Compare drill, storage and jet upgrades. Choose what to do when stone fills your pack.");
        edge-=102;
        if(unlocked(g,T_ELECTRIC)){
            Rect program={edge-96,y-4,96,25};
            if(button(a,program,"Program",CYAN,g->s.p.studies.running)){study_view(a,0);return;}
            if(over(a,program))tip(a,"Research program","Pay for studies in order. A mainframe needs grid power and a research bench.");
            edge-=103;
        }
        if(unlocked(g,T_BORE)&&edge-r.x>=245){
            Rect bores={edge-112,y-4,112,25};
            if(button(a,bores,"Steam bores",GOLD,false)){
                Id raw=g->s.target_item?g->s.target_item:a->trip_item;
                bore_view(a,bore_item(raw)?raw:M_CU_ORE);return;
            }
            if(over(a,bores))tip(a,"Steam bores","Find a paid bore, belt and crate site near you or collect from connected lines.");
            edge-=119;
        }
        int start=r.x+(age?122:108);
        const int tech[]={T_JETS,T_HARVEST};
        for(int i=0;i<2;i++){
            int t=tech[i],width=i?115:156;
            if(edge-width<start||unlocked(g,t)||!unlocked(g,techs[t].requires[0])||g->s.p.research==t)continue;
            Rect button_rect={edge-width,y-4,width,25};
            if(button(a,button_rect,techs[t].name,BLUE,false)){pick_tech(a,t);return;}
            if(over(a,button_rect))tip(a,"Optional study","%s",techs[t].info);
            edge-=width+7;
        }
    }
    if(edge==r.x+w)right_text(c,edge,y,BOLD,16,CYAN,"View build costs");
    y+=25;
    int h=r.y+r.h-y;
    for (int i=0;i<4;i++) {
        int k=guide_stations[age][i],u=r.x+i*(w+6)/4;
        Rect slot={u,y,r.x+(i+1)*(w+6)/4-u-6,h};
        bool hot=over(a,slot),built=a->g->placed[k]>0;
        panel_box(c,slot,hot?UI_HOVER:UI_SHEET,built?CYAN:UI_EDGE);
        int size=bound(h-37,24,64);
        machine_art(c,k,u+(slot.w-size)/2,y+(h-size-19)/2,size,0,0,
                    a->time,hot && !a->prefs.reduced,0);
        int fs=17;
        while (fs>13 && width(BOLD,fs,machines[k].name)>slot.w-6) fs--;
        center(c,(Rect){u,y+h-26,slot.w,22},BOLD,fs,built?CYAN:WHITE,machines[k].name);
        if (hot) tip(a,machines[k].name,"%s",machines[k].help);
        if (click(a,slot)) { pick_building(a,k); return; }
    }
    delivery(a,(Rect){r.x+w+12,r.y,r.w-w-12,r.h},age);
}

static const char *benefit(int tech) {
    switch (tech) {
    case T_HARVEST: return "Drill a wider tunnel, gain 24 cells of reach, expand storage and build moss lanterns.";
    case T_JETS: return "Fly faster and more than twice as long. Jets recharge on landing.";
    case T_LOGISTICS: return "Expand storage. Use steam and an assembler to maintain two stock targets in Dispatch.";
    case T_CELLS: return "Store power in banks. Enable Use cell packs for flight in Settings to refill low jets.";
    case T_MOTORS: return "Move faster on foot. Draw more wire from each copper bar.";
    case T_NETWORK: return "Gain 45 cells of reach, more storage and six Dispatch targets. Cell packs replace steam.";
    case T_SUIT: return "Raise the heat limit from 175 to 700 C and resist toxic gases and cold.";
    case T_DRONES: return "Gain 170 cells of reach and more storage. Send drones from a powered depot to mine ore with cell packs.";
    case T_QUANTUM: return "Expand storage and Dispatch capacity. Let drones collect missing materials in Supplies.";
    case T_FIELD: return "Extend your reach by 340 cells and build a plasma crucible.";
    case T_GRAVITY: return "Hover when idle, fly farther and move faster. Hold Descend to land.";
    default: return techs[tech].info;
    }
}

static void tech_image(App *a,int t,int x,int y,int n) {
    for (int k=1;k<B_COUNT;k++) if (machines[k].tech==t) {
        machine_art(&a->screen,k,x,y,n,0,0,a->time,false,0);
        return;
    }
    for (int i=0;i<recipe_count;i++) if (recipes[i].tech==t) {
        icon(&a->screen,recipes[i].out.id,x,y,n);
        return;
    }
    icon(&a->screen,techs[t].cost[0].id,x,y,n);
}

// Each parent gets a separate lane. Draw the selected branch last to keep
// it visible through crossings. Older-age links live in the detail pane.
static void tree(App *a,Rect r) {
    Canvas *c=&a->screen;
    Game *g=a->g;
    int rows[8],known=0;
    for (int i=0;i<8;i++) {
        rows[i]=a->age*8+i;
        known+=unlocked(g,rows[i]);
    }
    int x=r.x+76,y=r.y+40,pitch=(r.h-38)/8;
    text(c,r.x,r.y+3,BOLD,23,WHITE,ages[a->age]);
    char count[32];
    snprintf(count,sizeof count,"%d / 8 known",known);
    bool program=!g->s.p.sandbox&&(unlocked(g,T_ELECTRIC)||a->age>=2);
    right_text(c,r.x+r.w-(program?109:0),r.y+8,MONO,15,CYAN,count);
    if(program&&button(a,(Rect){r.x+r.w-100,r.y,100,32},"Program",CYAN,g->s.p.studies.running)){
        study_view(a,a->detail);return;
    }
    for (int pass=0;pass<2;pass++)
        for (int i=0;i<8;i++) for (int k=0;k<3;k++) {
            int parent=techs[rows[i]].requires[k];
            if (parent<0 || tech_tier(parent)!=a->age) continue;
            int j=parent%8;
            bool active=parent==a->detail||rows[i]==a->detail;
            if (active!=pass) continue;
            Color color=active ? GOLD : unlocked(g,parent) ? 0x53a49f : 0x455e73;
            int u=x-67+j*8;
            int start=y+j*pitch+(pitch-5)/2+6;
            int end=y+i*pitch+(pitch-5)/2-6;
            box(c,u,min_i(start,end),2,abs(start-end)+2,color);
            box(c,u,start,x-u,2,color);
            box(c,u,end,x-u,2,color);
            for (int z=0;z<5;z++) box(c,x-5+z,end-4+z,1,10-z*2,color);
        }
    for (int i=0;i<8;i++) {
        int t=rows[i];
        bool done=unlocked(g,t),sel=a->detail==t,studying=t>0 && t==g->s.p.research;
        bool locked=tech_tier(t)>rank_of(g) || unmet(g,techs[t].requires);
        Rect slot={x,y+i*pitch,r.w-76,pitch-5};
        bool hot=over(a,slot),ready=!done && !locked && can_research(g,t);
        Color accent=done ? CYAN : studying ? BLUE : ready ? GOLD : MUTED;
        panel_box(c,slot,hot?UI_HOVER:sel?0x30323a:UI_SHEET,sel?GOLD:hot?MUTED:UI_EDGE);
        int cy=slot.y+slot.h/2;
        if (sel) box(c,x,slot.y,3,slot.h,GOLD);
        int n=min_i(38,slot.h-10);
        tech_image(a,t,x+10,cy-n/2,n);
        fit(c,x+20+n,cy-10,slot.w-n-128,BOLD,20,locked?MUTED:WHITE,techs[t].name);
        const char *state=done?"Known":studying?"Studying":locked?"Locked":ready?"Ready":
            g->s.p.research?"Busy":!afford(g,techs[t].cost,3,1)?"Materials":"Bench";
        right_text(c,x+slot.w-13,cy-8,BOLD,16,accent,state);
        if (studying) bar(c,(Rect){x+5,slot.y+slot.h-5,slot.w-10,3},
                           1-g->s.p.research_left/(float)research_cost(g,t),BLUE);
        if (hot) tip(a,techs[t].name,"%s",benefit(t));
        if (click(a,slot)) { a->detail=t; a->scroll=0; }
    }
}

static void grants(App *a,Rect r,int t) {
    Canvas *c=&a->screen;
    int ids[MAX_RECIPES+B_COUNT],count=0;
    for (int k=1;k<B_COUNT;k++) if (machines[k].tech==t) ids[count++]=-k;
    for (int i=0;i<recipe_count;i++) if (recipes[i].tech==t) ids[count++]=i;
    int cols=max_i(1,(r.w+5)/49),rowCount=r.h>=123?2:1;
    int page=cols*rowCount;
    int pages=max_i(1,(count+page-1)/page);
    a->scroll=bound(a->scroll,0,pages-1);
    if (!count) {
        text(c,r.x,r.y,BOLD,15,CYAN,"SUIT UPGRADE");
        fit(c,r.x,r.y+24,r.w,REG,18,MUTED,"Applies automatically when research finishes.");
        return;
    }
    textf(c,r.x,r.y+4,BOLD,15,CYAN,"UNLOCKS   /   %d",count);
    if (pages>1) {
        if (over(a,r)) a->scroll=bound(a->scroll-a->in.scroll,0,pages-1);
        int right=r.x+r.w;
        char page_label[24];
        snprintf(page_label,sizeof page_label,"%d / %d",a->scroll+1,pages);
        center(c,(Rect){right-98,r.y,64,24},MONO,14,MUTED,page_label);
        if (button(a,(Rect){right-132,r.y,34,25},"<",CYAN,false)) a->scroll=(a->scroll+pages-1)%pages;
        if (button(a,(Rect){right-34,r.y,34,25},">",CYAN,false)) a->scroll=(a->scroll+1)%pages;
    } else right_text(c,r.x+r.w,r.y+4,BOLD,15,MUTED,"Machines & recipes");
    int pitch=min_i(58,(r.h-26)/rowCount);
    int n=min_i(43,pitch-9);
    for (int i=0;i<page && a->scroll*page+i<count;i++) {
        int id=ids[a->scroll*page+i],left=r.x+(i%cols)*(r.w+5)/cols;
        Rect tile={left,r.y+30+(i/cols)*pitch,(r.w+5)/cols-5,pitch-5};
        int x=tile.x+(tile.w-n)/2, y=tile.y+(tile.h-n)/2;
        bool hot=over(a,tile);
        panel_box(c,tile,hot?UI_HOVER:UI_DARK,hot?GOLD:UI_EDGE);
        if (id<0) {
            machine_art(c,-id,x,y,n,0,0,a->time,hot&&!a->prefs.reduced,0);
            if (hot) tip(a,machines[-id].name,"Build  /  %s",machines[-id].help);
            if (click(a,tile)) { pick_building(a,-id); return; }
        } else {
            const Recipe *recipe=&recipes[id];
            icon(c,recipe->out.id,x,y,n);
            if (hot) tip(a,name_of(recipe->out.id),"Recipe  /  %s. Makes %d per batch.",
                         machines[recipe->machine].name,recipe->out.n);
            if (click(a,tile)) { pick_recipe(a,id); return; }
        }
    }
}

static void research_action(App *a,Rect r,int t) {
    Canvas *c=&a->screen;
    Game *g=a->g;
    Progress *p=&g->s.p;
    const Tech *node=&techs[t];
    int dep=unmet(g,node->requires);
    char title[96];
    if (unlocked(g,t)) {
        center(c,r,BOLD,19,CYAN,"Research complete");
    } else if (tech_tier(t)>rank_of(g)) {
        snprintf(title,sizeof title,"Hub delivery  /  %s",stages[rank_of(g)].name);
        if (button(a,r,title,GOLD,false)) open_panel(a,GUIDE);
    } else if (p->research>0 && p->research!=t) {
        snprintf(title,sizeof title,"Studying  /  %s",techs[p->research].name);
        if (button(a,r,title,BLUE,false)) pick_tech(a,p->research);
    } else if (dep) {
        snprintf(title,sizeof title,"Requires  /  %s",techs[dep].name);
        if (button(a,r,title,GOLD,false)) pick_tech(a,dep);
    } else if (tech_tier(t)>0 && !first_machine(g,B_LAB)) {
        if (button(a,r,"Build or enable a research bench",GOLD,false)) pick_building(a,B_LAB);
    } else if (p->research==t) {
        if(p->studies.managed&&!studies_speed(g))snprintf(title,sizeof title,"Waiting for mainframe power");
        else snprintf(title,sizeof title,"Studying   /   %ds left",research_seconds(g));
        bar(c,(Rect){r.x,r.y+r.h-6,r.w,6},1-p->research_left/(float)research_cost(g,t),CYAN);
        center(c,(Rect){r.x,r.y,r.w,r.h-6},BOLD,18,BLUE,title);
    } else if (!afford(g,node->cost,3,1)) {
        Stack need=missing(g,node->cost,3,1);
        snprintf(title,sizeof title,"Find  /  %s",name_of(need.id));
        Rect prep={r.x+r.w/2+4,r.y,r.w-r.w/2-4,r.h};
        r.w=r.w/2-4;
        if (button(a,r,title,GOLD,false)) pick_item(a,need.id);
        if (button(a,prep,"Prepare parts",CYAN,false)) prepare_manifest(a,MAN_STUDY,t);
    } else if (!can_research(g,t)) {
        if (button(a,r,"Research bench busy  /  View fleet",MUTED,false)) open_panel(a,FLEET);
    } else {
        snprintf(title,sizeof title,"Start research   /   %ds",node->seconds);
        if (action(a,r,title,GOLD,true)) research(g,t);
    }
}

void research_panel(App *a,Rect area) {
    if(a->sub==7){study_panel(a,area);return;}
    Rect r=chapters(a,area);
    Canvas *c=&a->screen;
    Game *g=a->g;
    if (a->detail<0 || a->detail>=TECH_COUNT || tech_tier(a->detail)!=a->age) {
        int t=g->s.p.research?g->s.p.research:next_tech(g,a->age);
        if (!t || tech_tier(t)!=a->age) {
            t=a->age*8;
            for (int i=0;i<8;i++) if (!unlocked(g,a->age*8+i)) { t=a->age*8+i; break; }
        }
        a->detail=t;
        a->scroll=0;
    }
    int left=r.w*47/100;
    tree(a,(Rect){r.x,r.y,left,r.h});
    if(a->sub==7)return;
    r.x+=left+14;
    r.w-=left+14;
    panel_box(c,r,UI_SHEET,UI_EDGE);
    int x=r.x+15,w=r.w-30,y=r.y+13,t=a->detail;
    const Tech *node=&techs[t];
    fit(c,x,y,w-58,BOLD,26,WHITE,node->name);
    char duration[20];
    snprintf(duration,sizeof duration,"%d s",node->seconds);
    right_text(c,x+w,y+6,MONO,16,GOLD,duration);
    int font=18;
    while (font>15 && wrap(NULL,0,0,w,REG,font,0,benefit(t))>2*(font+4)) font--;
    wrap(c,x,y+35,w,REG,font,MUTED,benefit(t));
    y+=bound(r.h/5,83,101);
    int prereqs=0;
    for (int i=0;i<3;i++) if (node->requires[i]>=0) prereqs++;
    if (prereqs) {
        text(c,x,y,BOLD,15,MUTED,"PREREQUISITES");
        int h=bound(r.h/12,31,41);
        for (int i=0;i<prereqs;i++) {
            Rect slot={x+i*(w+5)/prereqs,y+22,(w+5)/prereqs-5,h};
            tech_link(a,slot,node->requires[i]);
            if (a->panel!=RESEARCH || a->detail!=t) return;
        }
        y+=h+34;
    }
    bool paid=unlocked(g,t)||g->s.p.research==t;
    if (node->cost[0].id && !paid) {
        text(c,x,y,BOLD,15,MUTED,"RESEARCH COST");
        right_text(c,x+w,y,BOLD,15,MUTED,"HELD / NEEDED");
        y+=22;
        int h=bound((r.h-144)/8,33,47);
        for (int i=0;i<3;i++) if (node->cost[i].id) {
            stack_row(a,(Rect){x,y,w,h-3},node->cost[i],true);
            if (a->panel!=RESEARCH) return;
            y+=h;
        }
        y+=7;
    }
    int bh=bound(r.h/10,37,48),bottom=r.y+r.h-bh-14;
    if (paid && bottom-y>=154) {
        int links[TECH_COUNT],total=0;
        for (int i=1;i<TECH_COUNT;i++)
            for (int j=0;j<3;j++) if (techs[i].requires[j]==t) { links[total++]=i; break; }
        if (total) {
            y+=21;
            int cols=total>1?2:1;
            int rows=min_i((total+cols-1)/cols,(bottom-y-92)/36);
            text(c,x,y-21,BOLD,15,MUTED,"LEADS TO");
            if (total>rows*cols) right_text(c,x+w,y-21,BOLD,15,MUTED,"First branches");
            for (int i=0;i<min_i(total,rows*cols);i++) {
                tech_link(a,(Rect){x+i%cols*(w+5)/cols,y+(i/cols)*36,(w+5)/cols-5,32},links[i]);
                if (a->panel!=RESEARCH || a->detail!=t) return;
            }
            y+=rows*36+6;
        }
    }
    grants(a,(Rect){x,y,w,bottom-y-9},t);
    if (a->panel==RESEARCH) research_action(a,(Rect){x,bottom,w,bh},t);
}
