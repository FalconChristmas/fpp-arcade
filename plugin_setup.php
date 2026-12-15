<?
// The game list lives in config/plugin.fpp-arcade.json as {"games": [...]},
// each {enabled, game, model, overlay, options: [{name, value}]}. The plugin
// watches that file, so saving here applies without restarting FPP. A game's
// number is its place in that list, which is what "FPP Arcade Select Game"
// takes, so the page keeps the list in file order.
$cfgFile = $settings['configDirectory'] . "/plugin.fpp-arcade.json";
$arcadeConfig = ["games" => []];
if (file_exists($cfgFile)) {
    $saved = json_decode(file_get_contents($cfgFile), true);
    if (is_array($saved) && isset($saved["games"]) && is_array($saved["games"])) {
        $arcadeConfig = $saved;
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
    <input type="button" value="Save" class="buttons genericButton" onclick="arcadeSave();">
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
</div>

<script>
var arcadeConfig = <?= json_encode($arcadeConfig) ?>;
var arcadeModels = [];

// Every game, what it is, how it's played, and its options. Option names are
// what the game reads from the config, so they can't change (Tetris's
// "Colums" included).
var ARCADE_PS = { name: 'Pixel Scaling', label: 'Pixel scaling', type: 'number', def: 1, min: 1, max: 20,
                  hint: 'Each game cell is this many LEDs square.' };
var ARCADE_PW = { name: 'Playfield Width', label: 'Playfield width', type: 'number', def: 0, min: 0, max: 500, hint: 'In game cells. 0 fills the model.' };
var ARCADE_PH = { name: 'Playfield Height', label: 'Playfield height', type: 'number', def: 0, min: 0, max: 500, hint: 'In game cells. 0 fills the model.' };
var ARCADE_YESNO = [['1', 'Yes'], ['0', 'No']];

var ARCADE_GAMES = {
    'Tetris': { about: 'Falling blocks.', controls: ['Left/Right move', 'Up or A rotate', 'B rotate back', 'Down faster'],
        options: [{ name: 'Rows', label: 'Rows', type: 'number', def: 20, min: 0, max: 50, hint: '0 fills the model.' },
                  { name: 'Colums', label: 'Columns', type: 'number', def: 11, min: 0, max: 30, hint: '0 fills the model.' }, ARCADE_PS] },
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
        controls: ['Directions steer', 'A/B: the second snake (B turns left, A right)'], options: [ARCADE_PS, ARCADE_PW, ARCADE_PH] },
    'Breakout': { about: 'Bat the ball into the bricks, with power-ups.', controls: ['Left/Right move', 'A/B launch or fire'],
        options: [{ name: 'Brick Width', label: 'Brick width', type: 'number', def: 0, min: 0, max: 10, hint: 'LEDs. 0 picks one.' },
                  { name: 'Brick Spacing', label: 'Gap between bricks', type: 'select', def: '1', choices: ARCADE_YESNO, hint: 'Side by side.' },
                  { name: 'Row Gap', label: 'Gap between rows', type: 'select', def: '0', choices: ARCADE_YESNO,
                    hint: 'No stacks the rows edge to edge, with taller bricks where they fit, under an open strip the ball can get into.' },
                  { name: 'Space Above', label: 'Space above bricks', type: 'number', def: 3, min: 0, max: 50,
                    hint: 'LEDs open above the top row when rows are stacked.' },
                  { name: 'Max Bricks', label: 'Most bricks per row', type: 'number', def: 0, min: 0, max: 100, hint: '0 uses each level\'s own.' },
                  { name: 'Paddle Width', label: 'Paddle width', type: 'number', def: 0, min: 0, max: 100, hint: 'LEDs. 0 picks one.' },
                  { name: 'Ball Speed', label: 'Ball speed', type: 'number', def: 0.8, min: 0.1, max: 5, step: 0.1, hint: '0.8 is normal.' },
                  { name: 'Top Speed', label: 'Fastest ball', type: 'number', def: 1.3, min: 1, max: 5, step: 0.1,
                    hint: 'Each level is 10% faster (the paddle too), up to this many times level 1.' },
                  { name: 'Paddle Speed', label: 'Paddle speed', type: 'number', def: 1.4, min: 0.3, max: 3, step: 0.05,
                    hint: 'How fast the paddle moves at level 1; it speeds up with the ball from there.' },
                  { name: 'Capsule Chance', label: 'Capsule chance', type: 'number', def: 20, min: 0, max: 100,
                    hint: 'Percent of broken bricks that drop a power-up capsule.' },
                  { name: 'Boss Hits', label: 'Final boss hits', type: 'number', def: 16, min: 0, max: 99,
                    hint: 'After the last level, a snowman throwing snowballs: the hits it takes to beat him. 0 leaves him out.' },
                  { name: 'Playfield Width', label: 'Playfield width', type: 'number', def: 0, min: 0, max: 500, hint: 'In LEDs. 0 fits the bricks.' }] }
};

function arcadeEsc(s) { return $('<div>').text(String(s)).html().replace(/"/g, '&quot;'); }
function arcadeOpt(g, name) {
    var o = (g.options || []).filter(function (x) { return x.name === name; });
    return o.length ? o[0].value : undefined;
}

// Every game gets every option its form shows, filled from the saved value or
// the default. Options the form doesn't know are kept as they were.
function arcadeNormalise(g) {
    var def = ARCADE_GAMES[g.game];
    g.options = g.options || [];
    if (!g.overlay) g.overlay = 'Overwrite';
    if (def) {
        def.options.forEach(function (o) {
            if (arcadeOpt(g, o.name) === undefined) {
                g.options.push({ name: o.name, value: String(o.def) });
            }
        });
    }
    return g;
}

function arcadeSetDirty(d) { $('#arcadeDirty').toggle(d); }

function arcadeRender() {
    var html = '', games = arcadeConfig.games;
    games.forEach(function (g, i) {
        var def = ARCADE_GAMES[g.game];
        var models = arcadeModels.indexOf(g.model) < 0 ? arcadeModels.concat([g.model]) : arcadeModels;
        html += '<div class="game' + (g.enabled ? '' : ' off') + '" data-i="' + i + '">';
        html += '<div class="gameHead">';
        html += '<span class="gameNum" title="Its number for FPP Arcade Select Game">' + (i + 1) + '</span>';
        html += '<span class="gameName">' + arcadeEsc(g.game) + '</span>';
        html += '<label>on <select class="gModel">' + models.map(function (m) {
                    return '<option' + (g.model === m ? ' selected' : '') + '>' + arcadeEsc(m) + '</option>';
                }).join('') + '</select></label>';
        html += '<label><input type="checkbox" class="gEnabled"' + (g.enabled ? ' checked' : '') + '> Enabled</label>';
        html += '<label>Overlay <select class="gOverlay">' +
                ['Overwrite', 'Transparent'].map(function (o) {
                    return '<option' + (g.overlay === o ? ' selected' : '') + '>' + o + '</option>';
                }).join('') + '</select></label>';
        html += '<span class="spacer"></span>';
        html += '<button type="button" class="buttons gPlay" title="Start it on the model (save first)"' + (g.enabled ? '' : ' disabled') + '><i class="fas fa-play"></i> Play</button>';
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
    arcadeSetDirty(true);
    arcadeRender();
}

$('#arcadeGames').on('change', '.gEnabled', function () {
    arcadeConfig.games[arcadeIndex(this)].enabled = this.checked;
    arcadeSetDirty(true);
    arcadeRender();
}).on('change', '.gOverlay', function () {
    arcadeConfig.games[arcadeIndex(this)].overlay = $(this).val();
    arcadeSetDirty(true);
}).on('change', '.gModel', function () {
    arcadeConfig.games[arcadeIndex(this)].model = $(this).val();
    arcadeSetDirty(true);
    arcadeRender();
}).on('change input', '.gOpt', function () {
    var g = arcadeConfig.games[arcadeIndex(this)], name = $(this).data('name'), v = String($(this).val());
    var o = g.options.filter(function (x) { return x.name === name; });
    if (o.length) o[0].value = v; else g.options.push({ name: name, value: v });
    arcadeSetDirty(true);
}).on('click', '.gUp', function () { arcadeMove(arcadeIndex(this), -1); })
  .on('click', '.gDown', function () { arcadeMove(arcadeIndex(this), 1); })
  .on('click', '.gDelete', function () {
    var i = arcadeIndex(this);
    if (!confirm('Remove ' + arcadeConfig.games[i].game + ' from ' + arcadeConfig.games[i].model + '? The games after it move up a number.')) return;
    arcadeConfig.games.splice(i, 1);
    arcadeSetDirty(true);
    arcadeRender();
}).on('click', '.gPlay', function () {
    if ($('#arcadeDirty').is(':visible')) {
        $('#arcadeError').text('Save first, so the game has your changes.');
        return;
    }
    var i = arcadeIndex(this), g = arcadeConfig.games[i];
    // Pick it, then press Start - the same as a player would.
    arcadeCommand('FPP Arcade Select Game', [String(i + 1), g.model]).then(function () {
        return arcadeCommand('FPP Arcade Button', ['Start - Pressed', g.model]);
    }).always(function () {
        setTimeout(arcadeRefresh, 500);
        setTimeout(arcadeRefresh, 1500);
    });
});

function arcadeCommand(command, args) {
    return $.get('api/command/' + [command].concat(args).map(encodeURIComponent).join('/'))
        .fail(function () { $('#arcadeError').text('FPP did not respond to ' + command + '.'); });
}

function arcadeValidate() {
    var bad = '';
    arcadeConfig.games.forEach(function (g, i) {
        var def = ARCADE_GAMES[g.game];
        if (!def) return;
        def.options.forEach(function (o) {
            if (o.type !== 'number' || bad) return;
            var v = parseFloat(arcadeOpt(g, o.name));
            if (isNaN(v) || v < o.min || v > o.max) {
                bad = (i + 1) + ' ' + g.game + ': ' + o.label + ' must be between ' + o.min + ' and ' + o.max + '.';
            }
        });
    });
    return bad;
}

function arcadeSave() {
    var bad = arcadeValidate();
    $('#arcadeError').text(bad);
    if (bad) return;
    $.ajax({
        type: 'POST', url: 'api/configfile/plugin.fpp-arcade.json', contentType: 'application/json',
        data: JSON.stringify(arcadeConfig, null, 2), processData: false
    }).done(function () {
        arcadeSetDirty(false);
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
    arcadeSetDirty(true);
    arcadeRender();
    $('html, body').animate({ scrollTop: $('#arcadeGames .game').last().offset().top - 80 }, 300);
}

// What each model with games is doing now, from FPP.
function arcadeRefresh() {
    var names = [];
    arcadeConfig.games.forEach(function (g) { if (names.indexOf(g.model) < 0) names.push(g.model); });
    if (!names.length) {
        $('#arcadeStatus').text('No games are set up yet.');
        return;
    }
    $.when.apply($, names.map(function (m) {
        return $.get('api/overlays/model/' + encodeURIComponent(m)).then(function (d) { return d; }, function () { return $.Deferred().resolve(null); });
    })).done(function () {
        var results = Array.prototype.slice.call(arguments);
        var html = '';
        names.forEach(function (m, k) {
            var d = results[k], what;
            if (!d || typeof d !== 'object') what = 'not found';
            else if (d.effectRunning && d.effectName) what = d.effectName === 'ArcadeTitle' ? 'showing a game title'
                : (ARCADE_GAMES[d.effectName] ? 'playing ' : 'running ') + d.effectName;
            else what = d.isActive ? 'on, nothing running' : 'off';
            html += '<div><b>' + arcadeEsc(m) + '</b>' + arcadeEsc(what) + '</div>';
        });
        $('#arcadeStatus').html(html);
    });
}

$.get('api/models').done(function (data) {
    arcadeModels = (data || []).map(function (m) { return m.Name; });
}).always(function () {
    arcadeConfig.games.forEach(arcadeNormalise);
    $('#arcadeAddGame').html(Object.keys(ARCADE_GAMES).map(function (g) { return '<option>' + arcadeEsc(g) + '</option>'; }).join(''));
    $('#arcadeAddModel').html(arcadeModels.map(function (m) { return '<option>' + arcadeEsc(m) + '</option>'; }).join(''));
    arcadeRender();
    arcadeRefresh();
    setInterval(arcadeRefresh, 3000);
});

window.addEventListener('beforeunload', function (e) {
    if ($('#arcadeDirty').is(':visible')) { e.preventDefault(); e.returnValue = ''; }
});
</script>
