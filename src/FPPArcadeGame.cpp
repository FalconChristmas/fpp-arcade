#include <fpp-pch.h>

// The games' shared code: a game and its running effect, and the letters
// they draw with. FPPArcade.cpp is the plugin: the commands, the web API and
// the controllers.

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstring>
#include <list>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "FPPArcade.h"
#include "ArcadeSound.h"

#include "common.h"
#include "log.h"

#include "overlays/PixelOverlayModel.h"
#include "overlays/PixelOverlay.h"

// The FPP Arcade Axis command's axes, in this order (see FPPArcadeGame::axis).
std::vector<std::string> AXIS({
    "Up -> Down", "Left -> Right", "Down -> Up", "Right -> Left"
});

FPPArcadeGame::FPPArcadeGame(Json::Value &c) : modelName(c["model"].asString()), config(c), idx(0) {
}

static const std::string TITLE_EFFECT = "ArcadeTitle";

bool FPPArcadeGame::isRunning() {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m != nullptr) {
        // Held while the effect is looked at: FPP deletes an effect that has
        // finished under this lock, on its own thread.
        std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
        // The title (GameTitleEffect) is one of ours too, but it isn't the
        // game being played: Select keeps stepping through titles over it.
        RunningEffect *re = m->getRunningEffect();
        FPPArcadeGameEffect *effect = dynamic_cast<FPPArcadeGameEffect*>(re);
        if (effect && re->name() != TITLE_EFFECT) {
            return true;
        }
    }
    return false;
}

int arcadeToInt(const std::string &v, int def) {
    try {
        return std::stoi(v);
    } catch (...) {
        return def;   // blank or junk in the config must not throw out of loading or a press
    }
}
float arcadeToFloat(const std::string &v, float def) {
    try {
        const float f = std::stof(v);
        return std::isfinite(f) ? f : def;
    } catch (...) {
        return def;
    }
}

int FPPArcadeGame::findIntOption(const std::string &s, int def) {
    return arcadeToInt(findOption(s, ""), def);
}
float FPPArcadeGame::findFloatOption(const std::string &s, float def) {
    return arcadeToFloat(findOption(s, ""), def);
}

void FPPArcadeGameEffect::beginFrame() {
    model->setOverlayBufferDirty(false);
}
void FPPArcadeGameEffect::endFrame() {
    model->setOverlayBufferDirty(true);
}

int arcadeGameScale(PixelOverlayModel *m, int setting) {
    int w = 0, h = 0;
    m->getSize(w, h);
    int s = setting > 0 ? setting : std::max(1, std::min(w / 60, h / 25));
    while (s > 1 && (w / s < 24 || h / s < 12)) {
        --s;
    }
    return s;
}

int FPPArcadeGameEffect::gameScaleFor(int pixelScale, int minW, int minH, int &ledsW, int &ledsH) const {
    model->getSize(ledsW, ledsH);
    int s = std::max(1, pixelScale);
    while (s > 1 && (ledsW / s < minW || ledsH / s < minH)) {
        --s;
    }
    return s;
}
void FPPArcadeGameEffect::useGameScale(int gameW, int gameH, int s) {
    if (s > 1) {
        setPlayfield(gameW, gameH, s);
        textScaleMin = s;
    }
}

// A game's sounds belong to its model, so the same game on another model
// keeps its own when this one pauses or stops.
void FPPArcadeGameEffect::sfx(const std::string &game, const std::string &name, float gain) {
    ArcadeSound::play(model->getName(), game, name, gain);
}

void FPPArcadeGameEffect::sfxStop(const std::string &game) {
    ArcadeSound::stopAll(model->getName(), game);
}

void FPPArcadeGameEffect::textBox(const std::vector<std::string> &lines, int r, int g, int b) {
    // Letters 2, 3... times the size on a model of 120 x 50 or more, as the
    // titles are (GameTitleEffect::textScale), where they fit.
    int scl = fitTextScale(lines, std::max(textScaleMin, std::min(model->getWidth() / 60, model->getHeight() / 25)));
    // And no bigger than shows every line: GAME OVER without the score is worse than small.
    while (scl > 1 && (int)lines.size() * 6 - 1 > model->getHeight() / scl) {
        --scl;
    }
    const int W = model->getWidth() / scl, H = model->getHeight() / scl;   // in letter pixels
    // On a model too short for every line even at the smallest size (three
    // need 17 rows), they take turns, as many at a time as fit: GAME OVER,
    // then the score.
    const int fit = std::max(1, (H + 1) / 6);
    int first = 0;
    if ((int)lines.size() > fit) {
        const int pages = ((int)lines.size() + fit - 1) / fit;
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
        first = (int)((ms / 1500) % pages) * fit;
    }
    const int n = std::min<int>((int)lines.size() - first, fit);
    size_t longest = 1;
    for (int k = 0; k < n; ++k) {
        longest = std::max(longest, lines[first + k].size());
    }
    const int w = (int)longest * 4 + 1, h = n * 6 + 1;
    const int x0 = std::max(0, (W - w) / 2), y0 = std::max(0, (H - h) / 2);
    for (int y = y0 * scl; y < std::min(model->getHeight(), (y0 + h) * scl); ++y) {
        for (int x = x0 * scl; x < std::min(model->getWidth(), (x0 + w) * scl); ++x) {
            model->setOverlayPixelValue(x, y, 0, 0, 0);
        }
    }
    PanelTransform pt(this);
    for (int k = 0; k < n; ++k) {
        outputString(lines[first + k], centerTextX(lines[first + k], scl), y0 + 1 + k * 6, r, g, b, scl);
    }
}

bool FPPArcadeGame::takeExitRequest() {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m == nullptr) {
        return false;
    }
    std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
    FPPArcadeGameEffect *effect = dynamic_cast<FPPArcadeGameEffect *>(m->getRunningEffect());
    return effect && effect->takeExit();
}
bool FPPArcadeGame::takeRestartRequest() {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m == nullptr) {
        return false;
    }
    std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
    FPPArcadeGameEffect *effect = dynamic_cast<FPPArcadeGameEffect *>(m->getRunningEffect());
    return effect && effect->takeRestart();
}

class ClearRunningEffect : public RunningEffect {
public:
    ClearRunningEffect(PixelOverlayModel *m) : RunningEffect(m) {}
    
    const std::string &name() const override {
        static std::string NAME = "Clear";
        return NAME;
    }
    
    virtual int32_t update() override {
        if (calledOnce) {
            model->setState(PixelOverlayState(PixelOverlayState::PixelState::Disabled));
            return 0;
        }
        model->clearOverlayBuffer();
        model->flushOverlayBuffer();
        calledOnce = true;
        return -1;
    }
    bool calledOnce = false;
};

void FPPArcadeGame::stop() {
    ArcadeSound::stopAll(modelName);   // the game's, and the pause menu's
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m != nullptr) {
        m->setRunningEffect(new ClearRunningEffect(m), 10);
    }
}
// Synchronously drop this plugin's effect from the model, for when the library
// is about to go away and a ClearRunningEffect would never get to run. Only an
// effect this plugin created is removed - the model may be running someone
// else's - and the model is disabled afterwards so the last game frame is not
// left lit.
void FPPArcadeGame::clearEffect() {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m == nullptr) {
        return;
    }
    bool cleared = false;
    {
        std::unique_lock<std::recursive_mutex> l(m->getRunningEffectMutex());
        RunningEffect *e = m->getRunningEffect();
        if (dynamic_cast<FPPArcadeGameEffect*>(e) || dynamic_cast<ClearRunningEffect*>(e)) {
            m->clearRunningEffect();
            cleared = true;
        }
    }
    // Outside effectLock: setState() can wait on the output thread.
    if (cleared) {
        m->setState(PixelOverlayState(PixelOverlayState::PixelState::Disabled));
    }
}
std::string FPPArcadeGame::fromController(const std::string &button, const std::string &joystickName) {
    if (!joystickName.ends_with("2") || !secondControllerPlays()) {
        return button;
    }
    const size_t dash = button.rfind(" - ");
    if (dash == std::string::npos) {
        return button;
    }
    const std::string name = button.substr(0, dash);
    if (name == "Start" || name == "Select") {
        return button;
    }
    if (button.ends_with(" - Pressed")) {
        PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
        if (m != nullptr) {
            std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
            FPPArcadeGameEffect *effect = dynamic_cast<FPPArcadeGameEffect *>(m->getRunningEffect());
            if (effect != nullptr && effect->isPaused()) {
                return button;
            }
        }
    }
    return name + " 2" + button.substr(dash);
}

std::atomic<bool> FPPArcadeGame::cheatCodes{true};

// Two codes, entered while a game is being played (not on its pause menu),
// each press within 2 seconds of the last:
//   Up Up Down Down Left Right Left Right B A Start: the last level, or
//     where an endless game is at its hardest
//   Up Up Down Down Left Right Left Right A B Start: the next level
// The directions play as usual. The B, A and Start that finish a code are
// kept from the game, so they don't fire, drop a Stacker row or pause it.
// A second player's presses, marked by fromController(), don't count.
bool FPPArcadeGame::cheatInput(const std::string &button) {
    struct Code {
        const char *first, *second;
        int cheat;
        const char *what;
    };
    static const Code CODES[] = {
        { "B Button", "A Button", FPPArcadeGameEffect::CHEAT_LAST_LEVEL, "last level" },
        { "A Button", "B Button", FPPArcadeGameEffect::CHEAT_NEXT_LEVEL, "next level" },
    };
    static const char *const DIRS[] = { "Up", "Up", "Down", "Down", "Left", "Right", "Left", "Right" };
    static constexpr size_t LENGTH = std::size(DIRS) + 3;
    const size_t dash = button.find(" - ");
    if (dash == std::string::npos) {
        return false;
    }
    const std::string name = button.substr(0, dash);
    if (button.compare(dash, std::string::npos, " - Pressed") != 0) {
        cheatHeld.erase(name);
        return false;
    }
    if (!cheatCodes) {
        return false;
    }
    // A direction still held is an axis sending its position again, not a
    // second press. Start's release never gets here, and it doesn't repeat.
    if (name != "Start" && !cheatHeld.insert(name).second) {
        return false;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now - cheatAt > std::chrono::milliseconds(2000)) {
        cheatHist.clear();   // too slow between presses: start over
    }
    cheatAt = now;
    cheatHist.push_back(name);
    if (cheatHist.size() > LENGTH) {
        cheatHist.erase(cheatHist.begin());
    }
    for (const Code &c : CODES) {
        std::vector<std::string> full(std::begin(DIRS), std::end(DIRS));
        full.push_back(c.first);
        full.push_back(c.second);
        full.push_back("Start");
        // Do the latest presses finish this code, or have they got as far
        // as its first button, past the directions?
        for (size_t k = std::min(full.size(), cheatHist.size()); k > std::size(DIRS); --k) {
            if (!std::equal(full.begin(), full.begin() + k, cheatHist.end() - k)) {
                continue;
            }
            PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
            if (m == nullptr) {
                return false;
            }
            std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
            FPPArcadeGameEffect *effect = dynamic_cast<FPPArcadeGameEffect *>(m->getRunningEffect());
            if (!effect || effect->isPaused()) {
                cheatHist.clear();
                return false;   // the menu's buttons are the menu's
            }
            if (k < full.size()) {
                return true;   // partway: keep this A or B from the game
            }
            cheatHist.clear();
            LogInfo(VB_PLUGIN, "FPP Arcade: cheat code (%s) on %s\n", c.what, modelName.c_str());
            effect->requestCheat(c.cheat);
            return true;
        }
    }
    return false;
}

//default behavior will map the axis directions to button presses
void FPPArcadeGame::axis(const std::string &axis, int value, const std::string &joystickName) {
    std::string btn = "";
    std::array<int, 2> &last = lastValues[joystickName];   // zeroes the first time
    if (axis == AXIS[2]) { // DOWN->UP
        if (value == 0 && last[0] < 0) {
            btn = "Down - Released";
        } else if (value == 0 && last[0] > 0) {
            btn = "Up - Released";
        } else if (value != 0) {
            btn = value > 0 ? "Up - Pressed" : "Down - Pressed";
        }
        last[0] = value;
    } else if (axis == AXIS[1]) { // left -> right
        if (value == 0 && last[1] < 0) {
            btn = "Left - Released";
        } else if (value == 0 && last[1] > 0) {
            btn = "Right - Released";
        } else if (value != 0) {
            btn = value > 0 ? "Right - Pressed" : "Left - Pressed";
        }
        last[1] = value;
    } else if (axis == AXIS[0]) { // up -> down
        if (value == 0 && last[0] < 0) {
            btn = "Up - Released";
        } else if (value == 0 && last[0] > 0) {
            btn = "Down - Released";
        } else if (value != 0) {
            btn = value < 0 ? "Up - Pressed" : "Down - Pressed";
        }
        last[0] = value;
    } else if (axis == AXIS[3]) { // right -> left
        if (value == 0 && last[1] < 0) {
            btn = "Right - Released";
        } else if (value == 0 && last[1] > 0) {
            btn = "Left - Released";
        } else if (value != 0) {
            btn = value < 0 ? "Right - Pressed" : "Left - Pressed";
        }
        last[1] = value;
    }
    if (btn != "") {
        if (joystickName != "" && wantsJoystickName()) {
            btn += "|" + joystickName;
        } else {
            btn = fromController(btn, joystickName);
        }
        // As arcadeButton(): letting go of a stick never starts a game.
        if (btn.find(" - Released") != std::string::npos && !isRunning()) {
            cheatInput(btn);   // it is still let go of, for the next game's codes
            return;
        }
        if (isRunning()) {
            cheatInput(btn);   // directions only, so nothing here is kept from the game
        }
        button(btn);
    }
}


std::string FPPArcadeGame::findOption(const std::string &s, const std::string &def) {
    if (config.isMember("options")) {
        for (int x = 0; x < config["options"].size(); x++) {
            if (config["options"][x]["name"].asString() == s) {
                return config["options"][x]["value"].asString();
            }
        }
    }
    if (config.isMember(s)) {
        return config[s].asString();
    }
    return def;
}


static const std::map<uint8_t, std::vector<uint8_t>> LETTERS = {
    {'G', {1, 1, 1, 1, 0, 0, 1, 0, 0, 1, 0, 1, 1, 1, 1}},
    {'A', {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 0, 1}},
    {'M', {1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1}},
    {'E', {1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1}},
    {'F', {1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0}},
    {'O', {1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1}},
    {'V', {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 0}},
    {'R', {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1}},
    {'T', {1, 1, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0}},
    {'S', {1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1}},
    {'P', {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0}},
    {'B', {1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 0, 1, 1, 1, 1}},
    {'K', {1, 0, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1}},
    {'L', {1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 1, 1}},
    {'C', {0, 1, 1, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 1, 1}},
    {'D', {1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 0}},
    {'J', {0, 0, 1, 0, 0, 1, 0, 0, 1, 1, 0, 1, 1, 1, 1}},
    {'Q', {0, 1, 0, 1, 0, 1, 1, 0, 1, 1, 1, 0, 0, 1, 1}},
    {'X', {1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 1, 0, 1}},
    {'Z', {1, 1, 1, 0, 0, 1, 0, 1, 0, 1, 0, 0, 1, 1, 1}},
    {'H', {1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 0, 1}},

    {'Y', {1, 0, 1, 1, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0}},
    {'U', {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1}},
    {'W', {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1}},
    {'I', {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0}},
    {'N', {1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1}},   // an arch: solid, it read as a thick H

    
    {'0', {1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1}},
    {'1', {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0}},
    {'2', {1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1}},
    {'3', {1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1}},
    {'4', {1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0, 1}},
    {'5', {1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1}},
    {'6', {1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1}},
    {'7', {1, 1, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}},
    {'8', {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1}},
    {'9', {1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0, 1}},

    {':', {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {'!', {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0}},
    {'.', {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0}},
    {',', {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0}},
    {'-', {0, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0}},
    {'\'', {0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}}
};

// Letters drawn twice the size or more have room for more detail than the 3x5
// grid: these are 6x10 versions, scaled from there instead. Only the letters
// that need it; the rest are the 3x5 ones scaled up. One may be 7 wide (W),
// running one LED into the gap before the next letter.
static const std::map<char, std::array<const char *, 10>> LETTERS_2X = {
    // N with its diagonal stepping down through the middle
    {'N', {"XX..XX", "XX..XX", "XXX.XX", "XXXXXX", "XXXXXX", "XXXXXX", "XXXXXX", "XX.XXX", "XX..XX", "XX..XX"}},
    // D with rounded corners
    {'D', {"XXXX..", "XXXXX.", "XX..XX", "XX..XX", "XX..XX", "XX..XX", "XX..XX", "XX..XX", "XXXXX.", "XXXX.."}},
    // W with a centre stroke, seven wide so the stroke can be one LED
    {'W', {"XX...XX", "XX...XX", "XX...XX", "XX...XX", "XX.X.XX", "XXXXXXX", "XXXXXXX", "XXX.XXX", "XX...XX", "XX...XX"}},
    // G with a bar in from the right: without one it read as a C
    {'G', {"XXXXXX", "XXXXXX", "XX....", "XX....", "XX.XXX", "XX.XXX", "XX..XX", "XX..XX", "XXXXXX", "XXXXXX"}},
    // V tapering over its lower half rather than two bars and a point
    {'V', {"XX..XX", "XX..XX", "XX..XX", "XX..XX", "XX..XX", "XX..XX", ".XXXX.", ".XXXX.", "..XX..", "..XX.."}},
};

bool arcadeGlyphScaled(char c, int px, int py, int scl) {
    if (scl >= 2) {
        auto it = LETTERS_2X.find(c);
        if (it != LETTERS_2X.end()) {
            const int hx = px * 2 / scl, hy = py * 2 / scl;
            return hx >= 0 && hy >= 0 && hy < 10 && hx < (int)strlen(it->second[hy]) && it->second[hy][hx] == 'X';
        }
    }
    return scl >= 1 && px < 3 * scl && arcadeGlyph(c, px / scl, py / scl);
}

int arcadeGlyphWidth(char c, int scl) {
    if (scl >= 2) {
        auto it = LETTERS_2X.find(c);
        if (it != LETTERS_2X.end()) {
            return (int)strlen(it->second[0]) * scl / 2;
        }
    }
    return 3 * scl;
}

bool arcadeGlyph(char c, int x, int y) {
    if (x < 0 || x > 2 || y < 0 || y > 4) {
        return false;
    }
    auto it = LETTERS.find((uint8_t)c);
    return it != LETTERS.end() && it->second.size() == 15 && it->second[y * 3 + x];
}

class Letter {
public:
    Letter(int l) {
        data.assign(15, 0);
        set(l);
    }
    
    uint8_t get(int x, int y) {
        return data[y * 3 + x];
    }
    void set(int x, int y, uint8_t d) {
        data[y * 3 + x] = d;
    }
private:
    void set(int l) {
        auto it = LETTERS.find(l);
        if (it != LETTERS.end()) {
            data = it->second;
        }
        if (data.size() != 15) {
            data.assign(15, 0);
        }
    }
    
    std::vector<uint8_t> data;
};
// Every game and title on a model keeps the sound output open (see ArcadeSound::hold).
FPPArcadeGameEffect::FPPArcadeGameEffect(PixelOverlayModel *m) : RunningEffect(m), scale(1), offsetX(0), offsetY(0) {
    ArcadeSound::hold(true);
}
FPPArcadeGameEffect::~FPPArcadeGameEffect() {
    ArcadeSound::hold(false);
}
void FPPArcadeGameEffect::outputPixel(int x, int y, int r, int g, int b, int scl) {
    if (scl == -1) {
        scl = scale;
    }
    x *= scl;
    x += offsetX;
    y *= scl;
    y += offsetY;
    for (int nx = 0; nx < scl; nx++) {
        for (int ny = 0; ny < scl; ny++) {
            model->setOverlayPixelValue(x + nx, y + ny, r, g, b);
        }
    }
}
void FPPArcadeGameEffect::outputLetter(int x, int y, char l, int r, int g, int b, int scl) {
    if (scl == -1) {
        scl = scale;
    }
    if (scl >= 2) {
        // Panel pixel by panel pixel, so the larger letters get their detail.
        const int x0 = x * scl + offsetX, y0 = y * scl + offsetY;
        const int w = arcadeGlyphWidth(l, scl);
        for (int py = 0; py < 5 * scl; py++) {
            for (int px = 0; px < w; px++) {
                if (arcadeGlyphScaled(l, px, py, scl)) {
                    model->setOverlayPixelValue(x0 + px, y0 + py, r, g, b);
                }
            }
        }
        return;
    }
    Letter letter(l);
    for (int nx = 0; nx < 3; nx++) {
        for (int ny = 0; ny < 5; ny++) {
            if (letter.get(nx, ny)) {
                outputPixel(x + nx, y + ny, r, g, b, scl);
            }
        }
    }
}
void FPPArcadeGameEffect::outputString(const std::string &s, int x, int y, int r, int g, int b, int scl) {
    for (auto ch : s) {
        outputLetter(x, y, ch, r, g, b, scl);
        x += 4;
    }
}

int FPPArcadeGameEffect::fitTextScale(const std::vector<std::string> &lines, int want, int widthPx) const {
    if (widthPx <= 0) {
        widthPx = model->getWidth();
    }
    size_t longest = 1;
    for (const auto &l : lines) {
        longest = std::max(longest, l.size());
    }
    // Letters are 3 pixels wide with a 1 pixel gap, and no gap after the last.
    const int textW = (int)longest * 4 - 1;
    return std::max(1, std::min(want, widthPx / textW));
}

FPPArcadeGameEffect::PanelTransform::PanelTransform(FPPArcadeGameEffect *eff)
    : e(eff), s(eff->scale), ox(eff->offsetX), oy(eff->offsetY), w(eff->pfW), h(eff->pfH) {
    e->scale = 1;
    e->offsetX = 0;
    e->offsetY = 0;
    e->pfW = e->model->getWidth();
    e->pfH = e->model->getHeight();
}
FPPArcadeGameEffect::PanelTransform::~PanelTransform() {
    e->scale = s;
    e->offsetX = ox;
    e->offsetY = oy;
    e->pfW = w;
    e->pfH = h;
}

void FPPArcadeGameEffect::setPlayfield(int logicalW, int logicalH, int scl) {
    if (scl < 1) {
        scl = 1;
    }
    const int maxW = std::max(1, model->getWidth() / scl);
    const int maxH = std::max(1, model->getHeight() / scl);
    // 0 = fill the panel. Oversized values are clamped rather than honoured so a
    // playfield can never be drawn partly off the model.
    pfW = (logicalW <= 0 || logicalW > maxW) ? maxW : logicalW;
    pfH = (logicalH <= 0 || logicalH > maxH) ? maxH : logicalH;
    scale = scl;
    offsetX = std::max(0, (model->getWidth()  - pfW * scl) / 2);
    offsetY = std::max(0, (model->getHeight() - pfH * scl) / 2);
}

double FPPArcadeGameEffect::consumeElapsedMs(double fallbackMs, double maxClampMs) {
    auto now = std::chrono::steady_clock::now();
    double elapsed = std::chrono::duration<double, std::milli>(now - lastFrameTime).count();
    lastFrameTime = now;
    if (firstFrame) {
        firstFrame = false;
        return fallbackMs;
    }
    if (elapsed <= 0.0) {
        elapsed = fallbackMs;
    }
    if (maxClampMs > 0.0) {
        elapsed = std::min(elapsed, maxClampMs);
    }
    return elapsed;
}

void FPPArcadeGameEffect::resetFrameTimer() {
    firstFrame = true;
    lastFrameTime = std::chrono::steady_clock::now();
}

void FPPArcadeGameEffect::drawUnderline(int x, int y, int length, int r, int g, int b, int scl) {
    if (scl == -1) {
        scl = scale;
    }
    // Letters are 5 rows tall (logical). Draw the underline on the row immediately
    // below the letters so it doesn't overlap the characters.
    const int letterHeight = 5;
    for (int i = 0; i < length * 4; i++) {
        outputPixel(x + i, y + letterHeight, r, g, b, scl);
    }
}

int FPPArcadeGameEffect::centerTextX(const std::string &s, int scl) {
    if (scl == -1) {
        scl = scale == 0 ? 1 : scale;
    }
    // Centre within the playfield, not the panel. The returned x is a playfield
    // coordinate that outputPixel() then shifts by offsetX, so measuring against
    // the model here would add the centring offset twice and push text off to
    // one side whenever the playfield is smaller than the matrix.
    // pfW counts cells at `scale`, but the caller centres in units of `scl`
    // (the pause menu, for instance, draws at its own scale). Convert through
    // pixels so the two never disagree.
    const int pixelsWide = pfW > 0 ? (pfW * std::max(1, scale)) : model->getWidth();
    int gridWidth = std::max(1, pixelsWide / scl);
    int textWidth = static_cast<int>(s.size()) * 4;
    int x = (gridWidth - textWidth) / 2;
    if (x < 0) {
        x = 0;
    }
    return x;
}

// Both ways of choosing a pause-menu entry (Start, or A/B/Fire) land here.
void FPPArcadeGameEffect::activatePauseSelection() {
    switch (pauseMenu.getSelectedOption()) {
    case PauseMenuOption::Exit:
        // Only a flag here: the plugin stops the game once this press has
        // been handled (FPPArcadeGame::takeExitRequest), never from inside
        // the game's own button(). The menu stays up until then.
        exitWanted.store(true);
        break;
    case PauseMenuOption::Restart:
        restart();
        break;
    default:
        resume();
        break;
    }
}

void FPPArcadeGameEffect::drawPauseMenu() {
    static const char *const ITEMS[] = {"RESUME", "RESTART", "EXIT"};   // as in PauseMenuOption
    constexpr int N = 3;
    // As big as fits: RESTART across, and the three lines with a row between
    // them (17 rows of letter pixels) down.
    const int scl = fitTextScale({ITEMS[0], ITEMS[1], ITEMS[2]}, std::max(1, model->getHeight() / 17));

    // Darken what the game last drew. It isn't redrawn while paused, so over
    // a few frames it fades to black behind the menu.
    for (int y = 0; y < model->getHeight(); y++) {
        for (int x = 0; x < model->getWidth(); x++) {
            int r, g, b;
            model->getOverlayPixelValue(x, y, r, g, b);
            model->setOverlayPixelValue(x, y, r / 3, g / 3, b / 3);
        }
    }

    // The menu covers the whole model, so it centres on that and not on the
    // game's playfield.
    PanelTransform pt(this);
    const int letterHeight = 5;
    const int gridRows = std::max(1, model->getHeight() / scl);
    const int selected = (int)pauseMenu.getSelectedOption();
    if (gridRows < N * letterHeight + (N - 1)) {
        // Too short for three lines (16 rows): the selected entry alone,
        // which Up and Down change.
        const std::string text = ITEMS[selected];
        outputString(text, centerTextX(text, scl), std::max(0, (gridRows - letterHeight) / 2), 255, 255, 255, scl);
        return;
    }
    // The entries, 5 rows of letters each with a gap between them: two rows
    // where there's room, one where there isn't.
    const int spacing = std::clamp((gridRows - N * letterHeight) / (N - 1), 1, 2);
    const int top = std::max(0, (gridRows - (N * letterHeight + (N - 1) * spacing)) / 2);
    for (int i = 0; i < N; ++i) {
        const std::string text = ITEMS[i];
        const int y = top + i * (letterHeight + spacing);
        outputString(text, centerTextX(text, scl), y, 255, 255, 255, scl);
        if (i == selected) {
            // The underline, on the row just beneath the letters.
            drawUnderline(centerTextX(text, scl), y, (int)text.length(), 255, 255, 255, scl);
        }
    }
}

bool FPPArcadeGameEffect::menuButton(const std::string &button) {
    if (button.find(" - Pressed") == std::string::npos && button != "Start" && button != "Fire") {
        return false;
    }
    lastPress = std::chrono::steady_clock::now();
    const bool isStart = button == "Start - Pressed" || button == "Start";
    if (!paused) {
        // The press that created a game is passed on to it by some games
        // before it is on the model: that Start began the game, so it
        // doesn't also pause it.
        if (isStart && model->getRunningEffect() == this) {
            // The game's own sounds stop, and the menu's plays.
            sfxStop(ArcadeSound::folderFor(name()));   // "MazeChase" -> mazechase
            sfx("arcade", "Pause");
            pause();
            return true;
        }
        return false;
    }
    pauseTouched = std::chrono::steady_clock::now();   // someone's at the menu
    const bool isActivate = button == "A Button - Pressed" || button == "B Button - Pressed" ||
                            button == "Fire - Pressed" || button == "Fire" || button == "Fire Button - Pressed";
    if (isStart || isActivate) {
        activatePauseSelection();
    } else {
        handlePauseInput(button);
    }
    return true;
}

void FPPArcadeGameEffect::handlePauseInput(const std::string &button) {
    if (button == "Up - Pressed" || button == "Left - Pressed") {
        pauseMenu.moveUp();
    } else if (button == "Down - Pressed" || button == "Right - Pressed") {
        pauseMenu.moveDown();
    }
}

void FPPArcadeGameEffect::pause() {
    exitWanted.store(false);
    restartWanted.store(false);
    pauseMenu.reset();   // Resume selected
    pauseTouched = std::chrono::steady_clock::now();
    pauseTimedOut = false;
    paused = true;
}

int32_t FPPArcadeGameEffect::updatePaused() {
    if (pauseTimedOut) {
        // As ClearRunningEffect: the cleared frame has gone out, so let the
        // model go. Returning 0 has FPP delete this effect.
        model->setState(PixelOverlayState(PixelOverlayState::PixelState::Disabled));
        return 0;
    }
    const bool idle = !paused;   // here only because untouched()
    if (idle || std::chrono::steady_clock::now() - pauseTouched >= std::chrono::milliseconds(PAUSE_TIMEOUT_MS)) {
        LogInfo(VB_PLUGIN, "FPP Arcade: %s left %s, ending it\n", name().c_str(), idle ? "untouched" : "paused");
        model->clearOverlayBuffer();
        model->flushOverlayBuffer();
        pauseTimedOut = true;
        return -1;
    }
    drawPauseMenu();
    model->flushOverlayBuffer();
    return 50;
}

void FPPArcadeGameEffect::resume() {
    sfx("arcade", "Unpause");   // shared by every game, in sounds/arcade
    paused = false;
    resetFrameTimer();
}

void FPPArcadeGameEffect::restart() {
    // The menu stays up until the plugin has replaced this effect.
    restartWanted.store(true);
}

class GameTitleEffect : public FPPArcadeGameEffect {
public:
    // twoPlayers: the game's Two Players setting (FPPArcadeGame::twoPlayersOption()).
    GameTitleEffect(PixelOverlayModel *m, const std::string &titleText, int twoPlayers = 1)
        : FPPArcadeGameEffect(m), title(titleText), gameName(titleText) {
        // A line for the second player is "2|" then how they join on a
        // shared controller, "|", and with a controller of their own; with
        // Two Players off it is left out.
        auto it = HOW_TO.find(gameName);
        if (it != HOW_TO.end()) {
            for (const std::string &line : it->second) {
                if (line.rfind("2|", 0) != 0) {
                    howTo.push_back(line);
                } else if (twoPlayers != 0) {
                    const size_t bar = line.find('|', 2);
                    howTo.push_back(twoPlayers == 2 ? line.substr(bar + 1) : line.substr(2, bar - 2));
                }
            }
        }
        std::string upper;
        upper.reserve(title.size());
        for (char ch : title) {
            upper.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
        }
        title.swap(upper);
        shownAt = std::chrono::steady_clock::now();
    }

    const std::string &name() const override {
        return TITLE_EFFECT;
    }

    // A title nobody starts or changes clears after TIMEOUT_MS, handing the
    // model back to what was there before.
    static constexpr int TIMEOUT_MS = 10000;

    int32_t update() override {
        if (clearing) {
            model->setState(PixelOverlayState(PixelOverlayState::PixelState::Disabled));
            return 0;
        }
        if (std::chrono::steady_clock::now() - shownAt >= std::chrono::milliseconds(TIMEOUT_MS)) {
            model->clearOverlayBuffer();
            model->flushOverlayBuffer();
            clearing = true;
            return -1;
        }
        model->clearOverlayBuffer();
        // The title, then how to start, then the game's controls, then the
        // title again until it times out.
        const auto shown = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - shownAt).count();
        bool drawn = false;
        if (shown >= 3000 && shown < 5500) {
            drawn = drawPage({"PRESS START", "SELECT: NEXT"}, 255, 220, 0) || drawPage({"PRESS START"}, 255, 220, 0);
        } else if (shown >= 5500 && shown < 9000) {
            drawn = !howTo.empty() && drawPage(howTo, 120, 200, 255);
        }
        if (!drawn) {
            drawTitle();
        }
        model->flushOverlayBuffer();
        return scrolling ? 50 : 100;
    }

private:
    // How big the title pages' letters are: the 3x5 ones, which on a panel
    // of 128 x 64 or more are a line of specks from across the yard, so
    // there they're drawn at 2, 3... times the size. 1 on anything under
    // 120 x 50.
    int textScale() const {
        return std::max(1, std::min(model->getWidth() / 60, model->getHeight() / 25));
    }

    void drawTitle() {
        const int scl = textScale();
        const int rows = model->getHeight() / scl;
        const int gridW = std::max(1, model->getWidth() / scl);
        // A title wider than the model goes one word per line, so "ASTEROID
        // ORBIT" still reads on a 30-wide half of the matrix.
        std::vector<std::string> lines;
        if ((int)title.size() * 4 - 1 > gridW && title.find(' ') != std::string::npos) {
            size_t start = 0;
            while (start <= title.size()) {
                size_t sp = title.find(' ', start);
                if (sp == std::string::npos) {
                    sp = title.size();
                }
                if (sp > start) {
                    lines.push_back(title.substr(start, sp - start));
                }
                start = sp + 1;
            }
        } else {
            lines.push_back(title);
        }
        // A word that still doesn't fit can lose a column or two of its gaps
        // (below), but any more than that - DEFENDERS on a 30-wide half,
        // BREAKOUT on 16 LEDs - ran the letters into each other. There, and
        // where the lines are too many for the height, the whole title goes
        // by on one line instead, right to left.
        bool scroll = (int)lines.size() * 6 - 1 > rows && (int)title.size() * 4 - 1 > gridW;
        for (const auto &l : lines) {
            scroll = scroll || (int)l.size() * 4 - 1 > gridW + 2;
        }
        if (scroll) {
            scrolling = true;
            const auto shown = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - shownAt).count();
            const int textW = (int)title.size() * 4 - 1;
            // Starts with its first letters on, a third of the way in, and comes round again.
            const int x0 = gridW * 2 / 3 - (int)((shown / 60) % (textW + gridW * 2 / 3 + 2));
            const int y0 = std::max(0, (rows - 5) / 2);
            for (size_t k = 0; k < title.size(); ++k) {
                const int x = x0 + (int)k * 4;
                if (x >= 0 && x + 3 <= gridW) {
                    outputLetter(x, y0, title[k], 255, 255, 255, scl);
                } else if (x > -3 && x < gridW) {
                    // Part of a letter, at an edge: only the columns on the model.
                    Letter letter(title[k]);
                    for (int nx = 0; nx < 3; nx++) {
                        for (int ny = 0; ny < 5 && x + nx >= 0 && x + nx < gridW; ny++) {
                            if (letter.get(nx, ny)) {
                                outputPixel(x + nx, y0 + ny, 255, 255, 255, scl);
                            }
                        }
                    }
                }
            }
            return;
        }
        scrolling = false;
        int y = std::max(0, (rows - ((int)lines.size() * 6 - 1)) / 2);
        for (const auto &l : lines) {
            if ((int)l.size() > 1 && (int)l.size() * 4 - 1 > gridW) {
                // Still a column or two too wide ("ASTEROID" is 31 on a
                // 30-wide half): close up some of the gaps rather than lose
                // the last letter off the edge.
                for (size_t k = 0; k < l.size(); ++k) {
                    outputLetter((int)(k * (gridW - 3) / (l.size() - 1)), y, l[k], 255, 255, 255, scl);
                }
            } else {
                outputString(l, centerTextX(l, scl), y, 255, 255, 255, scl);
            }
            y += 6;
        }
    }

    // Lines of small letters, centred; a line too wide for the model wraps,
    // as many words a line as fit ("A OR B:" / "LAUNCH" on a 30-wide half).
    // False, drawing nothing, if it all won't fit.
    bool drawPage(const std::vector<std::string> &page, int r, int g, int b) {
        const int scl = textScale();
        const int W = model->getWidth() / scl, H = model->getHeight() / scl;
        std::vector<std::string> lines;
        for (const auto &p : page) {
            if ((int)p.size() * 4 - 1 <= W) {
                lines.push_back(p);
                continue;
            }
            std::string line, word;
            for (size_t k = 0; k <= p.size(); ++k) {
                if (k == p.size() || p[k] == ' ') {
                    if (!word.empty()) {
                        if (!line.empty() && (int)(line.size() + 1 + word.size()) * 4 - 1 > W) {
                            lines.push_back(line);
                            line.clear();
                        }
                        line += (line.empty() ? "" : " ") + word;
                    }
                    word.clear();
                } else {
                    word += p[k];
                }
            }
            if (!line.empty()) {
                lines.push_back(line);
            }
        }
        const int blockH = (int)lines.size() * 6 - 1;
        if (lines.empty() || blockH > H) {
            return false;
        }
        for (const auto &l : lines) {
            if ((int)l.size() * 4 - 1 > W) {
                return false;
            }
        }
        int y = (H - blockH) / 2;
        for (const auto &l : lines) {
            outputString(l, centerTextX(l, scl), y, r, g, b, scl);
            y += 6;
        }
        return true;
    }

    // How to play each game, shown under its title: a few words a line, in
    // the 3x5 letters (15 to a line on a 60-wide wall).
    static inline const std::map<std::string, std::vector<std::string>> HOW_TO = {
        {"Tetris", {"ARROWS: MOVE", "UP OR A: TURN", "DOWN: FASTER"}},
        {"Pong", {"KEEP THE BALL", "IN PLAY", "FIRST TO 5 WINS"}},
        {"Snake", {"ARROWS: STEER", "2|A B: 2ND SNAKE|PAD 2: 2ND SNAKE"}},
        {"Breakout", {"ARROWS: MOVE", "A OR B: LAUNCH"}},
        {"Frogger", {"ARROWS: HOP", "A: FASTER", "B: SLOWER"}},
        {"Maze Chase", {"ARROWS: TURN", "EAT THE DOTS"}},
        {"Barrel Climb", {"ARROWS: WALK", "UP DOWN: CLIMB", "A: JUMP"}},
        {"Star Defenders", {"ARROWS: MOVE", "A: FIRE", "B: LASER"}},
        {"Asteroid Orbit", {"ARROWS: THRUST", "A: FIRE", "B: SHOCKWAVE"}},
        {"Stacker", {"ANY BUTTON:", "DROP THE ROW"}},
        {"Stick Bridge", {"HOLD TO GROW", "LET GO TO DROP"}},
        {"Sky Jump", {"UP: LAUNCH", "ARROWS: STEER", "2|A B: 2 PLAYERS|PAD 2: A RACE"}},
        {"Reindeer Run", {"UP: JUMP", "DOWN: DUCK", "2|A B: 2ND DEER|PAD 2: 2ND DEER"}},
        {"Road Race", {"UP DOWN: LANE", "RIGHT: FASTER", "2|A B: 2ND CAR|PAD 2: 2ND CAR"}},
        {"Snowball Fight", {"LEFT RIGHT WALK", "UP DOWN: AIM", "HOLD A: THROW"}},
        {"Flap", {"UP: FLAP", "2|A B: BLUE BIRD|PAD 2: BLUE"}},
        {"Light Memory", {"COPY THE LIGHTS", "ARROWS: PICK"}},
    };

    std::string title;
    std::string gameName;
    std::vector<std::string> howTo;   // this game's lines of HOW_TO, for its Two Players setting
    std::chrono::steady_clock::time_point shownAt;
    bool clearing = false;
    bool scrolling = false;   // the title is going by, so draw it more often
};

void arcadeShowTitle(FPPArcadeGame *game) {
    if (!game || game->isRunning()) {
        return;
    }
    PixelOverlayModel *model = PixelOverlayManager::INSTANCE.getModel(game->getModelName());
    if (!model) {
        return;
    }
    model->setState(PixelOverlayState(PixelOverlayState::PixelState::Enabled));
    model->setRunningEffect(new GameTitleEffect(model, game->getName(), game->twoPlayersOption()), 20);
    // Read the game's sounds now, while its title shows, so none is read
    // from disk while it is being played.
    const std::string folder = ArcadeSound::folderFor(game->getName());
    ArcadeSound::preload(folder);
    ArcadeSound::preload("arcade");
    ArcadeSound::stopAll(game->getModelName());
    ArcadeSound::play(game->getModelName(), folder, "GameSelected");
}

static bool titleShowing(FPPArcadeGame *game) {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(game->getModelName());
    if (m == nullptr) {
        return false;
    }
    std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
    RunningEffect *re = m->getRunningEffect();
    return re && re->name() == TITLE_EFFECT;
}

void arcadeButton(std::list<FPPArcadeGame *> &games, const std::string &pressed, const std::string &joystickName) {
    if (games.empty()) {
        return;
    }
    FPPArcadeGame *front = games.front();
    // What the press is to this game: a second controller's are the second
    // player's.
    const std::string button = front->fromController(pressed, joystickName);
    if (button == "Start - Released" || button == "Select - Released") {
        return;
    }
    if (button == "Select - Pressed") {
        // After its title has timed out, the first Select brings back the
        // game that's selected rather than skipping past it.
        if (!front->isRunning() && !titleShowing(front)) {
            arcadeShowTitle(front);
            return;
        }
        if (front->isRunning()) {
            front->stop();
        }
        games.pop_front();
        games.push_back(front);
        arcadeShowTitle(games.front());
        return;
    }
    // Letting go of a button never starts a game: not the button that picked
    // Exit on the pause menu, and not one held since the last game ended.
    if (!front->isRunning() && button.find(" - Released") != std::string::npos) {
        // It is still let go of, for the next game's codes: the A that
        // picked Exit on the pause menu is released after the game stopped.
        front->cheatInput(button);
        return;
    }
    // The buttons that finish a cheat code aren't the game's.
    if (front->isRunning() && front->cheatInput(button)) {
        return;
    }
    // Start starts the game from its title, or pauses it; anything else is
    // the game's.
    front->button(button);
    if (front->takeExitRequest()) {
        LogInfo(VB_PLUGIN, "FPP Arcade: %s exited from the pause menu\n", front->getName().c_str());
        front->stop();
    } else if (front->takeRestartRequest()) {
        front->stop();
        front->button("Start - Pressed");
    }
}
