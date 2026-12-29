# MIDI

## Drum map

The core only knows note numbers. The table uses the convention in which note 60 is C3, so C1 is note 36. In hosts that call
note 60 "C4" the same keys are labelled C2 to D#3.

| Note | Name | Drum | | Note | Name | Drum |
|---|---|---|---|---|---|---|
| 36 | C1 | Deep Taiko | | 44 | G#1 | Deep Timpani |
| 37 | C#1 | Grand Taiko | | 45 | A1 | Sub Impact |
| 38 | D1 | Cinematic Bass Drum | | 46 | A#1 | Distorted Taiko |
| 39 | D#1 | Massive Gran Cassa | | 47 | B1 | Double Impact |
| 40 | E1 | Hybrid Impact | | 48 | C2 | Reverse Impact |
| 41 | F1 | Low War Drum | | 49 | C#2 | Cinematic Boom |
| 42 | F#1 | Metallic Drum | | 50 | D2 | Experimental Drum |
| 43 | G1 | Resonant Floor Drum | | 51 | D#2 | Custom Synth Drum |

Factory presets swap their signature drum with pad 1, so C1 always plays the lead sound. Every pad can be moved to any note
(`padNN.voice.midiNote`). `midi.channel` selects one channel, 0 listens to all.

## Performance notes

Active while `midi.performance` is on. `midi.performanceBase` moves the block (default 0).

| Offset | Function |
|---|---|
| 0–15 | select pattern 1A … 4D, at the next quantise point |
| 16 | fill until the end of the bar |
| 17 | roll on the last played pad while held; release plays the final impact |
| 18 / 19 | start / stop the internal transport |

## Other messages

* CC 1 mod wheel, channel and key aftertouch, pitch bend: modulation sources or pitch.
* Any CC can be mapped to any parameter (`mapController`) or learned (`learnController`). Mappings are saved in presets.
* CC 120 all sound off, CC 123 all notes off.
* Realtime start, continue and stop control the internal transport.
* Note off is ignored unless a pad sets `voice.noteOff` to "Release".
