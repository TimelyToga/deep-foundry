#include "draw.h"
#include <png.h>

Canvas canvas(int w,int h){
    Canvas c={calloc((size_t)w*h,sizeof(Color)),w,h,{0,0,w,h}};
    if(!c.pixels){fprintf(stderr,"Out of render memory\n");abort();}
    return c;
}
void dispose(Canvas *c){free(c->pixels);*c=(Canvas){0};}
void clear_clip(Canvas *c){c->clip=(Rect){0,0,c->w,c->h};}
void clip(Canvas *c,Rect r){
    int x=bound(r.x,0,c->w),y=bound(r.y,0,c->h);
    c->clip=(Rect){x,y,bound(r.x+r.w,x,c->w)-x,bound(r.y+r.h,y,c->h)-y};
}
void box(Canvas *c,int x,int y,int w,int h,Color color){
    Rect a=c->clip; int end=min_i(a.x+a.w,x+w),bot=min_i(a.y+a.h,y+h);
    x=max_i(x,a.x);y=max_i(y,a.y);
    if(x>=end||y>=bot)return;
    for(int j=y;j<bot;j++){Color *p=c->pixels+j*c->w;for(int i=x;i<end;i++)p[i]=color;}
}
void shade(Canvas *c,int x,int y,int w,int h,Color color,int opacity){
    Rect a=c->clip; int end=min_i(a.x+a.w,x+w),bot=min_i(a.y+a.h,y+h);
    x=max_i(x,a.x);y=max_i(y,a.y);
    if(x>=end||y>=bot)return;
    for(int j=y;j<bot;j++){Color *p=c->pixels+j*c->w;for(int i=x;i<end;i++)p[i]=mix(p[i],color,opacity);}
}
void border(Canvas *c,int x,int y,int w,int h,Color color){
    box(c,x,y,w,1,color);box(c,x,y+h-1,w,1,color);box(c,x,y,1,h,color);box(c,x+w-1,y,1,h,color);
}
void line(Canvas *c,int x,int y,int x1,int y1,Color color){
    int sx=x<x1?1:-1, sy=y<y1?1:-1;
    int ax=abs(x1-x),ay=-abs(y1-y),e=ax+ay;
    while(1){
        px(c,x,y,color); if(x==x1&&y==y1)break;
        int twice=2*e;
        if(twice>=ay){e+=ay;x+=sx;}if(twice<=ax){e+=ax;y+=sy;}
    }
}
void disk(Canvas *c,int x,int y,int r,Color color){
    for(int j=-r;j<=r;j++){int n=(int)sqrt((double)(r*r-j*j));box(c,x-n,y+j,2*n+1,1,color);}
}
void ring(Canvas *c,int x,int y,int r,Color color){
    int i=r,j=0,d=1-r;
    while(i>=j){
        px(c,x+i,y+j,color);px(c,x+i,y-j,color);px(c,x-i,y+j,color);px(c,x-i,y-j,color);
        px(c,x+j,y+i,color);px(c,x-j,y+i,color);px(c,x+j,y-i,color);px(c,x-j,y-i,color);
        ++j;if(d<0)d+=2*j+1;else{--i;d+=2*(j-i)+1;}
    }
}
void glow(Canvas *c,int x,int y,int r,Color color,int opacity){
    if(r<1)return;
    Rect a=c->clip;
    int end=min_i(a.x+a.w,x+r),bot=min_i(a.y+a.h,y+r);
    int start=max_i(a.x,x-r);float inv=1.f/(r*r);
    for(int j=max_i(y-r,a.y);j<bot;j++){
        Color *p=c->pixels+j*c->w;
        for(int i=start;i<end;i++){
            float t=1-((i-x)*(i-x)+(j-y)*(j-y))*inv;
            if(t>0)p[i]=mix(p[i],color,(int)(t*t*opacity));
        }
    }
}
bool save_png(const Canvas *c,const char *path){
    png_image im={.version=PNG_IMAGE_VERSION,.width=(png_uint_32)c->w,.height=(png_uint_32)c->h,.format=PNG_FORMAT_RGB};
    unsigned char *p=malloc(PNG_IMAGE_SIZE(im)); if(!p)return false;
    for(int i=0;i<c->w*c->h;i++){
        Color v=c->pixels[i];p[3*i]=(uint8_t)(v>>16);p[3*i+1]=(uint8_t)(v>>8);p[3*i+2]=(uint8_t)v;
    }
    bool ok=png_image_write_to_file(&im,path,0,p,0,NULL)!=0;
    if(!ok)fprintf(stderr,"%s: %s\n",path,im.message);
    free(p);png_image_free(&im);return ok;
}
bool load_png(const char *path,Color **rgba,int *w,int *h){
    png_image im={.version=PNG_IMAGE_VERSION};
    if(!png_image_begin_read_from_file(&im,path))return false;
    im.format=PNG_FORMAT_BGRA;
    if(im.width>8192||im.height>8192){png_image_free(&im);return false;}
    *rgba=malloc(PNG_IMAGE_SIZE(im));*w=(int)im.width;*h=(int)im.height;
    bool ok=*rgba&&png_image_finish_read(&im,NULL,*rgba,0,NULL);
    if(!ok){free(*rgba);*rgba=NULL;}
    png_image_free(&im);return ok;
}
