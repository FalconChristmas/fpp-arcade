#ifndef __FPPARCADE_BREAKOUT_
#define __FPPARCADE_BREAKOUT_

#include "FPPArcade.h"

class FPPBreakout : public FPPArcadeGame {
public:
    FPPBreakout(Json::Value &config);
    virtual ~FPPBreakout() override = default;

    virtual const std::string &getName() override;
    virtual void button(const std::string &button) override;

    int getBrickPixelWidth() const { return brickPixelWidth; }
    bool getBrickSpacing() const { return brickSpacing; }
    int getMaxBricksPerRow() const { return maxBricksPerRow; }
    int getPaddleWidth() const { return paddleWidth; }
    float getBallSpeed() const { return ballSpeed; }
    float getTopSpeed() const { return topSpeed; }
    float getPaddleSpeed() const { return paddleSpeed; }
    int getCapsuleChance() const { return capsuleChance; }
    int getBossHits() const { return bossHits; }
    bool getRowGaps() const { return rowGaps; }
    int getTopSpace() const { return topSpace; }

protected:
    int brickPixelWidth = 0;
    bool brickSpacing = true;
    int maxBricksPerRow = 0;
    int paddleWidth = 0; // 0 = auto
    float ballSpeed = 0.8f;     // the wall is short: the ball reaches the paddle quickly
    float topSpeed = 1.3f;      // the most the levels speed the ball (and paddle) up
    float paddleSpeed = 1.4f;   // the paddle's speed: 1 is how it moved before the setting
    int capsuleChance = 20;     // % of broken bricks that drop a capsule (when one can fall)
    int bossHits = 16;          // the snowman after the last level; 0 for none
    bool rowGaps = false;       // a gap between brick rows (No stacks them, Arkanoid style)
    int topSpace = 3;           // with stacked rows, LEDs left open above the top row
};

#endif
