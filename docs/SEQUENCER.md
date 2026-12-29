# Sequencer page

| Action in the grid | Result |
|---|---|
| click an empty step | adds it; keep dragging sideways to paint |
| click a step | selects it; drag up or down to change the velocity |
| click the selected step | removes it |
| right click, right drag | removes steps |
| click a lane name | selects the lane and plays its sound |
| M / S | mute, solo |

What a step shows: height = velocity, brightness and white bar = probability, vertical cuts = ratchets, white line on top =
accent, white dot = parameter locks. Steps behind the end of a lane are dark.

* **Parameter locks.** Moving a bar switches its lock on. The square button switches it on at the current value of the pad, or off.
* **Lane.** Length "Pattern" follows the pattern. Any other length lets the lane run in its own cycle (polymeter).
* **Generators** write ordinary steps into the pattern. Euclidean, polyrhythm and roll use the selected lane. Cinematic replaces the
  whole pattern. "Version" counts up, so every click gives a new result; type of change and version together are repeatable.
* **Undo** holds 64 edits. One drag is one edit. Loading a preset clears the list.
* **Pattern** selects what is edited and, at the next "Switch at" boundary, what is played.
* Values: drag, double click for the default.
