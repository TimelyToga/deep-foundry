#include "boreline.h"
#include "relay.h"
#include "sound.h"

static const int line[]={B_DRILL,B_BELT,B_CRATE};
// Only ordinary ground may be cut to install a casing. Treasure, veins,
// timber, walls and even shallow water all require a different site.
static const Id rock[]={M_STONE,M_SOIL,M_SILT,M_GRASS,M_SANDSTONE,M_GRAVEL,
    M_LIME_ROCK,M_GNEISS,M_GRANITE,M_MARBLE,M_BASALT,M_PERMAFROST};

bool bore_item(Id item){
    if(!item||item>=MAT_COUNT)return false;
    if(has(item,VEIN))return true;
    switch(item){
    case M_COAL:case M_SAND:case M_CLAY:case M_WOOD:case M_RESIN_WOOD:
    case M_SALT:case M_ICE:case M_SHALE:case M_SULFUR:case M_CRYSTAL:
    case M_QUARTZ:case M_DIAMOND:case M_AMETHYST:case M_RUBY:case M_OBSIDIAN:
    case M_DEEPSTONE:case M_CORESTONE:case M_RIFTSTONE:case M_GLIMMER:
    case M_STARDUST:case M_STASIS:case M_ECHO:case M_CORE:case M_SHARD:
        return true;
    default:
        for(int k=0;k<COUNT(rock);k++)if(item==rock[k])return true;
        return false;
    }
}

static bool live(const Building *b,int kind){
    return b&&b->kind==kind&&!b->ghost&&!b->disabled&&b->status!=PAUSED;
}

Building *bore_crate(Game *g,Building *b){
    if(!live(b,B_DRILL)||!bore_item(b->filter))return NULL;
    int d=b->dir^2;
    Building *belt=building_at(g,b->x+dx[d]*TILE,b->y+dy[d]*TILE);
    if(!live(belt,B_BELT)||belt->dir!=d||belt->filter!=b->filter)return NULL;
    Building *box=building_at(g,belt->x+dx[d]*TILE,belt->y+dy[d]*TILE);
    return live(box,B_CRATE)&&(!box->filter||box->filter==b->filter)?box:NULL;
}

typedef struct {int cells,loads;bool partial;} Budget;
// The longest existing shaft may start outside building range. Track the
// lanes it covers where a new shaft could cross or oppose it.
// A relay extends the shaft by half a tile. Store its two halves separately
// so a second bore can still reach an unclaimed cell at the far end.
typedef struct {uint8_t half[2][2];} Lanes;
typedef struct {Pos x,y;int side;Lanes *cells;} Claims;

static Lanes *lanes(Claims *c,Pos x,Pos y){
    Pos i=div_floor(x-c->x,TILE),j=div_floor(y-c->y,TILE);
    if(i<0||j<0||i>=c->side||j>=c->side)return NULL;
    return &c->cells[j*c->side+i];
}
static bool claimed(Claims *c,Pos x,Pos y){
    Lanes *l=lanes(c,x,y);
    if(!l)return false;
    int u=mod(x,TILE)-TILE/2,v=mod(y,TILE)-TILE/2;
    int vertical=l->half[1][v>=0],horizontal=l->half[0][u>=0];
    return (u>=-vertical&&u<vertical)||(v>=-horizontal&&v<horizontal);
}

// Mirror factory.c drill(): lanes start in the centre and alternate sides.
// A hard cell blocks the NEXT row. Its diggable neighbour can still be cut.
static int remaining(Game *g,Building *b,Point *first,Budget *budget,Claims *claims){
    if(!live(b,B_DRILL)||!bore_item(b->filter))return 0;
    int d=b->dir,width=2<<b->level,limit=drill_depth(g,b),n=0;
    int start=b->signal==1+d+4*b->level?b->counter%limit:0;
    const Chunk *chunk=NULL;
    for(int i=0;i<limit;i++){
        if(budget){
            if(budget->cells<width){budget->partial=true;break;}
            budget->cells-=width;
        }
        int depth=(start+i)%limit;
        int edge=d<2?TILE+depth:-1-depth;
        Pos x=b->x+(dx[d]?edge:TILE/2),y=b->y+(dy[d]?edge:TILE/2);
        if(x<=-LIMIT||y<=-LIMIT||x>=LIMIT||y>=LIMIT)break;
        Pos cx=div_floor(x,CH),cy=div_floor(y,CH);
        if(!chunk||chunk->x!=cx||chunk->y!=cy){
            chunk=world_probe(&g->w,cx,cy);
            if(!chunk||!chunk->c){
                if(budget){
                    if(!budget->loads){budget->partial=true;break;}
                    budget->loads--;
                }
                chunk=chunk_at(&g->w,cx,cy);
                if(!chunk){if(budget)budget->partial=true;break;}
            }
        }
        bool stop=false;
        for(int j=0;j<width;j++){
            int offset=(j&1)?-(j+1)/2:j/2;
            Pos u=x+(dy[d]?offset:0),v=y+(dx[d]?offset:0);
            Id raw=chunk->c[index_in(u,v)].id;
            if(!raw)continue;
            if(!diggable(raw,rank_of(g))){stop=true;continue;}
            if(mined(raw)!=b->filter)continue;
            if(claims&&claimed(claims,u,v))return 0;
            if(!n&&first)*first=(Point){u,v};
            n++;
        }
        if(stop)break;
    }
    return n;
}
int bore_remaining(Game *g,Building *b,Point *first){
    return remaining(g,b,first,NULL,NULL);
}

typedef struct {bool blocked,cut;uint16_t counts[COUNT(rock)];} Tile;
typedef struct {Pos x,y;int side;Tile *tiles;} Survey;
static Tile *tile(Survey *s,Pos x,Pos y){
    Pos i=(x-s->x)/TILE,j=(y-s->y)/TILE;
    if(i<0||j<0||i>=s->side||j>=s->side)return NULL;
    return &s->tiles[j*s->side+i];
}
static void protect(Survey *s,Pos x,Pos y,int rx,int ry){
    for(int j=-ry;j<=ry;j++)for(int i=-rx;i<=rx;i++){
        Tile *t=tile(s,x+i*TILE,y+j*TILE);
        if(t)t->blocked=true;
    }
}
static void exclusions(Game *g,Survey *s,Claims *c,Id item){
    // Do not seal working or planned shafts or build inside a furnace room.
    for(int i=0;i<g->s.used;i++){
        Building *b=&g->s.buildings[i];
        if(b->kind>=B_KILN_ROOM&&b->kind<=B_PLASMA_ROOM)protect(s,b->x,b->y,3,3);
        if(b->kind!=B_DRILL)continue;
        int level=target_level(g,b);
        int depth=drill_depth(g,&(Building){.level=level});
        if(b->x+depth<c->x||b->x-depth>c->x+c->side*TILE||
           b->y+depth<c->y||b->y-depth>c->y+c->side*TILE)continue;
        for(int n=0;n<depth;n+=TILE){
            Pos x=b->x+dx[b->dir]*(n+TILE),y=b->y+dy[b->dir]*(n+TILE);
            Building *stop=building_at(g,x,y);
            if(stop&&!stop->ghost)break;
            Tile *t=tile(s,x,y);
            if(t)t->blocked=true;
            Lanes *l=lanes(c,x,y);
            if(l&&(!b->filter||mined(b->filter)==item)){
                uint8_t *half=l->half[b->dir&1];
                int near=b->dir>=2;
                half[near]=max_i(half[near],1<<level);
                if(depth-n>=TILE)half[!near]=max_i(half[!near],1<<level);
            }
        }
    }
    if(g->w.terrain!=PLANET)return;
    for(Pos sector=div_floor(s->x+SECTOR/2,SECTOR);
        sector<=div_floor(s->x+s->side*TILE+SECTOR/2,SECTOR);sector++){
        for(int i=0;i<TIERS;i++){
            Point p=relay_site(g->w.seed,i,sector);
            protect(s,snap(p.x),snap(p.y)-2*TILE,6,i?4:10);
        }
    }
}

static void survey(Game *g,Survey *s,int radius,bool packs){
    int cut[MAT_COUNT]={0};
    for(int i=0;i<COUNT(rock);i++)if(diggable(rock[i],rank_of(g)))cut[rock[i]]=i+1;
    Pos bx=(Pos)floor(g->s.bot.x),by=(Pos)floor(g->s.bot.y);
    for(int j=0;j<s->side;j++)for(int i=0;i<s->side;i++){
        Pos x=s->x+i*TILE,y=s->y+j*TILE;
        Tile *t=tile(s,x,y);
        if(t->blocked)continue;
        t->blocked=true;
        if(llabs(x)>LIMIT-8192||llabs(y)>LIMIT-8192||building_at(g,x,y))continue;
        if(g->w.terrain==PLANET&&x>=-32&&x<32&&y>=-48&&y<0)continue;
        if(hypot(x+8-g->s.bot.x,y+16-g->s.bot.y)>radius)continue;
        if(x<=bx+3&&x+TILE>bx-3&&y<=by&&y+TILE>by-15)continue;
        Chunk *ch=at(&g->w,x,y);
        if(!ch)continue;
        Cell *site=ch->c+index_in(x,y);
        t->blocked=false;
        for(int v=0;v<TILE&&!t->blocked;v++)for(int u=0;u<TILE;u++){
            Id raw=site[v*CH+u].id;
            if(!raw)continue;
            if(!cut[raw]){t->blocked=true;break;}
            // A casing can replace grass alone without a construction
            // credit. As with a ghost site, that earns no harvested grass.
            t->cut|=raw!=M_GRASS;
            t->counts[cut[raw]-1]++;
        }
        if(packs&&!t->cut)memset(t->counts,0,sizeof t->counts);
    }
}

typedef struct {int keep[COUNT(rock)],drop[COUNT(rock)];} Spoil;

static bool better(const BorePlan *a,const BorePlan *b){
    if(!b->ore)return true;
    if(!!a->blocked!=!!b->blocked)return !a->blocked;
    int work=min_i(a->ore,a->fuel*BORE_CUTS),old=min_i(b->ore,b->fuel*BORE_CUTS);
    if(work!=old)return work>old;
    if(a->ore!=b->ore)return a->ore>b->ore;
    if(a->packs&&a->sites!=b->sites)return a->sites<b->sites;
    if(a->dig!=b->dig)return a->dig<b->dig;
    if(a->discard!=b->discard)return a->discard<b->discard;
    return a->stone<b->stone;
}

static void quote(Game *g,Id item,int level,bool packs,BorePlan *out,Spoil *spoil){
    *out=(BorePlan){.item=item,.level=level,.packs=packs};
    if(level<0||level>1){out->blocked="Choose a basic or wide bore.";return;}
    out->depth=drill_depth(g,&(Building){.level=level});
    int n=0;
    for(int k=0;k<COUNT(line);k++)for(int j=0;j<3;j++){
        Stack part=machines[line[k]].cost[j];
        if(!part.n)continue;
        int i=0;
        while(i<n&&out->parts[i].id!=part.id)i++;
        if(i>=COUNT(out->parts)-2){out->blocked="Review machine parts.";return;}
        if(i==n)n++;
        out->parts[i].id=part.id;
        out->parts[i].n+=part.n;
    }
    if(level)out->parts[n++]=(Stack){P_PLATE,2};
    if(g->s.p.sandbox||!unlocked(g,T_BORE)){out->blocked="Research Shale auger in campaign.";return;}
    if(level&&rank_of(g)<1){out->blocked="Reach Steam & bloom for the wide bore.";return;}
    if(packs&&!unlocked(g,T_ROBOTICS)){out->blocked="Research Servo control for cell pack excavation.";return;}
    if(!bore_item(item)){out->blocked="Choose a mining material.";return;}
    if(!diggable(item,rank_of(g))){out->blocked="A higher drill grade is required.";return;}
    int available=MAX_BUILDINGS-g->s.used;
    for(int i=g->free_hint;i<g->s.used&&available<3;i++)available+=!g->s.buildings[i].kind;
    if(available<3){out->blocked="Free three machine slots.";return;}
    int r=min_i(reach(g),BORE_RADIUS),side=2*(r/TILE+2)+1;
    Survey s={snap((Pos)floor(g->s.bot.x))-side/2*TILE,
        snap((Pos)floor(g->s.bot.y)-8)-side/2*TILE,side,calloc(side*side,sizeof(Tile))};
    int pad=(out->depth+TILE-1)/TILE;
    Claims c={s.x-pad*TILE,s.y-pad*TILE,side+2*pad,NULL};
    c.cells=calloc(c.side*c.side,sizeof(Lanes));
    if(!s.tiles||!c.cells){
        free(s.tiles);free(c.cells);
        out->blocked="Insufficient survey memory.";return;
    }
    exclusions(g,&s,&c,item);
    survey(g,&s,r,packs);
    int space[COUNT(rock)];
    for(int k=0;k<COUNT(rock);k++)space[k]=free_space(g,rock[k]);
    int steam=spare_steam(g),batch=excavation_batch(g);
    int credit=g->s.p.excavation_credit,available_packs=automation_stock(g,P_BATTERY);
    for(int j=0;j<side;j++)for(int i=0;i<side;i++)for(int d=0;d<4;d++){
        Pos x=s.x+i*TILE,y=s.y+j*TILE;
        Tile *site[3]={&s.tiles[j*side+i],tile(&s,x-dx[d]*TILE,y-dy[d]*TILE),
            tile(&s,x-dx[d]*2*TILE,y-dy[d]*2*TILE)};
        if(site[0]->blocked||!site[1]||site[1]->blocked||!site[2]||site[2]->blocked)continue;
        Building bore={.x=x,.y=y,.kind=B_DRILL,.dir=d,.filter=item,.level=level};
        BorePlan p={.item=item,.x=x,.y=y,.dir=d,.depth=out->depth,.level=level,.packs=packs};
        p.ore=remaining(g,&bore,&p.first,NULL,&c);
        if(!p.ore)continue;
        Spoil cut={0};
        for(int k=0;k<COUNT(rock);k++){
            int total=site[0]->counts[k]+site[1]->counts[k]+site[2]->counts[k];
            p.stone+=total;
            cut.keep[k]=min_i(total,space[k]);
            cut.drop[k]=total-cut.keep[k];
            if(cut.drop[k]&&!p.full&&!g->s.p.discard_excess[rock[k]]){
                p.full=rock[k];p.blocked="Make pack space for excavated ground.";
            }
            p.discard+=cut.drop[k];
        }
        p.sites=site[0]->cut+site[1]->cut+site[2]->cut;
        if(packs){
            // This line installs immediately. Pending ghost plans have not
            // yet paid, so only unused credit in the pack counts here.
            p.cells=(max_i(0,p.sites-credit)+batch-1)/batch;
            p.credit=credit+p.cells*batch-p.sites;
            if(p.cells>available_packs)p.blocked="Need more cell packs above reserve.";
        }else p.dig=(p.stone+BORE_CUTS-1)/BORE_CUTS;
        p.fuel=min_i(BATCH,min_i(max_i(0,steam-p.dig),(p.ore+BORE_CUTS-1)/BORE_CUTS));
        if(!p.fuel)p.blocked="Keep enough steam above reserve to start mining.";
        if(!better(&p,out))continue;
        memcpy(p.parts,out->parts,n*sizeof *p.parts);
        if(p.cells)p.parts[n]=(Stack){P_BATTERY,p.cells};
        *out=p;*spoil=cut;
    }
    free(s.tiles);
    free(c.cells);
    if(!out->ore)out->blocked="No clear line here. Move closer to a deposit.";
    else if(!afford(g,out->parts,n,1))out->blocked="Gather the missing machine parts.";
}

void bore_plan_options(Game *g,Id item,int level,bool packs,BorePlan *out){
    Spoil spoil;
    quote(g,item,level,packs,out,&spoil);
}

void bore_plan(Game *g,Id item,BorePlan *out){
    bore_plan_options(g,item,0,false,out);
}

void bore_bill(Game *g,const BorePlan *p,SupplyBill *out){
    *out=(SupplyBill){0};
    for(int i=0;i<COUNT(p->parts);i++){
        Stack s=p->parts[i];
        if(!s.n)continue;
        out->ids[out->count++]=s.id;
        out->need[s.id]=s.n;
    }
    if(p->ore){
        out->ids[out->count++]=M_STEAM;
        out->need[M_STEAM]=p->dig+max_i(1,p->fuel);
    }
    supply_snapshot(g,out);
}

static bool same_plan(const BorePlan *a,const BorePlan *b){
    for(int i=0;i<COUNT(a->parts);i++)
        if(a->parts[i].id!=b->parts[i].id||a->parts[i].n!=b->parts[i].n)return false;
    return !a->blocked&&a->x==b->x&&a->y==b->y&&a->dir==b->dir&&a->depth==b->depth&&
        a->level==b->level&&a->packs==b->packs&&a->sites==b->sites&&a->cells==b->cells&&a->credit==b->credit&&
        a->first.x==b->first.x&&a->first.y==b->first.y&&a->ore==b->ore&&a->fuel==b->fuel&&
        a->dig==b->dig&&a->stone==b->stone&&a->discard==b->discard;
}

const char *bore_build(Game *g,const BorePlan *approved){
    if(!approved)return "Choose a line first.";
    BorePlan p;Spoil cut;
    quote(g,approved->item,approved->level,approved->packs,&p,&cut);
    if(p.blocked)return p.blocked;
    if(!same_plan(approved,&p))return "Site or bill changed. Review the new line.";
    // Every place() precondition was checked together, including machine
    // slots and shared wood. Retain the original cells in case those rules
    // change. Do not credit any ground or put fuel in a half-built line.
    Cell before[COUNT(line)][TILE][TILE];
    Building *built[COUNT(line)]={0};
    int d=p.dir^2;
    for(int i=0;i<COUNT(line);i++){
        Pos x=p.x+dx[d]*i*TILE,y=p.y+dy[d]*i*TILE;
        for(int j=0;j<TILE;j++)for(int k=0;k<TILE;k++)
            before[i][j][k]=read_cell(&g->w,x+k,y+j);
        rect_cells(&g->w,x,y,TILE,TILE,M_AIR);
        built[i]=place(g,line[i],x,y,i?d:p.dir,false);
        if(!built[i]||(!i&&p.level&&!upgrade_machine(g,built[i]))){
            if(built[i])remove_building(g,built[i]);
            for(int j=i-1;j>=0;j--)remove_building(g,built[j]);
            for(int j=0;j<=i;j++)for(int v=0;v<TILE;v++)for(int u=0;u<TILE;u++)
                put(&g->w,p.x+dx[d]*j*TILE+u,p.y+dy[d]*j*TILE+v,before[j][v][u]);
            return "Unable to install the entire line.";
        }
        built[i]->filter=p.item;
    }
    g->s.p.amount[M_STEAM]-=p.dig+p.fuel;
    if(p.packs){
        g->s.p.amount[P_BATTERY]-=p.cells;
        g->s.p.excavation_credit=p.credit;
        g->s.p.cleared_sites+=p.sites;
    }
    built[0]->slots[STOCK-1]=(Stack){M_STEAM,p.fuel};
    for(int k=0;k<COUNT(rock);k++)if(cut.keep[k]){
        Id id=rock[k];
        gain(g,id,cut.keep[k]);
        uint64_t old=g->s.p.harvested[id];
        g->s.p.harvested[id]=UINT64_MAX-old<(uint64_t)cut.keep[k]?UINT64_MAX:old+cut.keep[k];
    }
    chime(g,SND_BUILD);
    notice(g,0x65ebe0,"%s line installed   /   %d steam loaded",name_of(p.item),p.fuel);
    return NULL;
}

// Two opposing bores can feed one crate. Count each material there once,
// even if a player also connected a different material to the same crate.
bool bore_first_feed(Game *g,Building *b,Building *box){
    for(int d=0;d<b->dir;d++){
        Building *other=building_at(g,box->x+dx[d]*2*TILE,box->y+dy[d]*2*TILE);
        if(other&&other->dir==d&&other->filter==b->filter&&bore_crate(g,other)==box)return false;
    }
    return true;
}

typedef struct {Building *bore,*box;int refill,collect;} Transfer;

static void manifest(Game *g,Id item,BoreFleet *out,Transfer *moves,int start,bool freight_only){
    *out=(BoreFleet){.item=item,.start=start};
    if(g->s.p.sandbox||!unlocked(g,T_BORE)||(item&&!bore_item(item)))return;
    int packed[MAT_COUNT]={0};
    int steam=spare_steam(g);
    int freight=min_i(inventory(g,M_STEAM),INT_MAX/BORE_FREIGHT)*BORE_FREIGHT;
    // A fully upgraded bore can span hundreds of pages. Keep mass surveys
    // bounded, and let the player collect from every crate independently.
    Budget budget={10*1024*1024,1024,false};
    for(int j=0;j<g->s.used;j++){
        int i=(j+start)%g->s.used;
        Building *b=&g->s.buildings[i];
        if(item&&b->filter!=item)continue;
        Building *box=bore_crate(g,b);
        if(!box)continue;
        Id id=b->filter;
        bool stopped=budget.partial;
        int ore=freight_only?0:remaining(g,b,NULL,&budget,NULL);
        if(!stopped&&budget.partial)out->next=i;
        Stack tank=b->slots[STOCK-1];
        int fuel=tank.id==M_STEAM?tank.n:0;
        int need=0;
        if(!tank.id||tank.id==M_STEAM){
            int full=(max_i(0,ore-b->fuel)+BORE_CUTS-1)/BORE_CUTS;
            need=max_i(0,min_i(BATCH,full)-fuel);
        }
        int stored=bore_first_feed(g,b,box)?stock_count(box,id):0;
        int room=min_i(stored,max_i(0,free_space(g,id)-packed[id]));
        packed[id]+=room;
        int collect=min_i(room,freight-out->collect);
        int refill=min_i(need,steam-out->refill);
        if(moves)moves[out->lines]=(Transfer){b,box,refill,collect};
        out->lines++;
        out->ore+=min_i(ore,INT_MAX-out->ore);
        out->fuel+=fuel;
        out->stored+=stored;
        out->room+=room;
        out->need+=need;
        out->refill+=refill;
        out->collect+=collect;
    }
    out->shipping=(out->collect+BORE_FREIGHT-1)/BORE_FREIGHT;
    out->partial=budget.partial;
}

void bore_fleet(Game *g,Id item,int start,BoreFleet *out){
    // Resume at the first incomplete shaft, including the partly surveyed
    // row. One full bore always fits even at maximum grade and reach.
    manifest(g,item,out,NULL,start>=0&&start<g->s.used?start:0,false);
}

static const char *service(Game *g,const BoreFleet *approved,bool freight){
    if(!approved||approved->start<0||approved->start>=g->s.used)return "Connect a filtered line first.";
    Transfer *moves=calloc(g->s.used,sizeof *moves);
    if(!moves)return "Not enough memory to prepare this shipment.";
    BoreFleet p;
    manifest(g,approved->item,&p,moves,approved->start,freight);
    const char *error=NULL;
    if(!p.lines)error="Connect a filtered line first.";
    else if(freight&&!p.collect)
        error=!p.stored?"No ore in connected crates.":!p.room?"Free pack space first.":"Need steam for freight.";
    else if(!freight&&!p.refill)error=p.need?"Need steam for the bores.":"No more steam needed.";
    // A running belt can deliver between preview and click. Leave new cargo
    // in its crate. Never raise the bill or accept a reduced freight fee.
    else if(p.lines!=approved->lines||
            (freight?(approved->collect<=0||approved->collect>p.collect||
                      approved->shipping!=(approved->collect+BORE_FREIGHT-1)/BORE_FREIGHT):
                     (approved->refill<=0||approved->refill>p.refill)))
        error="Order changed. Pause to hold the quote.";
    if(!error){
        int left=freight?approved->collect:approved->refill;
        for(int i=0;i<p.lines&&left;i++){
            Transfer t=moves[i];
            if(freight&&t.collect){
                Id id=t.bore->filter;
                int n=stock_take(t.box,id,min_i(left,t.collect));
                gain(g,id,n);left-=n;
            }else if(!freight&&t.refill){
                int n=stock_add(t.bore,M_STEAM,min_i(left,t.refill));
                g->s.p.amount[M_STEAM]-=n;left-=n;
            }
        }
        if(freight)g->s.p.amount[M_STEAM]-=approved->shipping;
        chime(g,SND_CRAFT);
        if(freight)notice(g,0x65ebe0,"Collected %d   /   %d steam for freight",approved->collect,approved->shipping);
        else notice(g,0x65ebe0,"Loaded %d steam",approved->refill);
    }
    free(moves);
    return error;
}

const char *bore_collect(Game *g,const BoreFleet *plan){return service(g,plan,true);}
const char *bore_refill(Game *g,const BoreFleet *plan){return service(g,plan,false);}
