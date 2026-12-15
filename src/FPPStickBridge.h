#ifndef __FPPARCADE_STICKBRIDGE__
#define __FPPARCADE_STICKBRIDGE__

#include "FPPArcade.h"

// Stick Bridge: hold to grow a stick, let go to drop it across the gap to the next
// pillar, and walk over; too short or too long and you fall.
class FPPStickBridge : public FPPArcadeGame {
public:
    FPPStickBridge(Json::Value &config) : FPPArcadeGame(config) {}
    virtual ~FPPStickBridge() {}

    virtual const std::string &getName() override;
    virtual void button(const std::string &button) override;
    // A second controller is the right-hand elf's, whatever it holds: its
    // directions stand for the buttons (two of them, so rolling from one
    // direction to the next doesn't let go of the stick).
    std::string secondControllerButton(const std::string &name) override {
        if (!twoPlayersOption()) {
            return name;
        }
        if (name == "Up" || name == "Down") {
            return "A Button";
        }
        return name == "Left" || name == "Right" ? "B Button" : name;
    }
};

#endif
