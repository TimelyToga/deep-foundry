#include "app.h"

// Each letter is a little steel plate with bevelled edges and a copper seam.
static void wordmark(Canvas *c,int x,int y,int s){
    static const uint16_t letters[7][9]={
        {511,511,511,56,56,56,56,56,56},
        {7,7,7,7,7,7,7,7,7},
        {1799,1935,2047,2047,1911,1847,1799,1799,1799},
        {511,511,511,56,56,56,56,56,56},
        {255,255,7,127,127,7,7,255,255},
        {126,255,7,7,7,7,7,255,126},
        {455,455,455,511,511,455,455,455,455}
    };
    static const int sizes[]={9,3,11,9,8,8,9};
    for(int layer=0;layer<2;layer++){
        int xx=x;
        for(int i=0;i<7;i++){
            for(int j=0;j<9;j++)for(int k=0;k<sizes[i];k++){
                if(!(letters[i][j]&(1<<k)))continue;
                int u=xx+s*k,v=y+j*s;
                if(layer==0){box(c,u+1,v+4,s+4,s+5,0x061224);box(c,u,v+3,s,s+2,0x2b5163);continue;}
                Color cc=j<6?mix(0xfffbee,0xc4e1e8,j*23):mix(0xcde3e5,0x88b4c9,(j-6)*50);
                box(c,u,v,s,s,cc);
                if(j==0||!(letters[i][j-1]&(1<<k)))box(c,u,v,s,1,0xffffff);
                if(j==8||!(letters[i][j+1]&(1<<k)))box(c,u,v+s-1,s,1,0x7aabbf);
            }
            xx+=(sizes[i]+1)*s;
        }
    }
    int w=63*s;
    box(c,x,y+9*s+23,w/4,2,GOLD);
    box(c,x+w-w/4,y+9*s+23,w/4,2,GOLD);
    center(c,(Rect){x+w/4,y+9*s+5,w/2,36},MONO,22,GOLD,"S T A R F A L L");
}
static Rect menu_shell(App *a,int w,int h,const char *name){
    Canvas *c=&a->screen;
    Rect r={(c->w-w)/2,(c->h-h)/2,w,h};
    shade(c,0,0,c->w,c->h,0x060d1c,139);
    shade(c,r.x+5,r.y+6,w,h,0x060d1c,140);
    panel_box(c,r,UI_BG,0x5a7489);
    box(c,r.x+20,r.y+23,4,23,GOLD);
    text(c,r.x+36,r.y+14,BOLD,31,WHITE,name);
    if(button(a,(Rect){r.x+w-88,r.y+16,66,36},"Back",MUTED,false))leave_menu(a);
    box(c,r.x+20,r.y+65,w-40,1,UI_EDGE);
    return (Rect){r.x+24,r.y+81,w-48,h-103};
}
static void start_selected(App *a,int choice){
    if(choice==0){
        if(a->last_slot>=0)load_slot(a,a->last_slot);
    }else if(choice==1||choice==2){
        a->mode=choice-1;a->choose=choice==1?0:1;
        snprintf(a->seed_edit,sizeof(a->seed_edit),"%u",a->seed);
        push_page(a,CHOOSE);
    }else if(choice==3)push_page(a,EXPERIMENTS);
    else if(choice==4){a->slot_action=0;read_slots(a);push_page(a,SAVES);}
    else if(choice==5)push_page(a,SETTINGS);
    else if(choice==6)save_and_exit(a);
}
static void front(App *a){
    Canvas *c=&a->screen;
    int start=a->last_slot<0?1:0,n=7-start;
    int x=clamp(c->w*.069,56,152),s=bound(c->w/208,5,8);
    int wide=63*s;
    int y=bound((c->h-(n*57+9*s+174))/2,55,210);
    for(int i=0;i<x+wide+184;i++){
        int opacity=bound(247-(int)(182.*i/(x+wide+125))-max_i(0,i-x-wide)*2,0,250);
        shade(c,i,0,1,c->h,0x090f21,opacity);
    }
    for(int i=0;i<118;i++)shade(c,0,c->h-118+i,c->w,1,0x051021,i*9/5);
    wordmark(c,x,y,s);
    y+=s*9+81;
    const char *names[]={"Continue","New expedition","Sandbox","Laboratory","Load world","Settings","Quit"};
    int active=bound(a->selection,0,n-1);
    if(key(a,SDL_SCANCODE_DOWN)||key(a,SDL_SCANCODE_S))active=(active+1)%n;
    if(key(a,SDL_SCANCODE_UP)||key(a,SDL_SCANCODE_W))active=(active+n-1)%n;
    for(int i=0;i<n;i++){
        int id=i+start;
        Rect r={x,y+i*56,wide-2,48};
        if(over(a,r)&&(a->in.mx!=a->in.px||a->in.my!=a->in.py))active=i;
        bool chosen=i==active;
        if(chosen){
            panel_box(c,r,GOLD,0xffdfac);
        }else{
            shade(c,r.x,r.y,r.w,r.h,0x071324,183);
            box(c,r.x,r.y,r.w,1,0x435368);
        }
        Color color=chosen?0x131f30:WHITE;
        if(id==2)icon(c,M_WATER,r.x+12,r.y+11,27);
        else if(id==3)icon(c,M_CRYSTAL,r.x+12,r.y+10,28);
        else if(id==4)machine_art(c,B_CRATE,r.x+13,r.y+12,24,0,0,0,false,0);
        else if(id==5)icon(c,P_BRONZE_GEAR,r.x+12,r.y+10,28);
        else if(id<=1)machine_art(c,id?B_DRILL:B_WARP,r.x+12,r.y+9,30,0,0,a->time,true,0);
        else {
            border(c,r.x+18,r.y+15,13,19,color);
            line(c,r.x+22,r.y+22,r.x+22,r.y+26,color);
        }
        text(c,r.x+54,r.y+10,BOLD,23,color,names[id]);
        if(chosen){
            int xx=r.x+r.w-26;
            for(int j=0;j<7;j++)box(c,xx+j,r.y+18+j,2,13-2*j,color);
        }
        if(click(a,r)){start_selected(a,id);return;}
    }
    a->selection=active;
    if(key(a,SDL_SCANCODE_RETURN)||key(a,SDL_SCANCODE_SPACE)){start_selected(a,active+start);return;}
    text(c,x,c->h-44,BOLD,15,0xc6d2df,"TIMTECH   /   STARFALL");
    right_text(c,c->w-36,c->h-44,MONO,14,0xdde2ee,"NACRE   +   SURFACE  01");
}
static void choose_world(App *a){
    bool sandbox=a->mode!=0;Canvas *c=&a->screen;
    Rect r=menu_shell(a,682,sandbox?524:458,sandbox?"Create a sandbox":"New expedition");
    int x=r.x,y=r.y;
    if(sandbox){
        const char *modes[]={"Open planet","Test platform","Empty space"};
        a->choose=tab_buttons(a,(Rect){x,y,r.w,42},modes,3,a->choose);
        y+=64;
        const char *explain[]={"Explore the same infinite terrain with free flight and unlimited construction.",
            "A level deck under the stars. Lay out a production line, then copy it into a blueprint.",
            "An empty chamber with no floor. Draw a vessel before you pour."};
        wrap(c,x,y,r.w,REG,20,WHITE,explain[a->choose]);
    }else{
        wrap(c,x,y,r.w,REG,21,WHITE,"Your landing pod is silent. Dig into Nacre, rebuild the Hub and send a signal home. Every machine starts with material you can mine.");
    }
    y+=87;
    text(c,x,y,BOLD,15,CYAN,"WORLD SEED");y+=26;
    Rect field={x,y,r.w-156,45};
    panel_box(c,field,UI_DARK,a->editing?GOLD:UI_EDGE);
    textf(c,x+15,y+10,MONO,21,WHITE,"%s%s",a->seed_edit,a->editing?"_":"");
    if(click(a,field))a->editing=true;
    else if(a->in.lc)a->editing=false;
    if(button(a,(Rect){x+r.w-145,y,145,45},"Randomize",MUTED,false)){
        a->seed=scramble((uint32_t)SDL_GetPerformanceCounter()^a->seed);
        snprintf(a->seed_edit,sizeof(a->seed_edit),"%u",a->seed);
    }
    y+=67;
    const char *hint=sandbox?"X   Materials     /     W A S D   Camera     /     Right mouse   Erase":"A D   Move      /      Space   Fly      /      Left mouse   Dig      /      G   Guide";
    fit(c,x,y,r.w,BOLD,18,MUTED,hint);
    bool used=a->slots[sandbox?1:0].present;
    int bottom=r.y+r.h;
    if(used){
        wrap(c,x,bottom-104,r.w,REG,17,GOLD,
            "This mode already has an autosave. Starting a world will replace it at the next autosave. Manual saves are kept.");
    }
    const char *name=a->confirm?"Start and replace autosave":sandbox?"Create sandbox":"Land on Nacre";
    if(action(a,(Rect){x,bottom-50,r.w,50},name,GOLD,true)||(!a->editing&&key(a,SDL_SCANCODE_RETURN))){
        if(used&&!a->confirm){a->confirm=1;return;}
        unsigned long seed=strtoul(a->seed_edit,NULL,10);
        new_game(a,seed?(uint32_t)seed:2177,sandbox,a->choose,-1);
    }
}
static void labs_menu(App *a){
    Canvas *c=&a->screen;Rect r=menu_shell(a,988,min_i(710,c->h-50),"Laboratory");
    int x=r.x,y=r.y;
    const char *pages[]={"Matter & factories","Circuits & fields","Workshop","Mechanisms","Factory trials"};
    if(key(a,SDL_SCANCODE_TAB))a->lab_page=mod(a->lab_page+(a->in.shift?-1:1),COUNT(pages));
    for(int i=0;i<COUNT(pages);i++){
        if(button(a,(Rect){x+i*166,y,159,32},pages[i],i==4?CYAN:i==3?GREEN:i==2?GOLD:i?LILAC:CYAN,a->lab_page==i)){
            a->lab_page=i;a->selection=0;
        }
    }
    fit(c,x+836,y+5,r.w-836,REG,16,MUTED,"Tab  /  Enter");
    y+=43;
    if(a->lab_page==FIRST_PROCESS/10){
        a->selection=bound(a->selection,0,PROCESS_COUNT-1);
        if(key(a,SDL_SCANCODE_UP))a->selection=mod(a->selection-1,PROCESS_COUNT);
        if(key(a,SDL_SCANCODE_DOWN))a->selection=(a->selection+1)%PROCESS_COUNT;
        int h=(r.h-85)/PROCESS_COUNT;
        for(int j=0;j<PROCESS_COUNT;j++){
            int i=FIRST_PROCESS+j;
            const ProcessLab *p=processes+j;
            Rect row={x,y+j*h,r.w,h-7};
            if(over(a,row)&&(a->in.mx!=a->in.px||a->in.my!=a->in.py))a->selection=j;
            bool on=a->selection==j;
            panel_box(c,row,on?UI_HOVER:UI_SHEET,on?CYAN:UI_EDGE);
            int ph=min_i(89,row.h-8),u=x+ph*2+18,cy=row.y+row.h/2;
            lab_card(a,i,(Rect){x+5,cy-ph/2,ph*2,ph});
            textf(c,u,cy-28,MONO,16,GOLD,"%02d",i+1);
            fit(c,u+33,cy-31,r.w-2*ph-248,BOLD,22,on?CYAN:WHITE,p->name);
            wrap(c,u,cy-2,x+r.w-u-204,REG,16,MUTED,p->task);
            icon(c,p->product,x+r.w-179,cy-19,38);
            char goal[80];snprintf(goal,sizeof goal,"%d in crate",p->goal);
            text(c,x+r.w-132,cy-21,MONO,15,CYAN,goal);
            fit(c,x+r.w-132,cy+2,122,BOLD,16,WHITE,name_of(p->product));
            if(click(a,row)||(on&&key(a,SDL_SCANCODE_RETURN)&&!a->in.consumed)){
                if(a->started&&a->prefs.auto_save&&!save_slot(a,a->slot))return;
                new_game(a,2177,true,EMPTY,i);return;
            }
        }
        fit(c,x,r.y+r.h-26,r.w,REG,17,MUTED,"Sandbox supplies are included. Find these layouts in Plans to build them with your own materials in a campaign.");
        return;
    }
    if(key(a,SDL_SCANCODE_LEFT)||key(a,SDL_SCANCODE_RIGHT))a->selection^=1;
    if(key(a,SDL_SCANCODE_UP))a->selection=(a->selection+8)%10;
    if(key(a,SDL_SCANCODE_DOWN))a->selection=(a->selection+2)%10;
    int w=(r.w-14)/2,h=(r.h-85)/5;
    const Id icons[8]={M_CRYSTAL,M_PRISM,M_CU_MELT,M_CORAL,M_LAVA,M_MAGNET,M_AU,M_STARDUST};
    for(int j=0;j<10;j++){
        int i=j+10*a->lab_page;
        Rect row={x+(j%2)*(w+14),y+(j/2)*h,w,h-8};
        if(over(a,row)&&(a->in.mx!=a->in.px||a->in.my!=a->in.py))a->selection=j;
        bool selected=a->selection==j;
        Color accent=i>=30?GREEN:i<8?CYAN:i<10||i>=20?GOLD:LILAC;
        panel_box(c,row,selected?UI_HOVER:UI_SHEET,selected?accent:UI_EDGE);
        int zz=min_i(52,row.h-24),cy=row.y+row.h/2;
        int ph=min_i(row.h-10,84),left=14+ph*2;
        if(!lab_card(a,i,(Rect){row.x+6,cy-ph/2,ph*2,ph})){
            if(i<8||i>=10)icon(c,i<8?icons[i]:lab_brush(i),row.x+14,cy-zz/2,zz);
            else machine_art(c,i==8?B_CRUSHER:B_DRILL,row.x+14,cy-zz/2,zz,0,1,a->time,true,0);
            left=82;
        }
        char lab_id[40];
        snprintf(lab_id,sizeof(lab_id),"%02d  /  %s",i+1,i<8?"PARTICLES":i<10?"AUTOMATION":i<17?"CIRCUITS":i<20?"FIELDS":i<30?"WORKSHOP":i<34?"KINETICS":i<37?"SORTING":"LOOMS");
        text(c,row.x+left,cy-23,MONO,14,accent,lab_id);
        fit(c,row.x+left,cy-3,row.w-left-32,BOLD,22,WHITE,lab_title(i));
        if(selected)right_text(c,row.x+w-16,cy-12,BOLD,22,accent,">");
        if(click(a,row)||(selected&&key(a,SDL_SCANCODE_RETURN)&&!a->in.consumed)){
            if(a->started&&a->prefs.auto_save&&!save_slot(a,a->slot))return;
            new_game(a,2177,true,lab_terrain(i),i);
            return;
        }
    }
    fit(c,x,r.y+r.h-26,r.w,REG,17,MUTED,"The laboratory has its own autosave. Use a manual slot to keep an experiment before starting another.");
}
static void saves(App *a){
    Canvas *c=&a->screen;bool save=a->slot_action!=0;
    Rect area=menu_shell(a,748,628,save?"Save world":"Load world");
    for(int i=0;i<SLOTS;i++){
        int row=i<2?i:i==LAB_AUTO?2:i+1;
        Slot *s=&a->slots[i];Rect r={area.x,area.y+70*row,area.w,64};
        bool allowed=save?(i>=2&&i<LAB_AUTO):s->present;
        bool selected=a->confirm==i+1;
        panel_box(c,r,over(a,r)&&allowed?UI_HOVER:UI_SHEET,selected?GOLD:UI_EDGE);
        char slot[36];snprintf(slot,sizeof(slot),i==0?"Expedition auto":i==1?"Sandbox auto":i==LAB_AUTO?"Laboratory auto":"Slot %d",i-1);
        text(c,r.x+14,r.y+10,BOLD,18,allowed?CYAN:DIM,slot);
        if(s->present){
            textf(c,r.x+14,r.y+37,MONO,14,MUTED,"%llu h %02llu m",(unsigned long long)s->played/108000,
                (unsigned long long)(s->played/1800)%60);
            fit(c,r.x+184,r.y+9,310,BOLD,20,WHITE,s->name);
            textf(c,r.x+184,r.y+38,REG,16,MUTED,"%s    /    Seed %u",s->kind?"Sandbox":ages[s->tier],s->seed);
        }else text(c,r.x+184,r.y+22,REG,19,MUTED,"Empty");
        if(action(a,(Rect){r.x+r.w-160,r.y+16,144,38},save?(selected?"Overwrite":s->present?"Replace":"Save"):selected?"Confirm load":"Load",GOLD,allowed)){
            if(!selected&&((save&&s->present)||(!save&&a->started))){a->confirm=i+1;return;}
            if(save){if(save_slot(a,i)){a->page=RUNNING;chime(a->g,SND_SAVE);}}
            else load_slot(a,i);
            return;
        }
    }
    fit(c,area.x,area.y+489,area.w,REG,17,MUTED,save?"Manual saves are kept until you replace them.":"Loading another world discards any unsaved changes.");
}
static void slider(App *a,Rect r,const char *name,float *value){
    text(&a->screen,r.x,r.y+6,BOLD,18,WHITE,name);
    int x=r.x+156,y=r.y+16,w=r.w-234;
    if(over(a,(Rect){x-6,r.y,w+12,r.h})&&(a->in.left||a->in.lc))
        *value=(float)clamp((double)(a->in.mx-x)/w,0,1);
    bar(&a->screen,(Rect){x,y,w,6},*value,CYAN);
    box(&a->screen,x+(int)(*value*w)-3,y-4,7,14,WHITE);
    textf(&a->screen,x+w+16,r.y+6,MONO,16,MUTED,"%3d%%",(int)round(*value*100));
}
static void listen(App *a,int track,int seconds){
    if(!sound_select(a->assets,track,seconds)){a->theme_error=true;return;}
    a->theme=track;
    a->theme_error=false;
}

// The cue buttons line up with the five excerpts in the comparison film.
// They seek inside the same recording so returning to play keeps the music.
static void themes(App *a,Rect area){
    static const struct { const char *name,*notes;int icon,cue;Color ink; } tracks[]={
        {"Adaptive score","Changes with depth, daylight and nearby machines.",-B_SOLAR,0,CYAN},
        {"A Roof on Nacre","Quiet piano and strings at the landing site.",M_LEAF,28,0x80dfec},
        {"Copper Twins","Two metallic rhythms over a warm bass line.",-B_ASSEMBLER,75,0xffb276},
        {"Below the Blue Seam","A low flute and drops of water in a cave.",M_CRYSTAL,78,0x99b5ff},
        {"Rain Harp","Plucked strings and wood percussion in six-eight.",M_CORAL,20,0x90f6c8},
        {"Helios, First Light","Brass and arpeggios as the shipyard comes into view.",-B_FUSION,85,0xffda93}
    };
    _Static_assert(COUNT(tracks)==THEME_COUNT+1,"Every theme needs a title");
    Canvas *c=&a->screen;int x=area.x,y=area.y+54,w=area.w;
    slider(a,(Rect){x,y,w,37},"Music volume",&a->prefs.music);
    y+=48;
    int pitch=(area.y+area.h-y-39)/COUNT(tracks);
    Playing playing=sound_playing();
    for(int i=0;i<COUNT(tracks);i++){
        int cy=y+i*pitch+(pitch-5)/2;
        Rect card={x,y+i*pitch,w,pitch-5};
        bool on=a->theme==i;
        Color ink=tracks[i].ink;
        panel_box(c,card,on?mix(UI_DARK,ink,30):over(a,card)?UI_HOVER:UI_SHEET,on?ink:UI_EDGE);
        int size=min_i(46,card.h-9),icon_id=tracks[i].icon;
        if(icon_id<0)machine_art(c,-icon_id,x+15,cy-size/2,size,0,0,a->time,on&&!a->prefs.reduced,0);
        else icon(c,icon_id,x+15,cy-size/2,size);
        int u=x+size+31;
        fit(c,u,cy-26,w-405,BOLD,21,on?ink:WHITE,tracks[i].name);
        fit(c,u,cy+2,w-405,REG,16,MUTED,tracks[i].notes);
        Rect cue={x+w-133,cy-18,120,36};
        Rect play={x+w-232,cy-18,i?93:219,36};
        if(on&&i&&playing.id==i&&playing.duration){
            int secs=playing.elapsed;
            char time[24];snprintf(time,sizeof time,"%d:%02d",secs/60,secs%60);
            right_text(c,play.x-15,cy-11,MONO,16,ink,time);
            bar(c,(Rect){card.x+2,card.y+card.h-4,card.w-4,3},(float)secs/playing.duration,ink);
        }
        if(i){
            char label[40];int seconds=tracks[i].cue;
            snprintf(label,sizeof label,"Jump to %d:%02d",seconds/60,seconds%60);
            if(button(a,cue,label,ink,false)){listen(a,i,seconds);return;}
        }
        const char *label=i?(on?"Restart":"Play"):(on?"Playing":"Use adaptive score");
        if(button(a,play,label,ink,on)||click(a,card)){
            if(i||!on)listen(a,i,0);
            return;
        }
    }
    const char *hint=a->theme_error?"Could not load that recording. The previous selection is still active.":
        !a->prefs.volume?"Master volume is muted. Change it on Display & audio.":
        !a->prefs.music?"Music volume is muted.":
        "Jump to a highlight or play from the start. Your choice repeats in game and is saved on exit.";
    fit(c,x,area.y+area.h-30,w,REG,17,a->theme_error?GOLD:MUTED,hint);
}
static void settings(App *a){
    Canvas *c=&a->screen;
    Rect r=menu_shell(a,868,min_i(690,c->h-44),"Settings");
    const char *tabs[]={"Display & audio","Key bindings","Soundtrack"};
    int available=a->has_music?3:2;
    a->settings_tab=tab_buttons(a,(Rect){r.x,r.y,r.w,37},tabs,available,min_i(available-1,a->settings_tab));
    if(a->settings_tab==2){themes(a,r);return;}
    int y=r.y+59,x=r.x;
    if(a->settings_tab==0){
        slider(a,(Rect){x,y,r.w,37},"Master volume",&a->prefs.volume);
        slider(a,(Rect){x,y+44,r.w,37},"Music",&a->prefs.music);
        slider(a,(Rect){x,y+88,r.w,37},"Effects",&a->prefs.sfx);
        y+=157;
        bool *flags[]={&a->prefs.fullscreen,&a->prefs.vsync,&a->prefs.tips,&a->prefs.fps,&a->prefs.auto_save,&a->prefs.reduced,&a->prefs.grid,&a->prefs.auto_cell};
        const char *names[]={"Fullscreen","Vertical sync","Context hints","Performance display","Autosave","Reduce motion","Grid in new worlds","Use cell packs for flight"};
        for(int i=0;i<COUNT(flags);i++){
            int xx=x+(i%2)*(r.w+20)/2,yy=y+(i/2)*54;
            text(c,xx,yy+6,REG,19,WHITE,names[i]);
            if(button(a,(Rect){xx+r.w/2-129,yy,96,37},*flags[i]?"On":"Off",CYAN,*flags[i]))*flags[i]=!*flags[i];
        }
        text(c,x,y+229,BOLD,18,WHITE,"Starting zoom");
        for(int i=1;i<=6;i++){
            char caption[8];snprintf(caption,sizeof(caption),"%dx",i);
            if(button(a,(Rect){x+156+(i-1)*69,y+221,62,38},caption,CYAN,a->prefs.zoom==i))a->prefs.zoom=i;
        }
        fit(c,x,r.y+r.h-34,r.w,REG,17,MUTED,"Autosave writes once every 90 game seconds and on exit. You can zoom with the scroll wheel in game.");
    }else{
        int per=(settings_key_count()+2)/3,w=(r.w-28)/3;
        int step=min_i(42,(r.h-113)/per);
        for(int i=0;i<settings_key_count();i++){
            int xx=x+i/per*(w+14),yy=y+i%per*step;
            fit(c,xx,yy+7,w-102,REG,17,WHITE,action_name(i));
            if(button(a,(Rect){xx+w-98,yy,98,34},a->bind==i?"Press key":key_name(a,i),GOLD,a->bind==i))a->bind=i;
        }
        if(button(a,(Rect){x,r.y+r.h-50,176,39},"Restore defaults",CYAN,false))reset_keys(a);
        fit(c,x+203,r.y+r.h-42,r.w-217,REG,17,MUTED,"Select an action, then press a key. Escape cancels. Help shows the default keys.");
    }
}
static void pause_menu(App *a){
    Canvas *c=&a->screen;
    Rect r=menu_shell(a,466,573,"Time suspended");
    fit(c,r.x,r.y,r.w,BOLD,19,CYAN,a->g->s.p.sandbox?"Sandbox":ages[rank_of(a->g)]);
    textf(c,r.x,r.y+32,MONO,15,MUTED,"Seed %u     %d sites",a->seed,a->g->s.used);
    int y=r.y+71;
    const char *options[]={"Resume","Save world","Load world","Controls","Settings","Title screen","Quit game"};
    for(int i=0;i<COUNT(options);i++){
        Rect btn={r.x,y+i*55,r.w,46};
        bool hit=i?button(a,btn,options[i],WHITE,false):action(a,btn,options[i],GOLD,true);
        if(!hit)continue;
        switch(i){
        case 0:a->page=RUNNING;break;
        case 1:case 2:a->slot_action=i==1;read_slots(a);push_page(a,SAVES);break;
        case 3:a->page=RUNNING;open_panel(a,HELP);break;
        case 4:push_page(a,SETTINGS);break;
        case 5:exit_to_title(a);break;
        case 6:save_and_exit(a);break;
        }
        return;
    }
}
static void victory(App *a){
    Canvas *c=&a->screen;
    int x=c->w/2-323,y=c->h/2-182;
    shade(c,0,0,c->w,c->h,0x080e23,144);
    panel_box(c,(Rect){x,y,646,364},UI_BG,0x807061);
    center(c,(Rect){x,y+26,646,29},MONO,16,GOLD,"THE EIGHTH TRANSMISSION");
    center(c,(Rect){x,y+64,646,70},BOLD,54,WHITE,"Signal received");
    wrap(c,x+63,y+157,520,REG,22,WHITE,stages[7].story);
    textf(c,x+63,y+238,MONO,15,CYAN,"%d discoveries    %d machines    %d m deep",a->g->s.p.discovered,a->g->s.used,a->g->s.p.furthest);
    if(action(a,(Rect){x+63,y+285,242,49},"Build in orbit",GOLD,true)){a->page=RUNNING;open_panel(a,ORBIT);}
    if(button(a,(Rect){x+318,y+285,260,49},"Keep exploring",WHITE,false))a->page=RUNNING;
}
void menu(App *a){
    a->in.ui=true;
    switch(a->page){
        case START:front(a);break;
        case CHOOSE:choose_world(a);break;
        case EXPERIMENTS:labs_menu(a);break;
        case SETTINGS:settings(a);break;
        case SAVES:saves(a);break;
        case PAUSE:pause_menu(a);break;
        case ENDING:victory(a);break;
        default:break;
    }
}
