#define _POSIX_C_SOURCE 200809L
#include "world.h"
#include "solar.h"
#include <unistd.h>
#include <zlib.h>

static uint32_t chunk_hash(Pos x,Pos y){
    uint64_t a=(uint64_t)x*0x9e3779b185ebca87ull;
    uint64_t b=(uint64_t)y*0xc2b2ae3d27d4eb4full;
    uint64_t h=a^(b+(a<<6)+(a>>2));
    h^=h>>30; h*=0xbf58476d1ce4e5b9ull; h^=h>>27;
    h*=0x94d049bb133111ebull; h^=h>>31;
    return (uint32_t)h;
}
static bool valid_chunk(Pos x,Pos y){
    return x>=-(LIMIT/CH) && x<(LIMIT/CH) && y>=-(LIMIT/CH) && y<(LIMIT/CH);
}
static void resident_add(World *w,Chunk *c){
    c->prev=NULL;c->next=w->head;
    if(w->head)w->head->prev=c;else w->tail=c;
    w->head=c;++w->resident;
}
static void resident_remove(World *w,Chunk *c){
    if(c->prev)c->prev->next=c->next;else w->head=c->next;
    if(c->next)c->next->prev=c->prev;else w->tail=c->prev;
    c->prev=c->next=NULL;--w->resident;
    if(w->last==c)w->last=NULL;
}
static uint32_t bucket(const World *w,Pos x,Pos y){
    uint32_t i=chunk_hash(x,y)&(w->capacity-1);
    return i<(uint32_t)w->buckets?i:i-w->capacity/2;
}

// Split one chain at a time. Crossing a size threshold during exploration
// must not rehash a million terrain pages in one simulation tick.
static void split_bucket(World *w){
    if(w->buckets==w->capacity){
        if(w->capacity>=1048576)return;
        Chunk **table=realloc(w->table,(size_t)w->capacity*2*sizeof(*table));
        if(!table)return; // The old table is still correct.
        w->capacity*=2;
        w->table=table;
    }
    int high=w->buckets++,low=high-w->capacity/2;
    w->table[high]=NULL;
    Chunk **p=&w->table[low];
    while(*p){
        Chunk *c=*p;
        if(chunk_hash(c->x,c->y)&(w->capacity/2)){
            *p=c->hash_next;
            c->hash_next=w->table[high];
            w->table[high]=c;
        }else p=&c->hash_next;
    }
}
static bool table_add(World *w,Chunk *c){
    if(!w->table){
        w->table=calloc(HASH_SIZE,sizeof(*w->table));
        if(!w->table){w->io_error=true;return false;}
        w->buckets=w->capacity=HASH_SIZE;
    }
    if(w->total>=2*w->buckets)split_bucket(w);
    uint32_t h=bucket(w,c->x,c->y);
    c->hash_next=w->table[h];w->table[h]=c;++w->total;
    return true;
}
static void table_remove(World *w,Chunk *c){
    uint32_t h=bucket(w,c->x,c->y);Chunk **p=&w->table[h];
    while(*p&&*p!=c)p=&(*p)->hash_next;
    if(*p){*p=c->hash_next;--w->total;}
}
static Chunk *find(World *w,Pos x,Pos y){
    if(!w->table)return NULL;
    for(Chunk *c=w->table[bucket(w,x,y)];c;c=c->hash_next)
        if(c->x==x&&c->y==y)return c;
    return NULL;
}
// Check the compressed bytes even when saving without inflating them. A bad
// cache read must fail the save before it acquires a fresh save-file checksum.
static bool cache_read(World *w,const Chunk *c,uint8_t *buf){
    bool ok=w->cache && buf && c->packed && c->length && c->length<=c->capacity &&
            c->length<=compressBound(sizeof(Cell)*AREA) && c->offset>=0 &&
            pread(fileno(w->cache),buf,c->length,c->offset)==(ssize_t)c->length &&
            crc32(0,buf,c->length)==c->checksum;
    if(!ok)w->io_error=true;
    return ok;
}
static bool cache_load(World *w,Chunk *c){
    if(!cache_read(w,c,w->cache_buf))return false;
    uLongf n=sizeof(Cell)*AREA;
    bool ok=uncompress((Bytef*)c->c,&n,w->cache_buf,c->length)==Z_OK&&n==sizeof(Cell)*AREA;
    if(!ok)w->io_error=true;
    return ok;
}
// The save directory lets us copy cold terrain in one pass. Only the
// foreground thread edits it. Cells on disk are never duplicated here.
static void archive_page(World *w,Chunk *c){
    DiskPage *r=&w->directory[c->row];
    if(!r->length)w->archived++;
    *r=(DiskPage){c->x,c->y,c->awake,c->pending,c->offset,c->length,c->checksum};
}
static bool cache_write(World *w,Chunk *c,const uint8_t *data,uint32_t n){
    if(!c->capacity&&w->rows==w->stored){
        if(w->rows>INT32_MAX/2){w->io_error=true;return false;}
        int rows=w->rows?w->rows*2:128;
        DiskPage *pages=realloc(w->directory,(size_t)rows*sizeof *pages);
        if(!pages){w->io_error=true;return false;}
        w->directory=pages;w->rows=rows;
    }
    // Reuse each page's slot. Grow geometrically when edits make it less
    // compressible, bounding file growth by peak page sizes, not visit count.
    // An asynchronous writer may still read the old slot through a duplicate
    // file descriptor. On the first conflicting edit switch to the spare.
    // The next save may reuse the old slot, so repeated saves stay bounded.
    bool pinned=w->saving&&c->pinned;
    int64_t offset=pinned?c->spare_offset:c->offset;
    uint32_t capacity=pinned?c->spare_capacity:c->capacity;
    bool append=n>capacity;
    if(append){
        offset=w->cache_end;
        capacity=max_i((n+63)&~63u,2*capacity);
    }
    if(offset<0||pwrite(fileno(w->cache),data,n,offset)!=(ssize_t)n){
        w->io_error=true;
        return false; // Keep the edited page resident and its slot invalid.
    }
    if(!c->capacity){
        c->row=w->stored++;
        w->directory[c->row]=(DiskPage){0};
    }
    if(append)w->cache_end+=capacity;
    if(pinned){
        c->spare_offset=c->offset;
        c->spare_capacity=c->capacity;
    }
    c->pinned=false;
    c->offset=offset;c->capacity=capacity;c->length=n;
    c->checksum=(uint32_t)crc32(0,data,n);
    c->packed=true;
    return true;
}
static bool cache_store(World *w,Chunk *c){
    // Activity masks live in the chunk header, even while cells are evicted.
    if(c->packed)return true;
    if(!w->cache)w->cache=tmpfile();
    if(!w->cache_buf)w->cache_buf=malloc(compressBound(sizeof(Cell)*AREA));
    uint32_t n;
    if(!w->cache||!world_pack(w,c,w->cache_buf,&n)){w->io_error=true;return false;}
    return cache_write(w,c,w->cache_buf,n);
}
static void free_cells(Chunk *c){
    free(c->c);c->c=NULL;
    free(c->moved);c->moved=c->frozen=NULL;
}
static bool alloc_cells(Chunk *c){
    // Keep the cells in a 32 KiB allocation. The allocator can round a
    // combined 33 KiB allocation up to 64 KiB on macOS.
    c->c=malloc(sizeof(Cell)*AREA);
    c->moved=calloc(2*CH,sizeof(*c->moved));
    if(!c->c||!c->moved){free_cells(c);return false;}
    c->frozen=c->moved+CH;
    c->epoch=0;
    return true;
}
static Chunk *allocate(World *w,Pos x,Pos y){
    Chunk *c=calloc(1,sizeof(*c));if(!c)return NULL;
    if(!alloc_cells(c)){free(c);return NULL;}
    c->x=x;c->y=y;c->seen=w->frame;
    if(!table_add(w,c)){free_cells(c);free(c);return NULL;}
    resident_add(w,c);return c;
}
static void active_totals(const Chunk *c,int *blocks,int *cells){
    int nb=0,nc=0;
    if(!c->awake){*blocks=*cells=0;return;}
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
    for(int i=0;i<w->buckets;i++){
        Chunk *c=w->table[i];
        while(c){Chunk *next=c->hash_next;free_cells(c);free(c);c=next;}
    }
    free(w->table);
    if(w->cache)fclose(w->cache);
    free(w->directory);
    free(w->cache_buf);
    memset(w,0,sizeof(*w));
}
Chunk *chunk_at(World *w,Pos x,Pos y){
    if(!w||!valid_chunk(x,y))return NULL;
    Chunk *c=find(w,x,y);
    if(c&&!c->c){
        if(!alloc_cells(c))return NULL;
        if(!cache_load(w,c)){
            free_cells(c);
            return NULL; // A damaged saved chunk must never become a fresh world.
        }
        DiskPage *slot=&w->directory[c->row];
        if(slot->length){slot->length=0;w->archived--;}
        // All disk rows copied by the worker predate this page fault.
        c->pinned=w->saving;
        resident_add(w,c);
        int blocks,cells;active_totals(c,&blocks,&cells);
        w->active_blocks+=blocks;w->active_cells+=cells;
    }else if(!c){
        c=allocate(w,x,y);if(!c)return NULL;
        generate(w,c);
    }else if(c!=w->head && c->seen!=w->frame){
        // Keep regularly visited mines ahead of unused terrain. Touch the
        // resident list at most once per page per frame, even for long scans.
        resident_remove(w,c);
        resident_add(w,c);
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
static void trim(World *w,int budget,uint32_t min_age){
    for(Chunk *c=w->tail,*prev;c&&w->resident>budget;c=prev){
        prev=c->prev;
        if(w->frame-c->seen<min_age)continue;
        if((c->dirty||c->awake||c->pending)&&!cache_store(w,c))continue;
        int blocks,cells;active_totals(c,&blocks,&cells);
        w->active_blocks=max_i(0,w->active_blocks-blocks);
        w->active_cells=max_i(0,w->active_cells-cells);
        if(c->packed&&c->y<1)solar_cache(c);
        if(c->packed&&(c->dirty||c->awake||c->pending))archive_page(w,c);
        resident_remove(w,c);free_cells(c);
        if(!c->packed){table_remove(w,c);free(c);}
    }
}
void world_trim(World *w,int budget){
    if(w)trim(w,max_i(1,budget),1);
}
void world_maintain(World *w){
    // Remote drills and solar panels use terrain on different ticks. Keep
    // two full 15-tick sampling cycles before retiring idle pages in batches.
    enum { BASE=512, GRACE=30, BATCH=32, LIMIT_PAGES=4608 };
    if(w->resident<=BASE)return;
    trim(w,max_i(BASE,w->resident-BATCH),GRACE+1);
    // Above ~149 MiB of cells and masks, release older pages even within
    // the grace period. Never evict pages touched this frame or failed writes.
    if(w->resident>LIMIT_PAGES)world_trim(w,LIMIT_PAGES);
}
bool world_pack(World *w,Chunk *c,void *out,uint32_t *len){
    if(!w||!c||!out||!len)return false;
    if(c->packed||!c->c){
        if(!cache_read(w,c,out))return false;
        *len=c->length;return true;
    }
    uLongf n=compressBound(sizeof(Cell)*AREA);
    int rc=compress2((Bytef*)out,&n,(const Bytef*)c->c,sizeof(Cell)*AREA,Z_BEST_SPEED);
    if(rc!=Z_OK||n>UINT32_MAX)return false;
    *len=(uint32_t)n;return true;
}
bool world_unpack(World *w,Pos x,Pos y,uint64_t awake,uint64_t pending,const void *data,uint32_t length){
    if(!w||!data||!length||length>compressBound(sizeof(Cell)*AREA)||!valid_chunk(x,y))return false;
    if(find(w,x,y))return false;
    Chunk *c=allocate(w,x,y);if(!c)return false;
    uLongf n=sizeof(Cell)*AREA;
    int rc=uncompress((Bytef*)c->c,&n,data,length);
    if(rc!=Z_OK||n!=sizeof(Cell)*AREA){
        resident_remove(w,c);table_remove(w,c);free_cells(c);free(c);return false;
    }
    c->awake=awake;c->pending=pending;c->dirty=true;c->seen=w->frame;
    for(int i=0;i<AREA;i++)if(c->c[i].id>=MAT_COUNT||c->c[i].t < -273||c->c[i].t>9000){
        resident_remove(w,c);table_remove(w,c);free_cells(c);free(c);return false;
    }
    // Once a large load starts paging, keep validated input bytes for the
    // next eviction. A failed write leaves this page resident for retry.
    if(w->cache&&w->cache_buf)cache_write(w,c,data,length);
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
        if(!(n->pending&bit)){
            n->pending|=bit;
            if(!n->c)archive_page(w,n);
        }
    }
}
void put(World *w,Pos x,Pos y,Cell v){
    if(!w||x<=-LIMIT||x>=LIMIT||y<=-LIMIT||y>=LIMIT||v.id>=MAT_COUNT)return;
    Chunk *c=at(w,x,y);if(!c)return;
    Cell *p=&c->c[index_in(x,y)];if(memcmp(p,&v,sizeof(v))==0)return;
    *p=v;c->dirty=true;c->packed=false;++w->changed;wake(w,x,y);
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
    if(!w->table)return NULL;
    for(const Chunk *c=w->table[bucket(w,cx,cy)];c;c=c->hash_next)
        if(c->x==cx&&c->y==cy)return c;
    return NULL;
}
