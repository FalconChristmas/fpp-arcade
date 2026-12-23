#ifndef __FPPARCADE_SNAKE_
#define __FPPARCADE_SNAKE_

#include "FPPArcade.h"

class FPPSnake : public FPPArcadeGame {
public:
    FPPSnake(Json::Value &config);
    virtual ~FPPSnake();

    virtual const std::string &getName() override;
    bool hasCheats() override { return false; }   // no levels to jump to

    virtual void button(const std::string &button) override;
    // With Two Players on two controllers, the second one is the blue snake's.
    bool secondControllerPlays() override { return twoPlayersOption() == 2; }
};


#endif
