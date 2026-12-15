#pragma once

static int flow_view_input(App *a){
    int w=bound(a->screen.w-92,984,1184)-44,h=bound(a->screen.h-80,616,812)-119;
    int x=(a->screen.w-w)/2,y=(a->screen.h-h-119)/2+74,right=x+w,bottom=y+h;
    int left=x+w*27/100+19,button_width=(right-left+6)/5;
    drone_scene(a,"working");a->paused=true;
    Game *g=a->g;Progress *p=&g->s.p;
    for(int j=0;j<3;j++){
        Stack part=machines[B_ASSEMBLER].cost[j];
        if(part.id)gain(g,part.id,part.n);
    }
    rect_cells(&g->w,128,-16,TILE,TILE,M_AIR);
    VERIFY(place(g,B_ASSEMBLER,128,-16,0,false));
    VERIFY(!station_set(g,building_at(g,128,-16),STATION_DISPATCH,false));
    int ri=recipe_for(g,P_BATTERY,false);
    VERIFY(ri>=0);
    for(int i=0;i<4;i++){
        Stack s=recipes[ri].in[i];
        if(s.id)gain(g,s.id,s.n*10);
    }
    p->reserve_packs=3;
    VERIFY(!order_set(g,ri,60));
    // Align the last tick with Fleet's first sample, one tick into the scene.
    simulate(a,218);
    int previous=inventory(g,P_BATTERY);
    simulate(a,300);
    int current=inventory(g,P_BATTERY);
    VERIFY(g->shipping_packs&&g->drone_packs&&p->made[P_BATTERY]&&current>previous);
    tap(a,SDL_SCANCODE_N);
    tap_at(a,x+(w-290)*7/12,y+96);
    VERIFY(a->panel==FLEET&&a->tab==3);
    tap_at(a,right-160,y+96);stock_text(a,"cell pack");
    tap_at(a,x+110,y+208);
    VERIFY(a->tab==5);
    tap_at(a,right-15,y+96);
    render(a,0);
    a->in.mx=left+12;a->in.my=bottom-141;render(a,0);
    char expected[96];
    snprintf(expected,sizeof expected,"%d to %d in 10 s",previous,current);
    VERIFY(strstr(a->hint,expected));
    a->in.my=bottom-82;render(a,0);
    snprintf(expected,sizeof expected,"Drones spent %" PRIu64 " on mining and route changes. Shipping cost %" PRIu64 ".",
             g->drone_packs,g->shipping_packs);
    VERIFY(strstr(a->hint,expected));
    tap_at(a,left+button_width*3/2,bottom-20);
    VERIFY(a->panel==PACK&&a->detail==P_BATTERY&&a->sub==1);
    tap(a,SDL_SCANCODE_N);
    tap_at(a,x+(w-290)*11/12,y+96);
    tap_at(a,right-62,bottom-20);
    VERIFY(a->panel==DISPATCHER&&a->recipe==ri&&a->qty==60);
    // Cross the one-minute history boundary. Place a real buffer bank to
    // spend three cell packs, then locate the pinned product via Falling.
    simulate(a,1290);
    for(int j=0;j<3;j++){
        Stack part=machines[B_BATTERY].cost[j];
        if(part.id&&part.id!=P_BATTERY)gain(g,part.id,part.n);
    }
    rect_cells(&g->w,144,-16,TILE,TILE,M_AIR);
    VERIFY(place(g,B_BATTERY,144,-16,0,false));
    simulate(a,30);
    tap(a,SDL_SCANCODE_N);tap_at(a,x+(w-290)*11/12,y+96);
    tap_at(a,x+70,y+210); // Pin a different product first.
    tap_at(a,x+w*27/200,y+140);
    VERIFY(a->panel==FLEET&&a->tab==5&&a->filter==1);
    tap_at(a,x+70,y+210);
    a->in.mx=left+12;a->in.my=bottom-82;render(a,0);
    VERIFY(strstr(a->hint,"Shipping cost 0.")); // The first fee aged out.
    tap_at(a,left+button_width*5/2,bottom-20);
    VERIFY(a->panel==FABRICATE&&a->recipe==ri);
    puts("Fleet product history, mining and shipping fees, falling stock, recipes and dispatch target passed.");
    return 0;
}
