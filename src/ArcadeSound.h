#pragma once
// Sound effects for the games: short WAV clips mixed together and played
// through PipeWire, with FPP's own audio, or on a sound card through ALSA.
//
// A clip is <game>/<name>.wav, where <game> is the game's name in lower case
// without spaces ("Maze Chase" -> "mazechase"). It is looked for first in
// <media>/plugindata/fpp-arcade/sounds, then in the plugin's own sounds
// folder, so any sound can be replaced on a player. A clip that isn't there
// is silently skipped: a game calls play() for every event worth hearing, and
// the sounds are whatever files are in its folder. Clips are 16-bit PCM WAV;
// stereo is mixed down and other rates are resampled to 44.1 kHz.
//
// Clips are read from disk on a thread of the engine's own, never on the
// caller's: preload() a game's folder when it is picked, and play() of a clip
// not read yet starts it as soon as it has been.
//
// Every clip is played for an owner, the overlay model the game is on, so the
// same game on two models stops only its own sounds.

#include <string>

namespace Json {
class Value;
}

namespace ArcadeSound {

// Apply the "sound" object from plugin.fpp-arcade.json: enabled (bool, off
// when missing), device ("auto" for where FPP's own media plays, "pw:<node>"
// for a PipeWire sink, "none", or an ALSA name such as "plughw:1,0") and
// volume (0-100). Values of the wrong kind fall back to those. Safe to call
// again with new settings; sound files are read again either way.
void configure(const Json::Value &cfg);

// Read every clip in a game's folder ahead of use, in the background.
void preload(const std::string &game);

// A game is on a model (true), or has gone (false). The output is open while
// any is, so a game's first sound isn't held up opening it, and closed a few
// seconds after the last, so the sound card and PipeWire can go idle.
void hold(bool playing);

// Play a clip for owner. gain scales it (1 = as recorded).
void play(const std::string &owner, const std::string &game, const std::string &name, float gain = 1.0f);

// How long a clip plays, in ms: 0 when sound is off or there is no such file.
// Lets a game wait for a jingle to finish. Reads the file if it hasn't been
// read yet, so ask after preload().
int lengthMs(const std::string &game, const std::string &name);

// Stop owner's clips of a game; an empty owner or game matches any.
void stopAll(const std::string &owner = "", const std::string &game = "");

// Stop the mixer and close the sound card. Called before FPP unloads the plugin.
void shutdown();

// The sound folder name for a game's display name.
std::string folderFor(const std::string &gameName);

}  // namespace ArcadeSound
