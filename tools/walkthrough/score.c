// Render the game's own 48 kHz score and effects to separate stereo stems.
#include "sound.c"
#include <stdlib.h>

int main(int argc,char **argv){
    if(argc!=5){fprintf(stderr,"score tour.tsv cues.fx MUSIC=1 CLIP_COUNT\n");return 1;}
    FILE *list=fopen(argv[1],"r"),*events=fopen(argv[2],"r");
    if(!list||!events){perror("audio cues");return 1;}
    int at=-1,event=0,frame=0,music=atoi(argv[3]),clips=atoi(argv[4]);
    if(fscanf(events,"%d %d",&at,&event)!=2)at=-1;
    reset_synth();
    char line[1536],id[40];
    bool late=false;
    float workshop=.08f;
    for(int n=0;n<clips&&fgets(line,sizeof line,list);n++){
        int len;
        if(sscanf(line,"%d\t%39[^\t]",&len,id)!=2)return 1;
#define IS(name) (!strcmp(id,name))
        if(IS("twins"))workshop=.35f;
        if(IS("bore"))workshop=.95f;
        if(IS("crown"))late=true;
        if(IS("reef"))workshop=.08f;
        for(int i=0;i<len;i++,frame++){
            float buffer[SR/60*2];
            float t=i/60.f;
            float night=IS("home")||IS("isle")||IS("fly")?.95f:late?.7f:.35f;
            float factory=IS("kilnorder")||IS("load")?.40f:workshop;
            float jet=(IS("fly")&&t>=.36f&&t<2.32f)||(IS("home")&&t>=3.08f&&t<4.68f)?.67f:0;
            float mine=(IS("shaft")&&t>.82f&&t<4.33f)||(IS("clay")&&t>3.77f&&t<4.09f)||
                (IS("sand")&&t>2.05f&&t<2.37f)?.57f:0;
            float water=IS("harp")?.84f:IS("reef")||IS("cool")||IS("sand")?.43f:0;
            float depth=IS("cave")?1:IS("shaft")?t*.15f:0;
            sound_mix(.90f,music?.85f:0,music?0:.93f,depth,night,factory,jet,mine,water);
            while(at==frame){
                play(event,.20f*sinf(at*.01f));
                if(fscanf(events,"%d %d",&at,&event)!=2)at=-1;
            }
            callback(NULL,(Uint8*)buffer,sizeof buffer);
            if(fwrite(buffer,sizeof buffer,1,stdout)!=1)return 2;
        }
#undef IS
    }
    fclose(list);fclose(events);
    return 0;
}
