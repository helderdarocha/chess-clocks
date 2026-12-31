/* ================================================================
 * timekeeper.h — The two players' times, and whose turn it is
 *
 * All the chess clock arithmetic: charging a turn to a player, adding
 * the bonus, counting moves and total playing time. It knows nothing
 * about buttons, displays, sounds or presets: game.cpp decides when a
 * turn starts and ends, and this module does the sums.
 * ================================================================ */
#pragma once

#include <Arduino.h>

enum Player : uint8_t { PLAYER_1 = 0, PLAYER_2 = 1 };

// Prepares a new game: same time for both players, no moves, no turn running.
void newGame(unsigned long baseMs, unsigned long bonusMs);

// Starts the countdown for a player, at the start of the game or after a
// pause. The first player to start in each game counts as White.
void startTurn(Player p);

Player getActivePlayer();

// Time used so far in the current turn. Read it once per loop and pass it
// to the functions below, so they all work with the same instant.
unsigned long getTurnElapsed();

// How the current turn can end:
void endTurn(unsigned long elapsed);   // move made: charge it, add the bonus, start the other player's turn
void stopTurn(unsigned long elapsed);  // paused: charge it, but no bonus and no move
void expireTurn();                     // out of time: the active player is left with 0:00

// A player's time, not counting the turn in progress.
unsigned long getPlayerTime(Player p);

// Time corrections while paused.
void addPlayerTime(Player p, unsigned long ms);
void subtractPlayerTime(Player p, unsigned long ms);   // does nothing if there isn't that much left

// Moves completed in this game (counted when White's turn ends, as in
// chess notation), and time played, not counting pauses.
unsigned long getMoveCount();
unsigned long getTotalPlayTimeMs();
