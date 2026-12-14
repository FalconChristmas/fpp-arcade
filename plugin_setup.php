
<?
function returnIfExists($json, $setting) {
    if ($json == null) {
        return "";
    }
    if (array_key_exists($setting, $json)) {
        return $json[$setting];
    }
    return "";
}

function convertAndGetSettings() {
    global $settings;
        
    $cfgFile = $settings['configDirectory'] . "/plugin.fpp-arcade.json";
    if (file_exists($cfgFile)) {
        $j = file_get_contents($cfgFile);
        $json = json_decode($j, true);
        return $json;
    }
    $j = "{\"games\": []}";
    return json_decode($j, true);
}

$pluginJson = convertAndGetSettings();
?>


<div id="global" class="settings">
<legend>FPP Arcade Config</legend>

<script>

var arcadeConfig = <? echo json_encode($pluginJson, JSON_PRETTY_PRINT); ?>;


// One option: a number box, or a list when choices is given. n is its place
// in the row (the class SaveGame() looks for), name what the game reads.
function ArcadeOption(n, label, name, def, min, max, step, title, choices) {
    var html = "<span style='white-space: nowrap;' title=\"" + (title || "") + "\">" + label + ": ";
    if (choices) {
        html += "<select class='option" + n + "' data-optionname='" + name + "'>";
        for (var i = 0; i < choices.length; i++) {
            html += "<option value='" + choices[i][0] + "'" + (choices[i][0] == def ? " selected" : "") + ">" + choices[i][1] + "</option>";
        }
        html += "</select>";
    } else {
        html += "<input type='number' value='" + def + "' min='" + min + "' max='" + max + "' step='" + (step || 1)
              + "' class='option" + n + "' data-optionname='" + name + "'/>";
    }
    return html + "</span>&nbsp; ";
}
var ARCADE_YESNO = [['1', 'Yes'], ['0', 'No']];
var ARCADE_FILL = "In game cells. 0 fills the model.";

function GetTetrisOptions() {
    var html = ArcadeOption(1, "Rows", "Rows", 20, 0, 50, 1, "0 fills the model.");
    html += ArcadeOption(2, "Colums", "Colums", 11, 0, 30, 1, "0 fills the model.");
    html += ArcadeOption(3, "Pixel Scaling", "Pixel Scaling", 1, 1, 20, 1, "Each game cell is this many LEDs square.");
    return html;
}
function GetPongOptions() {
    var html = ArcadeOption(1, "Pixel Scaling", "Pixel Scaling", 1, 1, 20, 1, "Each game cell is this many LEDs square.");
    html += ArcadeOption(2, "Controls", "Controls", '1', 0, 0, 1,
        "Which buttons move each paddle. Multi-Player: the second player's controller is the one whose name ends in 2; with one controller, B and A move the second paddle.",
        [['1', 'Up/Down and Left/Right'], ['2', 'UpLeft/DownLeft and UpRight/DownRight'], ['3', 'Up/Left and Right/Down'], ['4', 'Multi-Player']]);
    html += ArcadeOption(3, "Fastest ball", "Top Speed", 1.8, 1, 5, 0.1, "The ball speeds up as the game goes on, to this many times its starting speed. 1 keeps it the same.");
    html += ArcadeOption(4, "Seconds to top speed", "Speed Up", 90, 5, 1800, 1, "Seconds of play before the ball is at its fastest.");
    html += ArcadeOption(5, "Playfield Width", "Playfield Width", 0, 0, 500, 1, ARCADE_FILL);
    html += ArcadeOption(6, "Playfield Height", "Playfield Height", 0, 0, 500, 1, ARCADE_FILL);
    return html;
}
function GetSnakeOptions() {
    var html = ArcadeOption(1, "Pixel Scaling", "Pixel Scaling", 1, 1, 20, 1, "Each game cell is this many LEDs square.");
    html += ArcadeOption(2, "Playfield Width", "Playfield Width", 0, 0, 500, 1, ARCADE_FILL);
    html += ArcadeOption(3, "Playfield Height", "Playfield Height", 0, 0, 500, 1, ARCADE_FILL);
    return html;
}
function GetBreakoutOptions() {
    var html = ArcadeOption(1, "Brick width", "Brick Width", 0, 0, 10, 1, "LEDs. 0 picks one.");
    html += ArcadeOption(2, "Gap between bricks", "Brick Spacing", '1', 0, 0, 1, "Side by side.", ARCADE_YESNO);
    html += ArcadeOption(3, "Gap between rows", "Row Gap", '0', 0, 0, 1, "No stacks the rows edge to edge, with taller bricks where they fit, under an open strip the ball can get into.", ARCADE_YESNO);
    html += ArcadeOption(4, "Space above bricks", "Space Above", 3, 0, 50, 1, "LEDs open above the top row when rows are stacked.");
    html += ArcadeOption(5, "Most bricks per row", "Max Bricks", 0, 0, 100, 1, "0 uses each level's own.");
    html += ArcadeOption(6, "Paddle width", "Paddle Width", 0, 0, 100, 1, "LEDs. 0 picks one.");
    html += ArcadeOption(7, "Ball speed", "Ball Speed", 0.8, 0.1, 5, 0.1, "0.8 is normal.");
    html += ArcadeOption(8, "Fastest ball", "Top Speed", 1.3, 1, 5, 0.1, "Each level is 10% faster (the paddle too), up to this many times level 1.");
    html += ArcadeOption(9, "Paddle speed", "Paddle Speed", 1.4, 0.3, 3, 0.05, "How fast the paddle moves at level 1; it speeds up with the ball from there.");
    html += ArcadeOption(10, "Capsule chance", "Capsule Chance", 20, 0, 100, 1, "Percent of broken bricks that drop a power-up capsule.");
    html += ArcadeOption(11, "Final boss hits", "Boss Hits", 16, 0, 99, 1, "After the last level, a snowman throwing snowballs: the hits it takes to beat him. 0 leaves him out.");
    html += ArcadeOption(12, "Playfield Width", "Playfield Width", 0, 0, 500, 1, "In LEDs. 0 fits the bricks.");
    return html;
}

function GameChanged(sel) {
    var val = $(sel).val();
    var html = "";
    if (val == "Tetris") {
        html = GetTetrisOptions();
    } else if (val == "Pong") {
        html = GetPongOptions();
    } else if (val == "Snake") {
        html = GetSnakeOptions();
    } else if (val == "Breakout") {
        html = GetBreakoutOptions();
    }
    $(sel).parent().parent().find(".GameOptions").html(html);
}

var uniqueId = 1;
var modelOptions = "";
function AddArcade() {
    var id = $("#arcadeTableBody > tr").length + 1;
    var html = "<tr class='fppTableRow";
    if (id % 2 != 0) {
        html += " oddRow'";
    }
    html += "'><td class='colNumber rowNumber'>" + id + ".</td><td><input type='checkbox' checked class='enabled'></input><span style='display: none;' class='uniqueId'>" + uniqueId + "</span></td>";
    html += "<td><select class='game' onChange='GameChanged(this);'>";
    html += "<option value='Tetris'>Tetris</option>";
    html += "<option value='Pong'>Pong</option>";
    html += "<option value='Snake'>Snake</option>";
    html += "<option value='Breakout'>Breakout</option>";
    html += "</select></td>";
    html += "<td><select class='model'>";
    html += modelOptions;
    html += "</select></td>";
    html += "<td><select class='overlayType'><option value='Overwrite'>Overwrite</option><option value='Transparent'>Transparent</option></select></td>";
    
    html += "<td class='GameOptions'>";
    html += GetTetrisOptions();
    html += "</td>"
    html += "</tr>";
    
    $("#arcadeTableBody").append(html);

    newRow = $('#arcadeTableBody > tr').last();
    $('#arcadeTableBody > tr').removeClass('selectedEntry');
    DisableButtonClass('deleteEventButton');
    uniqueId++;

    return newRow;
}

function SaveGame(row) {
    var enabled = $(row).find('.enabled').is(":checked");
    var game = $(row).find('.game').val();
    var model = $(row).find('.model').val();
    var overlay = $(row).find('.overlayType').val();

    var options = [];
    var i = 0;
    for (var x = 1; x <= 20; x++) {
        var v = $(row).find('.option' + x);
        if (typeof v != "undefined") {
            var name = v.data('optionname');
            if (typeof name != "undefined") {
                var value = v.val();
                options[i++] = {
                    "name": name,
                    "value": value
                };
            }
        }
    }

    var json = {
        "enabled": enabled,
        "game": game,
        "model": model,
        "overlay": overlay,
        "options": options
    };
    return json;
}

function SaveArcade() {
    var arcadeConfig = { "games" : [] };
    var i = 0;
    $("#arcadeTableBody > tr").each(function() {
        arcadeConfig["games"][i++] = SaveGame(this);
    });
    
    var data = JSON.stringify(arcadeConfig);
    $.ajax({
        type: "POST",
        url: 'api/configfile/plugin.fpp-arcade.json',
        dataType: 'json',
        async: false,
        data: data,
        processData: false,
        contentType: 'application/json',
        success: function (data) {
           SetRestartFlag(2);
        }
    });
}


function RenumberRows() {
    var id = 1;
    $('#arcadeTableBody > tr').each(function() {
        $(this).find('.rowNumber').html('' + id++ + '.');
        $(this).removeClass('oddRow');

        if (id % 2 != 0) {
            $(this).addClass('oddRow');
        }
    });
}
function RemoveArcade() {
    if ($('#arcadeTableBody').find('.selectedEntry').length) {
        $('#arcadeTableBody').find('.selectedEntry').remove();
        RenumberRows();
    }
    DisableButtonClass('deleteEventButton');
}


$(document).ready(function() {
                  
    $('#arcadeTableBody').sortable({
        update: function(event, ui) {
            RenumberRows();
        },
        item: '> tr',
        scroll: true
    }).disableSelection();

    $('#arcadeTableBody').on('mousedown', 'tr', function(event,ui){
        $('#arcadeTableBody tr').removeClass('selectedEntry');
        $(this).addClass('selectedEntry');
        EnableButtonClass('deleteEventButton');
    });
});

</script>
<div>
<table border=0>
<tr><td colspan='2'>
        <input type="button" value="Save" class="buttons genericButton" onclick="SaveArcade();">
        <input type="button" value="Add" class="buttons genericButton" onclick="AddArcade();">
        <input id="delButton" type="button" value="Delete" class="deleteEventButton disableButtons genericButton" onclick="RemoveArcade();">
    </td>
</tr>
</table>

<p style="margin: 4px 0 10px 0;">
    The <b>#</b> column is the game's row number. To jump directly to a game from a GPIO
    button or other FPP event, create an <b>FPP Arcade Select Game</b> command with
    <b>Game</b> set to that row number and <b>Target</b> set to the game's model.
</p>

<div class='fppTableWrapper fppTableWrapperAsTable'>
<div class='fppTableContents'>
<table class="fppTable" id="arcadeTable"  width='100%'>
<thead><tr class="fppTableHeader"><th>#</th><th>Enabled</th><th>Game</th><th>Model</th><th>Overlay</th><th>Options</th></tr></thead>
<tbody id='arcadeTableBody'>
</tbody>
</table>
</div>
</div>

</div>

<script>
$.ajax({
        url: "api/models",
        type: 'GET',
        async: false,
        contentType: 'application/json',
        success: function(data) {
            data.forEach( function(item, index) {
                modelOptions += "<option value='" + item["Name"] + "'>" + item["Name"] + "</option>\n";
            });
        },
        error: function() {
        }
});
                  


$.each(arcadeConfig["games"], function( key, val ) {
    var row = AddArcade();
    $(row).find('.enabled').prop('checked', val["enabled"]);
    $(row).find('.model').val(val["model"]);
    $(row).find('.game').val(val["game"]);
       
    if (val["overlay"] != null) {
       $(row).find('.overlayType').val(val["overlay"]);
    }
    GameChanged($(row).find('.game'));

    for (var i = 0; i < val['options'].length; i++) {
       for (var y = 1; y <= 20; y++) {
            var v = $(row).find('.option' + y);
           if (typeof v != "undefined") {
               var name = v.data('optionname');
                if (typeof name != "undefined") {
                    if (name == val["options"][i]["name"]) {
                        v.val(val["options"][i]["value"]);
                    }
                }
            }
       }
    }
});
</script>
</div>
