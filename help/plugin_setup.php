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
</tbody>
</table>
</div>
</div>
<p>
On every game, Select steps to the model's next game and Start pauses the game being played, with a menu to resume,
restart or exit it.
</p>
