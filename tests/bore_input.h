#pragma once

static int bore_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74;
    int end=x+w-44,bottom=y+h-119;

    VERIFY(scene(a,"borelocked"));a->paused=true;
    tap_at(a,end-115,bottom-40);
    VERIFY(a->panel==RESEARCH&&a->detail==T_BORE&&!g->placed[B_DRILL]);
    VERIFY(scene(a,"borelow"));a->paused=true;
    tap_at(a,end-115,bottom-40);
    VERIFY(a->panel==PACK&&a->detail==P_GUIDE&&!g->placed[B_DRILL]);

    int left=(w-44)*54/100,wide=x+left*4/10,packs=x+left-45;
    VERIFY(scene(a,"bore"));a->paused=true;
    tap_at(a,packs,y+72);
    VERIFY(a->bore_review.packs&&a->bore_review.blocked);
    tap_at(a,end-115,bottom-40);
    VERIFY(a->panel==RESEARCH&&a->detail==T_ROBOTICS&&!g->placed[B_DRILL]);

    // Only the additional plates are missing. Check both a cancelled
    // Craft set and a paid order, with no automatic construction.
    VERIFY(scene(a,"bore"));a->paused=true;
    VERIFY(example_machine(g,B_LAB,192));
    gain(g,M_BRONZE,2);gain(g,M_CLAY,1);
    tap_at(a,wide,y+72);
    VERIFY(a->bore_review.level==1&&a->bore_review.blocked&&!a->bore_review.packs);
    tap_at(a,end-290,bottom-40);
    VERIFY(a->modal==2&&a->bench_review.held[M_BRONZE]==2&&!g->s.job_count);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(!a->modal&&a->tab==7&&a->bore_review.level==1&&!g->s.job_count);
    tap_at(a,end-290,bottom-40);
    tap_at(a,end-110,bottom-44);
    VERIFY(!a->modal&&g->s.job_count==1&&!inventory(g,M_BRONZE)&&!inventory(g,M_CLAY));
    simulate(a,100);render(a,0);
    VERIFY(!g->s.job_count&&inventory(g,P_PLATE)==3&&!g->placed[B_DRILL]);
    VERIFY(!a->bore_review.blocked&&a->bore_review.level==1);

    VERIFY(scene(a,"borewide"));a->paused=true;
    tap_at(a,x+60,y+72);
    VERIFY(!a->bore_review.level&&a->bore_review.packs);
    tap_at(a,x+left-144,y+72);
    VERIFY(!a->bore_review.packs&&!a->bore_review.cells&&a->bore_review.ore);
    tap_at(a,wide,y+72);tap_at(a,packs,y+72);
    BorePlan paid=a->bore_review;
    VERIFY(paid.level==1&&paid.packs&&paid.cells==2&&paid.sites==3&&paid.credit==1&&!paid.blocked);
    g->s.p.reserve_packs=1;
    tap_at(a,end-115,bottom-40);
    // The re-survey can now select a cheaper site. It still needs approval.
    VERIFY(!g->placed[B_DRILL]&&a->bore_review.packs&&a->bore_review.cells<=1);
    VERIFY(inventory(g,P_BATTERY)==2&&inventory(g,P_PLATE)==2);
    g->s.p.reserve_packs=0;
    tap_at(a,x+60,y+72);tap_at(a,wide,y+72);
    int tank=inventory(g,M_STEAM);
    tap_at(a,end-115,bottom-40);
    VERIFY(a->sub==1&&a->bore_service.lines==1&&g->placed[B_DRILL]==1);
    VERIFY(!inventory(g,P_PLATE)&&!inventory(g,P_BATTERY)&&g->s.p.excavation_credit==1);
    VERIFY(inventory(g,M_STEAM)==tank-paid.fuel&&g->s.buildings[a->detail].level==1);
    VERIFY(!g->s.p.bore_freight);
    tap_at(a,x+80,y+72);VERIFY(g->s.p.bore_freight);
    tap_at(a,x+80,y+72);VERIFY(!g->s.p.bore_freight);

    VERIFY(scene(a,"bore"));a->paused=true;
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==DISPATCHER&&!a->tab);
    tap_at(a,x+554+138+38,y+18);
    VERIFY(a->panel==DISPATCHER&&a->tab==7&&!a->sub);
    tap_at(a,x+620,y+20);
    VERIFY(a->sub==2);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(!a->sub);
    tap_at(a,x+620,y+20);tap_at(a,x+80,y+115);
    VERIFY(!a->sub&&a->selected==M_COAL&&!g->placed[B_DRILL]);
    BorePlan q=a->bore_review;
    VERIFY(q.item==M_COAL&&q.ore&&!q.blocked);
    tap_at(a,x+60,bottom-187);VERIFY(a->modal);
    tap_at(a,x+60,bottom-187);VERIFY(!a->modal);
    double bx=g->s.bot.x,by=g->s.bot.y;
    tap_at(a,end-60,y+18);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->cam.x==q.x+8&&a->cam.y==q.y+8);
    VERIFY(g->s.bot.x==bx&&g->s.bot.y==by);

    // Reject a changed fuel bill, then pay for exactly the partial load
    // shown after the refresh. The first click must not install anything.
    bore_view(a,M_CU_ORE);render(a,0);
    VERIFY(a->bore_review.fuel>1&&!a->bore_review.dig);
    g->s.p.amount[M_STEAM]=1;
    tap_at(a,end-115,bottom-40);
    q=a->bore_review;
    VERIFY(!a->sub&&q.fuel==1&&!q.blocked&&!g->placed[B_DRILL]&&inventory(g,M_STEAM)==1);
    int before[ITEM_COUNT];
    for(Id id=1;id<ITEM_COUNT;id++)before[id]=inventory(g,id);
    tap_at(a,end-115,bottom-40);
    VERIFY(a->sub==1&&a->bore_service.lines==1&&g->placed[B_DRILL]==1);
    Building *b=building_at(g,q.x,q.y);
    VERIFY(b&&b->filter==q.item&&bore_crate(g,b)&&stock_count(b,M_STEAM)==1);
    VERIFY(!inventory(g,M_STEAM));
    for(int i=0;i<COUNT(q.parts);i++){
        Id id=q.parts[i].id;
        if(!id)continue;
        VERIFY(before[id]-inventory(g,id)==q.parts[i].n);
    }
    simulate(a,130);gain(g,M_STEAM,10);render(a,0);
    BoreFleet f=a->bore_service;
    VERIFY(f.collect>0&&f.shipping==1&&f.refill>0);
    tap_at(a,x+110,bottom-40);
    VERIFY(inventory(g,q.item)==before[q.item]+f.collect&&inventory(g,M_STEAM)==10-f.shipping);
    VERIFY(!a->bore_service.collect);
    tap_at(a,x+350,bottom-40);
    VERIFY(inventory(g,M_STEAM)==10-f.shipping-f.refill&&stock_count(b,M_STEAM)==f.refill);
    VERIFY(!a->bore_service.refill);
    tap_at(a,x+350,bottom-40);tap_at(a,x+110,bottom-40);
    VERIFY(inventory(g,M_STEAM)==10-f.shipping-f.refill&&g->placed[B_DRILL]==1);
    tap_at(a,x+620,y+20);VERIFY(a->sub==2&&a->focus==1);
    tap_at(a,x+80,y+115);VERIFY(a->sub==1&&!a->selected);
    // Find tin by name and pay a real excavation bill.
    VERIFY(scene(a,"bore"));a->paused=true;gain(g,M_STEAM,150);
    tap_at(a,x+620,y+20);tap_at(a,end-170,y+20);
    begin_input(a);snprintf(a->in.typed,sizeof a->in.typed,"%s",name_of(M_SN_ORE));frame(a,0);
    VERIFY(a->editing);tap_at(a,x+80,y+115);
    q=a->bore_review;
    VERIFY(q.item==M_SN_ORE&&!q.blocked&&q.dig&&q.fuel);
    int steam=inventory(g,M_STEAM);
    tap_at(a,end-115,bottom-40);
    VERIFY(a->sub==1&&a->bore_service.lines==1&&inventory(g,M_STEAM)==steam-q.dig-q.fuel);

    // Select the last visible group in a long list without changing the
    // material filter or the aggregate payment.
    new_game(a,2177,false,EMPTY,-1);a->paused=true;
    g->s.p.tech[T_BORE]=true;
    const int kinds[]={B_DRILL,B_BELT,B_CRATE};
    for(int i=0;i<128;i++)for(int j=0;j<3;j++){
        Building *m=&g->s.buildings[g->s.used++];
        *m=(Building){.x=j*TILE,.y=i*TILE,.kind=kinds[j],.dir=j?0:2,.filter=M_COAL,.recipe=-1};
        if(j==2)stock_add(m,M_COAL,1);
    }
    rebuild_sites(g);gain(g,M_STEAM,2);
    bore_view(a,M_COAL);tap_at(a,x+490,y+18);
    VERIFY(a->sub==1&&a->bore_service.lines==128&&a->bore_service.collect==128);
    tap_at(a,end-4,bottom-203);VERIFY(a->scroll>110);
    tap_at(a,end-120,y+110);VERIFY(a->detail==3*a->scroll);
    tap_at(a,x+110,bottom-40);
    VERIFY(inventory(g,M_COAL)==128&&!inventory(g,M_STEAM));
    puts("Steam bore filters, wide upgrade, bench kit, pack excavation, stale bill, auto freight, collection and refuel passed.");
    return 0;
}
