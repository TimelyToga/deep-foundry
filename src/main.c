#define _DARWIN_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include "app.h"
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <dirent.h>

typedef struct {
    int w,h,frames,lab;
    bool mute,play,sandbox,hidden,bench,selftest,tutorial,motion;
    uint32_t seed;
    const char *capture,*image,*gallery,*audio,*assets;
} Options;

int tutorial_trial(App *a);
int motion_trial(App *a);
int game_diagnostics(App *a,const char *capture,const char *image,const char *gallery,bool bench,bool selftest);

static void usage(void){
    puts("TimTech • Starfall\n"
         "    --play | --sandbox | --lab 0..39    Start immediately\n"
         "    --seed N   --size 1440x810   --mute\n"
         "    --bench   --selftest   --tutorial-test   --motion-test   --hidden --frames N\n"
         "    --capture SCENE PATH.png   --gallery DIR   --sound PATH.wav\n"
         "    --assets DIR");
}

static bool parse(int argc,char **argv,Options *opt){
    *opt=(Options){.w=1440,.h=810,.seed=2177,.lab=-1};
    for(int i=1;i<argc;i++){
        const char *arg=argv[i];
        if(!strcmp(arg,"--play"))opt->play=true;
        else if(!strcmp(arg,"--sandbox"))opt->play=opt->sandbox=true;
        else if(!strcmp(arg,"--hidden"))opt->hidden=true;
        else if(!strcmp(arg,"--selftest"))opt->selftest=true;
        else if(!strcmp(arg,"--tutorial-test"))opt->tutorial=true;
        else if(!strcmp(arg,"--motion-test"))opt->motion=true;
        else if(!strcmp(arg,"--bench"))opt->bench=true;
        else if(!strcmp(arg,"--mute"))opt->mute=true;
        else if(!strcmp(arg,"--help")||!strcmp(arg,"-h")){usage();exit(0);}
        else if(!strncmp(arg,"-psn_",5))continue;
        else if(i+1>=argc)return false;
        else if(!strcmp(arg,"--seed"))opt->seed=(uint32_t)strtoul(argv[++i],NULL,10);
        else if(!strcmp(arg,"--size")){
            if(sscanf(argv[++i],"%dx%d",&opt->w,&opt->h)!=2||opt->w<1100||opt->h<700||opt->w>4096||opt->h>2304)return false;
        }else if(!strcmp(arg,"--lab")){
            char *end=NULL;
            long index=strtol(argv[++i],&end,10);
            if(end==argv[i]||*end||index<0||index>=LAB_COUNT)return false;
            opt->lab=(int)index;
            opt->play=opt->sandbox=true;
        }else if(!strcmp(arg,"--frames"))opt->frames=bound(atoi(argv[++i]),1,1000000);
        else if(!strcmp(arg,"--assets"))opt->assets=argv[++i];
        else if(!strcmp(arg,"--capture")&&i+2<argc){opt->capture=argv[++i];opt->image=argv[++i];}
        else if(!strcmp(arg,"--gallery"))opt->gallery=argv[++i];
        else if(!strcmp(arg,"--sound"))opt->audio=argv[++i];
        else return false;
    }
    return true;
}

static bool find_assets(const char *chosen,char out[2048]){
    char *base=SDL_GetBasePath();
    const char *path[]={"assets","../Resources/assets","../assets","../../assets","assets"};
    bool found=false;
    for(int i=0;i<COUNT(path)&&!found;i++){
        if(chosen)snprintf(out,2048,"%s",chosen);
        else snprintf(out,2048,"%s%s",base&&i+1<COUNT(path)?base:"",path[i]);
        char file[4096];
        snprintf(file,sizeof(file),"%s/fonts/TitilliumWeb-Regular.ttf",out);
        found=!access(file,R_OK);
        if(chosen)break;
    }
    SDL_free(base);
    if(!found)fprintf(stderr,"Could not find the game's assets. Try --assets DIR.\n");
    return found;
}

// Headless tools stay isolated from real saves, options and blueprints.
static void discard_test_dir(const char *path){
    DIR *d=opendir(path);
    if(!d)return;
    struct dirent *entry;
    while((entry=readdir(d))){
        if(entry->d_name[0]=='.')continue;
        char file[4096];snprintf(file,sizeof(file),"%s/%s",path,entry->d_name);
        unlink(file);
    }
    closedir(d);rmdir(path);
}

static SDL_Texture *resize(App *a,SDL_Window *window,SDL_Renderer *renderer,SDL_Texture *texture){
    int w,h;
    SDL_GetWindowSize(window,&w,&h);
    if(w<=0||h<=0)return texture;
    // Keep toolbars readable at small sizes. Limit the cost of a 5K desktop.
    double scale=fmax(1.,fmax(1100./w,700./h));
    scale=fmin(scale,fmin(2304./w,1440./h));
    w=bound((int)round(w*scale),1100,2304);h=bound((int)round(h*scale),700,1440);
    if(texture&&w==a->screen.w&&h==a->screen.h)return texture;
    resize_screen(a,w,h);
    SDL_RenderSetLogicalSize(renderer,w,h);
    if(texture)SDL_DestroyTexture(texture);
    SDL_Texture *new=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STREAMING,w,h);
    if(new)SDL_SetTextureBlendMode(new,SDL_BLENDMODE_NONE);
    return new;
}
static int run(App *a,Options *o){
    Uint32 flags=SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI;
    flags|=o->hidden?SDL_WINDOW_HIDDEN:SDL_WINDOW_SHOWN;
    if(!o->hidden&&a->prefs.fullscreen)flags|=SDL_WINDOW_FULLSCREEN_DESKTOP;
    SDL_Rect available;
    if(!o->hidden&&SDL_GetDisplayUsableBounds(0,&available)==0){
        double fit=fmin(1.,fmin((available.w-32.)/o->w,(available.h-64.)/o->h));
        o->w=max_i(820,(int)(o->w*fit));o->h=max_i(512,(int)(o->h*fit));
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest");
    SDL_Window *window=SDL_CreateWindow("TimTech  /  Starfall",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,o->w,o->h,flags);
    if(!window)return 1;
    SDL_SetWindowMinimumSize(window,820,512);
    SDL_Renderer *renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|(a->prefs.vsync?SDL_RENDERER_PRESENTVSYNC:0));
    if(!renderer)renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer){SDL_DestroyWindow(window);return 1;}
    SDL_Texture *texture=resize(a,window,renderer,NULL);
    bool fullscreen=!!(flags&SDL_WINDOW_FULLSCREEN),vsync=a->prefs.vsync;
    if(!o->mute&&!sound_open())fprintf(stderr,"Audio unavailable. %s\n",SDL_GetError());
    if(!o->mute&&a->theme&&!sound_select(a->assets,a->theme,0)){
        a->theme=0;a->theme_error=true;
    }
    SDL_StartTextInput();
    double hz=(double)SDL_GetPerformanceFrequency();
    uint64_t last=SDL_GetPerformanceCounter(),epoch=last;
    double work=0;
    int frames=0,ret=0;
    while(!a->quit){
        if(!texture){ret=1;break;}
        SDL_Event e;
        bool received=false;
        // Focus loss pauses the game. Let an unfocused menu sleep until
        // an input, expose or close event arrives instead of redrawing it.
        if(!o->hidden&&!o->frames&&a->page!=RUNNING&&!(SDL_GetWindowFlags(window)&SDL_WINDOW_INPUT_FOCUS)){
            received=SDL_WaitEventTimeout(&e,250)!=0;
            last=SDL_GetPerformanceCounter();
            if(!received){finish_slot(a,false);continue;}
        }
        uint64_t t=SDL_GetPerformanceCounter();
        begin_input(a);
        while(received||SDL_PollEvent(&e)){
            received=false;
            handle_input(a,&e);
            if(e.type==SDL_WINDOWEVENT&&e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED)
                texture=resize(a,window,renderer,texture);
            if(e.type==SDL_RENDER_DEVICE_RESET){
                SDL_DestroyTexture(texture);
                texture=resize(a,window,renderer,NULL);
            }
        }
        if(a->quit)break;
        if(!o->hidden&&(SDL_GetWindowFlags(window)&SDL_WINDOW_MINIMIZED)){SDL_Delay(64);last=t;continue;}
        if(!texture){ret=1;break;}
        frame(a,o->hidden?1./60.:(t-last)/hz);
        last=t;
        if(SDL_UpdateTexture(texture,NULL,a->screen.pixels,a->screen.w*sizeof(Color))!=0||
           SDL_RenderClear(renderer)!=0||SDL_RenderCopy(renderer,texture,NULL,NULL)!=0){ret=1;break;}
        work+=(SDL_GetPerformanceCounter()-t)*1000./hz;
        SDL_RenderPresent(renderer);
        frames++;
        if((t-epoch)/hz>.4){
            a->fps=frames*hz/(t-epoch);a->ms=work/frames;work=0;frames=0;epoch=t;
        }
        if(!o->hidden&&fullscreen!=a->prefs.fullscreen){
            bool requested=a->prefs.fullscreen;
            if(SDL_SetWindowFullscreen(window,requested?SDL_WINDOW_FULLSCREEN_DESKTOP:0)==0){
                fullscreen=requested;texture=resize(a,window,renderer,texture);
            }else a->prefs.fullscreen=fullscreen;
        }
        if(vsync!=a->prefs.vsync){
            vsync=a->prefs.vsync;
            SDL_RenderSetVSync(renderer,vsync);
        }
        if(o->frames&&a->frames>=(uint64_t)o->frames)break;
        if(!o->hidden){
            // Cap software fallback, menus and displays with vsync disabled.
            int cap=(a->page==RUNNING&&!a->paused)?120:60;
            double left=1000./cap-(SDL_GetPerformanceCounter()-t)*1000./hz;
            if(left>1)SDL_Delay((Uint32)left);
        }
    }
    if(o->frames)printf("SDL loop passed %llu frames at %d x %d.\n",(unsigned long long)a->frames,a->screen.w,a->screen.h);
    SDL_StopTextInput();
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);
    return ret;
}

int main(int argc,char **argv){
    Options opt;
    if(!parse(argc,argv,&opt)){usage();return 2;}
    SDL_SetMainReady();
    if(opt.audio)return sound_preview(opt.audio);
    bool diagnostics=opt.capture||opt.gallery||opt.bench||opt.selftest||opt.tutorial||opt.motion;
    bool isolated=diagnostics||opt.hidden||opt.frames;
    if(opt.hidden){
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("SDL_AUDIODRIVER","dummy",1);
        if(!opt.frames)opt.frames=30;
    }
    if(SDL_Init(SDL_INIT_TIMER|SDL_INIT_EVENTS|(diagnostics?0:SDL_INIT_VIDEO))<0){
        fprintf(stderr,"SDL startup failed. %s\n",SDL_GetError());return 1;
    }
    char assets[2048];
    if(!find_assets(opt.assets,assets)){SDL_Quit();return 1;}
    char temp[]="/tmp/timtech-session-XXXXXX";
    char *folder=isolated?mkdtemp(temp):SDL_GetPrefPath("TimTech","Starfall");
    if(!folder||strlen(folder)>=2048){
        fprintf(stderr,"Cannot create the save folder. %s\n",strerror(errno));
        SDL_Quit();return 1;
    }
    App *a=calloc(1,sizeof(*a));
    if(!a)return 1;
    a->hidden=opt.hidden;
    a->headless=diagnostics;
    setup(a,assets,folder,opt.w,opt.h);
    a->seed=opt.seed;
    if(opt.play&&!opt.tutorial&&!opt.motion)new_game(a,opt.seed,opt.sandbox,lab_terrain(opt.lab),opt.lab);
    int status=opt.motion?motion_trial(a):opt.tutorial?tutorial_trial(a):diagnostics?game_diagnostics(a,opt.capture,opt.image,opt.gallery,opt.bench,opt.selftest):run(a,&opt);
    if(status&&!diagnostics)fprintf(stderr,"Display failed. %s\n",SDL_GetError());
    if(!isolated)write_config(a);
    teardown(a);free(a);
    if(isolated)discard_test_dir(folder);else SDL_free(folder);
    SDL_Quit();
    return status;
}
