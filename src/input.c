#include "app.h"
#include "experiment.h"
#include "lands.h"

enum Action {
    LEFT,RIGHT,UP,DOWN,JET,INVENTORY,CRAFTING,BUILDINGS,TECHNOLOGY,FIELD_GUIDE,
    MAP,SITES,BRUSH,ROTATE,COPY_TYPE,ANALYZE,DISMANTLE,PATTERNS,PAUSE_SIM,STEP_SIM,
    TOOL_LESS,TOOL_MORE,VIEW,RECALL,SWITCH_GRID,ORBITAL,ASSISTANCE,SLOWER,FASTER,DISPATCH_KEY,CIRCUIT_KEY,SUPPLY_KEY
};
static const struct {const char *name;SDL_Scancode key;} defaults[]={
    {"Move left",SDL_SCANCODE_A},{"Move right",SDL_SCANCODE_D},{"Thrust up",SDL_SCANCODE_W},
    {"Descend",SDL_SCANCODE_S},{"Jetpack",SDL_SCANCODE_SPACE},
    {"Inventory",SDL_SCANCODE_E},{"Craft",SDL_SCANCODE_C},{"Build",SDL_SCANCODE_B},
    {"Research",SDL_SCANCODE_T},{"Guide",SDL_SCANCODE_G},{"Survey",SDL_SCANCODE_M},
    {"Fleet",SDL_SCANCODE_N},{"Materials",SDL_SCANCODE_X},{"Rotate",SDL_SCANCODE_R},
    {"Pick tool",SDL_SCANCODE_Q},{"Scan",SDL_SCANCODE_F},{"Remove",SDL_SCANCODE_DELETE},
    {"Blueprints",SDL_SCANCODE_L},{"Pause time",SDL_SCANCODE_P},{"Single tick",SDL_SCANCODE_PERIOD},
    {"Smaller brush",SDL_SCANCODE_LEFTBRACKET},{"Larger brush",SDL_SCANCODE_RIGHTBRACKET},
    {"Overlay",SDL_SCANCODE_TAB},{"Return to Hub",SDL_SCANCODE_HOME},{"Grid",SDL_SCANCODE_H},
    {"Orbital link",SDL_SCANCODE_O},{"Controls",SDL_SCANCODE_F1},
    {"Slower",SDL_SCANCODE_MINUS},{"Faster",SDL_SCANCODE_EQUALS},{"Dispatch",SDL_SCANCODE_J},
    {"Circuits",SDL_SCANCODE_Z},{"Construction supplies",SDL_SCANCODE_U}
};
_Static_assert(COUNT(defaults)<=32,"Not enough key bindings");
int settings_key_count(void){return COUNT(defaults);}
bool slash_search(const App *a){
    for(int i=0;i<COUNT(defaults);i++)if(a->prefs.keys[i]==SDL_SCANCODE_SLASH)return false;
    return true;
}
void reset_keys(App *a){for(int i=0;i<COUNT(defaults);i++)a->prefs.keys[i]=defaults[i].key;}
const char *action_name(int action){return defaults[action].name;}
const char *key_name(App *a,int code){return SDL_GetScancodeName(a->prefs.keys[code]);}
static bool pressed(App *a,int code){return key(a,a->prefs.keys[code]);}
static bool holding(App *a,int code){return held(a,a->prefs.keys[code]);}
void begin_input(App *a){
    Input *in=&a->in;
    in->lc=in->rc=in->mc=in->lu=in->ru=in->mu=false;
    in->shift_click=in->quick_enter=in->find_key=in->find=in->has_search=in->select_all=false;
    in->ui=in->consumed=false;in->scroll=0;in->px=in->mx;in->py=in->my;
    in->typed[0]=0;memset(in->pressed,0,sizeof(in->pressed));
    a->title[0]=a->hint[0]=0;
}
static void modifiers(Input *in,int mod){
    in->ctrl=!!(mod&(KMOD_GUI|KMOD_CTRL));
    in->shift=!!(mod&KMOD_SHIFT);
    in->alt=!!(mod&KMOD_ALT);
}
void handle_input(App *a,const SDL_Event *e){
    Input *in=&a->in;
    switch(e->type){
    case SDL_QUIT:save_and_exit(a);break;
    case SDL_WINDOWEVENT:
        if(e->window.event==SDL_WINDOWEVENT_FOCUS_LOST){
            memset(in,0,sizeof(*in));a->dragging=false;
            if(a->page==RUNNING&&!a->hidden)push_page(a,PAUSE);
        }
        break;
    case SDL_MOUSEMOTION:in->mx=e->motion.x;in->my=e->motion.y;break;
    case SDL_MOUSEWHEEL:{
        // A trackpad sends many fractional deltas (and a nonzero rounded
        // wheel.y on some platforms). Keep the fraction across frames.
        double amount=e->wheel.preciseY?e->wheel.preciseY:e->wheel.y;
        if(!isfinite(amount)||amount==0)break;
        if(e->wheel.direction==SDL_MOUSEWHEEL_FLIPPED)amount=-amount;
        int context=a->page!=RUNNING||a->panel!=CLOSED?1:in->shift?2:3;
        if(context!=in->wheel_context||a->time-in->wheel_time>.20||amount*in->wheel_fraction<0){
            in->wheel_fraction=0;
            in->wheel_step=-1;
        }
        in->wheel_time=a->time;
        in->wheel_context=context;
        bool fine=amount!=trunc(amount);
        if(context==3&&fine&&a->time-in->wheel_step<.075)break;
        if(!fine)in->wheel_fraction=0;
        in->wheel_fraction+=clamp(amount,-5,5);
        int steps=(int)in->wheel_fraction;
        if(steps){
            in->wheel_fraction-=steps;
            in->scroll=bound(in->scroll+steps,-5,5);
            in->wheel_step=a->time;
        }
        break;}
    case SDL_MOUSEBUTTONDOWN:
    case SDL_MOUSEBUTTONUP:{
        bool down=e->type==SDL_MOUSEBUTTONDOWN;
        in->mx=e->button.x;in->my=e->button.y;
        bool left=e->button.button==SDL_BUTTON_LEFT;
        if(left&&down&&a->page==RUNNING&&a->panel==CLOSED&&!a->editing&&!a->dragging&&
           !in->ctrl&&in->down[SDL_SCANCODE_V]){
            in->pan_drag=true;
            for(int i=0;i<COUNT(defaults);i++)if(a->prefs.keys[i]==SDL_SCANCODE_V)in->pan_drag=false;
        }
        if(e->button.button==SDL_BUTTON_MIDDLE||(left&&in->pan_drag)){
            if(down){in->px=in->mx;in->py=in->my;}
            in->middle=down;in->mc|=down;in->mu|=!down;
            if(left&&!down)in->pan_drag=false;
            break;
        }
        if(left&&down)in->shift_click=in->shift;
        if(left){in->left=down;in->lc|=down;in->lu|=!down;}
        if(e->button.button==SDL_BUTTON_RIGHT){in->right=down;in->rc|=down;in->ru|=!down;}

        break;}
    case SDL_KEYUP:case SDL_KEYDOWN:{
        int k=e->key.keysym.scancode;
        if(k>0&&k<SDL_NUM_SCANCODES){
            in->down[k]=e->type==SDL_KEYDOWN;
            if(in->down[k]&&(!e->key.repeat||k==SDL_SCANCODE_BACKSPACE))in->pressed[k]=true;
        }
        modifiers(in,e->key.keysym.mod);
        // Match the modifiers at key-down, even if the key-up arrives
        // before the next rendered frame.
        if(e->type==SDL_KEYDOWN&&!e->key.repeat){
            if(in->ctrl&&k==SDL_SCANCODE_F)in->find_key=true;
            if(in->ctrl&&k==SDL_SCANCODE_A)in->select_all=true;
            if(!in->ctrl&&!in->alt&&in->shift&&(k==SDL_SCANCODE_RETURN||k==SDL_SCANCODE_KP_ENTER))in->quick_enter=true;
            if(k==SDL_SCANCODE_SLASH&&!in->ctrl&&!in->alt&&!in->shift&&slash_search(a))in->find_key=true;
        }
        break;}
    case SDL_TEXTINPUT:{
        size_t n=strlen(in->typed);
        for(const char *s=e->text.text;*s&&n<sizeof(in->typed)-1;s++)if(*s>=32&&*s<=126)in->typed[n++]=*s;
        in->typed[n]=0;break;}
    }
}
static void edit_string(App *a,char *s,int lim,bool digits){
    int n=(int)strlen(s);
    if(key(a,SDL_SCANCODE_BACKSPACE)&&n)n=a->in.ctrl?0:n-1;
    for(const char *p=a->in.typed;*p&&n<lim-1;p++)if(!digits||(*p>='0'&&*p<='9'))s[n++]=*p;
    s[n]=0;
    if(a->in.typed[0]||key(a,SDL_SCANCODE_BACKSPACE))a->scroll=0;
    if(key(a,SDL_SCANCODE_ESCAPE)||key(a,SDL_SCANCODE_RETURN)||key(a,SDL_SCANCODE_KP_ENTER))a->editing=false;
}
static void toggle(App *a,Panel p){
    open_panel(a,a->panel==p?CLOSED:p);
}
static void inspect(App *a,bool copy){
    Game *g=a->g;
    // A sample slot is one pixel wide. Shift + Scan snaps to the closest
    // editable device, even on a dense laboratory circuit at low zoom.
    if(!copy&&a->in.shift){
        int radius=bound(38/a->cam.zoom,5,18),best=radius*radius+1;
        Point p={0};
        Cell found={0};
        for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
            int d=i*i+j*j;
            if(d>=best)continue;
            Cell c=read_cell(&g->w,a->wx+i,a->wy+j);
            if(!circuit_samples(c))continue;
            if(!check_range(a,a->wx+i,a->wy+j)&&!unlocked(g,T_SONAR))continue;
            p=(Point){a->wx+i,a->wy+j};found=c;best=d;
        }
        if(found.id){
            a->paint_mode[found.id]=circuit_setting(found);
            a->paint_turn[found.id]=circuit_turn(found);
            open_stencil(a,p,found);return;
        }
    }
    Building *b=building_at(g,a->wx,a->wy);
    if(b){
        if(copy){select_tool(a,BUILD,b->kind);a->dir=b->dir;}
        else inspect_machine(a,b);
        return;
    }
    Cell v=read_cell(&g->w,a->wx,a->wy);
    Id id=v.id;
    if(!id){if(copy)select_tool(a,DRILL,0);else notice(g,MUTED,"Aim at matter to scan it");return;}
    if(!check_range(a,a->wx,a->wy)&&!unlocked(g,T_SONAR)){notice(g,GOLD,"Out of scanner range");return;}
    discover(g,id);
    if(circuit_modes(id)){
        a->paint_mode[id]=circuit_setting(v);a->paint_turn[id]=circuit_turn(v);
        if(!copy){
            if(circuit_samples(v))open_stencil(a,(Point){a->wx,a->wy},v);
            else choose_circuit(a,id);
            return;
        }
    }
    if(copy)select_tool(a,PAINT,id);else pick_item(a,id);
}
static void shortcut(App *a){
    if(key(a,SDL_SCANCODE_Z)){edit_undo(a,a->in.shift);return;}
    if(key(a,SDL_SCANCODE_Y)){edit_undo(a,true);return;}
    if(key(a,SDL_SCANCODE_C)){select_tool(a,SELECT,0);return;}
    if(key(a,SDL_SCANCODE_V)){select_tool(a,PASTE,0);return;}
    if(key(a,SDL_SCANCODE_S)){
        if(save_slot(a,a->slot))chime(a->g,SND_SAVE);
        return;
    }
}
// The tools occupy part of the image. Keep the scene centered in the free
// space without moving the saved camera or changing which chunks simulate.
static double view_center(const App *a){
    const Experiment *e=a->experiment;
    int offset=0;
    if(e&&e->visible&&a->page==RUNNING&&a->panel==CLOSED&&!a->ui_off)
        offset=(e->right?-1:1)*(scope_width(a)+20);
    return (a->screen.w+offset)*.5;
}
static void follow_robot(App *a){
    Camera *c=&a->cam;
    const Robot *r=display_robot(a);
    c->detached=c->following=false;
    c->x=r->x-42./c->zoom;
    c->y=(r==&c->pose||!r->grounded?r->y:floor(r->y))-10-9./c->zoom;
}
void leave_panel(App *a){
    if(a->panel==ORBIT&&a->sub==5&&a->modal==2)a->modal=1;
    else if(((a->panel==ORBIT&&a->sub==5)||a->panel==CONSTRUCT||a->panel==FABRICATE)&&a->modal)a->modal=0;
    else if(a->panel==ORBIT&&a->sub==5)port_view(a,a->tab);
    else if(a->panel==ORBIT&&a->sub==3)close_outposts(a);
    else if((a->panel==SUPPLIES||(a->panel==ORBIT&&(a->sub==2||a->sub==4||a->sub==6)))&&a->modal)a->modal=0;
    else if(a->panel==ORBIT&&a->sub==6)open_panel(a,ORBIT);
    else if(a->panel==SUPPLIES&&a->focus==3)close_stock_inputs(a);
    else if(a->panel==SURVEY&&a->sub==9)open_panel(a,SURVEY);
    else if(a->panel==GUIDE&&a->sub==8)open_panel(a,GUIDE);
    else if(a->panel==FLEET&&a->sub==8){open_panel(a,FLEET);a->tab=2;}
    else if(a->panel==RESEARCH&&a->sub==7)pick_tech(a,a->detail>0?a->detail:a->age*8);
    else if(a->panel==DISPATCHER&&a->tab==7&&a->modal==2)a->modal=0;
    else if(a->panel==DISPATCHER&&a->tab==7&&a->sub==2){
        a->sub=a->focus;a->scroll=0;a->search[0]=0;a->editing=false;
    }else if(a->panel==DISPATCHER&&a->tab==6)choose_wing(a,a->detail,a->selected);
    else if(a->panel==DISPATCHER&&a->tab==8&&a->sub)a->sub=0;
    else if(a->panel==DISPATCHER&&(a->tab==5||a->tab==8))choose_wing(a,a->detail,0);
    else if(a->panel==DISPATCHER&&(a->tab==4||a->tab==7))open_panel(a,DISPATCHER);
    else open_panel(a,CLOSED);
}
void controls(App *a){
    if(a->page==RUNNING&&a->panel==DISPATCHER&&stock_input(a))return;
    Input *in=&a->in;
    Game *g=a->g;
    // A visible search box accepts the request when drawn. A panel without
    // one must never steal typing from a name, quantity or game controls.
    if(a->page==RUNNING&&(!a->editing||a->search_focus)&&in->find_key){
        if(a->panel==CLOSED)open_panel(a,FABRICATE);
        in->find=true;
        return;
    }
    if(a->editing){
        if(a->search_focus){
            if(in->select_all){a->search_selected=a->search[0]!=0;return;}
            if(in->ctrl)in->typed[0]=0;
            if(in->typed[0]||key(a,SDL_SCANCODE_BACKSPACE)||key(a,SDL_SCANCODE_DELETE)){
                if(a->search_selected)a->search[0]=0;
                a->search_selected=false;
            }
        }
        if(a->page==CHOOSE)edit_string(a,a->seed_edit,11,true);
        else edit_string(a,a->search,sizeof(a->search),false);
        if(!a->editing)a->search_focus=a->search_selected=false;
        if(!in->lc)return;
    }
    if(a->bind>=0&&a->page==SETTINGS){
        for(int k=1;k<SDL_NUM_SCANCODES;k++)if(key(a,k)){
            if(k!=SDL_SCANCODE_ESCAPE){
                for(int j=0;j<COUNT(defaults);j++)if(a->prefs.keys[j]==(SDL_Scancode)k)a->prefs.keys[j]=a->prefs.keys[a->bind];
                a->prefs.keys[a->bind]=(SDL_Scancode)k;
            }
            a->bind=-1;break;
        }
        return;
    }
    if(experiment_keys(a))return;
    if(key(a,SDL_SCANCODE_ESCAPE)){
        if(a->page!=RUNNING){leave_menu(a);return;}
        if(a->ui_off){a->ui_off=false;return;}
        if(a->panel!=CLOSED)leave_panel(a);
        else if(a->find_site){
            open_panel(a,CLOSED);
            if(!g->s.p.sandbox)follow_robot(a);
        }
        else if(a->dragging||a->tool==BUILD||a->tool==SELECT||a->tool==PASTE||a->tool==REMOVE)
            select_tool(a,g->s.p.sandbox?PAINT:DRILL,a->material);
        else if(a->cam.detached&&!g->s.p.sandbox){follow_robot(a);}
        else push_page(a,PAUSE);
        return;
    }
    if(a->page!=RUNNING)return;
    if(in->ctrl){shortcut(a);return;}
    if(key(a,SDL_SCANCODE_F2))a->ui_off=!a->ui_off;
    if(key(a,SDL_SCANCODE_F3))a->prefs.fps=!a->prefs.fps;
    if(key(a,SDL_SCANCODE_F5)){if(save_slot(a,a->slot))chime(g,SND_SAVE);return;}
    if(key(a,SDL_SCANCODE_F9)){read_slots(a);a->slot_action=0;push_page(a,SAVES);return;}
    if(key(a,SDL_SCANCODE_F11))a->prefs.fullscreen=!a->prefs.fullscreen;
    if(pressed(a,INVENTORY))toggle(a,PACK);
    else if(pressed(a,CRAFTING))toggle(a,FABRICATE);
    else if(pressed(a,BUILDINGS))toggle(a,CONSTRUCT);
    else if(pressed(a,TECHNOLOGY))toggle(a,RESEARCH);
    else if(pressed(a,FIELD_GUIDE))toggle(a,GUIDE);
    else if(pressed(a,MAP))toggle(a,SURVEY);
    else if(pressed(a,SITES))toggle(a,FLEET);
    else if(pressed(a,ASSISTANCE))toggle(a,HELP);
    else if(pressed(a,BRUSH))toggle(a,g->s.p.sandbox?PALETTE:PACK);
    else if(pressed(a,PATTERNS))toggle(a,SCHEMATICS);
    else if(pressed(a,ORBITAL)){
        Pos system=0;
        int k=g->w.terrain==PLANET?land_at(g->w.seed,(Pos)a->cam.x,(Pos)a->cam.y,&system):-1;
        if(k>=0&&a->panel!=ORBIT){
            dawn_view(a,k);
            if(system>=0&&system<g->s.p.dawn.system)a->selected=(int)system;
        }else toggle(a,ORBIT);
    }
    else if(pressed(a,DISPATCH_KEY))toggle(a,DISPATCHER);
    else if(pressed(a,CIRCUIT_KEY))toggle(a,CIRCUITS);
    else if(pressed(a,SUPPLY_KEY))toggle(a,SUPPLIES);
    if(pressed(a,PAUSE_SIM))a->paused=!a->paused;
    if(pressed(a,STEP_SIM)){a->paused=true;a->step=true;}
    if(pressed(a,FASTER))a->speed=min_i(3,a->speed+1);
    if(pressed(a,SLOWER))a->speed=max_i(0,a->speed-1);
    if(a->panel==CIRCUITS&&pressed(a,ROTATE))circuit_tweak(a,a->detail,in->shift);
    if(a->panel!=CLOSED)return;
    for(int i=0;i<POINTS;i++)if(key(a,SDL_SCANCODE_1+i)){
        activate_shortcut(a,i);return;
    }
    if(pressed(a,ROTATE)){
        if(a->tool==PAINT&&circuit_modes(a->material))circuit_tweak(a,a->material,in->shift);
        else a->dir=(a->dir+1)&3;
    }
    if(pressed(a,COPY_TYPE))inspect(a,true);
    if(pressed(a,ANALYZE))inspect(a,false);
    if(pressed(a,DISMANTLE)||key(a,SDL_SCANCODE_BACKSPACE))select_tool(a,REMOVE,0);
    if(pressed(a,TOOL_LESS))a->radius=max_i(0,a->radius-1);
    if(pressed(a,TOOL_MORE))a->radius=min_i(brush_limit(a),a->radius+1);
    if(pressed(a,SWITCH_GRID))a->grid=!a->grid;
    if(pressed(a,VIEW))a->overlay=(a->overlay+1)%OVERLAYS;
    if(pressed(a,RECALL)){
        if(g->s.p.sandbox)focus_camera(a,0,0);
        else if(travel(g,38,0)){follow_robot(a);}
    }
    if(in->scroll&&in->shift)a->radius=bound(a->radius+in->scroll,0,brush_limit(a));
    else if(in->scroll){
        int z=bound(a->cam.zoom+(in->scroll>0?1:-1),1,9);
        if(z!=a->cam.zoom){
            Camera *c=&a->cam;
            if(c->detached||g->s.p.sandbox){
                // Map the centre of the pixel under the pointer to its new
                // cell. At 1x that cell may have only one pixel on screen.
                double dx=(mod(in->mx+c->crop_x,c->zoom)+.5)/c->zoom;
                double dy=(mod(in->my+c->crop_y,c->zoom)+.5)/c->zoom;
                c->x=a->wx+(floor(dx*z)+view_center(a)-in->mx)/z;
                c->y=a->wy+(floor(dy*z)+a->screen.h*.5-in->my)/z;
            }else{
                const Robot *r=display_robot(a);
                double scale=(double)c->zoom/z;
                c->x=r->x+(c->x-r->x)*scale;
                c->y=r->y-10+(c->y-r->y+10)*scale;
                c->following=false;
            }
            a->cam.zoom=z;
        }
    }
}
static void viewport(App *a){
    Camera *c=&a->cam;int z=c->zoom;
    c->x=clamp(c->x,-LIMIT+8192,LIMIT-8192);
    c->y=clamp(c->y,-LIMIT+8192,LIMIT-8192);
    c->center_x=view_center(a);
    // Clip at display-pixel precision. Floor division keeps the two sides
    // of zero and negative chunk boundaries identical.
    Pos x=llround(c->x*z-c->center_x),y=llround(c->y*z-a->screen.h*.5);
    c->left=div_floor(x,z);c->crop_x=mod(x,z);
    c->top=div_floor(y,z);c->crop_y=mod(y,z);
    a->wx=cursor_x(a);a->wy=cursor_y(a);
}
bool descending(App *a){
    return holding(a,DOWN)||held(a,SDL_SCANCODE_DOWN);
}
static const double speed[]={.25,1.,2.,4.};

// The collision system tests the floor of the feet coordinate. Fractional
// gravity accumulates even on level ground. It must never drive the camera.
static double feet(const Robot *r){return r->grounded?floor(r->y):r->y;}

static void present_motion(App *a,double dt,bool stepped){
    Camera *c=&a->cam;
    const Game *g=a->g;
    const Robot *b=&g->s.bot;
    bool warped=c->sampled&&c->dives!=g->s.p.dives;
    bool reset=!c->sampled||warped||c->tick!=g->s.p.elapsed;
    if(reset||stepped)c->previous=*b;
    c->sampled=true;c->tick=g->s.p.elapsed;c->dives=g->s.p.dives;
    double alpha=clamp(a->accum,0,1);
    const Robot *from=&c->previous;
    Robot *r=&c->pose;
    double body=r->y,previous_foot=c->foot_y;
    *r=*b;
    r->x=from->x+(b->x-from->x)*alpha;
    c->foot_y=feet(from)+(feet(b)-feet(from))*alpha;
    r->y=c->foot_y;
    r->gait=from->gait+(b->gait-from->gait)*alpha;
    r->vx=from->vx+(b->vx-from->vx)*alpha;
    // A short step down should not alternate the running and falling
    // animations. Actual collision and thrust still use the unsmoothed state.
    if(!reset&&!b->flight&&b->vy>=0&&b->vy<=1.1&&fabs(r->vx)>.15&&c->fall_ticks<=2)
        r->grounded=true;
    r->vy=r->grounded?0:from->vy+(b->vy-from->vy)*alpha;
    if(!reset&&!stepped&&r->grounded&&!r->flight){
        // The boots track the terrain. Let the knees take up the height
        // change before it reaches the head, lamp and camera.
        if(!a->paused&&dt>0){
            double s=dt*18,decay=exp(-s),k=1-decay;
            body+=(c->foot_y-body)*k-(c->foot_y-previous_foot)*(k/s-decay);
        }
        r->y=clamp(body,c->foot_y-1.8,c->foot_y+2);
    }
    if(c->detached||g->s.p.sandbox){c->following=false;return;}
    double tx=r->x-42./c->zoom,ty=r->y-10-9./c->zoom;
    if(warped){c->x=tx;c->y=ty;}
    if(!c->following||reset){c->target_x=tx;c->target_y=ty;}
    c->following=true;
    // Exact exponential response to a linearly moving target. Following the
    // newest tick instead would pull backwards between each pair of ticks.
    if(dt>0&&(!a->paused||stepped)){
        // Limit follow lag in screen pixels. A jet or fall at 4x speed
        // and high zoom used to take the robot outside the play area.
        double response=(a->prefs.reduced?26.:13.)*fmax(1.,speed[a->speed])*fmax(1.,c->zoom/6.);
        double s=dt*response,decay=exp(-s),k=1-decay;
        double drift=k/s-decay;
        c->x+=clamp(tx-c->x,-480,480)*k-(tx-c->target_x)*drift;
        c->y+=clamp(ty-c->y,-480,480)*k-(ty-c->target_y)*drift;
    }
    c->target_x=tx;c->target_y=ty;
}

static void advance(App *a,double dt){
    Game *g=a->g;
    bool free=a->panel==CLOSED&&!a->editing&&!a->in.ctrl;
    int ax=free?((holding(a,RIGHT)||held(a,SDL_SCANCODE_RIGHT))-(holding(a,LEFT)||held(a,SDL_SCANCODE_LEFT))):0;
    bool up=free&&(holding(a,UP)||holding(a,JET)||held(a,SDL_SCANCODE_UP));
    int ay=free?(descending(a)-up):0;
    bool sandbox=g->s.p.sandbox;
    if((a->in.middle||a->in.mu)&&free){
        ax=ay=0;up=false;
    }
    if((a->in.middle||a->in.mu)&&free&&(a->in.mx!=a->in.px||a->in.my!=a->in.py)){
        a->cam.detached=true;
        a->cam.x-=((double)a->in.mx-a->in.px)/a->cam.zoom;
        a->cam.y-=((double)a->in.my-a->in.py)/a->cam.zoom;
    }
    if(sandbox){
        double travel=(a->in.shift?1040:360)*dt/a->cam.zoom;
        a->cam.x+=ax*travel;a->cam.y+=ay*travel;
        g->s.bot.x=a->cam.x;g->s.bot.y=a->cam.y;
    }else{
        if((ax||ay)&&a->cam.detached){
            follow_robot(a);
        }
        if(a->cam.detached&&!unlocked(g,T_SONAR)){
            a->cam.x=clamp(a->cam.x,g->s.bot.x-190,g->s.bot.x+190);
            a->cam.y=clamp(a->cam.y,g->s.bot.y-140,g->s.bot.y+140);
        }
    }
    int z=a->cam.zoom;
    g->focus_rx=max_i(288,a->screen.w/(2*z)+64);
    g->focus_ry=max_i(196,a->screen.h/(2*z)+64);
    g->remote_view=a->cam.detached;
    g->auto_cell=a->prefs.auto_cell;
    g->view_x=(Pos)a->cam.x;g->view_y=(Pos)a->cam.y;

    bool stepped=a->paused&&a->step;
    if(!a->paused)a->accum+=dt*30*speed[a->speed];
    else if(stepped)a->accum=1;
    a->step=false;
    int n=0;
    while(a->accum>=1&&n++<8){
        int before=g->s.p.dives,limit=brush_limit(a);
        a->cam.previous=g->s.bot;
        tick_game(g,sandbox?0:ax,sandbox?0:ay,!sandbox&&up);
        a->cam.tick=g->s.p.elapsed;
        if(g->s.bot.grounded)a->cam.fall_ticks=0;
        else if(g->s.bot.flight||before!=g->s.p.dives)a->cam.fall_ticks=3;
        else a->cam.fall_ticks=min_i(3,a->cam.fall_ticks+1);
        if(!sandbox&&a->radius==limit&&brush_limit(a)>limit)a->radius=brush_limit(a);
        if(!sandbox&&before!=g->s.p.dives){
            g->remote_view=false;
            follow_robot(a);
            g->view_x=(Pos)a->cam.x;g->view_y=(Pos)a->cam.y;
            a->dragging=false;a->in.consumed=true;
        }
        fleet_tick(a);
        a->accum-=1;
        if(sandbox)experiment_tick(a);
    }
    // Drop excess whole ticks after a stall. Preserve the display phase
    // and never carry work into a paused frame.
    if(a->accum>=1)a->accum=fmod(a->accum,1.);
    if(a->trip_item){
        int have=inventory(g,a->trip_item);
        if(g->s.target_item||g->s.p.won)a->trip_item=0;
        else if(have>=a->trip_goal){
            notice(g,GREEN,"Trip complete   /   %d %s in your pack",have,name_of(a->trip_item));
            a->trip_item=0;
        }
    }
    if(!sandbox)present_motion(a,dt,stepped);
    if(g->victory){g->victory=0;open_panel(a,CLOSED);push_page(a,ENDING);}
    if(g->new_tier){
        a->transition=220;a->seen_stage=rank_of(g);g->new_tier=0;
        for(int j=0;j<112;j++)effect(g,0,-40,cosf(j*1.91f)*(1+j%4),sinf(j*1.91f)*(1+j%4)-1,46,GOLD,0);
    }
    if(a->prefs.auto_save&&!g->saving&&g->s.p.elapsed>=a->last_saved+2700&&!a->dragging&&a->folder[0])
        autosave_slot(a);
}
void frame(App *a,double dt){
    finish_slot(a,false);
    dt=clamp(dt,0,.125);
    a->time+=dt;a->frames++;
    // Messages keep their duration regardless of the display refresh rate.
    a->ui_fraction+=60*dt;
    int elapsed=(int)a->ui_fraction;
    a->ui_fraction-=elapsed;
    a->notify=max_i(0,a->notify-elapsed);
    a->alert=max_i(0,a->alert-elapsed);
    a->transition=max_i(0,a->transition-elapsed);
    viewport(a);controls(a);
    double x=a->cam.x,y=a->cam.y;
    if(a->page==RUNNING&&a->panel!=STENCIL)advance(a,dt);
    if(dt>0&&(fabs(a->cam.x-x)+fabs(a->cam.y-y))*a->cam.zoom>dt*12)
        a->cam.scroll_until=a->time+.14;
    if(a->in.mx!=a->in.px||a->in.my!=a->in.py||a->in.left||a->in.right||a->in.scroll)
        a->cam.pointer_until=a->time+.3;
    viewport(a);
    paint_world(a);
    if(a->page==RUNNING){
        bool open=a->panel!=CLOSED;
        if(!a->ui_off&&!open&&!a->find_site&&!experiment_placing(a))preview_tool(a);
        if(open)panels(a);
        else if(!a->ui_off)hud(a);
        if(a->search_focus&&!a->in.has_search)a->editing=a->search_focus=a->search_selected=false;
        if(!open&&a->page==RUNNING&&a->panel==CLOSED&&!experiment_pointer(a)&&
           !a->in.consumed&&(!a->in.ui||a->dragging))
            world_tools(a);
    }else menu(a);
    tooltip(a);
    if(a->alert)center(&a->screen,(Rect){0,a->screen.h-64,a->screen.w,32},BOLD,21,RED,"Could not read or write this save. Previous data kept.");
    if(!a->headless){
        Game *g=a->g;
        float area=0;
        for(int i=0;i<g->s.used&&area<1;i++){
            Building *b=&g->s.buildings[i];
            if(b->kind&&b->status==WORKING&&fabs(b->x-a->cam.x)<184&&fabs(b->y-a->cam.y)<112)area+=.08f;
        }
        float dx=(float)clamp(a->cam.y/1800.,0,1),jet=g->s.bot.flight?1.f:0;
        bool in_water=mat[matter(&g->w,(Pos)g->s.bot.x,(Pos)g->s.bot.y-6)].state==LIQUID;
        sound_mix(a->prefs.volume,a->prefs.music,a->prefs.sfx,dx,1-sky_daylight(g->w.tick),area,
                  jet,g->s.bot.tool?1.f:0,in_water?.8f:0);
    }
}
