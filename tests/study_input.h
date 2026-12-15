#pragma once
#include "industry_internal.h"

static int study_input(App *a){
    Game *g=a->g;
    Progress *p=&g->s.p;
    int w=bound(a->screen.w-92,984,1184)-44,h=bound(a->screen.h-80,616,812)-119;
    int x=(a->screen.w-w)/2,y=(a->screen.h-h-119)/2+74,right=x+w,bottom=y+h;
    int body=y+h/5+10,footer=bottom-29,program=x+w*63/100-50,tree=y+(h<525?45:53)+25;

    // One of the first Hub ingredients is found only as a secondary
    // product. Browsing it must keep the producing recipe without paying.
    VERIFY(scene(a,"techready"));a->paused=true;
    int clay=inventory(g,M_CLAY);
    craft_proof(a,"early-tech");
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"ash");
    VERIFY(a->editing&&!strcmp(a->search,"ash"));
    craft_proof(a,"ash-search");
    tap(a,SDL_SCANCODE_RETURN);
    StudyHit hit=a->industry->study_hit;
    VERIFY(!*a->search&&a->panel==RESEARCH&&a->detail==T_POTTERY&&hit.item==M_ASH&&
           recipes[hit.id].by.id==M_ASH&&recipes[hit.id].machine==B_KILN);
    craft_proof(a,"ash-link");
    tap_at(a,right-97,tree+257);
    VERIFY(a->panel==FABRICATE&&a->recipe==hit.id&&recipes[a->recipe].by.id==M_ASH);
    craft_proof(a,"ash-recipe");
    tap(a,SDL_SCANCODE_BACKSPACE);
    VERIFY(a->panel==RESEARCH&&a->detail==T_POTTERY&&a->industry->study_hit.item==M_ASH);
    modified(a,SDL_SCANCODE_F,KMOD_GUI);stock_text(a,"slag");tap(a,SDL_SCANCODE_RETURN);
    hit=a->industry->study_hit;
    VERIFY(hit.item==M_SLAG&&recipes[hit.id].by.id==M_SLAG&&a->detail==T_BRONZE);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"sun jelly");tap(a,SDL_SCANCODE_RETURN);
    hit=a->industry->study_hit;
    VERIFY(a->detail==T_RUBBER&&a->age==1&&hit.item==M_PHOTON_GEL&&recipes[hit.id].out.id==M_PHOTON_GEL);
    tap(a,SDL_SCANCODE_SLASH);stock_text(a,"clay kiln");tap(a,SDL_SCANCODE_RETURN);
    hit=a->industry->study_hit;
    VERIFY(!hit.item&&hit.id==B_KILN&&a->detail==T_POTTERY);
    tap(a,SDL_SCANCODE_RIGHT);
    VERIFY(!a->industry->study_hit.id&&!a->industry->study_hit.item);
    VERIFY(!p->research&&!g->s.job_count&&!g->s.used&&inventory(g,M_CLAY)==clay);
    puts("Research found Ash, Slag, Sun jelly and a kiln without spending anything.");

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

    VERIFY(scene(a,"program"));a->paused=true;
    tap_at(a,x+245,footer);
    VERIFY(!a->filter&&!p->study_mine);
    p->tier=5;
    memset(p->tech,1,T_TELEPORT+1);p->tech[T_ALUMINIUM]=false;
    study_view(a,T_ALUMINIUM);
    tap_at(a,x+245,footer);
    VERIFY(a->filter==2&&!p->study_mine&&!p->studies.running);
    tap_at(a,x+245,footer);
    VERIFY(a->filter==1);
    tap_at(a,x+65,footer);
    VERIFY(!a->filter);
    tap_at(a,x+245,footer);
    tap_at(a,right-88,footer);
    VERIFY(p->studies.running&&p->studies.craft&&p->study_mine);
    tap_at(a,x+245,footer);
    VERIFY(p->study_mine);
    simulate(a,35);
    tap_at(a,right-280,footer);
    VERIFY(a->panel==CONSTRUCT&&a->detail==B_ASSEMBLER);
    study_view(a,T_ALUMINIUM);
    tap_at(a,right-88,footer);
    VERIFY(!p->study_mine&&!p->studies.running&&!a->filter);
    VERIFY(scene(a,"programmine"));a->paused=true;
    VERIFY(p->study_mine&&g->study_item==M_AL_ORE&&g->study_fix==STUDY_MINE);
    tap_at(a,right-280,footer);
    VERIFY(a->panel==DISPATCHER&&a->tab==3&&a->detail>=0&&p->wing_lot[a->detail]>0);
    puts("Mainframe controls, costs, goal changes, study mining, crew links and manual fallback passed.");
    return 0;
}
