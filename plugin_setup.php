<?
// The game list lives in config/plugin.fpp-arcade.json as {"games": [...]},
// each {enabled, game, model, overlay, options: [{name, value}]}. The plugin
// watches that file, so saving here applies without restarting FPP. A game's
// number is its place in that list, which is what "FPP Arcade Select Game"
// takes, so the page keeps the list in file order.
$cfgFile = $settings['configDirectory'] . "/plugin.fpp-arcade.json";
$arcadeConfig = ["games" => []];
// fppd reads the file leniently (a BOM, comments and trailing commas all
// load), PHP doesn't. A file fppd plays but this page can't read must not be
// shown as an empty list, or the next Save would replace every game in it.
$arcadeLoadError = "";
if (file_exists($cfgFile)) {
    $raw = file_get_contents($cfgFile);
    if (substr($raw, 0, 3) === "\xEF\xBB\xBF") {
        $raw = substr($raw, 3);
    }
    if (trim($raw) !== "") {
        $saved = json_decode($raw, true);
        if (!is_array($saved)) {
            $arcadeLoadError = "config/plugin.fpp-arcade.json could not be read (" . json_last_error_msg() .
                "). Fix or remove the file; this page won't save over it.";
        } else {
            if (!isset($saved["games"]) || !is_array($saved["games"])) {
                $saved["games"] = [];
            }
            $arcadeConfig = $saved;
        }
    }
}
$pluginName = basename(dirname(__FILE__));
?>

<style>
#arcadePage { max-width: 980px; }
#arcadePage .arcadeIntro { margin: 0 0 12px 0; }
#arcadePage .arcadeStatus { padding: 8px 12px; margin: 8px 0 12px 0; border-left: 5px solid #888; background: rgba(128,128,128,0.12); }
#arcadePage .arcadeStatus div { margin: 2px 0; }
#arcadePage .arcadeStatus b { display: inline-block; min-width: 190px; }
#arcadePage .arcadeError { color: #d9534f; margin-left: 10px; }
#arcadePage .arcadeSound > div { margin: 0 0 10px 0; }
#arcadePage .arcadeDirty { color: #d98e04; margin-left: 10px; display: none; }
#arcadePage h3 { margin: 26px 0 8px 0; font-size: 1.15em; }

/* One card per game. */
#arcadePage .game { border: 1px solid rgba(128,128,128,0.45); border-radius: 6px; margin: 0 0 10px 0; }
#arcadePage .game.off { opacity: 0.55; }
#arcadePage .gameHead { display: flex; align-items: center; gap: 10px; padding: 8px 10px; flex-wrap: wrap;
    background: rgba(128,128,128,0.12); border-radius: 6px 6px 0 0; }
#arcadePage .gameNum { font-weight: bold; font-size: 1.1em; min-width: 26px; text-align: center;
    border-radius: 4px; background: rgba(128,128,128,0.3); padding: 1px 4px; }
#arcadePage .gameName { font-weight: bold; font-size: 1.05em; }
#arcadePage .gameHead .spacer { flex: 1 1 auto; }
#arcadePage .gameHead label { margin: 0; font-weight: normal; white-space: nowrap; }
#arcadePage .gameHead .buttons { min-width: 34px; margin: 0; }
#arcadePage .gameBody { padding: 4px 12px 10px 12px; }
#arcadePage .gameAbout { opacity: 0.8; font-size: 0.92em; margin: 6px 0 4px 0; }
#arcadePage .gameControls { font-size: 0.88em; margin: 0 0 6px 0; }
#arcadePage .gameControls span { display: inline-block; border: 1px solid rgba(128,128,128,0.6); border-radius: 3px;
    padding: 0 5px; margin: 1px 2px; font-family: monospace; }
#arcadePage .missing { color: #d9534f; font-size: 0.9em; margin: 6px 0 0 0; }
#arcadePage table.opts { border-collapse: collapse; width: 100%; table-layout: fixed; }
#arcadePage table.opts td { padding: 5px 0; vertical-align: top; }
#arcadePage table.opts td:first-child { width: 210px; padding-right: 16px; padding-top: 8px; }
#arcadePage table.opts input[type=number] { width: 90px; }
#arcadePage .hint { opacity: 0.7; font-size: 0.88em; margin-top: 3px; max-width: 560px; }
#arcadePage .noOpts { opacity: 0.6; font-size: 0.9em; margin: 6px 0; }
#arcadePage .addRow { display: flex; gap: 8px; align-items: center; flex-wrap: wrap; margin-top: 8px; }
/* Phones: labels above controls, and the card header wraps. */
@media (max-width: 640px) {
    #arcadePage table.opts, #arcadePage table.opts tbody, #arcadePage table.opts tr, #arcadePage table.opts td { display: block; width: auto; }
    #arcadePage table.opts td:first-child { width: auto; padding: 8px 0 2px 0; font-weight: 600; }
    #arcadePage table.opts td { padding: 2px 0 6px 0; }
    #arcadePage .arcadeStatus b { display: block; }
}
</style>

<div id="arcadePage" class="settings">
<legend>FPP Arcade Config</legend>
<p class="arcadeIntro">Games played on Pixel Overlay Models. On each model the Select button steps through its games.
The number on each game is its place in this list: to jump straight to a game from a GPIO button or other FPP event,
use the <b>FPP Arcade Select Game</b> command with <b>Game</b> set to that number and <b>Target</b> to the game's model.
Buttons and joysticks are set up on <a href="plugin.php?plugin=<?= $pluginName ?>&page=joysticks.php">FPP Arcade Joysticks</a>.
Saving applies straight away, without restarting FPP, and stops any game being played.</p>

<div id="arcadeStatus" class="arcadeStatus">Checking...</div>

<div>
    <input type="button" id="arcadeSaveButton" value="Save" class="buttons genericButton" onclick="arcadeSave();">
    <span id="arcadeDirty" class="arcadeDirty">Unsaved changes</span>
    <span id="arcadeError" class="arcadeError"></span>
</div>

<h3>Games</h3>
<div id="arcadeGames"></div>

<h3>Add a game</h3>
<div class="addRow">
    <select id="arcadeAddGame"></select>
    on
    <select id="arcadeAddModel"></select>
    <input type="button" value="Add" class="buttons genericButton" onclick="arcadeAdd();">
</div>
<div class="hint">It goes at the end of the list. Click Save to keep it.</div>

<h3>Sound</h3>
<div id="arcadeSound" class="arcadeSound">
    <div><label><input type="checkbox" id="arcadeSoundOn"> Sound effects</label>
        <div class="hint">Each game plays the sounds that come with the plugin on this player. To replace
        one, put a WAV file of the same name in <code>media/plugindata/fpp-arcade/sounds/&lt;game&gt;/</code> (the game's name
        in lower case with no spaces: <code>mazechase</code>); <code>SOUNDS.md</code> in the plugin lists the names.</div></div>
    <div class="arcadeSoundMore"><label>Play to
        <select id="arcadeSoundDevice">
            <option value="auto">Automatic (where FPP's media plays)</option>
<?
// With PipeWire (every FPP 10 player) the choices are its sinks, which the
// script below asks FPP for: the games play into one like any other stream,
// mixed with whatever else plays there. Sound cards are opened directly only
// on a player without it.
$arcadePipeWire = function_exists('IsPipeWireBackend') && IsPipeWireBackend();
if (!$arcadePipeWire) {
// The player's sound cards, by ALSA's own name for each (which stays the same
// when the card numbers change), so a player with onboard sound and a USB
// card can say which. /proc/asound/cards: " 1 [Device         ]: USB-Audio - USB Audio Device".
// Only a card that can play is listed (not a webcam's microphone), with its
// first playback device: /proc/asound/card1/pcm0p.
if (is_readable('/proc/asound/cards')) {
    foreach (file('/proc/asound/cards') as $line) {
        if (preg_match('/^\s*(\d+)\s+\[(\S+)\s*\]:\s*(.*?)\s*$/', $line, $m) && stripos($m[3], 'Dummy') === false) {
            $devs = array();
            foreach (glob('/proc/asound/card' . $m[1] . '/pcm*p') ?: array() as $pcm) {
                if (preg_match('/pcm(\d+)p$/', $pcm, $d)) {
                    $devs[] = intval($d[1]);
                }
            }
            if (empty($devs)) {
                continue;
            }
            $what = preg_replace('/^.*? - /', '', $m[3]);
            echo '            <option value="plughw:CARD=' . htmlspecialchars($m[2]) . ',DEV=' . min($devs) . '">' . htmlspecialchars($what) . "</option>\n";
        }
    }
}
}
?>
        </select></label>
<? if ($arcadePipeWire) { ?>
        <div class="hint">Automatic plays into the same PipeWire sink as FPP's media, mixed with it. Or pick another sink,
        such as an output group of its own set up on FPP's Audio page.</div></div>
<? } else { ?>
        <div class="hint">Automatic plays where FPP's own audio plays, mixed with any media. A card picked by name is opened
        by the games directly, for a card of their own: while anything else is playing on it they are silent, and try it
        again every few seconds.</div></div>
<? } ?>
    <div class="arcadeSoundMore"><label>Volume (%)
        <input type="number" id="arcadeSoundVolume" min="0" max="100" step="1" style="width: 80px"></label></div>
</div>

<h3>Cheat codes</h3>
<div class="arcadeSound">
    <div><label><input type="checkbox" id="arcadeCheatCodes"> Cheat codes</label>
        <div class="hint">Two button codes, entered during a game, that jump to its last level or its next one; the
        plugin's README lists them and what each game does. Untick to have the games ignore them.</div></div>
</div>
</div>

<script>
var arcadeConfig = <?= json_encode($arcadeConfig) ?>;
var ARCADE_LOAD_ERROR = <?= json_encode($arcadeLoadError) ?>;
var arcadeModels = [];
// Edits made, and how many of them the file has. Counting rather than a flag
// means an edit made while a Save is on its way still counts as unsaved.
var arcadeEdits = 0, arcadeSavedEdits = 0;

// Every game, what it is, how it's played, and its options. Option names are
// what the game reads from the config, so they can't change (Tetris's
// "Colums" included).
var ARCADE_PS = { name: 'Pixel Scaling', label: 'Pixel scaling', type: 'number', def: 1, min: 1, max: 20,
                  hint: 'Each game cell is this many LEDs square.' };
var ARCADE_PW = { name: 'Playfield Width', label: 'Playfield width', type: 'number', def: 0, min: 0, max: 500, hint: 'In game cells. 0 fills the model.' };
var ARCADE_PH = { name: 'Playfield Height', label: 'Playfield height', type: 'number', def: 0, min: 0, max: 500, hint: 'In game cells. 0 fills the model.' };
// For a game with a smallest playfield (in cells, walls and borders included).
function ARCADE_PF(w, h) {
    var least = ' A smaller size plays at the smallest the game can use, ' + w + ' x ' + h + '.';
    return [{ name: 'Playfield Width', label: 'Playfield width', type: 'number', def: 0, min: 0, max: 500, hint: ARCADE_PW.hint + least },
            { name: 'Playfield Height', label: 'Playfield height', type: 'number', def: 0, min: 0, max: 500, hint: ARCADE_PH.hint + least }];
}
// For the games drawn on a canvas (ArcadeCanvas.h): 0 picks a scale from the model's size.
var ARCADE_PSA_HINT = 'How many LEDs each way a game pixel is, for a dense panel. 0 picks one: 1 on a model under 120 x 50, 2 on 128 x 64, 3 on 192 x 96.';
var ARCADE_PSA = { name: 'Pixel Scaling', label: 'Pixel scaling', type: 'number', def: 0, min: 0, max: 20, hint: ARCADE_PSA_HINT };
var ARCADE_LIVES = { name: 'Lives', label: 'Lives', type: 'number', def: 3, min: 1, max: 9 };
// Extra Life, for the games with levels and lives; what = 'levels', 'waves'...
function ARCADE_EXTRA(what) {
    return { name: 'Extra Life', label: 'Extra life every (' + what + ')', type: 'number', def: 3, min: 0, max: 99,
             hint: 'A life for every so many ' + what + ' cleared, given as the next one starts. 0 for none.' };
}
var ARCADE_YESNO = [['1', 'Yes'], ['0', 'No']];
// For the games a second player joins by pressing the other control.
var ARCADE_TWO_CHOICES = [['1', 'Yes, on one controller'], ['2', 'Yes, with two controllers'], ['0', 'No']];
var ARCADE_TWO = { name: 'Two Players', label: 'Two players', type: 'select', def: '1', choices: ARCADE_TWO_CHOICES,
                   hint: 'On one controller: the directions are the first player\'s and A/B the second\'s. With two controllers: the second one (the one whose name on the Joysticks page ends in 2) is the second player\'s, and all of the first is the first player\'s. No keeps it to one player, so a stray press can\'t bring in a second.' };
var ARCADE_TWO_TEAMS = { name: 'Two Players', label: 'Two players', type: 'select', def: '1', choices: ARCADE_TWO_CHOICES,
                   hint: 'On one controller: the computer plays green until someone presses A at the start of its turn, then the two teams pass the controller. With two controllers: green is the second controller\'s (the one whose name on the Joysticks page ends in 2), from its first press. No: the computer always plays green.' };

var ARCADE_GAMES = {
    'Tetris': { about: 'Falling blocks.', controls: ['Left/Right move', 'Up or A rotate', 'B rotate back', 'Down faster'],
        options: [{ name: 'Rows', label: 'Rows', type: 'number', def: 20, min: 0, max: 500, hint: '0, or more than fit, fills the model.' },
                  { name: 'Colums', label: 'Columns', type: 'number', def: 11, min: 0, max: 500, hint: '0, or more than fit, fills the model.' }, ARCADE_PS] },
    'Pong': { about: 'Two paddles, one ball.', controls: ['Up/Down: player 1', 'Left/Right or B/A: player 2 (see Controls)'],
        options: [ARCADE_PS,
                  { name: 'Controls', label: 'Controls', type: 'select', def: '1',
                    choices: [['1', 'Up/Down and Left/Right'], ['2', 'UpLeft/DownLeft and UpRight/DownRight'], ['3', 'Up/Left and Right/Down'],
                              ['4', 'Multi-Player']],
                    hint: 'Which buttons move each paddle. Multi-Player: the second player\'s controller is the one whose name ends in 2; with one controller, B and A move the second paddle.' },
                  { name: 'Top Speed', label: 'Fastest ball', type: 'number', def: 1.8, min: 1, max: 5, step: 0.1,
                    hint: 'The ball speeds up as the game goes on, to this many times its starting speed. 1 keeps it the same.' },
                  { name: 'Speed Up', label: 'Seconds to top speed', type: 'number', def: 90, min: 5, max: 1800,
                    hint: 'Seconds of play before the ball is at its fastest.' }, ARCADE_PW, ARCADE_PH] },
    'Snake': { about: 'Eat, grow, and don\'t hit yourself. A second player joins with A or B for a duel.',
        controls: ['Directions steer', 'A/B: the second snake (B turns left, A right)'], options: [ARCADE_TWO, ARCADE_PS].concat(ARCADE_PF(8, 6)) },
    'Breakout': { about: 'Bat the ball into the bricks, with power-ups.', controls: ['Left/Right move', 'A/B launch or fire'],
        options: [{ name: 'Brick Width', label: 'Brick width', type: 'number', def: 0, min: 0, max: 100, hint: 'LEDs. 0 picks one.' },
                  { name: 'Brick Spacing', label: 'Gap between bricks', type: 'select', def: '1', choices: ARCADE_YESNO, hint: 'Side by side.' },
                  { name: 'Row Gap', label: 'Gap between rows', type: 'select', def: '0', choices: ARCADE_YESNO,
                    hint: 'No stacks the rows edge to edge, with taller bricks where they fit, under an open strip the ball can get into.' },
                  { name: 'Space Above', label: 'Space above bricks', type: 'number', def: 3, min: 0, max: 50,
                    hint: 'LEDs open above the top row when rows are stacked.' },
                  { name: 'Max Bricks', label: 'Most bricks per row', type: 'number', def: 0, min: 0, max: 500, hint: '0 uses each level\'s own.' },
                  { name: 'Paddle Width', label: 'Paddle width', type: 'number', def: 0, min: 0, max: 500, hint: 'LEDs. 0 picks one.' },
                  { name: 'Ball Speed', label: 'Ball speed', type: 'number', def: 0.8, min: 0.1, max: 5, step: 0.1, hint: '0.8 is normal.' },
                  { name: 'Top Speed', label: 'Fastest ball', type: 'number', def: 1.3, min: 1, max: 5, step: 0.1,
                    hint: 'Each level is 10% faster (the paddle too), up to this many times level 1.' },
                  { name: 'Paddle Speed', label: 'Paddle speed', type: 'number', def: 1.4, min: 0.3, max: 3, step: 0.05,
                    hint: 'How fast the paddle moves at level 1; it speeds up with the ball from there.' },
                  { name: 'Capsule Chance', label: 'Capsule chance', type: 'number', def: 20, min: 0, max: 100,
                    hint: 'Percent of broken bricks that drop a power-up capsule.' },
                  { name: 'Boss Hits', label: 'Final boss hits', type: 'number', def: 16, min: 0, max: 99,
                    hint: 'After the last level, a snowman throwing snowballs: the hits it takes to beat him. 0 leaves him out.' },
                  { name: 'Playfield Width', label: 'Playfield width', type: 'number', def: 0, min: 0, max: 500, hint: 'In LEDs. 0 fits the bricks.' }] },
    'Frogger': { about: 'Hop across the road and the river.', controls: ['Directions hop', 'A traffic faster', 'B traffic slower'],
        options: [ARCADE_PSA, { name: 'Lanes', label: 'Lanes', type: 'number', def: 5, min: 1, max: 20 },
                  { name: 'River Speed', label: 'River speed', type: 'number', def: 1, min: 1, max: 10 },
                  { name: 'Road Speed', label: 'Road speed', type: 'number', def: 1, min: 1, max: 10 },
                  { name: 'Speed Variability', label: 'Speed variety (%)', type: 'number', def: 20, min: 0, max: 100, hint: 'How much lanes differ from each other.' },
                  ARCADE_EXTRA('levels')].concat(ARCADE_PF(12, 7)) },
    'Maze Chase': { about: 'Eat the dots, dodge the ghosts. A new maze every level.', controls: ['Directions turn'],
        options: [ARCADE_LIVES, { name: 'Lives Per Level', label: 'Extra lives each level', type: 'number', def: 2, min: 0, max: 9,
                           hint: 'Lives earned for clearing a level, given as the next one starts (up to 9 in all). 0 for none.' },
                  { name: 'Narrow From', label: 'Narrow maze from level', type: 'number', def: 4, min: 0, max: 99,
                           hint: 'Levels before this have paths two LEDs wide; from this level on, one LED. 0 keeps them wide.' }, ARCADE_PSA] },
    'Barrel Climb': { about: 'Climb the girders and reach the person at the top while barrels roll down.',
        controls: ['Left/Right walk (hold)', 'Up/Down climb', 'A jump'],
        options: [ARCADE_LIVES, ARCADE_EXTRA('levels'),
                  { name: 'Barrels Every', label: 'Barrels every (seconds)', type: 'number', def: 6, min: 1, max: 30, step: 0.1,
                    hint: 'How often the ape throws on level 1.' },
                  { name: 'Barrels Sooner', label: 'Sooner each level (seconds)', type: 'number', def: 0.6, min: 0, max: 10, step: 0.1,
                    hint: 'How much more often it throws on each new level. 0 keeps it the same.' },
                  { name: 'Fastest Barrels', label: 'Fastest (seconds)', type: 'number', def: 3.2, min: 0.8, max: 20, step: 0.1,
                    hint: 'The quickest it ever gets.' },
                  { name: 'Short From', label: 'More girders from level', type: 'number', def: 6, min: 0, max: 99,
                    hint: 'From this level the climber is two LEDs tall and the girders closer together, so there are more of them to climb (six on a 25-tall wall, from five). 0 keeps three-LED climbers.' }, ARCADE_PSA] },
    'Star Defenders': { about: 'Hold off the marching aliens from behind the shields. A new formation each wave, armoured aliens from wave 4, divers from wave 3, and capsules to catch for new weapons.',
        controls: ['Left/Right move (hold)', 'A fire', 'B laser'],
        options: [ARCADE_LIVES, ARCADE_EXTRA('waves'), { name: 'Start Wave', label: 'Start at wave', type: 'number', def: 1, min: 1, max: 99,
                           hint: 'Higher starts harder: later formations, armour and divers.' }, ARCADE_PSA] },
    'Asteroid Orbit': { about: 'Fly through asteroids that pull on you. Land gently to reload; a black hole leads to the next sector.',
        controls: ['Directions thrust (hold)', 'A fire', 'B shockwave'],
        options: [{ name: 'Asteroids', label: 'Asteroids at the start', type: 'number', def: 0, min: 0, max: 12, hint: '0 fits the model.' },
                  { name: 'Gravity', label: 'Gravity (%)', type: 'number', def: 100, min: 0, max: 300 }, ARCADE_LIVES,
                  ARCADE_EXTRA('sectors'), ARCADE_PSA] },
    'Stick Bridge': { about: 'Hold to grow a candy cane up from your gift box, let go to drop it across the gap, and walk over; land it on the red bow for a PERFECT. Two players split the wall.',
        controls: ['Hold any direction (or A/B) to grow, let go to drop', 'The other control before the first drop: two players'], options: [ARCADE_TWO, ARCADE_PSA] },
    'Sky Jump': { about: 'Blast off and keep climbing on coins and blasts; a star smashes through clouds, bats and meteors. Fall off the bottom and it\'s over. Two players race side by side on the same course.',
        controls: ['Up launch, Left/Right steer', 'A/B: launch, B left, A right', 'The other control before launch (or just after): a race'],
        options: [{ name: 'Lives', label: 'Lives', type: 'number', def: 1, min: 1, max: 9, hint: 'Falls each climber can take; all but the last blast it back up from the bottom.' },
                  { name: 'Speed', label: 'Speed (%)', type: 'number', def: 100, min: 50, max: 200, hint: 'The pace of the whole game. Lower is easier to follow on the wall.' }, ARCADE_TWO, ARCADE_PSA] },
    'Reindeer Run': { about: 'An endless runner on a snowy night: jump the logs, presents, snowmen and creeks, duck the boughs, icicles and owls, and grab candy canes. A second reindeer joins in a lane of its own.',
        controls: ['Up jump (hold: higher), Down duck', 'A/B: a second reindeer (A jump, B duck)'],
        options: [{ name: 'Speed', label: 'Speed (%)', type: 'number', def: 100, min: 25, max: 300, hint: 'Slows or speeds up the whole game, jumps included, so it plays the same with more or less time to react.' },
                  { name: 'Speed Up', label: 'Seconds to top speed', type: 'number', def: 80, min: 10, max: 900, hint: 'How long the run takes to reach top speed, in six steps.' }, ARCADE_TWO, ARCADE_PSA] },
    'Road Race': { about: 'Drive down a snowy road past the traffic as it speeds up: presents for points, turbo stars, a snowplough and oncoming cars. A second player joins with the other control and the wall splits into two roads.',
        controls: ['Up/Down: change lane (alone, Right faster, Left brake)', 'B/A: the blue car (B up, A down)', 'The other control any time: a second car joins'],
        options: [ARCADE_LIVES, ARCADE_TWO, ARCADE_PSA] },
    'Snowball Fight': { about: 'Two teams of elves on snowy hills over icy water take turns throwing snowballs against the wind, like the artillery games with worms: walk, hop, aim, throw. Every snowball blows a crater in the snow and knocks elves away from the blast - off ledges and into the water. The last team standing wins. Alone, the computer plays green.',
        controls: ['On your turn: Left/Right walk, B hop', 'Up/Down aim, hold A to charge, let go to throw', 'A at the start of the computer\'s turn: play that team'],
        options: [{ name: 'Elves', label: 'Elves a team', type: 'number', def: 3, min: 1, max: 3, hint: 'Two at most on a wall under 40 wide.' },
                  { name: 'Health', label: 'Health each elf', type: 'number', def: 4, min: 1, max: 9, hint: 'A direct hit costs 2, a near miss or a hard landing 1; the water, all of it.' },
                  { name: 'Turn Time', label: 'Turn time (seconds)', type: 'number', def: 20, min: 5, max: 60, hint: 'Seconds to walk, aim and throw before the turn passes.' },
                  { name: 'Wind', label: 'Strongest wind', type: 'number', def: 5, min: 0, max: 10, hint: '0 for no wind; 5 drifts a throw across the wall about 9 LEDs.' },
                  { name: 'Computer Skill', label: 'Computer skill', type: 'number', def: 3, min: 1, max: 5, hint: 'How well the computer aims when it plays the green elf.' }, ARCADE_TWO_TEAMS, ARCADE_PSA] },
    'Stacker': { about: 'Drop the sliding row onto the stack; the overhang falls off. Two players race side by side.',
        controls: ['Directions or A/B drop', 'The other control at a level start: a race'], options: [ARCADE_TWO, ARCADE_PSA] },
    'Flap': { about: 'Flap through the gaps in the pipes, one bird or two.', controls: ['Up: the yellow bird', 'A/B: the blue bird'],
        options: [ARCADE_TWO, { name: 'Pixel Scaling', label: 'Pixel scaling', type: 'number', def: 0, min: 0, max: 20,
                    hint: ARCADE_PSA_HINT + ' At 2 or more the bird and pipes are drawn in finer detail, not just bigger.' }] },
    'Light Memory': { about: 'Repeat the growing sequence of lit triangles.', controls: ['Directions, one per triangle'], options: [ARCADE_PSA] }
};

// The game a running effect is: an effect's name is its game's without the
// spaces ("MazeChase"). '' for an effect that isn't one of ours.
function arcadeGameOfEffect(effect) {
    for (var name in ARCADE_GAMES) {
        if (name.replace(/ /g, '') === effect) return name;
    }
    return '';
}
function arcadeEsc(s) { return $('<div>').text(String(s)).html().replace(/"/g, '&quot;'); }
function arcadeOpt(g, name) {
    var o = (g.options || []).filter(function (x) { return x.name === name; });
    return o.length ? o[0].value : undefined;
}

// Every game gets every option its form shows, filled from the saved value or
// the default. A number option that is blank or not a number (an older page
// saved a cleared box as "") is what the game reads as its default, so it is
// shown as that. Options the form doesn't know are kept as they were.
function arcadeNormalise(g) {
    var def = ARCADE_GAMES[g.game];
    g.options = g.options || [];
    if (!g.overlay) g.overlay = 'Overwrite';
    if (def) {
        def.options.forEach(function (o) {
            var v = arcadeOpt(g, o.name);
            if (v === undefined) {
                g.options.push({ name: o.name, value: String(o.def) });
            } else if (o.type === 'number' && (v === null || String(v).trim() === '' || isNaN(Number(v)))) {
                arcadeSetOpt(g, o.name, String(o.def));
            }
        });
    }
    return g;
}

function arcadeSetOpt(g, name, v) {
    var o = g.options.filter(function (x) { return x.name === name; });
    if (o.length) o[0].value = v; else g.options.push({ name: name, value: v });
}

// Sound settings are the file's "sound" object: {enabled, device, volume}.
// Anything else saved there is kept.
var ARCADE_SOUND_DEFAULTS = { enabled: false, device: 'auto', volume: 80 };
var ARCADE_PIPEWIRE = <? echo $arcadePipeWire ? 'true' : 'false'; ?>;
function arcadeSoundSettings() {
    var s = arcadeConfig.sound;
    if (!s || typeof s !== 'object' || Array.isArray(s)) s = arcadeConfig.sound = {};
    if (typeof s.enabled !== 'boolean') s.enabled = s.enabled === true || s.enabled === 'true' || s.enabled === 1;
    if (typeof s.device !== 'string' || !s.device) s.device = ARCADE_SOUND_DEFAULTS.device;
    var v = Number(s.volume);
    s.volume = (s.volume === '' || s.volume === null || !isFinite(v)) ? ARCADE_SOUND_DEFAULTS.volume : Math.max(0, Math.min(100, Math.round(v)));
    return s;
}
function arcadeShowSound() {
    var s = arcadeSoundSettings();
    // The cheat codes are on unless the file says false.
    $('#arcadeCheatCodes').prop('checked', arcadeConfig.cheatCodes !== false);
    $('#arcadeSoundOn').prop('checked', s.enabled);
    if (!$('#arcadeSoundDevice option').filter(function () { return this.value === s.device; }).length) {
        // A card or sink that isn't there just now: keep it, so saving doesn't lose it.
        $('#arcadeSoundDevice').append($('<option class="arcadeNotFound">').val(s.device).text(s.device.replace(/^pw:/, '') + ' (not found)'));
    }
    $('#arcadeSoundDevice').val(s.device);
    $('#arcadeSoundVolume').val(s.volume);
    $('#arcadeSound .arcadeSoundMore').toggle(s.enabled);
}
$(document).on('change', '#arcadeSoundOn, #arcadeSoundDevice, #arcadeSoundVolume', function () {
    var s = arcadeSoundSettings();
    s.enabled = $('#arcadeSoundOn').is(':checked');
    s.device = $('#arcadeSoundDevice').val();
    var v = parseInt($('#arcadeSoundVolume').val(), 10);
    s.volume = isNaN(v) ? ARCADE_SOUND_DEFAULTS.volume : Math.max(0, Math.min(100, v));
    arcadeShowSound();
    arcadeChanged();
});

$(document).on('change', '#arcadeCheatCodes', function () {
    arcadeConfig.cheatCodes = $(this).is(':checked');
    arcadeChanged();
});

function arcadeIsDirty() { return arcadeEdits !== arcadeSavedEdits; }
function arcadeShowDirty() { $('#arcadeDirty').toggle(arcadeIsDirty()); }
function arcadeChanged() { arcadeEdits++; arcadeShowDirty(); }

// Redrawing replaces every card, so put the keyboard focus back on the control
// that had it (in card focusIndex, when the card moved).
var ARCADE_FOCUSABLE = ['gModel', 'gEnabled', 'gOverlay', 'gPlay', 'gUp', 'gDown', 'gDelete', 'gOpt'];
function arcadeRender(focusIndex) {
    var focus = null, a = document.activeElement;
    if (a && $(a).closest('#arcadeGames .game').length) {
        var cls = ARCADE_FOCUSABLE.filter(function (c) { return $(a).hasClass(c); })[0];
        if (cls) {
            focus = { i: focusIndex !== undefined ? focusIndex : arcadeIndex(a), cls: cls, name: $(a).data('name') };
        }
    }
    arcadeDraw();
    if (focus) {
        var el = $('#arcadeGames .game[data-i="' + focus.i + '"] .' + focus.cls).filter(function () {
            return focus.name === undefined || $(this).data('name') === focus.name;
        }).first();
        if (el.length && !el.prop('disabled')) el.trigger('focus');
    }
}

function arcadeDraw() {
    var html = '', games = arcadeConfig.games;
    games.forEach(function (g, i) {
        var def = ARCADE_GAMES[g.game];
        var models = arcadeModels.indexOf(g.model) < 0 ? arcadeModels.concat([g.model]) : arcadeModels;
        html += '<div class="game' + (g.enabled ? '' : ' off') + '" data-i="' + i + '">';
        html += '<div class="gameHead">';
        html += '<span class="gameNum" title="Its number for FPP Arcade Select Game">' + (i + 1) + '</span>';
        html += '<span class="gameName">' + arcadeEsc(g.game) + '</span>';
        html += '<label>on <select class="gModel">' + models.map(function (m) {
                    return '<option value="' + arcadeEsc(m) + '"' + (g.model === m ? ' selected' : '') + '>' + arcadeEsc(m) + '</option>';
                }).join('') + '</select></label>';
        html += '<label><input type="checkbox" class="gEnabled"' + (g.enabled ? ' checked' : '') + '> Enabled</label>';
        html += '<label>Overlay <select class="gOverlay">' +
                ['Overwrite', 'Transparent'].map(function (o) {
                    return '<option' + (g.overlay === o ? ' selected' : '') + '>' + o + '</option>';
                }).join('') + '</select></label>';
        html += '<span class="spacer"></span>';
        html += '<button type="button" class="buttons gPlay" title="Start it on the model (save first)"' + (g.enabled && def ? '' : ' disabled') + '><i class="fas fa-play"></i> Play</button>';
        html += '<button type="button" class="buttons gUp" title="Move up"' + (i === 0 ? ' disabled' : '') + '><i class="fas fa-chevron-up"></i></button>';
        html += '<button type="button" class="buttons gDown" title="Move down"' + (i === games.length - 1 ? ' disabled' : '') + '><i class="fas fa-chevron-down"></i></button>';
        html += '<button type="button" class="buttons gDelete" title="Remove"><i class="fas fa-trash"></i></button>';
        html += '</div><div class="gameBody">';
        if (arcadeModels.length && arcadeModels.indexOf(g.model) < 0) {
            html += '<div class="missing">The model ' + arcadeEsc(g.model) + ' isn\'t in FPP\'s Pixel Overlay Models any more.</div>';
        }
        if (def) {
            html += '<div class="gameAbout">' + arcadeEsc(def.about) + '</div>';
            html += '<div class="gameControls">' + def.controls.map(function (c) { return '<span>' + arcadeEsc(c) + '</span>'; }).join('') + '</div>';
            html += '<table class="opts">';
            def.options.forEach(function (o) {
                var v = arcadeOpt(g, o.name);
                html += '<tr><td>' + arcadeEsc(o.label) + '</td><td>';
                if (o.type === 'select') {
                    html += '<select class="gOpt" data-name="' + arcadeEsc(o.name) + '">' + o.choices.map(function (c) {
                        return '<option value="' + arcadeEsc(c[0]) + '"' + (String(v) === String(c[0]) ? ' selected' : '') + '>' + arcadeEsc(c[1]) + '</option>';
                    }).join('') + '</select>';
                } else {
                    html += '<input type="number" class="gOpt" data-name="' + arcadeEsc(o.name) + '" value="' + arcadeEsc(v) + '"' +
                            ' min="' + o.min + '" max="' + o.max + '" step="' + (o.step || 1) + '">';
                }
                if (o.hint) html += '<div class="hint">' + arcadeEsc(o.hint) + '</div>';
                html += '</td></tr>';
            });
            html += '</table>';
        } else {
            html += '<div class="noOpts">This version of the plugin doesn\'t know this game; it is kept as it is.</div>';
        }
        html += '</div></div>';
    });
    if (!games.length) {
        html = '<div class="hint">No games yet. Add one below.</div>';
    }
    $('#arcadeGames').html(html);
}

function arcadeIndex(el) { return parseInt($(el).closest('.game').data('i'), 10); }

// Swap a game with its neighbour. Their numbers swap with them.
function arcadeMove(i, dir) {
    var games = arcadeConfig.games, j = i + dir;
    if (j < 0 || j >= games.length) return;
    var t = games[i]; games[i] = games[j]; games[j] = t;
    arcadeChanged();
    arcadeRender(j);
}

$('#arcadeGames').on('change', '.gEnabled', function () {
    arcadeConfig.games[arcadeIndex(this)].enabled = this.checked;
    arcadeChanged();
    arcadeRender();
}).on('change', '.gOverlay', function () {
    arcadeConfig.games[arcadeIndex(this)].overlay = $(this).val();
    arcadeChanged();
}).on('change', '.gModel', function () {
    arcadeConfig.games[arcadeIndex(this)].model = $(this).val();
    arcadeChanged();
    arcadeRender();
}).on('change input', '.gOpt', function () {
    arcadeSetOpt(arcadeConfig.games[arcadeIndex(this)], $(this).data('name'), String($(this).val()));
    arcadeChanged();
}).on('click', '.gUp', function () { arcadeMove(arcadeIndex(this), -1); })
  .on('click', '.gDown', function () { arcadeMove(arcadeIndex(this), 1); })
  .on('click', '.gDelete', function () {
    var i = arcadeIndex(this);
    if (!confirm('Remove ' + arcadeConfig.games[i].game + ' from ' + arcadeConfig.games[i].model + '? The games after it move up a number.')) return;
    arcadeConfig.games.splice(i, 1);
    arcadeChanged();
    arcadeRender();
}).on('click', '.gPlay', function () {
    $('#arcadeError').text('');
    if (arcadeIsDirty()) {
        $('#arcadeError').text('Save first, so the game has your changes.');
        return;
    }
    var i = arcadeIndex(this), g = arcadeConfig.games[i];
    // Pick it, then press Start - the same as a player would. Selecting the
    // game already being played leaves it running, and Start would then pause
    // it, so Start is only pressed when the model isn't running a game.
    arcadeCommand('FPP Arcade Select Game', [String(i + 1), g.model]).then(function () {
        return $.ajax({ url: 'api/overlays/model/' + encodeURIComponent(g.model), dataType: 'json', timeout: 5000 })
            .then(function (d) { return d; }, function () { return $.Deferred().resolve(null); });
    }).then(function (d) {
        if (d && typeof d === 'object' && d.effectRunning && d.effectName && d.effectName !== 'ArcadeTitle') {
            $('#arcadeError').text(g.model + ' is already running ' + (arcadeGameOfEffect(d.effectName) || d.effectName) + '. Start on its controller pauses it.');
            return;
        }
        return arcadeCommand('FPP Arcade Button', ['Start - Pressed', g.model]);
    }).always(function () {
        setTimeout(arcadeRefresh, 500);
        setTimeout(arcadeRefresh, 1500);
    });
});

// POST, as GET api/command/... is deprecated, and a model name in the path
// has '+' turned into a space on its way to fppd.
function arcadeCommand(command, args) {
    return $.ajax({ type: 'POST', url: 'api/command', contentType: 'application/json',
                    data: JSON.stringify({ command: command, args: args }), timeout: 10000 })
        .fail(function (xhr) {
            var why = xhr && xhr.responseText ? $.trim(String(xhr.responseText)).substring(0, 200) : '';
            $('#arcadeError').text(why ? command + ': ' + why : 'FPP did not respond to ' + command + '.');
        });
}

// Only what the games can't use: blank, not a number, a fraction where they
// read a whole number, or out of range. Disabled games aren't played, so they
// don't stop a Save.
function arcadeValidate() {
    var bad = '';
    arcadeConfig.games.forEach(function (g, i) {
        var def = ARCADE_GAMES[g.game];
        if (!def || !g.enabled) return;
        def.options.forEach(function (o) {
            if (o.type !== 'number' || bad) return;
            var s = String(arcadeOpt(g, o.name)).trim(), v = Number(s);
            var whole = !o.step;
            if (s === '' || isNaN(v) || (whole && !/^-?\d+$/.test(s)) || v < o.min || v > o.max) {
                bad = (i + 1) + ' ' + g.game + ': ' + o.label + ' must be ' + (whole ? 'a whole number ' : '') +
                      'between ' + o.min + ' and ' + o.max + '.';
            }
        });
    });
    return bad;
}

function arcadeSave() {
    if (ARCADE_LOAD_ERROR) {
        $('#arcadeError').text(ARCADE_LOAD_ERROR);
        return;
    }
    var bad = arcadeValidate();
    $('#arcadeError').text(bad);
    if (bad) return;
    var sent = arcadeEdits;
    $.ajax({
        type: 'POST', url: 'api/configfile/plugin.fpp-arcade.json', contentType: 'application/json',
        data: JSON.stringify(arcadeConfig, null, 2), processData: false, dataType: 'json'
    }).done(function (data) {
        // FPP answers a file it couldn't write with 200 and Status "Error".
        if (!data || data.Status !== 'OK') {
            $('#arcadeError').text('Could not save the settings' + (data && data.Message ? ': ' + data.Message : '.'));
            return;
        }
        arcadeSavedEdits = sent;
        arcadeShowDirty();
        $.jGrowl('Arcade games saved and loaded', { themeState: 'success' });
        setTimeout(arcadeRefresh, 600);
    }).fail(function () {
        $('#arcadeError').text('Could not save the settings.');
    });
}

function arcadeAdd() {
    var game = $('#arcadeAddGame').val(), model = $('#arcadeAddModel').val();
    if (!game || !model) return;
    arcadeConfig.games.push(arcadeNormalise({ enabled: true, game: game, model: model, overlay: 'Overwrite', options: [] }));
    arcadeChanged();
    arcadeRender();
    $('html, body').animate({ scrollTop: $('#arcadeGames .game').last().offset().top - 80 }, 300);
}

// What each model with games is doing now, from FPP. One round of requests at
// a time, each with a timeout, so a stuck fppd can't fill the browser's
// connections to FPP and hold up Save and every other FPP page.
var arcadeRefreshBusy = false;
function arcadeRefresh() {
    var names = [];
    arcadeConfig.games.forEach(function (g) { if (names.indexOf(g.model) < 0) names.push(g.model); });
    if (!names.length) {
        $('#arcadeStatus').text('No games are set up yet.');
        return $.Deferred().resolve();
    }
    if (arcadeRefreshBusy) return $.Deferred().resolve();
    arcadeRefreshBusy = true;
    var failed = false;
    return $.when.apply($, names.map(function (m) {
        return $.ajax({ url: 'api/overlays/model/' + encodeURIComponent(m), dataType: 'json', timeout: 5000 })
            .then(function (d) { return d; }, function (xhr) {
                if (!xhr || xhr.status === 0 || xhr.status >= 500) failed = true;
                return $.Deferred().resolve(null);
            });
    })).done(function () {
        var results = Array.prototype.slice.call(arguments);
        var html = '';
        names.forEach(function (m, k) {
            var d = results[k], what;
            if (failed && !d) what = 'FPP is not responding';
            else if (!d || typeof d !== 'object') what = 'not found';
            else if (d.effectRunning && d.effectName) what = d.effectName === 'ArcadeTitle' ? 'showing a game title'
                : (arcadeGameOfEffect(d.effectName) ? 'playing ' + arcadeGameOfEffect(d.effectName) : 'running ' + d.effectName);
            else what = d.isActive ? 'on, nothing running' : 'off';
            html += '<div><b>' + arcadeEsc(m) + '</b>' + arcadeEsc(what) + '</div>';
        });
        $('#arcadeStatus').html(html);
    }).always(function () { arcadeRefreshBusy = false; });
}

// The next poll starts 3 s after the last one finished, and not while the tab
// is hidden.
function arcadePoll() {
    var again = function () { setTimeout(arcadePoll, 3000); };
    if (document.hidden) { again(); return; }
    arcadeRefresh().always(again);
}

// PipeWire's sinks, by node name ("pw:fpp_group_default"), for the Play to list.
if (ARCADE_PIPEWIRE) {
    $.ajax({ url: 'api/pipewire/audio/sinks', dataType: 'json', timeout: 10000 }).done(function (sinks) {
        var sel = $('#arcadeSoundDevice');
        (sinks || []).forEach(function (k) {
            if (!k || !k.name) return;
            var v = 'pw:' + k.name;
            sel.find('option.arcadeNotFound').filter(function () { return this.value === v; }).remove();
            sel.append($('<option>').val(v).text(k.name));
        });
        arcadeShowSound();
    });
}

$.ajax({ url: 'api/models', dataType: 'json', timeout: 10000 }).done(function (data) {
    arcadeModels = (data || []).map(function (m) { return m.Name; });
}).fail(function () {
    $('#arcadeError').text('Could not read the Pixel Overlay Models from FPP; reload the page to try again.');
}).always(function () {
    arcadeConfig.games.forEach(arcadeNormalise);
    $('#arcadeAddGame').html(Object.keys(ARCADE_GAMES).map(function (g) { return '<option>' + arcadeEsc(g) + '</option>'; }).join(''));
    $('#arcadeAddModel').html(arcadeModels.map(function (m) { return '<option value="' + arcadeEsc(m) + '">' + arcadeEsc(m) + '</option>'; }).join(''));
    arcadeRender();
    arcadeShowSound();
    if (ARCADE_LOAD_ERROR) {
        $('#arcadeError').text(ARCADE_LOAD_ERROR);
        $('#arcadeSaveButton').prop('disabled', true);
    }
    arcadePoll();
});

window.addEventListener('beforeunload', function (e) {
    if (arcadeIsDirty()) { e.preventDefault(); e.returnValue = ''; }
});
</script>
