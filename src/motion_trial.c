#include "app.h"

// Run the real input, simulation, sprite and camera passes. Tracking the
// rendered visor catches animation offsets that a pose-only test misses.
#define CHECK(test) do { if(!(test)){ \
    fprintf(stderr,"Motion test failed at line %d: %s\n",__LINE__,#test);return false; \
} } while(0)

static Point helmet(App *a){
    Canvas *c=&a->screen;
    Point p={c->w,c->h};
    int w=24*a->cam.zoom+60,h=15*a->cam.zoom;
    for(int y=c->h/2-h;y<c->h/2+h;y++)for(int x=c->w/2-w;x<c->w/2+w;x++){
        if(c->pixels[x+y*c->w]!=0xeef0f6)continue;
        p.x=min_i((int)p.x,x);
        p.y=min_i((int)p.y,y);
    }
    return p;
}
static void course(App *a,int zoom,bool fast){
    new_game(a,2177,false,EMPTY,-1);
    a->in=(Input){0};
    a->ui_off=true;
    a->cam=(Camera){.zoom=zoom,.x=24,.y=-13};
    rect_cells(&a->g->w,-520,0,1050,4,M_STONE);
    if(fast){
        a->g->s.p.tech[T_JETS]=1;
        a->g->s.p.tech[T_MOTORS]=1;
        a->g->s.p.tech[T_GRAVITY]=1;
    }
}
static bool run(App *a,int hz,int zoom,bool fast,bool uneven){
    course(a,zoom,fast);
    a->prefs.reduced=fast;
    double last=38,time=0;
    int count=0;
    Point head={0};
    for(int i=0;time<1.85;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_A]=true;
        double dt=(uneven?(.6+(i*31%17)*.05):1.)/hz;
        time+=dt;
        frame(a,dt);
        const Robot *r=display_robot(a);
        CHECK(r->x<=last+.0001&&r->y==0&&r->grounded);
        last=r->x;
        if(time<1.0)continue;
        Point p=helmet(a);
        CHECK(p.x<a->screen.w&&p.y<a->screen.h);
        if(count){
            CHECK(p.x==head.x&&p.y==head.y);
            CHECK(fabs(last-a->g->s.bot.x+(1.-a->accum)*a->g->s.bot.vx)<.0001);
        }
        ++count;
        head=p;
    }
    CHECK(last<0&&count>20);
    for(int i=0;i<hz/2;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_A]=false;
        frame(a,1./hz);
        CHECK(display_robot(a)->x<=last+.0001);
        last=display_robot(a)->x;
    }
    for(int i=0;i<hz/3;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_D]=true;
        frame(a,1./hz);
        CHECK(display_robot(a)->x>=last-.0001);
        last=display_robot(a)->x;
    }
    printf("Motion: %d fps%s, zoom %d, %s, %d steady frames. Stop and reverse passed.\n",
           hz,uneven?" variable":"",zoom,fast?"upgraded":"landing",count);
    return true;
}

static bool landing_path(App *a){
    new_game(a,2177,false,PLANET,-1);
    a->in=(Input){.mx=256,.my=a->screen.h/2+45};
    a->prefs.reduced=false;
    Point last={0};
    for(int i=0;i<216;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_A]=i<153;
        if(i==91)++a->in.mx;
        frame(a,1./60);
        const Robot *r=display_robot(a);
        CHECK(r->grounded&&r->y==0);
        if(i>=60&&i<153){
            Point p=helmet(a);
            CHECK(p.x<a->screen.w&&p.y<a->screen.h);
            if(i>60)CHECK(last.x==p.x&&last.y==p.y);
            last=p;
        }
        if(i==60||i==128)CHECK(idle_pointer(a));
        if(i==91||i==215)CHECK(!idle_pointer(a));
    }
    CHECK(a->g->s.bot.x < -110);
    puts("Motion: walked to the clay on seed 2177. Steady helmet and idle pointer passed.");
    return true;
}
static bool hills(App *a){
    course(a,6,false);
    for(int x=-150;x<22;x++){
        int h=mod(22-x,84);
        rect_cells(&a->g->w,x,-min_i(h,84-h)/5,1,10,M_STONE);
    }
    int edges=0,old=0;
    for(int i=0;i<112;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_A]=true;
        frame(a,1./60);
        if(!a->g->s.bot.grounded)edges++;
        CHECK(display_robot(a)->grounded);
        Point p=helmet(a);
        CHECK(p.y<a->screen.h);
        if(i>=74&&i<94)CHECK(abs((int)p.y-old)<=1);
        old=(int)p.y;
    }
    CHECK(edges>4);
    // Thrust and real falls must still be visible.
    for(int i=0;i<15;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_A]=false;
        a->in.down[SDL_SCANCODE_SPACE]=true;
        frame(a,1./60);
    }
    CHECK(display_robot(a)->flight&&!display_robot(a)->grounded);
    for(int i=0;i<25;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_SPACE]=false;
        frame(a,1./60);
    }
    CHECK(!display_robot(a)->flight&&!display_robot(a)->grounded&&display_robot(a)->vy>0);
    return true;
}
static bool fast_flight(App *a){
    course(a,9,true);
    a->prefs.reduced=false;
    a->speed=3;
    int excursions=0;
    for(int i=0;i<75;i++){
        begin_input(a);
        a->in.down[SDL_SCANCODE_D]=i<35;
        a->in.down[SDL_SCANCODE_SPACE]=i<30;
        a->in.down[SDL_SCANCODE_S]=i>=30;
        frame(a,1./60);
        const Robot *r=display_robot(a);
        int z=a->cam.zoom;
        int x=(int)round((r->x-a->cam.x)*z+a->cam.center_x);
        int y=(int)round((r->y-a->cam.y)*z+a->screen.h*.5);
        if(x<10*z||x>a->screen.w-10*z||y<90+20*z||y>a->screen.h-100)excursions++;
    }
    printf("Motion: %d frames outside the play area during 4x flight at 9x zoom.\n",excursions);
    CHECK(excursions==0);
    return true;
}
static bool aiming(App *a){
    course(a,5,false);
    a->g->s.p.tech[T_HARVEST]=1;
    a->paused=true;
    begin_input(a);
    frame(a,0);
    int center=(int)round((38-a->cam.x)*5+a->cam.center_x);
    a->in.my=a->screen.h/2+116;
    a->in.mx=center-95;
    a->in.left=true;
    begin_input(a);frame(a,0);
    CHECK(!a->cam.aiming);  // held mouse, no world stroke
    a->g->s.bot.tool=2;
    begin_input(a);frame(a,0);
    CHECK(a->cam.aiming&&a->cam.aim_face==-1);
    for(int i=-9;i<=9;i+=3){
        a->in.mx=center+i;
        begin_input(a);frame(a,0);
        CHECK(a->cam.aim_face==-1);
    }
    a->in.mx=center+15;
    begin_input(a);frame(a,0);
    CHECK(a->cam.aim_face==1);
    return true;
}
static bool pan_and_restore(App *a){
    course(a,3,false);
    Game *g=a->g;
    g->s.p.tech[T_SONAR]=1;
    a->paused=true;
    begin_input(a);frame(a,0);
    double x=a->cam.x,y=a->cam.y;
    SDL_Event down={.button={.type=SDL_MOUSEBUTTONDOWN,.button=SDL_BUTTON_LEFT,.x=143,.y=191}};
    SDL_Event drag={.motion={.type=SDL_MOUSEMOTION,.x=158,.y=200}};
    SDL_Event up={.button={.type=SDL_MOUSEBUTTONUP,.button=SDL_BUTTON_LEFT,.x=173,.y=200}};
    begin_input(a);
    a->in.down[SDL_SCANCODE_V]=true;
    handle_input(a,&down);
    handle_input(a,&drag);
    frame(a,0);
    CHECK(a->cam.detached&&!a->dragging&&a->cam.x==x-5&&a->cam.y==y-3);
    begin_input(a);
    a->in.down[SDL_SCANCODE_V]=false;
    handle_input(a,&up);
    frame(a,0);
    CHECK(!a->in.middle&&!a->dragging&&a->cam.x==x-10&&a->cam.y==y-3);
    focus_camera(a,98021,-4554);
    CHECK(save_slot(a,3));
    CHECK(load_slot(a,3));
    begin_input(a);frame(a,1./60);
    CHECK(a->cam.detached&&a->cam.x==98021&&a->cam.y==-4554);
    begin_input(a);
    a->in.pressed[SDL_SCANCODE_ESCAPE]=true;
    frame(a,1./60);
    CHECK(!a->cam.detached&&fabs(a->cam.x-x)<.01&&fabs(a->cam.y-y)<.01);
    return true;
}

static bool pause_and_warp(App *a){
    course(a,4,false);
    begin_input(a);
    a->speed=3;
    a->in.down[SDL_SCANCODE_D]=true;
    frame(a,.125);
    CHECK(a->accum>=0&&a->accum<1);
    uint64_t tick=a->g->s.p.elapsed;
    double x=display_robot(a)->x,cx=a->cam.x;
    a->paused=true;
    begin_input(a);frame(a,1./60);
    CHECK(display_robot(a)->x==x&&a->cam.x==cx&&a->g->s.p.elapsed==tick);
    a->step=true;
    begin_input(a);frame(a,1./60);
    CHECK(display_robot(a)->x==a->g->s.bot.x&&a->g->s.p.elapsed==tick+1);
    warp(a->g,-315,0);
    begin_input(a);frame(a,1./120);
    CHECK(display_robot(a)->x==-315&&fabs(a->cam.x+315)<=14.01);
    return true;
}

static void wheel(App *a,float amount){
    SDL_Event e={.wheel={.type=SDL_MOUSEWHEEL,.preciseY=amount,.y=(int)amount}};
    begin_input(a);
    handle_input(a,&e);
    frame(a,1./120);
}
static bool trackpad(App *a){
    course(a,3,false);
    a->paused=true;
    begin_input(a);frame(a,0);
    for(int i=0;i<7;i++)wheel(a,.125f);
    CHECK(a->cam.zoom==3);
    wheel(a,.125f);
    CHECK(a->cam.zoom==4);
    CHECK(fabs((38-a->cam.x)*4-42)<.51);
    CHECK(fabs((-10-a->cam.y)*4-9)<.51);
    wheel(a,-1);
    CHECK(a->cam.zoom==3);
    a->in.shift=true;
    int radius=a->radius;
    for(int i=0;i<8;i++)wheel(a,-.125f);
    CHECK(a->radius==radius-1&&a->cam.zoom==3);
    a->in.shift=false;
    a->in.mx=137;a->in.my=201;
    a->g->s.p.tech[T_SONAR]=1;
    focus_camera(a,-33,-19);
    begin_input(a);frame(a,0);
    for(int i=0;i<16;i++){
        Pos x=a->wx,y=a->wy;
        wheel(a,i<6||i>=14?1:-1);
        CHECK(a->wx==x&&a->wy==y);
        CHECK(sx(a,x)<=a->in.mx&&sx(a,x+1)>a->in.mx);
        CHECK(sy(a,y)<=a->in.my&&sy(a,y+1)>a->in.my);
    }
    return true;
}

static bool horizon(App *a){
    new_game(a,2177,true,PLANET,-1);
    a->in=(Input){0};a->ui_off=true;a->paused=true;
    focus_camera(a,-400,-180);a->cam.zoom=5;
    a->cam.x+=fmod(a->screen.w*.5,5.)/5.;
    begin_input(a);frame(a,0);
    int w=a->screen.w,h=a->screen.h/3;
    size_t bytes=(size_t)w*h*sizeof(Color);
    Color *sky=malloc(bytes);
    CHECK(sky);
    memcpy(sky,a->screen.pixels,bytes);
    Pos left=a->cam.left;
    a->cam.x+=.6;
    begin_input(a);frame(a,0);
    int changes=0;
    for(int i=0;i<w*h;i++)changes+=sky[i]!=a->screen.pixels[i];
    free(sky);
    printf("Motion: %d sky pixels changed during a subcell pan.\n",changes);
    CHECK(left==a->cam.left&&changes==0);
    return true;
}
static bool light_grid(App *a){
    new_game(a,2177,true,EMPTY,-1);
    a->in=(Input){0};a->ui_off=true;a->paused=true;
    focus_camera(a,-72,-78);
    a->cam.zoom=4;
    rect_cells(&a->g->w,-122,-108,100,60,M_STONE);
    rect_cells(&a->g->w,-73,-79,2,2,M_PLASMA);
    Color first[33*33];
    int changes=0;
    for(int i=0;i<4;i++){
        a->cam.x=-72+i;a->cam.y=-78-i;
        begin_input(a);frame(a,0);
        for(int y=0;y<33;y++)for(int x=0;x<33;x++){
            Color v=a->screen.pixels[sy(a,y-94)*a->screen.w+sx(a,x-88)];
            if(!i)first[y*33+x]=v;
            else changes+=v!=first[y*33+x];
        }
    }
    printf("Motion: %d stationary cave cells changed as the camera moved.\n",changes);
    CHECK(!changes);
    return true;
}

int motion_trial(App *a){
    a->prefs.auto_save=false;
    int failures=0;
    failures+=!run(a,30,2,false,false);
    failures+=!run(a,60,3,false,false);
    failures+=!run(a,120,8,false,false);
    failures+=!run(a,90,5,true,true);
    failures+=!landing_path(a);
    failures+=!hills(a);
    failures+=!fast_flight(a);
    failures+=!aiming(a);
    failures+=!horizon(a);
    failures+=!light_grid(a);
    failures+=!trackpad(a);
    failures+=!pause_and_warp(a);
    failures+=!pan_and_restore(a);
    if(!failures)puts("Motion, camera, lighting, zoom and timing passed.");
    return !!failures;
}
