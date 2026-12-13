#pragma once
#include <unistd.h>
// These tests run through the normal game window input path with rendering,
// in the temporary preferences directory used by --selftest.
static int experiment_input(App *a){
    Game *g=a->g;
    new_game(a,2177,true,EMPTY,-1);
    tap(a,SDL_SCANCODE_P);
    int left=sx(a,0);
    tap(a,SDL_SCANCODE_F8);
    Experiment *e=a->experiment;
    VERIFY(e&&e->visible&&sx(a,0)>left+150);
    tap_at(a,125,202);
    VERIFY(e->placing==1);
    cell_tap(a,10,10);
    Channel *ch=&e->channel[0];
    VERIFY(ch->set&&!ch->machine&&ch->mode==PRESENCE&&!e->placing);
    VERIFY(ch->cell.x==10&&ch->cell.y==10&&!matter(&g->w,10,10));
    cell_tap(a,10,10);
    VERIFY(matter(&g->w,10,10)==M_SAND);
    tap(a,SDL_SCANCODE_F6);
    VERIFY(e->start.valid&&a->paused&&!access(e->start.path,F_OK));
    VERIFY(trace_read(&ch->live,0)==1);
    simulate(a,60);
    VERIFY(trace_read(&ch->live,60)==0);
    tap_at(a,54,70);
    VERIFY(g->w.gravity==2);
    tap(a,SDL_SCANCODE_F7);
    VERIFY(g->w.gravity==1&&g->s.p.elapsed==0&&a->paused&&e->undo.valid);
    VERIFY(trace_read(&ch->previous,60)==0&&trace_read(&ch->live,60)==TRACE_GAP);
    modified(a,SDL_SCANCODE_Z,KMOD_GUI);
    VERIFY(matter(&g->w,10,10)==M_SAND);
    modified(a,SDL_SCANCODE_F7,KMOD_SHIFT);
    VERIFY(!e->undo.valid&&g->s.p.elapsed==60&&g->w.gravity==2&&!matter(&g->w,10,10));
    tap(a,SDL_SCANCODE_F6);
    VERIFY(e->start.elapsed==0&&e->replace_until>a->time);
    tap(a,SDL_SCANCODE_F6);
    VERIFY(e->start.elapsed==60&&!ch->previous.valid);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(!e->visible&&sx(a,0)==left&&a->page==RUNNING);
    // One clock is held by time ice. The world clock alone cannot tell us
    // whether it fired. A passive wire forwards the other pulse a tick later.
    put(&g->w,16,0,cell(M_CELL));
    put(&g->w,17,0,cell(M_WIRE));
    put(&g->w,32,0,cell(M_CELL));
    put(&g->w,33,0,cell(M_STASIS));
    scope_bind(a,0,(Point){16,0},CHARGE);
    scope_bind(a,1,(Point){17,0},CHARGE);
    scope_bind(a,2,(Point){32,0},CHARGE);
    scope_bind(a,3,(Point){16,0},CHARGE);
    simulate(a,4);
    VERIFY(trace_read(&ch->live,64)==1&&trace_read(&e->channel[3].live,64)==1);
    VERIFY(trace_read(&e->channel[2].live,64)==0&&trace_read(&e->channel[1].live,64)==0);
    VERIFY(experiment_set(a));
    simulate(a,1);
    VERIFY(trace_read(&e->channel[1].live,65)==1);
    VERIFY(experiment_reset(a,false)&&trace_read(&ch->live,64)==1);
    simulate(a,1);VERIFY(trace_read(&e->channel[1].live,65)==1);
    char old[sizeof e->start.path];
    snprintf(old,sizeof old,"%s",e->start.path);
    new_game(a,2177,false,PLANET,-1);
    VERIFY(!a->experiment&&access(old,F_OK)!=0);
    tap(a,SDL_SCANCODE_F6);tap(a,SDL_SCANCODE_F7);tap(a,SDL_SCANCODE_F8);
    VERIFY(!a->experiment);

    new_game(a,2177,true,EMPTY,22);
    tap(a,SDL_SCANCODE_F8);tap(a,SDL_SCANCODE_F6);
    e=a->experiment;
    VERIFY(e->start.valid&&e->channel[0].mode==SIGNAL&&e->channel[3].mode==STOCK_LEVEL);
    int top=139+wrap(NULL,0,0,scope_width(a)-28,REG,16,WHITE,lab_note(22));
    int pitch=bound((a->screen.h-top-218)/4,52,68);
    tap_at(a,92,top+4*pitch+58);
    VERIFY(e->trigger==1&&g->w.tick==0);
    cell_tap(a,-88,-37);
    VERIFY(matter(&g->w,-88,-37)==M_WATER);
    a->speed=3;tap(a,SDL_SCANCODE_P);
    for(int j=0;j<30&&!a->paused;j++)render(a,.125);
    VERIFY(a->paused&&e->stopped==g->s.p.elapsed&&e->stopped>0&&e->stopped<120);
    VERIFY(trace_read(&e->channel[0].live,e->stopped-1)==0);
    VERIFY(trace_read(&e->channel[0].live,e->stopped)==1);
    simulate(a,240-(int)g->s.p.elapsed);
    int edges[3]={0};
    for(int i=0;i<3;i++)for(int t=1;t<=240;t++)
        if(trace_read(&e->channel[i].live,t)==1){edges[i]=t;break;}
    int stock=stock_count(building_at(g,80,0),M_LUMEN);
    VERIFY(edges[0]==(int)e->stopped&&edges[0]<edges[1]&&edges[1]<edges[2]);
    VERIFY(stock<3000&&trace_read(&e->channel[3].live,240)==stock);
    tap(a,SDL_SCANCODE_F7);
    VERIFY(g->w.tick==0&&trace_read(&e->channel[3].live,0)==3000&&!matter(&g->w,-88,-37));
    cell_tap(a,-88,-37);
    VERIFY(matter(&g->w,-88,-37)==M_WATER);
    simulate(a,240);
    for(int i=0;i<CHANNELS;i++)for(int t=0;t<=240;t++)
        VERIFY(trace_read(&e->channel[i].live,t)==trace_read(&e->channel[i].previous,t));
    VERIFY(stock_count(building_at(g,80,0),M_LUMEN)==stock);
    printf("Live experiment repeated. Sensor, wire, switch at ticks %d, %d, %d. Outlet spent %d. Reset, undo and four matching traces passed.\n",
        edges[0],edges[1],edges[2],3000-stock);
    return 0;
}
