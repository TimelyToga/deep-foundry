#pragma once
#include "landmark.h"

static int night_shift_input(App *a){
    Game *g=a->g;
    Progress *p=&g->s.p;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74,right=x+w-44,bottom=y+h-119;
    VERIFY(scene(a,"steam"));
    gain(g,M_SAND,4);
    VERIFY(research(g,T_HARVEST));
    a->paused=true;render(a,0);
    Point site;
    guide_hint(a,NULL,0,NULL,0,&site);
    VERIFY(site.x==LIMIT&&!a->trip_item);
    // No marker or suggested order on open, even during research.
    tap_at(a,x+52,y+123);
    VERIFY(a->panel==GUIDE&&a->guide_note==1&&!a->trip_item);
    tap(a,SDL_SCANCODE_C);
    VERIFY(a->panel==FABRICATE&&!g->s.job_count&&a->qty==1&&!*a->search&&!a->station_hint);
    tap(a,SDL_SCANCODE_G);tap(a,SDL_SCANCODE_B);
    VERIFY(a->panel==CONSTRUCT&&!a->station_hint&&!*a->search&&!g->plans);
    tap(a,SDL_SCANCODE_G);
    VERIFY(a->guide_note==1&&!a->guide_tab);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"Glass vial");tap(a,SDL_SCANCODE_RETURN);
    VERIFY(a->panel==GUIDE&&a->guide_tab==1&&a->guide_kind==B_KILN);
    int body=h-168,head=bound(body/4,103,135);
    tap_at(a,right-110,y+49+head+68);
    VERIFY(a->panel==FABRICATE&&a->recipe>=0&&recipes[a->recipe].out.id==P_GLASS&&!g->s.job_count);
    tap(a,SDL_SCANCODE_T);
    modified(a,SDL_SCANCODE_F,KMOD_GUI);stock_text(a,"Steam bore");tap(a,SDL_SCANCODE_RETURN);
    VERIFY(a->panel==RESEARCH&&a->detail==T_BORE&&!*a->search&&p->research==T_HARVEST);
    tap(a,SDL_SCANCODE_G);tap(a,SDL_SCANCODE_T);
    VERIFY(a->detail==T_BORE&&a->age==1);
    for(int i=0;i<TECH_COUNT;i++){
        tap(a,SDL_SCANCODE_SLASH);stock_text(a,techs[i].name);tap(a,SDL_SCANCODE_RETURN);
        VERIFY(a->detail==i&&a->age==tech_tier(i)&&!*a->search&&!g->s.job_count&&p->research==T_HARVEST);
    }
    simulate(a,130);render(a,0);
    VERIFY(!p->research&&!a->trip_item&&unlocked(g,T_HARVEST));
    // A manual trip remains the player's choice, and can be ended from
    // any guide tab while a separate handcrafting job is pending.
    int order=recipe_for(g,M_SAWDUST,true);
    VERIFY(order>=0&&!queue_handwork(g,order,3));
    Point clay;
    VERIFY(guide_source(M_CLAY,&clay));
    plan_trip(a,M_CLAY,60,clay);render(a,0);
    guide_hint(a,NULL,0,NULL,0,&site);
    VERIFY(site.x!=LIMIT&&a->trip_item==M_CLAY&&g->s.job_count);
    a->paused=false;
    hold_for(a,SDL_SCANCODE_A,19);
    VERIFY(check_range(a,site.x,site.y));
    int held=inventory(g,M_CLAY);
    cell_tap(a,site.x,site.y);
    VERIFY(inventory(g,M_CLAY)>held&&g->s.job_count);
    tap(a,SDL_SCANCODE_G);tap_at(a,x+331,bottom-20);
    VERIFY(a->panel==GUIDE&&!a->trip_item&&!g->s.target_item&&g->s.job_count);
    guide_hint(a,NULL,0,NULL,0,&site);
    VERIFY(site.x==LIMIT);

    VERIFY(scene(a,"agelot"));
    gain(g,M_CLAY,4);gain(g,P_GLASS,2);
    rect_cells(&g->w,192,-16,TILE,TILE,M_AIR);
    VERIFY(place(g,B_LAB,192,-16,0,false));
    gain(g,P_KIT3,4);gain(g,M_ND,4);gain(g,P_COIL,6);
    VERIFY(research(g,T_MAGNETS));
    a->paused=false;tap(a,SDL_SCANCODE_G);
    VERIFY(a->panel==GUIDE);
    int packs=inventory(g,P_BATTERY),crew=inventory(g,P_DRONE);
    // Opening Guide is safe during a study. This save has a configured
    // mining run. Return to its reviewed order and confirm it in Dispatch.
    render(a,0);
    VERIFY(!p->shipments&&!a->trip_item&&!g->s.job_count&&p->research==T_MAGNETS);
    mine_lot(a,3,M_TI_ORE,6);render(a,0);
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
    printf("Independent handbook, tech search, manual tracking and paid drone order for %d %s passed.\n",
           quantity,name_of(raw));
    return 0;
}
