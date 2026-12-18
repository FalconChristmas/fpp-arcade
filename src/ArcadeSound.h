#pragma once
// Sound effects for the games: short WAV clips mixed together and played on a
// sound card (Linux, through ALSA).
//
// A clip is <game>/<name>.wav, where <game> is the game's name in lower case
// without spaces ("Maze Chase" -> "mazechase"). It is looked for first in
// <media>/plugindata/fpp-arcade/sounds, then in the plugin's own sounds
// folder, so any sound can be replaced on a player. A clip that isn't there
// is silently skipped: a game calls play() for every event worth hearing, and
// the sounds are whatever files are in its folder. Clips are 16-bit PCM WAV;
// stereo is mixed down and other rates are resampled to 44.1 kHz.

#include <string>

namespace Json {
class Value;
}

namespace ArcadeSound {

// Apply the "sound" object from plugin.fpp-arcade.json: enabled (bool, off
// when missing), device ("auto" for ALSA's default device, "none", or an ALSA
// name such as "plughw:1,0") and volume (0-100). Values of the wrong kind
// fall back to those. Safe to call again with new settings.
void configure(const Json::Value &cfg);

// Play a clip. gain scales it (1 = as recorded).
void play(const std::string &game, const std::string &name, float gain = 1.0f);

// How long a clip plays, in ms: 0 when sound is off or there is no such file.
// Lets a game wait for a jingle to finish.
int lengthMs(const std::string &game, const std::string &name);

// Stop a game's clips (all clips when game is empty).
void stopAll(const std::string &game = "");

// Stop the mixer and close the sound card. Called before FPP unloads the plugin.
void shutdown();

// The sound folder name for a game's display name.
std::string folderFor(const std::string &gameName);

}  // namespace ArcadeSound
