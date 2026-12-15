#ifndef __FPPARCADE_SNAKE_
#define __FPPARCADE_SNAKE_

#include "FPPArcade.h"

class FPPSnake : public FPPArcadeGame {
public:
    FPPSnake(Json::Value &config);
    virtual ~FPPSnake();

    virtual const std::string &getName() override;

    virtual void button(const std::string &button) override;
    // A second controller is the blue snake's, steered by its directions as
    // the first controller's steer the red one ("Left 2"...).
    std::string secondControllerButton(const std::string &name) override {
        const bool direction = name == "Up" || name == "Down" || name == "Left" || name == "Right";
        return twoPlayersOption() && direction ? name + " 2" : name;
    }
};


#endif
