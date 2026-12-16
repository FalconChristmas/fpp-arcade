#ifndef __FPPARCADE_SNOWBALLFIGHT__
#define __FPPARCADE_SNOWBALLFIGHT__

#include "FPPArcade.h"

// Snowball Fight: two throwers on snowy hills take turns lobbing snowballs, aiming
// for angle and power against the wind; every hit blows a crater out of the hill.
class FPPSnowballFight : public FPPArcadeGame {
public:
    FPPSnowballFight(Json::Value &config) : FPPArcadeGame(config) {}
    virtual ~FPPSnowballFight() {}

    virtual const std::string &getName() override;
    virtual void button(const std::string &button) override;
    // With a controller each, the second controller is the green team's.
    bool secondControllerPlays() override { return twoPlayersOption() == 2; }
};

#endif
