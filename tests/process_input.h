#pragma once

static int process_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int right=(a->screen.w+w)/2-22,top=(a->screen.h-h)/2+74;
    for(int n=0;n<PROCESS_COUNT;n++){
        const ProcessLab *p=processes+n;
        new_game(a,2177,true,EMPTY,FIRST_PROCESS+n);
        simulate(a,120);render(a,0);
        VERIFY(a->lab==FIRST_PROCESS+n&&!process_output(g,n));
        switch(n){
        case ASH_LIGHT:
            cell_tap(a,-24,24);
            VERIFY(building_at(g,-24,24)&&building_at(g,-24,24)->kind==B_BELT);
            break;
        case AMBER_SPILL:
            for(int x=-39;x<=-3;x+=4)cell_tap(a,x,1);
            break;
        case CORAL_NURSERY:
            cell_tap(a,24,-24);
            break;
        case WET_LOGIC:{
            cell_tap(a,40,24);
            Building *b=building_at(g,40,24);
            VERIFY(a->panel==STATION&&b&&g->s.buildings+a->selected==b);
            tap(a,SDL_SCANCODE_SLASH);stock_text(a,"Logic board");render(a,0);
            craft_proof(a,"wet-logic");
            tap_at(a,right-160,top+234);
            VERIFY(b->recipe==process_recipe(&p->sites[6]));
            if(a->editing)tap(a,SDL_SCANCODE_ESCAPE);
            if(a->panel==STATION)tap(a,SDL_SCANCODE_ESCAPE);
            break;
        }
        case LIVING_MEMORY:{
            cell_tap(a,8,-8);
            VERIFY(a->panel==STATION&&g->s.buildings[a->selected].kind==B_FUSION);
            craft_proof(a,"reactor");
            tap_at(a,a->screen.w/2+90,top+174);
            Building *ring=building_at(g,8,-8);
            VERIFY(ring&&(stock_count(ring,M_DEUTERIUM)||ring->fuel));
            tap(a,SDL_SCANCODE_ESCAPE);
            break;
        }
        }
        VERIFY(a->panel==CLOSED);
        simulate(a,720);render(a,0);
        VERIFY(process_output(g,n)>=p->goal&&!g->s.job_count&&!g->s.p.shipments);
        int output=process_output(g,n);
        VERIFY(save_slot(a,4)&&load_slot(a,4));
        VERIFY(a->lab==FIRST_PROCESS+n&&process_output(g,n)==output);
        restart_lab(a);
        VERIFY(g->w.tick==0&&a->lab==FIRST_PROCESS+n&&!process_output(g,n));
    }
    // Expedition can copy the equipment, never the trial's supplies.
    // Test the Guide link, the program gate, payment and every site.
    const int article[]={4,12,10,9,11};
    int bottom=top+h-119,art=bound((h-168)*29/100,109,163);
    for(int n=0;n<PROCESS_COUNT;n++){
        const ProcessLab *p=processes+n;
        new_game(a,2177,false,EMPTY,-1);
        a->paused=true;
        Progress *state=&g->s.p;
        if(n==ASH_LIGHT){
            process_blueprint(a,n);render(a,0);
            tap_at(a,right-88,bottom-19);
            VERIFY(a->panel==RESEARCH&&a->detail==T_MILL&&!g->s.used);
            tap(a,SDL_SCANCODE_ESCAPE);
        }
        memset(state->tech,1,sizeof state->tech);
        int cost[ITEM_COUNT]={0};
        for(int i=0;i<p->count;i++){
            const Machine *m=machines+p->sites[i].kind;
            for(int j=0;j<COUNT(m->cost);j++)cost[m->cost[j].id]+=m->cost[j].n;
        }
        memcpy(state->amount,cost,sizeof cost);
        tap(a,SDL_SCANCODE_G);a->guide_note=article[n];render(a,0);
        tap_at(a,right-230,top+49+art+25);
        VERIFY(a->panel==SCHEMATICS&&!g->s.used&&!memcmp(state->amount,cost,sizeof cost));
        tap_at(a,right-88,bottom-19);
        VERIFY(a->panel==CLOSED&&a->tool==PASTE);
        cell_tap(a,40,-40);
        VERIFY(g->s.used==p->count&&!g->plans&&!g->s.job_count&&!state->shipments);
        for(int i=1;i<ITEM_COUNT;i++)VERIFY(!inventory(g,i));
        for(int i=0;i<p->count;i++){
            const ProcessSite *s=p->sites+i;
            Building *b=&g->s.buildings[i];
            VERIFY(b->kind==s->kind&&b->recipe==process_recipe(s)&&b->filter==s->filter);
            for(int j=0;j<STOCK;j++)VERIFY(!b->slots[j].id);
        }
    }
    puts("Handbook blueprints, research locks, paid construction and empty local equipment passed.");
    puts("All five production trials passed with mouse controls, physical crate deliveries, reload and restart.");
    return 0;
}
