#include "app.h"
#include <stdarg.h>
#include <ctype.h>

void panel_box(Canvas *c,Rect r,Color fill,Color rim){
    int x=r.x,y=r.y,w=r.w,h=r.h;
    box(c,x,y+3,w,h-6,fill);box(c,x+3,y,w-6,h,fill);
    box(c,x+3,y,w-6,1,rim);box(c,x+3,y+h-1,w-6,1,rim);
    box(c,x,y+3,1,h-6,rim);box(c,x+w-1,y+3,1,h-6,rim);
    for(int i=1;i<4;i++){
        px(c,x+i,y+3-i,rim);px(c,x+w-1-i,y+3-i,rim);
        px(c,x+i,y+h-4+i,rim);px(c,x+w-1-i,y+h-4+i,rim);
    }
}
void label(Canvas *c,int x,int y,int w,const char *s,Color color){
    fit(c,x,y,w,BOLD,16,color,s);
}
void center(Canvas *c,Rect r,int face,int size,Color color,const char *s){
    while(size>13&&width(face,size,s)>r.w-8)size--;
    int n=width(face,size,s);
    fit(c,r.x+max_i(3,(r.w-n)/2),r.y+(r.h-size)/2-1,r.w-6,face,size,color,s);
}
void right_text(Canvas *c,int right,int y,int face,int size,Color color,const char *str){
    text(c,right-width(face,size,str),y,face,size,color,str);
}
void bar(Canvas *c,Rect r,float pct,Color color){
    box(c,r.x,r.y,r.w,r.h,0x28394c);
    int n=(int)round(r.w*clamp(pct,0,1));
    if(n>0)box(c,r.x,r.y,n,r.h,color);
}
bool click(App *a,Rect r){
    if(!over(a,r))return false;
    a->in.ui=true;
    if(!a->in.lc||a->in.consumed)return false;
    a->in.consumed=true;
    if(!a->headless)chime(a->g,SND_CLICK);
    return true;
}
bool button(App *a,Rect r,const char *s,Color tint_,bool selected){
    Canvas *c=&a->screen;
    bool on=over(a,r);
    Color edge=selected?tint_:on?mix(UI_EDGE,tint_,188):UI_EDGE;
    Color fill=selected?mix(UI_DARK,tint_,42):on?UI_HOVER:UI_SHEET;
    panel_box(c,r,fill,edge);
    center(c,r,BOLD,r.h>=38?19:16,selected?tint_:on?WHITE:mix(WHITE,tint_,58),s);
    return click(a,r);
}
bool action(App *a,Rect r,const char *s,Color color,bool enabled){
    bool on=enabled&&over(a,r);
    Color fill=enabled?(on?mix(color,WHITE,66):color):0x243447;
    panel_box(&a->screen,r,fill,enabled?mix(fill,WHITE,74):UI_EDGE);
    center(&a->screen,r,BOLD,r.h>=39?20:17,enabled?0x142031:DIM,s);
    return enabled&&click(a,r);
}
void tip(App *a,const char *title,const char *fmt,...){
    snprintf(a->title,sizeof(a->title),"%s",title?title:"");
    va_list args;va_start(args,fmt);
    vsnprintf(a->hint,sizeof(a->hint),fmt,args);va_end(args);
    a->tooltip_x=a->in.mx+17;a->tooltip_y=a->in.my+19;
}
void tooltip(App *a){
    if(!a->title[0]&&!a->hint[0])return;
    Canvas *c=&a->screen;
    int w=bound(max_i(width(BOLD,18,a->title),width(REG,17,a->hint))+28,140,350);
    int h=wrap(NULL,0,0,w-24,REG,17,WHITE,a->hint)+(a->title[0]?42:22);
    int x=min_i(a->tooltip_x,c->w-w-12),y=a->tooltip_y;
    if(y+h>=c->h-8)y-=h+32;
    if(y<4)y=4;
    shade(c,x+3,y+4,w,h,0x050815,145);
    panel_box(c,(Rect){x,y,w,h},0x0b1624,0x627486);
    if(a->title[0])fit(c,x+12,y+7,w-24,BOLD,18,GOLD,a->title);
    wrap(c,x+12,y+(a->title[0]?31:10),w-24,REG,17,WHITE,a->hint);
}
void scroll_bar(App *a,Rect r,int total,int visible,int *offset){
    int max=max_i(0,total-visible);*offset=bound(*offset,0,max);
    if(!max)return;
    if(over(a,r)){
        if(a->in.scroll)*offset=bound(*offset-a->in.scroll*max_i(1,visible/5),0,max);
        if(a->in.left&&a->in.mx>=r.x+r.w-10){
            int n=max_i(16,r.h*visible/total);
            *offset=bound((int)round((double)(a->in.my-r.y-n/2)*max/max_i(1,r.h-n)),0,max);
            a->in.consumed=true;
        }
    }
    int h=max_i(16,r.h*visible/total);
    box(&a->screen,r.x+r.w-5,r.y,4,r.h,0x253648);
    box(&a->screen,r.x+r.w-5,r.y+(r.h-h)*(*offset)/max,4,h,over(a,r)?CYAN:0x70869a);
}
void search_field(App *a,Rect r,const char *placeholder){
    Canvas *c=&a->screen;
    a->in.has_search=true;
    if(a->in.find){
        a->in.find=false;
        a->editing=a->search_focus=true;
        a->search_selected=a->search[0]!=0;
        const char *s=a->in.typed;
        if(*s=='/')s++;
        if(!a->in.ctrl&&*s){
            snprintf(a->search,sizeof(a->search),"%s",s);
            a->search_selected=false;a->scroll=0;
        }
    }else if(click(a,r)){
        if(a->in.mx>r.x+r.w-31&&a->search[0])a->search[0]=0;
        a->editing=a->search_focus=true;a->search_selected=false;a->scroll=0;
    }else if(a->in.lc&&!over(a,r)&&a->search_focus)a->editing=a->search_focus=a->search_selected=false;
    if(a->editing)a->search_focus=true;
    bool slash=slash_search(a);
    if(over(a,r)&&!a->editing)tip(a,"Search","Press %s. Type to replace the previous search. Enter keeps the filter.",slash?"/ or Cmd/Ctrl+F":"Cmd/Ctrl+F");
    panel_box(c,r,UI_DARK,a->editing?CYAN:UI_EDGE);
    int y=r.y+r.h/2;
    ring(c,r.x+15,y-2,5,MUTED);line(c,r.x+19,y+2,r.x+23,y+6,MUTED);
    int len=(int)strlen(a->search);
    const char *str=len?a->search:placeholder;
    while(*str&&len&&width(REG,18,str)>r.w-70)str++;
    if(a->editing&&a->search_selected&&len)box(c,r.x+31,y-11,width(REG,18,str)+2,22,0x22546b);
    fit(c,r.x+32,y-10,r.w-62-(!len&&!slash?34:0),REG,18,len?WHITE:DIM,str);
    if(a->editing&&!a->search_selected&&(int)(a->time*2)%2==0)
        box(c,r.x+32+(len?width(REG,18,str):0),y-9,1,18,CYAN);
    if(len)text(c,r.x+r.w-21,y-10,BOLD,18,MUTED,"x");
    else if(!a->editing){
        int cap_w=slash?22:56;
        Rect cap={r.x+r.w-cap_w-7,y-11,cap_w,22};
        panel_box(c,cap,UI_SHEET,UI_EDGE);center(c,cap,BOLD,15,CYAN,slash?"/":"Ctrl+F");
    }
}
bool matches(const char *s,const char *query){
    if(!query||!*query)return true;
    if(!s)return false;
    for(;*s;s++){
        int i=0;
        while(query[i]&&s[i]&&tolower((unsigned char)s[i])==tolower((unsigned char)query[i]))++i;
        if(!query[i])return true;
    }
    return false;
}
void count_text(char *s,int size,int n){
    if(n<10000)snprintf(s,size,"%d",n);
    else if(n<1000000)snprintf(s,size,"%.1fk",n*.001);
    else snprintf(s,size,"%.1fM",n*.000001);
}
void stack_row(App *a,Rect r,Stack stack,bool links){
    if(!stack.id||stack.id>=ITEM_COUNT)return;
    Canvas *c=&a->screen;
    int have=inventory(a->g,stack.id),size=min_i(26,r.h-4);
    if(links&&over(a,r))box(c,r.x,r.y,r.w,r.h,UI_HOVER);
    icon(c,stack.id,r.x+2,r.y+(r.h-size)/2,size);
    char buf[48];snprintf(buf,sizeof(buf),"%d / %d",have,stack.n);
    fit(c,r.x+size+10,r.y+(r.h-17)/2,r.w-size-20-width(BOLD,16,buf),REG,17,WHITE,name_of(stack.id));
    right_text(c,r.x+r.w-3,r.y+(r.h-16)/2,BOLD,16,have>=stack.n?GREEN:GOLD,buf);
    if(links&&click(a,r))pick_item(a,stack.id);
}
int tab_buttons(App *a,Rect area,const char **names,int n,int tab){
    if(n<=0)return 0;
    int w=(area.w+5)/n;
    for(int i=0;i<n;i++){
        if(button(a,(Rect){area.x+w*i,area.y,w-5,area.h},names[i],CYAN,i==tab))tab=i;
    }
    return tab;
}
