#pragma once
#include "convoy.h"

static int convoy_input(App *a){
    Game *g=a->g;Progress *p=&g->s.p;Convoy *q=&p->convoy;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74,right=x+w-44,bottom=y+h-119;
    int edge=x+(w-44)*49/100,pitch=(h-119-156)/SHIP_TYPES;
    int prospector=y+48+pitch+pitch/2;

    VERIFY(scene(a,"convoyempty"));a->paused=true;
    VERIFY(a->panel==ORBIT&&a->sub==5&&!convoy_total(g));
    tap_at(a,edge-124,y+18);VERIFY(convoy_total(g)==SHIP_TYPES);
    tap_at(a,right-110,bottom-48);VERIFY(!q->running&&convoy_block(g));
    tap_at(a,edge-41,y+18);VERIFY(!convoy_total(g));
    tap_at(a,edge-32,prospector);VERIFY(a->tab==PROSPECTOR&&q->left[PROSPECTOR]==1);
    tap_at(a,edge-117,prospector);VERIFY(!q->left[PROSPECTOR]);
    tap(a,SDL_SCANCODE_4);VERIFY(a->tab==FORGE);
    tap(a,SDL_SCANCODE_DOWN);VERIFY(a->tab==CARRIER);
    tap_at(a,x+74,prospector);VERIFY(a->tab==PROSPECTOR);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->panel==ORBIT&&a->sub==2&&a->tab==PROSPECTOR);
    tap_at(a,edge-54,bottom-21);VERIFY(a->sub==5&&a->tab==PROSPECTOR);
    tap_at(a,x+54,y+17);VERIFY(a->sub==2&&a->tab==PROSPECTOR);

    VERIFY(scene(a,"convoy"));a->paused=true;
    int packs=inventory(g,P_BATTERY);
    VERIFY(convoy_total(g)==6&&!q->running);
    tap_at(a,right-110,bottom-48);VERIFY(q->running);
    tap_at(a,edge-32,prospector);
    tap_at(a,edge-41,y+18);
    tap_at(a,edge-124,y+18);
    VERIFY(convoy_total(g)==6&&q->left[PROSPECTOR]==2);
    simulate(a,12);
    int loaded=p->port.cargo[CARRIER][0];
    VERIFY(loaded>0&&p->port.active==CARRIER+1);
    tap_at(a,right-110,bottom-48);VERIFY(!q->running&&!p->port.active);
    tap_at(a,edge-41,y+18);simulate(a,12);
    VERIFY(!convoy_total(g)&&p->port.cargo[CARRIER][0]==loaded&&inventory(g,P_BATTERY)==packs);

    VERIFY(scene(a,"convoylow"));a->paused=true;
    int lift=convoy_lift(g);
    VERIFY(lift>=0&&q->running&&!automation_stock(g,P_BATTERY)&&p->reserve_packs>0);
    simulate(a,2);
    VERIFY(!p->port.flight&&convoy_total(g)==6);
    p->reserve_packs--;simulate(a,1);
    VERIFY(p->port.flight==CARRIER+1&&convoy_total(g)==5&&!automation_stock(g,P_BATTERY));
    VERIFY(g->s.buildings[lift].progress<LIFT_CHARGE);
    tap_at(a,right-110,bottom-48);
    VERIFY(!q->running&&p->port.flight==CARRIER+1);
    puts("Starport queue editing, navigation, cargo retention, launch reserve and lift use passed.");
    return 0;
}
