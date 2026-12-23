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
| **Frogger** | Hop across the road and the river to the far side. Each level is faster. | The four directions hop. A speeds the traffic up a step, B slows it back down to the level's own speed. |
| **Maze Chase** | Eat the dots and dodge the ghosts, in a new maze every level. | The four directions turn. |
| **Barrel Climb** | Climb the girders to the person at the top while barrels roll down. | The four directions, "Pressed" and "Released": Left/Right walk, Up/Down climb. A jumps. |
| **Star Defenders** | Hold off the marching aliens from behind the shields. A new formation each wave, with divers and armoured aliens later on, and capsules to catch for new weapons. | Left/Right, "Pressed" and "Released". A fires (hold to repeat; Up also fires), B is the laser. |
| **Asteroid Orbit** | Fly through asteroids that pull on you. Land gently on one to reload; a black hole leads to the next sector. | The directions thrust, "Pressed" and "Released" (the diagonals too, where the controller has them). A fires, B is the shockwave. |
| **Stick Bridge** | Grow a candy cane up from your gift box and drop it across the gap to walk over; land it on the red bow for a PERFECT. Two players can split the model. | Hold any direction, or A/B, to grow it; let go to drop it. The other control before the first drop brings in a second player. |
| **Sky Jump** | Blast off and keep climbing on coins and blasts; a star smashes through clouds, bats and meteors. Fall off the bottom and it's over. Two players can race on the same course. | Up launches, Left/Right steer, "Pressed" and "Released"; or B and A steer left and right. The other control before launch starts a race. |
| **Reindeer Run** | An endless runner on a snowy night: jump the logs, presents, snowmen and creeks, duck the boughs, icicles and owls, and grab candy canes. A second reindeer can join in a lane of its own. | Up jumps (hold for higher), Down ducks. A and B do the same for the second reindeer. |
| **Road Race** | Drive down a snowy road past the traffic as it speeds up, with presents for points, turbo stars, a snowplough and oncoming cars. A second player gets a road of their own. | Up/Down change lane; alone, Right is faster and Left brakes. B and A (up and down) drive the second car. |
| **Snowball Fight** | Two teams of elves on snowy hills over icy water take turns throwing snowballs against the wind. Every snowball blows a crater in the snow and knocks elves off ledges and into the water. Alone, the computer plays green. | On your turn: Left/Right walk, Up/Down aim, hold A and let go to throw, B hops. A at the start of the computer's turn takes its team over. |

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
  entry at a time. A game left paused for a minute with nobody at the menu ends, and
  so does one where no button has been pressed for two minutes, so an abandoned game
  doesn't hold the model.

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

### Two players

Snake, Stacker, Flap, Stick Bridge, Sky Jump, Reindeer Run, Road Race and Snowball Fight can be
played by two, and each has a **Two players** option:

- **Yes, on one controller** (the default): the directions are the first player's and the A/B
  buttons the second's, who joins by pressing them. A second controller, if there is one, works
  just like the first.
- **Yes, with two controllers**: the second controller - the one whose name on the Joysticks page
  ends in 2 - is the second player's, and the first controller is all the first player's, A/B
  included. The second player joins by pressing anything on theirs.
- **No**: one player, and every button plays that player, so a stray press can't split the model
  or bring in a player nobody is playing.

In Snowball Fight the computer plays the green team until a second player takes it over (A at the
start of its turn on one controller, or the second controller's first press); with No it always
does.

### Sound

The games have sound effects, off until **Sound effects** is ticked in the Sound section of the
Arcade Games page, which also has their volume and where they play (Linux only):

- **Automatic** plays through PipeWire into the sink FPP's own media plays to, so the games are
  mixed with any media FPP is playing and go through the same output group.
- **Another PipeWire sink** can be picked instead, such as an output group set up for the games
  on FPP's Audio page.
- The games play as one PipeWire stream, `fpp_arcade`, open while a game is on a model and closed
  a few seconds after, so the sound card can go idle between games.
- On a player without PipeWire they play through ALSA: Automatic is ALSA's default device, and a
  sound card can be picked by name. While anything else is playing on that card the games are
  silent; they try it again every few seconds.
- The sounds come with the plugin, in `sounds/<game>/`. [SOUNDS.md](SOUNDS.md) lists each game's
  sounds and when they play, and how they were made.
- To replace one, put a 16-bit WAV file of the same name in
  `media/plugindata/fpp-arcade/sounds/<game>/` on the player and save the Arcade Games page.

### Cheat codes

Two codes, entered during a game (not on its pause menu), each press within 2 seconds of the
last:

- **Up Up Down Down Left Right Left Right B A Start**: the last level, or where a game that never
  ends is at its hardest.
- **Up Up Down Down Left Right Left Right A B Start**: the next level, as if this one were cleared.
  Handy for trying each level in turn.

The directions play as usual; the B, A and Start that finish a code are kept from the game, so
nothing fires, drops or pauses. With two controllers set to play two players, the first
controller enters them. To have the games ignore the codes, untick **Cheat codes** on the Arcade
Games page.

| Game | Last level | Next level |
|------|-----------|-----------|
| **Breakout** | The final level (the snowman, unless he's turned off), with 9 lives. | As a cleared level: the next one, with its two extra lives; after the last, the win. |
| **Tetris** | Full drop speed (reached at 14 lines). The board stays. | The next level's speed, as if its lines were cleared. |
| **Stacker** | Level 17: the tallest tower (60 rows), at full speed from its first row. | The next level, with a fresh tower. |
| **Frogger** | Level 10, with 8 spare frogs. | The next level. |
| **Maze Chase** | Level 10, or the level the narrow maze starts at if that's later, with 9 lives. | The next level. |
| **Barrel Climb** | The level where the barrels are at their fastest (at least 9), with 9 lives. | The next level. |
| **Star Defenders** | Wave 14, the fortress (or the wave you're on, if that's later), with 9 lives, 5 lasers and the piercing shot. | The next wave. |
| **Asteroid Orbit** | The sector where the rock count stops growing (at least 10), with full fuel and ammo, 9 shockwaves and 5 lives. | The next sector. |
| **Stick Bridge** | The narrowest, farthest boxes (level 25). | Five boxes on: 5 points and 5 levels. |
| **Sky Jump** | The hardest stretch of the climb, with 9 lives and a star. | One stretch harder. |
| **Reindeer Run** | Top speed, with every kind of obstacle. | The next step of speed. |
| **Road Race** | The top stretch's speed and traffic, with 9 lives. | The next stretch's. |
| **Snowball Fight** | Nothing: there's one fight. | The team whose turn it is wins; on the computer's turn, the player does. |

The last level never takes you back from a later one, and the next level earns the extra life that
clearing the level would have. A code entered while you're losing a life does nothing.

Pong, Snake, Flap and Light Memory have no levels and ignore both: every press of a code is theirs.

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
