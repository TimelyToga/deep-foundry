// Use the native input path, including physical strokes, typed search,
// a single simulation tick, a save swap and undo/redo across chunk edges.
static int stencil_input(App *a){
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74;
    int end=x+w-44,bottom=y+h-119,controls=x+(w-44)*44/100+26;
    Game *g=a->g;
    World *world=&g->w;
    new_game(a,2177,true,EMPTY,-1);
    Point p={-64,-64};
    focus_camera(a,p.x,p.y);
    Cell v=circuit_cell(M_COPY,LOOM_PAIR,1);
    put(world,p.x,p.y,v);
    render(a,0);a->in.mx=sx(a,p.x);a->in.my=sy(a,p.y);
    tap(a,SDL_SCANCODE_F);
    VERIFY(a->panel==STENCIL&&a->stencil.center.x==p.x);
    render(a,0.1);VERIFY(!world->tick&&!a->paused);
    tap(a,SDL_SCANCODE_3);
    VERIFY(a->stencil.slot==2);
    tap_at(a,x+60,y+12);
    VERIFY(a->editing);
    SDL_Event e={.type=SDL_TEXTINPUT};
    snprintf(e.text.text,sizeof e.text.text,"red clay");
    begin_input(a);handle_input(a,&e);frame(a,0);
    tap_at(a,x+26,y+101);
    VERIFY(!a->editing&&a->stencil.samples[2].id==M_CLAY);
    tap_at(a,end-85,y+151);
    VERIFY(a->stencil.samples[2].t==mat[M_CLAY].temp+100);
    tap_at(a,controls+150,bottom-19);
    VERIFY(a->panel==CLOSED&&world->tick==1&&a->paused);
    VERIFY(matter(world,-56,-64)==M_STASIS&&matter(world,-57,-63)==M_CLAY);
    VERIFY(read_cell(world,-64,-64).age==1&&matter(world,-64,-65)==M_CLAY&&
           read_cell(world,-64,-65).t==mat[M_CLAY].temp+100&&matter(world,-64,-63)==M_LUMEN);
    modified(a,SDL_SCANCODE_Z,KMOD_GUI);
    VERIFY(!read_cell(world,-64,-64).age&&!matter(world,-64,-65)&&!matter(world,-64,-63));
    VERIFY(!matter(world,-56,-64)&&!matter(world,-57,-63));
    modified(a,SDL_SCANCODE_Y,KMOD_CTRL);
    VERIFY(read_cell(world,-64,-64).age==1&&matter(world,-64,-65)==M_CLAY);
    VERIFY(save_slot(a,4)&&load_slot(a,4));
    VERIFY(matter(world,-57,-63)==M_CLAY&&read_cell(world,-64,-64).age==1);

    // A sorter uses existing time ice, even if it is off the default socket.
    new_game(a,2177,true,EMPTY,36);a->paused=true;render(a,0);
    a->in.mx=sx(a,-3);a->in.my=sy(a,-9);
    modified(a,SDL_SCANCODE_F,KMOD_SHIFT);
    VERIFY(a->panel==STENCIL&&a->stencil.samples[0].t==300);
    tap_at(a,end-85,y+151);tap_at(a,end-61,bottom-22);
    VERIFY(a->panel==CLOSED&&read_cell(world,8,-9).t==400);
    VERIFY(matter(world,9,-10)!=M_STASIS&&matter(world,11,-12)==M_STASIS);
    modified(a,SDL_SCANCODE_Z,KMOD_GUI);VERIFY(read_cell(world,8,-9).t==300);
    // Expedition racks require both items and never bypass the ore receipt.
    new_game(a,2177,false,EMPTY,-1);a->paused=true;
    v=circuit_cell(M_PUMP,PUMP_SORT,1);
    put(world,42,-10,v);gain(g,M_CU_ORE,1);
    focus_camera(a,42,-10);render(a,0);
    a->in.mx=sx(a,42);a->in.my=sy(a,-10);
    tap(a,SDL_SCANCODE_F);
    VERIFY(a->panel==STENCIL);
    a->stencil.samples[0]=cell(M_CU_ORE);
    tap_at(a,end-61,bottom-22);
    VERIFY(a->panel==STENCIL&&inventory(g,M_CU_ORE)==1&&!matter(world,43,-17));
    gain(g,M_STASIS,1);
    put(world,42,-18,cell(M_FRAME));
    tap_at(a,end-61,bottom-22);
    VERIFY(a->panel==STENCIL&&inventory(g,M_STASIS)==1&&!matter(world,43,-17));
    put(world,42,-18,cell(M_AIR));tap_at(a,end-61,bottom-22);
    VERIFY(a->panel==CLOSED&&!inventory(g,M_CU_ORE)&&!inventory(g,M_STASIS));
    VERIFY(matter(world,42,-18)==M_STASIS&&read_cell(world,43,-17).age==REDEPOSITED_ORE);
    // Unlike spray(), the sandbox brush replaces occupied cells. A tap at
    // C must leave the other three samples and the time ice unharmed.
    new_game(a,2177,true,EMPTY,38);simulate(a,76);render(a,0);
    VERIFY(a->radius==0&&a->material==M_LUMEN);
    cell_tap(a,1,-61);simulate(a,320);
    VERIFY(read_cell(world,0,-54).age>=16&&matter(world,0,-62)==M_STASIS);
    VERIFY(matter(world,-1,-61)==M_DUSK&&matter(world,2,-61)==M_PHOTON_GEL);

    // The same physical example costs a finite bill outside the laboratory.
    int example=x+bound((w-44)/4,225,264)+bound((w-44)/5,180,214)+85;
    for(int lab=0;lab<2;lab++){
        new_game(a,2177,lab,EMPTY,-1);
        focus_camera(a,0,0);tap(a,SDL_SCANCODE_P);
        v=circuit_cell(M_PUMP,PUMP_SORT,1);
        choose_circuit(a,M_PUMP);
        a->paint_mode[M_PUMP]=PUMP_SORT;a->paint_turn[M_PUMP]=1;
        tap_at(a,example,bottom-22);
        VERIFY(a->panel==CLOSED&&a->tool==PASTE&&a->kit.id==M_PUMP);
        tap(a,SDL_SCANCODE_R);
        if(!lab){
            CircuitPart parts[CIRCUIT_KIT];
            int n=circuit_kit(v,false,parts);
            for(int i=0;i<n;i++)if(parts[i].id&&parts[i].id!=M_STASIS)gain(g,parts[i].id,1);
            cell_tap(a,0,0);
            VERIFY(!matter(world,0,0)&&inventory(g,M_SAND)==2);
            gain(g,M_STASIS,1);
        }
        cell_tap(a,0,0);
        VERIFY(circuit_facing(read_cell(world,0,0))==1&&matter(world,8,0)==M_STASIS);
        if(lab){
            modified(a,SDL_SCANCODE_Z,KMOD_GUI);
            VERIFY(!matter(world,0,0)&&!matter(world,8,0));
            modified(a,SDL_SCANCODE_Y,KMOD_CTRL);
        }else VERIFY(!inventory(g,M_PUMP)&&!inventory(g,M_SAND)&&!inventory(g,M_STASIS));
        simulate(a,17);
        VERIFY(read_cell(world,0,0).age==1&&matter(world,0,1)==M_SAND);
    }
    new_game(a,2177,false,EMPTY,-1);focus_camera(a,0,0);tap(a,SDL_SCANCODE_P);
    gain(g,M_WIRE,3);select_tool(a,PAINT,M_WIRE);
    for(int i=0;i<3;i++)cell_tap(a,i,0);
    VERIFY(!inventory(g,M_WIRE)&&!world->tick&&matter(world,2,0)==M_WIRE);
    new_game(a,2177,true,EMPTY,20);
    push_page(a,EXPERIMENTS);tap(a,SDL_SCANCODE_TAB);
    tap(a,SDL_SCANCODE_UP);tap(a,SDL_SCANCODE_RIGHT);tap(a,SDL_SCANCODE_RETURN);
    VERIFY(a->page==RUNNING&&a->lab==39&&save_slot(a,4)&&load_slot(a,4)&&a->lab==39);
    restart_lab(a);VERIFY(a->lab==39&&g->w.tick==0);
    puts("Sample search, rotated pulse, undo, paid field rack and forty laboratory slots passed.");
    return 0;
}
