# fpp-arcade

Interactive games playable on Pixel Overlay Models for [Falcon Player (FPP)](https://github.com/FalconChristmas/fpp).

The plugin renders each game onto an FPP Pixel Overlay Model (typically an LED matrix), so a
prop becomes a playable screen. Input comes from FPP Commands, which means anything that can
trigger a command — physical buttons via GPIO, a USB gamepad, MQTT, a web request — can drive
the games.

## Games

| Game | How it plays | Input used |
|------|--------------|-----------|
| **Tetris** | Falling blocks, with the next piece shown, levels that speed up, and held Left/Right/Down repeating. | Directions, "Pressed" and "Released". Up or A rotates, B rotates back, Down drops faster. |
| **Pong** | Two paddles, first to 5. The ball speeds up as the game goes on. | "Pressed" and "Released" for the directions; which buttons move which paddle is the *Controls* option. |
| **Snake** | Eat, grow, and don't hit the walls or yourself. A second player can join as a blue snake for a duel. | The four directions steer. A or B brings in the second snake, then B turns it left and A right. |
| **Breakout** | Fifteen levels of bricks, some of them metal, with power-up capsules (wider paddle, sticky paddle, lasers, triple ball and more), three lives, and a snowman to beat at the end. | Left/Right, "Pressed" and "Released". A, B or Fire launches the ball and fires the lasers. |
| **Stacker** | A row of blocks slides back and forth; drop it on the stack and whatever overhangs falls off. Each level is a taller, faster tower. Two players can race side by side. | Any direction, A, B or Fire drops the row. The other control (a direction, or A/B) at the start of a level makes it a race. |
| **Flap** | Flap through the gaps in the pipes. A second player can join as a blue bird. | Up flaps the yellow bird; A or B the blue one. |
| **Light Memory** | Watch the sequence of lit triangles, then repeat it. It grows by one each round. | The four directions, one per triangle. |

They all move by the clock rather than by the frame, so they play at the same speed on any
model, and each one's size, speed and layout can be set in its options on the Arcade Games
page, which explains each option under it. With no options set they size themselves to
the model.

### Choosing, starting and pausing

- **Select** steps to the model's next game and shows its name on the model, followed by
  *PRESS START* and a line or two on how it's played. A title nobody acts on clears after ten
  seconds. **FPP Arcade Select Game** shows the title of the game it selects in the same way.
- **Start**, or any other button, starts the game whose title is showing.
- **Start** during a game pauses it and opens a menu: *Resume*, *Restart*, *Exit*. Up and Down
  move through it; Start or Fire picks. On a model too short for three lines it shows one
  entry at a time. A game left paused for a minute with nobody at the menu ends, so
  an abandoned game doesn't hold the model.

The titles and the menu fit the model: a name too wide for it scrolls past, and on a dense
panel (128 x 64 and up) the letters are drawn two or three times the size.

## Installation

Install from **Content Setup → Plugins** in the FPP web UI. FPP loads it straight away; after
an update, FPP before 10.3 asks for an FPPD restart to load the new version.

## Configuration

Two pages are added to the FPP UI:

- **Content Setup → Arcade Games** — the list of games: add a game on a Pixel Overlay Model, set
  its options, reorder, and start one with **Play**. Saving applies without restarting FPPD.
- **Input/Output Setup → FPP Arcade Joysticks** — map a connected USB joystick or gamepad to
  the arcade button/axis commands. Detected controllers are listed automatically; "Set Defaults"
  fills in a standard mapping for a game pad or a dance mat.

## Commands

The plugin registers three FPP Commands:

- **FPP Arcade Select Game** — select a game on an overlay model by its number.
  `Game` is the number shown on the game on the Arcade Games setup page (its place in the list), and
  `Target` is the game's overlay model. The selected game starts on the next
  button press.
- **FPP Arcade Button** — deliver a button press/release (the directions and diagonals, Fire,
  A, B, Select, Start).
- **FPP Arcade Axis** — deliver an analog axis position.

Wire these to GPIO inputs, the joystick page, or any other FPP event source to provide controls.

For example, to give each game its own physical button on a podium, create an
**FPP Arcade Select Game** command for each button with `Game` set to that game's
number and `Target` set to its model, then assign each GPIO input to the matching
command. A button labeled "Break Out" wired to `Game: 3` selects game 3; the next
button press starts it.

## License

GPLv2 — see [LICENSE](LICENSE).
