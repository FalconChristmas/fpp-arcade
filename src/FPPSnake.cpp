#include <fpp-pch.h>

#include "FPPSnake.h"
#include <algorithm>
#include <array>
#include <random>

#include "overlays/PixelOverlay.h"
#include "overlays/PixelOverlayModel.h"
#include "overlays/PixelOverlayEffects.h"


FPPSnake::FPPSnake(Json::Value &config) : FPPArcadeGame(config) {
    std::srand(time(NULL));
}
FPPSnake::~FPPSnake() {
}

class SnakeEffect : public FPPArcadeGameEffect {
public:
    SnakeEffect(int sc, int pfw, int pfh, PixelOverlayModel *m, int twoPlayers = 1)
        : FPPArcadeGameEffect(m), twoPlayers(twoPlayers) {
        // 0/0 keeps the historical behaviour of playing across the whole panel;
        // a configured size is centred on it. The wall Snake draws at cols-1 /
        // rows-1 is therefore the playfield edge, not the panel edge.
        // Never under MIN_COLS x MIN_ROWS, walls and all, where the model has
        // room: a smaller size asked for is made that, and a Pixel Scaling
        // that leaves fewer cells is cut down until it doesn't. (On a model
        // smaller than that at one LED a cell, the snake starts in the wall
        // and the game is over at once.)
        while (sc > 1 && (m->getWidth() / sc < MIN_COLS || m->getHeight() / sc < MIN_ROWS)) {
            --sc;
        }
        if (pfw > 0) {
            pfw = std::max(pfw, MIN_COLS);
        }
        if (pfh > 0) {
            pfh = std::max(pfh, MIN_ROWS);
        }
        setPlayfield(pfw, pfh, sc);
        cols = pfW;
        rows = pfH;
        
        direction = 0;
        snake.push_back(std::pair<int, int>(cols / 2, rows / 2));
        snake.push_back(std::pair<int, int>(cols / 2 + 1, rows / 2));
        snake.push_back(std::pair<int, int>(cols / 2 + 2, rows / 2));
        
        addFood();
        addFood();
        addFood();
        // Cuts off the title jingle still playing.
        sfxStop("snake");
        sfx("snake", "StartGame");
    }
    ~SnakeEffect() {
    }
    
    // Food on one of the cells inside the walls with nothing on it, picked
    // at random; none, if the snakes and the food have filled them all (or
    // the playfield is too small to have any).
    void addFood() {
        if (cols < 3 || rows < 3) {
            return;
        }
        std::vector<char> taken((size_t)cols * rows, 0);
        for (const auto *cells : {&food, &snake, &snake2}) {
            for (auto &a : *cells) {
                if (a.first >= 0 && a.first < cols && a.second >= 0 && a.second < rows) {
                    taken[(size_t)a.second * cols + a.first] = 1;
                }
            }
        }
        std::vector<std::pair<int, int>> open;
        for (int y = 1; y < rows - 1; ++y) {
            for (int x = 1; x < cols - 1; ++x) {
                if (!taken[(size_t)y * cols + x]) {
                    open.push_back({x, y});
                }
            }
        }
        if (open.empty()) {
            return;
        }
        food.push_back(open[rand() % open.size()]);
    }
    const std::string &name() const override {
        static std::string NAME = "Snake";
        return NAME;
    }

    
    void CopyToModel() {
        model->clearOverlayBuffer();
        for (auto &a : food) {
            outputPixel(a.first, a.second, 0, 255, 0);
        }
        int size = snake.size();
        int count = 0;
        for (auto &a : snake) {
            if (count == 0) {
                outputPixel(a.first, a.second, 0, 0, 255);
            } else {
                int c = size - count;
                c *= 200;
                c /= size;
                c += 50;
                outputPixel(a.first, a.second, c, 0, 0);
            }
            count++;
        }
        // The blue snake: a bright cyan head on a blue body that fades along it.
        count = 0;
        size = snake2.size();
        for (auto &a : snake2) {
            if (count == 0) {
                outputPixel(a.first, a.second, 120, 220, 255);
            } else {
                const int c = 50 + (size - count) * 200 / std::max(1, size);
                outputPixel(a.first, a.second, 0, c / 3, c);
            }
            count++;
        }
        for (int r = 0; r < rows; r++) {
            outputPixel(0, r, 128, 128, 128);
            outputPixel(cols-1, r, 128, 128, 128);
        }
        for (int c = 0; c < cols; c++) {
            outputPixel(c, 0, 128, 128, 128);
            outputPixel(c, rows-1, 128, 128, 128);
        }
    }
    
    using Cell = std::pair<int, int>;
    static Cell ahead(Cell c, int dir) {
        switch (dir) {
            case 0: --c.first; break;
            case 1: --c.second; break;
            case 2: ++c.first; break;
            case 3: ++c.second; break;
        }
        return c;
    }
    bool isWall(const Cell &c) const { return c.first <= 0 || c.second <= 0 || c.first >= cols - 1 || c.second >= rows - 1; }
    static bool contains(const std::list<Cell> &body, const Cell &c) {
        return std::find(body.begin(), body.end(), c) != body.end();
    }
    bool isFood(const Cell &c) const { return contains(food, c); }

    // One step. With two snakes both move at once, so meeting head on is a
    // tie rather than a win for whichever happened to move first; the first
    // to hit a wall, itself or the other ends the duel.
    void moveSnake() {
        const Cell h1 = ahead(snake.front(), direction);
        const Cell h2 = duel ? ahead(snake2.front(), direction2) : Cell{-1, -1};
        const bool ate1 = isFood(h1);
        const bool ate2 = duel && h2 != h1 && isFood(h2);
        // Tails move first (unless eating), so following a tail is safe.
        if (!ate1) {
            snake.pop_back();
        }
        if (duel && !ate2) {
            snake2.pop_back();
        }
        const bool dead1 = isWall(h1) || contains(snake, h1) || (duel && (contains(snake2, h1) || h1 == h2));
        const bool dead2 = duel && (isWall(h2) || contains(snake2, h2) || contains(snake, h2) || h1 == h2);
        snake.push_front(h1);
        if (duel) {
            snake2.push_front(h2);
        }
        // The way each one went this step, and a second quick turn, held back
        // for this step, now.
        moved = direction;
        moved2 = direction2;
        if (queued >= 0 && queued != (moved + 2) % 4) {
            direction = queued;
        }
        if (queued2 >= 0 && queued2 != (moved2 + 2) % 4) {
            direction2 = queued2;
        }
        queued = queued2 = -1;
        for (const Cell &h : {h1, h2}) {
            if ((h == h1 && ate1) || (h == h2 && ate2)) {
                food.remove(h);
                addFood();
                // Every tenth bite gets a fanfare, the only progress marker a
                // game without levels has.
                ++eaten;
                sfx("snake", eaten % 10 == 0 ? "Milestone" : "Eat");
            }
        }
        if (dead1 || dead2) {
            GameOn = false;
            winner = dead1 && dead2 ? 0 : (dead2 ? 1 : 2);
        }
    }

    // A or B mid-game: the blue snake joins, in whichever corner is clear,
    // three long and heading away from the red one's head.
    void joinBlue() {
        struct Spot {
            int x, y, dir;
        };
        const Spot spots[] = {{cols * 3 / 4, rows * 3 / 4, 0}, {cols / 4, rows / 4, 2},
                              {cols * 3 / 4, rows / 4, 0}, {cols / 4, rows * 3 / 4, 2}};
        const Cell red = snake.front();
        for (const Spot &sp : spots) {
            std::list<Cell> body;
            for (int i = 0; i < 3; ++i) {
                body.push_back({sp.x + (sp.dir == 0 ? i : -i), sp.y});   // the tail trails behind the way it's going
            }
            bool clear = std::abs(sp.x - red.first) + std::abs(sp.y - red.second) >= 6;
            for (const Cell &c : body) {
                clear = clear && !isWall(c) && !contains(snake, c) && !isFood(c) && !isWall(ahead(c, sp.dir));
            }
            if (clear) {
                snake2 = body;
                direction2 = moved2 = sp.dir;
                queued2 = -1;
                duel = true;
                sfx("snake", "StartGame");
                return;
            }
        }
    }

    virtual int32_t update() override {
        if (isPaused()) {
            return updatePaused();
        }

        if (!GameOn) {
            resetFrameTimer();
            if (WaitingUntilOutput) {
                model->setState(PixelOverlayState(PixelOverlayState::PixelState::Disabled));
                return 0;
            }
            model->clearOverlayBuffer();
            model->flushOverlayBuffer();
            WaitingUntilOutput = true;
            return -1;
        }
        double elapsedMs = consumeElapsedMs(static_cast<double>(timer));
        if (elapsedMs <= 0.0) {
            elapsedMs = static_cast<double>(timer);
        }
        double maxCatchup = static_cast<double>(timer) * 3.0;
        moveAccumulatorMs = std::min(moveAccumulatorMs + elapsedMs, maxCatchup);
        while (moveAccumulatorMs >= static_cast<double>(timer) && GameOn) {
            moveSnake();
            moveAccumulatorMs -= static_cast<double>(timer);
        }
        CopyToModel();
        if (!GameOn) {
            moveAccumulatorMs = 0.0;
            sfxStop("snake");
            sfx("snake", "GameOver");
            char buf[25];
            snprintf(buf, sizeof(buf), "%u", (uint32_t)snake.size());
            // A duel says who won, and both lengths.
            std::string line1 = "GAME", line2 = "OVER";
            if (duel) {
                line1 = winner == 0 ? "TIE" : (winner == 1 ? "RED" : "BLUE");
                line2 = winner == 0 ? "GAME" : "WINS";
                snprintf(buf, sizeof(buf), "%u:%u", (uint32_t)snake.size(), (uint32_t)snake2.size());
            }
            // Centred in the playfield, so fit it to the playfield's width.
            const int scl = fitTextScale({line1, line2, buf}, scale == 0 ? 1 : scale,
                                         pfW > 0 ? pfW * std::max(1, scale) : 0);
            // Lay GAME / OVER / score out as one block and centre it, clamped
            // into the playfield. The old fixed rows/2-9 offset assumed a tall
            // field and put GAME above the top wall as soon as the playfield was
            // shorter than about 19 rows.
            const int glyphH = 5;
            // Fit what the playfield can actually hold, a row between the
            // lines: three want 17 rows, and a shorter field drops the score,
            // then OVER, rather than drawing outside the playfield.
            const int lineH  = glyphH + 1;
            const int lines  = rows >= lineH * 2 + glyphH ? 3 : (rows >= lineH + glyphH ? 2 : 1);
            const int blockH = lineH * (lines - 1) + glyphH;
            const int y0     = std::max(0, (rows - blockH) / 2);
            outputString(line1, centerTextX(line1, scl), y0, 255, 255, 255, scl);
            if (lines >= 2) {
                outputString(line2, centerTextX(line2, scl), y0 + lineH, 255, 255, 255, scl);
            }
            if (lines >= 3) {
                outputString(buf, centerTextX(buf, scl), y0 + lineH * 2, 255, 255, 255, scl);
            }
            resetFrameTimer();
            model->flushOverlayBuffer();
            return 2000;
        }
        model->flushOverlayBuffer();
        return timer;
    }
    
    
    void button(const std::string &button) override {
        // Start pauses, and the pause menu takes the presses while it's up.
        if (GameOn && (menuButton(button) || isPaused())) {
            return;
        }

        // The button's name, and with Two Players on two controllers which
        // one it's from: the second is the blue snake's, all of it.
        std::string n = button.substr(0, button.find(" - "));
        const int who = twoPlayers == 2 ? arcadePlayerOf(n) : 0;
        const bool pressed = button.ends_with(" - Pressed");

        // On one controller A and B are the blue snake's: the first press
        // brings it in, then B turns it left and A right - two buttons can't
        // give four directions, but they can steer, the way light cycles do.
        // On two, each controller's A and B turn its own snake that way. With
        // Two Players off there's no blue snake, and they turn the red one.
        if (GameOn && pressed && (n == "A Button" || n == "B Button")) {
            const int turn = n == "A Button" ? 1 : 3;
            if (twoPlayers == 0 || (twoPlayers == 2 && who == 0)) {
                if (direction == moved) {
                    direction = (moved + turn) % 4;
                } else {
                    queued = (direction + turn) % 4;
                }
                sfx("snake", "Turn", 0.5f);
            } else if (!duel) {
                joinBlue();
            } else {
                // Turns are from the way it last moved: two quick presses
                // before it steps would otherwise turn it back into itself.
                // The second waits for the next step.
                if (direction2 == moved2) {
                    direction2 = (moved2 + turn) % 4;
                } else {
                    queued2 = (direction2 + turn) % 4;
                }
                sfx("snake", "Turn", 0.5f);
            }
            return;
        }
        // A second controller's directions bring the blue snake in too, and
        // then steer it as the first controller's steer the red one.
        const bool blue = who == 1;
        int want = -1;
        if (n == "Left") {
            want = 0;
        } else if (n == "Up") {
            want = 1;
        } else if (n == "Right") {
            want = 2;
        } else if (n == "Down") {
            want = 3;
        }
        if (want < 0 || !pressed) {
            return;
        }
        if (blue) {
            if (!GameOn) {
                return;
            }
            if (!duel) {
                joinBlue();
            } else if (direction2 == moved2) {
                if (want != moved2 && want != (moved2 + 2) % 4) {
                    direction2 = want;
                    sfx("snake", "Turn", 0.5f);
                }
            } else if (want != direction2 && want != (direction2 + 2) % 4) {
                queued2 = want;
                sfx("snake", "Turn", 0.5f);
            }
            return;
        }
        // Against the way it last moved, not the last press: heading right, a
        // quick Up then Left before it steps used to turn it back into its
        // own neck. A second turn in the same step waits for the next one.
        bool turned = false;
        if (direction == moved) {
            if (want != moved && want != (moved + 2) % 4) {
                direction = want;
                turned = true;
            }
        } else if (want != direction && want != (direction + 2) % 4) {
            queued = want;
            turned = true;
        }
        if (GameOn && turned) {
            // Quiet: turns are frequent, and the bites should stand out.
            sfx("snake", "Turn", 0.5f);
        }
    }
    
    

    std::list<std::pair<int, int>> food;
    std::list<std::pair<int, int>> snake;
    int direction = 0;   // 0 left, 1 up, 2 right, 3 down
    int moved = 0;       // the way it went on its last step
    int queued = -1;     // a second turn pressed before that step, or -1
    // The blue snake, once A or B brings it in, and the duel's result:
    // 0 a tie, 1 red won, 2 blue won.
    bool duel = false;
    const int twoPlayers;    // the Two Players setting: 0 no blue snake, 1 on one controller, 2 on two
    // The least playfield, walls included: room for the snake to start and turn.
    static constexpr int MIN_COLS = 8, MIN_ROWS = 6;
    std::list<std::pair<int, int>> snake2;
    int direction2 = 0, moved2 = 0, queued2 = -1, winner = 0;

    int rows = 20;
    int cols = 20;
    double moveAccumulatorMs = 0.0;

    bool GameOn = true;
    bool WaitingUntilOutput = false;
    long long timer = 100;
    int eaten = 0;

    
};
const std::string &FPPSnake::getName() {
    static const std::string name = "Snake";
    return name;
}


void FPPSnake::button(const std::string &button) {
    PixelOverlayModel *m = PixelOverlayManager::INSTANCE.getModel(modelName);
    if (m != nullptr) {
        // Not while a frame is being drawn (see FPPArcadeGame::button).
        std::unique_lock<std::recursive_mutex> lock(m->getRunningEffectMutex());
        SnakeEffect *effect = dynamic_cast<SnakeEffect*>(m->getRunningEffect());
        if (!effect) {
            if (findOption("overlay", "Overwrite") == "Transparent") {
                m->setState(PixelOverlayState(PixelOverlayState::PixelState::TransparentRGB));
            } else {
                m->setState(PixelOverlayState(PixelOverlayState::PixelState::Enabled));
            }
            int pixelScaling = findIntOption("Pixel Scaling", 1);
            effect = new SnakeEffect(pixelScaling,
                                     findIntOption("Playfield Width", 0), findIntOption("Playfield Height", 0), m,
                                     twoPlayersOption());
            m->setRunningEffect(effect, 50);
        } else {
            effect->button(button);
        }
    }
}
