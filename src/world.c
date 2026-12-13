#define _POSIX_C_SOURCE 200809L
#include "world.h"
#include <zlib.h>
#include <errno.h>

static uint32_t chunk_hash(Pos x,Pos y){
    uint64_t a=(uint64_t)x*0x9e3779b185ebca87ull;
    uint64_t b=(uint64_t)y*0xc2b2ae3d27d4eb4full;
    uint64_t h=a^(b+(a<<6)+(a>>2));
    h^=h>>30; h*=0xbf58476d1ce4e5b9ull; h^=h>>27;
    h*=0x94d049bb133111ebull; h^=h>>31;
    return (uint32_t)h&(HASH_SIZE-1);
}
static bool valid_chunk(Pos x,Pos y){
    return x>=-(LIMIT/CH) && x<(LIMIT/CH) && y>=-(LIMIT/CH) && y<(LIMIT/CH);
}
static void resident_add(World *w,Chunk *c){
    c->prev=NULL;c->next=w->head;
    if(w->head)w->head->prev=c;
    w->head=c;++w->resident;
}
static void resident_remove(World *w,Chunk *c){
    if(c->prev)c->prev->next=c->next;else w->head=c->next;
    if(c->next)c->next->prev=c->prev;
    c->prev=c->next=NULL;--w->resident;
    if(w->last==c)w->last=NULL;
}
static void table_add(World *w,Chunk *c){
    uint32_t h=chunk_hash(c->x,c->y);
    c->hash_next=w->table[h];w->table[h]=c;++w->total;
}
static void table_remove(World *w,Chunk *c){
    uint32_t h=chunk_hash(c->x,c->y);Chunk **p=&w->table[h];
    while(*p&&*p!=c)p=&(*p)->hash_next;
    if(*p){*p=c->hash_next;--w->total;}
}
static Chunk *find(World *w,Pos x,Pos y){
    for(Chunk *c=w->table[chunk_hash(x,y)];c;c=c->hash_next)
        if(c->x==x&&c->y==y)return c;
    return NULL;
}
static bool seek_cache(World *w,int64_t offset){
    if(!w->cache||offset<0)return false;
    return fseeko(w->cache,(off_t)offset,SEEK_SET)==0;
}
static bool cache_load(World *w,Chunk *c){
    if(!c->packed||!c->length||c->length>compressBound(sizeof(Cell)*AREA)||
       !seek_cache(w,c->offset)){w->io_error=true;return false;}
    uLong bound=compressBound(sizeof(Cell)*AREA);
    uint8_t *buf=malloc(bound);if(!buf){w->io_error=true;return false;}
    bool ok=fread(buf,1,c->length,w->cache)==c->length;
    uLongf n=sizeof(Cell)*AREA;
    if(ok)ok=uncompress((Bytef*)c->c,&n,buf,c->length)==Z_OK&&n==sizeof(Cell)*AREA;
    free(buf);if(!ok)w->io_error=true;
    return ok;
}
static bool cache_store(World *w,Chunk *c){
    if(!w->cache)w->cache=tmpfile();
    if(!w->cache){w->io_error=true;return false;}
    uLong bound=compressBound(sizeof(Cell)*AREA);
    uint8_t *buf=malloc(bound);if(!buf){w->io_error=true;return false;}
    uLongf n=bound;
    int rc=compress2(buf,&n,(const Bytef*)c->c,sizeof(Cell)*AREA,Z_BEST_SPEED);
    bool ok=rc==Z_OK && fseeko(w->cache,0,SEEK_END)==0;
    off_t at=ok?ftello(w->cache):-1;
    if(at<0)ok=false;
    if(ok)ok=fwrite(buf,1,n,w->cache)==n && fflush(w->cache)==0;
    if(ok){
        if(!c->packed)++w->stored;
        c->offset=(int64_t)at;c->length=(uint32_t)n;c->packed=true;
    } else w->io_error=true;
    free(buf);return ok;
}
static Chunk *allocate(World *w,Pos x,Pos y){
    Chunk *c=calloc(1,sizeof(*c));if(!c)return NULL;
    c->c=malloc(sizeof(Cell)*AREA);if(!c->c){free(c);return NULL;}
    c->x=x;c->y=y;c->seen=w->frame;
    table_add(w,c);resident_add(w,c);return c;
}
static void active_totals(const Chunk *c,int *blocks,int *cells){
    int nb=0,nc=0;
    for(int by=0;by<8;by++)for(int bx=0;bx<8;bx++){
        uint64_t bit=1ull<<(by*8+bx);if(!(c->awake&bit))continue;
        ++nb;
        for(int y=by*8;y<by*8+8;y++)for(int x=bx*8;x<bx*8+8;x++)
            nc+=c->c[y*CH+x].id!=M_AIR;
    }
    *blocks=nb;*cells=nc;
}
void world_init(World *w,uint32_t seed,int terrain){
    memset(w,0,sizeof(*w));w->seed=seed?seed:1;
    w->terrain=bound(terrain,PLANET,EMPTY);w->gravity=1;w->frame=1;
    define_matter();
}
void world_free(World *w){
    if(!w)return;
    // The coordinate table owns all chunks, including evicted chunks.
    for(int i=0;i<HASH_SIZE;i++){
        Chunk *c=w->table[i];
        while(c){Chunk *next=c->hash_next;free(c->c);free(c);c=next;}
    }
    if(w->cache)fclose(w->cache);
    memset(w,0,sizeof(*w));
}
Chunk *chunk_at(World *w,Pos x,Pos y){
    if(!w||!valid_chunk(x,y))return NULL;
    Chunk *c=find(w,x,y);
    if(c&&!c->c){
        c->c=malloc(sizeof(Cell)*AREA);if(!c->c)return NULL;
        if(!cache_load(w,c)){
            free(c->c);c->c=NULL;
            return NULL; // A damaged saved chunk must never become a fresh world.
        }
        resident_add(w,c);
        int blocks,cells;active_totals(c,&blocks,&cells);
        w->active_blocks+=blocks;w->active_cells+=cells;
    }else if(!c){
        c=allocate(w,x,y);if(!c)return NULL;
        generate(w,c);
    }
    c->seen=w->frame;w->last=c;
    return c;
}
void world_area(World *w,Pos left,Pos top,int width,int height){
    if(!w||width<=0||height<=0)return;
    Pos right=left+(Pos)width-1,bottom=top+(Pos)height-1;
    if(right<left||bottom<top)return;
    Pos x0=div_floor(left,CH),x1=div_floor(right,CH);
    Pos y0=div_floor(top,CH),y1=div_floor(bottom,CH);
    if(x0<-(LIMIT/CH))x0=-(LIMIT/CH);if(x1>=LIMIT/CH)x1=LIMIT/CH-1;
    if(y0<-(LIMIT/CH))y0=-(LIMIT/CH);if(y1>=LIMIT/CH)y1=LIMIT/CH-1;
    for(Pos cy=y0;cy<=y1;cy++)for(Pos cx=x0;cx<=x1;cx++)if(!chunk_at(w,cx,cy))return;
}
void world_trim(World *w,int budget){
    if(!w)return;if(budget<1)budget=1;
    for(Chunk *c=w->head,*next;c&&w->resident>budget;c=next){
        next=c->next;
        if(c->seen==w->frame)continue;
        if((c->dirty||c->awake||c->pending)&&!cache_store(w,c))continue;
        int blocks,cells;active_totals(c,&blocks,&cells);
        w->active_blocks=max_i(0,w->active_blocks-blocks);
        w->active_cells=max_i(0,w->active_cells-cells);
        resident_remove(w,c);free(c->c);c->c=NULL;
        if(!c->packed){table_remove(w,c);free(c);}
    }
}
bool world_pack(World *w,Chunk *c,void *out,uint32_t *len){
    if(!w||!c||!out||!len)return false;
    uint8_t *raw=NULL;bool was_resident=c->c!=NULL;
    if(!was_resident){raw=malloc(sizeof(Cell)*AREA);if(!raw)return false;c->c=(Cell*)raw;}
    if(!was_resident&&!cache_load(w,c)){free(raw);c->c=NULL;return false;}
    uLongf n=compressBound(sizeof(Cell)*AREA);
    int rc=compress2((Bytef*)out,&n,(const Bytef*)c->c,sizeof(Cell)*AREA,Z_BEST_SPEED);
    if(!was_resident){free(c->c);c->c=NULL;}
    if(rc!=Z_OK||n>UINT32_MAX)return false;
    *len=(uint32_t)n;return true;
}
bool world_unpack(World *w,Pos x,Pos y,uint64_t awake,const void *data,uint32_t length){
    if(!w||!data||!length||length>compressBound(sizeof(Cell)*AREA)||!valid_chunk(x,y))return false;
    if(find(w,x,y))return false;
    Chunk *c=allocate(w,x,y);if(!c)return false;
    uLongf n=sizeof(Cell)*AREA;
    int rc=uncompress((Bytef*)c->c,&n,data,length);
    if(rc!=Z_OK||n!=sizeof(Cell)*AREA){
        resident_remove(w,c);table_remove(w,c);free(c->c);free(c);return false;
    }
    c->awake=awake;c->dirty=true;c->seen=w->frame;
    for(int i=0;i<AREA;i++)if(c->c[i].id>=MAT_COUNT||c->c[i].t < -273||c->c[i].t>9000){
        resident_remove(w,c);table_remove(w,c);free(c->c);free(c);return false;
    }
    int blocks,cells;active_totals(c,&blocks,&cells);
    w->active_blocks+=blocks;w->active_cells+=cells;
    return true;
}
void wake(World *w,Pos x,Pos y){
    if(!w||x<=-LIMIT||x>=LIMIT||y<=-LIMIT||y>=LIMIT)return;
    Pos cx=div_floor(x,CH),cy=div_floor(y,CH);
    Chunk *c=find(w,cx,cy);if(!c)return;
    int lx=mod(x,CH),ly=mod(y,CH);
    for(int oy=-1;oy<=1;oy++)for(int ox=-1;ox<=1;ox++){
        Pos px=lx+ox,py=ly+oy;
        Pos nx=cx,ny=cy;
        if(px<0){px=CH-1;--nx;}else if(px>=CH){px=0;++nx;}
        if(py<0){py=CH-1;--ny;}else if(py>=CH){py=0;++ny;}
        if(nx<-(LIMIT/CH)||nx>=LIMIT/CH||ny<-(LIMIT/CH)||ny>=LIMIT/CH)continue;
        Chunk *n=(nx==cx&&ny==cy)?c:find(w,nx,ny);
        if(!n)continue; // Never generate an unbounded neighborhood from one wake.
        uint64_t bit=1ull<<(((int)py>>3)*8+((int)px>>3));
        n->pending|=bit;
    }
}
void put(World *w,Pos x,Pos y,Cell v){
    if(!w||x<=-LIMIT||x>=LIMIT||y<=-LIMIT||y>=LIMIT||v.id>=MAT_COUNT)return;
    Chunk *c=at(w,x,y);if(!c)return;
    Cell *p=&c->c[index_in(x,y)];if(memcmp(p,&v,sizeof(v))==0)return;
    *p=v;c->dirty=true;++w->changed;wake(w,x,y);
    if(v.id)w->observed[v.id]=1;
}
void rect_cells(World *w,Pos x,Pos y,int dx,int dy,Id id){
    if(!w||id>=MAT_COUNT||dx<=0||dy<=0)return;
    if(dx>4096)dx=4096;if(dy>4096)dy=4096;
    for(int yy=0;yy<dy;yy++)for(int xx=0;xx<dx;xx++)put(w,x+xx,y+yy,cell(id));
}
void line_cells(World *w,Pos x,Pos y,Pos x1,Pos y1,int radius,Id id){
    if(!w||id>=MAT_COUNT)return;
    if(radius<0)radius=0;if(radius>48)radius=48;
    if(x<=-LIMIT||x>=LIMIT||x1<=-LIMIT||x1>=LIMIT||y<=-LIMIT||y>=LIMIT||y1<=-LIMIT||y1>=LIMIT)return;
    Pos dx=x1-x,dy=y1-y;
    Pos ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
    Pos extent=ax>ay?ax:ay;
    if(extent>16384)return;
    int steps=(int)max_i(1,(int)extent);
    for(int i=0;i<=steps;i++){
        Pos px=x+dx*i/steps,py=y+dy*i/steps;
        if(radius==0)put(w,px,py,cell(id));
        else for(int oy=-radius;oy<=radius;oy++)for(int ox=-radius;ox<=radius;ox++)
            if(ox*ox+oy*oy<=radius*radius)put(w,px+ox,py+oy,cell(id));
    }
}
const Chunk *world_probe(const World *w,Pos cx,Pos cy){
    for(const Chunk *c=w->table[chunk_hash(cx,cy)];c;c=c->hash_next)
        if(c->x==cx&&c->y==cy)return c;
    return NULL;
}
