#include "experiment.h"
#include <inttypes.h>

static const Color colors[]={CYAN,GOLD,LILAC,GREEN};
static const int windows[]={2,8,30,120};
static const char *metric[]={"Pulse","Temp","Speed","Present","Signal","Running","Contents","Made","Grid"};
static bool digital(int m){return m==CHARGE||m==PRESENCE||m==SIGNAL||m==BUSY;}

int trace_read(const Trace *t,uint64_t tick){
    return !t->valid||tick<t->first||tick>t->last?TRACE_GAP:t->samples[tick%TRACE_TICKS];
}
static void record_value(Trace *t,uint64_t tick,int value){
    if(!t->valid||(tick!=t->last+1&&tick!=t->last))t->first=tick;
    if(tick-t->first>=TRACE_TICKS)t->first=tick-TRACE_TICKS+1;
    t->valid=true;t->last=tick;t->samples[tick%TRACE_TICKS]=value;
}
static bool read_pixel(World *w,Point p,Cell *v){
    // Looking at a trace must never wake or page in a distant deposit.
    const Chunk *c=world_probe(w,div_floor(p.x,CH),div_floor(p.y,CH));
    if(!c||!c->c)return false;
    *v=c->c[index_in(p.x,p.y)];
    return true;
}
static void watch_pulses(App *a){
    PulseSamples *m=&a->g->w.pulses;
    PulseSamples old=*m;
    m->high=m->enabled=0;
    for(int i=0;i<CHANNELS;i++){
        Channel *ch=&a->experiment->channel[i];
        if(!ch->set||ch->mode!=CHARGE)continue;
        m->enabled|=1u<<i;
        m->x[i]=ch->cell.x;m->y[i]=ch->cell.y;
        for(int j=0;j<CHANNELS;j++)if((old.high&(1u<<j))&&
            old.x[j]==ch->cell.x&&old.y[j]==ch->cell.y)m->high|=1u<<i;
    }
}
static int pulse(const PulseSamples *m,Point p,Cell v){
    if(v.id==M_BEAM)return 1;
    for(int i=0;i<CHANNELS;i++)
        if((m->high&(1u<<i))&&m->x[i]==p.x&&m->y[i]==p.y)return 1;
    return 0;
}
static int measure(Game *g,const Channel *ch,const char **label){
    Point p=ch->cell;
    if(ch->machine){
        Building *b=building_at(g,p.x,p.y);
        if(!b||b->ghost){if(label)*label="No machine";return TRACE_GAP;}
        if(label)*label=machines[b->kind].name;
        if(ch->mode==SIGNAL)
            return (b->kind==B_SENSOR||b->kind==B_SWITCH)?!!b->signal:TRACE_GAP;
        if(ch->mode==BUSY)return b->status==WORKING&&!b->disabled;
        if(ch->mode==PRODUCTION)return b->made>(uint64_t)INT_MAX?INT_MAX:(int)b->made;
        if(ch->mode==GRID_LEVEL)return b->network>0&&b->network<=g->network_count?
            g->networks[b->network].percent:TRACE_GAP;
        int count=b->cargo.n;
        for(int k=0;k<STOCK;k++)count+=b->slots[k].n;
        return count;
    }
    Cell v;
    if(!read_pixel(&g->w,p,&v)){if(label)*label="Out of view";return TRACE_GAP;}
    if(label)*label=v.id?name_of(v.id):"Air";
    if(ch->mode==CHARGE)return pulse(&g->w.pulses,p,v);
    if(ch->mode==HEAT_READING)return v.id&&v.id!=M_FRAME?v.t:TRACE_GAP;
    if(ch->mode==SPEED_READING)return loose(v.id)||fluid(v.id)?(int)round(hypot(v.vx,v.vy)):0;
    return !!v.id;
}
static void value_text(char *str,size_t size,int mode,int value){
    if(value==TRACE_GAP)snprintf(str,size,"-");
    else if(digital(mode))snprintf(str,size,"%s",value?"HIGH":"LOW");
    else snprintf(str,size,"%d%s",value,mode==HEAT_READING?" C":mode==GRID_LEVEL?"%":"");
}
static void start_channel(App *a,Channel *ch,int mode){
    ch->mode=mode;ch->live.valid=ch->previous.valid=false;
    watch_pulses(a);
    record_value(&ch->live,a->g->s.p.elapsed,measure(a->g,ch,NULL));
}
void scope_bind(App *a,int i,Point point,int mode){
    Experiment *e=experiment_get(a);
    if(!e||i<0||i>=CHANNELS)return;
    Channel *ch=&e->channel[i];
    Building *b=building_at(a->g,point.x,point.y);
    ch->set=true;ch->cell=point;
    ch->machine=b&&!b->ghost;
    if(ch->machine){
        if(mode<SIGNAL||mode>GRID_LEVEL){
            int k=b->kind;
            mode=k==B_SENSOR||k==B_SWITCH?SIGNAL:k==B_CRATE||k==B_DEPOT?STOCK_LEVEL:BUSY;
        }
    }else if(mode<0||mode>SIGNAL-1){
        Cell v={0};read_pixel(&a->g->w,point,&v);
        mode=has(v.id,WIRE|PULSE)||v.id==M_THERMAL||v.id==M_BEAM||v.id==M_SUNSTONE?CHARGE:v.id?HEAT_READING:PRESENCE;
    }
    start_channel(a,ch,mode);
    if(e->trigger==i+1)e->trigger=0;
    e->placing=0;
}
void scope_restart(App *a,bool compare){
    Experiment *e=a->experiment;
    e->placing=e->trigger=0;e->stopped=0;
    watch_pulses(a);
    for(int i=0;i<CHANNELS;i++){
        Channel *ch=&e->channel[i];
        if(!ch->set)continue;
        if(compare&&ch->live.valid&&ch->live.last>e->start.elapsed)ch->previous=ch->live;
        if(!compare)ch->previous.valid=false;
        ch->live.valid=false;
        record_value(&ch->live,a->g->s.p.elapsed,measure(a->g,ch,NULL));
    }
}
void scope_tick(App *a){
    Experiment *e=a->experiment;
    uint64_t tick=a->g->s.p.elapsed;
    for(int i=0;i<CHANNELS;i++){
        Channel *ch=&e->channel[i];
        if(!ch->set)continue;
        int value=measure(a->g,ch,NULL);
        bool rise=tick&&value>0&&trace_read(&ch->live,tick-1)==0;
        record_value(&ch->live,tick,value);
        if(e->trigger==i+1&&rise&&digital(ch->mode)){
            e->trigger=0;e->stopped=tick;
            experiment_pause(a);
            notice(a->g,colors[i],"Paused on %c   /   Tick %" PRIu64,'A'+i,tick);
        }
    }
}

// Starting probes are suggestions only. The samples come from the same
// coordinates the player can point at, including after edits or a reset.
static void presets(App *a){
    static const struct {int lab;Point pt[4];int mode[4];} seed[]={
        {2,{{-82,57},{82,57},{-64,54},{100,54}},{HEAT_READING,HEAT_READING,HEAT_READING,HEAT_READING}},
        {22,{{-88,-8},{-16,8},{72,8},{88,8}},{SIGNAL,CHARGE,SIGNAL,STOCK_LEVEL}},
        {23,{{-53,-56},{24,-56},{-53,24},{24,24}},{CHARGE,SIGNAL,CHARGE,SIGNAL}},
        {26,{{0,-24},{24,-24},{40,-24},{136,-24}},{CHARGE,SIGNAL,PRODUCTION,STOCK_LEVEL}}
    };
    for(int j=0;j<COUNT(seed);j++)if(a->lab==seed[j].lab)
        for(int i=0;i<CHANNELS;i++)scope_bind(a,i,seed[j].pt[i],seed[j].mode[i]);
}
void scope_show(App *a,bool visible){
    Experiment *e=experiment_get(a);
    if(!e)return;
    e->visible=visible;e->placing=0;e->trigger=0;
    if(visible&&!e->seeded){
        e->seeded=true;
        presets(a);
    }
}

static void pins(App *a){
    Canvas *c=&a->screen;Experiment *e=a->experiment;
    for(int i=0;i<CHANNELS;i++){
        Channel *ch=&e->channel[i];
        if(!ch->set)continue;
        Point p=ch->cell;
        if(llabs(p.x-a->cam.left)>c->w||llabs(p.y-a->cam.top)>c->h)continue;
        int x=sx(a,p.x)+a->cam.zoom/2,y=sy(a,p.y)+a->cam.zoom/2;
        if(x<5||x>c->w-26||y<36||y>c->h-12)continue;
        Color co=colors[i];
        int h=i%2?1:-1;
        ring(c,x,y,6,UI_BG);ring(c,x,y,5,co);
        line(c,x+4,y+4*h,x+11,y+11*h,co);
        Rect label={x+8,y+17*h-9,17,18};
        panel_box(c,label,UI_BG,co);
        char name[2]={(char)('A'+i),0};
        center(c,label,BOLD,13,co,name);
    }
}
bool experiment_pointer(App *a){
    Experiment *e=a->experiment;
    if(!e)return false;
    Input *in=&a->in;
    if(e->release){
        e->release=in->left||in->right;
        if(e->release||in->lu||in->ru)return true;
    }
    if(!e->visible||!e->placing||a->ui_off)return false;
    if(in->ui||in->consumed||a->dragging)return true;
    if(in->rc){e->placing=0;e->release=true;return true;}
    int i=e->placing-1;
    Point p={cursor_x(a),cursor_y(a)};
    Canvas *c=&a->screen;
    int x=sx(a,p.x),y=sy(a,p.y);
    border(c,x-2,y-2,a->cam.zoom+4,a->cam.zoom+4,UI_BG);
    border(c,x-1,y-1,a->cam.zoom+2,a->cam.zoom+2,colors[i]);
    Cell v={0};read_pixel(&a->g->w,p,&v);
    Building *b=building_at(a->g,p.x,p.y);
    char s[142];
    snprintf(s,sizeof s,"%c   /   %s   /   %lld, %lld",'A'+i,b?machines[b->kind].name:name_of(v.id),(long long)p.x,(long long)p.y);
    int w=width(BOLD,16,s)+22;
    Rect label={bound(x+16,4,c->w-w-4),bound(y-39,3,c->h-35),w,30};
    panel_box(c,label,UI_BG,colors[i]);center(c,label,BOLD,16,WHITE,s);
    if(in->lc){
        scope_bind(a,i,p,-1);
        e->release=true;in->consumed=true;
    }
    return true;
}
static int ago(const Trace *t,uint64_t tick,int age){
    return tick<(uint64_t)age?TRACE_GAP:trace_read(t,tick-age);
}
static void envelope(const Trace *t,uint64_t tick,int n,int *lo,int *hi){
    if(!t->valid)return;
    for(int j=0;j<n;j++){
        int v=ago(t,tick,j);
        if(v!=TRACE_GAP){*lo=min_i(*lo,v);*hi=max_i(*hi,v);}
    }
}
static void plot(Canvas *c,Rect r,const Trace *t,uint64_t tick,int n,int lo,int hi,Color ink,bool step){
    if(!t->valid)return;
    int prev=-1,last=0;
    for(int j=n-1;j>=0;j--){
        int v=ago(t,tick,j);
        if(v==TRACE_GAP){prev=-1;continue;}
        int x=r.x+r.w-1-j*(r.w-1)/(n-1);
        int y=r.y+r.h-3-(int)round((r.h-6)*((double)v-lo)/((double)hi-lo));
        if(prev>=0){
            if(step){
                line(c,prev,last,x,last,ink);
                if(last!=y)line(c,x,last,x,y,ink);
            }else line(c,prev,last,x,y,ink);
        }else px(c,x,y,ink);
        prev=x;last=y;
    }
}
static void change_metric(App *a,int i){
    Experiment *e=a->experiment;
    Channel *ch=&e->channel[i];
    int mode=ch->mode+1;
    if(!ch->machine&&mode>SIGNAL-1)mode=CHARGE;
    if(ch->machine&&mode>GRID_LEVEL){
        Building *b=building_at(a->g,ch->cell.x,ch->cell.y);
        mode=b&&(b->kind==B_SENSOR||b->kind==B_SWITCH)?SIGNAL:BUSY;
    }
    if(e->trigger==i+1)e->trigger=0;
    start_channel(a,ch,mode);
}
static void row(App *a,int i,Rect r,int cursor,int n,int heat_min,int heat_max){
    Experiment *e=a->experiment;
    Canvas *c=&a->screen;
    Channel *ch=&e->channel[i];
    Color ink=colors[i];
    int x=r.x,y=r.y,w=r.w;
    char s[92];
    bool placing=e->placing==i+1;
    if(!ch->set){
        snprintf(s,sizeof s,"%c     %s",'A'+i,placing?"Pick a pixel or machine":"Add probe   +");
        if(button(a,(Rect){x,y+2,w,r.h-10},s,ink,placing))e->placing=placing?0:i+1;
        return;
    }
    uint64_t now=a->g->s.p.elapsed;
    int mode=ch->mode;
    const char *label;
    int value=measure(a->g,ch,&label);
    if(cursor>=0)value=ago(&ch->live,now,cursor);
    Rect pick={x,y,w-192,25},kind={x+w-188,y,91,25},remove={x+w-24,y,24,25};
    if(button(a,pick,"",ink,placing))e->placing=placing?0:i+1;
    fit(c,x+7,y+4,17,BOLD,15,ink,(char[]){'A'+i,0});
    fit(c,x+24,y+4,pick.w-29,BOLD,15,placing?ink:WHITE,placing?"Pick a point":label);
    if(over(a,pick))tip(a,label,"X %lld, Y %lld. Click to move probe %c. Right-click in the world to cancel.",
        (long long)ch->cell.x,(long long)ch->cell.y,'A'+i);
    if(button(a,kind,metric[mode],ink,false)){change_metric(a,i);return;}
    if(over(a,kind))tip(a,"Change measurement","%s",ch->machine?
        "Cycle through running state, stock, total made and grid supply. Sensors and switches also report signal.":
        "Cycle through emitted pulses, temperature in C, speed in cells per tick and presence of matter.");
    value_text(s,sizeof s,mode,value);
    if(value!=TRACE_GAP&&width(MONO,12,s)>66)count_text(s,sizeof s,value);
    right_text(c,x+w-30,y+4,MONO,width(MONO,15,s)>66?12:15,value==TRACE_GAP?MUTED:ink,s);
    if(button(a,remove,"x",MUTED,false)){
        ch->set=false;ch->live.valid=ch->previous.valid=false;
        watch_pulses(a);
        if(placing)e->placing=0;
        if(e->trigger==i+1)e->trigger=0;
        return;
    }
    if(over(a,remove))tip(a,"Remove probe","This leaves the machine or pixel in place.");
    Rect graph={x,y+28,w,r.h-35};
    bool binary=digital(mode);
    int lo=0,hi=mode==GRID_LEVEL?100:1;
    if(mode==HEAT_READING){lo=heat_min;hi=heat_max;}
    else if(!binary&&mode!=GRID_LEVEL){
        lo=INT_MAX;hi=INT_MIN;
        envelope(&ch->live,now,n,&lo,&hi);
        if(e->compare)envelope(&ch->previous,now,n,&lo,&hi);
        if(lo>hi){lo=0;hi=1;}
        else if(hi==lo){lo=0;hi=max_i(1,hi);}
    }
    Color dark=0x08121f;
    box(c,x,graph.y,w,graph.h,dark);
    for(int j=1;j<8;j++)box(c,x+w*j/8,graph.y,1,graph.h,0x162b40);
    box(c,x,graph.y+graph.h/2,w,1,0x182f42);
    if(e->compare)plot(c,graph,&ch->previous,now,n,lo,hi,mix(dark,ink,98),binary);
    plot(c,graph,&ch->live,now,n,lo,hi,ink,binary);
    if(cursor>=0)box(c,a->in.mx,graph.y,1,graph.h,WHITE);
    if(over(a,graph)&&cursor>=0){
        if(click(a,graph))experiment_pause(a);
        if(now>=(uint64_t)cursor){
            char title[88],current[30],previous[30];
            uint64_t t=now-(uint64_t)cursor;
            snprintf(title,sizeof title,"%c   /   %s   /   Tick %" PRIu64,'A'+i,metric[mode],t);
            value_text(current,sizeof current,mode,value);
            if(ch->previous.valid&&e->compare){
                int past=trace_read(&ch->previous,t);
                value_text(previous,sizeof previous,mode,past);
                tip(a,title,"This run   %s      Previous   %s",current,previous);
            }else tip(a,title,"Reading   %s      Click to pause",current);
        }
    }
}

static void next_trigger(Experiment *e){
    for(int i=e->trigger;i<CHANNELS;i++)if(e->channel[i].set&&digital(e->channel[i].mode)){
        e->trigger=i+1;return;
    }
    e->trigger=0;
}
void scope_panel(App *a,Rect r){
    Experiment *e=a->experiment;
    Canvas *c=&a->screen;Game *g=a->g;
    pins(a);
    if(e->right){
        r.x=c->w-15-r.w;
        r.y=a->tool==PAINT&&circuit_modes(a->material)?192:106;
    }
    int pitch=bound((c->h-r.y-218)/4,52,68);
    r.h=83+4*pitch;
    panel_box(c,r,0x0e1c2c,UI_EDGE);
    if(over(a,r))a->in.ui=true;
    int x=r.x+9,y=r.y+8,w=r.w-18;
    char s[90];
    snprintf(s,sizeof s,"%d s",windows[e->span]);
    Rect window={x+w-139,y,54,26},side={x+w-81,y,81,26};
    if(button(a,window,s,CYAN,false))e->span=(e->span+1)%COUNT(windows);
    if(over(a,window))tip(a,"Time window","Show the last 2, 8, 30 or 120 seconds. The scope takes 30 samples per simulation second.");
    if(button(a,side,e->right?"<  Left":"Right  >",MUTED,false))e->right=!e->right;
    if(over(a,side))tip(a,"Move scope","Keep the experiment visible on the other side of the screen.");
    int n=windows[e->span]*30;
    int cursor=-1;
    if(a->in.mx>=x&&a->in.mx<x+w&&a->in.my>=y+34&&a->in.my<y+34+4*pitch){
        int offset=a->in.my-y-34;
        if(offset%pitch>=28&&e->channel[offset/pitch].set)
            cursor=(int)round((x+w-1-a->in.mx)*(n-1.)/(w-1));
    }
    uint64_t now=g->s.p.elapsed;
    if(cursor>=0)snprintf(s,sizeof s,"-%.2f s   /   -%d t",cursor/30.,cursor);
    else if(e->placing)snprintf(s,sizeof s,"%c   /   Pick a point",'A'+e->placing-1);
    else if(e->start.valid&&now>=e->start.elapsed)snprintf(s,sizeof s,"Run   /   %.2f s",(now-e->start.elapsed)/30.);
    else snprintf(s,sizeof s,"Scope   /   %s",a->paused?"Paused":"Live");
    fit(c,x+1,y+2,w-143,BOLD,17,CYAN,s);
    y+=34;
    int lo=INT_MAX,hi=INT_MIN;
    bool reference=false,any=false;
    for(int i=0;i<CHANNELS;i++){
        Channel *ch=&e->channel[i];
        if(!ch->set)continue;
        reference|=ch->previous.valid;
        any|=digital(ch->mode);
        if(ch->mode==HEAT_READING){
            envelope(&ch->live,now,n,&lo,&hi);
            if(e->compare)envelope(&ch->previous,now,n,&lo,&hi);
        }
    }
    if(lo>hi){lo=0;hi=1;}
    else if(lo==hi){lo--;hi++;}
    for(int i=0;i<CHANNELS;i++)row(a,i,(Rect){x,y+i*pitch,w,pitch},cursor,n,lo,hi);
    y+=4*pitch+2;
    int half=(w-6)/2;
    Rect trigger={x,y,half,28},compare={x+half+6,y,w-half-6,28};
    if(e->trigger)snprintf(s,sizeof s,"Pause on %c",'A'+e->trigger-1);
    else snprintf(s,sizeof s,"Auto pause off");
    if(button(a,trigger,s,any?GOLD:DIM,e->trigger!=0))next_trigger(e);
    if(over(a,trigger))tip(a,"Pause on rising edge","%s",any?"Click to select a channel. Pause the first tick that it goes from low to high.":"Choose Pulse, Signal, Running or Present on a channel first.");
    if(button(a,compare,"Previous run",reference?LILAC:DIM,reference&&e->compare)&&reference)e->compare=!e->compare;
    if(over(a,compare))tip(a,"Compare two runs","Set start, play your experiment, then reset. A dim line shows the previous run at the same ticks. Keeps up to two minutes.");
}
