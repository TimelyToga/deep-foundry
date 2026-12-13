#pragma once

static int grid_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184)-44,h=bound(a->screen.h-80,616,812)-119;
    int x=(a->screen.w-w)/2,y=(a->screen.h-h-119)/2+74,right=x+w,bottom=y+h;
    int side=x+w*27/100;
    VERIFY(scene(a,"powerempty"));a->paused=true;
    tap_at(a,x+w/2-340+174+52,y+(h+48)/2+141);
    VERIFY(g->s.p.reserve_steam==8);
    tap_at(a,x+w/2-162,y+(h+48)/2+79);
    VERIFY(a->panel==CONSTRUCT&&a->detail==B_TURBINE);
    VERIFY(scene(a,"power"));a->paused=true;
    VERIFY(a->panel==FLEET&&a->sub==8&&a->selected==0);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==FLEET&&a->tab==2&&!a->sub);
    tap_at(a,right-65,y+141);
    Building *b=g->s.buildings;
    VERIFY(a->panel==FLEET&&a->sub==8&&b[a->selected].network==2);
    tap_at(a,x+44,y+155);
    VERIFY(b[a->selected].network==1&&b[a->selected].kind==B_TURBINE);
    int site=a->selected;
    Building *other=building_at(g,48+2*288+48,-16);
    VERIFY(other&&other->kind==B_TURBINE);
    int untouched=stock_count(other,M_STEAM);VERIFY(untouched>0);

    // A price change between display and click must cost nothing. The next
    // click spends exactly the new quote on one grid, even while paused.
    VERIFY(inventory(g,M_STEAM)==112&&!stock_count(&b[site],M_STEAM));
    int preset=side+18+174;
    tap_at(a,preset+52*3,bottom-72);
    VERIFY(g->s.p.reserve_steam==128&&!spare_steam(g));
    tap_at(a,right-84,bottom-28);
    VERIFY(inventory(g,M_STEAM)==112&&!stock_count(&b[site],M_STEAM));
    tap_at(a,preset+52*2,bottom-72);
    VERIFY(g->s.p.reserve_steam==32&&spare_steam(g)==80);
    gain(g,M_STEAM,7);
    tap_at(a,right-84,bottom-28);
    VERIFY(inventory(g,M_STEAM)==119&&!stock_count(&b[site],M_STEAM));
    tap_at(a,right-84,bottom-28);
    VERIFY(inventory(g,M_STEAM)==32&&stock_count(&b[site],M_STEAM)==87);
    tap_at(a,preset+52,bottom-72);
    VERIFY(g->s.p.reserve_steam==8&&spare_steam(g)==24);
    tap_at(a,right-84,bottom-28);
    VERIFY(inventory(g,M_STEAM)==8&&stock_count(&b[site],M_STEAM)==111);
    tap_at(a,preset,bottom-72);
    VERIFY(!g->s.p.reserve_steam);
    tap_at(a,right-84,bottom-28);
    VERIFY(!inventory(g,M_STEAM)&&stock_count(&b[site],M_STEAM)==119);
    VERIFY(stock_count(other,M_STEAM)==untouched);
    tap_at(a,right-84,bottom-28);
    VERIFY(stock_count(&b[site],M_STEAM)==119);
    tap_at(a,side-24,bottom-74);
    VERIFY(b[a->selected].kind==B_BATTERY&&b[a->selected].network==1);
    tap_at(a,x+58,bottom-24);
    VERIFY(a->panel==STATION&&b[a->selected].kind==B_BATTERY);
    grid_view(a,site);render(a,0);
    tap_at(a,side-54,bottom-24);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->cam.x==b[site].x+8);
    grid_view(a,site);render(a,0);
    tap_at(a,right-224,bottom-28);
    VERIFY(a->panel==PACK&&a->detail==M_STEAM);
    grid_view(a,site);render(a,0);
    tap_at(a,right-61,bottom-115);
    VERIFY(a->panel==CONSTRUCT&&a->detail==B_TURBINE);

    VERIFY(scene(a,"powerlarge"));a->paused=true;
    VERIFY(b[a->selected].network==2);
    tap_at(a,side-36,y+63);
    tap(a,SDL_SCANCODE_DOWN);
    VERIFY(a->filter==1&&b[a->selected].network==4);
    tap_at(a,x+47,y+63);
    tap_at(a,side-3,bottom-110);
    VERIFY(!a->filter&&a->scroll>110);
    tap_at(a,x+45,y+155);
    VERIFY(b[a->selected].network==a->scroll+1);
    tap_at(a,x+45,y+103);
    begin_input(a);snprintf(a->in.typed,sizeof a->in.typed,"37");frame(a,0);
    VERIFY(a->editing&&b[a->selected].network==37);
    tap_at(a,side-52,y+17);
    VERIFY(a->panel==FLEET&&!a->sub&&a->tab==2);
    puts("Power forecast, grid selection, steam reserve, paid turbine loads, station links and scrolling passed.");
    return 0;
}
