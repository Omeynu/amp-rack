<p align="center">
  <img alt="amp-rack, a free Windows app that opens all your Neural DSP plugins in one window" src=".github/assets/hero.png" />
</p>

<h1 align="center">amp-rack: all your Neural DSP plugins in one window</h1>

<p align="center">A free, open-source VST3 host for guitar, with a shared preset browser, a looper and a recorder.</p>

<p align="center">
  <a href="https://ko-fi.com/omeynu"><img alt="Support me on Ko-fi" src="https://ko-fi.com/img/githubbutton_sm.svg" /></a>
  <br />
  <sub>I build amp-rack in my free time, and it is free for everyone. If it makes you play more, a small tip means a lot. Thank you!</sub>
</p>

<p align="center">
  <a href="https://github.com/Omeynu/amp-rack/releases/latest"><b>Download</b></a>
  <span> · </span>
  <a href="docs/user-guide.md">User guide</a>
  <span> · </span>
  <a href="docs/faq.md">FAQ</a>
  <span> · </span>
  <a href="docs/trust.md">Is it safe?</a>
  <span> · </span>
  <a href="CHANGELOG.md">Release notes</a>
</p>

<p align="center">
  <a href="https://github.com/Omeynu/amp-rack/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Omeynu/amp-rack" /></a>
  <a href="https://github.com/Omeynu/amp-rack/actions/workflows/build.yml"><img alt="Build status" src="https://github.com/Omeynu/amp-rack/actions/workflows/build.yml/badge.svg" /></a>
  <a href="LICENSE"><img alt="License: AGPL v3" src="https://img.shields.io/badge/license-AGPL--3.0-blue" /></a>
</p>

amp-rack is a standalone Windows app for guitarists who own several Neural DSP plugins, such as the Archetype series.
Instead of closing one app to open another, you switch amps with a click and search every preset in one place. No DAW is
needed.

It hosts the plugins already installed on your PC and shows their original interface. It includes no plugin, and you need
your own licenses.

## Install

1. Download `Rack-setup.exe` from the [latest release](https://github.com/Omeynu/amp-rack/releases/latest) and run it.
   No administrator rights are needed.
2. Open **Rack** and let it find your plugins.
3. Choose your interface in **Audio / MIDI**, then click **Son coupé** to turn the sound on.

Works on Windows 10 and 11 (64-bit), with plugins installed as VST3. The interface is in French for now.

## What you can do

**Switch amps instantly.** Each plugin has its own tab. Once opened, it stays ready.

**Find a sound fast.** Search the factory and user presets of all your plugins, and filter them by amp type, active
effects or artist.

![Neural DSP preset browser in amp-rack, filtered by clean amps and reverb](.github/assets/presets.png)

**Build ideas with loops.** Add as many loops as you like, in sync, with overdubs and undo. Change amp between two
layers. Record the result and your dry guitar in separate files.

![Guitar looper in amp-rack with three synced loops, a metronome and a recorder](.github/assets/studio.png)

**Tune without leaving the app.** The built-in tuner covers standard, drop and open tunings, 6 to 8 strings and bass. It
mutes your guitar while you tune, and your loops keep playing.

**Keep your hands on the guitar.** The main studio controls can be mapped to MIDI pedals.

## Tested plugins

These versions were tested as VST3 on Windows 11:

- **Archetype:** Cory Wong X, John Mayer X, Mateus Asato, Misha Mansoor X, Nolly X, Petrucci X, Rabea X and Tim Henson X
- **Others:** Fortin Nameless Suite X, Mantra, Parallax X and Soldano SLO-100 X

Other Neural DSP plugins should appear on their own. [Tell us](https://github.com/Omeynu/amp-rack/issues/new/choose) how
they work.

## Trust and privacy

amp-rack sends nothing over the network, never touches plugin licensing, and only reads your presets. GitHub builds each
installer from this source code and signs it, so you can verify it yourself. [See how](docs/trust.md).

## Contributing

Bug reports and tests with other plugins or audio interfaces help the most. Start with the
[contributing guide](.github/CONTRIBUTING.md). To compile the app, see [Building from source](docs/building.md).

## Support the project

amp-rack is free, with no paid version and no ads. If it saves you time or helps you find a sound you love, you can
[leave a tip on Ko-fi](https://ko-fi.com/omeynu). Even the price of a set of strings helps me keep improving it.

No budget? A star on this repository or a word to a guitarist friend helps too.

## License

amp-rack is released under the [GNU AGPL v3](LICENSE). Third-party components are listed in the
[notices](.github/NOTICE.md). The app was made by [Omeynu](https://github.com/Omeynu) in collaboration with an AI assistant
(Claude), used as a development partner, and tested with real plugins.

<sub>This is an independent project, not affiliated with or endorsed by Neural DSP Technologies. Neural DSP, Archetype and
plugin names are trademarks of their owners. Screenshots show third-party plugins running in the app.</sub>
