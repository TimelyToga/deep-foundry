#define _POSIX_C_SOURCE 200809L
#include "experiment.h"
#include <inttypes.h>
#include <unistd.h>

// Each window owns its two private files. They use the normal versioned,
// checksummed save path but never occupy or replace a manual/autosave slot.
static void discard(Snapshot *s){
    if(s->path[0])unlink(s->path);
    *s=(Snapshot){0};
}
Experiment *experiment_get(App *a){
    if(!a->g->s.p.sandbox)return NULL;
    if(!a->experiment){
        Experiment *e=calloc(1,sizeof *e);
        if(!e)return NULL;
        e->span=1;e->compare=true;
        a->experiment=e;
    }
    return a->experiment;
}
void experiment_destroy(App *a){
    Experiment *e=a->experiment;
    if(!e)return;
    discard(&e->start);discard(&e->undo);
    free(e);a->experiment=NULL;
}
static bool take(App *a,Snapshot *s){
    if(!a->folder[0]||a->g->w.io_error||!a->g->s.p.sandbox)return false;
    if(!s->path[0]){
        snprintf(s->path,sizeof s->path,"%s/.experiment-XXXXXX",a->folder);
        int fd=mkstemp(s->path);
        if(fd<0){s->path[0]=0;return false;}
        close(fd);
    }
    finish_slot(a,true);
    if(!save_game(a->g,s->path))return false;
    s->camera=a->cam;
    s->pulses=a->g->w.pulses;
    s->tick=a->g->w.tick;
    s->elapsed=a->g->s.p.elapsed;
    s->valid=true;
    return true;
}
void experiment_pause(App *a){
    a->step=false;a->paused=true;a->accum=0;
}
bool experiment_set(App *a){
    Experiment *e=experiment_get(a);
    if(!e||a->dragging)return false;
    if(!take(a,&e->start)){
        a->alert=180;
        return false;
    }
    experiment_pause(a);
    e->replace_until=0;
    discard(&e->undo);
    scope_restart(a,false);
    notice(a->g,CYAN,"Start saved for this experiment   /   %s to play",binding(a,"Pause time"));
    return true;
}
bool experiment_reset(App *a,bool undo){
    Experiment *e=a->experiment;
    if(!e||a->dragging||!a->g->s.p.sandbox)return false;
    Snapshot *s=undo?&e->undo:&e->start;
    if(!s->valid)return false;
    finish_slot(a,true);
    if((!undo&&!take(a,&e->undo))||!load_game(a->g,s->path)){
        a->alert=180;
        return false;
    }
    // Keep the current tools and probes for the next experiment. An old
    // brush undo would edit an unrelated cell in the restored timeline.
    editor_clear_history(a);
    fleet_destroy(a);
    industry_destroy(a);
    a->cam=s->camera;
    a->g->w.pulses=s->pulses;
    a->last_saved=a->g->s.p.elapsed;
    a->brush_ticks=a->transition=a->notify=a->alert=0;
    a->in.consumed=true;
    e->release=a->in.left||a->in.right;e->replace_until=0;
    experiment_pause(a);
    scope_restart(a,!undo);
    if(undo)discard(&e->undo);
    notice(a->g,CYAN,"%s",undo?"Returned to the previous run":"Start restored   /   Shift + F7 to undo reset");
    return true;
}
static void set_start(App *a,Experiment *e){
    if(!e->start.valid||e->replace_until>a->time)experiment_set(a);
    else{
        e->replace_until=a->time+3;
        notice(a->g,GOLD,"Select Replace to set a new start");
    }
}
bool experiment_placing(const App *a){
    return a->experiment&&a->experiment->visible&&a->experiment->placing;
}
bool experiment_keys(App *a){
    if(a->panel!=CLOSED||a->page!=RUNNING||!a->g->s.p.sandbox)return false;
    Experiment *e=a->experiment;
    if(key(a,SDL_SCANCODE_ESCAPE)&&e&&e->visible&&!a->ui_off){
        if(e->placing)e->placing=0;
        else scope_show(a,false);
        return true;
    }
    if(a->in.ctrl||a->in.alt||a->dragging||a->ui_off)return false;
    int action=key(a,SDL_SCANCODE_F6)?1:key(a,SDL_SCANCODE_F7)?2:key(a,SDL_SCANCODE_F8)?3:0;
    if(!action)return false;
    for(int i=0;i<settings_key_count();i++)if(key(a,a->prefs.keys[i]))return false;
    e=experiment_get(a);
    if(!e)return false;
    if(action==1)set_start(a,e);
    else if(action==2){
        if(!experiment_reset(a,a->in.shift)&&!a->alert)
            notice(a->g,GOLD,"%s",a->in.shift?"No earlier run to restore":"Choose Set start first");
    }else scope_show(a,!e->visible);
    a->in.consumed=true;
    return true;
}
void experiment_tick(App *a){
    if(a->experiment)scope_tick(a);
}

void experiment_bar(App *a,Rect r){
    Experiment *e=experiment_get(a);
    if(!e)return;
    int width=(r.w-10)/3;
    Rect start={r.x,r.y,width,28},reset={r.x+width+5,r.y,width,28};
    Rect scope={r.x+2*width+10,r.y,r.w-2*width-10,28};
    bool confirm=e->replace_until>a->time;
    if(button(a,start,confirm?"Replace?":"Set start",confirm?GOLD:WHITE,confirm))set_start(a,e);
    if(over(a,start))tip(a,"F6   /   Set start","Pause here and remember particles, machines, cargo and the clock. Opening another world or restarting the lab clears this temporary start.");
    bool undo=a->in.shift&&e->undo.valid;
    if(action(a,reset,undo?"Undo reset":"Reset",CYAN,undo||e->start.valid))experiment_reset(a,undo);
    if(over(a,reset)){
        if(e->start.valid)tip(a,"F7   /   Reset","Restore the world at tick %" PRIu64 " and pause. Keep your current tools and probes. Shift + F7 returns to the previous run.",e->start.tick);
        else tip(a,"Reset","Use Set start first. It leaves your regular save slots alone.");
    }
    if(button(a,scope,"Scope",LILAC,e->visible))scope_show(a,!e->visible);
    if(over(a,scope))tip(a,"F8   /   Live scope","Measure four pixels or machines as they run. Click a channel, then a point in the world.");
    if(e->visible)scope_panel(a,(Rect){r.x-9,r.y+44,r.w+18,0});
}
