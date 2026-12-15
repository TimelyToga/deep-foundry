#pragma once

static void craft_proof(App *a,const char *label){
    const char *dir=getenv("TIMTECH_TRIAL_SHOTS");
    if(!dir||!*dir)return;
    char path[4096];
    snprintf(path,sizeof path,"%s/%dx%d-%s.png",dir,a->screen.w,a->screen.h,label);
    a->in.mx=a->in.my=1;render(a,0);
    if(!save_png(&a->screen,path))fprintf(stderr,"Could not write %s\n",path);
}

// Deliver the modifier, click and modifier release in one frame, as can
// happen at low frame rates. Holding the mouse must not repeat a purchase.
static void shift_order(App *a,int x,int y){
    SDL_Event shift={.key={.type=SDL_KEYDOWN,.keysym={.scancode=SDL_SCANCODE_LSHIFT,.mod=KMOD_SHIFT}}};
    SDL_Event button={.button={.type=SDL_MOUSEBUTTONDOWN,.button=SDL_BUTTON_LEFT,.x=x,.y=y}};
    begin_input(a);handle_input(a,&shift);handle_input(a,&button);
    send_key(a,SDL_SCANCODE_LSHIFT,false);frame(a,0);
    render(a,0);pointer(a,x,y,false);
}

static int crafting_input(App *a){
    Game *g=a->g;
    new_game(a,2177,false,PLANET,-1);a->paused=true;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74;
    int right=x+w-44,bottom=y+h-119,split=x+(w-44)*54/100;
    int card_x=x+78,card_y=y+145;
    int wood=inventory(g,M_WOOD),chips=recipe_for(g,M_SAWDUST,true);
    VERIFY(chips>=0&&recipes[chips].out.n==3);

    // A slash opens Craft and consumes its own SDL text event. Type-ahead
    // in the same frame is retained. A plain Enter can never submit an order.
    SDL_Event characters={.type=SDL_TEXTINPUT};
    snprintf(characters.text.text,sizeof characters.text.text,"/wood");
    begin_input(a);send_key(a,SDL_SCANCODE_SLASH,true);handle_input(a,&characters);
    send_key(a,SDL_SCANCODE_SLASH,false);frame(a,0);
    VERIFY(a->panel==FABRICATE&&a->editing&&!strcmp(a->search,"wood")&&a->recipe==chips);
    craft_proof(a,"find");
    tap(a,SDL_SCANCODE_RIGHT);VERIFY(a->recipe!=chips&&a->editing);
    tap(a,SDL_SCANCODE_LEFT);VERIFY(a->recipe==chips);
    tap(a,SDL_SCANCODE_RETURN);
    VERIFY(!a->editing&&!g->s.job_count&&inventory(g,M_WOOD)==wood);
    modified(a,SDL_SCANCODE_F,KMOD_GUI);VERIFY(a->editing&&a->search_selected);
    stock_text(a,"fired brick");VERIFY(!strcmp(a->search,"fired brick"));
    VERIFY(a->recipe>=0&&recipes[a->recipe].out.id==M_BRICK);
    shift_order(a,card_x,card_y);
    VERIFY(!a->editing&&a->panel==FABRICATE&&!g->s.job_count&&!g->s.p.research);
    modified(a,SDL_SCANCODE_F,KMOD_CTRL);stock_text(a,"clay");
    modified(a,SDL_SCANCODE_A,KMOD_GUI);tap(a,SDL_SCANCODE_BACKSPACE);
    VERIFY(a->editing&&!*a->search&&a->recipe==chips);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(!a->editing&&a->panel==FABRICATE);

    // Select another product. Quick craft on an unselected card must pay
    // only for the clicked product, even with a larger quantity in detail.
    tap_at(a,x+(split-x)*3/4,card_y);
    VERIFY(a->recipe!=chips&&!g->s.job_count);
    shift_order(a,card_x,card_y);
    VERIFY(g->s.job_count==1&&a->recipe==chips&&g->s.jobs[0].remaining==1);
    VERIFY(inventory(g,M_WOOD)==wood-1&&!inventory(g,M_SAWDUST));
    tap_at(a,right-50,bottom-110);
    VERIFY(a->qty==wood-1);
    shift_order(a,card_x,card_y);
    VERIFY(g->s.job_count==2&&g->s.jobs[1].remaining==1&&inventory(g,M_WOOD)==wood-2);
    modified(a,SDL_SCANCODE_RETURN,KMOD_SHIFT);
    VERIFY(g->s.job_count==3&&inventory(g,M_WOOD)==wood-3);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"fired brick");tap(a,SDL_SCANCODE_RETURN);
    int prior=a->recipe;
    tap_at(a,split-44,y+60);
    VERIFY(a->tab==4&&a->recipe==chips&&!*a->search);
    tap_at(a,x+35,y+20);
    VERIFY(a->tab==0&&a->recipe==prior&&!strcmp(a->search,"fired brick"));
    tap_at(a,split-44,y+60);
    for(int n=2;n>=0;n--){
        tap_at(a,split-37,y+122);
        VERIFY(g->s.job_count==n&&inventory(g,M_WOOD)==wood-n);
    }

    // Craft can display a machine method, never issue work to a machine.
    g->s.p.tech[T_POTTERY]=true;gain(g,M_CLAY,16);gain(g,M_COAL,5);
    Building *closest=example_machine(g,B_KILN,32),*kiln=example_machine(g,B_KILN,80);
    VERIFY(closest&&kiln&&station_online(g,kiln));
    int station=(int)(kiln-g->s.buildings),ri=recipe_for(g,M_BRICK,false);
    VERIFY(ri>=0&&recipes[ri].machine==B_KILN);
    pick_recipe(a,ri);render(a,0);
    tap_at(a,right-76,y+89);
    VERIFY(a->modal==CRAFT_COMPARE&&!g->s.job_count);
    craft_proof(a,"compare");
    shift_order(a,split+124,y+112);
    VERIFY(a->recipe==ri&&!a->modal&&!g->s.job_count);
    tap_at(a,right-41,y+116);
    VERIFY(a->recipe!=ri&&!recipes[a->recipe].machine&&recipes[a->recipe].out.id==M_BRICK);
    tap_at(a,right-96,y+116);
    VERIFY(a->recipe==ri&&!g->s.job_count);
    int clay=inventory(g,M_CLAY),coal=inventory(g,M_COAL);
    modified(a,SDL_SCANCODE_RETURN,KMOD_SHIFT);
    VERIFY(!g->s.job_count&&a->recipe==ri&&inventory(g,M_CLAY)==clay&&inventory(g,M_COAL)==coal);

    // A recipe link can suggest a station, but cannot select, reprogram,
    // reserve or load it. Backspace still restores parent and batch count.
    gain(g,M_SAND,18);gain(g,M_GLASS,6);
    int vial=recipe_for(g,P_GLASS,false);
    VERIFY(vial>=0&&recipes[vial].machine==B_KILN);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"Glass vial");tap(a,SDL_SCANCODE_RETURN);
    VERIFY(a->recipe==vial);
    shift_order(a,card_x,card_y);
    VERIFY(!g->s.job_count&&!a->modal&&inventory(g,M_GLASS)==6&&a->panel==FABRICATE);
    a->qty=3;
    tap_at(a,split+115,y+185);
    VERIFY(a->panel==FABRICATE&&a->recipe!=vial);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"glass");tap(a,SDL_SCANCODE_BACKSPACE);
    VERIFY(a->editing&&!strcmp(a->search,"glas")&&a->recipe!=vial);
    tap(a,SDL_SCANCODE_ESCAPE);tap(a,SDL_SCANCODE_BACKSPACE);
    VERIFY(a->panel==FABRICATE&&a->qty==3&&a->recipe==vial&&!strcmp(a->search,"Glass vial"));
    kiln->recipe=ri;
    workshop_action(a);
    VERIFY(a->panel==CLOSED&&a->find_site==(int)(closest-g->s.buildings)+1);
    VERIFY(!g->s.job_count&&kiln->recipe==ri&&closest->recipe==-1&&inventory(g,M_GLASS)==6);
    craft_proof(a,"locator");
    cell_tap(a,kiln->x+8,kiln->y+8);
    VERIFY(a->panel==STATION&&a->selected==station&&kiln->recipe==ri&&!a->find_site);
    VERIFY(a->station_hint==vial+1&&a->qty==3&&!strcmp(a->search,name_of(P_GLASS)));
    craft_proof(a,"local");
    tap_at(a,right-91,bottom-54);
    VERIFY(kiln->recipe==ri&&inventory(g,M_CLAY)==clay&&inventory(g,M_COAL)==coal);
    tap_at(a,right-181,y+174);
    VERIFY(kiln->recipe==vial&&station_shortfall(kiln,M_GLASS)==2&&a->qty==3);
    craft_proof(a,"load");
    tap_at(a,right-91,bottom-54);
    tap_at(a,right-91,bottom-54);
    VERIFY(!g->s.job_count&&!inventory(g,M_GLASS)&&stock_count(kiln,M_GLASS)==6);
    VERIFY(!stock_count(closest,M_GLASS)&&closest->recipe==-1);
    craft_proof(a,"loaded");
    simulate(a,recipes[vial].ticks*3+6);render(a,0);
    VERIFY(!inventory(g,P_GLASS)&&stock_count(kiln,P_GLASS)==12&&!g->s.job_count);
    craft_proof(a,"local-output");
    tap_at(a,x+86,bottom-32);
    VERIFY(inventory(g,P_GLASS)==12&&!stock_count(kiln,P_GLASS)&&kiln->recipe==vial);
    // At the machine only, quick load appends one batch and keeps any
    // paid work intact. A failed click must not reset a different program.
    shift_order(a,right-181,y+174);
    VERIFY(kiln->recipe==vial && !stock_count(kiln,M_GLASS) && !g->s.job_count);
    gain(g,M_GLASS,4);
    shift_order(a,right-181,y+174);
    VERIFY(stock_count(kiln,M_GLASS)==2&&inventory(g,M_GLASS)==2);
    shift_order(a,right-181,y+174);
    VERIFY(stock_count(kiln,M_GLASS)==4&&!inventory(g,M_GLASS)&&!g->s.job_count);
    simulate(a,4);
    VERIFY(kiln->progress>0&&station_set(g,kiln,ri,true)&&kiln->recipe==vial);
    simulate(a,recipes[vial].ticks*2);
    VERIFY(stock_count(kiln,P_GLASS)==8&&inventory(g,P_GLASS)==12&&!stock_count(closest,P_GLASS));
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==CLOSED&&station_ready(kiln));
    shift_order(a,sx(a,kiln->x+8),sy(a,kiln->y+8));
    VERIFY(a->panel==CLOSED&&inventory(g,P_GLASS)==20&&!station_ready(kiln));
    // A link opts in a single site. Choosing its product opens a target
    // review. It cannot authorize a purchase or silently link another kiln.
    g->s.p.tech[T_LOGISTICS]=true;g->s.p.tier=1;
    cell_tap(a,kiln->x+8,kiln->y+8);
    VERIFY(a->panel==STATION);
    tap_at(a,a->screen.w/2+187,y+113);
    VERIFY(accepts_orders(kiln)&&!accepts_orders(closest));
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"Glass vial");tap(a,SDL_SCANCODE_RETURN);
    tap_at(a,right-181,y+174);
    VERIFY(a->panel==DISPATCHER&&a->recipe==vial&&a->qty==24);
    VERIFY(accepts_orders(kiln)&&!g->s.p.order_count&&!g->s.job_count&&!g->s.p.shipments);
    // A one-time target can be chosen and inspected before authorizing it.
    int behavior=right-(w-44-40)/2+60;
    tap_at(a,behavior,y+171);
    VERIFY(a->stock_once&&!g->s.p.order_count);
    tap_at(a,right-55,y+134);
    VERIFY(a->panel==SUPPLIES&&!g->s.p.order_count);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==DISPATCHER&&a->stock_once&&a->qty==24&&!g->s.p.order_count);
    craft_proof(a,"once");
    tap_at(a,right-100,bottom-20);
    VERIFY(g->s.p.order_count==1&&g->s.p.mine_rules[0].once&&g->s.p.orders[0].target==24);
    VERIFY(!g->s.job_count&&!g->s.p.shipments&&accepts_orders(kiln)&&!accepts_orders(closest));
    tap(a,SDL_SCANCODE_E);tap(a,SDL_SCANCODE_SLASH);stock_text(a,"sand");
    VERIFY(a->panel==PACK&&a->editing&&a->tab==3&&!strcmp(a->search,"sand"));
    tap(a,SDL_SCANCODE_ESCAPE);tap(a,SDL_SCANCODE_B);modified(a,SDL_SCANCODE_F,KMOD_GUI);
    stock_text(a,"Clay kiln");VERIFY(a->panel==CONSTRUCT&&a->editing&&a->detail==B_KILN);
    tap(a,SDL_SCANCODE_ESCAPE);
    // Rebinding / must leave that key usable and keep Cmd+F available.
    tap(a,SDL_SCANCODE_ESCAPE);
    int build_key=0;
    while(build_key<settings_key_count()&&strcmp(action_name(build_key),"Build"))build_key++;
    VERIFY(build_key<settings_key_count());
    SDL_Scancode old=a->prefs.keys[build_key];
    a->prefs.keys[build_key]=SDL_SCANCODE_SLASH;
    tap(a,SDL_SCANCODE_SLASH);VERIFY(a->panel==CONSTRUCT&&!a->editing);
    SDL_Event find={.key={.type=SDL_KEYDOWN,.keysym={.scancode=SDL_SCANCODE_F,.mod=KMOD_GUI}}};
    begin_input(a);handle_input(a,&find);send_key(a,SDL_SCANCODE_F,false);frame(a,0);
    VERIFY(a->panel==CONSTRUCT&&a->editing);
    a->prefs.keys[build_key]=old;
    printf("Local recipe, exact batch loading and manual output collection passed.\n");
    printf("Search, exact quick orders, alternative recipes, two-kiln selection and queue refunds passed.\n");
    return 0;
}
