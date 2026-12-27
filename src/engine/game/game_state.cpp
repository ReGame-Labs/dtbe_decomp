#include "common.h"
#include "engine/game/game_state.h"
#include "engine/game/save_data.h"
#include "engine/lib/list.h"
#include "engine/lib/md5.h"
#include "engine/math/random.h"
#include "engine/math/shuffle.h"
#include "engine/pad/button_map.h"
#include "engine/pad/pad.h"
#include "engine/system/ram_heap.h"
#include "libetc.h"
#include "memory.h"
#include "strings.h"
#include "psyq.h"

/* Builds the game state, with the default buttons. */
GameState *gameStateInit(GameState *gameState) {
    buttonMapInit(&gameState->maps[0]);
    buttonMapInit(&gameState->maps[1]);
    saveDataResetButtons(&gameState->save);
    return gameState;
}

/* Starts the select scene's picks over: Agumon against V-mon, the first arena
 * and the first bonus game. */
void gameStateResetLastPicks(GameState *gameState) {
    gameState->lastCharacters[1] = CHARACTER_V_MON;
    gameState->lastCharacters[0] = CHARACTER_AGUMON;
    gameState->lastVersusArena = 0;
    gameState->lastBonusArena = ARENA_BONUS;
}

/* the character each code unlocks, by code (CODE_DIGESTS) */
static u8 CODE_CHARACTERS[CODE_COUNT] = {
    CHARACTER_OMEGAMON, CHARACTER_IMPERIALDRAMON_PALADIN_MODE, CHARACTER_WARGREYMON, CHARACTER_IMPERIALDRAMON,
    CHARACTER_DUKEMON, CHARACTER_SAKUYAMON, CHARACTER_SAINTGARGOMON,
};

/* Unlocks the character of a code if code is one: the MD5 of each code is
 * kept, not the code. Returns the number of the code, or -1. */
s32 gameStateUnlockByCode(GameState *gameState, char *code) {
    u8 digest[MD5_DIGEST_SIZE];
    Md5 md5;
    const u8 *expected;
    s32 i;

    md5Init(&md5);
    MD5Update(&md5, (u8 *)code, strlen(code));
    MD5Final(&md5, digest);
    i = 0;
    expected = CODE_DIGESTS[0];
    do {
        if (memcmp(expected, digest, MD5_DIGEST_SIZE) == 0) {
            gameState->save.unlocked |= CHARACTER_BIT(CODE_CHARACTERS[i]);
            return i;
        }
        i++;
        expected += MD5_DIGEST_SIZE;
    } while (i < CODE_COUNT);
    return -1;
}

/* The characters that can be picked: those from the start, those unlocked,
 * and those won by clearing runs with others. */
u32 gameStateGetPickableCharacters(GameState *gameState) {
    u32 characters = 0;
    u32 cleared = gameState->save.cleared;
    s32 i;

    for (i = 0; i < STARTING_CHARACTER_COUNT; i++) {
        characters |= CHARACTER_BIT(STARTING_CHARACTERS[i]);
    }
    if (cleared) {
        characters |= CHARACTER_BIT(CHARACTER_BOSS);
    }
    if ((cleared & (CHARACTER_BIT(CHARACTER_AGUMON) | CHARACTER_BIT(CHARACTER_GABUMON))) ==
        (CHARACTER_BIT(CHARACTER_AGUMON) | CHARACTER_BIT(CHARACTER_GABUMON))) {
        characters |= CHARACTER_BIT(CHARACTER_OMEGAMON);
    }
    if ((cleared & (CHARACTER_BIT(CHARACTER_V_MON) | CHARACTER_BIT(CHARACTER_WORMMON))) ==
        (CHARACTER_BIT(CHARACTER_V_MON) | CHARACTER_BIT(CHARACTER_WORMMON))) {
        characters |= CHARACTER_BIT(CHARACTER_IMPERIALDRAMON_PALADIN_MODE);
    }
    if ((cleared & (CHARACTER_BIT(CHARACTER_GUILMON) | CHARACTER_BIT(CHARACTER_RENAMON) |
                    CHARACTER_BIT(CHARACTER_TERRIERMON))) ==
        (CHARACTER_BIT(CHARACTER_GUILMON) | CHARACTER_BIT(CHARACTER_RENAMON) |
         CHARACTER_BIT(CHARACTER_TERRIERMON))) {
        characters |= CHARACTER_BIT(CHARACTER_IMPMON);
    }
    for (i = 0; i < CLEAR_UNLOCK_COUNT; i++) {
        if (cleared & CHARACTER_BIT(CLEAR_UNLOCKS[i][0])) {
            characters |= CHARACTER_BIT(CLEAR_UNLOCKS[i][1]);
        }
    }
    return characters | gameState->save.unlocked;
}

/* Records the run won with the winner's character; one without continues
 * and with every round won unlocks the secret character. */
void gameStateRecordClear(GameState *gameState) {
    gameState->save.cleared |= CHARACTER_BIT(gameState->fighters[gameState->winner].character);
    if (!gameState->continues && !gameState->roundsNotWon) {
        gameState->save.unlocked |= CHARACTER_BIT(CHARACTER_SECRET);
    }
}

/* Clears the run and the sides, at the level of the options. */
void gameStateReset(GameState *gameState) {
    gameState->phase = 0;
    gameState->singleFight = 0;
    gameState->demo = 0;
    gameState->challenge = 0;
    gameState->continued = 0;
    gameState->continues = 0;
    gameState->roundsNotWon = 0;
    gameState->level = gameState->save.level;
    bzero((u8 *)gameState->fighters, sizeof(gameState->fighters));
    gameState->fighters[0].versusGauge = VERSUS_GAUGE_MAX;
    gameState->fighters[1].versusGauge = VERSUS_GAUGE_MAX;
}

/* Sets up a run against the computer: the player picks side 1's character. */
void gameStateSetUpVsComputer(GameState *gameState) {
    gameStateReset(gameState);
    gameState->selectFlags = SELECT_SIDE_0;
    gameState->fighters[1].computer = 1;
}

/* Starts a run: picks its arenas and opponents, and goes to its first fight. */
void gameStateStartRun(GameState *gameState) {
    gameState->step = -1;
    gameState->phase = 0;
    gameStatePickArenas(gameState);
    gameStatePickOpponents(gameState);
    gameStateStartNextFight(gameState);
}

/* Sets up a versus fight, side 2 played by the computer or by player 2. */
void gameStateSetUpVersus(GameState *gameState, s32 computer) {
    gameStateReset(gameState);
    gameState->selectFlags = SELECT_SIDE_0 | SELECT_VERSUS;
    if (computer) {
        gameState->selectFlags |= SELECT_COMPUTER_1;
    } else {
        gameState->selectFlags |= SELECT_SIDE_1;
    }
    gameState->fighters[1].computer = computer;
    gameState->singleFight = 1;
}

/* Sets up a bonus game against the computer. */
void gameStateSetUpBonusVsComputer(GameState *gameState) {
    gameStateReset(gameState);
    gameState->selectFlags = SELECT_SIDE_0 | SELECT_BONUS | SELECT_COMPUTER_1;
    gameState->fighters[1].computer = 1;
    gameState->singleFight = 1;
    gameState->level = gameState->save.level;
}

/* Sets up a bonus game of two players. */
void gameStateSetUpBonusVersus(GameState *gameState) {
    gameStateReset(gameState);
    gameState->selectFlags = SELECT_SIDE_0 | SELECT_SIDE_1 | SELECT_BONUS;
    gameState->singleFight = 1;
}

/* A random number below count, other than previous. */
u32 getRandomExcept(u32 previous, u32 count) {
    MersenneTwister *random = &RANDOM;
    u32 value;

    do {
        value = mersenneTwisterGenerate(random) % count;
    } while (value == previous);
    return value;
}

/* Sets up a fight of two random characters, both played by the computer, in
 * a random arena. */
void gameStateSetUpRandomFight(GameState *gameState) {
    gameStateReset(gameState);
    gameState->fighters[0].computer = 1;
    gameState->fighters[1].computer = 1;
    gameState->fighters[0].character = getRandomExcept(gameState->fighters[0].character, CHARACTER_COUNT);
    gameState->fighters[1].character = getRandomExcept(gameState->fighters[1].character, CHARACTER_COUNT);
    /* the game's own quirk: the arena to avoid is side 2's character, not the
     * last arena */
    gameState->arena = getRandomExcept(gameState->fighters[1].character, ARENA_FIGHT_COUNT);
    gameState->singleFight = 1;
    gameState->level = LEVEL_HARD;
    gameState->phase = RUN_PHASE_LAST;
}

/* The arena of the next fight: the one picked, or the home of a character. */
s32 gameStateGetArena(GameState *gameState) {
    s32 side;
    s32 character;
    s32 otherCharacter;
    s32 home;
    s32 otherHome;
    s32 tamer;
    s32 otherTamer;

    if (gameState->arena >= ARENA_FIGHT_COUNT) {
        return gameState->arena;
    }
    /* the player's side, or side 0 */
    side = 0;
    if (gameState->fighters[0].computer) {
        side = !gameState->fighters[1].computer;
    }
    character = gameState->fighters[side].character;
    otherCharacter = gameState->fighters[side ^ 1].character;
    home = CHARACTER_HOMES[character];
    otherHome = CHARACTER_HOMES[otherCharacter];
    tamer = gameState->fighters[side].tamer;
    otherTamer = gameState->fighters[side ^ 1].tamer;
    if (home == 10 && !tamer) {
        home = 12;
    }
    if (otherHome == 10 && !otherTamer) {
        otherHome = 12;
    }
    if (gameState->singleFight) {
        if (home != ARENA_BOSS && home == otherHome) {
            home++;
        }
        return home;
    }
    return gameState->arena < ARENA_BOSS ? gameState->arena : home;
}

/* One of the XA tracks of the last round's winner, at random. */
s32 gameStatePickWinnerTrack(GameState *gameState) {
    s32 character = gameState->winnerCharacter;
    s32 low = CHARACTER_TRACKS[character];
    s32 span = CHARACTER_TRACKS[character + 1] - low;

    return low + (u8)mersenneTwisterGenerate(&RANDOM) % span;
}

/* Picks one of the sounds of each character (CHARACTER_SOUNDS), at random. */
void gameStatePickSounds(GameState *gameState) {
    MersenneTwister *random = &RANDOM;
    s32 i;

    for (i = 0; i < CHARACTER_COUNT; i++) {
        s32 sound = CHARACTER_SOUNDS[i];
        s32 span = CHARACTER_SOUNDS[i + 1] - sound;

        sound += (u8)mersenneTwisterGenerate(random) % span;
        gameState->sounds[i] = sound;
    }
}

/* The sound picked for a character. */
s16 gameStateGetSound(GameState *gameState, s32 character) {
    return gameState->sounds[character];
}

/* Picks a sound of each side's character: the first of its five (0 for
 * none, by the side's tamer), plus a random 0 to 4. */
void gameStatePickFighterSounds(GameState *gameState) {
    s32 side;

    for (side = 0; side < FIGHTER_COUNT; side++) {
        const s16 *table = gameState->fighters[side].tamer ? FIGHTER_SOUNDS_TAMER_1 : FIGHTER_SOUNDS_TAMER_0;
        s32 sound = table[gameState->fighters[side].character];

        if (sound) {
            sound += mersenneTwisterGenerate(&RANDOM) % FIGHTER_SOUND_COUNT;
        }
        gameState->fighterSounds[side] = sound;
    }
}

/* The sound picked for a side, sound 18 when it has none. */
s16 gameStateGetFighterSound(GameState *gameState, s32 side) {
    s16 sound = gameState->fighterSounds[side];

    if (!sound) {
        sound = 18;
    }
    return sound;
}

/* Builds a list of count nodes with the values, in a random order of keys. */
void sortNodeInitList(SortNode *nodes, const s8 *values, s32 count) {
    MersenneTwister *random = &RANDOM;
    s32 index = 0;

    for (count--; count != -1; count--) {
        nodes->next = nodes + 1;
        nodes->value = *values++;
        nodes->index = index++;
        nodes->key = mersenneTwisterGenerate(random);
        nodes++;
    }
    nodes[-1].next = NULL;
}

/* Sorts a list of SortNodes. Returns its new first node. */
SortNode *sortNodeSortList(SortNode *nodes, SortCompare compare) {
    /* a SortNode starts with its next link, all the sort uses of a LinkNode */
    return (SortNode *)linkNodeSort((LinkNode *)nodes, (LinkCompare)compare);
}

/* Orders nodes by their keys. */
s32 sortNodeCompareKeys(SortNode *a, SortNode *b) {
    return a->key - b->key;
}

/* the kind of each arena a run picks from, by arena */
s8 ARENA_KINDS[ARENA_PICK_COUNT] = { 3, 2, 3, 3, 0, 1 };
/* the group of the player's character (CHARACTER_GROUPS), by whose preference
 * sortNodeComparePreference sorts */
s32 PREFERENCE_GROUP = 0;

/* Orders nodes by the preference of the player's group for their kinds. */
s32 sortNodeComparePreference(SortNode *a, SortNode *b) {
    const s8 *preference = ARENA_PREFERENCES[PREFERENCE_GROUP];

    return preference[b->value] - preference[a->value];
}

/* Orders the arenas of a run: the arenas of ARENA_KINDS shuffled, then
 * sorted by the preference of the player's group for their kinds, with a
 * bonus game at random for the bonus step and the boss's arena last. */
void gameStatePickArenas(GameState *gameState) {
    SortNode nodes[ARENA_PICK_COUNT];
    SortNode *node;
    s32 player; /* the player's side, then their character */
    s32 i;
    s32 j;
    u8 bonusGame;

    player = gameStateGetPlayerSide(gameState);
    if (player < 0) {
        player = 0;
    }
    player = gameState->fighters[player].character;
    PREFERENCE_GROUP = CHARACTER_GROUPS[player];
    sortNodeInitList(nodes, ARENA_KINDS, ARENA_PICK_COUNT);
    node = sortNodeSortList(sortNodeSortList(nodes, sortNodeCompareKeys), sortNodeComparePreference);
    for (i = 0; i < RUN_STEP_BONUS; i++) {
        gameState->arenas[i] = node->index;
        node = node->next;
    }
    bonusGame = (u8)mersenneTwisterGenerate(&RANDOM) % BONUS_GAME_COUNT;
    gameState->bonusGame = bonusGame;
    gameState->arenas[RUN_STEP_BONUS] = ARENA_BONUS + bonusGame;
    for (j = RUN_STEP_BONUS + 1; j < RUN_STEP_LAST; j++) {
        gameState->arenas[j] = node->index;
        node = node->next;
    }
    gameState->arenas[RUN_STEP_LAST] = ARENA_BOSS;
    gameState->arena = gameState->arenas[0];
}

/* Picks the opponents of a run: seven characters of RUN_OPPONENTS other than
 * the player's, the ones its group likes best first, then the boss. */
void gameStatePickOpponents(GameState *gameState) {
    SortNode nodes[CHARACTER_COUNT];
    SortNode *node;
    s32 side;
    s32 character;
    u32 candidates;
    s32 *opponents;
    s32 index;
    s32 i;

    candidates = RUN_OPPONENTS;
    side = gameStateGetPlayerSide(gameState);
    if (side < 0) {
        side = 0;
    }
    character = gameState->fighters[side].character;
    PREFERENCE_GROUP = CHARACTER_GROUPS[character];
    candidates &= ~CHARACTER_BIT(character);
    sortNodeInitList(nodes, CHARACTER_GROUPS, CHARACTER_COUNT);
    node = sortNodeSortList(sortNodeSortList(nodes, sortNodeCompareKeys), sortNodeComparePreference);
    opponents = gameState->opponents;
    for (i = 0; i < RUN_RANDOM_OPPONENTS;) {
        index = node->index;
        if (!(candidates & CHARACTER_BIT(index))) {
            node = node->next;
            continue;
        }
        node = node->next;
        opponents[i++] = index;
    }
    opponents[RUN_RANDOM_OPPONENTS] = CHARACTER_BOSS;
}

/* Takes a continue if the player chose to on the continue screen, clearing
 * their side's score. Returns whether they did. */
s32 gameStateAddContinue(GameState *gameState) {
    if (!gameState->continued) {
        return 0;
    }
    if (!gameState->fighters[0].computer) {
        gameState->fighters[0].score = 0;
    } else if (!gameState->fighters[1].computer) {
        gameState->fighters[1].score = 0;
    }
    gameState->continues++;
    return gameState->continued;
}

/* Goes to the next fight of the run. */
void gameStateStartNextFight(GameState *gameState) {
    s32 step = gameState->step + 1;

    gameState->step = step;
    if (step > RUN_STEP_BONUS) {
        gameState->phase = step - 1;
    } else {
        gameState->phase = step;
    }
    gameState->continued = 0;
    gameState->arena = gameState->arenas[step];
    gameStateSetOpponent(gameState, gameState->opponents[step]);
    gameState->saved[0] = gameState->fighters[0];
    gameState->saved[1] = gameState->fighters[1];
}

/* Brings the secret character into the fight of RUN_STEP_SECRET, when it is
 * still locked and the run went without continues, lost rounds or
 * challengers. Returns whether it did. */
s32 gameStateSetSecretOpponent(GameState *gameState) {
    s32 step;

    if (gameState->demo) {
        return 0;
    }
    step = gameState->step;
    if (step != RUN_STEP_SECRET) {
        return 0;
    }
    if (gameState->challenge) {
        return 0;
    }
    if (gameState->continues) {
        return 0;
    }
    if (gameState->roundsNotWon) {
        return 0;
    }
    if (gameState->fighters[0].character == CHARACTER_SECRET) {
        return 0;
    }
    if (gameState->fighters[1].character == CHARACTER_SECRET) {
        return 0;
    }
    if (gameState->save.unlocked & CHARACTER_BIT(CHARACTER_SECRET)) {
        return 0;
    }
    gameStateSetOpponent(gameState, CHARACTER_SECRET);
    gameState->opponents[RUN_STEP_SECRET] = CHARACTER_SECRET;
    gameState->roundResult = ROUND_SECRET_OPPONENT;
    return 1;
}

/* Whether the options turned the fights' time limit off. */
s32 gameStateHasNoTimeLimit(GameState *gameState) {
    return gameState->save.noTimeLimit;
}

/* Whether the progress changed since it was saved. */
s32 gameStateHasUnsavedProgress(GameState *gameState) {
    s32 changed = 0;

    if (gameState->save.autoSave) {
        changed = saveDataIsValid(&gameState->save) == 0;
    }
    return changed;
}

/* Whether the run is at its bonus game. */
s32 gameStateIsBonusStep(GameState *gameState) {
    return gameState->step == RUN_STEP_BONUS;
}

/* Whether the run is at its last fight. */
s32 gameStateIsLastStep(GameState *gameState) {
    return gameState->step == RUN_STEP_LAST;
}

/* Whether the fight is not one of a run against the computer: a single fight,
 * or one of two players. */
s32 gameStateIsOutsideRun(GameState *gameState) {
    s32 result = 0;

    if (gameState->singleFight || (!gameState->fighters[0].computer && !gameState->fighters[1].computer)) {
        result = 1;
    }
    return result;
}

/* Sets up the fight of a player who joined in against the player: the run is
 * kept, the challenger picks a character on the computer's side (both sides
 * pick again in a single fight). */
void gameStateSetUpChallenge(GameState *gameState) {
    s32 side = gameStateGetPlayerSide(gameState);
    s32 other = side ^ 1;

    gameState->challengerSide = other;
    gameStateStoreFighters(gameState);
    if (gameState->singleFight) {
        gameState->selectFlags = SELECT_SIDE_0 | SELECT_SIDE_1 | SELECT_VERSUS;
    } else if (!side) {
        gameState->selectFlags = SELECT_SIDE_1;
    } else {
        gameState->selectFlags = SELECT_SIDE_0;
    }
    gameState->fighters[0].computer = 0;
    gameState->fighters[1].computer = 0;
    gameState->fighters[other].score = 0;
    gameState->challenge = 1;
}

/* Keeps the sides of the fight, with the challenger's side played by the
 * computer. In a single fight, the arena and that side's character become
 * the first step. */
void gameStateStoreFighters(GameState *gameState) {
    s32 side = gameState->challengerSide;
    FighterSetup *fighters = gameState->fighters;

    gameState->saved[0] = gameState->fighters[0];
    gameState->saved[1] = gameState->fighters[1];
    gameState->saved[side].computer = 1;
    gameState->saved[side].score = 0;
    if (gameState->singleFight) {
        FighterSetup *opponent = &fighters[side];

        gameState->arenas[0] = gameState->arena;
        gameState->opponents[0] = opponent->character;
    }
}

/* After a challenge, puts the computer back on the side that lost it (the
 * challenger's when nobody won), and takes the arena of the step. The side
 * pointers are GameState views offset by the index so that the index is added
 * before the state (as the game does), with fighters and saved folding
 * 0x324/0x354 into every field. */
void gameStateRestoreFighters(GameState *gameState) {
    s32 computer = gameState->challengerSide;
    s32 side = gameState->winner;
    GameState *sideState;
    GameState *savedState;

    if (side < 0) {
        side = computer;
    } else {
        side ^= 1;
    }
    sideState = (GameState *)((u32)side * sizeof(FighterSetup) + (u32)gameState);
    savedState = (GameState *)((u32)computer * sizeof(FighterSetup) + (u32)gameState);
    sideState->fighters[0].character = savedState->saved[0].character;
    sideState->fighters[0].computer = savedState->saved[0].computer;
    sideState->fighters[0].tamer = savedState->saved[0].tamer;
    sideState->fighters[0].altColor = savedState->saved[0].altColor;
    sideState->fighters[0].score = savedState->saved[0].score;
    sideState->fighters[0].versusGauge = savedState->saved[0].versusGauge;
    gameStateSetAltColor(gameState, side);
    side = 0;
    if (!gameState->singleFight) {
        side = gameState->step;
    }
    gameState->arena = gameState->arenas[side];
}

/* Gives a side the other colors when both sides look alike (the same CHARACTER_EVOLUTIONS entry): the flipped
 * colors of the other side, else the normal ones. The match depends on each look read into the variable that held
 * its side's character: set twice, it is a global pseudo, and global-alloc puts each load in its address register. */
void gameStateSetAltColor(GameState *gameState, s32 side) {
    s32 look0;
    s32 look1;

    look0 = gameState->fighters[0].character;
    look0 = CHARACTER_EVOLUTIONS[look0];
    look1 = gameState->fighters[1].character;
    look1 = CHARACTER_EVOLUTIONS[look1];
    if (look0 != look1) {
        gameState->fighters[side].altColor = 0;
    } else {
        gameState->fighters[side].altColor = gameState->fighters[side ^ 1].altColor ^ 1;
    }
}

/* Gives the computer's side character. */
void gameStateSetOpponent(GameState *gameState, s32 character) {
    s32 side;

    for (side = 0; side < FIGHTER_COUNT; side++) {
        if (gameState->fighters[side].computer) {
            gameState->fighters[side].character = character;
            gameState->fighters[side].score = 0;
            gameStateSetAltColor(gameState, side);
            break;
        }
    }
}

/* Sets up the demo: a fight of two different characters of DEMO_CHARACTERS at
 * random, both played by the computer. The Shuffle is a C++ object: g++ computes its address again for
 * each call and destroys it at the end of the function. */
void gameStateSetUpDemo(GameState *gameState) {
    s32 side;

    gameStateReset(gameState);
    Shuffle shuffle(&RANDOM, sizeof(DEMO_CHARACTERS), (u8 *)DEMO_CHARACTERS);
    gameState->level = LEVEL_HARD;
    gameState->phase = RUN_PHASE_LAST;
    gameState->demo = 1;
    gameState->arena = mersenneTwisterGenerate(&RANDOM) % ARENA_PICK_COUNT;
    for (side = 0; side < FIGHTER_COUNT; side++) {
        gameState->fighters[side].character = shuffle.getNumber(side);
        gameState->fighters[side].computer = 1;
        gameState->fighters[side].tamer = 0;
        gameState->fighters[side].versusGauge = VERSUS_GAUGE_MAX;
        gameState->fighters[side].score = 0;
    }
}

/* The side of the player: side 0 when both sides are players, -1 when both
 * are the computer. */
s32 gameStateGetPlayerSide(GameState *gameState) {
    if (gameState->fighters[0].computer && gameState->fighters[1].computer) {
        return -1;
    }
    return gameState->fighters[0].computer != 0;
}

/* Whether a player won the last round. */
s32 gameStateHasPlayerWon(GameState *gameState) {
    if (gameState->winner < 0) {
        return 0;
    }
    /* computer is 0 or 1 */
    return gameState->fighters[gameState->winner].computer ^ 1;
}

/* The score of the player's side, 0 when there is no player. */
s32 gameStateGetPlayerScore(GameState *gameState) {
    s32 side = gameStateGetPlayerSide(gameState);

    if (side < 0) {
        return 0;
    }
    return gameState->fighters[side].score;
}

/* Has no player joined. */
void joinStateReset(JoinState *joinState) {
    joinState->joined0 = 0;
    joinState->joined1 = 0;
    joinState->wasJoined = 0;
    joinState->joined = 0;
    joinState->entered = 0;
    joinState->left = 0;
}

/* Has no player joined, as if one just left. */
void joinStateSetLeft(JoinState *joinState) {
    joinStateReset(joinState);
    joinState->left = 1;
}

/* Updates who joined: Start joins a player, or makes a joined one leave;
 * player 2 only joins when player 1 does not. The game keeps the address of
 * side in a register for its one store (the reference), and tests joined as
 * the condition of `wasJoined ^ joined` (operands in that order). */
void joinStateUpdate(JoinState *joinState) {
    PadManager *padManager = PAD_MANAGER_INSTANCE;
    u32 pressed0 = padManagerGetPressed(padManager, 0);
    u32 pressed1 = padManagerGetPressed(padManager, 1);

    if (joinState->joined0 || joinState->joined1) {
        joinState->joined0 ^= joinState->joined0 && (pressed0 & PADstart);
        joinState->joined1 ^= joinState->joined1 && (pressed1 & PADstart);
    } else {
        joinState->joined0 = joinState->joined0 || (pressed0 & PADstart);
        joinState->joined1 = !joinState->joined0 && (pressed1 & PADstart);
    }
    joinState->joined = joinState->joined0 | joinState->joined1;
    s32 &side = joinState->side;
    side = joinState->joined ? (joinState->joined0 ? 0 : 1) : -1;
    /* changed since the last update, to joined or to not joined */
    joinState->entered = joinState->joined & (joinState->wasJoined ^ joinState->joined);
    joinState->left = !joinState->joined & (joinState->wasJoined ^ joinState->joined);
    joinState->wasJoined = joinState->joined;
}

/* by character: the character it evolves to, itself for those that do not.
 * The 1s are the linker symbol D_1, which gives them its relocations. */
extern const s32 CHARACTER_EVOLUTIONS[CHARACTER_COUNT] = {
    21, (s32)D_1, 9, (s32)D_1, 4, 5, 6, 8,
    8, 9, 10, 15, 13, 13, 14, 15,
    16, 4, 14, 5, 16, 21, 22, 23,
};

/* the characters that can be picked from the start */
extern const u8 STARTING_CHARACTERS[STARTING_CHARACTER_COUNT] = {
    0, 2, 3, 11, 12, 17, 18, 19, 20,
};

/* the MD5 of each code */
#if VERSION_JP
extern const u8 CODE_DIGESTS[CODE_COUNT][MD5_DIGEST_SIZE] = {
    { 0x08, 0xDD, 0xAD, 0x59, 0x0C, 0x51, 0xBB, 0x02, 0x9A, 0xA3, 0x2D, 0x21, 0x38, 0xBD, 0xED, 0x66 },
    { 0x45, 0x2E, 0xE0, 0x7B, 0x46, 0x49, 0x1F, 0x77, 0xCA, 0x27, 0x1E, 0x34, 0xC2, 0x41, 0x53, 0x0D },
    { 0xD9, 0x4B, 0xC7, 0xEB, 0x76, 0x1F, 0xEC, 0x30, 0x96, 0x1B, 0xD7, 0x8B, 0x26, 0x8E, 0x23, 0x5C },
    { 0x98, 0x9F, 0x2F, 0x3E, 0x7F, 0x1E, 0x67, 0x4A, 0xD1, 0x97, 0x5B, 0x85, 0x01, 0x60, 0x39, 0x60 },
    { 0x80, 0x00, 0x4C, 0x73, 0x6A, 0x31, 0x53, 0x4E, 0x85, 0xA5, 0x53, 0x6C, 0xD2, 0x26, 0xC4, 0xEB },
    { 0xD6, 0x53, 0x9A, 0x85, 0xD2, 0x70, 0x1A, 0x86, 0xA9, 0x27, 0x31, 0xCC, 0x16, 0x12, 0xB3, 0xE8 },
    { 0xAE, 0x33, 0xF0, 0x0D, 0x13, 0xB8, 0xA1, 0xE9, 0x41, 0x53, 0xBD, 0x54, 0x74, 0x80, 0x34, 0xBE },
};
#else
extern const u8 CODE_DIGESTS[CODE_COUNT][MD5_DIGEST_SIZE] = {
    { 0xB4, 0x11, 0x45, 0xAA, 0x4F, 0xA8, 0x59, 0x41, 0x17, 0xDF, 0x0B, 0xD4, 0xCD, 0x7A, 0x4C, 0x0D },
    { 0xC6, 0x7C, 0xAF, 0xB8, 0x78, 0x2F, 0x32, 0xDB, 0x0D, 0x36, 0x68, 0x62, 0x19, 0x32, 0xD3, 0x4C },
    { 0x12, 0xB0, 0x98, 0x68, 0xAC, 0x66, 0x16, 0xD9, 0x21, 0xD7, 0x08, 0xBA, 0x54, 0xF4, 0xC4, 0xCB },
    { 0x51, 0x7E, 0xF8, 0xFD, 0xB3, 0x39, 0xDF, 0x4E, 0x95, 0xB5, 0x33, 0xDC, 0x6C, 0x26, 0xDC, 0x13 },
    { 0xEB, 0x6E, 0xDD, 0x23, 0x9E, 0x1B, 0x53, 0x1E, 0x57, 0x44, 0x97, 0xB7, 0x3D, 0x77, 0xE4, 0x78 },
    { 0x2F, 0xC3, 0xE3, 0x33, 0x22, 0x0E, 0x34, 0xDB, 0x66, 0x74, 0x4A, 0xD3, 0x6A, 0xB6, 0x12, 0x5D },
    { 0xC5, 0x29, 0xC0, 0xD9, 0x5E, 0x27, 0x05, 0xED, 0x2D, 0xF7, 0x72, 0x62, 0x8E, 0xB5, 0x75, 0x56 },
};
#endif

/* pairs of characters: a run won with the first unlocks the second */
extern const s8 CLEAR_UNLOCKS[CLEAR_UNLOCK_COUNT][2] = {
    { 0, 21 }, { 2, 9 }, { 3, 1 }, { 7, 8 }, { 11, 15 },
    { 12, 13 }, { 17, 4 }, { 18, 14 }, { 19, 5 }, { 20, 16 },
};

/* the characters gameStateSetUpDemo picks from */
extern const u8 DEMO_CHARACTERS[DEMO_CHARACTER_COUNT] = {
    0, 2, 3, 11, 12, 17, 18, 19, 20, 1, 4, 5, 9, 13, 14, 15, 16, 21,
};

/* by character: the arena of its home */
extern const u8 CHARACTER_HOMES[CHARACTER_COUNT] = {
    10, 14, 10, 14, 10, 12, 12, 14,
    14, 10, 10, 10, 14, 14, 14, 10,
    12, 10, 14, 12, 12, 10, 6, 12,
};

/* by character: the first of the FIGHTER_SOUND_COUNT sounds of a side whose tamer is 1 */
extern const s16 FIGHTER_SOUNDS_TAMER_1[CHARACTER_COUNT] = {
    0x1A1, 0, 0x1B0, 0x250, 0, 0, 0, 0,
    0, 0, 0, 0x1BF, 0x26E, 0, 0, 0,
    0, 0x1CE, 0x25F, 0x233, 0x1DB, 0, 0, 0,
};

/* the same, for a side whose tamer is 0 */
extern const s16 FIGHTER_SOUNDS_TAMER_0[CHARACTER_COUNT] = {
    0x1F7, 0, 0x206, 0x250, 0, 0, 0, 0,
    0, 0, 0, 0x215, 0x26E, 0, 0, 0,
    0, 0x224, 0x25F, 0x233, 0x242, 0, 0, 0,
};

/* by character: its group */
extern const s8 CHARACTER_GROUPS[CHARACTER_COUNT] = {
    1, 1, 0, 1, 0, 1, 3, 0,
    0, 0, 3, 2, 2, 2, 2, 2,
    2, 0, 2, 1, 2, 1, 3, 3,
};

/* the preference of each group of characters for each kind of arena */
extern const s8 ARENA_PREFERENCES[4][4] = {
    { 0, 1, -1, 0 },
    { -1, 0, 1, 0 },
    { 1, -1, 0, 0 },
    { 0, 0, 0, 0 },
};
