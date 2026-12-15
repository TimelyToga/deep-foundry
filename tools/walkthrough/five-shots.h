// Cue positions are in seconds on the score sampler timeline.
static void opening_shot(App *a){
    Game *g=a->g;
    if(on(0)){
        new_game(a,2177,false,PLANET,-1);
        park(a);a->cam.zoom=4;
    }
    a->in.down[SDL_SCANCODE_A]=within(.19,2.46);
    if(within(2.45,3.15))aim_at(a,-107,12);
    if(on(2.66))mouse_button(a,true);
    if(on(2.87))mouse_button(a,false);
    if(on(3.17))park(a);
    if(on(3.3)){EXPECT(inventory(g,M_CLAY)>=14);press_key(a,SDL_SCANCODE_T);}
    if(on(4.95)){EXPECT(a->detail==T_POTTERY);press_at(a,1144,594,false);}
    if(on(5.25))park(a);
    if(on(5.6)){EXPECT(g->s.p.research==T_POTTERY);press_key(a,SDL_SCANCODE_ESCAPE);}
    a->in.down[SDL_SCANCODE_D]=within(5.67,8.20);
    if(within(8.18,8.73))aim_at(a,149,4);
    if(on(8.37))mouse_button(a,true);
    if(on(8.51))mouse_button(a,false);
    if(on(8.78))park(a);
    if(on(8.8)){
        EXPECT(inventory(g,M_WATER)>0&&unlocked(g,T_POTTERY));
        press_key(a,SDL_SCANCODE_G);
    }
    if(on(11.1)){EXPECT(a->panel==GUIDE&&!g->s.job_count);press_key(a,SDL_SCANCODE_C);}
    if(on(11.49))press_at(a,581,176,false);
    if(on(11.63))park(a);
    type_query(a,11.88,"fired brick");
    if(on(13.52)||on(14.06)){
        EXPECT(a->tab==3&&a->recipe>=0&&recipes[a->recipe].out.id==M_BRICK);
        press_at(a,279,264,true);
    }
    if(on(14.27))park(a);
    if(on(15.7)){
        EXPECT(inventory(g,M_BRICK)>=4);
        press_key(a,SDL_SCANCODE_B);
    }
    type_query(a,15.96,"clay kiln");
    if(on(17.68)){
        EXPECT(inventory(g,M_BRICK)==8&&!g->s.job_count);
        EXPECT(a->panel==CONSTRUCT&&a->detail==B_KILN);
        press_at(a,1108,597,false);
    }
    if(within(17.82,19.26))aim_at(a,72,-8);
    if(on(18.87))click_cell(a,72,-8);
    if(on(19.36)){EXPECT(g->placed[B_KILN]&&!g->plans);press_key(a,SDL_SCANCODE_ESCAPE);park(a);}
    if(on(20.29))click_cell(a,72,-8);
    if(on(20.55))park(a);
    if(on(21.99)){EXPECT(a->panel==STATION);press_at(a,1012,347,true);}
    if(on(22.17))park(a);
    if(on(24.60)){
        EXPECT(stock_count(first_machine(g,B_KILN),M_CHAR)==6&&!inventory(g,M_CHAR));
        press_at(a,240,600,false);
    }
    if(on(24.90))park(a);
    if(on(25.68)){EXPECT(inventory(g,M_CHAR)==6&&!g->s.job_count);press_key(a,SDL_SCANCODE_ESCAPE);}
}

static void steam_demo(App *a){
    Game *g=a->g;
    if(on(33)){
        a->in=(Input){0};click_id=-100;
        new_game(a,2177,false,PLANET,-1);
        Progress *p=&g->s.p;
        memset(p->tech,1,T_LOGISTICS+1);p->tier=1;
        a->seen_stage=1;a->cam.zoom=5;
        gain(g,M_WATER,24);gain(g,M_STEAM,4);
        // Prebuilt steam-age example. The order pays the normal fee and
        // can only start after its own link, recipe and confirmation.
        for(int k=B_BELT;k<B_COUNT;k++)for(int j=0;j<3;j++){
            const Stack s=machines[k].cost[j];
            if(s.id&&(k==B_KILN||k==B_ASSEMBLER||k==B_CRATE||k==B_BOILER))gain(g,s.id,s.n);
        }
        EXPECT(place(g,B_KILN,48,-16,0,false));
        EXPECT(place(g,B_CRATE,96,-16,0,false));
        EXPECT(place(g,B_ASSEMBLER,64,-16,0,false));
        EXPECT(place(g,B_BOILER,80,-16,0,false));
        park(a);
    }
    if(on(33.83))click_cell(a,56,-8);
    if(on(34.04))park(a);
    if(on(34.95)){
        EXPECT(a->panel==STATION&&!g->s.job_count);
        press_at(a,912,232,false);
    }
    if(on(35.10))park(a);
    if(on(36.15)){
        EXPECT(accepts_orders(first_machine(g,B_KILN)));
        press_at(a,994,347,false);
    }
    if(on(36.36))park(a);
    if(on(36.91)){
        EXPECT(a->panel==DISPATCHER&&!g->s.job_count&&a->recipe>=0&&recipes[a->recipe].out.id==M_CHAR);
        press_at(a,803,285,false);
    }
    if(on(37.12))park(a);
    if(on(37.7)){
        EXPECT(a->stock_once&&!g->s.p.order_count);
        press_at(a,1090,605,false);
    }
    if(on(37.94))park(a);
    if(on(39.95))EXPECT(g->s.p.mine_rules[0].once&&g->s.p.shipments==1&&inventory(g,M_CHAR)==6&&inventory(g,M_STEAM)==3);
}

static void trial_shots(App *a){
    Game *g=a->g;
    if(on(26))lab_cut(a,ASH_LIGHT);
    if(within(26.16,26.94))aim_at(a,-24,24);
    if(on(26.58))click_cell(a,-24,24);
    if(on(27.08)){press_key(a,SDL_SCANCODE_ESCAPE);park(a);}
    if(on(32.93))EXPECT(process_output(g,ASH_LIGHT)>=24);
    if(on(45))lab_cut(a,AMBER_SPILL);
    if(within(46.35,47.69))aim_at(a,-48+(int)(45*ramp(46.47,47.50)),1);
    if(on(46.47))mouse_button(a,true);
    if(on(47.51))mouse_button(a,false);
    if(on(47.7))park(a);
    if(on(53.91))EXPECT(process_output(g,AMBER_SPILL)>=48);
    if(on(60))lab_cut(a,CORAL_NURSERY);
    if(within(60.8,62.11))aim_at(a,24,-24);
    if(on(61.36))mouse_button(a,true);
    if(on(61.68))mouse_button(a,false);
    if(on(62.18))park(a);
    if(on(67.93))EXPECT(process_output(g,CORAL_NURSERY)>=24);
    if(on(68))lab_cut(a,WET_LOGIC);
    if(on(68.84))click_cell(a,40,24);
    if(on(69.11))park(a);
    type_query(a,69.65,"logic board");
    if(on(72.65)){
        EXPECT(a->panel==STATION);
        press_at(a,1025,348,false);
    }
    if(on(72.88))park(a);
    if(on(74.38)){
        EXPECT(building_at(g,40,24)->recipe==process_recipe(&processes[WET_LOGIC].sites[6]));
        press_key(a,SDL_SCANCODE_ESCAPE);
    }
    if(on(79.90))EXPECT(a->panel==CLOSED&&process_output(g,WET_LOGIC)>=24);
    if(on(80))lab_cut(a,LIVING_MEMORY);
    if(on(80.96))click_cell(a,8,-8);
    if(on(81.13))park(a);
    if(on(82.84)){EXPECT(a->panel==STATION);press_at(a,868,288,false);}
    if(on(83.01))park(a);
    if(on(83.92))press_key(a,SDL_SCANCODE_ESCAPE);
    if(on(88.97))EXPECT(a->panel==CLOSED&&process_output(g,LIVING_MEMORY)>=16);
}

static void screenplay(App *a){
    if(within(0,26))opening_shot(a);
    else if(within(33,40))steam_demo(a);
    else if(within(40,45)){
        if(on(40)){cut_to(a,"deep");a->ui_off=true;a->cam.detached=true;}
        a->cam.x=165+100*ramp(40,45);a->cam.y=1800+180*ramp(40,45);
    }else if(within(54,60)){
        if(on(54)){
            a->in=(Input){0};
            new_game(a,2177,true,FLAT,9);simulate(a,120);park(a);
            a->ui_off=true;a->cam.zoom=3;
        }
        a->cam.x=-90+215*ramp(54,60);a->cam.y=49-92*ramp(54,60);
    }else if(within(89,94)){
        if(on(89))cut_to(a,"heliosonline");
        if(on(92.43))press_at(a,862,607,false);
        if(on(92.66))park(a);
        if(on(93.82))EXPECT(a->g->s.p.helios.overdrive);
    }else if(within(94,100)){
        if(on(94)){cut_to(a,"heliosskynight");a->cam.detached=true;}
        a->in.down[SDL_SCANCODE_SPACE]=within(95.35,96.19);
        a->in.down[SDL_SCANCODE_D]=within(95.59,96.11);
        a->cam.y=-29-109*ramp(94.8,99);a->cam.x=11+104*ramp(94,99.9);
    }else trial_shots(a);
}
