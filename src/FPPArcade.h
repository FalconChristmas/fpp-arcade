#ifndef __FPPARCADE__
#define __FPPARCADE__

#include <atomic>
#include <chrono>
#include <map>
#include <array>
#include <cmath>
#include <list>
#include <string>
#include <vector>

#include "overlays/PixelOverlayEffects.h"
#include "FPPArcadePause.h"

// One pixel of the 3x5 letter for c (A-Z, 0-9 and : ! . , - '): true if lit.
// Anything else is blank.
bool arcadeGlyph(char c, int x, int y);
// The same letter drawn scl times the size: pixel (px, py) of its 3scl x 5scl
// box. At twice the size or more some letters have extra detail.
bool arcadeGlyphScaled(char c, int px, int py, int scl);
// How many LEDs wide that letter is drawn: 3scl, or a little more for a wide one.
int arcadeGlyphWidth(char c, int scl);

class FPPArcadeGame;
// The game's title on its model: its name, then how to start it, then its
// controls. Nothing if the game is being played.
void arcadeShowTitle(FPPArcadeGame *game);
// A button for a model's games, front first: Select moves to the next game
// and shows its title, Start starts the front one or pauses it, anything
// else goes to it. Also Restart and Exit from the pause menu.
// Which player a button name is from, for a game told about a second
// controller (FPPArcadeGame::fromController): 1, with the " 2" taken off the
// name, or 0.
inline int arcadePlayerOf(std::string &name) {
    if (name.ends_with(" 2")) {
        name.resize(name.size() - 2);
        return 1;
    }
    return 0;
}
// joystickName is the controller the press came from, when it came from one
// (see FPPArcadeGame::fromController).
void arcadeButton(std::list<FPPArcadeGame *> &games, const std::string &button, const std::string &joystickName = "");

// A number from an option's text: def if it is blank or not a number (and,
// for a float, if it isn't finite). A setting cleared on the settings page is
// saved as "", and that must not throw out of loading the games.
int arcadeToInt(const std::string &v, int def);
float arcadeToFloat(const std::string &v, float def);

// How many LEDs each way a game pixel is on a model, from a game's Pixel
// Scaling setting: the setting itself, or with 0 (Automatic) as many as leave
// the game about 60 x 25 pixels to play on - 1 on anything under 120 x 50,
// 2 on a 128 x 64 panel, 3 on 192 x 96. Never so many that the game has
// fewer than 24 x 12 pixels.
int arcadeGameScale(PixelOverlayModel *m, int setting);

// The axes FPP Arcade Axis takes: Up -> Down, Left -> Right, Down -> Up, Right -> Left.
extern std::vector<std::string> AXIS;

class FPPArcadeGame {
public:
    FPPArcadeGame(Json::Value &config);
    virtual ~FPPArcadeGame() {}
    
    virtual const std::string &getName() = 0;
    
    // Every game's button() takes its model's running-effect lock (after
    // getModel(), which takes the overlay manager's models lock, so the order
    // stays models -> effect) and holds it while it finds, creates or calls
    // its effect. FPP holds the same lock around the effect's update(), so a
    // press never runs while a frame is being drawn, and the effect can't be
    // deleted while a press is reaching it.
    virtual void button(const std::string &button) {}
    virtual void axis(const std::string &axis, int value, const std::string &joystickName = "");
    // True for a game that tells controllers apart: axis() then adds "|name",
    // the controller's name, to the button it passes on. The others get the
    // plain button.
    virtual bool wantsJoystickName() { return false; }

    
    // True while the game is being played: its title on the model doesn't count.
    virtual bool isRunning();
    virtual void stop();
    void clearEffect();
    // True once, after Exit or Restart was picked on the running game's pause
    // menu: the plugin then stops the game, or starts it again.
    bool takeExitRequest();
    bool takeRestartRequest();

    const std::string &getModelName() const { return modelName; }
    // An option as a whole number; def if it isn't set or isn't a number.
    int findIntOption(const std::string &s, int def);
    float findFloatOption(const std::string &s, float def);
    // The Extra Life setting of the games with levels and lives: a life for
    // every so many levels (waves, sectors) cleared, 0 for none.
    int extraLifeOption() { return std::clamp(findIntOption("Extra Life", 3), 0, 99); }
    // The two sizing options. 0 fills the model; see
    // FPPArcadeGameEffect::setPlayfield().
    int playfieldWidthOption()  { return findIntOption("Playfield Width", 0); }
    int playfieldHeightOption() { return findIntOption("Playfield Height", 0); }
    // Pixel Scaling for the games drawn on an ArcadeCanvas: 0 is Automatic
    // (see arcadeGameScale()).
    int pixelScaleOption() { return std::clamp(findIntOption("Pixel Scaling", 0), 0, 20); }
    // Two Players, for the games a second player can join:
    //   0  No: one player, and every control plays that player, so a stray
    //      press can't split the model or bring in a player nobody is playing.
    //   1  One controller (the default, and what a config saved before the
    //      setting existed means): the directions are the first player's and
    //      A/B the second's, whichever controller they come from.
    //   2  Two controllers: the second controller - one whose name on the
    //      Joysticks page ends in 2 - is the second player's, all of it, and
    //      everything else is the first player's.
    int twoPlayersOption() { return std::clamp(findIntOption("Two Players", 1), 0, 2); }
    // For a game with that setting: whether a second controller's presses
    // should come marked as the second player's (see fromController()).
    virtual bool secondControllerPlays() { return false; }
    // A press or release ("Up - Pressed") as the game should see it, given
    // the controller it came from. With secondControllerPlays(), one from a
    // second controller has " 2" after the button's name ("Up 2 - Pressed";
    // arcadePlayerOf() takes it off again). Start and Select never have, nor
    // a press while the pause menu is up: the menu is anyone's.
    std::string fromController(const std::string &button, const std::string &joystickName);

    // The cheat codes (see cheatInput() in FPPArcadeGame.cpp). Takes each
    // press meant for the running game, and returns true for one that belongs
    // to a code and should be kept from the game. Every call is a press of
    // its own: axis() leaves out a direction the stick is only sending again.
    // Called with the plugin's games lock held, as button() and axis() are.
    bool cheatInput(const std::string &button);
    // Whether this game does anything with the codes. One that doesn't gets
    // every press, A, B and Start included.
    virtual bool hasCheats() { return true; }
    // The controls are going to another game, or this one is stopping: what
    // was held here is let go of somewhere else, so forget it.
    void forgetInput();
    // The "cheatCodes" setting in the config file; on unless it says false.
    static std::atomic<bool> cheatCodes;

    int getIdx() const { return idx; };
    void setIdx(int i) { idx = i; }
protected:
    std::string findOption(const std::string &s, const std::string &def = "");
    
    std::string modelName;    
    Json::Value config;
    // The last value each controller sent on the up/down and left/right
    // axes, by controller name: a release is worked out from it, and two
    // controllers held at once mustn't take each other's.
    std::map<std::string, std::array<int, 2>> lastValues;
    std::vector<std::string> cheatHist;   // the last few presses, for the cheat codes
    std::chrono::steady_clock::time_point cheatAt;
    int idx;
};


class FPPArcadeGameEffect : public RunningEffect {
public:
    FPPArcadeGameEffect(PixelOverlayModel *m);
    virtual ~FPPArcadeGameEffect();

    // Lines of 3x5 text centred on the model over a black box, so a busy
    // playfield doesn't show through the letters. Draws as many lines as fit.
    void textBox(const std::vector<std::string> &lines, int r, int g, int b);
    // The least textBox() makes its letters, where they fit: a game drawn at
    // a Pixel Scaling sets it to that, so GAME OVER is no smaller than the game.
    int textScaleMin = 1;
    // For a game drawn on an ArcadeCanvas: sizes the canvas to the model at
    // the game's Pixel Scaling (arcadeGameScale()) - less, if that would
    // leave the game fewer than minW x minH pixels - and gives back the
    // game's size in W and H. After it, letters drawn with the default scale
    // (no scl, no PanelTransform) are in game pixels, as the canvas is.
    template <typename CANVAS>
    void sizeGame(CANVAS &c, int pixelScale, int minW, int minH, int &W, int &H) {
        int mw = 0, mh = 0;
        const int s = gameScaleFor(pixelScale, minW, minH, mw, mh);
        c.resize(mw, mh, s);
        W = std::max(minW, c.W);
        H = std::max(minH, c.H);
        useGameScale(c.W, c.H, s);
    }
    // Its two halves: the scale to use and the model's size in LEDs; and
    // putting the letters in game pixels.
    int gameScaleFor(int pixelScale, int minW, int minH, int &ledsW, int &ledsH) const;
    void useGameScale(int gameW, int gameH, int s);

    // For games that leave the copy to the lights to FPP's output loop
    // (setOverlayBufferDirty) and draw a frame in more than one pass - the
    // picture, then the score over it. That loop copies whenever it runs, so
    // it could take a frame the game was still drawing: the picture without
    // the score, which showed as the score flickering. beginFrame() withdraws
    // a finished frame FPP hasn't taken yet before drawing over it (the one
    // already on the lights stays up), and endFrame() offers the next once
    // it's complete.
    void beginFrame();
    void endFrame();

    // Extra lives (the Extra Life setting): whether clearing a level, with
    // `cleared` levels cleared in all, earns one - every `every` levels. The
    // games give it as play starts on the next level, and its icon blinks
    // for LIFE_BLINK_SECS. Lives are shown the same way in every game: the
    // spare ones, waiting after the one being played, so the last life shows
    // none.
    static bool earnsExtraLife(int every, int cleared) { return every > 0 && cleared > 0 && cleared % every == 0; }
    static constexpr float LIFE_BLINK_SECS = 2.4f;
    static bool lifeBlinkOff(float t) { return t > 0 && std::fmod(t, 0.3f) < 0.15f; }

    // A game's own button() calls menuButton() first, while a game is on, and
    // does nothing more with a press it returns true for: Start, which opens
    // the pause menu, and every press while the menu is up. Releases are
    // never the menu's, so a paddle let go of behind the menu still stops.
    // update() hands over to the menu while isPaused():
    //     if (isPaused()) { return updatePaused(); }
    bool menuButton(const std::string &button);
    // The default for an effect with no buttons of its own.
    virtual void button(const std::string &button) { menuButton(button); }

    void outputString(const std::string &s, int x, int y, int r = 255, int g = 255, int b = 255, int scl = -1);
    void outputLetter(int x, int y, char letter, int r = 255, int g = 255, int b = 255, int scl = -1);
    // Sound effects, by name from sounds/<game>/<name>.wav (see ArcadeSound.h).
    // A name with no file is silent, so call it for every event worth hearing.
    void sfx(const std::string &game, const std::string &name, float gain = 1.0f);
    void sfxStop(const std::string &game);
    void outputPixel(int x, int y, int r, int g, int b, int scl = -1);
    // A line under `length` letters drawn at x, y.
    void drawUnderline(int x, int y, int length, int r = 255, int g = 255, int b = 255, int scl = -1);
    // Where a string starts to sit in the middle of the playfield, in letter
    // pixels at scl.
    int centerTextX(const std::string &s, int scl = -1);
    // The largest letter scale, no bigger than `want`, at which every line
    // fits in widthPx panel pixels (0: the model's width).
    int fitTextScale(const std::vector<std::string> &lines, int want, int widthPx = 0) const;

    // The pause menu: Resume, Restart, Exit.
    virtual void pause();
    virtual void resume();
    // Restart: by default the plugin stops this effect and starts the game
    // afresh (see arcadeButton). A game that can reset itself overrides it.
    virtual void restart();
    void activatePauseSelection();
    // Paused - or left alone so long that it's about to end (untouched()):
    // either way update() has only to return updatePaused().
    bool isPaused() const { return paused || untouched(); }
    // Exit or Restart was picked on the pause menu; true once.
    bool takeExit() { return exitWanted.exchange(false); }
    bool takeRestart() { return restartWanted.exchange(false); }

    // Draw in absolute panel pixels for the lifetime of the object: zeroes
    // the game's scale and offset, so text over the whole model (the pause
    // menu) is centred on the model and not on the game's playfield.
    struct PanelTransform {
        explicit PanelTransform(FPPArcadeGameEffect *eff);
        ~PanelTransform();
    private:
        FPPArcadeGameEffect *e;
        int s, ox, oy, w, h;
    };

    int scale;
    int offsetX;
    int offsetY;
    // The playfield, pfW x pfH game cells of `scale` LEDs each, centred on the
    // model: sets scale, offsetX and offsetY to match, so what a game draws
    // and where it thinks its walls are agree. 0 for a size (or more than
    // the model holds) fills the model.
    void setPlayfield(int logicalW, int logicalH, int scl);
    int pfW = 0;   // 0 until set: the model's, for centerTextX()
    int pfH = 0;

    // The time since the last call, for games that move by the clock and
    // not by the frame: fallbackMs on the first call, and never more than
    // maxClampMs, so a stall doesn't become one huge step. resetFrameTimer()
    // starts it afresh (as resume() does, so a pause isn't counted).
    double consumeElapsedMs(double fallbackMs, double maxClampMs = 250.0);
    void resetFrameTimer();
    // A game left paused this long with nobody touching the menu ends, as
    // if Exit were picked, so an abandoned game doesn't hold its model.
    static constexpr int PAUSE_TIMEOUT_MS = 60000;
    // And a game nobody has pressed a button in for this long ends the same
    // way, paused or not: one waiting for its first move, or walked away
    // from part way through, would otherwise hold its model for good.
    static constexpr int IDLE_TIMEOUT_MS = 120000;
    bool untouched() const {
        return std::chrono::steady_clock::now() - lastPress >= std::chrono::milliseconds(IDLE_TIMEOUT_MS);
    }
    // A cheat code was entered. Presses arrive on another thread, so this
    // only raises a flag: a game with levels takes it with takeCheat() in its
    // own update() and jumps to its last level (for an endless game, where
    // it is at its hardest) or the next one. The others never look.
    static constexpr int CHEAT_LAST_LEVEL = 1, CHEAT_NEXT_LEVEL = 2;
    void requestCheat(int which) {
        cheatAt = std::chrono::steady_clock::now();
        cheatPending.store(which);
    }

protected:
    // 0, or a CHEAT_ value, once. A code the game didn't take within a second
    // (it was over, or between games) is dropped, so it can't fire later.
    int takeCheat() {
        const int which = cheatPending.exchange(0);
        return which && std::chrono::steady_clock::now() - cheatAt.load() < std::chrono::seconds(1) ? which : 0;
    }
    // One frame while paused: draws the menu, or, once the menu has sat
    // untouched for PAUSE_TIMEOUT_MS or the game for IDLE_TIMEOUT_MS, clears
    // the model and ends the effect.
    int32_t updatePaused();
    void drawPauseMenu();
    virtual void handlePauseInput(const std::string &button);

    std::atomic<bool> paused{false};
    PauseMenu pauseMenu;
    std::atomic<bool> exitWanted{false};
    std::atomic<bool> restartWanted{false};
    std::atomic<int> cheatPending{0};
    std::atomic<std::chrono::steady_clock::time_point> cheatAt{};
    // When the menu was opened or last moved; updatePaused() times out from it.
    std::chrono::steady_clock::time_point pauseTouched;
    bool pauseTimedOut = false;
    // The last press of any button, from menuButton(); the game's start
    // until there is one.
    std::chrono::steady_clock::time_point lastPress = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point lastFrameTime = std::chrono::steady_clock::now();
    bool firstFrame = true;
};

#endif
