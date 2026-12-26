#ifndef MENU_MENU_FILES_H
#define MENU_MENU_FILES_H

#include "types.h"

/*
 * Values of game's unk1C: which part of the menu runs. The names behind 4 follow the entries of the main menu and what
 * their screens show; they are guesses. A mode starts with its first number.
 */
enum {
    MENU_MODE_TITLE = 1,
    MENU_MODE_OPENING = 2,   /* the film, then the title */
    MENU_MODE_MAIN = 4,
    MENU_MODE_SHOP = 5,
    MENU_MODE_GREETING = 6,  /* 6 to 8: the story; 6 only the first time */
    MENU_MODE_STORY = 7,
    MENU_MODE_ULTIMATE = 0xA, /* to 0x10 */
    MENU_MODE_TOUR = 0x18,    /* to 0x1B */
    MENU_MODE_DUEL = 0x1E,    /* to 0x23 */
    MENU_MODE_DATA = 0x26,    /* to 0x29: the memory card's data */
    MENU_MODE_GUIDE = 0x2B,   /* to 0x2F: about the characters, texts, music */
    MENU_MODE_OPTION = 0x30,   /* to 0x33 */
    MENU_MODE_EDIT = 0x35,    /* 0x36, 0x38 to 0x3A too: items for the characters */
    MENU_MODE_TRAINING = 0x3D /* to 0x40 */
};

/* The archives of the modes, NULL as long as they are not loaded. Their numbers count from gGameWork->fileBase. */
extern u32 *gLogoFile;     /* 7: pictures shown at the start */
extern u32 *gMenuFile;     /* 1: title and main menu */
extern u32 *gTourFile;     /* 3 */
extern u32 *gDuelFile;     /* 2 */
extern u32 *gOptionFile;   /* 0xC */
extern u32 *gUltimateFile; /* 0x15 */
extern u32 *gTrainingFile; /* 8 */
extern u32 *gGuideFile;    /* 0xA */
extern u32 *gDataFile;     /* 0xB */
extern u32 *gStoryFile;    /* 0xF */

#endif
