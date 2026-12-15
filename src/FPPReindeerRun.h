#ifndef __FPPARCADE_REINDEERRUN__
#define __FPPARCADE_REINDEERRUN__

#include "FPPArcade.h"

// Reindeer Run: an endless runner - jump and duck past the obstacles as the run
// speeds up.
class FPPReindeerRun : public FPPArcadeGame {
public:
    FPPReindeerRun(Json::Value &config) : FPPArcadeGame(config) {}
    virtual ~FPPReindeerRun() {}

    virtual const std::string &getName() override;
    virtual void button(const std::string &button) override;
    // A second controller is Dasher's: its Up jumps and its Down ducks, as A
    // and B do on a shared one.
    std::string secondControllerButton(const std::string &name) override {
        if (!twoPlayersOption()) {
            return name;
        }
        if (name == "Left" || name == "Right") {
            return "";   // or they would bring in Rudolph
        }
        return name == "Up" ? "A Button" : (name == "Down" ? "B Button" : name);
    }
};

#endif
