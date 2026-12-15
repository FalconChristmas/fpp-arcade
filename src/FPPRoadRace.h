#ifndef __FPPARCADE_ROADRACE__
#define __FPPARCADE_ROADRACE__

#include "FPPArcade.h"

// Road Race: a road scrolling across the wall; change lanes past the traffic as it
// speeds up.
class FPPRoadRace : public FPPArcadeGame {
public:
    FPPRoadRace(Json::Value &config) : FPPArcadeGame(config) {}
    virtual ~FPPRoadRace() {}

    virtual const std::string &getName() override;
    virtual void button(const std::string &button) override;
    // A second controller is the blue car's: its Up and Down change lane, as
    // B and A do on a shared one.
    std::string secondControllerButton(const std::string &name) override {
        if (!twoPlayersOption()) {
            return name;
        }
        if (name == "Left" || name == "Right") {
            return "";   // faster and slower are for a car on its own
        }
        return name == "Up" ? "B Button" : (name == "Down" ? "A Button" : name);
    }
};

#endif
