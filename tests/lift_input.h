#pragma once
#include "lift.h"

static int lift_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184)-44,h=bound(a->screen.h-80,616,812)-119;
    int x=(a->screen.w-w)/2,y=(a->screen.h-h-119)/2+74,right=x+w,bottom=y+h;
    int route=x+w*34/100+14,span=right-route;

    VERIFY(lift_scene(a,"liftempty"));a->paused=true;
    tap(a,SDL_SCANCODE_ESCAPE);VERIFY(a->panel==SURVEY&&!a->sub);
    tap_at(a,right-470,bottom-43);VERIFY(a->panel==SURVEY&&a->sub==9);
    tap_at(a,right-56,y+18);VERIFY(a->panel==CONSTRUCT&&a->detail==B_ELEVATOR);

    VERIFY(lift_scene(a,"liftlow"));a->paused=true;render(a,0);
    int from=a->selected,to=a->detail;
    VERIFY(from>=0&&to>=0&&lift_block(g,from,to));
    Building *home=&g->s.buildings[from],*low=&g->s.buildings[to];
    double px=g->s.bot.x,py=g->s.bot.y;
    tap_at(a,right-66,bottom-25);
    VERIFY(a->panel==SURVEY&&home->progress==LIFT_CHARGE&&!low->progress);
    tap_at(a,route+62,bottom-25);
    VERIFY(a->panel==CLOSED&&a->cam.detached&&a->cam.x==low->x+8&&a->cam.y==low->y+8);
    VERIFY(g->s.bot.x==px&&g->s.bot.y==py&&home->progress==LIFT_CHARGE);

    VERIFY(lift_scene(a,"lifts"));a->paused=true;render(a,0);
    from=a->selected;to=a->detail;
    VERIFY(!lift_block(g,from,to));
    tap(a,SDL_SCANCODE_DOWN);int nix=a->detail;
    VERIFY(nix!=to&&!lift_block(g,from,nix));
    tap_at(a,x+46,y+150);VERIFY(a->detail==to);
    modified(a,SDL_SCANCODE_F,KMOD_CTRL);VERIFY(a->editing);
    stock_text(a,"xyz");VERIFY(a->detail==-1);
    modified(a,SDL_SCANCODE_BACKSPACE,KMOD_CTRL);
    stock_text(a,"nix");tap(a,SDL_SCANCODE_RETURN);
    VERIFY(!a->editing&&a->detail==nix);
    tap_at(a,route+span*3/8,bottom-25);VERIFY(a->panel==STATION&&a->selected==nix);
    tap_at(a,x+w/4,y+175);
    VERIFY(a->panel==SURVEY&&a->sub==9&&a->selected==from&&a->detail==nix);
    int packs=inventory(g,P_BATTERY),fold=g->s.p.fold_charge;
    tap_at(a,right-66,bottom-25);
    Building *arrival=&g->s.buildings[nix];
    VERIFY(a->panel==CLOSED&&!a->cam.detached&&g->s.bot.x==arrival->x+8&&g->s.bot.y==arrival->y+16);
    VERIFY(!arrival->progress&&!g->s.buildings[from].progress&&g->s.buildings[to].progress==LIFT_CHARGE);
    VERIFY(g->s.p.transport_cooldown==30&&inventory(g,P_BATTERY)==packs&&g->s.p.fold_charge==fold);

    new_game(a,2177,true,EMPTY,-1);a->paused=true;
    VERIFY(place(g,B_ELEVATOR,0,0,0,false));
    lift_view(a,-1);render(a,0);VERIFY(a->selected==0&&a->detail==-1);
    for(int j=1;j<16;j++)VERIFY(place(g,B_ELEVATOR,j*64,0,0,false));
    render(a,0);
    int depth=150+(h-497)/8;
    tap_at(a,route+span/2-54,bottom-depth-70);
    VERIFY(a->selected==1&&a->detail==0);
    tap(a,SDL_SCANCODE_UP);VERIFY(a->detail==15&&a->scroll>0);
    modified(a,SDL_SCANCODE_F,KMOD_CTRL);stock_text(a,"#16");
    VERIFY(a->detail==15&&!a->scroll);tap(a,SDL_SCANCODE_RETURN);
    tap_at(a,right-66,bottom-25);
    VERIFY(a->panel==CLOSED&&a->cam.x==15*64+8&&g->s.bot.x==a->cam.x);
    puts("Lift setup, blocked ride, camera, search, paid flight, origin selection and sandbox travel passed.");
    return 0;
}
