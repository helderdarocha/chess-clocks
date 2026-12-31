#include <Arduino.h>
#include <limits.h>     // just for ULONG_MAX (0xFFFFFFFFUL) definition
#include "game.h"
#include "buttons.h"    // button and lever events
#include "presets.h"    // time controls: factory presets and the custom one
#include "preset_editor.h" // digit-by-digit editor for the custom preset
#include "timekeeper.h" // the players' times, turns and move count
#include "battery.h"    // battery voltage reading and low-battery warnings
#include "sound.h"      // buzzer tones and game-over melody
#include "display.h"    // 7-segment display rendering

// The TIMESET state has two stages: 0 for player 1, 1 for player 2. This variable tracks which stage we're in.
// It is reset to 0 when entering TIMESET, and incremented when the user presses PAUSE to move to the next stage.
// When the user presses PAUSE again after stage 1, we exit TIMESET and return to PAUSED.
// Pressing + or - during TIMESET adjusts the time for the current stage (player 1 or player 2).
static uint8_t timesetStage = 0;

/* ================= Game state ================= */
static bool gameOverPlayed = false;     // True if the game-over melody has been played, false otherwise. Prevents the melody from playing repeatedly when the game is over.

// What each player's display last drew while running, by player:
// - the last seconds drawn, to redraw only when they change (ULONG_MAX forces a redraw)
// - the MM:SS/H:MM format in use (see updateRunningDisplay() in display.h/.cpp)
static unsigned long lastDrawnSeconds[2] = { ULONG_MAX, ULONG_MAX };
static bool hourFormat[2] = { false, false };

// Used by handlePaused/handleTimeset to swallow the PAUSE release that
// follows leaving TIMESET, so it isn't also treated as "resume game".
static bool ignorePauseRelease = false;

// millis() timestamp when SHOW_MOVE_INFO was entered, used for its 5s auto-timeout.
static unsigned long moveInfoEnteredMs = 0;

/* ================= Finite-state machine ================= */
// The game is always in one of the states listed below.
// The state machine transitions between these states based on user input (button presses)
// and game events (time running out).

// Clock states
enum ClockState {
    SELECT_DURATION,    // The user can select a preset duration with the + and - buttons, then press PAUSE to start the game.
    PAUSED,             // The game is paused, and the user can press PAUSE to resume, or long-press PAUSE to enter TIMESET.
    RUNNING,            // The game is running, and the user can press PAUSE to pause, or tap the seesaw switch to end their turn.
    TIMESET,            // The user can set the time for each player with the + and - buttons, then press PAUSE to return to PAUSED.
    GAME_OVER,          // One player's time has run out, and the user can press PAUSE to reset to PAUSED.
    SHOW_MOVE_INFO,     // Briefly shows total game time + move count; reached from PAUSED via "-", returns to PAUSED after 5s or another "-" tap.
    PRESET_EDIT         // Digit-by-digit editor for the custom preset (see preset_editor.h); reached from SELECT_DURATION via a long PAUSE press.
};

static ClockState state;

// Whose turn it is according to the seesaw, when the game starts or resumes.
static Player playerFromLever(const Buttons &b) {
    return b.lever2.down ? PLAYER_1 : PLAYER_2;
}

// Draws both players' times, as shown while PAUSED.
static void showPlayerTimes(Adafruit_7segment &d1, Adafruit_7segment &d2) {
    showPausedDisplays(d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
}

/* ================= Preset controls ================= */

// Apply preset before starting game
static void applyPreset() {
    newGame(getPreset().minutes * 60UL * 1000UL, getPreset().bonus * 1000UL);
    hourFormat[PLAYER_1] = hourFormat[PLAYER_2] = false;
}

/* ================= State handlers - called from clockUpdate() ================= */

// These functions receive the button events (see buttons.h) and the displays, and handle the logic for each state.
// They are called from clockUpdate() based on the current state. See the ClockState enum for more details.

// SELECT_DURATION
static void handleSelectDuration(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (ignorePauseRelease) {
        if (b.pause.released) ignorePauseRelease = false;
        return;
    }
    if (b.pause.held) {
        modeSound();
        openPresetEditor(d1, d2);
        state = PRESET_EDIT;
        return;
    }
    if (b.plus.pressed) {
        selectNextPreset();
        clickSound();
        showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
    }
    if (b.minus.pressed) {
        selectPreviousPreset();
        clickSound();
        showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
    }
    if (b.pause.released) {
        savePresetSelection();  // only write once confirmed
        applyPreset();
        showPlayerTimes(d1, d2);
        state = PAUSED;
    }
}

// PAUSED
static void handlePaused(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    checkBattery();                         // Check battery voltage and play low-battery warning if needed
    if (ignorePauseRelease) {               // Ignore the PAUSE release that follows leaving TIMESET, so it isn't also treated as "resume game".
        if (b.pause.released) {
            ignorePauseRelease = false;
        }
        return;
    }
    // A short "-" tap (released before the 3s hold-to-mute threshold fires)
    // opens the move-info screen: total game time + current move number.
    // Checked before the minus.held toggle below so the two can't both
    // act on the same press (minus.longPress stays true through this frame
    // if the hold already fired the mute action).
    if (b.minus.released && !b.minus.longPress) {
        moveInfoEnteredMs = millis();
        showGameStats(getTotalPlayTimeMs(), getMoveCount(), d1, d2);
        state = SHOW_MOVE_INFO;
        return;
    }
    // Holding + or - for 3s toggles sound on/off, showing "Snd 0n"/"Snd 0ff"
    // for 2 seconds before returning to the normal paused display.
    if (b.plus.held) {
        setSoundEnabled(true);
        showSoundStatus(true, d1, d2);
        soundOnBeep();
        delay(2000);
        showPlayerTimes(d1, d2);
        return;
    }
    if (b.minus.held) {
        setSoundEnabled(false);
        showSoundStatus(false, d1, d2);
        delay(2000);
        showPlayerTimes(d1, d2);
        return;
    }
    if (b.pause.held) {
        enterTimeSet();
        timesetStage = 0;   // Start with player 1's time
        showTimeSetDisplay(timesetStage, d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
        state = TIMESET;
    } else if (b.pause.released) {
        startTurn(playerFromLever(b));
        startSound();
        state = RUNNING;
    }
}

// SHOW_MOVE_INFO
// Briefly shows total game time + move count (see handlePaused()). Exits
// back to PAUSED either on another "-" tap or automatically after 5s.
static void handleShowMoveInfo(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (b.minus.released || millis() - moveInfoEnteredMs >= 5000UL) {
        showPlayerTimes(d1, d2);
        state = PAUSED;
    }
}

// Draws the time of a player whose countdown has just stopped, and forces
// both displays to be redrawn when a countdown starts again.
static void showStoppedTime(Player p, Adafruit_7segment &d) {
    lastDrawnSeconds[PLAYER_1] = lastDrawnSeconds[PLAYER_2] = ULONG_MAX;
    hourFormat[p] = updateRunningDisplay(d, getPlayerTime(p), hourFormat[p]);
    updateDisplay(d, getPlayerTime(p));
}

// RUNNING
// This function handles the main game logic for the chess clock.
static void handleRunning(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    checkBattery();
    Adafruit_7segment *displays[2] = { &d1, &d2 };
    Player active = getActivePlayer();
    unsigned long elapsed = getTurnElapsed();

    // Update the active player's display if the remaining time has changed since the last update.
    // The display is updated every second in MM:SS format, and every half second in H:MM format (to blink the colon).
    if (getPlayerTime(active) > elapsed) {
        unsigned long remaining = getPlayerTime(active) - elapsed;
        unsigned long tickMs = hourFormat[active] ? 500UL : 1000UL;
        unsigned long tick = remaining / tickMs;
        if (tick != lastDrawnSeconds[active]) {
            hourFormat[active] = updateRunningDisplay(*displays[active], remaining, hourFormat[active]);
            lastDrawnSeconds[active] = tick;
        }
    } else {    // Time has run out for the active player
        expireTurn();
        updateDisplay(*displays[active], 0);
        gameOverPlayed = false;
        state = GAME_OVER;
        return;
    }

    // This mechanical clock consists of a seesaw with two micro switches, one for each player.
    // When a player presses their switch, it latches and the other player's switch is released.
    // The turn ends when the active player's own switch fully latches (normal case) or when the
    // switch currently holding this turn releases, even if the opposite switch never fully latches
    // (seesaw stuck in the mechanical gap). The turnEnded variable is used to detect when the turn
    // has ended based on the current and previous states of the switches.
    bool turnEnded = active == PLAYER_1
                     ? (b.lever1.pressed || b.lever2.released)  // Player 1's turn ends if player 1's switch is pressed or player 2's switch is released
                     : (b.lever2.pressed || b.lever1.released); // Player 2's turn ends if player 2's switch is pressed or player 1's switch is released

    // This is the main logic for ending a turn.
    if (turnEnded && elapsed > 60) {    // Only end turn if >60ms have elapsed (protect against switch bounce)
        endTurn(elapsed);
        showStoppedTime(active, *displays[active]);

        active = getActivePlayer();     // now the other player
        elapsed = 0;                    // in case PAUSE was released in this same loop
        hourFormat[active] = updateRunningDisplay(*displays[active], getPlayerTime(active), hourFormat[active]);
    }

    // If the user presses PAUSE while the game is running, we pause the game and return to the PAUSED state.
    if (b.pause.released && !b.pause.longPress) {
        stopTurn(elapsed);
        showStoppedTime(active, *displays[active]);
        modeSound();
        state = PAUSED;
    }
}

// TIMESET
// Used to add or remove minutes at the start or during a game (in PAUSED state).
static void handleTimeset(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (b.pause.pressed) {
        timesetStage++;
        if (timesetStage > 1) { // Finished setting both players' times, return to PAUSED state
            showPlayerTimes(d1, d2);
            ignorePauseRelease = true;
            state = PAUSED;
        } else { // Move to the next stage (player 2)
            showTimeSetDisplay(timesetStage, d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
        }
    }
    Player player = (timesetStage == 0) ? PLAYER_1 : PLAYER_2;
    if (b.plus.pressed) {   // Add 1 minute to a player's time (60000 ms)
        clickSound();
        addPlayerTime(player, 60000UL);
        showTimeSetDisplay(timesetStage, d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
    }
    if (b.minus.pressed) {
        clickSound();
        subtractPlayerTime(player, 60000UL);    // no effect if less than a minute is left
        showTimeSetDisplay(timesetStage, d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
    }
}

// PRESET_EDIT
// The user is building the custom preset (see preset_editor.h): + and - change
// the flashing digit, and PAUSE moves to the next one. After the last digit,
// returns to SELECT_DURATION with the new preset selected.
static void handlePresetEdit(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    bool finished = updatePresetEditor(b.pause.pressed, b.plus.pressed, b.minus.pressed, d1, d2);
    if (finished) {
        modeSound();
        showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
        ignorePauseRelease = true;  // swallow this same press's release once we're back in SELECT_DURATION
        state = SELECT_DURATION;
    }
}

// GAME_OVER
static void handleGameOver(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (!gameOverPlayed) {
        gameOverTune();
        gameOverPlayed = true;
    }
    if (b.pause.released) {
        applyPreset();
        showPlayerTimes(d1, d2);
        state = PAUSED;
    }
}

/* ================= Public API ================= */
// These are the only functions that should be called from the main sketch (Chess_Clock_2.ino).
// They handle the game state machine and display updates based on user input and game events.

// Getters
bool isRunning()           { return state == RUNNING; }
bool isSelectingDuration() { return state == SELECT_DURATION; }
bool isPaused()            { return state == PAUSED; }
bool isShowingMoveInfo()   { return state == SHOW_MOVE_INFO; }

// Called from setup() to initialize the game state machine and display the preset selection screen.
void clockInit(Adafruit_7segment &d1, Adafruit_7segment &d2) {
    presetsInit();
    applyPreset();
    showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
    state = SELECT_DURATION;
}

// User can reset by pressing + and - together during any state except RUNNING.
void resetToSelectDuration(Adafruit_7segment &d1, Adafruit_7segment &d2) {
    applyPreset();
    showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
    modeSound();
    state = SELECT_DURATION;
}

// This is the main game loop, called from loop() in the main sketch.
// It handles the state machine and display updates based on user input and game events.
void clockUpdate(const Buttons &b, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    switch (state) {
      case SELECT_DURATION:
        handleSelectDuration(b, d1, d2);
        break;
      case PRESET_EDIT:
        handlePresetEdit(b, d1, d2);
        break;
      case PAUSED:
        handlePaused(b, d1, d2);
        break;
      case RUNNING:
        handleRunning(b, d1, d2);
        break;
      case TIMESET:
        handleTimeset(b, d1, d2);
        break;
      case GAME_OVER:
        handleGameOver(b, d1, d2);
        break;
      case SHOW_MOVE_INFO:
        handleShowMoveInfo(b, d1, d2);
        break;
    }
}


