#include "common.h"
#include "game/game_work.h"
#include "gfx/gfx_frame.h"
#include "gfx/movie.h"
#include "screen/loading.h"
#include "screen/screen_list.h"
#include "screen/screen_quad.h"
#include "sys/file.h"
#include "sys/pad.h"
#include "sys/sound.h"
#include "sys/vif_list.h"

/*
 * The picture shown while files are loaded, with a small game in it: a figure in the middle is thrown at one of seven
 * marks with the left stick, and comes back faster after each hit.
 */

#define MARKS 7
#define MARKS_SHOWN 4
#define PLAYERS 2
#define QUAD_MARK 2 /* the first mark among the pictures */
#define QUAD_FIGURE 10

#define HOME_X 225
#define HOME_Y 192
#define FRAMES 30.0f
#define END_TIME 37

typedef struct {
    s16 flags;
    s16 time; /* until it goes */
    s16 cell;
} LoadingMark;

/* LoadingMark.flags */
#define MARK_ON 1
#define MARK_HIT 2
#define MARK_LEAVING 4

typedef struct {
    s16 flags;
    s16 cell;
    s16 mark;
    f32 time; /* 8: until it is back */
    f32 pos[2];
    f32 step[2];
} LoadingFigure; /* 0x1C */

/* LoadingFigure.flags */
#define FIGURE_MOVING 1
#define FIGURE_BACK 2
#define FIGURE_DOWN 4 /* the other way, onto the one below */

typedef struct {
    s8 flags;
    s8 endTime;
    u8 isHeld[PLAYERS]; /* the stick */
    s32 time;
    Movie *movie; /* 8 */
    ScreenTex *tex;
    MoviePic *picture[4]; /* 0x10 */
    ScreenQuad *quad;    /* 0x20 */
    LoadingMark mark[MARKS];
    LoadingFigure figure[PLAYERS]; /* 0x50 */
    s32 markNum;                   /* 0x88 */
    f32 speed[PLAYERS];
} Loading; /* 0x94 */

/* Loading.flags */
#define LOADING_OVER 1
#define LOADING_FADES 2
#define LOADING_DAMAGE 4 /* the one below was hit */

extern Loading gLoading;

struct {
    LoadingFunc begin[2];
    LoadingFunc end[2];
} gLoadingStep = {{NULL}};

s32 Curtain_IsOn(s32 a);
void Curtain_Start(s32 a, s32 b, f32 c);
s32 TaskQueue_Update(void);
s64 func_00339410(void);

void Loading_Throw(s32 player, s32 mark) {
    if (!(gLoading.figure[player].flags & FIGURE_MOVING)) {
        gLoading.figure[player].flags |= FIGURE_MOVING;
        gLoading.figure[player].step[0] = gLoading.quad[QUAD_MARK + mark].x0 - gLoading.quad[QUAD_FIGURE + player].x0;
        gLoading.figure[player].step[1] = gLoading.quad[QUAD_MARK + mark].y0 - gLoading.quad[QUAD_FIGURE + player].y0;
        gLoading.figure[player].step[0] /= FRAMES / gLoading.speed[player];
        gLoading.figure[player].step[1] /= FRAMES / gLoading.speed[player];
        gLoading.figure[player].mark = mark;
        gLoading.quad[QUAD_FIGURE + player].isShown = 1;
    }
}

void Loading_ThrowDown(s32 player, s32 mark) {
    if (!(gLoading.figure[player].flags & FIGURE_MOVING)) {
        gLoading.figure[player].flags |= FIGURE_MOVING;
        gLoading.figure[player].step[0] = gLoading.quad[QUAD_MARK + mark].x0 - gLoading.quad[QUAD_FIGURE + player].x0;
        gLoading.figure[player].step[1] = gLoading.quad[QUAD_MARK + mark].y0 - gLoading.quad[QUAD_FIGURE + player].y0;
        gLoading.figure[player].step[0] /= FRAMES / gLoading.speed[player];
        gLoading.figure[player].step[1] /= FRAMES / gLoading.speed[player];
        gLoading.figure[player].mark = mark;
        gLoading.quad[QUAD_FIGURE + player].isShown = 1;
        gLoading.figure[player].step[0] = -gLoading.figure[player].step[0];
        gLoading.figure[player].step[1] = -gLoading.figure[player].step[1];
        gLoading.figure[player].flags |= FIGURE_DOWN;
    }
}

void Loading_Start(void) {
    s32 i;

    if (!(gGameWork->flags & 2)) {
        memset(&gLoading, 0, sizeof(Loading));
        gLoading.tex = gGameWork->unk14;
        TexFile_Fix(&gLoading.tex, (u32 *)gLoading.tex, (u32 *)gLoading.tex);
        gLoading.picture[0] = TEX_PICTURE(gLoading.tex, 0);
        gLoading.picture[1] = TEX_PICTURE(gLoading.tex, 1);
        gLoading.picture[2] = TEX_PICTURE(gLoading.tex, 2);
        gLoading.picture[3] = TEX_PICTURE(gLoading.tex, 2);
        gLoading.quad = (ScreenQuad *)ARCHIVE_PART(gGameWork->archive, 1);
        gGameWork->flags |= 2;
    }
    srand((s32)func_00339410());
    gLoading.flags = 0;
    gLoading.endTime = 0;
    gLoading.time = 0;
    gLoading.markNum = 0;
    gLoading.speed[1] = gLoading.speed[0] = 6.0f;
    gLoading.isHeld[0] = 0;
    gLoading.isHeld[1] = 0;
    memset(gLoading.mark, 0, sizeof(gLoading.mark));
    memset(gLoading.figure, 0, sizeof(gLoading.figure));
    gLoading.figure[1].pos[0] = gLoading.figure[0].pos[0] = HOME_X;
    gLoading.figure[1].pos[1] = gLoading.figure[0].pos[1] = HOME_Y;
    for (i = 0; i < MARKS; i++) {
        gLoading.quad[QUAD_MARK + i].alpha = 0;
    }
    for (i = 0; i < PLAYERS; i++) {
        gLoading.quad[QUAD_FIGURE + i].y0 = HOME_Y;
        gLoading.quad[QUAD_FIGURE + i].y1 = gLoading.quad[QUAD_FIGURE + i].y0 + 64;
        gLoading.quad[QUAD_FIGURE + i].x0 = HOME_X;
        gLoading.quad[QUAD_FIGURE + i].x1 = gLoading.quad[QUAD_FIGURE + i].x0 + 64;
        gLoading.quad[QUAD_FIGURE + i].cell.top = 0;
        gLoading.quad[QUAD_FIGURE + i].cell.bottom = gLoading.quad[QUAD_FIGURE + i].cell.top + 64;
        gLoading.quad[QUAD_FIGURE + i].cell.left = 0;
        gLoading.quad[QUAD_FIGURE + i].cell.right = gLoading.quad[QUAD_FIGURE + i].cell.left + 64;
        gLoading.quad[QUAD_FIGURE + i].cell.clut = 2;
        gLoading.quad[QUAD_FIGURE + i].alpha = 0x80;
    }
    gLoading.quad[QUAD_FIGURE + 1].isShown = 0;
    gLoading.movie = gGameWork->unkC;
    gLoading.movie->picture = gLoading.picture;
    Movie_SetRate(gLoading.movie, 30);
    Movie_Reset(gLoading.movie);
}

void Loading_Step(void) {
    MovieRef ref;
    s32 i;

    Movie_Step(gLoading.movie);
    if (!(gLoading.flags & LOADING_FADES)) {
        for (i = 0; i < PLAYERS; i++) {
            ScreenQuad *quad = &gLoading.quad[QUAD_FIGURE + i];

            if (gLoading.figure[i].flags & FIGURE_MOVING) {
                gLoading.figure[i].pos[0] += gLoading.figure[i].step[0];
                gLoading.figure[i].pos[1] += gLoading.figure[i].step[1];
                quad->x0 = gLoading.figure[i].pos[0];
                quad->x1 = quad->x0 + 64;
                quad->y0 = gLoading.figure[i].pos[1];
                quad->y1 = quad->y0 + 64;
                if (gLoading.figure[i].flags & FIGURE_BACK) {
                    gLoading.figure[i].time -= 1.0f;
                    if (gLoading.figure[i].time < 0.0f) {
                        gLoading.figure[i].flags = 0;
                        gLoading.figure[i].time = 0.0f;
                        gLoading.figure[i].pos[0] = HOME_X;
                        gLoading.figure[i].pos[1] = HOME_Y;
                        quad->x0 = HOME_X;
                        quad->x1 = HOME_X + 64;
                        quad->y0 = HOME_Y;
                        quad->y1 = HOME_Y + 64;
                    }
                }
            } else {
                gLoading.figure[i].pos[0] = HOME_X;
                gLoading.figure[i].pos[1] = HOME_Y;
                quad->x0 = HOME_X;
                quad->x1 = HOME_X + 64;
                quad->y0 = HOME_Y;
                quad->y1 = HOME_Y + 64;
            }
            gLoading.figure[i].cell ^= 1;
        }
    } else {
        for (i = 0; i < PLAYERS; i++) {
            gLoading.quad[QUAD_FIGURE + i].alpha -= 8;
            if (gLoading.quad[QUAD_FIGURE + i].alpha < 0) {
                gLoading.quad[QUAD_FIGURE + i].alpha = 0;
            }
        }
    }
    if (!(gLoading.flags & LOADING_FADES)) {
        while (gLoading.markNum < MARKS_SHOWN) {
            s32 mark = rand() % MARKS;

            if (!(gLoading.mark[mark].flags & MARK_ON)) {
                gLoading.mark[mark].flags = MARK_ON;
                gLoading.mark[mark].time = rand() % 15 + 30;
                gLoading.markNum++;
                gLoading.quad[QUAD_MARK + mark].alpha = 0x80;
            }
        }
    }
    if (!(gLoading.flags & LOADING_FADES)) {
        for (i = 0; i < PLAYERS; i++) {
            ScreenQuad *quad = &gLoading.quad[QUAD_FIGURE + i];

            if (gLoading.figure[i].flags & FIGURE_MOVING) {
                if (gLoading.figure[i].flags & FIGURE_DOWN) {
                    if (quad->y1 > 352) {
                        gLoading.figure[i].step[0] = 225.0f - quad->x0;
                        gLoading.figure[i].step[1] = 192.0f - gLoading.quad[QUAD_FIGURE + i].y0;
                        gLoading.figure[i].time = 10.0f;
                        gLoading.figure[i].step[0] /= 10.0f;
                        gLoading.figure[i].step[1] /= 10.0f;
                        gLoading.speed[1] = gLoading.speed[0] = 4.0f;
                        gLoading.figure[i].flags |= FIGURE_BACK;
                        gLoading.flags |= LOADING_DAMAGE;
                        Movie_FindClip(gLoading.movie, "mc_yamtya", &ref);
                        Movie_GotoClipLabel(gLoading.movie, &ref, "fr_damage");
                    }
                } else if (!(gLoading.figure[i].flags & FIGURE_BACK)) {
                    s32 mark = gLoading.figure[i].mark;
                    s32 dx = quad->x0 - gLoading.quad[QUAD_MARK + mark].x0;
                    s32 dy = quad->y0 - gLoading.quad[QUAD_MARK + mark].y0;

                    if (dx * dx + dy * dy < 2048) {
                        gLoading.figure[i].step[0] = 225.0f - quad->x0;
                        gLoading.figure[i].step[1] = 192.0f - gLoading.quad[QUAD_FIGURE + i].y0;
                        if ((gLoading.mark[mark].flags & MARK_ON) && !(gLoading.mark[mark].flags & MARK_HIT)) {
                            gLoading.mark[mark].flags |= MARK_HIT;
                            gLoading.speed[i] += 0.2f;
                            if (gLoading.speed[i] > 10.0f) {
                                gLoading.speed[i] = 10.0f;
                            }
                            gLoading.figure[i].step[0] /= FRAMES / gLoading.speed[i];
                            gLoading.figure[i].step[1] /= FRAMES / gLoading.speed[i];
                            gLoading.figure[i].time = FRAMES / gLoading.speed[i];
                        } else {
                            gLoading.figure[i].time = 10.0f;
                            gLoading.figure[i].step[0] /= 10.0f;
                            gLoading.figure[i].step[1] /= 10.0f;
                            gLoading.speed[i] = 6.0f;
                        }
                        gLoading.figure[i].flags |= FIGURE_BACK;
                    }
                }
            }
        }
    }
    for (i = 0; i < MARKS; i++) {
        if (gLoading.mark[i].flags & MARK_ON) {
            if ((gLoading.mark[i].flags & MARK_HIT) || (gLoading.mark[i].flags & MARK_LEAVING)) {
                gLoading.quad[QUAD_MARK + i].alpha -= 8;
                if (gLoading.quad[QUAD_MARK + i].alpha < 0) {
                    gLoading.quad[QUAD_MARK + i].alpha = 0;
                    gLoading.mark[i].flags = 0;
                    gLoading.markNum--;
                }
            } else {
                gLoading.mark[i].time--;
                if (gLoading.mark[i].time == -1) {
                    gLoading.mark[i].flags |= MARK_LEAVING;
                }
            }
            if (gLoading.mark[i].flags & MARK_HIT) {
                gLoading.mark[i].cell = 1;
            } else {
                gLoading.mark[i].cell = 0;
            }
        }
    }
}

#define STICK_TO(call)            \
    if (!gLoading.isHeld[i]) {    \
        call;                     \
        gLoading.isHeld[i] = 1;   \
    }

void Loading_Control(void) {
    s32 i;

    if (gLoading.flags & LOADING_FADES) {
        return;
    }
    if (gLoading.flags & LOADING_DAMAGE) {
        if (Movie_GetFlags(gLoading.movie) & MOVIE_END) {
            gLoading.flags ^= LOADING_DAMAGE;
        }
        return;
    }
    if (!Movie_TakesPad(gLoading.movie)) {
        return;
    }
    for (i = 0; i < PLAYERS; i++) {
        f32 x = Pad_GetStickScaled(i, PAD_AXIS_LX, 30);
        f32 y = Pad_GetStickScaled(i, PAD_AXIS_LY, 30);

        if (x >= 0.35f && y >= 0.35f) {
            STICK_TO(Loading_Throw(i, 6))
        } else if (x >= 0.35f && y <= -0.35f) {
            STICK_TO(Loading_Throw(i, 4))
        } else if (x <= -0.35f && y >= 0.35f) {
            STICK_TO(Loading_Throw(i, 0))
        } else if (x <= -0.35f && y <= -0.35f) {
            STICK_TO(Loading_Throw(i, 2))
        } else if (y <= -0.6f) {
            STICK_TO(Loading_Throw(i, 3))
        } else if (y >= 0.5f) {
            STICK_TO(Loading_ThrowDown(i, 3))
        } else if (x <= -0.6f) {
            STICK_TO(Loading_Throw(i, 1))
        } else if (x >= 0.6f) {
            STICK_TO(Loading_Throw(i, 5))
        } else {
            gLoading.isHeld[i] = 0;
        }
    }
}

void Loading_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    s32 i;

    PicSprite_Draw(0, 0, gLoading.quad);
    rect.top = 96;
    rect.bottom = 128;
    rect.left = 0;
    rect.right = 32;
    Movie_FindClip(gLoading.movie, "mc_ten", &ref);
    Movie_SetClipRect(gLoading.movie, &ref, &rect);
    rect.top = 64;
    rect.bottom = 96;
    rect.left = 0;
    rect.right = 128;
    Movie_FindClip(gLoading.movie, "now_loading", &ref);
    Movie_SetClipRect(gLoading.movie, &ref, &rect);
    {
        MovieRect cell[2] = {{0, 0, 64, 64, 2}, {32, 96, 64, 128, 2}};

        for (i = 0; i < PLAYERS; i++) {
            gLoading.quad[QUAD_FIGURE + i].cell = cell[gLoading.figure[i].cell];
        }
        PicSprite_DrawTex(gLoading.tex, &gLoading.quad[QUAD_FIGURE]);
    }
    {
        MovieRect cell[2] = {{64, 96, 128, 128, 2}, {64, 0, 128, 64, 2}};

        for (i = 0; i < MARKS; i++) {
            gLoading.quad[QUAD_MARK + i].cell = cell[gLoading.mark[i].cell];
        }
        PicSprite_DrawTex(gLoading.tex, &gLoading.quad[QUAD_MARK]);
    }
    Movie_Draw(gLoading.movie);
}

/* The figure and the marks fade out with the movie. */
#define LOADING_END()                                     \
    Movie_GotoLabel(gLoading.movie, "fr_out");            \
    gLoading.endTime = END_TIME;                          \
    gLoading.flags |= LOADING_FADES;                      \
    for (i = 0; i < MARKS; i++) {                         \
        gLoading.mark[i].flags = MARK_ON | MARK_HIT;      \
        gLoading.mark[i].cell = 1;                        \
        gLoading.quad[QUAD_MARK + i].alpha = 0x80;        \
    }

void Loading_Run(void) {
    s32 step = 0;
    s32 i;

    Loading_Start();
    do {
        if (gLoadingStep.begin[step] != NULL) {
            gLoadingStep.begin[step]();
        }
        File_QueueStep(1);
        gLoading.flags &= ~LOADING_OVER;
        do {
            Gfx_ShowFrame();
            VifList_Send();
            Pad_Update();
            Loading_Step();
            Loading_Draw();
            Gfx_WaitFrame();
            Loading_Control();
            gLoading.time++;
            if (File_QueueStep(0)) {
                if (!(gLoading.flags & LOADING_OVER)) {
                    if (step + 1 < 2) {
                        if (gLoadingStep.begin[step + 1] == NULL) {
                            LOADING_END()
                        }
                    } else {
                        LOADING_END()
                    }
                }
                gLoading.flags |= LOADING_OVER;
            }
        } while (!(gLoading.flags & LOADING_OVER) || --gLoading.endTime != -1);
        if (gLoadingStep.end[step] != NULL) {
            gLoadingStep.end[step]();
        }
        step++;
    } while (step < 2 && gLoadingStep.begin[step] != NULL);
    memset(&gLoadingStep, 0, sizeof(gLoadingStep));
    VifList_Reset();
}

void Loading_SetStep(u8 idx, LoadingFunc begin, LoadingFunc end) {
    gLoadingStep.begin[idx] = begin;
    gLoadingStep.end[idx] = end;
}

void Loading_RunSequence(void) {
    s32 i;

    func_00298158(1);
    Loading_Start();
    if (Curtain_IsOn(0)) {
        Curtain_Start(0, 1, 1.0f);
    }
    do {
        s32 isBusy;

        Gfx_ShowFrame();
        isBusy = TaskQueue_Update();
        VifList_Send();
        Pad_Update();
        Loading_Step();
        Loading_Draw();
        Gfx_WaitFrame();
        Loading_Control();
        gLoading.time++;
        if (!isBusy) {
            if (!(gLoading.flags & LOADING_OVER)) {
                LOADING_END()
            }
            gLoading.flags |= LOADING_OVER;
        }
    } while (!(gLoading.flags & LOADING_OVER) || --gLoading.endTime != -1);
    VifList_Reset();
    func_00298158(0);
}
