#pragma once
#include "world.h"

typedef struct {int x,y,w,h;} Rect;
typedef struct {
    Color *pixels; // packed 0x00RRGGBB
    int w,h;
    Rect clip;
} Canvas;
static inline bool inside(Rect r,int x,int y){
    return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;
}
static inline Color mix(Color a,Color b,int weight){
    unsigned t=(unsigned)bound(weight,0,255);
    unsigned rb=((a&0xff00ff)*(256-t)+(b&0xff00ff)*t)>>8;
    unsigned g=((a&0xff00)*(256-t)+(b&0xff00)*t)>>8;
    return (rb&0xff00ff)|(g&0xff00);
}
static inline Color rgb(int r,int g,int b){return ((Color)bound(r,0,255)<<16)|((Color)bound(g,0,255)<<8)|(Color)bound(b,0,255);}
static inline void px(Canvas *c,int x,int y,Color color){if(inside(c->clip,x,y))c->pixels[y*c->w+x]=color;}
static inline void dot(Canvas *c,int x,int y,Color color,int a){if(inside(c->clip,x,y)){Color *p=&c->pixels[y*c->w+x];*p=mix(*p,color,a);}}
Canvas canvas(int w,int h);
void dispose(Canvas *c);
void clip(Canvas *c,Rect r);
void clear_clip(Canvas *c);
void box(Canvas *c,int x,int y,int w,int h,Color color);
void shade(Canvas *c,int x,int y,int w,int h,Color color,int opacity);
void border(Canvas *c,int x,int y,int w,int h,Color color);
void line(Canvas *c,int x,int y,int x1,int y1,Color color);
void disk(Canvas *c,int x,int y,int r,Color color);
void ring(Canvas *c,int x,int y,int r,Color color);
void glow(Canvas *c,int x,int y,int r,Color color,int opacity);
void sky(Canvas *c,Pos left,Pos top,uint32_t seed,double seconds,float night,int region,bool twin,bool ring_online);
void draw_hub(Canvas *c,int x,int y,int tier,double seconds,bool complete);
void machine_art(Canvas *c,int kind,int x,int y,int size,int dir,int level,double seconds,bool running,Id cargo);
void icon(Canvas *c,int id,int x,int y,int size);
bool fonts_init(const char *directory);
void fonts_close(void);
enum Face {REG,BOLD,MONO};
int width(int face,int size,const char *str);
void text(Canvas *c,int x,int y,int face,int size,Color color,const char *str);
void textf(Canvas *c,int x,int y,int face,int size,Color color,const char *fmt,...) __attribute__((format(printf,7,8)));
int wrap(Canvas *c,int x,int y,int w,int face,int size,Color color,const char *str);
void fit(Canvas *c,int x,int y,int w,int face,int size,Color color,const char *str);
bool save_png(const Canvas *c,const char *path);
bool load_png(const char *path,Color **rgba,int *w,int *h);
