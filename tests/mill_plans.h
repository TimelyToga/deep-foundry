#pragma once

// The trial coordinates and bills are independent of the editor's layout data.
static int mill_plans_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,bottom=(a->screen.h+h)/2-45;
    int list=bound((w-44)/4,224,270),right=x+w-44;
    const int line[]={B_DEPOT,B_FUSION,B_ASSEMBLER,B_KILN,B_SMELTER,B_WIREMILL,B_PRESS,B_BOILER};
    const int block[]={B_ASSEMBLER,B_KILN,B_SMELTER,B_PRESS,B_CHIP,
                       B_WIREMILL,B_BOILER,B_CRUSHER,B_WASHER,B_CENTRIFUGE};
    const int last[]={B_ELECTROLYZER,B_CHEM,B_REFINERY,B_ARC,B_DEPOT};
    for(int plan=0;plan<2;plan++){
        new_game(a,2177,false,PLANET,-1);
        tap(a,SDL_SCANCODE_P);
        Progress *p=&g->s.p;
        p->tier=TIERS-1;
        memset(p->tech,1,sizeof p->tech);
        int sites=plan?67:8,upgrades=plan?804:84;
        int left=plan?-160:64,top=plan?-272:-144;
        int cx=plan?24:136,cy=plan?-216:-136;
        focus_camera(a,cx,cy);
        int bill[ITEM_COUNT]={[P_PLATE]=upgrades};
        struct {int x,y,kind;} expected[67];
        for(int i=0;i<sites;i++){
            int j=i-22;
            int kind=!plan?line[i]:i<22?B_SOLAR:i<62?block[j%10]:last[i-62];
            int col=!plan||i<22?i:i<62?2*(j/10)+j%2:8;
            int row=!plan||i<22?0:i<62?1+(j%10)/2:i-61;
            expected[i].x=left+col*TILE;
            expected[i].y=top+row*TILE;
            expected[i].kind=kind;
            for(int k=0;k<3;k++){
                Stack s=machines[kind].cost[k];
                bill[s.id]+=s.n;
            }
        }
        VERIFY(bill[P_PLATE]==(plan?856:89)&&bill[P_DRONE]==1);
        for(int i=1;i<ITEM_COUNT;i++)if(bill[i])gain(g,i,bill[i]);
        tap(a,SDL_SCANCODE_L);
        tap_at(a,x+45,bottom-140+plan*55);
        tap_at(a,x+list+270,bottom-20);
        VERIFY(a->panel==DISPATCHER&&a->tab==4&&a->sub==plan);
        VERIFY(!p->order_count&&!p->reserve_packs&&!g->s.used&&!g->s.job_count);
        tap_at(a,x+110,bottom-22);
        VERIFY(a->panel==SCHEMATICS);
        tap_at(a,right-100,bottom-20);
        VERIFY(a->panel==CLOSED&&a->tool==PASTE);
        cell_tap(a,cx,cy);
        VERIFY(g->s.used==sites&&!g->plans&&!g->upgrades);
        for(int i=0;i<sites;i++){
            Building *b=&g->s.buildings[i];
            VERIFY(b->x==expected[i].x&&b->y==expected[i].y&&b->kind==expected[i].kind);
            VERIFY(!b->ghost&&!b->dir&&b->level==(b->kind==B_FUSION?0:3));
            VERIFY(!b->disabled&&!b->filter&&b->recipe==(processor(b->kind)?STATION_DISPATCH:STATION_INPUTS)&&!b->fuel&&!b->energy&&!b->cargo.n);
            for(int j=0;j<STOCK;j++)VERIFY(!b->slots[j].n);
        }
        for(int i=1;i<ITEM_COUNT;i++)VERIFY(inventory(g,i)==(i==M_WOOD?32:0));

        // A second stamp can pay for the bases except the depot, and only
        // one upgrade. After resuming the save, all other levels must follow.
        modified(a,SDL_SCANCODE_Z,KMOD_GUI);
        VERIFY(!g->s.used);
        for(int i=1;i<ITEM_COUNT;i++)VERIFY(inventory(g,i)==bill[i]+(i==M_WOOD?32:0));
        p->amount[P_DRONE]=0;
        p->amount[P_PLATE]-=upgrades-2;
        modified(a,SDL_SCANCODE_V,KMOD_CTRL);
        cell_tap(a,cx,cy);
        VERIFY(g->s.used==sites&&g->plans==1&&g->upgrades==upgrades/12&&!inventory(g,P_PLATE));
        VERIFY(save_slot(a,3)&&load_slot(a,3));
        gain(g,P_DRONE,1);
        gain(g,P_PLATE,upgrades-2);
        for(int i=0;i<30&&(g->plans||g->upgrades);i++)simulate(a,12);
        VERIFY(!g->plans&&!g->upgrades&&g->s.used==sites&&!inventory(g,P_PLATE)&&!inventory(g,P_DRONE));
        for(int i=0;i<sites;i++)VERIFY(g->s.buildings[i].level==(expected[i].kind==B_FUSION?0:3));
    }
    puts("Refinery and foundry layouts, costs, order links and saved upgrade queues passed.");

    // Run the smaller preset on the actual blueprint from the last case.
    // The trial grants the same seed fleet and sunlight as the long audit.
    Progress *p=&g->s.p;
    p->won=true;p->orbital[0]=16;
    gain(g,P_DRONE,24);gain(g,P_BATTERY,5);
    VERIFY(travel(g,168,-380));
    a->paused=true;
    int y=(a->screen.h-h)/2+74;
    tap(a,SDL_SCANCODE_J);
    VERIFY(a->panel==DISPATCHER&&!a->tab);
    tap_at(a,right-18,y+19);tap_at(a,right-18,y+19);
    VERIFY(p->reserve_packs==2);
    tap_at(a,x+636,y+18);tap_at(a,x+380,y+18);
    VERIFY(a->tab==4&&a->sub==1&&a->qty==384&&!p->order_count);
    tap_at(a,right-128,bottom-22);
    VERIFY(!a->tab&&p->order_count==3&&p->mine_rules[2].once);
    simulate(a,750);
    VERIFY(p->drone_ore>0&&p->shipments&&inventory(g,P_BATTERY)>=2);
    VERIFY(save_slot(a,3)&&load_slot(a,3));
    for(int t=0;t<120&&(!p->orders[2].paused||returning_drones(g));t++)simulate(a,60);
    VERIFY(p->orders[2].paused&&!returning_drones(g)&&inventory(g,P_DRONE)==384);
    VERIFY(p->made[P_DRONE]==360&&inventory(g,P_BATTERY)>=2&&p->reserve_packs==2);
    puts("Placed foundry ran from 24 to 384 drones through Dispatch and a mid-order save.");
    return 0;
}
