#pragma once

// Drive the same native controls as a player. After the starting inventory
// and ships, every item, fuel charge, cut, work tick and flight is paid.
static int dawn_input(App *a){
    Game *g=a->g;Progress *p=&g->s.p;
    int w=bound(a->screen.w-92,984,1184)-44,h=bound(a->screen.h-80,616,812)-119;
    int x=(a->screen.w-w)/2,y=(a->screen.h-h-119)/2+74,right=x+w,bottom=y+h;
    int left=w*48/100,side=x+left+25;
    int row=bound((h-50-270)/3,46,63),feeds=bottom-56-row*3;
    int work=bound((h-50-261)/4,42,66),controls=y+50+35+work*4+6+52;

    new_game(a,2177,false,PLANET,-1);a->paused=true;
    tap(a,SDL_SCANCODE_O);tap_at(a,x+70,bottom-227);
    VERIFY(a->panel==ORBIT&&a->sub==4&&!dawn_open(g,PELAGOS));
    tap(a,SDL_SCANCODE_4);VERIFY(a->tab==PYRA);
    tap_at(a,x+left-55,bottom-22);
    VERIFY(a->panel==ORBIT&&a->sub==1&&!p->fold_charge);

    new_game(a,2177,true,PLANET,-1);a->paused=true;
    tap(a,SDL_SCANCODE_O);tap_at(a,x+70,bottom-227);
    tap(a,SDL_SCANCODE_2);tap_at(a,x+left-55,bottom-22);
    VERIFY(a->panel==CLOSED&&dawn_near(g,NIX));
    tap(a,SDL_SCANCODE_O);VERIFY(a->sub==4&&a->tab==NIX);
    tap_at(a,right-52,feeds+16);tap_at(a,right-52,feeds+row+16);
    simulate(a,90);
    VERIFY(nursery_sample(g,NIX,land_site(2177,NIX,0),NULL));
    VERIFY(!p->dawn.primed&&!p->dawn.paid&&dawn_valid(g));

    new_game(a,2177,false,PLANET,-1);
    p->won=true;p->tier=TIERS-1;p->elapsed=5000;
    memset(p->tech,1,sizeof p->tech);colonists(a);simulate(a,3);
    a->paused=true;
    VERIFY(dawn_open(g,PELAGOS)&&dawn_valid(g));
    tap(a,SDL_SCANCODE_O);tap_at(a,x+left-75,bottom-227);
    VERIFY(a->panel==ORBIT&&a->sub==2);
    tap_at(a,x+374+36,y+18);VERIFY(a->sub==4&&a->tab==PELAGOS);
    int pack=inventory(g,P_BATTERY);
    tap_at(a,right-52,bottom-22);
    VERIFY(a->panel==SUPPLIES&&p->manifest_kind==MAN_HABITAT);
    tap_at(a,x+w*56/100-65,y+17);
    VERIFY(a->sub==4&&!a->focus&&inventory(g,P_BATTERY)==pack);
    tap_at(a,x+left-58,bottom-22);
    VERIFY(a->panel==CLOSED&&dawn_near(g,PELAGOS)&&inventory(g,P_BATTERY)==pack-1);
    tap(a,SDL_SCANCODE_O);VERIFY(a->sub==4&&a->tab==PELAGOS&&!a->focus);

    tap_at(a,side+50,bottom-22);
    VERIFY(a->modal==1&&a->qty==0&&inventory(g,P_BATTERY)==pack-1);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->sub==4&&!a->modal);
    tap_at(a,right-52,feeds+16); // first feed, flushed deliberately
    tap_at(a,side+50,bottom-22);VERIFY(a->modal==1);
    tap_at(a,a->screen.w/2+60,y+h/2+83);
    VERIFY(!a->modal&&inventory(g,P_BATTERY)==pack-2);
    for(int i=0;i<3;i++){
        Stack s=nurseries[0].feed[i];int before=inventory(g,s.id);
        tap_at(a,right-52,feeds+row*i+16);
        VERIFY(inventory(g,s.id)==before-s.n);simulate(a,60);
    }
    simulate(a,120);VERIFY(p->dawn.primed==1);
    tap_at(a,right-58,bottom-20);VERIFY(a->focus==1);
    tap_at(a,(side+right)/2,controls);VERIFY(a->panel==SUPPLIES&&p->manifest_kind==MAN_DAWN);
    tap_at(a,x+w*56/100-65,y+17);
    VERIFY(a->panel==ORBIT&&a->sub==4&&a->focus==1);

    tap_at(a,right-67,controls);
    VERIFY(a->panel==ORBIT&&a->sub==3&&a->drop.land&&!a->drop.fusion);
    render(a,0);VERIFY(!a->drop_review.blocked);
    int drones=inventory(g,P_DRONE);
    tap_at(a,right-73,bottom-54);
    VERIFY(a->drop_sent&&inventory(g,P_BATTERY)==pack-4&&inventory(g,P_DRONE)==drones-1);
    tap_at(a,x+51,y+17);
    VERIFY(a->sub==4&&a->focus==1);
    simulate(a,170);
    int dock=dawn_depot(g,PELAGOS);
    VERIFY(dock>=0&&g->s.buildings[dock].fraction==100&&!g->plans);
    tap_at(a,side+58,controls);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->qty==4096&&a->recipe==256&&a->wing_once);
    int mark=a->detail;
    VERIFY(mark>=0&&mark<MAX_MARKS&&a->selected==lands[PELAGOS].ore);
    tap_at(a,right-60,bottom-20);VERIFY(p->wings[mark].drones==256&&p->wing_lot[mark]==4096);
    simulate(a,1100);
    VERIFY(!p->wings[mark].drones&&p->dawn.cuts[PELAGOS]==4096&&inventory(g,M_PT_ORE)==4096);
    tap(a,SDL_SCANCODE_O);VERIFY(a->sub==4&&a->focus==1&&!dawn_block(g,PELAGOS));
    tap_at(a,right-55,bottom-22);
    VERIFY(p->dawn.active==1&&p->dawn.paid==1&&!p->dawn.cuts[0]&&!inventory(g,M_PT_ORE));
    simulate(a,88);int left_power=p->dawn.left[0];
    tap_at(a,right-55,bottom-22);VERIFY(!p->dawn.active);
    simulate(a,12);VERIFY(p->dawn.left[0]==left_power);
    VERIFY(save_slot(a,4)&&load_slot(a,4)&&p->dawn.left[0]==left_power);
    tap(a,SDL_SCANCODE_O);VERIFY(a->panel==ORBIT&&a->sub==4&&a->focus==1);
    tap_at(a,right-55,bottom-22);simulate(a,310);
    VERIFY(p->dawn.restored==1&&p->dawn.paid==1&&!p->dawn.active&&dawn_valid(g));
    tap_at(a,right-55,bottom-22);VERIFY(a->tab==NIX&&!a->focus);
    // Start the navigation test with the other three worlds already restored.
    p->dawn.primed=p->dawn.paid=p->dawn.restored=DAWN_ALL;
    VERIFY(dawn_valid(g)&&wing_limit(g)==4096);
    tap_at(a,right-55,y+17);tap_at(a,right-55,bottom-22);
    VERIFY(a->modal==2);
    tap_at(a,a->screen.w/2+60,y+h/2+83);
    VERIFY(!a->modal&&p->dawn.system==1&&a->selected==1&&!dawn_open(g,PELAGOS));
    tap_at(a,x+left-205,y+19);VERIFY(!a->selected&&a->sub==4);
    tap(a,SDL_SCANCODE_4);tap_at(a,x+left-50,bottom-20);
    Point q=land_site(g->w.seed,PYRA,0);
    VERIFY(a->panel==CLOSED&&g->s.bot.x==q.x&&floor(g->s.bot.y)==q.y);
    tap(a,SDL_SCANCODE_O);VERIFY(a->sub==4&&!a->selected&&a->tab==PYRA);
    tap_at(a,right-67,bottom-21);VERIFY(a->selected==1&&a->sub==4);
    tap(a,SDL_SCANCODE_J);tap_at(a,x+620,y+18);tap_at(a,x+350,y+18);
    tap_at(a,right-45,y+91);VERIFY(a->tab==4&&a->sub==1&&a->qty==49152);
    puts("Dawn chart, chamber, paid outpost, ore lot, restoration, previous route and 49,152-drone preset passed.");
    return 0;
}
