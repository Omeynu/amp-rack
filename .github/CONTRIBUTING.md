# Contributing to amp-rack

Thank you for helping. You do not need to write code: testing with a plugin or an audio interface that nobody has tried
yet is just as useful.

By taking part, you agree to follow the [code of conduct](CODE_OF_CONDUCT.md).

## Report a bug

1. Search the [existing issues](https://github.com/Omeynu/amp-rack/issues).
2. If it is new, [open a bug report](https://github.com/Omeynu/amp-rack/issues/new/choose) and fill in every field.

Never attach plugin files, license files or factory presets.

Report security problems [privately](SECURITY.md).

## Suggest a feature

Open a feature request and describe what you are trying to do before proposing a solution.

## Send a pull request

Open an issue first for anything larger than a small fix, so we can agree on the approach.

- Fix one thing per pull request, and link its issue.
- Follow the style of the surrounding code, and keep the change small.
- Add a test when you change the audio engine, presets or sessions.
- Run `RackTests`, then say what you tested by hand and with which plugins.

[Building from source](../docs/building.md) covers the setup and the code layout.

Changes that bypass, weaken or inspect plugin licensing will be refused.

Contributions are licensed under the [AGPL v3](../LICENSE).
