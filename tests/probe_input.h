#pragma once

static int probe_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74,end=x+w-44,bottom=y+h-119;
    int gap=(h-119-57-440)/6;
    VERIFY(scene(a,"probeempty"));a->paused=true;render(a,0);
    VERIFY(a->probe_review.blocked&&!a->probe_sent);
    tap_at(a,end-105,bottom-40);VERIFY(a->panel==SURVEY);

    VERIFY(scene(a,"probelow"));a->paused=true;render(a,0);
    int depots=g->placed[B_DEPOT],drones=inventory(g,P_DRONE);
    VERIFY(a->probe_review.missing==P_BATTERY&&!a->probe_sent);
    tap_at(a,end-105,bottom-40);
    VERIFY(a->panel==PACK&&a->detail==P_BATTERY);
    VERIFY(g->placed[B_DEPOT]==depots&&inventory(g,P_DRONE)==drones);

    VERIFY(scene(a,"probe"));a->paused=true;render(a,0);
    ProbePlan p=a->probe_review;
    VERIFY(p.routed&&!p.blocked&&p.mark>=0&&p.raw&&!g->s.p.wings[p.mark].drones);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->detail==p.mark&&a->selected==p.raw);
    tap_at(a,end-70,y+57+268+gap*4+16);
    VERIFY(a->panel==DISPATCHER&&a->tab==6&&!a->probe_sent);
    tap_at(a,x+60,bottom-209);VERIFY(a->focus);
    tap_at(a,x+60,bottom-209);VERIFY(!a->focus);
    double bx=g->s.bot.x,by=g->s.bot.y;
    tap_at(a,end-65,y+17);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->cam.x==p.depot.x+TILE&&a->cam.y==p.depot.y+8);
    VERIFY(g->s.bot.x==bx&&g->s.bot.y==by);
    probe_view(a,p.mark,p.raw);render(a,0);
    tap_at(a,end-205,y+17);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->cam.x==p.origin.x+8&&a->cam.y==p.origin.y+8);
    VERIFY(g->s.bot.x==bx&&g->s.bot.y==by);
    probe_view(a,p.mark,0);render(a,0);
    tap_at(a,end-105,bottom-40);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->detail==p.mark&&a->sub);
    probe_view(a,p.mark,p.raw);render(a,0);
    depots=g->placed[B_DEPOT];
    int stock[ITEM_COUNT];
    for(Id id=1;id<ITEM_COUNT;id++)stock[id]=inventory(g,id);
    // A pin can move between drawing the invoice and pressing the button.
    // Even a one-cell move with an identical bill needs a fresh review.
    g->s.marks[p.mark].x++;
    tap_at(a,end-105,bottom-40);
    VERIFY(!a->probe_sent&&g->placed[B_DEPOT]==depots&&a->probe_review.pin.x==p.pin.x+1);
    g->s.marks[p.mark].x--;render(a,0);
    tap_at(a,end-105,bottom-40);
    VERIFY(a->probe_sent&&g->placed[B_DEPOT]==depots+1&&!g->s.p.wings[p.mark].drones);
    for(Id id=1;id<ITEM_COUNT;id++)
        VERIFY(stock[id]-inventory(g,id)==p.cost[id]-(id<MAT_COUNT?p.recovered[id]:0));
    tap_at(a,end-105,bottom-40);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->detail==p.mark&&a->selected==p.raw);
    VERIFY(g->placed[B_DEPOT]==depots+1&&!g->s.p.wings[p.mark].drones);
    puts("Deep station review, camera, supply links and single payment passed.");
    return 0;
}
