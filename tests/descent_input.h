#pragma once

static int descent_input(App *a){
    Game *g=a->g;
    Progress *p=&g->s.p;
    int w=bound(a->screen.w-92,984,1184)-44,h=bound(a->screen.h-80,616,812)-119;
    int x=(a->screen.w-w)/2,y=(a->screen.h-h-119)/2+74,right=x+w;
    int chapter=(h<525?45:53)+10,body=h-chapter;
    int entry=y+chapter+bound(body*31/100,128,178)+bound(body*39/100,154,222)+30;
    int middle=h-bound(h/5,105,122)-56,bottom=y+46+middle;
    int go=bottom-bound(middle/4,84,114)-40;
    int left=x+w*37/100+12,lights=left+90,jets=right-90;
    VERIFY(scene(a,"descent"));a->paused=true;
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==GUIDE&&!a->sub);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==CLOSED);
    tap(a,SDL_SCANCODE_G);
    tap_at(a,x+w*54/100-40,entry);
    VERIFY(a->panel==GUIDE&&a->sub==8&&!g->rubble_trip);
    int wood=inventory(g,M_WOOD);
    tap_at(a,lights,go);
    VERIFY(a->panel==RESEARCH&&a->detail==T_POTTERY&&!p->research&&inventory(g,M_WOOD)==wood);
    VERIFY(scene(a,"descent"));a->paused=true;
    tap_at(a,jets,go);
    VERIFY(a->panel==RESEARCH&&a->detail==T_CAST&&!p->research);
    VERIFY(scene(a,"descent"));a->paused=true;
    tap_at(a,right-80,bottom-45);
    VERIFY(a->panel==CONSTRUCT&&a->detail==B_CRATE&&!g->placed[B_CRATE]&&inventory(g,M_WOOD)==wood);

    VERIFY(scene(a,"descentready"));a->paused=true;
    wood=inventory(g,M_WOOD);
    int sand=inventory(g,M_SAND),tubes=inventory(g,P_TUBE),wire=inventory(g,P_WIRE);
    tap_at(a,lights,go);
    VERIFY(a->panel==RESEARCH&&a->detail==T_HARVEST&&!p->research&&inventory(g,M_WOOD)==wood);
    workshop_action(a);
    VERIFY(p->research==T_HARVEST&&!unlocked(g,T_HARVEST));
    VERIFY(inventory(g,M_WOOD)==wood-3&&inventory(g,M_SAND)==sand-4);
    workshop_action(a);
    VERIFY(inventory(g,M_WOOD)==wood-3&&inventory(g,M_SAND)==sand-4);
    simulate(a,research_cost(g,T_HARVEST));
    VERIFY(unlocked(g,T_HARVEST)&&!p->research);
    tap(a,SDL_SCANCODE_G);
    tap_at(a,x+w*54/100-40,entry);
    tap_at(a,jets,go);
    VERIFY(a->panel==RESEARCH&&a->detail==T_JETS&&!p->research&&inventory(g,P_TUBE)==tubes);
    workshop_action(a);
    VERIFY(p->research==T_JETS&&inventory(g,P_TUBE)==tubes-2&&inventory(g,P_WIRE)==wire-3);
    simulate(a,research_cost(g,T_JETS));
    VERIFY(unlocked(g,T_JETS)&&!p->research);

    VERIFY(scene(a,"descentbuilt"));a->paused=true;
    int stone=inventory(g,M_STONE);
    VERIFY(g->rubble_trip&&stone==storage_capacity(g,M_STONE));
    p->discard_excess[M_SOIL]=true;
    tap_at(a,right-100,y+h-50);
    VERIFY(!g->rubble_trip&&p->discard_excess[M_SOIL]);
    tap_at(a,right-100,y+h-50);
    VERIFY(g->rubble_trip&&!p->discard_excess[M_STONE]&&inventory(g,M_STONE)==stone);
    tap_at(a,right-80,y+20);
    VERIFY(a->panel==GUIDE&&!a->sub&&g->rubble_trip);
    puts("Field kit entry, study costs, crate link and one-descent controls passed.");
    return 0;
}
