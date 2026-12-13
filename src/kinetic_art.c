#include "kinetic_art.h"

// All offsets are in pixels relative to an east-facing device. The sample
// positions, clock and moving row rotate together, but text stays upright.
typedef struct {
    App *a;
    int x,y,pitch,d;
} Grid;

static Rect square(Grid g,double f,double s){
    int n=g.pitch;
    int x=g.x+(int)round(n*(dx[g.d]*f-dy[g.d]*s));
    int y=g.y+(int)round(n*(dy[g.d]*f+dx[g.d]*s));
    return (Rect){x-n/2+1,y-n/2+1,n-2,n-2};
}

static void tile(Grid g,double f,double s,Id id,Color ink,const char *label){
    Rect t=square(g,f,s);
    Canvas *c=&g.a->screen;
    int x=t.x+t.w/2,y=t.y+t.h/2;
    box(c,t.x,t.y,t.w,t.h,mix(UI_DARK,ink,id?65:17));
    border(c,t.x,t.y,t.w,t.h,ink);
    if(label)center(c,t,MONO,min_i(t.h-2,23),ink,label);
    else if(id)icon(c,id,t.x+1,t.y+1,t.w-2);
    if(over(g.a,t)){
        int east=(int)round((double)(x-g.x)/g.pitch),south=(int)round((double)(y-g.y)/g.pitch);
        tip(g.a,id?name_of(id):"Leave empty","From device    X %+d    Y %+d",east,south);
    }
}

static void arrow(Canvas *c,Rect t,int d,Color ink){
    int x=t.x+t.w/2,y=t.y+t.h/2,n=t.w/4;
    for(int i=-n;i<=n;i++){
        int r=n-abs(i)-n/2;
        box(c,x+dx[d]*r-dy[d]*i-1,y+dy[d]*r+dx[d]*i-1,3,3,ink);
    }
}

static Grid backdrop(App *a,Rect r,int d,bool frozen,bool stroke){
    Canvas *c=&a->screen;
    int span=frozen?10:stroke?6:5;
    int pitch=min_i(min_i(r.w-14,r.h-14)/span,54);
    // Center the full layout including the empty destination of a stroke.
    int mid=stroke?pitch*3/2:0,ice=frozen?pitch*7/2:0;
    Grid g={a,r.x+r.w/2-dx[d]*mid-dy[d]*ice,r.y+r.h/2-dy[d]*mid+dx[d]*ice,pitch,d};
    Rect save=c->clip;
    clip(c,r);
    for(int x=r.x+mod(g.x-pitch/2-r.x,pitch);x<r.x+r.w;x+=pitch)
        box(c,x,r.y,1,r.h,0x1a2c3d);
    for(int y=r.y+mod(g.y-pitch/2-r.y,pitch);y<r.y+r.h;y+=pitch)
        box(c,r.x,y,r.w,1,0x1a2c3d);
    glow(c,g.x,g.y,2*pitch,CYAN,33);
    if(frozen){
        Rect t=square(g,0,-8);
        int x=t.x+t.w/2,y=t.y+t.h/2;
        glow(c,x,y,5*pitch,CYAN,38);
        ring(c,x,y,5*pitch,0x295162);
        for(int i=2;i<=7;i++){
            Rect u=square(g,0,-i);
            disk(c,u.x+u.w/2,u.y+u.h/2,2,0x3c6878);
        }
        tile(g,0,-8,M_STASIS,CYAN,NULL);
    }
    c->clip=save;
    return g;
}

// The list of brushes remains fixed as the example alternates between inputs.
typedef struct {
    Rect area;
    int n;
    Id parts[6];
    int count;
} Key;
static void part(Key *k,Id id){
    for(int i=0;i<k->count;i++)if(k->parts[i]==id)return;
    if(k->count<COUNT(k->parts))k->parts[k->count++]=id;
}
static void legend(Canvas *c,Key *key,Id id,Color ink,const char *name,const char *value){
    Rect r=key->area;
    int h=r.h/7,y=r.y+h*key->n++;
    if(id){
        int size=min_i(h-2,25);
        icon(c,id,r.x,y+(h-size)/2,size);
    }
    int x=r.x+(id?30:0);
    int end=r.x+r.w;
    if(value){
        right_text(c,end,y+(h-16)/2-1,BOLD,16,ink,value);
        end-=width(BOLD,16,value)+6;
    }
    fit(c,x,y+(h-17)/2-1,end-x,BOLD,17,value?WHITE:ink,name);
}
static Id parts_list(App *a,Rect r,Key *k,bool pair){
    Canvas *c=&a->screen;
    box(c,r.x,r.y,r.w,1,UI_EDGE);
    text(c,r.x,r.y+10,BOLD,15,MUTED,"EXAMPLE PARTS");
    int n=k->count;
    if(!n)return M_AIR;
    int cols=n==4?2:min_i(3,n),rows=(n+cols-1)/cols;
    int w=(r.w+5)/cols,h=min_i(55,(r.h-35)/rows);
    for(int i=0;i<n;i++){
        Id id=k->parts[i];
        Rect t={r.x+i%cols*w,r.y+36+i/cols*h,w-5,h-5};
        bool hover=over(a,t);
        panel_box(c,t,hover?UI_HOVER:UI_SHEET,hover?CYAN:UI_EDGE);
        int size=min_i(t.h-4,36);
        bool sample=pair&&i>=2;
        icon(c,id,t.x+(t.w-size)/2+7*sample,t.y+(t.h-size)/2,size);
        if(sample)textf(c,t.x+5,t.y+t.h/2-10,MONO,16,i<4?BLUE:GREEN,"%c",'A'+i-2);
        if(hover)tip(a,name_of(id),a->g->s.p.sandbox||inventory(a->g,id)?
            "Equip this part with a single pixel brush.":"Find this part in the expedition.");
        if(click(a,t))return id;
    }
    int y=r.y+36+rows*h;
    if(r.y+r.h-y>=65)wrap(c,r.x,y+4,r.w,REG,16,MUTED,"Click a part to equip it or find its source.");
    return M_AIR;
}

static int example_controls(App *a,Rect r){
    // focus is local to this panel. Reduced motion defaults to the first frame.
    int choice=a->focus?a->focus-1:a->prefs.reduced?1:0;
    const char *states[]={"Loop","Before","After"};
    int w=(r.w+4)/3;
    for(int i=0;i<3;i++){
        Rect b={r.x+i*w,r.y+r.h+10,w-4,30};
        if(button(a,b,states[i],CYAN,choice==i)){a->focus=i+1;choice=i;}
    }
    return choice;
}

Id kinetic_example(App *a,Rect board,Rect parts,Cell device){
    Canvas *c=&a->screen;
    int d=circuit_facing(device),mode=circuit_setting(device);
    bool loom=device.id==M_COPY,stroke=!loom&&mode<=PUMP_SHUTTLE;
    bool sort=!loom&&!stroke,pair=loom&&mode==LOOM_PAIR,react=loom&&mode==LOOM_REACT;
    bool paid=loom&&!pair&&!a->g->s.p.sandbox;
    const char *dirs[]={"East","South","West","North"};
    const char *front=dirs[d],*back=dirs[(d+2)&3],*left=dirs[(d+3)&3],*right=dirs[(d+1)&3];
    panel_box(c,board,UI_DARK,UI_EDGE);
    int divider=board.x+board.w*53/100;
    Rect field={board.x+3,board.y+3,divider-board.x-3,board.h-6};
    box(c,divider,board.y+1,board.x+board.w-divider-1,board.h-2,UI_SHEET);
    Key key={.area={divider+12,board.y+8,board.x+board.w-divider-24,board.h-58}};
    int choice=example_controls(a,key.area);
    double time=choice?choice-1:fmod(a->time/2.8,1);
    bool alternate=!choice&&fmod(a->time/2.8,2)>=1;
    double t=clamp((time-.38)*4,0,1);
    t=t*t*(3-2*t);
    bool after=t>=.5;
    Grid g=backdrop(a,field,d,sort||pair,stroke);
    tile(g,0,0,device.id,loom?LILAC:CYAN,NULL);
    CircuitPart layout[CIRCUIT_KIT];
    int count=circuit_kit(device,a->g->s.p.sandbox,layout);
    bool casing=false;
    for(int i=0;i<count;i++)if(layout[i].id==M_INSULATOR){
        tile(g,layout[i].forward,layout[i].right,M_INSULATOR,0x648eae,NULL);
        casing=true;
    }
    bool clock=!loom||mode!=LOOM_COPY;
    if(clock){
        part(&key,M_CELL);
        int f=stroke?-1:0,s=stroke?0:loom?1:-1;
        tile(g,f,s,M_CELL,GOLD,NULL);
        double flash=clamp((time-.20)*6,0,1);
        if(flash>0&&flash<1){
            Rect q=square(g,f*(1-flash),s*(1-flash));
            int x=q.x+q.w/2,y=q.y+q.h/2;
            glow(c,x,y,g.pitch,GOLD,145);
            disk(c,x,y,4,GOLD);disk(c,x,y,2,WHITE);
        }
    }
    if(paid&&!after)tile(g,0,-1,M_STARDUST,GOLD,NULL);
    legend(c,&key,0,after?GREEN:BLUE,"PIXEL LAYOUT",after?"AFTER":"BEFORE");
    if(clock)legend(c,&key,M_CELL,GOLD,"Pulse",stroke?back:loom?right:left);
    else legend(c,&key,0,GOLD,"Automatic","3 ticks");
    if(sort||pair){
        part(&key,M_STASIS);
        char pos[32];snprintf(pos,sizeof pos,"8 %s",left);
        legend(c,&key,M_STASIS,CYAN,"Time ice",pos);
        snprintf(pos,sizeof pos,"7 %s",left);
        legend(c,&key,0,CYAN,"Sample row",pos);
    }
    if(stroke){
        bool pull=mode==PUMP_PULL||(mode==PUMP_SHUTTLE&&alternate);
        Id row[]={M_PLASTEEL,M_GLASS,M_SPONGE};
        int dir=pull?(d+2)&3:d;
        for(int i=1;i<=4;i++)tile(g,i,0,0,0x496682,NULL);
        for(int i=0;i<COUNT(row);i++){
            part(&key,row[i]);
            tile(g,1+i+(pull?1-t:t),0,row[i],BLUE,NULL);
            legend(c,&key,row[i],BLUE,name_of(row[i]),NULL);
        }
        for(int i=1;i<=4;i++)arrow(c,square(g,i,-1),dir,CYAN);
        legend(c,&key,0,MUTED,"Leave one pixel empty",NULL);
        legend(c,&key,0,CYAN,pull?"Pull one":"Push one",pull?back:front);
    }else if(sort){
        Id sample=M_SAND,match=M_SAND,other=M_WATER;
        if(mode==PUMP_FAMILY){sample=M_CU;match=M_CU_DUST;}
        if(mode==PUMP_HEAT){sample=M_WATER;match=M_STEAM;other=M_SNOW;}
        part(&key,sample);part(&key,match);part(&key,other);
        Id input=alternate?other:match;
        Color output=alternate?LILAC:GREEN;
        tile(g,1,-7,sample,CYAN,NULL);
        tile(g,-1,0,0,BLUE,NULL);
        tile(g,1,0,0,GREEN,NULL);arrow(c,square(g,1,0),d,GREEN);
        tile(g,0,1,0,LILAC,NULL);arrow(c,square(g,0,1),(d+1)&3,LILAC);
        if(after)tile(g,!alternate,alternate,input,output,NULL);
        else tile(g,-1,0,input,BLUE,NULL);
        char offset[20],sample_text[48],input_text[48];
        snprintf(offset,sizeof offset,"1 %s",front);
        if(mode==PUMP_HEAT){
            snprintf(sample_text,sizeof sample_text,"%s  %d C",name_of(sample),mat[sample].temp);
            snprintf(input_text,sizeof input_text,"%s  %d C",name_of(input),mat[input].temp);
        }
        legend(c,&key,sample,CYAN,mode==PUMP_HEAT?sample_text:name_of(sample),offset);
        legend(c,&key,input,BLUE,mode==PUMP_HEAT?input_text:name_of(input),back);
        legend(c,&key,0,output,alternate?"Other":"Match",alternate?right:front);
    }else if(pair){
        const Id samples[]={M_AMETHYST,M_GLASS,M_RUBY,M_SAPPHIRE};
        const char *labels[]={"A","B","C","D"};
        for(int i=0;i<4;i++)tile(g,i-2+(i>=2),-7,samples[i],i<2?BLUE:GREEN,labels[i]);
        for(int i=0;i<2;i++){
            int j=i+2*after;
            tile(g,2*i-1,0,samples[j],after?GREEN:BLUE,labels[j]);
        }
        legend(c,&key,0,BLUE,"A + B","Inputs");
        legend(c,&key,0,GREEN,"C + D","Products");
        legend(c,&key,0,GOLD,"A to C    /    B to D",NULL);
        for(int i=0;i<4;i++)part(&key,samples[i]);
    }else{
        if(paid){
            part(&key,M_STARDUST);
            legend(c,&key,M_STARDUST,GOLD,"Stardust",left);
        }
        Id first=react?M_WATER:M_AMETHYST,second=react?M_LIME:first;
        part(&key,first);part(&key,second);
        Id out1=first,out2=first;
        int rule=contact[first][second];
        if(react&&rule){
            const Reaction *rx=&reactions[abs(rule)-1];
            out1=rule>0?rx->outA:rx->outB;
            out2=rule>0?rx->outB:rx->outA;
        }
        tile(g,-1,0,after?out1:first,after&&react?GREEN:BLUE,NULL);
        tile(g,1,0,after?out2:react?second:0,after?GREEN:BLUE,NULL);
        legend(c,&key,first,BLUE,name_of(first),back);
        if(react){
            legend(c,&key,second,BLUE,name_of(second),front);
            legend(c,&key,out1,GREEN,name_of(out1),back);
            legend(c,&key,out2,GREEN,name_of(out2),front);
        }else{
            if(!after)arrow(c,square(g,1,0),d,CYAN);
            legend(c,&key,0,GREEN,"Copy",front);
            legend(c,&key,0,MUTED,"Keep outlet clear",NULL);
        }
        if(!paid)legend(c,&key,0,MUTED,"No stardust needed",NULL);
    }
    if(casing)part(&key,M_INSULATOR);
    return parts_list(a,parts,&key,pair);
}
