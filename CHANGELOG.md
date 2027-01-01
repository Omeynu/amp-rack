# Changelog

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

## [0.5.0] - 2027-01-01

### Added

- MIDI pedals can open the tuner, mute the sound or recall a specific preset.
- Import a WAV file as a loop. After a first loop, silence fills it up to the next full cycle.
- The preset filters pick up a modified preset when you return to the window.

### Fixed

- A crash no longer loses finished loops, the latest plugin settings or the recording in progress, except its last seconds.
- Recording stops with a warning when the disk is full.
- Saving a session again no longer deletes other files stored in its folder.
- A damaged session is refused instead of crashing the app.
- A session's sound is no longer applied to another plugin when its own plugin fails to open.
- Very long loops stop at 20 minutes, so their session can be reopened.

### Changed

- The preset list is sorted about 20 times faster.

## [0.4.1] - 2026-12-29

- The tuner shows the frequency you play and the target, in Hz.
- The window keeps the plugin's proportions when you resize it, open a panel or switch plugins. Empty bands remain only
  when the screen has no more room, or when the window is maximized or in full screen.

## [0.4.0] - 2026-12-26

- Tuner: chromatic or 14 tunings (6, 7 and 8 strings, bass), with an adjustable reference pitch. The guitar is muted
  while you tune, and loops keep playing.
- Each recording now has its own folder under `Enregistrements`. Earlier recordings stay where they are.

## [0.3.0] - 2026-12-26

First public version.

- All installed Neural DSP VST3 plugins in one window, with their original interface.
- Shared preset list with search, favorites and filters.
- Looper, two-track recorder, shared metronome and sessions.
- Keyboard and MIDI pedalboard control.
- Four looks, resizable window and full screen.
