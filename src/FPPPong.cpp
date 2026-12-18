#include <fpp-pch.h>

#include "FPPPong.h"
#include <algorithm>
#include <array>
#include <cmath>

#include "overlays/PixelOverlay.h"
#include "overlays/PixelOverlayModel.h"
#include "overlays/PixelOverlayEffects.h"


FPPPong::FPPPong(Json::Value &config) : FPPArcadeGame(config) {
}
FPPPong::~FPPPong() {
}

class PongEffect : public FPPArcadeGameEffect {
public:
    // top: the Top Speed setting, how many times its starting speed the ball
    // gets to; rampSecs: Speed Up, the seconds of play it takes to get there.
    PongEffect(int sc, int c, int pfw, int pfh, PixelOverlayModel *m, float top = 1.8f, float rampSecs = 90.0f)
        : FPPArcadeGameEffect(m), controls(c),
          topSpeed(std::clamp(top, 1.0f, 5.0f)), rampSecs(std::clamp(rampSecs, 5.0f, 1800.0f)) {
        // 0/0 keeps the historical behaviour of playing across the whole panel;
        // a configured size is centred on it.
        setPlayfield(pfw, pfh, sc);
        cols = pfW;
        rows = pfH;
        
        racketSize = rows / 5;
        if (racketSize < 3) {
            racketSize = 3;
        }
        racketP1Pos = racketP2Pos = (rows - racketSize)/2;
        racketP1PosF = static_cast<float>(racketP1Pos);
        racketP2PosF = static_cast<float>(racketP2Pos);
        
        ballPosX = cols / 2;
        ballPosY = rows / 2;
        // Cuts off the title jingle still playing.
        sfxStop("pong");
        sfx("pong", "StartGame");
    }
    ~PongEffect() {
    }
    
    
    void CopyToModel() {
        model->clearOverlayBuffer();
        // The court's edge, dimly lit, so the walls the ball bounces off and
        // the goal lines behind the paddles can be seen. Everything else is
        // drawn over it.
        for (int x = 0; x < cols; x++) {
            outputPixel(x, 0, 35, 35, 70);
            outputPixel(x, rows - 1, 35, 35, 70);
        }
        for (int y = 1; y < rows - 1; y++) {
            outputPixel(0, y, 35, 35, 70);
            outputPixel(cols - 1, y, 35, 35, 70);
        }
        char buf[25];
        snprintf(buf, sizeof(buf), "%d:%d", p1Score, p2Score);
        float scl = scale;
        
        while (((model->getHeight() / scl) < 40) && scl > 1) {
            scl *= 0.80;
        }
        if (scl < 1) {
            scl = 1;
        }
        
        // Below the border, with a row clear of it, and centred on the court:
        // outputString() adds the court's offset, so measuring from the
        // model's width put it right of centre on a court narrower than that.
        const int iscl = std::max(1, (int)scl);
        outputString(buf, centerTextX(buf, iscl), iscl <= 1 ? 2 : 1, 128, 128, 128, iscl);
        
        // The paddles stand one in from the border, on the court.
        for (int y = 0; y < racketSize; y++) {
            outputPixel(1, racketP1Pos + y, 255, 255, 255);
            outputPixel(cols-2, racketP2Pos + y, 255, 255, 255);
        }
        outputPixel(ballPosX, ballPosY, 255, 255, 255);
        
    }
    const std::string &name() const override {
        static std::string NAME = "Pong";
        return NAME;
    }

    virtual int32_t update() override {
        if (isPaused()) {
            return updatePaused();
        }
        double frameScalar = 1.0;
        if (GameOn) {
            double elapsedMs = consumeElapsedMs(static_cast<double>(timer));
            if (elapsedMs <= 0.0) {
                elapsedMs = static_cast<double>(timer);
            }
            frameScalar = std::clamp(elapsedMs / static_cast<double>(timer), 0.1, 5.0);
            // The ball gets steadily faster over the game (points don't reset
            // it), up to Top Speed after Speed Up seconds of play.
            playSecs += (float)(elapsedMs / 1000.0);
            ballSpeed = 1.0f + (topSpeed - 1.0f) * std::min(1.0f, playSecs / rampSecs);
        } else {
            // Ensure timer resets when restarting after game over.
            resetFrameTimer();
        }
        if (GameOn) {
            moveRackets(frameScalar);
            moveBall(frameScalar);
        }
        CopyToModel();
        if (!GameOn) {
            model->clearOverlayBuffer();
            model->flushOverlayBuffer();
            
            if (WaitingUntilOutput) {
                model->setState(PixelOverlayState(PixelOverlayState::PixelState::Disabled));
                return 0;
            }
            WaitingUntilOutput = true;
            return -1;
        }
        if (p1Score >= 5 || p2Score >= 5) {
            GameOn = false;
            // Centred across the court, and below the score (rows 2 to 6)
            // rather than on top of it. The old x of (cols - 8) / 2 assumed
            // two-letter words and sat four columns right of centre.
            int y0 = std::max(8, (rows - 11) / 2 + 1);
            if (y0 + 11 > rows) {
                // A court too short for the score and both words: the words
                // alone, in the middle.
                model->clearOverlayBuffer();
                y0 = std::max(0, (rows - 11) / 2);
            }
            outputString("GAME", centerTextX("GAME"), y0);
            outputString("OVER", centerTextX("OVER"), y0 + 6);
            sfxStop("pong");
            sfx("pong", "GameOver");
            model->flushOverlayBuffer();
            return 2000;
        }
        model->flushOverlayBuffer();
        return timer;
    }
    
    void moveRackets(double frameScalar) {
        float deltaP1 = static_cast<float>(racketP1Speed * frameScalar);
        float deltaP2 = static_cast<float>(racketP2Speed * frameScalar);
        racketP1PosF += deltaP1;
        racketP2PosF += deltaP2;
        // Inside the border: rows 1 to rows - 2.
        // At least 1: a court too short for the paddle would otherwise give
        // std::clamp a top below its bottom.
        float maxPos = std::max(1.0f, static_cast<float>(rows - 1 - racketSize));
        racketP1PosF = std::clamp(racketP1PosF, 1.0f, maxPos);
        racketP2PosF = std::clamp(racketP2PosF, 1.0f, maxPos);
        racketP1Pos = static_cast<int>(std::round(racketP1PosF));
        racketP2Pos = static_cast<int>(std::round(racketP2PosF));
    }
    // In steps of at most half an LED. A late frame moves the ball up to five
    // times as far, and in one jump it could land behind the paddle - hit,
    // and then scored in the same step: through the paddle.
    void moveBall(double frameScalar) {
        const double dist = std::fabs(ballSpeed * frameScalar);
        const int steps = std::max(1, (int)std::ceil(dist / 0.5));
        for (int i = 0; i < steps; ++i) {
            if (stepBall(frameScalar / steps)) {
                return;   // a point: it's back in the middle
            }
        }
    }
    // One step; true if someone scored.
    bool stepBall(double frameScalar) {
        ballPosX += ballDirX * ballSpeed * frameScalar;
        ballPosY += ballDirY * ballSpeed * frameScalar;
        
        // The court is inside the border: the paddles are in columns 1 and
        // cols - 2, the ball bounces between rows 1 and rows - 2, and it
        // scores when it reaches the border column behind a paddle.
        // hit by left racket?
         if (ballPosX <= 2 &&
             ballPosY <= (racketP1Pos + racketSize) &&
             ballPosY >= racketP1Pos) {
             // set fly direction depending on where it hit the racket
             // (t is 0.5 if hit at top, 0 at center, -0.5 at bottom)
             float t = ((ballPosY - racketP1Pos) / racketSize) - 0.5f;
             if (ballDirX < 0) {
                 sfx("pong", "Paddle");
             }
             ballDirX = std::fabs(ballDirX);
             ballDirY = t;
             ballPosX = std::max(ballPosX, 2.0f);   // in front of the paddle, not behind it
         }
        
         // hit by right racket?
         if (ballPosX >= (cols-3) &&
             ballPosY <= (racketP2Pos + racketSize) &&
             ballPosY >= racketP2Pos) {
             // set fly direction depending on where it hit the racket
             // (t is 0.5 if hit at top, 0 at center, -0.5 at bottom)
             float t = ((ballPosY - racketP2Pos) / racketSize) - 0.5f;
             if (ballDirX > 0) {
                 sfx("pong", "Paddle");
             }
             ballDirX = -std::fabs(ballDirX);
             ballDirY = t;
             ballPosX = std::min(ballPosX, (float)(cols - 3));
         }

         if (ballPosX < 1) {
             //left wall
             ++p2Score;
             sfx("pong", "Point");
             ballPosX = cols / 2;
             ballPosY = rows / 2;
             ballDirX = std::fabs(ballDirX);
             ballDirY = 0;
             vec2_norm(ballDirX, ballDirY);
             return true;
         }

         // hit right wall?
         if (ballPosX >= cols - 1) {
             //right wall
             ++p1Score;
             sfx("pong", "Point");
             ballPosX = cols / 2;
             ballPosY = rows / 2;
             ballDirX = -std::fabs(ballDirX);
             ballDirY = 0;
             vec2_norm(ballDirX, ballDirY);
             return true;
         }

         if (ballPosY >= rows - 1) {
             //hit bottom
             if (ballDirY > 0) {
                 sfx("pong", "Wall");
             }
             ballDirY = -std::fabs(ballDirY);
             ballPosY = rows-2;
         }
         if (ballPosY < 1) {
             //hit top
             if (ballDirY < 0) {
                 sfx("pong", "Wall");
             }
             ballDirY = std::fabs(ballDirY);
             ballPosY = 1;
         }

         // make sure that length of dir stays at 1
         vec2_norm(ballDirX, ballDirY);
         return false;
    }
    void vec2_norm(float& x, float &y) {
        // sets a vectors length to 1 (which means that x + y == 1)
        float length = std::sqrt((x * x) + (y * y));
        if (length != 0.0f) {
            length = 1.0f / length;
            x *= length;
            y *= length;
        }
    }
    
    void button(const std::string &butt) override {
        // With Controls 4, a direction from a joystick's axis comes with the
        // joystick's name after a '|' (FPPArcadeGame::axis).
        std::string button = butt;
        std::string joystickName;
        const size_t bar = butt.find('|');
        if (bar != std::string::npos) {
            button = butt.substr(0, bar);
            joystickName = butt.substr(bar + 1);
        }
        // Start pauses, and the pause menu takes the presses while it's up.
        // Releases still reach the paddles, so one let go of behind the menu stops.
        if (GameOn && menuButton(button)) {
            return;
        }
        if (controls == 2) {
            if (button == "Up/Right - Pressed") {
                racketP2Speed = -1;
            } else if (button == "Down/Right - Pressed") {
                racketP2Speed = 1;
            } else if (button == "Up/Right - Released" || button == "Down/Right - Released") {
                racketP2Speed = 0;
            } else if (button == "Up/Left - Pressed") {
                racketP1Speed = -1;
            } else if (button == "Down/Left - Pressed") {
                racketP1Speed = 1;
            } else if (button == "Down/Left - Released" || button == "Up/Left - Released") {
                racketP1Speed = 0;
            }
        } else if (controls == 4) {
            // Two players. Up/Down is the first player's - or the second's,
            // from a controller whose name ends in 2 - and B (up) and A (down)
            // are the second's as well, so one pad between two people works
            // too. A release only stops the paddle if it is that button's
            // direction, so letting go of one while holding the other keeps
            // it moving.
            const bool second = joystickName.ends_with("2");
            int &upDown = second ? racketP2Speed : racketP1Speed;
            if (button == "B Button - Pressed") {
                racketP2Speed = -1;
            } else if (button == "A Button - Pressed") {
                racketP2Speed = 1;
            } else if ((button == "B Button - Released" && racketP2Speed < 0) ||
                       (button == "A Button - Released" && racketP2Speed > 0)) {
                racketP2Speed = 0;
            } else if (button == "Up - Pressed") {
                upDown = -1;
            } else if (button == "Down - Pressed") {
                upDown = 1;
            } else if ((button == "Up - Released" && upDown < 0) ||
                       (button == "Down - Released" && upDown > 0)) {
                upDown = 0;
            }
        } else if (controls == 3) {
            if (button == "Right - Pressed") {
                racketP2Speed = -1;
            } else if (button == "Down - Pressed") {
                racketP2Speed = 1;
            } else if (button == "Right - Released" || button == "Down - Released") {
                racketP2Speed = 0;
            } else if (button == "Up - Pressed") {
                racketP1Speed = -1;
            } else if (button == "Left - Pressed") {
                racketP1Speed = 1;
            } else if (button == "Left - Released" || button == "Up - Released") {
                racketP1Speed = 0;
            }
        } else {
            if (button == "Left - Pressed") {
                racketP2Speed = -1;
            } else if (button == "Right - Pressed") {
                racketP2Speed = 1;
            } else if (button == "Right - Released" || button == "Left - Released") {
                racketP2Speed = 0;
            } else if (button == "Up - Pressed") {
                racketP1Speed = -1;
            } else if (button == "Down - Pressed") {
                racketP1Speed = 1;
            } else if (button == "Down - Released" || button == "Up - Released") {
                racketP1Speed = 0;
            }
        }
    }
    
    int controls;

    int rows = 20;
    int cols = 20;
    
    int p1Score = 0;
    int p2Score = 0;
    
    int racketSize = 1;
    int racketP1Pos;
    float racketP1PosF = 0.0f;
    int racketP1Speed = 0;
    int racketP2Pos;
    float racketP2PosF = 0.0f;
    int racketP2Speed = 0;
    
    float ballPosX = 0;
    float ballPosY = 0;
    float ballDirX = 1;
    float ballDirY = 0;
    float ballSpeed = 1;
    float topSpeed = 1.8f, rampSecs = 90.0f, playSecs = 0;

    
    bool GameOn = true;
    bool WaitingUntilOutput = false;
    
    long long timer = 50;


};

const std::string &FPPPong::getName() {
    static const std::string name = "Pong";
    return name;
}


void FPPPong::button(const std::string &button) {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m != nullptr) {
        // Not while a frame is being drawn (see FPPArcadeGame::button).
        std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
        PongEffect *effect = dynamic_cast<PongEffect*>(m->getRunningEffect());
        if (!effect) {
            if (findOption("overlay", "Overwrite") == "Transparent") {
                m->setState(PixelOverlayState(PixelOverlayState::PixelState::TransparentRGB));
            } else {
                m->setState(PixelOverlayState(PixelOverlayState::PixelState::Enabled));
            }
            int pixelScaling = findIntOption("Pixel Scaling", 1);
            int controls = findIntOption("Controls", 1);
            float top = findFloatOption("Top Speed", 1.8f);
            effect = new PongEffect(pixelScaling, controls,
                                    findIntOption("Playfield Width", 0), findIntOption("Playfield Height", 0), m,
                                    top, (float)findIntOption("Speed Up", 90));
            // A direction press that starts a game also counts as a move.
            effect->button(button);
            m->setRunningEffect(effect, 50);
        } else {
            effect->button(button);
        }
    }
}
