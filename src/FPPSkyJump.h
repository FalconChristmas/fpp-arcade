#ifndef __FPPARCADE_SKYJUMP__
#define __FPPARCADE_SKYJUMP__

#include "FPPArcade.h"

// Sky Jump: blast off from the ground and keep climbing by catching blasts on the way
// up, collecting coins, smashing through enemies with a star; miss the blasts and
// you fall off the bottom.
class FPPSkyJump : public FPPArcadeGame {
public:
    FPPSkyJump(Json::Value &config) : FPPArcadeGame(config) {}
    virtual ~FPPSkyJump() {}

    virtual const std::string &getName() override;
    virtual void button(const std::string &button) override;
    // A second controller is the right-hand climber's: its Left and Right
    // steer as B and A do. Its Up and Down can't stay as they are, or they
    // would be the first player's D-pad.
    std::string secondControllerButton(const std::string &name) override {
        if (!twoPlayersOption()) {
            return name;
        }
        if (name == "Left") {
            return "B Button";
        }
        if (name == "Right") {
            return "A Button";
        }
        // Up launches without steering; Down has nothing to do.
        return name == "Up" ? "Launch" : (name == "Down" ? "" : name);
    }
};

#endif
