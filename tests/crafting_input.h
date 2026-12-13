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

    // Selecting an alternative must preserve the exact route. Craft chooses
    // an eligible machine, leaves its local recipe alone and reuses it only
    // when the first order releases the reservation.
    g->s.p.tech[T_POTTERY]=true;gain(g,M_CLAY,16);gain(g,M_COAL,5);
    Building *kiln=example_machine(g,B_KILN,32);VERIFY(kiln&&station_online(g,kiln));
    int station=(int)(kiln-g->s.buildings),program=kiln->recipe;
    tap_at(a,x+37,y+63);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"Fired brick");tap(a,SDL_SCANCODE_RETURN);
    int ri=a->recipe;
    VERIFY(recipes[ri].out.id==M_BRICK&&recipes[ri].machine==B_KILN);
    tap_at(a,right-76,y+89);
    VERIFY(a->modal==CRAFT_COMPARE&&!g->s.job_count);
    craft_proof(a,"compare");
    tap_at(a,split+124,y+215);
    VERIFY(a->recipe!=ri&&!recipes[a->recipe].machine&&!a->modal);
    tap_at(a,right-96,y+116);
    VERIFY(a->recipe==ri);
    tap_at(a,right-41,y+116);
    VERIFY(a->recipe!=ri&&!recipes[a->recipe].machine&&recipes[a->recipe].out.id==M_BRICK);
    tap_at(a,right-96,y+116);
    VERIFY(a->recipe==ri&&!g->s.job_count);
    int clay=inventory(g,M_CLAY),coal=inventory(g,M_COAL);
    kiln->disabled=true;
    shift_order(a,card_x,card_y);
    VERIFY(!g->s.job_count&&inventory(g,M_CLAY)==clay&&a->recipe==ri);
    kiln->disabled=false;
    shift_order(a,card_x,card_y);shift_order(a,card_x,card_y);
    VERIFY(g->s.job_count==2&&g->s.jobs[0].station==station&&g->s.jobs[1].station==-1);
    VERIFY(kiln->recipe==program&&inventory(g,M_CLAY)==clay-10&&inventory(g,M_COAL)==coal-2);
    tap_at(a,split-45,y+64);
    VERIFY(a->tab==4&&a->recipe==ri&&!*a->search);
    craft_proof(a,"queue");
    tap_at(a,split+90,y+113);
    VERIFY(a->panel==STATION&&a->selected==station&&kiln->recipe==program);
    craft_proof(a,"reserved");
    tap_at(a,(x+right)/2+36,y+18);
    VERIFY(a->panel==FABRICATE&&a->tab==4&&a->recipe==ri);
    simulate(a,recipes[ri].ticks+3);
    VERIFY(g->s.job_count==1&&g->s.jobs[0].station==station&&inventory(g,M_BRICK)==10);
    simulate(a,recipes[ri].ticks+3);
    VERIFY(!g->s.job_count&&inventory(g,M_BRICK)==20&&kiln->recipe==program);

    // A quick click must never synthesize missing ingredients. A reviewed
    // chain must be re-approved if its material bill changes before purchase.
    gain(g,M_SAND,18);
    int vial=recipe_for(g,P_GLASS,false);
    VERIFY(vial>=0&&!craftable(g,vial)&&can_plan(g,vial,4));
    pick_recipe(a,vial);render(a,0);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"Glass vial");
    VERIFY(a->recipe==vial);
    shift_order(a,card_x,card_y);
    VERIFY(!g->s.job_count&&!a->modal&&inventory(g,M_WOOD)==wood);
    workshop_action(a);
    VERIFY(a->modal&&!g->s.job_count&&inventory(g,M_WOOD)==wood);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(!a->modal&&a->panel==FABRICATE);
    workshop_action(a);VERIFY(a->modal);
    gain(g,M_CHAR,1);
    tap_at(a,right-100,bottom-35);
    VERIFY(a->modal&&!g->s.job_count&&inventory(g,M_CHAR)==1);
    tap_at(a,right-100,bottom-35);
    VERIFY(!a->modal&&g->s.job_count==1&&g->s.jobs[0].count==2&&!inventory(g,M_CHAR));
    simulate(a,180);VERIFY(!g->s.job_count&&inventory(g,P_GLASS)==4);

    // Backspace edits the current filter. After leaving the text field it
    // restores a parent recipe and the original batch count.
    a->qty=3;
    tap_at(a,split+115,y+185);
    VERIFY(a->panel==FABRICATE&&a->recipe!=vial);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"glass");tap(a,SDL_SCANCODE_BACKSPACE);
    VERIFY(a->editing&&!strcmp(a->search,"glas")&&a->recipe!=vial);
    tap(a,SDL_SCANCODE_ESCAPE);tap(a,SDL_SCANCODE_BACKSPACE);
    VERIFY(a->panel==FABRICATE&&a->qty==3&&a->recipe==vial&&!strcmp(a->search,"Glass vial"));
    tap(a,SDL_SCANCODE_E);tap(a,SDL_SCANCODE_SLASH);stock_text(a,"sand");
    VERIFY(a->panel==PACK&&a->editing&&a->tab==3&&!strcmp(a->search,"sand"));
    tap(a,SDL_SCANCODE_ESCAPE);tap(a,SDL_SCANCODE_B);modified(a,SDL_SCANCODE_F,KMOD_GUI);
    stock_text(a,"Clay kiln");VERIFY(a->panel==CONSTRUCT&&a->editing&&a->detail==B_KILN);
    tap(a,SDL_SCANCODE_ESCAPE);tap(a,SDL_SCANCODE_G);tap(a,SDL_SCANCODE_SLASH);
    VERIFY(a->panel==GUIDE&&!a->editing);
    modified(a,SDL_SCANCODE_F,KMOD_CTRL);VERIFY(!a->editing);
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->panel==CLOSED);

    // Use the very same kiln by hand. Pick a recipe, load its inputs,
    // wait for local processing and collect the actual output stack.
    gain(g,M_CLAY,10);
    pick_recipe(a,ri);render(a,0);
    tap_at(a,split+80,y+102);
    VERIFY(a->panel==STATION&&a->selected==station&&kiln->recipe==program);
    VERIFY(!strcmp(a->search,name_of(M_BRICK))&&!g->s.job_count);
    craft_proof(a,"local");
    tap_at(a,right-181,y+174);
    VERIFY(kiln->recipe==ri&&station_shortfall(kiln,M_CLAY)==5&&station_shortfall(kiln,M_COAL)==1);
    int line=(x+right)/2+8;
    tap_at(a,line+87+(right-line-87)*3/8,y+17);
    VERIFY(a->tab==1&&!*a->search);
    tap_at(a,right-35,y+112);
    VERIFY(a->sub==4);
    craft_proof(a,"load");
    int before=inventory(g,M_BRICK);
    clay=inventory(g,M_CLAY);coal=inventory(g,M_COAL);
    tap_at(a,line+89,y+169);tap_at(a,line+89,y+169);
    tap_at(a,right-97,y+169);
    VERIFY(!station_shortfall(kiln,M_CLAY)&&!station_shortfall(kiln,M_COAL));
    VERIFY(inventory(g,M_CLAY)==clay-5&&inventory(g,M_COAL)==coal-1&&!g->s.job_count);
    craft_proof(a,"loaded");
    simulate(a,recipes[ri].ticks+4);render(a,0);
    VERIFY(inventory(g,M_BRICK)==before&&stock_count(kiln,M_BRICK)==10&&!g->s.job_count);
    craft_proof(a,"local-output");
    tap_at(a,x+86,bottom-32);
    VERIFY(inventory(g,M_BRICK)==before+10&&!stock_count(kiln,M_BRICK));

    // A Guide link to the physical machine suggests a recipe without
    // changing its program, taking supplies or reserving a machine.
    new_game(a,2177,false,PLANET,-1);a->paused=true;
    g->s.p.tech[T_POTTERY]=true;
    kiln=example_machine(g,B_KILN,32);VERIFY(kiln);
    gain(g,M_SAND,10);int stored=inventory(g,M_SAND);
    tap(a,SDL_SCANCODE_G);
    int head=h-119<525?45:53,body=h-129-head;
    int sy=y+head+20+bound(body*31/100,128,178)+bound(body*39/100,154,222)-24;
    tap_at(a,x+(split-x)*3/4,sy);
    VERIFY(a->panel==STATION&&a->guided==vial+1&&!strcmp(a->search,name_of(P_GLASS)));
    VERIFY(kiln->recipe==-1&&!g->s.job_count&&inventory(g,M_SAND)==stored);
    tap(a,SDL_SCANCODE_G);tap(a,SDL_SCANCODE_C);
    VERIFY(a->panel==FABRICATE&&a->recipe==vial&&a->guided&&!g->s.job_count);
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
    printf("Search, exact quick orders, alternative recipes, busy kilns, paid chain review and queue refunds passed.\n");
    return 0;
}
