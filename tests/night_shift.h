#pragma once

static int night_shift_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int header=h-119<525?45:53,content=h-129-header;
    int card=bound(content*39/100,154,222);
    int x=(a->screen.w-w)/2+22+(w-44)*54*3/400;
    int y=(a->screen.h-h)/2+84+header+bound(content*31/100,128,178)+10+card-24;
    VERIFY(scene(a,"steam"));
    gain(g,M_SAND,4);
    VERIFY(research(g,T_HARVEST));
    a->paused=false;render(a,0);
    Point site;
    guide_hint(a,NULL,0,NULL,0,&site);
    VERIFY(site.x==LIMIT&&!a->trip_item);
    tap_at(a,x,y);
    VERIFY(a->panel==CLOSED&&a->trip_item&&a->tool==DRILL);
    guide_hint(a,NULL,0,NULL,0,&site);
    VERIFY(check_range(a,site.x,site.y)&&mined(matter(&g->w,site.x,site.y))==a->trip_item);
    tap(a,SDL_SCANCODE_G);tap_at(a,x,y);
    VERIFY(a->panel==GUIDE&&!a->trip_item&&g->s.p.research==T_HARVEST);
    simulate(a,130);render(a,0);
    VERIFY(!g->s.p.research&&!a->trip_item&&unlocked(g,T_HARVEST));

    // The lab needs vials. Craft confirms the hand order for kiln bricks.
    VERIFY(scene(a,"steam"));a->paused=false;
    gain(g,M_CLAY,16);
    guide_action(a);
    VERIFY(a->panel==FABRICATE&&!g->s.job_count&&recipes[a->recipe].out.id==M_BRICK);
    workshop_action(a);
    VERIFY(g->s.job_count&&order_pending(g,M_BRICK)>=8);
    tap(a,SDL_SCANCODE_G);
    tap_at(a,x,y);
    VERIFY(a->panel==CLOSED&&a->trip_item&&a->tool==DRILL&&g->s.job_count);
    Id item=a->trip_item;
    int held=inventory(g,item);
    guide_hint(a,NULL,0,NULL,0,&site);
    VERIFY(check_range(a,site.x,site.y));
    cell_tap(a,site.x,site.y);
    VERIFY(inventory(g,item)>held&&g->s.job_count);

    VERIFY(scene(a,"agelot"));
    gain(g,M_CLAY,4);gain(g,P_GLASS,2);
    rect_cells(&g->w,192,-16,TILE,TILE,M_AIR);
    VERIFY(place(g,B_LAB,192,-16,0,false));
    gain(g,P_KIT3,4);gain(g,M_ND,4);gain(g,P_COIL,6);
    VERIFY(research(g,T_MAGNETS));
    a->paused=false;tap(a,SDL_SCANCODE_G);
    VERIFY(a->panel==GUIDE);
    int packs=inventory(g,P_BATTERY),crew=inventory(g,P_DRONE);
    tap_at(a,x,y);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->wing_once&&a->qty>0&&a->selected);
    VERIFY(inventory(g,P_BATTERY)==packs&&inventory(g,P_DRONE)==crew);
    int mark=a->detail;
    VERIFY(mark>=0&&mark<MAX_MARKS&&!g->s.p.wings[mark].drones&&!a->trip_item);
    Id raw=a->selected;
    int quantity=a->qty,prior=inventory(g,raw);
    tap_at(a,(a->screen.w+w)/2-100,(a->screen.h+h)/2-65);
    VERIFY(g->s.p.wings[mark].drones>0&&g->s.p.wings[mark].raw==raw);
    simulate(a,180);
    VERIFY(inventory(g,raw)>prior&&inventory(g,P_BATTERY)<packs&&g->s.p.research==T_MAGNETS);
    printf("Drilling during fabrication, research trip and confirmed drone order for %d %s passed.\n",
           quantity,name_of(raw));
    return 0;
}
