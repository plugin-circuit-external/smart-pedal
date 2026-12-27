# SmartPedal

A WCLAP port of [SmartPedal](https://github.com/GuitarML/SmartGuitarPedal) by GuitarML (Apache-2.0, version 1.5). It is not an official
build.

Build: `scripts/build-port.sh ../smart-pedal` in `circuit-forge`, after `git submodule update --init modules/eigen`.

## What works

Tried by script in the kit's test page: the knobs, the foot switch, the menu, LOAD MODEL with one and several files, states with the
editor open and after reopening, with the audio running and suspended. 13 files that are no models, or damaged ones, change nothing.

The sound was compared with the unchanged original, built natively with its own JUCE: 85 renders with a snapshot and a model with a drive
knob, loading models while playing, at 44.1 to 192 kHz with blocks of 1 to 1000 samples. These sources, also built natively, give the
same samples. `module.wasm` differs from it by -120 dB or less, which is rounding.

As in the original, models are played at the host's rate without conversion. They sound as intended at the rate they were trained at,
44.1 kHz as a rule.

## Models

The three models of the original come with it. LOAD MODEL asks for files, not for a folder: they are copied into the plugin and stay in
the menu until it is removed from the session. The session itself keeps the model that is loaded, not the others. A second model of the
same name gets a number. Sessions of the original open, but their own models have to be loaded again: they only have its path.

## What was changed

- A state has the model itself (`model_data`), unless it is one of the three, and the original's attributes. In the original a session
  without its file lost the sound.
- A new model is built while the old one plays, and the change is silent for a moment only. The network allocates no memory on the audio thread.
- A file that is no model, or a damaged one, is refused. In the original it could crash the plugin.
- The model plays before the editor has been open. Opening the editor keeps it; in the original it could load another one of the folder.
- A parameter in a state that isn't a number gets its default.
- `myLookAndFeel`, which draws the knobs, is written anew: it named another author and no licence.
- Input samples that are no numbers become 0, and the rest is limited to +40 dBFS. In the original one such sample went through the network.
  A reset clears the network.
- With `SMARTPEDAL_HEADLESS` there is no editor: `module.wasm` plays, `ui.wasm` holds a second processor that is only edited and shown.

Eigen's SSE code runs on WebAssembly's 128 bit SIMD through Emscripten's headers.

The pictures and the three models are published by the author as parts of the repository. The models' names are the author's.
