#pragma once
#include "app.h"

// Search links carry the exact producing recipe, including a byproduct.
// A machine result has its building kind in id and no item.
typedef struct {int id; Id item;} StudyHit;

// Browser history lives only as long as a panel is open. The snapshot contains
// selections, never game data. Returning to a recipe rechecks today's stock.
typedef struct {
    Panel panel;
    int tab,scroll,detail,sub,selected,filter,recipe,qty,station_hint;
    StudyHit study_hit;
    int focus;
    char search[96];
} Visit;
typedef struct Industry {
    Visit history[32];
    int count;
    bool following,entered;
    StudyHit study_hit;
    char query[96];
    char message[144];
    Color color;
    double until;
    // Last displayed quick orders. Never spend for a different recipe
    // when a live filter changes between drawing the card and clicking it.
    struct {Rect rect; int recipe;} cards[24];
    int card_count;
} Industry;


typedef struct {Rect r;int cols,rows,first,last;} Grid;
void industry_report(App *a,const char *message,Color color);
void industry_message(App *a,Rect r,const char *fallback,Color color);
void industry_browse(App *a,Panel panel,int id,int qty);
int industry_lock(Game *g,int ri);
bool industry_tile(App *a,Rect r,bool selected);
Grid industry_grid(App *a,Rect r,int count,int cols,int height,int *scroll,int reveal);
Rect industry_slot(Grid g,int i);
void industry_empty(App *a,Rect r,const char *line);
bool industry_cost_rows(App *a,Rect r,const Stack *cost,int len,int batches);
void industry_recipe_inputs(const Recipe *q,char *inputs,size_t size);
bool industry_input_match(int ri,const char *query);
bool industry_recipe_match(int ri,const char *query);
void crafting_panel(App *a,Rect list,Rect detail,bool reveal);
