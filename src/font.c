#include "draw.h"
#include <stdarg.h>
#include <ft2build.h>
#include FT_FREETYPE_H

// Rasterize once per size, in whole pixels, for a crisp HUD at any window size.
// The game uses only the included OFL type family. MONO fixes the advance for
// aligned counters so changing numbers don't move their neighbours.
enum { FONT_LIMIT=144, FIRST=32, LAST=126 };
typedef struct {
    int x,y,w,h,advance;
    uint8_t *alpha;
} Glyph;
static FT_Library library;
static FT_Face family[3];
static Glyph cache[3][FONT_LIMIT+1][LAST-FIRST+1];

bool fonts_init(const char *directory){
    const char *files[]={"Regular","Bold","SemiBold"};
    if(FT_Init_FreeType(&library))return false;
    for(int i=0;i<COUNT(files);i++){
        char path[4096];snprintf(path,sizeof(path),"%s/fonts/TitilliumWeb-%s.ttf",directory,files[i]);
        if(FT_New_Face(library,path,0,&family[i])){
            fprintf(stderr,"Could not read %s\n",path);return false;
        }
    }
    return true;
}
void fonts_close(void){
    for(int i=0;i<3;i++){
        for(int s=0;s<=FONT_LIMIT;s++)for(int c=FIRST;c<=LAST;c++)
            free(cache[i][s][c-FIRST].alpha);
        if(family[i])FT_Done_Face(family[i]);
    }
    FT_Done_FreeType(library);
    memset(cache,0,sizeof(cache));
}
static Glyph *glyph(int face,int size,char ch){
    size=bound(size,6,FONT_LIMIT);
    if(ch<FIRST||ch>LAST)ch='?';
    Glyph *g=&cache[face][size][ch-FIRST];
    if(!g->advance){
        FT_Face f=family[face];
        FT_Set_Pixel_Sizes(f,0,(unsigned)size);
        if(FT_Load_Char(f,(unsigned)ch,FT_LOAD_RENDER|FT_LOAD_TARGET_LIGHT))return g;
        FT_GlyphSlot a=f->glyph;
        FT_Bitmap b=a->bitmap;
        g->x=a->bitmap_left;g->y=(int)(.82*size+.5)-a->bitmap_top;
        g->w=b.width;g->h=b.rows;
        g->advance=(int)(a->advance.x>>6);
        if(face==MONO){
            int span=max_i(1,(size*59+50)/100);
            g->x+=(span-g->advance)/2;
            g->advance=span;
        }
        if(g->w&&g->h){
            g->alpha=malloc((size_t)g->w*g->h);
            for(int y=0;y<g->h;y++)memcpy(g->alpha+y*g->w,b.buffer+y*b.pitch,g->w);
        }
    }
    return g;
}
int width(int face,int size,const char *str){
    int w=0;if(str)for(;*str;str++)w+=glyph(face,size,*str)->advance;
    return w;
}
void text(Canvas *c,int x,int y,int face,int size,Color color,const char *str){
    if(!c||!str)return;
    for(;*str;str++){
        Glyph *g=glyph(face,size,*str);
        if(x+g->x>=c->clip.x+c->clip.w)return;
        for(int j=0;j<g->h;j++){
            int yy=j+y+g->y;
            if(yy<c->clip.y||yy>=c->clip.y+c->clip.h)continue;
            const uint8_t *mask=g->alpha+g->w*j;
            Color *p=c->pixels+c->w*yy;
            int xx=x+g->x;
            int from=max_i(0,c->clip.x-xx);
            int to=min_i(g->w,c->clip.x+c->clip.w-xx);
            for(int i=from;i<to;i++)if(mask[i])p[xx+i]=mix(p[xx+i],color,mask[i]);
        }
        x+=g->advance;
    }
}
void textf(Canvas *c,int x,int y,int face,int size,Color color,const char *fmt,...){
    char buf[512];va_list args;va_start(args,fmt);
    vsnprintf(buf,sizeof(buf),fmt,args);va_end(args);
    text(c,x,y,face,size,color,buf);
}
void fit(Canvas *c,int x,int y,int w,int face,int size,Color color,const char *str){
    if(!str||w<=0)return;
    int start=size;
    while(size>13&&width(face,size,str)>w)size--;
    int full=width(face,size,str);
    if(full<=w){text(c,x,y+(start-size)/2,face,size,color,str);return;}
    char t[256];int i=0,advance=width(face,size,"...");
    while(*str&&i<(int)sizeof(t)-4){
        advance+=glyph(face,size,*str)->advance;
        if(advance>w)break;
        t[i++]=*str++;
    }
    strcpy(t+i,"...");text(c,x,y+(start-size)/2,face,size,color,t);
}
int wrap(Canvas *c,int x,int y,int w,int face,int size,Color color,const char *str){
    if(!str)return 0;
    const char *s=str;
    int total=0;
    while(*s){
        while(*s==' ')++s;
        char buf[512];int n=0,len=0,last=0;
        while(s[n]&&s[n]!='\n'&&n<(int)sizeof(buf)-1){
            if(s[n]==' ')last=n;
            len+=glyph(face,size,s[n])->advance;
            if(n>0&&len>w){if(last)n=last;break;}++n;
        }
        memcpy(buf,s,n);buf[n]=0;
        if(c)text(c,x,y+total,face,size,color,buf);
        total+=size+4;s+=n;
        if(*s=='\n')s++;
    }
    return total;
}
