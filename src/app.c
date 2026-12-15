#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include "experiment.h"
#include "relay.h"
#include <sys/stat.h>
#include <errno.h>

static void reset_bar(App *a,bool sandbox){
    static const Shortcut field[10]={
        {DRILL,0},{PAINT,M_WOOD},{BUILD,B_BELT},{BUILD,B_CRATE},{BUILD,B_KILN},{BUILD,B_SMELTER},
        {BUILD,B_HOPPER},{BUILD,B_ARM},{SCAN,0},{REMOVE,0}};
    static const Shortcut palette[10]={
        {PAINT,M_SAND},{PAINT,M_WATER},{PAINT,M_LAVA},{PAINT,M_GLASS},{PAINT,M_SEED},
        {PAINT,M_FIRE},{PAINT,M_CELL},{PAINT,M_WIRE},{PAINT,M_LAMP},{DRILL,0}};
    memcpy(a->bar,sandbox?palette:field,sizeof(a->bar));
    a->hotkey=0;
}
void assign_shortcut(App *a,int slot,int tool,int id){
    if(slot<0||slot>=POINTS||tool<0||tool>=TOOL_COUNT)return;
    if(tool==BUILD&&(id<=0||id>=B_COUNT))return;
    if(tool==PAINT&&(id<=M_FRAME||id>=MAT_COUNT))return;
    a->bar[slot]=(Shortcut){tool,id};
    if(tool==PAINT&&circuit_modes(id)){
        a->bar[slot].mode=a->paint_mode[id];
        a->bar[slot].turn=a->paint_turn[id];
    }
}
void activate_shortcut(App *a,int slot){
    if(slot<0||slot>=POINTS)return;
    Shortcut b=a->bar[slot];
    if(b.tool==PAINT&&circuit_modes(b.id)){
        a->paint_mode[b.id]=b.mode;a->paint_turn[b.id]=b.turn;
    }
    select_tool(a,b.tool,b.id);
    if(a->panel==CLOSED)a->hotkey=slot;
}
static void reset_view(App *a){
    experiment_destroy(a);
    a->speed=1;a->paused=false;a->step=false;a->accum=0;a->overlay=NORMAL;
    a->in.wheel_context=0;a->in.wheel_fraction=0;
    a->ui_off=false;a->page=RUNNING;a->panel=CLOSED;a->bind=-1;a->selection=0;
    a->grid=a->prefs.grid;a->started=true;a->editing=a->search_focus=a->search_selected=false;a->dragging=false;a->erasing=false;
    a->shape=ROUND;a->dir=0;a->lab=a->g->s.p.scenario;
    a->kit=(Cell){0};
    a->trip_goal=a->trip_item=a->station_hint=a->find_recipe=a->find_site=a->find_qty=0;
    a->last_study=a->guide_tab=a->guide_note=0;a->guide_kind=B_KILN;
    a->steam_control=false;
    memset(a->paint_mode,0,sizeof(a->paint_mode));
    memset(a->paint_turn,0,sizeof(a->paint_turn));
    a->cam=(Camera){.zoom=a->prefs.zoom,.x=24,.y=-13};
    a->kind=B_BELT;a->material=a->g->s.p.sandbox?M_SAND:M_WOOD;
    a->radius=a->g->s.p.sandbox?5:brush_limit(a);a->tool=a->g->s.p.sandbox?PAINT:DRILL;
    a->seen_stage=rank_of(a->g);a->transition=0;
    a->last_saved=a->g->s.p.elapsed;
    a->in.consumed=true;
    reset_bar(a,a->g->s.p.sandbox);
    industry_reset(a);
}
void new_game(App *a,uint32_t seed,bool sandbox,int terrain,int lab_id){
    finish_slot(a,true);
    editor_destroy(a);fleet_destroy(a);
    game_free(a->g);game_init(a->g,seed,terrain,sandbox);
    a->g->silent=a->headless;
    a->g->s.p.scenario=lab_id;
    reset_view(a);
    a->seed=a->g->w.seed;
    if(lab_terrain(lab_id)==EMPTY){
        lab(a->g,lab_id);
        a->cam.x=a->cam.y=0;
        a->cam.zoom=bound(min_i(a->screen.w/392,a->screen.h/226),1,6);
        a->material=lab_brush(lab_id);
        a->radius=lab_id==38||circuit_modes(a->material)||a->material==M_WIRE||a->material==M_LAMP?0:2;
        assign_shortcut(a,0,PAINT,a->material);
        if(lab_id>=FIRST_PROCESS){
            a->cam.zoom=bound(min_i(a->screen.w/309,a->screen.h/197),2,6);
            if(lab_id==FIRST_PROCESS+ASH_LIGHT){
                a->kind=B_BELT;a->tool=BUILD;assign_shortcut(a,0,BUILD,B_BELT);
            }else if(lab_id>=FIRST_PROCESS+WET_LOGIC)a->tool=SCAN;
        }
    }else if(lab_id==8){
        starter_line(a->g,-112,64);
        a->cam.x=0;a->cam.y=16;
        a->cam.zoom=bound(min_i(a->screen.w/330,a->screen.h/204),2,6);
        a->kind=B_BELT;
    }else if(lab_id==9){
        mining_field(a->g,-384,64);
        a->cam.x=0;a->cam.y=16;
        a->cam.zoom=bound((a->screen.w+96)/780,1,5);
    }else if(terrain==FLAT){a->cam.x=0;a->cam.y=22;}
    else if(terrain==EMPTY){a->cam.x=a->cam.y=0;}
    a->slot=lab_id>=0?LAB_AUTO:sandbox?1:0;
    a->g->s.bot.x=sandbox?a->cam.x:38;a->g->s.bot.y=sandbox?a->cam.y:0;
    if(sandbox)a->cam.detached=true;
    a->g->silent=a->headless;
    memset(a->g->log,0,sizeof(a->g->log));
}
void restart_lab(App *a){
    if(a->g->s.p.sandbox&&a->lab>=0)new_game(a,a->seed,true,a->g->w.terrain,a->lab);
}
void open_panel(App *a,Panel panel){
    a->find_recipe=a->find_site=a->find_qty=0;
    a->previous=a->panel;
    a->panel=panel;
    a->station_hint=0;
    a->editing=a->search_focus=a->search_selected=false;a->dragging=false;a->erasing=false;
    a->search[0]=0;a->scroll=a->tab=a->sub=a->modal=a->focus=a->filter=a->selected=0;
    a->detail=panel==RESEARCH?-1:0;
    a->age=rank_of(a->g);a->recipe=-1;a->qty=1;
    if(panel==RESEARCH&&a->last_study>0){
        a->detail=a->last_study-1;a->age=tech_tier(a->detail);
    }
    if(panel==PACK&&a->previous==CLOSED&&a->tool==DRILL)a->detail=blocked_drill(a->g);
    if(panel==CIRCUITS)a->detail=circuit_modes(a->material)?a->material:M_DIODE;
    if(panel==DISPATCHER){
        a->tab=!a->g->s.p.sandbox&&!order_limit(a->g)?1:0;
        a->detail=a->tab?rank_of(a->g):0;
        if(!a->g->s.p.sandbox&&a->g->w.terrain==PLANET){
            int k=a->g->s.p.path_to?a->g->s.p.path_to-1:layer((Pos)a->g->s.bot.y);
            if(a->g->s.p.path_to||at_relay(a->g,relay_target(a->g,k))){
                a->tab=2;a->detail=k;
            }
        }
        if(!a->tab&&!a->g->s.p.order_count)a->sub=1;
        if(!a->tab&&a->g->s.p.order_count){
            a->recipe=a->g->s.p.orders[0].recipe;
            a->qty=a->g->s.p.orders[0].target;
        }
    }
    a->in.consumed=true;
    industry_reset(a);
}
void pick_item(App *a,Id id){
    if(id<=M_FRAME||id>=ITEM_COUNT)return;
    open_panel(a,PACK);a->detail=id;
}
void pick_building(App *a,int k){open_panel(a,CONSTRUCT);a->detail=k;}
void pick_recipe(App *a,int r){open_panel(a,FABRICATE);a->recipe=r;}
void highlight_station_recipe(App *a,int ri){
    if(a->panel!=STATION||a->selected<0||a->selected>=a->g->s.used||ri<0||ri>=recipe_count)return;
    if(recipes[ri].machine!=a->g->s.buildings[a->selected].kind)return;
    a->station_hint=ri+1;
    snprintf(a->search,sizeof a->search,"%s",name_of(recipes[ri].out.id));
}
void inspect_machine(App *a,Building *b){
    int ri=a->find_recipe-1,qty=a->find_qty;
    open_panel(a,STATION);
    a->selected=(int)(b-a->g->s.buildings);
    if(ri>=0&&ri<recipe_count&&recipes[ri].machine==b->kind&&!b->ghost){
        highlight_station_recipe(a,ri);
        a->qty=bound(qty,1,BATCH);
    }
}

// Show the closest example, but let a world click choose any machine.
// Never change its recipe, tools, inputs, output, or reservation here.
void locate_machine(App *a,int ri,int qty){
    if(ri>=0&&ri<recipe_count)locate_building(a,recipes[ri].machine,ri,qty);
}
static void locate_site(App *a,int k,int ri,int qty,bool dispatch){
    Game *g=a->g;
    if(k<=0||k>=B_COUNT)return;
    if(ri<0||ri>=recipe_count||recipes[ri].machine!=k)ri=-1;
    int best=-1,priority=-1;
    double near=0;
    for(int i=0;i<g->s.used;i++){
        Building *b=g->s.buildings+i;
        if(b->kind!=k||b->ghost)continue;
        int priority_here=ri>=0&&b->recipe!=STATION_DISPATCH;
        if(dispatch){
            if(b->recipe==STATION_DISPATCH)priority_here=b->disabled||!b->fraction?3:4;
            else{
                bool empty=!b->filter&&!b->progress&&!b->cargo.id;
                for(int j=0;j<STOCK;j++)if(b->slots[j].id)empty=false;
                priority_here=empty?b->disabled?1:2:0;
            }
        }
        double d=hypot(b->x+8.-g->s.bot.x,b->y+16.-g->s.bot.y);
        if(priority_here>priority||(priority_here==priority&&d<near)){
            best=i;near=d;priority=priority_here;
        }
    }
    if(best<0){pick_building(a,k);return;}
    Building *b=&g->s.buildings[best];
    open_panel(a,CLOSED);
    a->find_recipe=ri+1;a->find_site=best+1;a->find_qty=qty;
    int x=sx(a,b->x+8),y=sy(a,b->y+8);
    if(x<90||x>a->screen.w-90||y<165||y>a->screen.h-156)
        focus_camera(a,b->x+8,b->y+8);
}

void locate_building(App *a,int k,int ri,int qty){locate_site(a,k,ri,qty,false);}
void locate_dispatch(App *a,int k){locate_site(a,k,-1,1,true);}
void pick_tech(App *a,int t){open_panel(a,RESEARCH);a->age=t/8;a->detail=t;}
void select_tool(App *a,int tool,int id){
    if(tool<0||tool>=TOOL_COUNT)return;
    if(!a->g->s.p.sandbox&&(tool==HEAT||tool==CHILL||tool==WIND))return;
    if(tool==BUILD&&id>0&&id<B_COUNT){
        if(!unlocked(a->g,machines[id].tech)){
            notice(a->g,GOLD,"Research %s first",techs[machines[id].tech].name);
            pick_tech(a,machines[id].tech);return;
        }
        a->kind=id;
    }
    if(tool==PAINT&&id>M_FRAME&&id<MAT_COUNT){
        a->material=id;
        if(circuit_modes(id)||id==M_WIRE||id==M_LAMP)a->radius=0;
    }
    a->kit=(Cell){0};
    if(tool==PASTE)a->dir=0;
    a->tool=(Tool)tool;a->hotkey=-1;
    for(int j=0;j<POINTS;j++){
        Shortcut b=a->bar[j];
        if(b.tool!=tool||b.id!=id)continue;
        if(tool==PAINT&&circuit_modes(id)&&(b.mode!=a->paint_mode[id]||b.turn!=a->paint_turn[id]))continue;
        a->hotkey=j;break;
    }
    open_panel(a,CLOSED);
}
bool check_range(App *a,Pos x,Pos y){
    return a->g->s.p.sandbox || hypot((double)x-a->g->s.bot.x,(double)y-a->g->s.bot.y+8)<=reach(a->g);
}
int brush_limit(App *a){
    Game *g=a->g;
    return g->s.p.sandbox?24:3+2*unlocked(g,T_HARVEST)+3*unlocked(g,T_BORE)+4*unlocked(g,T_DRONES);
}
void focus_camera(App *a,Pos x,Pos y){
    a->cam.detached=true;
    a->cam.x=clamp(x,-LIMIT+8192,LIMIT-8192);
    a->cam.y=clamp(y,-LIMIT+8192,LIMIT-8192);
    if(a->g->s.p.sandbox){a->g->s.bot.x=a->cam.x;a->g->s.bot.y=a->cam.y;}
}
static void slotpath(App *a,int idx,char *path,const char *ext){
    snprintf(path,4096,"%s/world-%d.%s",a->folder,idx,ext);
}
void read_slots(App *a){
    finish_slot(a,true);
    char path[4096];a->last_slot=-1;
    int64_t latest=0;
    for(int j=0;j<SLOTS;j++){
        Slot *s=&a->slots[j];
        *s=(Slot){0};
        slotpath(a,j,path,"timtech");struct stat st;
        if(stat(path,&st)!=0||!st.st_size)continue;
        #ifdef __APPLE__
        int64_t stamp=(int64_t)st.st_mtimespec.tv_sec*1000000000+st.st_mtimespec.tv_nsec;
        #else
        int64_t stamp=(int64_t)st.st_mtim.tv_sec*1000000000+st.st_mtim.tv_nsec;
        #endif
        if(stamp>=latest){latest=stamp;a->last_slot=j;}
        slotpath(a,j,path,"info");
        FILE *f=fopen(path,"rb");
        if(f){
            if(fread(s,sizeof(Slot),1,f)!=1)*s=(Slot){0};
            fclose(f);s->name[sizeof(s->name)-1]=0;
        }
        s->present=true;
        if(s->tier<0||s->tier>=TIERS)s->tier=0;
        if(s->kind!=0&&s->kind!=1)s->kind=0;
        if(!s->name[0])strcpy(s->name,"Saved world");
    }
}
static void save_failure(App *a){
    notice(a->g,RED,"Save failed. Your last file has been kept.");
    a->alert=240;
    a->last_saved=a->g->s.p.elapsed;
}

static void publish_slot(App *a,int idx,Slot slot){
    char path[4096];slotpath(a,idx,path,"info");
    a->slots[idx]=slot;
    FILE *f=fopen(path,"wb");
    if(f){fwrite(&slot,sizeof slot,1,f);fclose(f);}
    a->last_slot=idx;
    a->last_saved=slot.played;
    a->notify=95;
}

void finish_slot(App *a,bool wait){
    enum SaveResult result=finish_autosave(a->g,wait);
    if(result==SAVE_DONE)publish_slot(a,a->pending_index,a->pending_slot);
    else if(result==SAVE_FAILED)save_failure(a);
}

static bool write_slot(App *a,int idx,bool background){
    finish_slot(a,true);
    if(idx<0||idx>=SLOTS||!a->started||!a->folder[0])return false;
    Game *g=a->g;Progress *p=&g->s.p;
    char path[4096];slotpath(a,idx,path,"timtech");
    p->cam_x=(Pos)a->cam.x;p->cam_y=(Pos)a->cam.y;p->cam_zoom=a->cam.zoom;
    // The lower 16 bits retain the material ID from older Starfall saves.
    for(int i=0;i<POINTS;i++){
        Shortcut b=a->bar[i];p->hot_type[i]=b.tool;
        p->hot_id[i]=b.id;
        if(b.tool==PAINT)p->hot_id[i]|=(4*b.mode+b.turn)<<16;
    }
    Slot slot={.present=true,.tier=p->tier,.kind=p->sandbox,.seed=g->w.seed,.played=p->elapsed};
    const char *name=a->lab>=0?lab_title(a->lab):p->sandbox?"Sandbox":stages[p->tier].name;
    snprintf(slot.name,sizeof(slot.name),"%s",name);
    if(background&&start_autosave(g,path)){
        a->pending_slot=slot;
        a->pending_index=idx;
        return true;
    }
    // A lack of memory or a worker creation failure should not prevent a save.
    if(!save_game(g,path)){save_failure(a);return false;}
    publish_slot(a,idx,slot);
    return true;
}

bool autosave_slot(App *a){
    if(a->g->saving)return false;
    return write_slot(a,a->slot,true);
}
bool save_slot(App *a,int idx){return write_slot(a,idx,false);}
bool load_slot(App *a,int idx){
    finish_slot(a,true);
    if(idx<0||idx>=SLOTS||!a->slots[idx].present)return false;
    char path[4096];slotpath(a,idx,path,"timtech");
    if(!load_game(a->g,path)){a->alert=200;return false;}
    a->g->silent=a->headless;
    editor_destroy(a);fleet_destroy(a);
    reset_view(a);
    Progress *p=&a->g->s.p;
    a->cam.zoom=bound(p->cam_zoom,1,9);
    a->cam.x=clamp(p->cam_x,-LIMIT+8192,LIMIT-8192);a->cam.y=clamp(p->cam_y,-LIMIT+8192,LIMIT-8192);
    // Loading a remote mine must not spend minutes scrolling through
    // unvisited ground to get back to the robot. Keep the remote view.
    a->cam.detached=p->sandbox||fabs(a->cam.x-a->g->s.bot.x)*a->cam.zoom>a->screen.w*.5||
                    fabs(a->cam.y-a->g->s.bot.y+10)*a->cam.zoom>a->screen.h*.5;
    a->lab=bound(p->scenario,-1,LAB_COUNT-1);a->seed=a->g->w.seed;
    for(int i=0;i<POINTS;i++){
        int tool=p->hot_type[i],id=p->hot_id[i];
        if(tool==PAINT&&id>0){
            int data=id>>16;id&=65535;
            if(circuit_modes(id)&&data/4<circuit_modes(id)){
                a->paint_mode[id]=data/4;a->paint_turn[id]=(data%4)%circuit_turns(id);
            }
        }
        assign_shortcut(a,i,tool,id);
    }
    a->slot=a->lab>=0?LAB_AUTO:p->sandbox?1:0;a->last_slot=idx;
    if(a->g->legacy_orders)
        notice(a->g,GOLD,order_limit(a->g)?"Link machines to Dispatch to resume old orders.":"Old orders kept. Cancel in Craft to recover inputs.");
    else notice(a->g,CYAN,"World restored");
    return true;
}
void push_page(App *a,Page page){
    if(page==EXPERIMENTS)a->lab_page=max_i(0,a->lab)/10;
    a->selection=0;a->back=a->page;a->page=page;a->editing=false;a->bind=-1;a->confirm=0;
    a->in.consumed=true;a->in.ui=true;
}
void leave_menu(App *a){
    if(a->page==PAUSE||a->page==ENDING)a->page=RUNNING;
    else if(a->page==START){return;}
    else a->page=a->back;
    a->in.consumed=true;a->editing=false;a->selection=0;a->bind=-1;
}
static void menu_world(App *a){
    finish_slot(a,true);
    experiment_destroy(a);
    editor_destroy(a);fleet_destroy(a);
    game_free(a->g);game_init(a->g,2177,PLANET,false);
    a->g->silent=true;
    a->page=START;a->panel=CLOSED;a->started=false;
    a->cam=(Camera){.x=-38,.y=-12,.zoom=bound((a->screen.w+232)/480,2,5)};
    a->seed=2177;a->selection=0;a->lab=-1;a->overlay=NORMAL;a->grid=false;a->ui_off=false;
    a->tool=DRILL;a->bind=-1;a->in.consumed=true;a->notify=0;
}
void exit_to_title(App *a){
    if(a->started&&a->prefs.auto_save&&!save_slot(a,a->slot))return;
    menu_world(a);read_slots(a);
}
void save_and_exit(App *a){
    if(a->started&&a->prefs.auto_save&&!save_slot(a,a->slot)){push_page(a,PAUSE);return;}
    a->quit=true;
}
void resize_screen(App *a,int w,int h){
    if(w==a->screen.w&&h==a->screen.h)return;
    dispose(&a->screen);a->screen=canvas(w,h);
}
void write_config(App *a){
    if(a->headless||!a->folder[0])return;
    char path[4096];snprintf(path,sizeof(path),"%s/options.bin",a->folder);
    FILE *f=fopen(path,"wb");if(!f)return;
    fwrite("TT04",4,1,f);fwrite(&a->prefs,sizeof(Settings),1,f);
    // Optional trailing byte. Older installations still read every control.
    fputc(a->theme,f);fclose(f);
}
void setup(App *a,const char *assets,const char *folder,int w,int h){
    a->g=calloc(1,sizeof(Game));if(!a->g)abort();
    snprintf(a->assets,sizeof(a->assets),"%s",assets);
    snprintf(a->folder,sizeof(a->folder),"%s",folder?folder:"");
    a->has_music=sound_has_themes(assets);
    a->prefs=(Settings){.volume=.62f,.music=.58f,.sfx=.75f,.vsync=true,.auto_save=true,.tips=true,.zoom=3};
    reset_keys(a);
    if(a->folder[0]){
        char path[4096],magic[4];snprintf(path,sizeof(path),"%s/options.bin",a->folder);
        FILE *f=fopen(path,"rb");
        if(f){
            Settings s;
            if(fread(magic,4,1,f)==1&&!memcmp(magic,"TT04",4)&&fread(&s,sizeof(s),1,f)==1&&s.zoom>=1&&s.zoom<=9&&
               s.volume>=0&&s.volume<=1&&s.music>=0&&s.music<=1&&s.sfx>=0&&s.sfx<=1){
                bool valid=true;
                const unsigned char *bytes=(const unsigned char *)&s;
                for(size_t i=offsetof(Settings,fullscreen);i<=offsetof(Settings,auto_cell);i++)
                    if(bytes[i]>1)valid=false;
                // Both keys were reserved before the circuits workbench.
                for(int j=30;j<settings_key_count();j++)if(s.keys[j]==SDL_SCANCODE_UNKNOWN){
                    int k=a->prefs.keys[j];
                    for(int tries=0;tries<40;tries++){
                        bool taken=false;
                        for(int i=0;i<j;i++)if((int)s.keys[i]==k)taken=true;
                        if(!taken){s.keys[j]=(SDL_Scancode)k;break;}
                        k=SDL_SCANCODE_F6+tries;
                    }
                }
                for(int i=0;i<settings_key_count();i++)if(s.keys[i]<=0||s.keys[i]>=SDL_NUM_SCANCODES)valid=false;
                if(valid){
                    a->prefs=s;
                    int theme=fgetc(f);
                    if(a->has_music&&theme>0&&theme<=THEME_COUNT)a->theme=theme;
                }
            }
            fclose(f);
        }
    }
    resize_screen(a,w,h);
    if(!fonts_init(a->assets))exit(1);
    read_slots(a);menu_world(a);
}
void teardown(App *a){
    sound_close();
    finish_slot(a,true);
    experiment_destroy(a);
    grid_ui_destroy(a);industry_destroy(a);fleet_destroy(a);editor_destroy(a);painter_destroy(a);dispose(&a->screen);
    dispose(&a->postcards);dispose(&a->prospect);
    game_free(a->g);free(a->g);fonts_close();
}
