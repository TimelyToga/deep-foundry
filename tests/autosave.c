#define _POSIX_C_SOURCE 200809L
#include "game.h"
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <zlib.h>

#define CHECK(expr)                                                                                          \
    do {                                                                                                     \
        if (!(expr)) {                                                                                       \
            fprintf(stderr, "Autosave line %d: %s\n", __LINE__, #expr);                                      \
            return false;                                                                                    \
        }                                                                                                    \
    } while (0)

static double wall_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000. + t.tv_nsec * .000001;
}

static bool same_file(const char *a, const char *b) {
    FILE *one = fopen(a, "rb"), *two = fopen(b, "rb");
    bool equal = one && two;
    unsigned char x[8192], y[8192];
    while (equal) {
        size_t n = fread(x, 1, sizeof x, one);
        equal = n == fread(y, 1, sizeof y, two) && !memcmp(x, y, n);
        if (!n)
            break;
    }
    if (one)
        fclose(one);
    if (two)
        fclose(two);
    return equal;
}

static bool archive(Game *g, const char *path, int count) {
    game_init(g, 1729, EMPTY, true);
    World *w = &g->w;
    // Start with a real compressed page. Reuse its layout at widely
    // separated coordinates to cross the old 100,000-page boundary.
    put(w, 7, 7, heated(M_FRAME, 88));
    tick_clock(w);
    Chunk *seed = chunk_at(w, 0, 0);
    unsigned char bytes[AREA * sizeof(Cell) + 512];
    uint32_t length = 0;
    CHECK(world_pack(w, seed, bytes, &length));
    for (int i = 1; i < count; i++) {
        tick_clock(w);
        CHECK(world_unpack(w, i * 17, -i, 1, 0, bytes, length));
        world_trim(w, 32);
    }
    CHECK(w->total == count && !w->io_error);
    double start = wall_ms();
    CHECK(start_autosave(g, path));
    double snapshot = wall_ms() - start;
    put(w, 7, 7, heated(M_FRAME, 160));
    CHECK(finish_autosave(g, true) == SAVE_DONE);
    double writer = wall_ms() - start;
    CHECK(read_cell(w, 7, 7).t == 160);
    if (count == 1048576) {
        put(w, -222, 999, heated(M_FRAME, 103));
        CHECK(!start_autosave(g, path) && !save_game(g, path));
    }
    struct stat st;
    CHECK(!stat(path, &st));
    start = wall_ms();
    CHECK(load_game(g, path) && w->total == count && w->resident <= 128);
    double reload = wall_ms() - start;
    for (int i = 0; i < count; i += 499) {
        Cell v = read_cell(w, (Pos)i * 17 * CH + 7, -(Pos)i * CH + 7);
        CHECK(v.id == M_FRAME && v.t == 88);
    }
    CHECK(read_cell(w, (Pos)(count - 1) * 17 * CH + 7, -(Pos)(count - 1) * CH + 7).t == 88);
    printf("Archive: %d pages, %lld bytes. Foreground %.2f ms, saved %.2f ms, reload %.2f ms.\n", count,
           (long long)st.st_size, snapshot, writer, reload);
    return true;
}

static bool collision(Game *g, const char *path, const char *ref) {
    game_init(g, 2177, EMPTY, true);
    g->silent = true;
    World *w = &g->w;
    CHECK(finish_autosave(g, false) == SAVE_IDLE);
    Building *crate = place(g, B_CRATE, 64, 64, 0, false);
    CHECK(crate && stock_add(crate, M_CU, 45) == 45);
    for (int i = 0; i < 192; i++)
        put(w, i * CH + 7, -7, heated(M_FRAME, 100 + i));
    tick_clock(w);
    world_trim(w, 1);
    const Chunk *c = world_probe(w, 0, -1);
    CHECK(c && c->packed && !c->c);
    // An edit beside an unloaded page updates its saved wake mask without
    // bringing the page back into memory.
    uint64_t bit = block_bit(0, -43);
    CHECK(!(c->pending & bit));
    put(w, -1, -43, cell(M_WATER));
    CHECK(!c->c && (c->pending & bit) && w->directory[c->row].pending == c->pending);
    int64_t baseline = 0;
    for (int pass = 0; pass < 8; pass++) {
        int value = pass % 2 ? 332 : 228;
        put(w, 91, 4, heated(M_FRAME, value));
        const Chunk *cold = world_probe(w, 4, -1);
        CHECK(cold && !cold->c);
        int old = read_cell(w, 7, -7).t;
        CHECK(c->packed && save_game(g, ref));
        int64_t offset = c->offset;
        CHECK(start_autosave(g, path) && !start_autosave(g, ref) && c->pinned);
        put(w, 7, -7, heated(M_FRAME, value + 1));
        put(w, 4 * CH + 7, -7, heated(M_FRAME, value + 2));
        put(w, 91, 4, heated(M_FRAME, 116));
        tick_clock(w);
        CHECK(chunk_at(w, -20, -20));
        world_trim(w, 1);
        CHECK(!c->c && c->packed && c->offset != offset && c->spare_offset == offset);
        CHECK(stock_take(crate, M_CU, 1) == 1);
        g->s.p.elapsed += 42;
        CHECK(finish_autosave(g, true) == SAVE_DONE && !g->saving && !w->saving);
        CHECK(same_file(path, ref) && read_cell(w, 7, -7).t == value + 1);
        Game *other = calloc(1, sizeof *other);
        CHECK(other && load_game(other, path));
        CHECK(other->w.frame + 1 == g->w.frame && other->s.p.elapsed == g->s.p.elapsed - 42 &&
              stock_count(other->s.buildings, M_CU) == 45 - pass);
        CHECK(read_cell(&other->w, 7, -7).t == old && read_cell(&other->w, 91, 4).t == value);
        CHECK(world_probe(&other->w, 0, -1)->pending & bit);
        CHECK(read_cell(&other->w, 4 * CH + 7, -7).t == (pass ? (pass % 2 ? 230 : 334) : 104));
        game_free(other);
        free(other);
        if (pass == 2)
            baseline = w->cache_end;
        if (pass > 2)
            CHECK(w->cache_end == baseline);
    }
    // A broken backing page must never replace the last good disk image.
    unsigned char damage = 0;
    CHECK(c->packed && pwrite(fileno(w->cache), &damage, 1, c->offset) == 1);
    CHECK(start_autosave(g, path) && finish_autosave(g, true) == SAVE_FAILED && w->io_error);
    CHECK(same_file(path, ref) && load_game(g, path) && !g->w.io_error);
    g->s.p.elapsed = 83;
    CHECK(start_autosave(g, path));
    g->s.p.elapsed = 91;
    CHECK(save_game(g, path) && !g->saving && load_game(g, path) && g->s.p.elapsed == 91);
    CHECK(start_autosave(g, path));
    game_free(g);
    CHECK(!g->saving && load_game(g, path) && g->s.p.elapsed == 91);
    puts("Autosave: eight concurrent edit cycles matched synchronous saves byte for byte. Cache slots "
         "reused. Recovery and manual overwrite passed.");
    return true;
}

static bool upgrade(Game *g, const char *path) {
    const char *old = "tests/fixtures/starfall-v12.timtech";
    char backup[160];
    snprintf(backup,sizeof backup,"%s.v12.bak",path);
    FILE *src = fopen(old,"rb"), *dest = fopen(path,"wb");
    CHECK(src && dest);
    unsigned char block[65536];
    size_t n;
    while ((n = fread(block,1,sizeof block,src))) CHECK(fwrite(block,1,n,dest)==n);
    CHECK(!ferror(src) && fclose(src)==0 && fclose(dest)==0);
    CHECK(load_game(g,path) && g->s.p.helios.credit==221);
    float original=g->s.bot.hp;
    g->s.bot.hp=original>50?24:71;
    CHECK(start_autosave(g,path) && finish_autosave(g,true)==SAVE_DONE);
    CHECK(same_file(old,backup) && load_game(g,path) && g->s.bot.hp!=(float)original);
    CHECK(save_game(g,path) && same_file(old,backup));
    CHECK(load_game(g,backup) && g->s.p.helios.credit==221 && g->s.bot.hp==original);
    CHECK(unlink(backup)==0);
    // Never let this writer replace a slot from a future version.
    dest=fopen(path,"r+b");
    uint32_t future=999;
    CHECK(dest && !fseek(dest,8,SEEK_SET) && fwrite(&future,sizeof future,1,dest)==1 && !fclose(dest));
    CHECK(!save_game(g,path));
    src=fopen(path,"rb");
    uint32_t version;
    CHECK(src && !fseek(src,8,SEEK_SET) && fread(&version,sizeof version,1,src)==1 && !fclose(src));
    CHECK(version==future && unlink(path)==0);
    puts("Autosave: kept the complete v12 world through a background upgrade and a manual save. Future slot preserved.");
    return true;
}

int test_autosave(void) {
    char a[] = "/tmp/timtech-async-XXXXXX", b[] = "/tmp/timtech-ref-XXXXXX";
    int first = mkstemp(a), second = mkstemp(b);
    if (first >= 0)
        close(first);
    if (second >= 0)
        close(second);
    Game *g = calloc(1, sizeof *g);
    bool ok = first >= 0 && second >= 0 && g && collision(g, a, b);
    if (ok) ok = upgrade(g, a);
    const char *big = getenv("TIMTECH_ARCHIVE");
    if (ok && big) {
        game_free(g);
        ok = archive(g, a, !strcmp(big, "million") ? 1048576 : 100257);
    }
    if (g)
        game_free(g);
    free(g);
    unlink(a);
    unlink(b);
    return !ok;
}
