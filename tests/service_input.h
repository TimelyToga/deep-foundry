static int service_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74,end=x+w-44,bottom=y+h-119;
    VERIFY(scene(a,"probefuel"));a->paused=true;render(a,0);
    int i=a->selected;
    FuelSite q;
    VERIFY(a->tab==8&&g->stranded&&fuel_site(g,i,&q)&&q.cargo==3);
    tap(a,SDL_SCANCODE_ESCAPE);render(a,0);
    VERIFY(a->panel==DISPATCHER&&a->tab==3);
    int routes=min_i(126,(end-x-778)/2);
    tap_at(a,x+554+routes+28,y+15);render(a,0);
    VERIFY(a->panel==DISPATCHER&&a->tab==8&&a->selected==i);
    tap_at(a,end-114,bottom-126);
    Building *b=&g->s.buildings[i];
    VERIFY(b->tender==TENDER_ON&&!inventory(g,P_DRONE));
    tap_at(a,end-114,bottom-126);VERIFY(b->tender==TENDER_OFF);
    tap_at(a,end-114,bottom-126);VERIFY(b->tender==TENDER_ON);
    simulate(a,62);VERIFY(b->service_time==2&&inventory(g,M_OIL)==64);
    simulate(a,90);
    VERIFY(!g->stranded&&inventory(g,M_TI_ORE)==3&&inventory(g,M_OIL)==32);
    VERIFY(inventory(g,P_BATTERY)==4&&g->s.p.reserve_packs==2);
    tap_at(a,x+(w-44)*34/100+80,bottom-194);
    VERIFY(a->panel==STATION&&a->selected==q.generator);
    puts("Installed, paused and resumed fuel service. Opened the generator after the last three ore arrived.");
    return 0;
}
