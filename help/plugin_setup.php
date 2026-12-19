<p>
The FPP Arcade plugin plays games on Pixel Overlay Models. Each game on this page has a card: the model it plays on,
whether it is enabled, its options (each explained under it) and the controls it uses. The number on a card is the
game's place in the list, which is what the <b>FPP Arcade Select Game</b> command takes. <b>Play</b> starts a saved game
on its model, and Save applies the list without restarting FPP.
</p>
<p>
The games are played with <b>FPP Arcade Button</b> commands, from a GPIO input, the FPP Arcade Joysticks page or any
other FPP event. Send both the "Pressed" and "Released" event for each button, since several games act while a
button is held.
</p>

<div class='fppTableWrapper fppTableWrapperAsTable'>
<div class='fppTableContents'>
<table class="fppTable"><thead><tr><th>Game</th><th>Controls</th></tr></thead>
<tbody>
<tr><td>Tetris</td><td>Left/Right move, Down drops faster, Up or A rotates, B rotates back.</td></tr>
<tr><td>Pong</td><td>Which buttons move each paddle is the Controls option. With Multi-Player, the second controller
(the one whose name ends in 2) moves the second paddle, or with one controller B and A do.</td></tr>
<tr><td>Snake</td><td>The directions steer. A or B brings in a second snake for a duel; then B turns it left and A right.</td></tr>
<tr><td>Breakout</td><td>Left/Right move the paddle. A, B or Fire launches the ball and fires the lasers.</td></tr>
<tr><td>Stacker</td><td>Any direction, A, B or Fire drops the row. A second player joins at the start of a level
for a race.</td></tr>
<tr><td>Flap</td><td>Up flaps the yellow bird. A or B brings in and flaps a second, blue bird.</td></tr>
<tr><td>Light Memory</td><td>The four directions, one for each triangle.</td></tr>
<tr><td>Frogger</td><td>The four directions hop. A speeds the traffic up a step and B slows it back down.</td></tr>
<tr><td>Maze Chase</td><td>The four directions turn.</td></tr>
<tr><td>Barrel Climb</td><td>Left/Right walk and Up/Down climb, while held. A jumps.</td></tr>
<tr><td>Star Defenders</td><td>Left/Right move, while held. A fires (hold to keep firing), B fires the laser.</td></tr>
<tr><td>Asteroid Orbit</td><td>The directions thrust, while held. A fires, B sets off the shockwave.</td></tr>
<tr><td>Stick Bridge</td><td>Hold any direction, or A/B, to grow the stick, and let go to drop it. A second player
joins before the first drop.</td></tr>
<tr><td>Sky Jump</td><td>Up launches and Left/Right steer, while held. A second player steers with B and A, and joins
before launch for a race.</td></tr>
<tr><td>Reindeer Run</td><td>Up jumps (hold for higher) and Down ducks. A and B do the same for a second reindeer.</td></tr>
<tr><td>Road Race</td><td>Up/Down change lane; alone, Right is faster and Left brakes. B and A (up and down) drive a
second car.</td></tr>
<tr><td>Snowball Fight</td><td>On your turn: Left/Right walk, Up/Down aim, hold A and let go to throw, B hops. A at the
start of the computer's turn takes its team over.</td></tr>
</tbody>
</table>
</div>
</div>
<p>
The games a second player can join have a <b>Two players</b> option. The table has the default, one controller shared
by two: the directions for the first player and A/B for the second. With two controllers, the second one (the one
whose name on the FPP Arcade Joysticks page ends in 2) is the second player's and plays the way the first player's
does. With No there is one player, and every button plays that player.
</p>
<p>
The <b>Sound</b> section turns the games' sound effects on and sets their volume and where they play: into the same
PipeWire sink as FPP's media, mixed with it, or another sink such as an output group of their own.
</p>
<p>
<b>Cheat codes</b>: two button codes, entered during a game, jump to its last level or its next one; the plugin's
README lists them and what each game does. Untick the box to have the games ignore them.
</p>
<p>
On every game, Select steps to the model's next game and Start pauses the game being played, with a menu to resume,
restart or exit it.
</p>
