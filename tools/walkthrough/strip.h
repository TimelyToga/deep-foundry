// A dedicated subtitle area keeps every button in the playfield visible.
static void subtitle(Canvas *c,const char *s){
    int size=27,mx=949,mid=737;
    char first[512],second[512]="";
    snprintf(first,sizeof first,"%s",s);
    int full=width(BOLD,size,s);
    if(full>mx){
        int best=INT_MAX,index=-1;
        for(int i=1;s[i];i++)if(s[i]==' '){
            first[i]=0;
            int len=width(BOLD,size,first);
            int score=abs(full-2*len);
            if(strchr(".?!",s[i-1]))score-=164;
            else if(s[i-1]==',')score-=90;
            if(max_i(len,full-len)>mx)score+=420;
            if(score<best){index=i;best=score;}
            first[i]=' ';
        }
        if(index>=0){
            first[index]=0;
            snprintf(second,sizeof second,"%s",s+index+1);
        }
        while(size>20&&max_i(width(BOLD,size,first),width(BOLD,size,second))>mx)--size;
    }
    int y=H+51-size/2-(*second?16:0);
    text(c,mid-width(BOLD,size,first)/2,y,BOLD,size,0xf5f6f8,first);
    if(*second)text(c,mid-width(BOLD,size,second)/2,y+32,BOLD,size,0xf5f6f8,second);
}
static void click_ring(Canvas *c){
    int age=at_frame-click_frame;
    if(age<0||age>30)return;
    int r=10+(int)(ease(age/30.)*24);
    clip(c,(Rect){0,0,W,H});
    glow(c,pointer_x,pointer_y,17,0xffc669,78-2*age);
    for(int k=0;k<200;k++){
        double theta=k*.031415926535898;
        int level=(int)(238*(1-ease((age-8)/22.)));
        for(int i=-1;i<=1;i++)
            dot(c,pointer_x+(int)round((r+i)*cos(theta)),pointer_y+(int)round((r+i)*sin(theta)),
                    i==-1?0x21152a:0xffda81,level);
    }
    clear_clip(c);
}
// Short corner marks let a viewer locate one control without covering its label.
typedef struct {const char *id;double on,off;int x,y,w,h;} Markup;
static void point_out(Canvas *c,const Cut *shot_line,double t){
    static const Markup list[]={
        {"land",.08,.89,403,514,634,50},
        {"study",.84,2.02,165,452,288,35},
        {"study",2.43,3.38,715,569,562,47},
        {"find",1.18,4.18,150,114,548,37},
        {"find",4.35,4.74,1166,191,109,24},
        {"bricks",.09,.94,794,317,476,118},
        {"bricks",1.8,3.45,150,230,303,74},
        {"kiln",.87,2.55,794,576,328,40},
        {"chain",2.6,3.63,794,576,481,40},
        {"chain",4.58,7.16,791,190,488,109},
        {"kilnorder",.07,.76,958,576,317,40},
        {"kilnorder",3.25,5.43,794,193,480,60},
        {"kilnorder",9.24,10.43,150,204,98,80},
        {"local",4.4,5.2,728,251,555,59},
        {"load",1.06,1.84,1201,213,87,35},
        {"load",2.39,4.49,728,258,560,54},
        {"take",.11,2.43,164,469,534,88},
        {"take",2.55,3.35,166,580,260,36},
        {"kit",1.48,2.43,583,160,348,256},
        {"kit",2.79,3.55,715,569,562,47},
        {"fly",1.02,3.29,20,19,219,56},
        {"crate",2.05,2.97,1133,449,143,42},
        {"paint",1.21,2.24,695,111,65,42},
        {"cool",2.89,5.97,1005,434,351,141},
        {"recipe",1.5,3.08,686,160,68,68},
        {"samples",.05,1.38,678,155,298,94},
        {"loom",.03,.67,797,586,238,44},
        {"bore",1.1,3.18,276,114,293,41},
        {"bore",3.78,6.36,500,257,238,147},
        {"dig",2.21,5.75,152,231,611,230},
        {"collect",1.2,3.72,162,567,224,45},
        {"print",1.81,3.61,1004,110,286,39},
        {"stock",1.23,4.96,463,177,334,329},
        {"tech",2.01,3.42,582,168,105,37},
        {"tech",4.16,5.75,470,270,311,275},
        {"grid",.92,2.14,458,162,836,181},
        {"crew",.52,2.48,150,219,540,53},
        {"routes",.54,4.28,430,112,487,41},
        {"routes",4.67,8.31,557,167,209,461},
        {"fuel",.32,2.45,145,165,391,174},
        {"fuel",3.12,4.76,1074,481,204,44},
        {"recover",2.36,5.97,692,113,595,41},
        {"crown",.63,2.84,1166,114,125,39},
        {"launch",1.25,3.35,733,245,561,120},
        {"queue",1.34,4.36,726,149,567,151},
        {"extend",1.36,2.95,1059,196,235,48},
        {"extend",3.43,5.09,738,263,552,178},
        {"ring",1.08,3.32,151,489,559,155},
        {"ring",4.01,4.97,721,469,568,53}
    };
    for(size_t k=0;k<sizeof(list)/sizeof(*list);k++){
        const Markup *m=&list[k];
        if(t<m->on||t>m->off||strcmp(shot_line->id,m->id))continue;
        double fade=between(t,m->on,m->on+.22)*between(t,m->off,m->off-.21);
        int pad=4+(int)round(9*(1-fade)),alpha=(int)round(239*fade);
        int x=m->x-pad,y=m->y-pad,w=m->w+2*pad,h=m->h+2*pad;
        int dim=(int)round(44*fade);
        shade(c,0,0,W,y,0x030918,dim);shade(c,0,y+h,W,H-y-h,0x030918,dim);
        shade(c,0,y,x,h,0x030918,dim);shade(c,x+w,y,W-x-w,h,0x030918,dim);
        for(int i=0;i<4;i++){
            int r=i%2,b=i/2,u=x+r*w,v=y+b*h;
            shade(c,u-17*r,v-2*b,19,3,0xffd179,alpha);
            shade(c,u-2*r,v-13*b,3,15,0xffd179,alpha);
        }
    }
}
static void compose(App *a,Cut *cue_line,int i){
    Canvas *c=&out;
    const Cut *q=cue_line;
    memcpy(c->pixels,a->screen.pixels,sizeof(Color)*W*H);
    point_out(c,q,(double)i/HZ);
    click_ring(c);
    for(int row=0;row<HEIGHT-H;row++)
        box(c,0,H+row,W,1,mix(0x111d30,0x080f1e,row*256/(HEIGHT-H)));
    bool prepared=!strcmp(q->source,"Demo setup")||!strcmp(q->source,"Scale test");
    Color color=prepared?0xffc579:!strcmp(q->source,"Laboratory")?0xc3a6ff:0x6aeee3;
    box(c,0,H,W,3,0x384259);
    box(c,0,H,(int)(W*(double)(at_frame+1)/total),3,CYAN);
    for(int n=1;n<cuts;n++)if(film[n].section!=film[n-1].section)
        box(c,(int)(W*(double)film[n].first/total)-2,H,4,3,0x05091a);
    char tag[64];snprintf(tag,sizeof tag,"%02d    /    %s",q->section,q->source);
    for(char *s=tag;*s;s++)*s=(char)toupper((unsigned char)*s);
    text(c,36,H+19,BOLD,16,color,tag);
    fit(c,35,H+42,200,BOLD,27,WHITE,q->chapter);
    box(c,241,H+21,1,56,0x34455b);
    subtitle(c,q->line);
    int w=max_i(70,width(BOLD,22,q->key)+36);
    Rect r={W-35-w,H+28,w,44};
    panel_box(c,r,mix(UI_BG,color,17),mix(UI_EDGE,color,120));
    center(c,r,BOLD,22,color,q->key);
    if(!strcmp(q->id,"home")&&q->frames-i<54)
        shade(c,0,0,W,HEIGHT,0x050813,(int)(255*ease(1.-(q->frames-i-1)/52.)));
}
