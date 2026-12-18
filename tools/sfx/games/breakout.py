"""Breakout: bright and glassy. Each thing the ball can hit has its own
material - the paddle a soft rubbery bop, a brick a brittle high crack, a
metal brick a ringing clang, the snowman a muffled thud - so a fast rally
can be followed by ear. The hits are tiny, because they come many times a
second; the tunes are a pulse lead over a triangle bass, in D."""

from synth import *


def lead_bass(lead, bass, beat, duty=0.25, **kw):
    return mix(melody(lead, beat, wave="pulse", duty=duty, vol=0.45, **kw),
               melody(bass, beat, wave="triangle", vol=0.5, legato=0.9))


def clang(freq, dur, vol=0.4):
    # Metal: sine partials that aren't harmonics of each other, the upper ones
    # dying first, behind a tick of noise for the strike.
    f = note(freq)
    return mix(tone(f, dur, wave="sine", vol=vol, attack=0.001, decay=dur / 2.5),
               tone(f * 1.48, dur, wave="sine", vol=vol * 0.7, attack=0.001, decay=dur / 3),
               tone(f * 2.71, dur, wave="sine", vol=vol * 0.5, attack=0.001, decay=dur / 5),
               noise(0.006, vol=vol * 0.6, attack=0.001, release=0.003, seed=21))


def crack(freq, dur=0.05, seed=22):
    # Something brittle breaking: a thin pulse chirping up over a snap of hiss.
    return mix(tone(freq, dur, wave="pulse", duty=0.125, vol=0.45, freq_end=note(freq) * 1.5,
                    attack=0.001, release=0.008, decay=dur / 2.5),
               noise(dur * 0.6, vol=0.35, attack=0.001, release=0.01, decay=dur / 5, seed=seed))


def thud(dur=0.085, seed=23):
    # Packed snow: dull smoothed noise over a triangle note dropping away.
    return mix(noise(dur, vol=0.6, smooth=0.9, attack=0.001, release=0.02, decay=dur / 3, seed=seed),
               tone(170, dur, wave="triangle", vol=0.55, freq_end=85, attack=0.001, decay=dur / 2.5))


SOUNDS = {
    # The title: a bouncing figure climbing to a held A.
    "GameSelected": lambda: lead_bass(
        [("D5", 1), ("A5", 1), ("F#5", 1), ("A5", 1), ("D6", 2), ("B5", 1), ("G5", 1),
         ("A5", 1), ("C#6", 1), ("E6", 1), ("C#6", 1), ("D6", 1), ("F#6", 1), ("A6", 4)],
        [("D3", 4), ("G3", 4), ("A3", 4), ("D3", 2), ("D4", 4)],
        0.085),
    # Ready: three quick steps up and a held note. Heard again after every
    # lost life, so it is short.
    "StartLevel": lambda: lead_bass(
        [("A4", 1), ("D5", 1), ("F#5", 1), ("A5", 3)],
        [("D3", 3), ("D4", 3)],
        0.075),
    # The same shape turned minor and low, over a bass creeping down a semitone.
    "LastLevel": lambda: lead_bass(
        [("D4", 1), ("F4", 1), ("A4", 1), ("D5", 2), ("C#5", 1), ("D5", 4)],
        [("D2", 3), ("D2", 2), ("C#2", 1), ("D2", 4)],
        0.11, duty=0.5, vibrato=0.2),
    # Rubbery: a rounded triangle note bending up a little, no click to it.
    "BounceFromPaddle": lambda: mix(
        tone("G4", 0.045, wave="triangle", vol=0.6, freq_end="B4", curve=0.5, attack=0.002, decay=0.03),
        tone("G5", 0.045, wave="sine", vol=0.15, freq_end="B5", curve=0.5, attack=0.002, decay=0.015)),
    # The bounce's note sagging downwards instead, with a wet smack on the front.
    "StickToPaddle": lambda: mix(
        tone("G4", 0.08, wave="triangle", vol=0.6, freq_end="C4", curve=0.6, attack=0.002, decay=0.04),
        noise(0.03, vol=0.3, smooth=0.75, attack=0.001, release=0.015, seed=24)),
    "HitMetalBrick": lambda: clang(2350, 0.09),
    "BreakRegularBrick": lambda: crack("E6"),
    "HitEnemy": lambda: thud(),
    # A snowball on its way: a whoosh of hiss swelling and fading, a note
    # falling under it.
    "BossThrow": lambda: mix(
        noise(0.28, vol=0.45, smooth=0.55, attack=0.12, release=0.14, seed=25),
        tone("A5", 0.28, wave="triangle", vol=0.4, freq_end="D4", curve=1.4, attack=0.03, release=0.08)),
    # He melts: his thud, a long wobbling slide down into slush, then three
    # bright notes for the win.
    "BossDefeated": lambda: seq(
        thud(),
        mix(tone("A4", 0.8, wave="pulse", duty=0.25, vol=0.4, freq_end="D2", curve=0.8,
                 vibrato=1.5, vib_rate=11, release=0.12),
            noise(0.8, vol=0.3, smooth=0.8, attack=0.1, release=0.3, seed=26)),
        silence(0.06),
        melody([("D6", 1), ("F#6", 1), ("A6", 3)], 0.07, wave="pulse", duty=0.25, vol=0.4)),
    # A buzzing saw dropping two octaves in a blink.
    "FireLaser": lambda: mix(
        tone("D7", 0.085, wave="saw", vol=0.4, freq_end="D5", curve=0.6, vibrato=1.0, vib_rate=55,
             attack=0.001, decay=0.05),
        tone("A6", 0.085, wave="pulse", duty=0.125, vol=0.15, freq_end="A4", curve=0.6, decay=0.04)),
    # Stretching: two voices starting together and sliding apart, one up an
    # octave and one down.
    "GrowPaddle": lambda: mix(
        tone("D5", 0.32, wave="pulse", duty=0.25, vol=0.4, freq_end="D6", release=0.05),
        tone("D5", 0.32, wave="triangle", vol=0.5, freq_end="D4", release=0.05)),
    "ExtraLife": lambda: melody([("D6", 1), ("F#6", 1), ("A6", 1), ("F#6", 1), ("A6", 1), ("D7", 3)], 0.05,
                                wave="pulse", duty=0.25, vol=0.45),
    # The power ball: a piercing trill a semitone wide, climbing.
    "Shrill": lambda: seq(*[
        tone(note("A6") * 2 ** ((i % 2 + i // 4) / 12), 0.03, wave="pulse", duty=0.125, vol=0.45,
             attack=0.001, release=0.004)
        for i in range(12)]),
    # Any other capsule: a low ping and a longer one a fifth above, ringing off.
    "Coin": lambda: seq(
        tone("E6", 0.05, wave="square", duty=0.5, vol=0.4, release=0.005),
        mix(tone("B6", 0.2, wave="square", duty=0.5, vol=0.4, decay=0.08, release=0.05),
            tone("B5", 0.2, wave="triangle", vol=0.3, decay=0.08, release=0.05))),
    # Through the portal: a run of rising slides, each starting higher than
    # the last, with a tremble on them.
    "LevelPortal": lambda: seq(*[
        tone(n, 0.075, wave="pulse", duty=0.25, vol=0.45, freq_end=note(n) * 2, vibrato=0.6, vib_rate=30,
             release=0.01)
        for n in ("D4", "A4", "D5", "A5", "D6", "A6")]),
    # The ball gone: a slide down with a wobble, and a bump at the bottom.
    "LoseLife": lambda: seq(
        tone("A5", 0.4, wave="pulse", duty=0.25, vol=0.45, freq_end="D3", curve=0.8, vibrato=0.8, vib_rate=12,
             release=0.03),
        mix(noise(0.1, vol=0.4, smooth=0.85, decay=0.04, seed=27),
            tone("D3", 0.1, wave="triangle", vol=0.5, freq_end="D2", decay=0.05))),
    # The title's figure coming down in D minor to a low held D.
    "LoseGame": lambda: lead_bass(
        [("A5", 1), ("F5", 1), ("D5", 1), ("A4", 1), ("Bb4", 2), ("G4", 1), ("E4", 1), ("F4", 1), ("E4", 1), ("D4", 5)],
        [("D3", 4), ("G2", 4), ("A2", 2), ("D2", 5)],
        0.1, duty=0.5, vibrato=0.15),
    # A fanfare: the title's figure, a run up the scale, and a long top D
    # with sparkles over it.
    "WonGame": lambda: mix(
        seq(lead_bass(
                [("D5", 1), ("A5", 1), ("F#5", 1), ("A5", 1), ("D6", 2), ("D6", 1), ("E6", 1),
                 ("F#6", 2), ("E6", 1), ("F#6", 1), ("G6", 2), ("F#6", 1), ("G6", 1),
                 ("A6", 1), ("B6", 1), ("C#7", 1), ("A6", 1)],
                [("D3", 2), ("A3", 2), ("D3", 2), ("F#3", 2), ("G3", 2), ("B3", 2), ("E3", 2), ("G3", 2),
                 ("A3", 2), ("A2", 2)],
                0.095),
            mix(tone("D7", 0.95, wave="pulse", duty=0.25, vol=0.45, vibrato=0.15, vib_rate=7, release=0.4),
                tone("D3", 0.95, wave="triangle", vol=0.5, release=0.4),
                tone("A3", 0.95, wave="triangle", vol=0.3, release=0.4))),
        seq(silence(0.095 * 20 + 0.1),
            *[tone(n, 0.05, wave="pulse", duty=0.125, vol=0.12, decay=0.03)
              for n in ("A7", "F#7", "D8", "A7", "F#7", "D8", "A7", "F#7", "D8", "A7", "F#7", "D8")])),
}
