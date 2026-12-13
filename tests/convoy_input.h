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
    VERIFY(scene(a,"convoysupply"));a->paused=true;
    int spacing=bound((h-119-115-174)/5,40,55);
    int rows=y+43,relays=rows+spacing*3;
    VERIFY(a->modal&&p->yard.mode==YARD_ALL&&p->yard.relays==DAWN_ALL&&convoy_total(g)==10);
    tap_at(a,right-60,y+16);VERIFY(!p->yard.mode);
    tap_at(a,right-42,rows+spacing+16);VERIFY(p->yard.mode==(YARD_PARTS|YARD_INPUTS));
    tap_at(a,right-42,rows+16);VERIFY(!p->yard.mode);
    tap_at(a,right-60,y+16);VERIFY(p->yard.mode==YARD_ALL);
    tap_at(a,right-180,relays+19);VERIFY(!p->yard.relays&&convoy_total(g)==6);
    tap_at(a,right-180,relays+19);VERIFY(p->yard.relays==DAWN_ALL);
    int settings=relays+spacing+3;
    tap_at(a,right-90,settings+17);VERIFY(yard_crews(g)==3);
    tap_at(a,right-135,settings+57);VERIFY(yard_size(g)==64);
    tap_at(a,right-140,settings+96);VERIFY(p->yard.west);
    tap_at(a,right-247,settings+96);VERIFY(a->modal==2&&!p->yard.outposts);
    tap_at(a,right-75,y+102);VERIFY(p->yard.outposts==4);
    tap_at(a,right-204,y+102);VERIFY(p->yard.outposts==3);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->modal==1);
    tap_at(a,right-110,bottom-48);VERIFY(q->running);
    tap_at(a,right-180,relays+19);VERIFY(p->yard.relays==DAWN_ALL);
    tap_at(a,right-247,settings+96);VERIFY(a->modal==2);
    tap_at(a,right-75,y+102);VERIFY(p->yard.outposts==3);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->modal==1);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(!a->modal&&a->sub==5);
    tap_at(a,right-298,bottom-48);VERIFY(a->modal);
    tap_at(a,right-110,bottom-48);VERIFY(!q->running);
    tap_at(a,edge-41,y+18);VERIFY(!p->yard.mode&&!p->yard.relays&&!p->yard.outposts&&!convoy_total(g));

    VERIFY(scene(a,"sitekitstart"));a->paused=true;
    VERIFY(a->panel==CONSTRUCT&&a->detail==B_FUSION&&!a->modal);
    tap_at(a,right-85,bottom-33);VERIFY(a->modal&&a->qty==1);
    int top=y+13+69;
    for(int i=0;i<3;i++)tap_at(a,right-139,top+15);
    VERIFY(a->qty==4);
    tap_at(a,right-171,top+56);VERIFY(a->focus==1);
    tap_at(a,right-127,top+98);VERIFY(a->filter==1);
    tap_at(a,right-117,bottom-33);
    int id=kit_target((SiteKit){B_FUSION,4,1,true});
    VERIFY(a->panel==SUPPLIES&&p->manifest_kind==MAN_SITE&&p->manifest_id==id&&!p->manifest_auto);
    SupplyBill kits;
    VERIFY(manifest_bill(g,MAN_SITE,id,&kits)&&kits.count==5&&kits.need[P_TURBINE]==12&&
           kits.need[P_PLATE]==8&&kits.need[M_DEUTERIUM]==8);
    tap_at(a,right-103,bottom-40);VERIFY(p->manifest_auto);
    prepare_manifest(a,MAN_SITE,kit_target((SiteKit){B_CRATE,8,0,false}));
    VERIFY(a->sub==MAN_SITE&&p->manifest_id==id&&p->manifest_auto);
    puts("Queue editing, relay selection, auto supply, paid lifts and four powered machine kits passed.");
    return 0;
}
