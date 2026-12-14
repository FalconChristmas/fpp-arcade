#include <fpp-pch.h>

// The games' shared code: a game and its running effect, and the letters
// they draw with. FPPArcade.cpp is the plugin: the commands, the web API and
// the controllers.

#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "FPPArcade.h"

#include "common.h"
#include "log.h"

#include "overlays/PixelOverlayModel.h"
#include "overlays/PixelOverlay.h"

// The FPP Arcade Axis command's axes, in this order (see FPPArcadeGame::axis).
std::vector<std::string> AXIS({
    "Up -> Down", "Left -> Right", "Down -> Up", "Right -> Left"
});

FPPArcadeGame::FPPArcadeGame(Json::Value &c) : modelName(c["model"].asString()), config(c), idx(0) {
    lastValues[0] = 0; lastValues[1] = 0;
}

bool FPPArcadeGame::isRunning() {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m != nullptr) {
        FPPArcadeGameEffect *effect = dynamic_cast<FPPArcadeGameEffect*>(m->getRunningEffect());
        if (effect) {
            return true;
        }
    }
    return false;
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
//default behavior will map the axis directions to button presses
void FPPArcadeGame::axis(const std::string &axis, int value, const std::string &joystickName) {
    std::string btn = "";
    if (axis == AXIS[2]) { // DOWN->UP
        if (value == 0 && lastValues[0] < 0) {
            btn = "Down - Released";
        } else if (value == 0 && lastValues[0] > 0) {
            btn = "Up - Released";
        } else if (value != 0) {
            btn = value > 0 ? "Up - Pressed" : "Down - Pressed";
        }
        lastValues[0] = value;
    } else if (axis == AXIS[1]) { // left -> right
        if (value == 0 && lastValues[1] < 0) {
            btn = "Left - Released";
        } else if (value == 0 && lastValues[1] > 0) {
            btn = "Right - Released";
        } else if (value != 0) {
            btn = value > 0 ? "Right - Pressed" : "Left - Pressed";
        }
        lastValues[1] = value;
    } else if (axis == AXIS[0]) { // up -> down
        if (value == 0 && lastValues[0] < 0) {
            btn = "Up - Released";
        } else if (value == 0 && lastValues[0] > 0) {
            btn = "Down - Released";
        } else if (value != 0) {
            btn = value < 0 ? "Up - Pressed" : "Down - Pressed";
        }
        lastValues[0] = value;
    } else if (axis == AXIS[3]) { // right -> left
        if (value == 0 && lastValues[1] < 0) {
            btn = "Right - Released";
        } else if (value == 0 && lastValues[1] > 0) {
            btn = "Left - Released";
        } else if (value != 0) {
            btn = value < 0 ? "Right - Pressed" : "Left - Pressed";
        }
        lastValues[1] = value;
    }
    if (btn != "") {
        if (joystickName != "") {
            btn += "|" + joystickName;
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
    {'O', {1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1}},
    {'V', {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 0, 1, 0}},
    {'R', {1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 0, 1, 0, 1}},

    {'Y', {1, 0, 1, 1, 0, 1, 0, 1, 0, 0, 1, 0, 0, 1, 0}},
    {'U', {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1}},
    {'W', {1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1, 1, 0, 1}},
    {'I', {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0}},
    {'N', {1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1}},

    
    {'0', {1, 1, 1, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1, 1, 1}},
    {'1', {0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0}},
    {'2', {1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1}},
    {'3', {1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1}},
    {'4', {1, 0, 1, 1, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0, 1}},
    {'5', {1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1}},
    {'6', {1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1}},
    {'7', {1, 1, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1}},
    {'8', {1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 1, 1, 1, 1}},
    {'9', {1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 0, 1, 0, 0, 1}},

    {':', {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}}
};

class Letter {
public:
    Letter(int l) {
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
    }
    
    std::vector<uint8_t> data;
};
FPPArcadeGameEffect::FPPArcadeGameEffect(PixelOverlayModel *m) : RunningEffect(m), scale(1), offsetX(0), offsetY(0) {
}
FPPArcadeGameEffect::~FPPArcadeGameEffect() {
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
