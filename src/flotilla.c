#include "flotilla.h"
#include "drones.h"

// Side views of the grabber, its escorts, and the smaller craft in the
// distance. Each hull faces right. The pod below the jaws is drawn separately.
static const Color enamel[128]={
    ['#']=0x0d1426,['.']=0x1a2841,[':']=0x344967,['s']=0x587896,
    ['i']=0x90b8c4,['p']=0xd7e1d5,['w']=0xfff6d9,['y']=0xffdc78,
    ['o']=0xe5622d,['b']=0x118b9b,['c']=0x34f5fa,['*']=0xd3ffff
};
typedef struct {int x,y,r,pod;const char *art;} Hull;
static const Hull carrier={
    11,5,4,5,
    "  ###          ###\n"
    "  #wy##       #pyy#\n"
    " #isyy#######wwppii##\n"
    "##wppp:::ipspi####csi#\n"
    "cc:::iwyyo#::#c****cb#\n"
    "*b#c*bpyo.#i:#cbbb::b#\n"
    "cc:::#::#s.si:..bb.:#\n"
    " #####i#s.:::#i###.#\n"
    "     #i#     #s#\n"
    "    #s#       #.#"
};
static const Hull hulls[]={
    {7,4,3,6,
     " ###    ###\n"
     " #yo#  #pyy#\n"
     " #wp###wwppp##\n"
     "##isiipis.##ci#\n"
     "c*bb:yo:.c**cb#\n"
     "##::sos:.bbc:#\n"
     "  ###i:::::##\n"
     "    #s#  #s#\n"
     "   #.#    #.#"},
    {5,3,2,5,
     " ##   ###\n"
     " #y###wpp#\n"
     "#ipiwpy#cc#\n"
     "*b:ss:#c*b#\n"
     " ###i:::##\n"
     "   ##   ##"},
    {3,1,1,2,
     " ##yp#\n"
     "ciis*c#\n"
     " #:::##"},
    {2,1,0,3," #pi#\nc:s*#\n .:."},
    {1,0,0,2,"ip.\nb:#"}
};

static void craft(Canvas *c,int x,int y,int dir,int depth,Color ore,double vx,double vy,int pulse){
    const Hull *h=depth<0?&carrier:&hulls[depth];
    int motor=x-dir*h->x;
    if(vx||vy){
        int n=depth<2?15-5*depth+pulse:10-depth;
        if(depth<2)glow(c,motor,y,7-depth,0x35efff,85);
        for(int k=n;k>0;k--){
            int u=motor-(int)round(vx*k),v=y-(int)round(vy*k);
            int a=248-k*221/n;
            if(depth<=0){
                int across=fabs(vy)>fabs(vx);
                dot(c,u+across,v+1-across,0x159eff,a*2/3);
                dot(c,u-across,v-1+across,0x2eeaff,a*2/3);
            }
            dot(c,u,v,k<=3?0xd3ffff:0x48eeff,a);
        }
    }
    if(ore){
        int r=h->r,v=y+h->pod;
        if(r>=2){
            glow(c,x,v,3*r,ore,122);
            box(c,x-r,v-1,2*r+1,4,enamel['#']);
            box(c,x-r+1,v-1,2*r-1,3,ore);
            box(c,x-r+1,v-1,2*r-1,1,mix(ore,WHITE,114));
            box(c,x-r+1,v+1,2*r-1,1,mix(ore,UI_BG,95));
            px(c,x-r+1,v,WHITE);
            if(r>2){
                px(c,x-r,v+1,CYAN);px(c,x+r,v+1,CYAN);
                px(c,x+1,v-1,ore);px(c,x+r-1,v,mix(ore,UI_BG,90));
            }
        }else if(r){
            box(c,x-1,v,3,2,enamel['#']);
            box(c,x-1,v,3,1,ore);
        }else px(c,x,v,mix(ore,WHITE,58));
    }
    int u=motor,v=y-h->y;
    for(const char *s=h->art;*s;s++){
        if(*s=='\n'){u=motor;v++;continue;}
        if(*s!=' ')px(c,u,v,enamel[(unsigned char)*s]);
        u+=dir;
    }
}

// Each group of eight has its own lead and a pair of trailing flights.
// Resolve every craft through 32. Above that add two groups per doubling
// and use progressively smaller distant formations to keep the mine visible.
typedef struct {int x,y,depth;} Formation;
static const Formation groups[]={
    {0,0,0},{-44,-21,1},{44,-21,1},{0,-40,2},
    {-68,2,1},{68,2,1},{-85,-39,2},{85,-39,2},
    {-43,-55,2},{43,-55,2},{-112,-14,2},{112,-14,2},
    {0,-69,2},{-75,-70,2},{75,-70,2},{-110,-57,2},
    {110,-57,2},{0,-88,2}
};
static const Formation ranks[]={
    {0,0,0},{-16,-8,1},{16,-8,1},{-29,-14,2},{29,-14,2},
    {-10,8,2},{10,8,2},{0,-19,2}
};
static int symbols(int drones){
    if(drones<=32)return drones;
    int n=32;
    for(int step=32;step<drones&&n<COUNT(ranks)*COUNT(groups);step*=2){
        int extra=min_i(drones-step,step);
        n+=(16*extra+step-1)/step;
    }
    return n;
}

// Momentary pickup or discharge at the actual cut or assigned depot.
static void transfer(Canvas *c,int x,int y,Color ore,double t,bool collect){
    Color light=mix(ore,WHITE,125);
    int v=y-3-(int)round((collect?t:1-t)*9);
    glow(c,x,y,11,ore,130);
    for(int k=-1;k<=1;k++){
        int u=x+4*k;
        for(int h=0;h<12;h++)
            dot(c,u-k*h/5,y-h,light,136-h*7);
        box(c,u,v+abs(k),2,2,light);
        px(c,u,v+abs(k),WHITE);
    }
    int r=3+(int)(t*9);
    for(int k=-r;k<=r;k++)dot(c,x+k,y,light,220-abs(k)*12);
    px(c,x-r,y-1,WHITE);px(c,x+r,y-1,WHITE);
}

static void draw_wing(App *a,int i,const Building *b){
    const Game *g=a->g;
    const Progress *p=&g->s.p;
    const Wing *w=&p->wings[i];
    int state=g->wing_status[i];
    bool loaded=w->cargo>0;
    bool live=b->fraction&&!b->disabled&&(state==W_MINING||state==W_FLY||
        state==W_GRID||state==W_READY||state==W_SEARCH);
    bool searching=!loaded&&state==W_SEARCH;
    if(!loaded){
        if(!live||w->hold)return;
        if(!searching&&(state!=W_READY||!w->recovered))return;
    }

    // One turn per MAX_MARKS ticks. Brownouts keep a fraction of the paid
    // turn across service boundaries. Never advance the route on wall time.
    bool motion=live&&!a->prefs.reduced;
    double sub=motion&&!a->paused?clamp(a->accum,0,1):0;
    double ticks=(p->elapsed%MAX_MARKS+MAX_MARKS-i)%MAX_MARKS+sub;
    double paid=(p->wing_power[i]+sub*b->fraction)/(100.*MAX_MARKS);
    // A full grid can have nearly a turn of surplus from the search.
    // Spend a complete service interval in flight even then.
    double turn=live&&b->fraction==100&&state!=W_GRID?ticks/MAX_MARKS:clamp(paid,0,1);
    double flight=loaded?max_i(w->flight,1):1;
    double done=loaded?clamp(flight-w->travel+turn,0,flight):turn;
    // Spend part of the first and last service turns hovering for transfer.
    double t=clamp((done-.12)/(flight-.24),0,1);
    if(flight==1)t=t*t*(3-2*t);
    double f=loaded?1-t:t;
    if(searching)f=1;
    // In reduced motion keep the fleet at its depot. Only the pods change.
    if(a->prefs.reduced)f=0;

    Canvas *c=&a->view;
    Mark m=g->s.marks[i];
    Point q=w->source;
    if(searching||(!loaded&&(llabs(q.x-m.x)>p->mark_radius[i]||llabs(q.y-m.y)>p->mark_radius[i])))
        q=(Point){m.x,m.y};
    double home_x=b->x+8-a->cam.left,home_y=b->y-a->cam.top;
    double dx=q.x-b->x-8,dy=q.y-b->y;
    double ax=home_x+f*dx,ay=home_y+f*dy;
    if(ax< -220||ax>c->w+220||ay< -60||ay>c->h+180)return;
    Color ore=tint_of(mined(w->raw));
    bool pickup=loaded&&state==W_MINING&&done<.23;
    bool drop=loaded&&w->travel&&flight-done<.23&&state!=W_GRID;
    if(motion&&(pickup||drop)){
        double x=home_x+(pickup?dx:0),y=home_y+(pickup?dy:0);
        if(x>=-16&&x<c->w+16&&y>=-16&&y<c->h+16)
            transfer(c,(int)x,(int)y,ore,(pickup?done:done-flight+.23)/.23,pickup);
    }

    // Bow the route sideways on a steep climb. Trails follow the tangent.
    double bend=f*(1-f)*4;
    double bx=fabs(dx)<fabs(dy)?(dx<0?-1:1)*(loaded?16:-12):0;
    double by=bx?-7:loaded?-20:-6;
    double vx=dx+bx*(4-8*f),vy=dy+by*(4-8*f);
    int dir=a->prefs.reduced?1:(dx<0?-1:1)*(loaded?-1:1);
    double speed=motion&&!searching&&t>0&&t<1?(loaded?-1:1)/fmax(1,hypot(vx,vy)):0;
    double phase=done*6.283185307;
    double drift_x=motion?.035*clamp(c->w*.5-ax,-140,140):0;
    double drift_y=motion?.035*clamp(c->h*.5-ay,-100,100):0;
    double bank=bend*(loaded?.07:-.07);
    int n=symbols(w->drones);
    // Show partial loads on group leaders first. One pod can represent
    // several carriers, but never display more pods than actual cargo.
    int pods=(n*w->cargo+w->drones-1)/w->drones;
    for(int j=n-1;j>=0;j--){
        int row=j/COUNT(ranks),seat=j%COUNT(ranks);
        Formation group=groups[row],rank=ranks[seat];
        int d=min_i(group.depth+rank.depth,COUNT(hulls)-1);
        double wave=motion?sin(phase+j*.91+i*2):0;
        double spacing=1.-.27*group.depth;
        double u=group.x+spacing*rank.x,v=group.y+spacing*rank.y;
        // The more distant formations spread out in cruise and converge
        // above the landing pad. Limit parallax to the vicinity of the wing.
        double x=ax+bx*bend+u*(1+.25*bend)-v*bank+group.depth*drift_x;
        double y=ay+by*bend-15+v*(1+.20*bend)+u*bank+group.depth*drift_y+wave;
        if(x< -36||x>c->w+36||y< -28||y>c->h+28)continue;
        if(!d&&w->drones>=512)d=-1;
        else if(d==1&&!seat&&w->drones>=128)d=0;
        int position=row+seat*(n/COUNT(ranks))+min_i(seat,n%COUNT(ranks));
        bool carrying=position<pods;
        craft(c,(int)round(x),(int)round(y),dir,d,carrying?ore:0,vx*speed,vy*speed,(int)(wave*2));
    }
}

void flotilla_draw(App *a){
    const Game *g=a->g;
    if(!g->s.p.tech[T_DRONES]||g->s.p.sandbox)return;
    for(int i=0;i<MAX_MARKS;i++){
        int k=g->wing_dock[i];
        if(!g->s.p.wings[i].drones||k<0||k>=g->s.used)continue;
        const Building *b=&g->s.buildings[k];
        if(b->kind==B_DEPOT&&!b->ghost)draw_wing(a,i,b);
    }
}
