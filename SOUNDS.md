# Game sounds

Every game plays sound effects by name: `sounds/<game>/<Name>.wav`, where `<game>` is the game's
name in lower case without spaces (`breakout`, `mazechase`). The tables below list each game's
names and when they play.

The bundled sounds are made with the synthesizer in `tools/sfx/`. Each game has a recipe,
`tools/sfx/games/<game>.py`, and `python3 tools/sfx/make_sounds.py [game ...]` renders the
recipes to `sounds/`. Rendering needs Python 3 with numpy and scipy; playing the sounds needs
neither, since the rendered files are part of the plugin. The files are written at 22.05 kHz to
keep them small (`--rate 44100` writes them at the synthesizer's own rate).

To replace a sound, put a file of the same name in
`media/plugindata/fpp-arcade/sounds/<game>/` on the player: it is played instead of the bundled
one. A name with no file in either place is silent. Files are 16-bit PCM WAV, at any sample
rate, mono or stereo.

All games play `GameSelected` when the game's title is shown. Pausing (Start) stops the game's
sounds and plays `arcade/Pause`; leaving the pause menu, by Resume or Restart, plays
`arcade/Unpause`. Those two are shared by every game, in `sounds/arcade/` (recipe
`tools/sfx/games/arcade.py`). Sounds marked *(quiet)* are played below full level by the game.

## Tetris
| Sound | When |
|---|---|
| StartGame | A new game or Restart |
| Move *(quiet)* | A sideways move that worked (at most every 70 ms) |
| Rotate | A rotation that worked |
| Lock | A piece lands without clearing lines |
| Single, Double, Triple, Tetris | 1-4 lines cleared |
| LevelUp | A clear that raises the level (instead of the line sound) |
| GameOver | No room for the next piece |

## Pong
| Sound | When |
|---|---|
| StartGame | A new game or Restart |
| Paddle, Wall | The ball bounces off a paddle, or the top or bottom wall |
| Point | Either player scores |
| GameOver | Someone reaches 5 |

## Snake
| Sound | When |
|---|---|
| StartGame | A new game or Restart |
| Turn *(quiet)* | The direction changes |
| Eat, Milestone | Food eaten; every 10th bite plays Milestone instead |
| GameOver | Hitting a wall or itself |

## Breakout
| Sound | When |
|---|---|
| StartLevel, LastLevel | A level starts, and again for the new ball after each lost life; LastLevel instead on the final level |
| BounceFromPaddle, StickToPaddle | The ball hits the paddle or is launched from it; it sticks, with the sticky paddle |
| BreakRegularBrick | A brick breaks, silver ones included |
| HitMetalBrick | A silver or gold brick is hit but holds (a file named `BreakMetalicBrick`, the older name, plays if there is no HitMetalBrick) |
| HitEnemy | The snowman is hit (likewise `HitNoBreak`, the older name) |
| BossThrow, BossDefeated | The snowman throws a snowball; he is beaten (without these files, FireLaser and BreakRegularBrick play) |
| FireLaser | A laser shot |
| GrowPaddle, ExtraLife, Shrill, Coin | Catching Expand, Extra Life, the power ball, any other power-up |
| LevelPortal | The paddle goes through the portal |
| LoseLife, LoseGame, WonGame | A life lost; game over; all levels cleared |
## Frogger
| Sound | When |
|---|---|
| Start | A new game or Restart |
| Hop, Bump | A hop; a hop into the edge, or A/B at the speed limit |
| SpeedUp, SpeedDown | A / B changes the traffic speed |
| Home, LevelClear | Reaching a home; the fifth home |
| ExtraLife | A frog earned for clearing levels (*Extra life every*), a moment after LevelClear |
| Splash, Squash | A life lost in the water; under a car |
| GameOver | The last life lost |

## Maze Chase
| Sound | When |
|---|---|
| Start | A new game or Restart (through READY) |
| WakaA, WakaB | Dots eaten, alternating |
| PowerPellet, Scared | A power pellet; the ghosts turn blue |
| EatGhost | A scared ghost caught |
| Death, LevelClear, GameOver | Caught; the last dot; the last life |
| ExtraLife | Lives earned for clearing a level (*Extra lives each level*), as the next level starts |

## Asteroid Orbit
| Sound | When |
|---|---|
| SectorStart | Each sector intro |
| Fire, Empty | A shot; A with no ammo |
| Thrust *(quiet)* | A soft puff every 0.22 s while thrusting |
| BreakLarge, BreakMedium, BreakSmall | A rock breaks, by size |
| Land, TakeOff, Reload *(quiet)* | Landing on a rock; leaving it; each ammo reloaded on it |
| Bounce | Bumping a rock while flashing after a respawn |
| CrystalFuel, CrystalAmmo, CrystalPulse | Each kind of crystal |
| Shockwave | B |
| Crash | The ship crashes |
| HoleOpen, Warp | The black hole opens; going through it |
| ExtraLife | A ship earned for clearing sectors (*Extra life every*), as the next sector starts |
| GameOver | The last life lost |

## Barrel Climb
| Sound | When |
|---|---|
| LevelStart | Each level's intro |
| Step *(quiet)*, Climb / Climb2 *(quiet)* | Walking (every other LED); each rung, alternating |
| Jump, Score | A jump; clearing a barrel (+100) |
| Throw, BarrelLand | The ape throws; a barrel lands on the girder below |
| Fall, Die | Walking or jumping off an edge; death |
| Rescue, GameOver | Reaching the person at the top; the last life lost |
| ExtraLife | A life earned for clearing levels (*Extra life every*), as the next level starts |

## Star Defenders
| Sound | When |
|---|---|
| WaveStart | Each wave intro |
| March1-4 | One per formation step, cycling, so it speeds up with the formation |
| Shoot, Laser | A shot; B |
| ArmourHit, AlienKill, DiverKill | Armour knocked off; an alien killed; a diver killed |
| Saucer *(quiet)*, SaucerHit | While the saucer is on screen; shooting it |
| PowerDouble, PowerRapid, PowerPierce, PowerShields, PowerLaser, ExtraLife | Catching each capsule |
| ExtraLife | Also a life earned for clearing waves (*Extra life every*), as the next wave starts |
| ShieldHit *(quiet)*, BombShot | A bomb hits a shield; a shot hits a bomb |
| Death, WaveClear, GameOver | The cannon destroyed; the last alien; the last life |

## Stacker
| Sound | When |
|---|---|
| LevelStart | Each tower's intro |
| Drop1-Drop29 | Each drop, a step up the C major scale from the row below: from C4 (Drop8), or lower so a tall tower ends on C7 |
| Perfect, Chop, Miss | An exact drop; an overhang falls off; a row misses |
| LevelClear, GameOver | The tower complete; GAME OVER |

## Flap
| Sound | When |
|---|---|
| Start, Flap *(quiet)* | The first flap; each later one |
| Score, Crash, GameOver | Passing a pipe; hitting a pipe or the ground; GAME OVER |

## Light Memory
| Sound | When |
|---|---|
| Up, Right, Down, Left | Each triangle's note (A4, C#5, E5, A5), shown and pressed |
| Wrong, RoundClear, GameOver | A wrong press or timeout; a round repeated; GAME OVER |

## Stick Bridge
| Sound | When |
|---|---|
| Start, Join | The first press starts the game; the other control joins for two players |
| Grow1-Grow20 *(quiet)* | The stick grows one LED, a semitone higher each |
| Drop, Land, Perfect | Let go; its end lands on the next box; right on the bow |
| Step *(quiet)*, Cross, Fall | The elf walking; reaching the next box; stepping off a stick that missed |
| GameOver | GAME OVER |

## Sky Jump
| Sound | When |
|---|---|
| Launch, Blast, Star | Blast-off (and a bounce off the snow); touching a blast; catching a star |
| Coin1-Coin8 *(quiet)* | Each coin; a quick run climbs the scale |
| StarOut, Smash, Hit | The star wearing off; smashing an enemy; knocked by one |
| Fall, Rescue, Higher | Off the bottom; a spare life blasting you back up; every 250 rows |
| Join, Count | A second player starts a race; its 3, 2, 1 |
| GameOver | GAME OVER |

## Reindeer Run
| Sound | When |
|---|---|
| Start | The first press, and a second reindeer joining |
| Jump, Land *(quiet)*, Duck *(quiet)* | A jump; landing; starting to duck |
| Candy *(quiet)*, Owl *(quiet)*, Faster | A candy cane; an owl coming on; each step of speed |
| Crash, Splash, GameOver | Hitting something; falling in a creek; GAME OVER |

## Road Race
| Sound | When |
|---|---|
| Start, Join | The 3-2-1-GO countdown (a car joining, or Restart); joining during the other's countdown |
| Engine1-Engine6 *(quiet)* | The engine hum, every 0.3 s, pitched by speed |
| Lane *(quiet)*, Bump *(quiet)*, Pass *(quiet)* | A lane change; trying to go past the kerb; overtaking |
| Horn *(quiet)*, Faster *(quiet)* | An oncoming car on its way; into a faster stretch |
| Pickup, Boost, Smash | A present; a turbo star; knocking a car away on turbo |
| Crash, Out | A life lost; one of two players out of lives |
| GameOver | Everyone out |

## Snowball Fight
| Sound | When |
|---|---|
| Start, Turn, Join | A game starts; each turn; a player takes over a team from the computer |
| Step *(quiet)*, Jump | Walking (every other LED); a hop |
| Aim *(quiet)*, Charge | Turning the aim; charging a throw |
| Throw, Splat, Hit, Miss | The throw; it blows a crater; it hits an elf; it flies off the side |
| Wind, Tick, TimeUp | A strong wind this turn; the last five seconds; time up |
| Land, Ouch, Splash | An elf landing (or dropping into a crater); landing hard enough to hurt; into the water (an elf, or a snowball) |
| KO | Knocked out |
| Win, GameOver | A person wins; the computer wins (or the game is abandoned) |
