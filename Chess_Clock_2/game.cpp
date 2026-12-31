#include <Arduino.h>
#include <limits.h>     // just for ULONG_MAX (0xFFFFFFFFUL) definition
#include "game.h"
#include "config.h"
#include "presets.h"    // time controls: factory presets and the custom one
#include "timekeeper.h" // the players' times, turns and move count
#include "battery.h"    // battery voltage reading and low-battery warnings
#include "sound.h"      // buzzer tones and game-over melody
#include "display.h"    // 7-segment display rendering

// The TIMESET state has two stages: 0 for player 1, 1 for player 2. This variable tracks which stage we're in.
// It is reset to 0 when entering TIMESET, and incremented when the user presses PAUSE to move to the next stage.
// When the user presses PAUSE again after stage 1, we exit TIMESET and return to PAUSED.
// Pressing + or - during TIMESET adjusts the time for the current stage (player 1 or player 2).
static uint8_t timesetStage = 0;

// PRESET_EDIT state: lets the user build the custom preset (the last one,
// see presets.h) one digit at a time. Entered by long-pressing
// PAUSE while in SELECT_DURATION. editField walks through the five digits in
// order (see the PRESET_EDIT_* constants in display.h) via PAUSE presses;
// + and - change the current digit; editBlinkOn/editBlinkMs drive the
// flash on whichever digit is currently being edited.
static uint8_t editField = PRESET_EDIT_HOURS;
static uint8_t editHours = 0, editMinTens = 0, editMinOnes = 0;
static uint8_t editBonusTens = 0, editBonusOnes = 0;
static unsigned long editBlinkMs = 0;
static bool editBlinkOn = true;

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
    PRESET_EDIT         // Digit-by-digit editor for the custom preset (see presets.h); reached from SELECT_DURATION via a long PAUSE press.
};

static ClockState state;

// Whose turn it is according to the seesaw, when the game starts or resumes.
static Player playerFromLever() {
    return digitalRead(PLY2) == LOW ? PLAYER_1 : PLAYER_2;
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

// These functions receive button states and display objects, and handle the logic for each state.
// They are called from clockUpdate() based on the current state. The PRESSED and RELEASED macros are used to
// detect button presses and releases based on the current and previous states of the buttons.
// See ClockState enum and clockUpdate() for more details.

// Loads the five edit digits from the custom preset's minutes/bonus and
// (re)draws the editor at the first field. Shared by the entry path below
// and could be reused if a "restart edit" shortcut is ever added.
static void enterPresetEdit(Adafruit_7segment &d1, Adafruit_7segment &d2) {
    const TimePreset &custom = getCustomPreset();
    uint16_t totalMin = custom.minutes;  // 0-599, validated at load time
    editHours    = totalMin / 60;
    editMinTens  = (totalMin % 60) / 10;
    editMinOnes  = (totalMin % 60) % 10;
    editBonusTens = custom.bonus / 10;
    editBonusOnes = custom.bonus % 10;

    editField = PRESET_EDIT_HOURS;
    editBlinkOn = true;
    editBlinkMs = millis();
    showPresetEditDisplay(editField, editHours, editMinTens, editMinOnes,
                          editBonusTens, editBonusOnes, true, d1, d2);
}

// SELECT_DURATION
static void handleSelectDuration(bool plusNow, bool minusNow, bool prevPlus, bool prevMinus,
                                 bool pauseReleased, bool pauseLong,
                                 Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (ignorePauseRelease) {
        if (pauseReleased) ignorePauseRelease = false;
        return;
    }
    if (pauseLong) {
        modeSound();
        enterPresetEdit(d1, d2);
        state = PRESET_EDIT;
        return;
    }
    if (PRESSED(plusNow, prevPlus)) {
        selectNextPreset();
        clickSound();
        showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
    }
    if (PRESSED(minusNow, prevMinus)) {
        selectPreviousPreset();
        clickSound();
        showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
    }
    if (pauseReleased) {
        savePresetSelection();  // only write once confirmed
        applyPreset();
        showPlayerTimes(d1, d2);
        state = PAUSED;
    }
}

// PAUSED
static void handlePaused(bool pauseReleased, bool pauseLong, bool plusLong, bool minusLong,
                         bool minusReleased, bool minusLongFired,
                         Adafruit_7segment &d1, Adafruit_7segment &d2) {
    checkBattery();                         // Check battery voltage and play low-battery warning if needed
    if (ignorePauseRelease) {               // Ignore the PAUSE release that follows leaving TIMESET, so it isn't also treated as "resume game".
        if (pauseReleased) {
            ignorePauseRelease = false;
        }
        return;
    }
    // A short "-" tap (released before the 3s hold-to-mute threshold fires)
    // opens the move-info screen: total game time + current move number.
    // Checked before the minusLong hold-toggle below so the two can't both
    // act on the same press (minusLongFired stays true through this frame
    // if the hold already fired the mute action).
    if (minusReleased && !minusLongFired) {
        moveInfoEnteredMs = millis();
        showGameStats(getTotalPlayTimeMs(), getMoveCount(), d1, d2);
        state = SHOW_MOVE_INFO;
        return;
    }
    // Holding + or - for 3s toggles sound on/off, showing "Snd 0n"/"Snd 0ff"
    // for 2 seconds before returning to the normal paused display.
    if (plusLong) {
        setSoundEnabled(true);
        showSoundStatus(true, d1, d2);
        soundOnBeep();
        delay(2000);
        showPlayerTimes(d1, d2);
        return;
    }
    if (minusLong) {
        setSoundEnabled(false);
        showSoundStatus(false, d1, d2);
        delay(2000);
        showPlayerTimes(d1, d2);
        return;
    }
    if (pauseLong) {
        enterTimeSet();
        timesetStage = 0;   // Start with player 1's time
        showTimeSetDisplay(timesetStage, d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
        state = TIMESET;
    } else if (pauseReleased) {
        startTurn(playerFromLever());
        startSound();
        state = RUNNING;
    }
}

// SHOW_MOVE_INFO
// Briefly shows total game time + move count (see handlePaused()). Exits
// back to PAUSED either on another "-" tap or automatically after 5s.
static void handleShowMoveInfo(bool minusReleased, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (minusReleased || millis() - moveInfoEnteredMs >= 5000UL) {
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
static void handleRunning(bool pauseReleased, bool pauseLongFired, bool p1Now, bool p2Now, bool prevP1, bool prevP2,
                          Adafruit_7segment &d1, Adafruit_7segment &d2) {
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
                     ? (PRESSED(p1Now, prevP1) || RELEASED(p2Now, prevP2))  // Player 1's turn ends if player 1's switch is pressed or player 2's switch is released
                     : (PRESSED(p2Now, prevP2) || RELEASED(p1Now, prevP1)); // Player 2's turn ends if player 2's switch is pressed or player 1's switch is released

    // This is the main logic for ending a turn.
    if (turnEnded && elapsed > 60) {    // Only end turn if >60ms have elapsed (protect against switch bounce)
        endTurn(elapsed);
        showStoppedTime(active, *displays[active]);

        active = getActivePlayer();     // now the other player
        elapsed = 0;                    // in case PAUSE was released in this same loop
        hourFormat[active] = updateRunningDisplay(*displays[active], getPlayerTime(active), hourFormat[active]);
    }

    // If the user presses PAUSE while the game is running, we pause the game and return to the PAUSED state.
    if (pauseReleased && !pauseLongFired) {
        stopTurn(elapsed);
        showStoppedTime(active, *displays[active]);
        modeSound();
        state = PAUSED;
    }
}

// TIMESET
// Used to add or remove minutes at the start or during a game (in PAUSED state).
static void handleTimeset(bool pausePressed, bool plusNow, bool prevPlus, bool minusNow, bool prevMinus,
                          Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (pausePressed) {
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
    if (PRESSED(plusNow, prevPlus)) {   // Add 1 minute to a player's time (60000 ms)
        clickSound();
        addPlayerTime(player, 60000UL);
        showTimeSetDisplay(timesetStage, d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
    }
    if (PRESSED(minusNow, prevMinus)) {
        clickSound();
        subtractPlayerTime(player, 60000UL);    // no effect if less than a minute is left
        showTimeSetDisplay(timesetStage, d1, getPlayerTime(PLAYER_1), d2, getPlayerTime(PLAYER_2));
    }
}

// PRESET_EDIT
// Lets the user build a custom time control one digit at a time: hours (0-9),
// minutes tens (0-5), minutes ones (0-9), then bonus tens (0-5) and bonus
// ones (0-9). + and - change the current digit (wrapping); a PAUSE press
// advances to the next digit; after the last one, PAUSE saves the result as
// the custom preset, selects it, and returns to SELECT_DURATION showing it
// like any other preset.
static void handlePresetEdit(bool pausePressed, bool plusNow, bool prevPlus, bool minusNow, bool prevMinus,
                             Adafruit_7segment &d1, Adafruit_7segment &d2) {
    // Flash the digit currently being edited at a steady rate, independent
    // of button presses (mirrors the running-clock colon blink in spirit).
    unsigned long now = millis();
    if (now - editBlinkMs >= 300UL) {
        editBlinkMs = now;
        editBlinkOn = !editBlinkOn;
        showPresetEditDisplay(editField, editHours, editMinTens, editMinOnes,
                              editBonusTens, editBonusOnes, editBlinkOn, d1, d2);
    }

    // Which variable the current field edits, and its wraparound ceiling
    // (5 for the two "tens" digits of a sexagesimal field, 9 otherwise).
    uint8_t *digit;
    uint8_t maxVal;
    switch (editField) {
        case PRESET_EDIT_MIN_TENS:   digit = &editMinTens;   maxVal = 5; break;
        case PRESET_EDIT_MIN_ONES:   digit = &editMinOnes;   maxVal = 9; break;
        case PRESET_EDIT_BONUS_TENS: digit = &editBonusTens; maxVal = 5; break;
        case PRESET_EDIT_BONUS_ONES: digit = &editBonusOnes; maxVal = 9; break;
        default:                     digit = &editHours;     maxVal = 9; break;  // PRESET_EDIT_HOURS
    }

    if (PRESSED(plusNow, prevPlus) || PRESSED(minusNow, prevMinus)) {
        clickSound();
        if (PRESSED(plusNow, prevPlus)) {
            *digit = (*digit >= maxVal) ? 0 : *digit + 1;
        } else {
            *digit = (*digit == 0) ? maxVal : *digit - 1;
        }
        // Force the just-changed digit fully visible right away, rather
        // than leaving it mid-blink until the next 300ms tick.
        editBlinkOn = true;
        editBlinkMs = millis();
        showPresetEditDisplay(editField, editHours, editMinTens, editMinOnes,
                              editBonusTens, editBonusOnes, true, d1, d2);
    }

    if (pausePressed) {
        clickSound();
        if (editField < PRESET_EDIT_BONUS_ONES) {
            editField++;
            editBlinkOn = true;
            editBlinkMs = millis();
            showPresetEditDisplay(editField, editHours, editMinTens, editMinOnes,
                                  editBonusTens, editBonusOnes, true, d1, d2);
        } else {
            // Last digit confirmed: assemble and save the new preset.
            uint16_t totalMinutes = (uint16_t)editHours * 60 + editMinTens * 10 + editMinOnes;
            uint8_t bonusSec = editBonusTens * 10 + editBonusOnes;
            saveCustomPreset(totalMinutes, bonusSec);   // also selects it, like picking any other preset

            modeSound();
            showPresetSelect(getPresetIndex(), getPresetTimeMs(), d1, d2);
            ignorePauseRelease = true;  // swallow this same press's release once we're back in SELECT_DURATION
            state = SELECT_DURATION;
        }
    }
}

// GAME_OVER
static void handleGameOver(bool pauseReleased, Adafruit_7segment &d1, Adafruit_7segment &d2) {
    if (!gameOverPlayed) {
        gameOverTune();
        gameOverPlayed = true;
    }
    if (pauseReleased) {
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
void clockUpdate(bool plusNow, bool prevPlus, bool minusNow, bool prevMinus, // state of + and - buttons
                 bool pausePressed, bool pauseReleased,                      // state of PAUSE button
                 bool pauseLong, bool pauseLongFired,
                 bool plusLong, bool minusLong,                              // 3s-hold signals for + and - (acted on only while PAUSED)
                 bool minusReleased, bool minusLongFired,                    // release edge / persistent hold-fired flag for "-"
                 bool p1Now, bool prevP1, bool p2Now, bool prevP2,           // state of seesaw switches
                 Adafruit_7segment &d1, Adafruit_7segment &d2) {             // displays for player 1 and player 2

    switch (state) {
      case SELECT_DURATION:
        handleSelectDuration(plusNow, minusNow, prevPlus, prevMinus, pauseReleased, pauseLong, d1, d2);
        break;
      case PRESET_EDIT:
        handlePresetEdit(pausePressed, plusNow, prevPlus, minusNow, prevMinus, d1, d2);
        break;
      case PAUSED:
        handlePaused(pauseReleased, pauseLong, plusLong, minusLong, minusReleased, minusLongFired, d1, d2);
        break;
      case RUNNING:
        handleRunning(pauseReleased, pauseLongFired, p1Now, p2Now, prevP1, prevP2, d1, d2);
        break;
      case TIMESET:
        handleTimeset(pausePressed, plusNow, prevPlus, minusNow, prevMinus, d1, d2);
        break;
      case GAME_OVER:
        handleGameOver(pauseReleased, d1, d2);
        break;
      case SHOW_MOVE_INFO:
        handleShowMoveInfo(minusReleased, d1, d2);
        break;
    }
}


