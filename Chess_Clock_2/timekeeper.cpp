#include <Arduino.h>
#include "timekeeper.h"
#include "rtc.h"        // correctedMillis(): millis() without the drift, if there is a DS3231

// Include the bonus in the first turn (hardwired).
// If false, 10:05 starts at 10:00 and gets its first bonus after move 1.
static const bool BONUS_IN_FIRST_TURN = true;

static unsigned long playerTime[2];     // remaining time of each player, in ms
static unsigned long bonusTime;         // added after each turn, in ms
static Player active = PLAYER_1;        // whose turn it is
static unsigned long turnStart;         // when the current turn started, or resumed

static bool gameStarted = false;        // true once the first turn has started
static Player white = PLAYER_1;         // who started; not affected by later pauses
static unsigned long moveCount = 0;
static unsigned long totalPlayTimeMs = 0;

void newGame(unsigned long baseMs, unsigned long bonusMs) {
    bonusTime = bonusMs;
    playerTime[PLAYER_1] = playerTime[PLAYER_2] = baseMs + (BONUS_IN_FIRST_TURN ? bonusMs : 0);
    gameStarted = false;
    moveCount = 0;
    totalPlayTimeMs = 0;
}

void startTurn(Player p) {
    active = p;
    turnStart = correctedMillis();
    if (!gameStarted) {
        white = p;
        gameStarted = true;
    }
}

Player getActivePlayer() { return active; }

unsigned long getTurnElapsed() { return correctedMillis() - turnStart; }

void stopTurn(unsigned long elapsed) {
    subtractPlayerTime(active, min(elapsed, playerTime[active]));
    totalPlayTimeMs += elapsed;
}

void endTurn(unsigned long elapsed) {
    stopTurn(elapsed);
    playerTime[active] += bonusTime;
    if (active == white)
        moveCount++;
    startTurn(active == PLAYER_1 ? PLAYER_2 : PLAYER_1);
}

void expireTurn() {
    totalPlayTimeMs += playerTime[active];   // it was all used, but the move wasn't completed
    playerTime[active] = 0;
}

unsigned long getPlayerTime(Player p) { return playerTime[p]; }

void addPlayerTime(Player p, unsigned long ms) { playerTime[p] += ms; }

void subtractPlayerTime(Player p, unsigned long ms) {
    if (playerTime[p] >= ms)
        playerTime[p] -= ms;
}

unsigned long getMoveCount()       { return moveCount; }
unsigned long getTotalPlayTimeMs() { return totalPlayTimeMs; }
