static void shot(App *a,const Cut *c,int i){
    Game *g=a->g;
    Robot *bot=&g->s.bot;
    double t=(double)i/HZ;
    double p=(double)i/(c->frames-1);
    Input *in=&a->in;
#define IS(X) (!strcmp(c->id,X))
#define WHEN(S) (i==(int)round((S)*HZ))
    if(IS("title")){
        if(!i)open_scene(a,"title");
        if(WHEN(4.45))keyhit(a,SDL_SCANCODE_RETURN);
    }else if(IS("land")){
        if(WHEN(.94))keyhit(a,SDL_SCANCODE_RETURN);
        if(WHEN(1.3)){g->silent=false;park(a);}
        if(WHEN(3.25))aim(a,-107,12);
    }else if(IS("clay")){
        in->down[SDL_SCANCODE_A]=t>.12&&t<2.5;
        if(t>2.82&&t<4.76)aim(a,-107,12);
        stroke(a,t>=3.77&&t<4.08);
        if(WHEN(3.77))fx(SND_BUILD);
        if(WHEN(5))park(a);
    }else if(IS("study")){
        if(WHEN(.42))keyhit(a,SDL_SCANCODE_G);
        if(WHEN(2.05))keyhit(a,SDL_SCANCODE_T);
        if(WHEN(3.42))click_here(a,1018,594);
        if(WHEN(3.62))park(a);
        if(WHEN(6.44))fx(SND_UNLOCK);
    }else if(IS("find")){
        if(WHEN(.38))keyhit(a,SDL_SCANCODE_C);
        if(WHEN(1.86))keyhit(a,SDL_SCANCODE_SLASH);
        const char *name="fired brick";
        for(int j=0;name[j];j++)if(WHEN(2.42+.125*j))type_letter(a,name[j]);
        if(WHEN(3.99))keyhit(a,SDL_SCANCODE_RETURN);
        if(WHEN(4.77))click_here(a,1220,201);
        if(WHEN(4.97))park(a);
    }else if(IS("bricks")){
        if(WHEN(.95))click_here(a,938,364);
        if(WHEN(1.12))park(a);
        if(WHEN(2.48)||WHEN(3.32)){
            in->shift=true;click_here(a,278,264);in->shift=false;
        }
        if(WHEN(2.7)||WHEN(3.56))park(a);
        if(WHEN(4.04))click_here(a,699,177);
        if(WHEN(4.25))park(a);
        if(WHEN(5.33))click_here(a,201,178);
        if(WHEN(5.59))park(a);
        if(WHEN(6.53))keyhit(a,SDL_SCANCODE_ESCAPE);
    }else if(IS("kiln")){
        if(WHEN(.25))keyhit(a,SDL_SCANCODE_B);
        if(WHEN(2.57))click_here(a,947,596);
        if(WHEN(2.76))park(a);
        if(t>=2.9&&t<=5.32)aim(a,(Pos)floor(bot->x)+18,-8);
        in->down[SDL_SCANCODE_D]=t>=3&&t<5.37;
        if(t>5.32&&t<6.07)aim(a,56,-8);
        if(WHEN(6.07))mouse(a,702,679);
        if(WHEN(5.94)){click_here(a,in->mx,in->my);fx(SND_BUILD);}
    }else if(IS("sand")){
        if(!i){if(a->panel!=CLOSED||a->tool==BUILD)keyhit(a,SDL_SCANCODE_ESCAPE);park(a);}
        in->down[SDL_SCANCODE_D]=t>.16&&t<.87;
        if(t>=1.25&&t<4)aim(a,101,9);
        stroke(a,t>=2.05&&t<2.36);
        if(WHEN(3.55))park(a);
        if(WHEN(4.3))keyhit(a,SDL_SCANCODE_G);
    }else if(IS("chain")){
        if(WHEN(2.04))keyhit(a,SDL_SCANCODE_C);
        if(WHEN(3.66))click_here(a,1028,596);
        if(WHEN(3.9))park(a);
    }else if(IS("kilnorder")){
        if(WHEN(.78))click_here(a,1105,596);
        if(WHEN(.95))park(a);
        if(WHEN(1.3))click_here(a,699,177);
        if(WHEN(1.52))park(a);
        if(WHEN(8.04))keyhit(a,SDL_SCANCODE_E);
        if(WHEN(8.38))keyhit(a,SDL_SCANCODE_SLASH);
        for(int j=0;j<4;j++)if(WHEN(8.50+.12*j))type_letter(a,"vial"[j]);
        if(WHEN(9.1))keyhit(a,SDL_SCANCODE_RETURN);
        if(WHEN(10.57))keyhit(a,SDL_SCANCODE_ESCAPE);
    }else if(IS("local")){
        if(t>=.29&&t<2.55)aim(a,56,-8);
        if(WHEN(2.38))keyhit(a,SDL_SCANCODE_F);
        if(WHEN(2.55))park(a);
        if(WHEN(3.19))keyhit(a,SDL_SCANCODE_SLASH);
        for(int j=0;j<5;j++)if(WHEN(3.5+.125*j))type_letter(a,"glass"[j]);
        if(WHEN(4.2))keyhit(a,SDL_SCANCODE_RETURN);
        if(WHEN(5.22))click_here(a,931,286);
        if(WHEN(5.45))park(a);
    }else if(IS("load")){
        if(WHEN(.64))click_here(a,942,134);
        if(WHEN(.84))park(a);
        if(WHEN(1.86))click_here(a,1244,230);
        if(WHEN(2.05))park(a);
        if(WHEN(3.03))click_here(a,854,284);
        if(WHEN(3.25))park(a);
        if(WHEN(4.51))click_here(a,1132,284);
        if(WHEN(4.75))park(a);
    }else if(IS("take")){
        if(WHEN(3.38))click_here(a,290,597);
        if(WHEN(3.62))park(a);
        if(WHEN(5.63))keyhit(a,SDL_SCANCODE_ESCAPE);
    }else if(IS("kit")){
        if(WHEN(.18))keyhit(a,SDL_SCANCODE_G);
        if(WHEN(1.21))click_here(a,708,524);
        if(WHEN(1.42))park(a);
        if(WHEN(2.45))click_here(a,813,368);
        if(WHEN(2.65))park(a);
        if(WHEN(3.57))click_here(a,1031,592);
        if(WHEN(3.79))park(a);
        if(WHEN(7.6))fx(SND_UNLOCK);
        if(WHEN(7.96))keyhit(a,SDL_SCANCODE_ESCAPE);
    }else if(IS("shaft")){
        if(!i){if(a->panel!=CLOSED)open_panel(a,CLOSED);select_tool(a,DRILL,M_CLAY);}
        in->down[SDL_SCANCODE_S]=t>=.31&&t<4.65;
        if(t<4.7)aim(a,(Pos)floor(bot->x)+2,(Pos)floor(bot->y)+16);
        stroke(a,t>=.82&&t<4.33);
        if(WHEN(4.8))park(a);
    }else if(IS("fly")){
        in->down[SDL_SCANCODE_SPACE]=t>=.36&&t<2.32;
        in->down[SDL_SCANCODE_A]=t>=2.15&&t<3.18;
        if(WHEN(4.33))fx(SND_LAND);
    }else if(IS("crate")){
        if(WHEN(.47))keyhit(a,SDL_SCANCODE_G);
        if(WHEN(1.51))click_here(a,708,524);
        if(WHEN(1.71))park(a);
        if(WHEN(2.99))click_here(a,1208,452);
        if(WHEN(3.2))park(a);
        if(WHEN(4.5))gold_action(a);
        if(t>=4.64&&t<7.34)aim(a,-8,-56);
        if(WHEN(5.99)){click_here(a,in->mx,in->my);fx(SND_BUILD);}
        if(WHEN(6.18)){keyhit(a,SDL_SCANCODE_ESCAPE);park(a);}
        if(WHEN(6.6))aim(a,-8,-56);
        if(i==c->frames-1)fprintf(stderr,"Crates %d, pack %d, wood %d\n",g->placed[B_CRATE],storage_capacity(g,M_STONE),inventory(g,M_WOOD));
    }else if(IS("cave")){
        if(!i){open_scene(a,"deep");a->ui_off=true;}
        a->cam.x=165+100*ease(p);a->cam.y=1800+180*ease(p);
    }else if(IS("isle")){
        if(!i){open_scene(a,"islands");a->ui_off=true;}
        a->cam.x=-436+147*ease(p);a->cam.y=-396+68*ease(p);
    }else if(IS("paint")){
        if(!i)open_scene(a,"sandbox");
        if(WHEN(.82))keyhit(a,SDL_SCANCODE_X);
        if(WHEN(2.27))click_here(a,462,169);
        if(WHEN(3.17))click_here(a,313,315);
        if(WHEN(4.05))park(a);
        if(WHEN(5.6))click_here(a,554,169);
        if(WHEN(6.62))click_here(a,314,319);
        if(WHEN(7.1))park(a);
    }else if(IS("twins")){
        if(!i){
            new_game(a,2177,true,EMPTY,2);park(a);
            scope_show(a,true);if(!experiment_set(a))exit(7);
            a->experiment->span=2;a->paused=false;a->ui_off=true;a->cam.zoom=3;a->speed=2;
        }
    }else if(IS("cool")){
        if(WHEN(1.45)){a->ui_off=false;fx(SND_SCAN);}
    }else if(IS("harp")){
        if(!i){
            new_game(a,2177,true,EMPTY,32);a->cam.zoom=4;
            select_tool(a,PAINT,M_WATER);a->radius=5;a->ui_off=true;
            a->speed=2;park(a);
        }
        int j=(int)floor((t-.54)/1.45);
        double z=t-.54-j*1.45;
        bool pour=j>=0&&j<3&&z<1.07;
        if(pour){
            aim(a,(j-1)*28,-71);
            if(!in->left)fx(SND_SPLASH);
        }else if(t>=4.8)park(a);
        stroke(a,pour);
    }else if(IS("recipe")){
        if(!i){
            new_game(a,2177,true,EMPTY,38);a->cam.zoom=3;
            a->ui_off=false;park(a);
        }
        if(t>.71&&t<3.1)aim(a,0,-54);
        if(WHEN(3.12)){modified(a,SDL_SCANCODE_F,KMOD_SHIFT);fx(SND_CLICK);park(a);}
    }else if(IS("samples")){
        if(WHEN(1.48))keyhit(a,SDL_SCANCODE_3);
        if(WHEN(1.99))click_here(a,275,123);
        if(t>2.15&&t<3.3)snprintf(a->search,sizeof a->search,"%.*s",(int)((t-2.1)*12),"liquid light");
        if(WHEN(3.68))click_here(a,311,205);
        if(WHEN(3.94))park(a);
        if(WHEN(4.85))click_here(a,1219,186);
        if(WHEN(5.17))park(a);
        if(WHEN(6.5))mouse(a,918,603);
    }else if(IS("loom")){
        if(WHEN(.68)){click_here(a,918,603);fx(SND_SCAN);}
        if(WHEN(.8)){park(a);a->ui_off=true;}
        if(WHEN(2.36)){a->cam.zoom=5;a->cam.y=-5;}
        if(WHEN(2.42)){keyhit(a,SDL_SCANCODE_P);a->speed=3;}
    }else if(IS("bore")){
        if(!i)open_scene(a,"bore");
    }else if(IS("dig")){
        if(t<.61)mouse(a,1171,591);
        if(WHEN(.61)){click_here(a,1171,591);fx(SND_BUILD);}
        if(WHEN(.79))park(a);
    }else if(IS("collect")){
        if(WHEN(2.17))mouse(a,277,590);
        if(WHEN(3.81)){click_here(a,277,590);fx(SND_CRAFT);}
        if(WHEN(4.02))park(a);
    }else if(IS("solar")){
        if(!i){
            new_game(a,2177,true,FLAT,9);simulate(a,168);park(a);
            a->ui_off=true;a->cam.zoom=3;
        }
        a->cam.y=51-85*ease(p);a->cam.x=-76+240*ease(p);
    }else if(IS("print")){
        if(!i)open_scene(a,"millplan");
        if(WHEN(3.92)){
            click_here(a,1175,607);
            a->cam.zoom=2;a->cam.detached=true;a->cam.x=255;a->cam.y=-110;
        }
        if(t>=4.02&&t<6.34)aim(a,255,-162);
        if(WHEN(5.58)){click_here(a,in->mx,in->my);fx(SND_BUILD);}
        if(WHEN(6.36)){keyhit(a,SDL_SCANCODE_ESCAPE);park(a);}
    }else if(IS("stock")){
        if(WHEN(.17))keyhit(a,SDL_SCANCODE_U);
    }else if(IS("tech")){
        if(!i)open_scene(a,"programtree");
        if(WHEN(3.47))click_here(a,635,185);
        if(WHEN(3.74))park(a);
        if(WHEN(5.9)){click_here(a,1194,604);fx(SND_UNLOCK);}
        if(WHEN(6.07))park(a);
    }else if(IS("grid")){
        if(!i)open_scene(a,"powerlarge");
        if(t>2.12)mouse(a,683+(int)round(385*between(t,3.81,5.36)),238);
    }else if(IS("crew")){
        if(!i)open_scene(a,"working");
        if(WHEN(2.74)){
            open_scene(a,"dronefield");a->cam.detached=true;
            a->ui_off=true;g->silent=false;
        }
        if(t>2.74)a->cam.x=12+46*between(t,2.74,6.4);
    }else if(IS("routes")){
        if(!i)open_scene(a,"trafficbusyhelios");
    }else if(IS("fuel")){
        if(!i)open_scene(a,"probefuel");
        if(WHEN(3.52))mouse(a,1182,503);
        if(WHEN(4.79)){click_here(a,1182,503);fx(SND_BUILD);}
        if(WHEN(5.06))park(a);
    }else if(IS("recover")){
        if(WHEN(1.01))fx(SND_CRAFT);
    }else if(IS("crown")){
        if(!i)open_scene(a,"ring");
    }else if(IS("launch")){
        if(!i)open_scene(a,"portship1ready");
        if(WHEN(3.09))mouse(a,1011,592);
        if(WHEN(3.72)){click_here(a,1011,592);fx(SND_WARP);}
        if(WHEN(3.92))park(a);
    }else if(IS("queue")){
        if(!i)open_scene(a,"convoysupply");
    }else if(IS("extend")){
        if(WHEN(.22))click_here(a,903,449);
        if(WHEN(.4))park(a);
        if(WHEN(2.97))click_here(a,1218,218);
        if(WHEN(3.19))park(a);
        if(WHEN(5.11)){click_here(a,1187,567);fx(SND_SCAN);}
        if(WHEN(5.34))park(a);
    }else if(IS("reef")||IS("ice")||IS("forest")||IS("forge")){
        int k=IS("reef")?0:IS("ice")?1:IS("forest")?2:3;
        if(!i){
            char name[16];snprintf(name,sizeof name,"land%d",k);
            open_scene(a,name);a->cam.detached=true;a->speed=2;
            g->silent=false;
        }
        Point pad=land_site(g->w.seed,k,0);
        bool close=t>(k==0?2.48:k==1?1.8:k==2?1.12:.97);
        a->cam.zoom=close?(k==0?9:k==1?8:k==2?8:9):3;
        a->cam.x=pad.x+(close?(k==1?94:84):22+58*ease(p));
        a->cam.y=pad.y-(close?(k==0?48:k==1?51:k==2?59:58):35+8*ease(p));
        static const double drops[4][3]={{.69,1.6,3.84},{.82,2.47,99},{.67,1.76,99},{1.2,1.57,3.64}};
        for(int j=0;j<3;j++)if(WHEN(drops[k][j])){
            const char *problem=dawn_feed(g,k,j);
            if(problem){fprintf(stderr,"Feed %d.%d failed: %s\n",k,j,problem);exit(10);}
            else fx(k==2&&j==0?SND_BUILD:SND_SPLASH);
        }
        if(i==c->frames-1&&!(g->s.p.dawn.primed&(1<<k))){fprintf(stderr,"Sample %d failed\n",k);exit(11);}
    }else if(IS("second")){
        if(!i){open_scene(a,"twin");a->cam.detached=true;fx(SND_WIN);}
        a->cam.y=-27-37*ease(p);a->cam.x=-27+38*ease(p);
    }else if(IS("ring")){
        if(!i)open_scene(a,"heliosonline");
        if(WHEN(4.93))mouse(a,862,607);
        if(WHEN(6.21)){click_here(a,862,607);fx(SND_UNLOCK);}
        if(WHEN(6.49))park(a);
    }else if(IS("home")){
        if(!i){open_scene(a,"heliosskynight");a->cam.detached=true;g->silent=false;}
        in->down[SDL_SCANCODE_SPACE]=t>3.08&&t<3.78;
        in->down[SDL_SCANCODE_D]=t>3.22&&t<3.87;
        a->cam.y=-29-109*between(t,2.32,6.8);a->cam.x=11+104*ease(p);
    }else{
        fprintf(stderr,"Unscripted clip %s\n",c->id);
        exit(8);
    }
#undef IS
#undef WHEN
}
