#pragma once

// Exercise travel and procurement controls at the three supported test sizes.
static int mining_input(App *a){
    Game *g=a->g;Progress *p=&g->s.p;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74,right=x+w-44,bottom=y+h-119;
    int col=right-(w-84)/2,target=y+57+143+2*((h-176-440)/6);
    VERIFY(scene(a,"agelot"));render(a,0);
    VERIFY(a->panel==DISPATCHER&&a->detail==3&&a->qty==6&&a->wing_once);
    int cells=inventory(g,P_BATTERY);
    tap_at(a,right-120,target+40);
    VERIFY(a->qty==48&&a->recipe==3);
    tap_at(a,col+250,target+6);
    VERIFY(a->ground_moves==4&&!p->ground_moves[3]);
    tap_at(a,right-48,target+6);tap_at(a,col+250,target+6);
    VERIFY(a->ground_moves==-16&&!p->ground_moves[3]);
    tap_at(a,right-78,bottom-20);
    VERIFY(p->wing_lot[3]==48&&p->ground_moves[3]==-16&&!inventory(g,P_DRONE));
    VERIFY(cells==inventory(g,P_BATTERY));
    for(int i=0;i<200&&p->wings[3].drones;i++)simulate(a,12);
    VERIFY(inventory(g,M_TI_ORE)==48&&p->drone_ore==48&&p->wings[3].charge==48);
    VERIFY(inventory(g,P_DRONE)==3&&inventory(g,P_BATTERY)==cells-1&&!p->ground_moves[3]);
    VERIFY(scene(a,"jam"));render(a,0);
    Building *b=building_at(g,192,-16);
    VERIFY(b&&b->ghost&&g->plans==1&&plan_obstruction(g,b)&&!excavating(b));
    cells=inventory(g,P_BATTERY);
    tap_at(a,right-255,bottom-42);
    VERIFY(a->panel==STATION&&a->selected==b-g->s.buildings);
    tap_at(a,x+146,y+(h-119)/2+76);
    VERIFY(excavating(b)&&g->excavations==1&&inventory(g,P_BATTERY)==cells);
    simulate(a,30);
    VERIFY(!b->ghost&&!g->plans&&!g->excavations&&p->cleared_sites==1);
    VERIFY(inventory(g,M_OBSIDIAN)==7&&inventory(g,P_BATTERY)==cells-1);
    VERIFY(scene(a,"portship0guardfleet"));a->paused=true;render(a,0);
    MiningPlan *q=&a->group_review;
    VERIFY(q->guard&&q->count==11&&q->crews_for[0]==7&&q->crews_for[1]==4);
    VERIFY(q->refinery_target==32&&q->spare_drones==2048&&q->guide_mark>=0);
    VERIFY(q->scheduled[0]==1042432&&q->scheduled[1]==524288&&q->min_ticks>0);
    tap_at(a,x+120,bottom-240);
    VERIFY(!q->guard&&q->count==12&&q->crews_for[0]==8&&q->crews_for[1]==4&&!q->spare_drones);
    VERIFY(!p->refinery_guard&&inventory(g,P_BATTERY)==38&&inventory(g,P_DRONE)==24576);
    tap_at(a,x+120,bottom-240);
    VERIFY(q->guard&&q->count==11&&q->guide_mark>=0);
    int mask=((1<<MAX_MARKS)-1)^(1<<q->guide_mark);
    tap_at(a,right-106,bottom-42);
    VERIFY(!a->modal&&p->refinery_guard==mask&&inventory(g,P_BATTERY)==37);
    VERIFY(inventory(g,P_DRONE)==2048&&p->reserve_packs==2&&wings_valid(g));
    a->paused=false;
    puts("Mine fleet switched from 12 crews to 11 and dispatched with the refinery reserve.");
    puts("Age quantity, limited ground travel, 48 paid cuts and clearing a blocked depot passed.");
    return 0;
}
