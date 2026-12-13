#pragma once

static void stock_text(App *a,const char *s){
    SDL_Event e={.type=SDL_TEXTINPUT};
    snprintf(e.text.text,sizeof e.text.text,"%s",s);
    begin_input(a);handle_input(a,&e);frame(a,0);
}

static int order_inputs_input(App *a){
    new_game(a,2177,false,PLANET,-1);
    a->paused=true;
    Game *g=a->g;Progress *p=&g->s.p;
    p->tier=TIERS-1;memset(p->tech,1,sizeof p->tech);
    p->orbital[2]=16;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,y=(a->screen.h-h)/2+74;
    int right=x+w-44,top=y+57,field=right-(w-84)/2+103;
    tap(a,SDL_SCANCODE_J);
    VERIFY(a->panel==DISPATCHER&&!a->tab&&a->sub);
    tap_at(a,x+65,top+18);
    stock_text(a,"drone");
    tap_at(a,x+65,top+133);
    int ri=a->recipe;
    VERIFY(ri>=0&&recipes[ri].out.id==P_DRONE&&recipes[ri].out.n==12);
    tap_at(a,field,top+150);
    stock_text(a,"999999999999999");
    tap(a,SDL_SCANCODE_KP_ENTER);
    VERIFY(a->qty==storage_capacity(g,P_DRONE));
    tap_at(a,field,top+150);
    stock_text(a,"2457x8");
    tap(a,SDL_SCANCODE_BACKSPACE);
    stock_text(a,"6");
    tap(a,SDL_SCANCODE_RETURN);
    VERIFY(a->qty==24576&&!strcmp(a->search,"drone")&&!p->order_count);
    tap_at(a,field,top+150);
    stock_text(a,"23");
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==DISPATCHER&&a->qty==24576&&!a->editing);
    tap_at(a,right-90,top+80);
    VERIFY(a->panel==SUPPLIES&&a->focus==3&&a->recipe==ri&&a->qty==24576);
    VERIFY(!p->order_count&&!g->s.job_count&&!p->shipments);
    tap_at(a,x+72,y+16);
    VERIFY(a->panel==DISPATCHER&&a->recipe==ri&&a->qty==24576);
    tap_at(a,right-125,y+h-140);
    VERIFY(p->order_count==1&&p->orders[0].recipe==ri&&p->orders[0].target==24576);
    // An immediate click on Inputs uses the new amount without updating the live order.
    tap_at(a,field,top+150);
    stock_text(a,"1601");
    tap_at(a,right-90,top+80);
    VERIFY(a->panel==SUPPLIES&&a->qty==1601&&p->orders[0].target==24576);
    a->paused=false;
    puts("Dispatch search, exact amounts, cancel and recipe-specific input review passed.");
    return 0;
}
