#pragma once

static int traffic_input(App *a){
    Game *g=a->g;Progress *p=&g->s.p;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74,right=x+w-44,bottom=y+h-119;
    int side=(w-44)*31/100;
    VERIFY(scene(a,"trafficempty"));render(a,0);
    VERIFY(a->detail==-1);
    tap_at(a,x+90,bottom-46);VERIFY(a->panel==SURVEY);

    VERIFY(scene(a,"trafficbusy"));a->paused=true;render(a,0);
    int packs=inventory(g,P_BATTERY),idle=inventory(g,P_DRONE),reserve=p->reserve_packs;
    uint64_t total=p->drone_ore;
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->panel==DISPATCHER&&a->tab==3);
    tap_at(a,x+590,y+20);VERIFY(a->tab==5&&a->detail==0);
    int step=(h-119-48-34)/MAX_MARKS;
    tap_at(a,x+68,y+80+step*11+step/2);VERIFY(a->detail==11);
    tap(a,SDL_SCANCODE_DOWN);VERIFY(a->detail==0);
    tap_at(a,right-side+53,bottom-148);
    VERIFY(p->wings[0].hold&&!p->wings[1].hold);
    tap_at(a,right-156,y+17);
    int cargo=0;
    for(int i=0;i<MAX_MARKS;i++){
        VERIFY(p->wings[i].hold);
        cargo+=p->wings[i].cargo;
    }
    VERIFY(cargo>0);
    tap_at(a,right-29,bottom-80);VERIFY(p->reserve_packs==reserve+1);
    tap_at(a,right-side+29,bottom-80);VERIFY(p->reserve_packs==reserve);
    // A pause must drain loads already paid for, without further extraction.
    simulate(a,90);
    for(int i=0;i<MAX_MARKS;i++)VERIFY(!p->wings[i].cargo);
    VERIFY(total==p->drone_ore&&packs==inventory(g,P_BATTERY)&&idle==inventory(g,P_DRONE));
    tap_at(a,right-54,y+17);
    for(int i=0;i<MAX_MARKS;i++)VERIFY(!p->wings[i].hold);
    tap_at(a,right-60,bottom-148);VERIFY(a->tab==3&&a->detail==0);
    VERIFY(total==p->drone_ore&&packs==inventory(g,P_BATTERY)&&idle==inventory(g,P_DRONE));

    VERIFY(scene(a,"trafficlow"));a->paused=true;render(a,0);
    double px=g->s.bot.x,py=g->s.bot.y;
    int dock=g->wing_dock[0];VERIFY(dock>=0);
    Building *b=&g->s.buildings[dock];
    tap_at(a,right-57,bottom-188);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->cam.x==b->x+8&&a->cam.y==b->y+8);
    routes_view(a,0);
    tap_at(a,right-side+57,bottom-188);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->cam.x==g->s.marks[0].x&&a->cam.y==g->s.marks[0].y);
    VERIFY(g->s.bot.x==px&&g->s.bot.y==py&&wings_valid(g));
    puts("Mining routes, crew holds, cargo, pack reserve and remote camera controls passed.");
    return 0;
}
