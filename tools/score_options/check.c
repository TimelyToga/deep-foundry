// Offline mixer checks. A dummy SDL device then switches while audio runs.
// This process never touches device volume or the player's settings.
#include "sound.c"
#define CHECK(cond) do { if(!(cond)){fprintf(stderr,"Music check at %d: %s\n",__LINE__,#cond); return 1;} }while(0)
static FILE *capture;
static double block_level(int count){
    float buf[2*480];
    double energy=0;
    for(int i=0;i<count;i++){
        callback(NULL,(Uint8 *)buf,sizeof buf);
        if(capture&&fwrite(buf,sizeof buf,1,capture)!=1)return -1;
        for(int j=0;j<960;j++){
            if(!isfinite(buf[j])||fabs(buf[j])>.88)return -1;
            energy+=buf[j]*buf[j];
        }
    }
    return sqrt(energy/(count*960));
}
int main(int argc,char **argv){
    CHECK((argc==2||argc==3)&&sound_has_themes(argv[1]));
    const char *root=argv[1];
    const int cue[]={0,28,75,78,20,85};
    CHECK(SDL_Init(SDL_INIT_TIMER)==0);
    reset_synth();sound_mix(1,1,0,0,0,0,0,0,0);
    if(argc==3){capture=fopen(argv[2],"wb");CHECK(capture);}
    double ref=block_level(2000);
    CHECK(ref>.001);
    printf("Adaptive, first 20 s, %.1f dBFS RMS\n",20*log10(ref));
    for(int i=1;i<=THEME_COUNT;i++){
        Uint64 start=SDL_GetPerformanceCounter();
        CHECK(sound_select(root,i,cue[i])&&sound_playing().id==i);
        double ms=1000.*(SDL_GetPerformanceCounter()-start)/SDL_GetPerformanceFrequency();
        FILE *keep=capture;capture=NULL;
        CHECK(block_level(50)>=0);
        capture=keep;
        // A normal game frame should free the previous recording even
        // when the Soundtrack page is closed and nobody polls the title.
        sound_mix(1,1,0,0,0,0,0,0,0);
        CHECK(!music.pending && !music.next.samples);
        Playing current=sound_playing();
        CHECK(current.id==i&&current.elapsed==cue[i]&&current.duration>cue[i]+20);
        CHECK(!sound_select(root,6,0)&&!sound_select(root,i,-1));
        CHECK(!sound_select("tests/fixtures/no-music",i,0)&&sound_playing().id==i);
        double rms=block_level(2000);
        capture=NULL;
        CHECK(rms>.001&&sound_playing().elapsed==cue[i]+20);
        printf("%02d, %ds, %.1f dBFS RMS at cue, loaded in %.2f ms\n",i,current.duration,20*log10(rms),ms);
        music.current.cursor=music.current.frames-2400;
        CHECK(block_level(100)>=0);
        CHECK(music.current.cursor==SR-2400&&sound_playing().id==i);
        capture=keep;
    }
    if(capture){CHECK(!fclose(capture));capture=NULL;}
    sound_mix(1,0,1,0,0,0,0,0,0);
    CHECK(block_level(50)>=0&&block_level(10)<.00001);
    play(SND_BUILD,0);
    CHECK(block_level(10)>.0002); // the music slider leaves effects intact
    CHECK(sound_select(root,0,0)&&block_level(50)>=0&&sound_playing().id==0);
    sound_mix(1,0,1,0,0,0,0,0,0);
    CHECK(!music.current.samples&&!music.next.samples);
    // Interrupt a transition and close during a second one.
    sound_mix(1,1,0,0,0,0,0,0,0);
    CHECK(sound_select(root,3,0)&&block_level(5)>=0&&sound_select(root,1,2));
    CHECK(block_level(60)>0&&sound_playing().id==1);
    sound_close();
    CHECK(!SDL_setenv("SDL_AUDIODRIVER","dummy",1)&&sound_open());
    sound_mix(.6f,.7f,.8f,0,0,.55f,0,0,0);
    for(int i=0;i<=THEME_COUNT;i++){
        CHECK(sound_select(root,i,cue[i]));
        sound_play(SND_CRAFT,0);
        SDL_Delay(28);
        CHECK(sound_playing().id==i);
    }
    SDL_Delay(430);
    CHECK(sound_playing().id==THEME_COUNT);
    SDL_LockAudioDevice(device);
    bool advanced=music.current.cursor>cue[THEME_COUNT]*SR;
    SDL_UnlockAudioDevice(device);
    CHECK(advanced&&sound_select(root,0,0));
    sound_close();SDL_Quit();
    puts("All five highlights, repeats, mute, effects, interrupted changes, missing files and audio shutdown passed.");
    return 0;
}
