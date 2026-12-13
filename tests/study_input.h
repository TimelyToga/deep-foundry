#pragma once

static int study_input(App *a){
    Game *g=a->g;
    Progress *p=&g->s.p;
    int w=bound(a->screen.w-92,984,1184)-44,h=bound(a->screen.h-80,616,812)-119;
    int x=(a->screen.w-w)/2,y=(a->screen.h-h-119)/2+74,right=x+w,bottom=y+h;
    int body=y+h/5+10,footer=bottom-29,program=x+w*47/100-50,tree=y+(h<525?45:53)+25;

    VERIFY(scene(a,"programempty"));a->paused=true;
    tap_at(a,right-80,footer);
    VERIFY(!p->studies.running);
    tap_at(a,right-90,y+24);
    VERIFY(a->panel==CONSTRUCT&&a->detail==B_COMPUTER);

    VERIFY(scene(a,"program"));a->paused=true;
    VERIFY(a->panel==RESEARCH&&a->sub==7&&a->selected==T_NETWORK&&!a->filter);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==RESEARCH&&!a->sub&&a->detail==T_NETWORK);
    tap_at(a,program,tree);
    VERIFY(a->sub==7&&a->selected==T_NETWORK);
    tap(a,SDL_SCANCODE_RIGHT);
    tap_at(a,right-90,footer);
    VERIFY(a->age==3&&!p->studies.running);
    tap(a,SDL_SCANCODE_LEFT);
    tap(a,SDL_SCANCODE_3);
    VERIFY(a->selected==T_SOLAR&&a->focus==T_SOLAR);
    tap_at(a,x+50,body+51);
    VERIFY(a->selected==STUDY_HUB+2);
    tap_at(a,right-w*38/100+55,bottom-98);
    VERIFY(a->panel==RESEARCH&&!a->sub&&a->age==2);
    tap_at(a,program,tree);
    tap_at(a,x+205,body+51);
    VERIFY(a->selected==STUDY_AGE+2&&a->focus==T_WIRING);
    tap_at(a,right-60,body+26);
    VERIFY(a->tab==1);
    tap_at(a,x+w*40/100,body+60+(h-h/5-147)/8+12);
    VERIFY(!a->tab&&a->focus==T_SOLAR);
    tap_at(a,x+65,footer);
    tap_at(a,right-88,footer);
    VERIFY(p->studies.running&&p->studies.craft&&p->studies.goal==STUDY_AGE+2);
    tap(a,SDL_SCANCODE_3);tap_at(a,x+65,footer);
    VERIFY(a->selected==STUDY_AGE+2&&p->studies.craft);
    tap(a,SDL_SCANCODE_ESCAPE);
    VERIFY(a->panel==RESEARCH&&!a->sub&&a->age==2);
    tap_at(a,program,tree);
    VERIFY(a->sub==7&&a->selected==STUDY_AGE+2);
    tap_at(a,right-88,footer);
    VERIFY(!p->studies.running&&!a->filter&&!p->research);
    tap(a,SDL_SCANCODE_3);
    tap_at(a,right-85,bottom-98);
    VERIFY(a->panel==SUPPLIES&&p->manifest_kind==MAN_STUDY&&p->manifest_id==T_SOLAR&&!p->manifest_auto);

    VERIFY(scene(a,"programlow"));a->paused=true;
    VERIFY(!studies_speed(g)&&p->studies.managed&&p->research==T_WIRING);
    int left=p->research_left;
    tap_at(a,right-88,footer);
    VERIFY(!p->studies.running&&p->research==T_WIRING&&p->research_left==left);
    simulate(a,1);
    VERIFY(p->research_left==left-1);

    VERIFY(scene(a,"programrun"));a->paused=true;
    VERIFY(studies_speed(g)>0&&a->focus==T_WIRING);
    tap_at(a,right-85,bottom-98);
    VERIFY(a->focus==T_SOLAR);
    tap_at(a,right-90,y+24);
    VERIFY(a->panel==STATION&&g->s.buildings[a->selected].kind==B_COMPUTER);
    VERIFY(scene(a,"program"));a->paused=true;
    VERIFY(remove_building(g,first_machine(g,B_LAB)));
    tap_at(a,right-80,footer);
    VERIFY(!p->studies.running);
    tap_at(a,right-90,y+h/5-22);
    VERIFY(a->panel==CONSTRUCT&&a->detail==B_LAB);
    puts("Mainframe controls, costs, goal changes, material planning and manual fallback passed.");
    return 0;
}
