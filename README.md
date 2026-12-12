# OBERBÜRGERMEISTER

A 6-voice (or 12-voice) analog-style polysynth in the spirit of the Sequential **OB-6**, as a **VST3** and **CLAP** for
Windows, the Mac and Linux, an **AU** and a **standalone app** for the Mac (with installer), and **LV2** and a standalone
for Linux. By **swtdr34mz**.

Two VCOs with continuous SHAPE (VCO 1 saw → pulse, VCO 2 triangle → saw → pulse) and PULSE WIDTH, sync, VCO 2 as a
low-frequency source, the sub octave and noise; the **SEM-style 2-pole state-variable filter** (LP → NOTCH → HP on one
knob, BP on a switch) that rings but never self-oscillates; filter and loudness envelopes; the LFO with its six
destinations; **X-MOD** (the filter envelope and VCO 2 onto VCO 1, SHAPE 1, PW 1, the filter's frequency, mode and BP);
two effect slots in series (BBD and digital delays, chorus, flangers, three phasers, ring mod; hall, room, plate and
spring in slot B) and the distortion; DETUNE and the **VINTAGE** mode (each voice its own); portamento, unison over
all twelve voices with chord memory, the arpeggiator, a 64-step sequencer, LOW SPLIT, MPE.

![OBERBÜRGERMEISTER](docs/panel.png)

Unofficial and independent: not made, endorsed or supported by Sequential or Oberheim. No factory sounds of theirs
are included.

## Download

The newest release: [swtdr34mz-afk.github.io](https://swtdr34mz-afk.github.io) (or this repository's Releases).

## Build

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

The engine's tests, without JUCE:

    cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests

## License

MPL-2.0. The fonts (Fira Sans, Anonymous Pro) are under the SIL Open Font License.
