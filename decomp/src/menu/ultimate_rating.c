#include "common.h"
#include "battle/battle_main.h"
#include "menu/ultimate.h"
#include "menu/ultimate_fight.h"
#include "screen/yes_no.h"

/*
 * Ultimate Battle, behind each fight: marks and points for the health that is left, the time, the hits and the damage,
 * and further points for what the player did well. After a defeat the player can fight again.
 */

#define RATING_MOVIES 3
#define BONUSES 41
#define ROWS 5 /* of the bonuses */
#define TEXT_BONUS 0x61
#define MSG_AGAIN 0x8A
#define LEAVE_WAIT 15
#define COUNT_STEP 13 /* the points go up by that much in each picture */
#define COUNT_WAIT 5

/* What is rated: indices of value, rank, points and shown. */
enum { RATE_HEALTH, RATE_TIME, RATE_HITS, RATE_DAMAGE, RATE_ALL, RATE_BONUS, RATES };

/* UltimateRating.score */
enum { SCORE_ALL, SCORE_SHOWN };

#define RANK_WORST 5

/* The limits of the marks, one for each course. */
typedef struct {
    s32 limit[RATES - 1][6];
} RatingLimits; /* 0x78 */

typedef struct {
    void *file;
    u32 *archive;
    u32 *voices; /* 8 */
    u32 *texts;
    Movie movie[RATING_MOVIES]; /* 0x10: behind, the guide, in front */
    PictureTex *back;           /* 0x88 */
    MoviePic *picture[22];      /* 0x8C */
    MoviePic *backPicture[4];   /* 0xE4 */
    MoviePic *guidePicture[2];  /* 0xF4 */
    s32 flags;                  /* 0xFC */
    s32 unk100;
    s32 line;
    s32 unk108;
    s32 wait; /* 0x10C: until the screen gets dark */
    s32 isGreeted;
    s32 unk114;
    s32 step; /* 0x118 */
    s32 mouth;
    s32 exp; /* 0x120: of the next opponents */
    s32 value[RATES];
    s32 rank[RATES];   /* 0x13C */
    s32 score[2][RATES]; /* 0x154: the points, and what is shown of them while they count up */
    s32 total;         /* 0x184: the sum of those */
    s32 bonus[BONUSES];
    s32 bonusNum; /* 0x22C */
    s32 top;      /* the first bonus that is shown */
    s32 countWait;
    s32 unk238;
    s32 state; /* 0x23C: STATE_* */
    s32 unk240;
    s32 answer;
    s32 message;
    Item *item; /* 0x24C */
    ItemParam *param;
    UltimateTeam *team;
    UltimateEnemy *enemy;
    s32 *bonusPoints;
    RatingLimits *limits; /* 0x260 */
    UltimateCourse *course;
    MovieRect *font;
} UltimateRating; /* 0x26C */

/* UltimateRating.flags */
#define RATING_CHOSEN 1
#define RATING_LEAVE 2
#define RATING_COUNTS(n) (4 << (n))
#define RATING_COUNTS_ANY 0xFC
#define RATING_LOST 0x100

/* UltimateRating.step */
enum { STEP_COUNT, STEP_POINTS, STEP_BONUSES, STEP_LOST };

/* UltimateRating.state: the question whether to fight again. */
enum { STATE_OVER, STATE_OPEN, STATE_ASK, STATE_YES, STATE_NO };

UltimateRating *gUltimateRating = NULL;

/* Prints a text of one or two lines around the middle of the same place. */
void UltimateRating_DrawText(Movie *movie, MovieRef *ref, s32 dx, s32 dy, u32 *archive, s32 idx, s32 align) {
    s32 x;
    s32 y;
    f32 alpha;

    if (idx < 0 || ref->idx < 0) {
        return;
    }
    Movie_GetClipPos(movie, ref, &x, &y);
    alpha = Movie_GetClipAlpha(movie, ref);
    switch (Text_CountLines(ARCHIVE_PART(archive, idx))) {
        case 1:
            y += 6;
            break;
        case 2:
            y -= 6;
            break;
    }
    Text_PushStyle();
    Text_SetAlign(align);
    Text_SetColorRgba(0xFF, 0xFF, 0xFF, (s32)(alpha * 128.0f));
    Text_SetEdge(TEXT_EDGE_ALL);
    Text_SetEdgeSize(1, 2);
    Text_SetEdgeColor(((s32)(alpha * 64.0f) << 24) | 0x202020);
    Text_PrintAt(x + dx, y + dy, ARCHIVE_PART(archive, idx));
    Text_PopStyle();
}

/* Seconds as the digits of h:mm:ss, at most 9:59:59. */
s32 UltimateRating_GetClock(s32 time) {
    s32 max = 95959;
    s32 hours;
    s32 minutes;
    s32 clock;

    hours = time / 3600;
    time -= hours * 3600;
    minutes = time / 60;
    time -= minutes * 60;
    clock = hours * 10000 + minutes * 100 + time;
    return clock > max ? max : clock;
}

#define LIMIT(n) gUltimateRating->limits[ULTIMATE.course].limit[kind][n]
#define LIMIT_OF(rate, n) gUltimateRating->limits[ULTIMATE.course].limit[rate][n]

/* The mark: the more the better, but the less time the better. */
s32 UltimateRating_GetRank(s32 kind) {
    s32 rank = 0;
    s32 sum;
    s32 i;

    switch (kind) {
        case RATE_HEALTH:
            if (ULTIMATE.flags & ULTIMATE_FLAG_RETRY) {
                rank = 5;
            } else if (LIMIT_OF(RATE_HEALTH, 0) >= gUltimateRating->value[RATE_HEALTH]) {
                rank = 5;
            } else if (LIMIT_OF(RATE_HEALTH, 1) >= gUltimateRating->value[RATE_HEALTH]) {
                rank = 4;
            } else if (LIMIT_OF(RATE_HEALTH, 2) >= gUltimateRating->value[RATE_HEALTH]) {
                rank = 3;
            } else if (LIMIT_OF(RATE_HEALTH, 3) >= gUltimateRating->value[RATE_HEALTH]) {
                rank = 2;
            } else if (LIMIT_OF(RATE_HEALTH, 4) >= gUltimateRating->value[RATE_HEALTH]) {
                rank = 1;
            } else {
                rank = 0;
            }
            break;
        case RATE_TIME:
            if (LIMIT_OF(RATE_TIME, 5) >= gUltimateRating->value[RATE_TIME]) {
                rank = 0;
            } else if (LIMIT_OF(RATE_TIME, 4) >= gUltimateRating->value[RATE_TIME]) {
                rank = 1;
            } else if (LIMIT_OF(RATE_TIME, 3) >= gUltimateRating->value[RATE_TIME]) {
                rank = 2;
            } else if (LIMIT_OF(RATE_TIME, 2) >= gUltimateRating->value[RATE_TIME]) {
                rank = 3;
            } else if (LIMIT_OF(RATE_TIME, 1) >= gUltimateRating->value[RATE_TIME]) {
                rank = 4;
            } else {
                rank = 5;
            }
            break;
#define RANK_UP(rate, val)                    \
    if (LIMIT_OF(rate, 0) >= (val)) {         \
        rank = 5;                             \
    } else if (LIMIT_OF(rate, 1) >= (val)) {  \
        rank = 4;                             \
    } else if (LIMIT_OF(rate, 2) >= (val)) {  \
        rank = 3;                             \
    } else if (LIMIT_OF(rate, 3) >= (val)) {  \
        rank = 2;                             \
    } else if (LIMIT_OF(rate, 4) >= (val)) {  \
        rank = 1;                             \
    } else {                                  \
        rank = 0;                             \
    }
        case RATE_HITS:
            RANK_UP(RATE_HITS, gUltimateRating->value[RATE_HITS]);
            break;
        case RATE_DAMAGE:
            RANK_UP(RATE_DAMAGE, gUltimateRating->value[RATE_DAMAGE]);
            break;
        case RATE_ALL:
            sum = 0;
            for (i = 0; i < RATE_ALL; i++) {
                sum += 6 - gUltimateRating->rank[i];
            }
            RANK_UP(RATE_ALL, sum);
            break;
    }
    return rank;
}

/* The points for a mark, by the level. */
s32 UltimateRating_GetPoints(s32 rank) {
    s32 points = 0;

    switch (rank) {
        case 0:
            points = ULTIMATE.level * 100 + 100;
            break;
        case 1:
            points = ULTIMATE.level * 50 + 50;
            break;
        case 2:
            points = ULTIMATE.level * 40 + 40;
            break;
        case 3:
            points = ULTIMATE.level * 30 + 30;
            break;
        case 4:
            points = ULTIMATE.level * 20 + 20;
            break;
        case 5:
            points = ULTIMATE.level * 10 + 10;
            break;
    }
    return points;
}

#define LOAD_TEX(part)                                               \
    tex = (ScreenTex *)ARCHIVE_PART(gUltimateRating->archive, part); \
    TexFile_Fix(&tex, (u32 *)tex, (u32 *)tex)

#define RATE(kind)                                                             \
    gUltimateRating->rank[kind] = UltimateRating_GetRank(kind);                \
    gUltimateRating->score[SCORE_ALL][kind] = UltimateRating_GetPoints(gUltimateRating->rank[kind]) * 100

/* What the battle has noted: bits, one for each bonus. */
#define HAS_BONUS(n) ((s32)(((u64)gBattle->result.unk8[0] >> (n)) & 1))

s64 func_00339410(void);

void UltimateRating_Init(s32 part) {
    ScreenTex *tex = NULL;
    Movie *movie;
    BattleResult *result;
    s32 i;

    gUltimateRating = Mem_Alloc(sizeof(UltimateRating));
    memset(gUltimateRating, 0, sizeof(UltimateRating));
    gUltimateRating->file = ARCHIVE_PART(gUltimateFile, part);
    gUltimateRating->archive = func_002B24C8(gUltimateRating->file, NULL, 0);
    srand((s32)func_00339410());
    LOAD_TEX(15);
    gUltimateRating->back = (PictureTex *)tex;
    LOAD_TEX(3);
    gUltimateRating->picture[8] = TEX_PICTURE(tex, 0);
    gUltimateRating->picture[6] = TEX_PICTURE(tex, 1);
    gUltimateRating->picture[18] = TEX_PICTURE(tex, 2);
    LOAD_TEX(4);
    gUltimateRating->picture[17] = TEX_PICTURE(tex, 0);
    LOAD_TEX(5);
    gUltimateRating->picture[9] = TEX_PICTURE(tex, 0);
    LOAD_TEX(6);
    gUltimateRating->picture[16] = TEX_PICTURE(tex, 0);
    LOAD_TEX(8);
    gUltimateRating->picture[19] = TEX_PICTURE(tex, 0);
    LOAD_TEX(9);
    gUltimateRating->picture[1] = TEX_PICTURE(tex, 0);
    gUltimateRating->picture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(10);
    gUltimateRating->picture[7] = TEX_PICTURE(tex, 0);
    gUltimateRating->picture[10] = TEX_PICTURE(tex, 1);
    gUltimateRating->picture[11] = TEX_PICTURE(tex, 2);
    gUltimateRating->picture[15] = TEX_PICTURE(tex, 3);
    LOAD_TEX(11);
    gUltimateRating->picture[3] = TEX_PICTURE(tex, 0);
    gUltimateRating->picture[13] = TEX_PICTURE(tex, 1);
    LOAD_TEX(13);
    gUltimateRating->picture[4] = TEX_PICTURE(tex, 0);
    gUltimateRating->picture[12] = TEX_PICTURE(tex, 1);
    LOAD_TEX(14);
    gUltimateRating->picture[2] = TEX_PICTURE(tex, 0);
    LOAD_TEX(12);
    gUltimateRating->picture[14] = TEX_PICTURE(tex, 0);
    gUltimateRating->picture[5] = TEX_PICTURE(tex, 1);
    movie = &gUltimateRating->movie[2];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateRating->archive, 2), gUltimateRating->picture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(17);
    gUltimateRating->backPicture[1] = TEX_PICTURE(tex, 0);
    gUltimateRating->backPicture[0] = TEX_PICTURE(tex, 1);
    LOAD_TEX(18);
    gUltimateRating->backPicture[2] = TEX_PICTURE(tex, 0);
    movie = &gUltimateRating->movie[0];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateRating->archive, 16), gUltimateRating->backPicture);
    Movie_SetRate(movie, 60);
    LOAD_TEX(7);
    gUltimateRating->guidePicture[0] = TEX_PICTURE(tex, 0);
    gUltimateRating->guidePicture[1] = TEX_PICTURE(tex, 0);
    movie = &gUltimateRating->movie[1];
    Movie_Open(movie, (u8 *)ARCHIVE_PART(gUltimateRating->archive, 40), gUltimateRating->guidePicture);
    Movie_SetRate(movie, 60);
    gUltimateRating->voices = ARCHIVE_PART(gUltimateRating->archive, 20);
    gUltimateRating->texts = ARCHIVE_PART(gUltimateRating->archive, 19);
    gUltimateRating->font = (MovieRect *)ARCHIVE_PART(gUltimateRating->archive, 21);
    gUltimateRating->item = (Item *)(ARCHIVE_PART(gUltimateRating->archive, 28) + 1);
    gUltimateRating->param = (ItemParam *)(ARCHIVE_PART(gUltimateRating->archive, 29) + 1);
    gUltimateRating->limits = (RatingLimits *)(ARCHIVE_PART(gUltimateRating->archive, 42) + 1);
    gUltimateRating->bonusPoints = (s32 *)(ARCHIVE_PART(gUltimateRating->archive, 1) + 1);
    gUltimateRating->team = (UltimateTeam *)(ARCHIVE_PART(gUltimateRating->archive, 38) + 1);
    gUltimateRating->enemy = (UltimateEnemy *)(ARCHIVE_PART(gUltimateRating->archive, 39) + 1);
    gUltimateRating->course = (UltimateCourse *)(ARCHIVE_PART(gUltimateRating->archive, 43) + 1);
    YesNo_Init(ARCHIVE_PART(gUltimateRating->archive, 22), gUltimateRating->texts);
    gUltimateRating->message = -1;
    result = &gBattle->result;
    ULTIMATE.flags &= ~ULTIMATE_FLAG_20000;
    if (result->flags & 1) {
        ULTIMATE_TIME->msec += result->time.msec;
        if (ULTIMATE_TIME->msec >= 1000) {
            ULTIMATE_TIME->msec -= 1000;
            ULTIMATE_TIME->second++;
        }
        ULTIMATE_TIME->second += result->time.second;
        if (ULTIMATE_TIME->second >= 60) {
            ULTIMATE_TIME->second -= 60;
            ULTIMATE_TIME->minute++;
        }
        ULTIMATE_TIME->minute += result->time.minute;
        if (ULTIMATE_TIME->minute >= 60) {
            ULTIMATE_TIME->minute -= 60;
            ULTIMATE_TIME->hour++;
        }
        ULTIMATE_TIME->hour += result->time.hour;
        if (ULTIMATE_TIME->hour >= 10) {
            ULTIMATE_TIME->hour = 9;
        }
        gUltimateRating->value[RATE_HEALTH] = result->unk30[0];
        if (gUltimateRating->value[RATE_HEALTH] <= 0) {
            gUltimateRating->value[RATE_HEALTH] = 1;
        }
        gUltimateRating->value[RATE_TIME] =
            result->time.hour * 3600 + result->time.minute * 60 + result->time.second;
        gUltimateRating->value[RATE_HITS] = *(s32 *)&result->unk18[0x10];
        gUltimateRating->value[RATE_DAMAGE] = *(s32 *)&result->unk18[0];
        RATE(RATE_HEALTH);
        RATE(RATE_TIME);
        RATE(RATE_HITS);
        RATE(RATE_DAMAGE);
        RATE(RATE_ALL);
        if (HAS_BONUS(0)) {
            ULTIMATE.flags |= ULTIMATE_FLAG_20000;
        }
        if (ULTIMATE.num == 1) {
            if (!(ULTIMATE.flags & ULTIMATE_ITEMS(0))) {
                gBattle->result.unk8[0] |= (s64)1 << 38;
            }
        } else {
            if (!(ULTIMATE.flags & ULTIMATE_ITEMS(0))) {
                if (!(ULTIMATE.flags & ULTIMATE_ITEMS(1))) {
                    gBattle->result.unk8[0] |= (s64)1 << 38;
                }
            }
        }
        gUltimateRating->bonusNum = 0;
        for (i = 0; i < BONUSES; i++) {
            if (HAS_BONUS(i)) {
                gUltimateRating->bonus[gUltimateRating->bonusNum++] = i;
                gUltimateRating->score[SCORE_ALL][RATE_BONUS] += gUltimateRating->bonusPoints[i];
            }
        }
        gUltimateRating->score[SCORE_ALL][RATE_BONUS] *= 100;
        gUltimateRating->value[RATE_TIME] = UltimateRating_GetClock(gUltimateRating->value[RATE_TIME]);
        gUltimateRating->flags |= RATING_COUNTS_ANY;
        gUltimateRating->step = STEP_COUNT;
        switch (gUltimateRating->rank[RATE_ALL]) {
            case 0:
                gUltimateRating->line = 0x21;
                break;
            case 1:
                gUltimateRating->line = 0x20;
                break;
            case 2:
                gUltimateRating->line = 0x1F;
                break;
            case 3:
                gUltimateRating->line = 0x1E;
                break;
            case 4:
            case 5:
                gUltimateRating->line = 0x1D;
                break;
        }
    } else {
        gUltimateRating->value[RATE_HEALTH] = 0;
        gUltimateRating->value[RATE_TIME] = 0;
        gUltimateRating->value[RATE_HITS] = 0;
        gUltimateRating->value[RATE_DAMAGE] = 0;
        for (i = 0; i < RATE_BONUS; i++) {
            gUltimateRating->rank[i] = RANK_WORST;
            gUltimateRating->score[SCORE_ALL][i] = 0;
            gUltimateRating->score[SCORE_SHOWN][i] = 0;
        }
        gUltimateRating->score[SCORE_ALL][RATE_BONUS] = 0;
        gUltimateRating->score[SCORE_SHOWN][RATE_BONUS] = 0;
        gUltimateRating->step = STEP_LOST;
        gUltimateRating->line = rand() % 3 + 0x22;
        gUltimateRating->flags |= RATING_LOST;
    }
}

void UltimateRating_Term(void) {
    s32 i;

    YesNo_Term();
    for (i = 0; i < RATING_MOVIES; i++) {
        Movie_Close(&gUltimateRating->movie[i]);
    }
    Mem_Free(gUltimateRating->archive);
    Mem_Free(gUltimateRating);
}

/* The digits of a number, from the last clip of its name on. */
#define FIND_DIGITS(ref, format, num)                 \
    for (i = 0; i < (num); i++) {                     \
        sprintf(name, format, (num) - 1 - i);   \
        Movie_FindClip(movie, name, &(ref)[i]);       \
    }

void UltimateRating_Draw(void) {
    MovieRef ref;
    MovieRect rect;
    Movie *movie;
    s32 i;
    s32 j;

    Picture_Draw(gUltimateRating->back, 0, 0x80);
    movie = &gUltimateRating->movie[2];
    Movie_FindClip(movie, "mc_r_yazirusi", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_HIDE);
    Movie_FindClip(movie, "mc_yazirusi_t", &ref);
    Movie_ChangeClip(movie, &ref, gUltimateRating->top ? MOVIE_CLIP_SHOW : MOVIE_CLIP_HIDE);
    rect.top = 0;
    rect.bottom = 0x20;
    rect.left = 0x20;
    rect.right = 0x40;
    Movie_FindClip(movie, "mc_yazirusi_l", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    Movie_ChangeClip(movie, &ref,
                     gUltimateRating->top + ROWS < gUltimateRating->bonusNum ? MOVIE_CLIP_SHOW : MOVIE_CLIP_HIDE);
    for (i = 0; i < RATE_ALL; i++) {
        char name[32];

        sprintf(name, "mc_estimation_text_%d", i);
        Movie_FindClip(movie, name, &ref);
        rect.top = i * 32;
        rect.bottom = rect.top + 32;
        rect.left = 0;
        rect.right = 0x100;
        Movie_SetClipRect(movie, &ref, &rect);
    }
    for (i = 0; i < 2; i++) {
        char name[32];

        sprintf(name, "mc_point_text_%d", i);
        Movie_FindClip(movie, name, &ref);
        rect.top = i * 32;
        rect.bottom = rect.top + 32;
        rect.left = 0;
        rect.right = 0x100;
        Movie_SetClipRect(movie, &ref, &rect);
    }
    for (i = 0; i < RATE_ALL; i++) {
        char name[32];

        sprintf(name, "mc_rank_%d", i + 1);
        Movie_FindClip(movie, name, &ref);
        rect.top = gUltimateRating->rank[i] / 3 * 32;
        rect.bottom = rect.top + 32;
        rect.left = gUltimateRating->rank[i] % 3 * 32;
        rect.right = rect.left + 32;
        Movie_SetClipRect(movie, &ref, &rect);
    }
    rect.top = gUltimateRating->rank[RATE_ALL] / 3 * 64;
    rect.bottom = rect.top + 64;
    rect.left = gUltimateRating->rank[RATE_ALL] % 3 * 64;
    rect.right = rect.left + 64;
    Movie_FindClip(movie, "mc_general_rank", &ref);
    Movie_SetClipRect(movie, &ref, &rect);
    {
        char name[32];

        {
            {
                MovieRef health[3];
                u8 healthDigit[4];
                MovieRef time[5];
                u8 timeDigit[6];
                MovieRef hits[2];
                u8 hitsDigit[3];
                MovieRef damage[5];
                u8 damageDigit[6];

                FIND_DIGITS(health, "mc_percentage_%d", 3);
                Digits_SetZeros(healthDigit, gUltimateRating->value[RATE_HEALTH], 3, 1);
                Digits_Draw(movie, health, 0, 0, gUltimateRating->font, healthDigit);
                FIND_DIGITS(time, "mc_time_%d", 5);
                Digits_SetZeros(timeDigit, gUltimateRating->value[RATE_TIME], 5, 1);
                Digits_Draw(movie, time, 0, 0, gUltimateRating->font, timeDigit);
                FIND_DIGITS(hits, "mc_maxhit_%d", 2);
                Digits_SetZeros(hitsDigit, gUltimateRating->value[RATE_HITS], 2, 1);
                Digits_Draw(movie, hits, 0, 0, gUltimateRating->font, hitsDigit);
                FIND_DIGITS(damage, "mc_maxdamage_%d", 5);
                Digits_SetZeros(damageDigit, gUltimateRating->value[RATE_DAMAGE], 5, 1);
                Digits_Draw(movie, damage, 0, 0, gUltimateRating->font, damageDigit);
            }
        }
        {
            MovieRef number[8];
            u8 digit[9];

            FIND_DIGITS(number, "mc_b_point_%d", 8);
            Digits_Set(digit, gUltimateRating->total, 8);
            Digits_Draw(movie, number, 0, 0, gUltimateRating->font, digit);
            FIND_DIGITS(number, "mc_c_point_%d", 8);
            Digits_Set(digit, ULTIMATE.score * 100 + gUltimateRating->total, 8);
            Digits_Draw(movie, number, 0, 0, gUltimateRating->font, digit);
        }
        {
            char name[32];
            u8 digit[6];
            MovieRef number[5];

            for (j = 0; j < RATE_ALL; j++) {
                for (i = 0; i < 5; i++) {
                    sprintf(name, "mc_estimation_%d_%d", j, 4 - i);
                    Movie_FindClip(movie, name, &number[i]);
                }
                Digits_Set(digit, gUltimateRating->score[SCORE_SHOWN][j], 5);
                Digits_Draw(movie, number, 0, 0, gUltimateRating->font, digit);
            }
            FIND_DIGITS(number, "mc_general_point_%d", 5);
            Digits_Set(digit, gUltimateRating->score[SCORE_SHOWN][RATE_ALL], 5);
            Digits_Draw(movie, number, 0, 0, gUltimateRating->font, digit);
            FIND_DIGITS(number, "mc_bonus_point_%d", 5);
            Digits_Set(digit, gUltimateRating->score[SCORE_SHOWN][RATE_BONUS], 5);
            Digits_Draw(movie, number, 0, 0, gUltimateRating->font, digit);
        }
        {
            char name[32];

            for (i = 0; i < ROWS; i++) {
                if (gUltimateRating->top + i < gUltimateRating->bonusNum) {
                    sprintf(name, "mc_dummy_text_%d", i);
                    Movie_FindClip(movie, name, &ref);
                    UltimateRating_DrawText(movie, &ref, 0, 0, gUltimateRating->texts,
                                            gUltimateRating->bonus[gUltimateRating->top + i] + TEXT_BONUS, 0);
                }
            }
            for (i = 0; i < ROWS; i++) {
                if (gUltimateRating->top + i < gUltimateRating->bonusNum) {
                    sprintf(name, "mc_dummy_point_%d", i);
                    Movie_FindClip(movie, name, &ref);
                    ScreenText_DrawNumber(
                        movie, &ref, 0, 0,
                        gUltimateRating->bonusPoints[gUltimateRating->bonus[gUltimateRating->top + i]] * 100, 2);
                }
            }
        }
    }
    movie = &gUltimateRating->movie[0];
    Movie_FindClip(movie, "mc_halo", &ref);
    Movie_ChangeClip(movie, &ref, MOVIE_CLIP_ADD);
    movie = &gUltimateRating->movie[1];
    Movie_FindClip(movie, "mc_Guide_Mouth", &ref);
    ScreenMouth_Update(movie, &ref, &gUltimateRating->mouth, 1);
    for (i = 0; i < RATING_MOVIES; i++) {
        Movie_Draw(&gUltimateRating->movie[i]);
    }
}

void UltimateRating_Control(s32 *isOn) {
    s32 i;

    if (!Movie_TakesPad(&gUltimateRating->movie[2])) {
        return;
    }
    switch (gUltimateRating->step) {
        case STEP_COUNT:
            if (gPad[0].pressed & PAD_CROSS) {
                gUltimateRating->step = STEP_POINTS;
                for (i = 0; i < RATES; i++) {
                    gUltimateRating->score[SCORE_SHOWN][i] = gUltimateRating->score[SCORE_ALL][i];
                }
                gUltimateRating->flags &= ~RATING_COUNTS_ANY;
                Sound_Play(2, 6, 0x40, 0x40, 1);
            }
            break;
        case STEP_POINTS:
            if (gPad[0].pressed & PAD_CROSS) {
                gUltimateRating->step = STEP_BONUSES;
                Movie_GotoLabel(&gUltimateRating->movie[2], "fr_details");
                PLAY_SE(SE_OK);
            }
            break;
        case STEP_BONUSES:
            if (gPad[0].repeat & PAD_UP) {
                if (gUltimateRating->top > 0) {
                    gUltimateRating->top--;
                    PLAY_SE(SE_MOVE);
                }
            } else if (gPad[0].repeat & PAD_DOWN) {
                if (gUltimateRating->top + ROWS < gUltimateRating->bonusNum) {
                    gUltimateRating->top++;
                    PLAY_SE(SE_MOVE);
                }
            }
            if (gPad[0].pressed & PAD_CROSS) {
                *isOn = 0;
                gUltimateRating->flags |= RATING_CHOSEN;
                gUltimateRating->flags |= RATING_LEAVE;
                gUltimateRating->wait = LEAVE_WAIT;
                gGameWork->unk1C = ULTIMATE_MODE_EXP;
                PLAY_SE(SE_OK);
            }
            break;
        case STEP_LOST:
            if (gPad[0].pressed & PAD_CROSS) {
                if (ULTIMATE.flags & ULTIMATE_FLAG_4) {
                    *isOn = 0;
                    gUltimateRating->flags |= RATING_CHOSEN;
                    gUltimateRating->flags |= RATING_LEAVE;
                    gUltimateRating->wait = LEAVE_WAIT;
                    gGameWork->unk1C = ULTIMATE_MODE_GAME_OVER;
                } else {
                    gUltimateRating->state = STATE_OPEN;
                }
                PLAY_SE(SE_OK);
            }
            break;
    }
}

void UltimateRating_Step(void) {
    s32 i;

    for (i = 0; i < RATING_MOVIES; i++) {
        Movie_Step(&gUltimateRating->movie[i]);
    }
    gUltimateRating->total = 0;
    for (i = 0; i < RATES; i++) {
        if (gUltimateRating->flags & RATING_COUNTS(i)) {
            gUltimateRating->score[SCORE_SHOWN][i] += COUNT_STEP;
            if (gUltimateRating->score[SCORE_SHOWN][i] >= gUltimateRating->score[SCORE_ALL][i]) {
                gUltimateRating->score[SCORE_SHOWN][i] = gUltimateRating->score[SCORE_ALL][i];
                gUltimateRating->flags ^= RATING_COUNTS(i);
            }
        }
        gUltimateRating->total += gUltimateRating->score[SCORE_SHOWN][i];
    }
    if (gUltimateRating->step == STEP_COUNT && !(gUltimateRating->flags & RATING_COUNTS_ANY)) {
        gUltimateRating->step = STEP_POINTS;
        Sound_Play(2, 6, 0x40, 0x40, 1);
    }
    if (gUltimateRating->flags & RATING_COUNTS_ANY) {
        if (gUltimateRating->countWait-- == 0) {
            gUltimateRating->countWait = COUNT_WAIT;
            Sound_Play(2, 5, 0x20, 0x20, 1);
        }
    }
}

void UltimateRating_Ask(s32 *isOn) {
    if (gUltimateRating->state == STATE_OVER) {
        return;
    }
    switch (gUltimateRating->state) {
        case STATE_OPEN:
            YesNo_Move(0);
            YesNo_SetChoice(0);
            gUltimateRating->state = STATE_ASK;
            gUltimateRating->message = MSG_AGAIN;
        case STATE_ASK:
            YesNo_SetQuestion(1);
            if (gUltimateRating->answer > 0) {
                gUltimateRating->state = STATE_YES;
                gUltimateRating->answer = 0;
                YesNo_Move(1);
            } else if (gUltimateRating->answer < 0) {
                gUltimateRating->state = STATE_NO;
                gUltimateRating->answer = 0;
                YesNo_Move(1);
            } else {
                gUltimateRating->answer = YesNo_Control(0);
            }
            break;
        case STATE_YES:
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gUltimateRating->state = STATE_OVER;
                gUltimateRating->flags |= RATING_CHOSEN;
                gUltimateRating->flags |= RATING_LEAVE;
                gUltimateRating->wait = 0;
            }
            break;
        case STATE_NO:
            YesNo_Control(0);
            if (YesNo_IsClosed()) {
                gUltimateRating->state = STATE_OVER;
                ScreenFade_Out(0, 0, 0);
                *isOn = 0;
                gGameWork->unk1C = ULTIMATE_MODE_GAME_OVER;
            }
            break;
    }
    YesNo_SetMessage(gUltimateRating->message);
    YesNo_Draw(1);
}

/* Returns 1 if the same fight begins again. */
s32 UltimateRating_Run(s32 part) {
    s32 isOn = 1;

    UltimateRating_Init(part);
    ScreenFade_In(0, 0, 0);
    while (1) {
        Gfx_ShowFrame();
        VifList_Send();
        Pad_Update();
        Sound_Update();
        ScreenFade_Update();
        UltimateRating_Step();
        UltimateRating_Draw();
        Text_Draw();
        UltimateRating_Ask(&isOn);
        ScreenFade_Draw();
        Gfx_WaitVsync();
        if (ScreenFade_IsInOver() && !gUltimateRating->isGreeted && Movie_TakesPad(&gUltimateRating->movie[2])) {
            gUltimateRating->isGreeted = 1;
            PLAY_LINE(gUltimateRating->voices, gUltimateRating->line);
            if (gUltimateRating->flags & RATING_LOST) {
                Movie_GotoLabel(&gUltimateRating->movie[2], "fr_loss");
            }
        }
        if (ScreenFade_IsOut()) {
            Voice_FadeOut();
            if (isOn) {
                Bgm_FadeOut();
            }
        } else if (ScreenFade_IsOutOver()) {
            break;
        } else if (gUltimateRating->flags & RATING_LEAVE) {
            if (gUltimateRating->wait-- == 0) {
                ScreenFade_Out(0, 0, 0);
            }
        } else if (gUltimateRating->unk114 == 0 && gUltimateRating->state == STATE_OVER) {
            UltimateRating_Control(&isOn);
        }
    }
    if (isOn) {
        ULTIMATE_SET_BATTLE(gUltimateRating, ULTIMATE.stage);
        ULTIMATE.flags |= ULTIMATE_FLAG_RETRY;
        ULTIMATE.exp = gUltimateRating->exp;
    } else {
        ULTIMATE.score += gUltimateRating->total / 100;
        ULTIMATE_TIME->score = gUltimateRating->total / 100;
        ULTIMATE.flags &= ~ULTIMATE_FLAG_RETRY;
    }
    UltimateRating_Term();
    VifList_Reset();
    return isOn;
}
