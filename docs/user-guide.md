# User guide

The interface is in French. This guide gives the French label when you need to find a button.

## First start

The app scans your VST3 folders, which can take about half a minute the first time. Sound is off until you click
**Son coupé**, to prevent feedback.

In **Audio / MIDI**, choose your driver, inputs, sample rate and buffer size. With an ASIO interface, 48 kHz and
128 samples are a good start. Raise the buffer if you hear crackling.

A plugin installed later appears when you return to the window.

## Presets

- Click a preset to open the right plugin with that sound. The up and down arrow keys move through the list.
- Click the star to add a favorite.
- **Filtres** narrows the list by amp type, active effects, origin, plugin and artist.
- The arrows in the top bar follow the filtered list, even when the list is hidden.

## Studio

Click **Studio** to show the loops, metronome and recorder.

| Action | Button | Key |
|---|---|---|
| Start or finish a loop | Nouvelle boucle | Space |
| Overdub the last loop | layers icon | C |
| Undo the last overdub | arrow icon | Backspace |
| Play or stop all loops | Tout lire / Tout arrêter | S |
| Record | Enregistrer | R |
| Metronome | metronome icon | M |
| Tap tempo | TAP | T |

The first loop sets the length. The next ones last 1, 2, 4 or more times that length and start on the next cycle. If the
metronome is running, the first loop is rounded to full bars.

A loop keeps its sound when you change plugin. Overdubbing needs normal speed and direction. Changing the tempo does not
stretch existing loops.

**Recording** creates two 24-bit WAV files: what you hear, and the dry guitar. The metronome is never recorded.
Each take has its own folder in `Music\Rack\Enregistrements`: `Son final.wav` is the result and `Guitare brute.wav` is
the dry guitar.

**Sessions** save your loops, tempo and plugin sound. Open the session menu at the right of the row. The same menu exports
loops to WAV, imports a WAV as a loop (**Importer un WAV comme boucle**) and assigns MIDI pedals (**Pédalier MIDI**). A
pedal can run an action, such as opening the tuner or muting the sound, or recall the preset currently shown.

Finished loops are saved to disk as you go, so a plugin crash does not lose them.

## Tuner

Click **Accordeur**. It replaces the plugin and mutes the guitar until you close it with **Fermer** or Escape. Loops keep
playing. **Chromatique** shows the nearest note. Pick a tuning to see its strings and aim for the nearest one. The second
list sets the reference pitch, from 430 to 450 Hz. The frequency you play and the target (**cible**) appear under the dial.

## Window and look

- Drag an edge or a corner: the plugin scales and the window keeps its proportions. Press F11 for full screen.
- Drag the tabs to reorder them.
- **Affichage** changes the look, the tabs, and the position of the preset list and controls. Its last entry restores
  the defaults.

## Troubleshooting

| Problem | Try this |
|---|---|
| No plugin found | Install the VST3 version of the plugin, then return to the window |
| No sound | Check that the top bar shows **Son actif**, then check the driver and input in **Audio / MIDI** |
| Crackling | Raise the buffer size, or stop some loops |
| A plugin fails to load | Open it in its own app first. It may need to be activated |
| "Format not recognized" on a preset | The preset uses an older format. Open it from the plugin's own menu |
| Mantra shows a modified mark | Known issue. The sound is correct |
