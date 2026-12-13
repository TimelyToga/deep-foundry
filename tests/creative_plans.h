#pragma once
// Included by diagnostics.c. The native self-test has its own empty save folder.
// Re-encode only the temporary crate and belt fixture with the original
// catalog bounds. Load it through the real library after the Sandbox check.
static int old_catalog_plan(App *a){
    typedef struct {
        char magic[8], name[44];
        uint32_t w,h,n,m,items,machines,recipes,checksum;
    } OldPlan;
    for(int slot=1;slot<=48;slot++){
        char path[2140];
        snprintf(path,sizeof path,"%s/plan-%02d.dat",a->folder,slot);
        FILE *f=fopen(path,"r+b");
        if(!f)continue;
        OldPlan h;
        if(fread(&h,sizeof h,1,f)!=1||memcmp(h.name,"Creative stock",15)||memcmp(h.magic,"TTSCH02",8)){
            fclose(f);continue;
        }
        h.machines=B_ELEVATOR;
        h.recipes=545;
        uint32_t sum=2166136261u;
        for(size_t i=0;i<offsetof(OldPlan,checksum);i++)
            sum=(sum^((const unsigned char *)&h)[i])*16777619u;
        for(int c;(c=fgetc(f))!=EOF;)sum=(sum^(unsigned char)c)*16777619u;
        h.checksum=sum;
        bool ok=!ferror(f)&&!fseek(f,0,SEEK_SET)&&fwrite(&h,sizeof h,1,f)==1;
        VERIFY(!fclose(f)&&ok);
        return 0;
    }
    return 1;
}
static int creative_plans_input(App *a){
    Game *g=a->g;
    int w=bound(a->screen.w-92,984,1184),h=bound(a->screen.h-80,616,812);
    int x=(a->screen.w-w)/2+22,bottom=(a->screen.h+h)/2-45;
    int list=bound((w-44)/4,224,270),right=x+w-44;
    new_game(a,2177,true,EMPTY,22);tap(a,SDL_SCANCODE_P);
    VERIFY(stock_count(building_at(g,80,0),M_LUMEN)==3000);
    modified(a,SDL_SCANCODE_C,KMOD_GUI);cell_tap(a,80,0);cell_tap(a,0,48);
    VERIFY(building_at(g,0,48)&&!stock_count(building_at(g,0,48),M_LUMEN));
    modified(a,SDL_SCANCODE_Z,KMOD_GUI);
    tap(a,SDL_SCANCODE_L);tap_at(a,x+36,bottom-65);tap_at(a,x+36,bottom-20);
    VERIFY(a->tool==SELECT&&a->panel==CLOSED);
    cell_tap(a,80,0);tap(a,SDL_SCANCODE_R);cell_tap(a,0,48);
    Building *b=building_at(g,0,48);
    VERIFY(b&&b->dir==2&&stock_count(b,M_LUMEN)==3000);
    modified(a,SDL_SCANCODE_Z,KMOD_GUI);
    VERIFY(!building_at(g,0,48)&&!inventory(g,M_LUMEN));
    modified(a,SDL_SCANCODE_Y,KMOD_CTRL);
    VERIFY(stock_count(building_at(g,0,48),M_LUMEN)==3000);

    // Archive a design available from the start of an expedition.
    new_game(a,2177,true,EMPTY,-1);tap(a,SDL_SCANCODE_P);
    Building *crate=place(g,B_CRATE,0,0,0,false),*belt=place(g,B_BELT,16,0,0,false);
    VERIFY(crate&&belt&&stock_add(crate,P_PLATE,4)==4&&stock_add(belt,M_COAL,3)==3);
    belt->slots[0]=(Stack){M_COAL,2};belt->filter=M_COAL;
    tap(a,SDL_SCANCODE_L);tap_at(a,x+36,bottom-65);tap_at(a,x+36,bottom-20);
    pointer(a,sx(a,0),sy(a,0),true);pointer(a,sx(a,31),sy(a,15),false);
    VERIFY(a->tool==PASTE);
    tap(a,SDL_SCANCODE_L);tap_at(a,x+list+45,bottom-20);
    VERIFY(a->editing);
    snprintf(a->search,sizeof a->search,"Creative stock");tap(a,SDL_SCANCODE_RETURN);
    VERIFY(!a->modal);
    for(int i=0;i<2;i++){
        bool sandbox=i==0;
        if(!sandbox)VERIFY(!old_catalog_plan(a));
        new_game(a,2177,sandbox,EMPTY,-1);tap(a,SDL_SCANCODE_P);
        tap(a,SDL_SCANCODE_L);tap_at(a,right-80,bottom-20);
        VERIFY(a->tool==PASTE);
        cell_tap(a,24,8);
        crate=building_at(g,0,0);belt=building_at(g,16,0);
        VERIFY(crate&&belt&&!crate->ghost&&!belt->ghost&&belt->filter==M_COAL);
        VERIFY(stock_count(crate,P_PLATE)==(sandbox?4:0));
        VERIFY(belt->cargo.n==(sandbox?3:0)&&belt->slots[0].n==(sandbox?2:0));
        if(!sandbox)VERIFY(inventory(g,M_WOOD)==18);
        modified(a,SDL_SCANCODE_Z,KMOD_GUI);
        VERIFY(!inventory(g,P_PLATE)&&!inventory(g,M_COAL));
        if(!sandbox){
            VERIFY(inventory(g,M_WOOD)==32);
            g->s.p.amount[M_WOOD]=0;
            modified(a,SDL_SCANCODE_V,KMOD_CTRL);cell_tap(a,24,8);
            crate=building_at(g,0,0);belt=building_at(g,16,0);
            VERIFY(crate&&belt&&crate->ghost&&belt->ghost);
            VERIFY(!stock_count(crate,P_PLATE)&&!stock_count(belt,M_COAL));
        }
    }
    puts("Creative copies, saved machine stock, cargo, and paid expedition placement passed.");
    return 0;
}
