#include "descent_art.h"

// Match the white shell, blue visor and orange suit of the world sprite.
// A larger portrait gives the drill bit and the two jet nozzles room to move.
static void part(Canvas *c,int x,int y,int scale,const char **rows) {
    static const Color palette[128]={
        ['#']=0x0b1023,['g']=0x34405b,['s']=0x626f8d,['m']=0x97a6bc,
        ['w']=0xd9e2f4,['W']=0xfcfeff,['r']=0x893e27,['o']=0xe06e27,
        ['a']=0xffab38,['y']=0xffda73,['l']=0xfff8c9,['c']=0x2388b5,
        ['b']=0x165077,['C']=0x55eef5,['L']=0xceffff
    };
    for(int j=0;rows[j];j++)for(int i=0;rows[j][i];i++){
        Color color=palette[(unsigned char)rows[j][i]];
        if(color)box(c,x+i*scale,y+j*scale,scale,scale,color);
    }
}

static void courier(Canvas *c,int x,int y,int d,double t,bool lamp,bool jets) {
    static const char *suit[]={
        "   CC","   cC","    g","    g  #########",
        "    ###WWWWWWWWW#",
        "   #wwwwwwwwwwwwW#",
        "   #WmssmW#######W#",
        "   #Wswwsw#bCLLCLL#",
        "   #wsgmsw#bcCCcCC#",
        "   #mmssmmg#######",
        "    #mmwwwwwwwww#",
        "     ##ssmmmm###",
        "    #ggoaaaayao#",
        "   #ss#ooyayoao#",
        "   #gg#ooroooar#",
        "    ##ggrrrroo#",
        "      #smmssmg#",
        "      #ggg##ggg#",
        "     #msgg##mmsg#",
        "    #msgg# #ssmg#",
        "    #ggg#  #gggs#",
        "   #smmsg# #swwwm#",
        "   ####### #######",NULL};
    static const char *pack[]={
        "  ###"," #wms#","#msgsg#","#msss#","#ssmg#","#gggg#","#gssg#"," #gg#"," #ms#"," ####",NULL};
    static const char *turbo[]={
        "   ###","  #mws#"," #wwww#","#wmssms#","#sCbgms#","#sLbgms#","#sCbgms#",
        "#gaaaog#","#grrrog#"," ######","#ssmssg#","#gg#ggg#","#CC#CCC#",NULL};
    static const char *arm[]={
        "  #####"," #ayyaa#"," #awmsao####","#yosggosgssg#",
        "#aoomsoommmg#"," #oorrrg####","  #####",NULL};
    static const char *drill[]={"#####","#msmm##","#gsgsgm#","#gmgs##","#####",NULL};
    static const char *auger[]={
        " ######","#WwwWmm##","#mmgmggms##","#CgWgsWgswm##","#sgmgsmgs##","#ggsggs##"," ######",NULL};
    static const char *headlamp[]={" ######","#oaayly#","#oroyll#"," ######",NULL};
    part(c,x,y,d,suit);
    part(c,x-d,y+(jets?6:9)*d,d,jets?turbo:pack);
    part(c,x+9*d,y+12*d,d,arm);
    part(c,x+21*d,y+(lamp?12:13)*d,d,lamp?auger:drill);
    if(lamp){
        part(c,x+12*d,y+d,d,headlamp);
        int u=x+19*d,v=y+3*d;
        for(int i=0;i<24;i++){
            int h=d+i*d/3;
            shade(c,u+i*d,v-h+i*d/5,d,2*h,0xffd684,106-4*i);
        }
        glow(c,u,v,7*d,0xffdc8b,113);
    }
    glow(c,x+15*d,y+8*d,4*d,CYAN,55);
    glow(c,x+4*d,y+d,3*d,CYAN,64);
    // The exhaust switches from a single amber plume to twin plasma jets.
    for(int i=0;i<(jets?2:1);i++){
        int u=x+(jets?i*4:1)*d,v=y+19*d;
        int h=(jets?5:3)+(int)(t*11+i)%3;
        Color flame=jets?0x52dddd:0xff8b31;
        glow(c,u+d,v+d,6*d,flame,105);
        box(c,u,v,2*d,h*d,flame);
        box(c,u,v,d,(h+1)*d,jets?0x87ffff:GOLD);
        box(c,u,v,2*d,(h-2)*d,0xfffede);
        box(c,u,v+(h+2)*d,d,d,flame);
    }
}

static void cavern(Canvas *c,Rect r,int d) {
    int end=r.x+r.w,bottom=r.y+r.h,rock=bottom-3*d;
    box(c,r.x,r.y,r.w,r.h,0x112335);
    glow(c,r.x+r.w/2,r.y+r.h/2,r.h,0x2e727f,205);
    // Stepped cave roof and distant columns behind the lit gallery.
    for(int i=0;r.x+i*d<end;i++){
        int u=r.x+i*d;
        uint32_t noise=hash2(i/3,1,26);
        int depth=abs(u-r.x-r.w/2)/5+(noise%8)*d;
        box(c,u,r.y,d,depth,0x163143);
        box(c,u,r.y,d,depth/2,0x101a30);
        box(c,u,rock-depth/2,d,depth,0x183349);
        if(i%13==0){
            box(c,u,r.y,d,r.h,0x193447);
            box(c,u+d,r.y,d,r.h,0x214154);
        }
        for(int j=0;j<3;j++)
            box(c,u,rock+j*d,d,d,mix(0x141830,0x486287,hash2(i,j,3)%82));
        box(c,u,rock,d,d/2,mix(0x43547a,0x8bb6c2,noise%135));
    }
    for(int j=0;r.y+j*d<bottom;j++){
        int n=3+abs((int)(r.h/d/2)-j)/3+hash2(j/2,4,18)%3;
        for(int i=0;i<n;i++){
            uint32_t seed=hash2(i,j,64);
            Color ore=(seed%5==0)?0x72e4c0:0x267f78;
            Color face=(i>2&&seed%4==0)?ore:0x48496b;
            box(c,end-(i+1)*d,r.y+j*d,d,d,mix(0x12172b,face,48+seed%190));
        }
    }
    for(int i=0;i<36;i++){
        int u=r.x+hash2(i,1,13)%r.w,v=r.y+hash2(i,3,6)%r.h;
        shade(c,u,v,d/2,d/2,0xc6fffa,87);
    }
}

void descent_art(App *a,Rect r) {
    Canvas *c=&a->screen;
    Rect saved=c->clip;
    clip(c,r);
    int d=max_i(1,min_i(r.h/32,r.w/58));
    double t=a->prefs.reduced?0:a->time;
    cavern(c,r,d);
    int size=9*d;
    if(a->g->placed[B_CRATE]){
        machine_art(c,B_CRATE,r.x+2*d,r.y+r.h-size-3*d,size,0,0,0,false,0);
    }
    int x=r.x+r.w/2-11*d,y=r.y+(r.h-30*d)/2+(int)(sin(t*3)*d*.6);
    clip(c,(Rect){r.x,r.y,r.w,r.h-3*d});
    courier(c,x,y,d,t,unlocked(a->g,T_HARVEST),unlocked(a->g,T_JETS));
    c->clip=saved;
}
