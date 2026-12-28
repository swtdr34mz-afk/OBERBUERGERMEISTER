# OBERBÜRGERMEISTER – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml).

## Unreleased

## 2.2
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 2.1
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 2.0
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 1.9
- The BBD echoes stay as loud in mono as in stereo: left and right now come at the same time, the width cancels out in mono. <!-- no-announce -->

## 1.8
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.7
- Fix: the echo no longer chirps when its TIME is thrown from one end to the other, and the first echo after a program change is in tune at once. <!-- no-announce -->

## 1.6
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.5
- The VCO SHAPE knobs show the wave by name (VCO 1: SAW to PULSE, VCO 2: TRI, SAW, PULSE, and the mix in between) instead of a number. <!-- no-announce -->

## 1.4
- Fix (Mac): the WRITE name field takes spaces and Cmd+V paste in Reaper

## 1.3
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.2
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.1
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.0.14
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 1.0.13
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.0.12
- New: a small Ko-fi button beside the ? (and "Support me on Ko-fi" in its menu). <!-- no-announce -->
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.0.11
- Mac: the download is back (the previous version was released without it). <!-- no-announce -->

## 1.0.10
- Fix: a fast swipe on the phone remote could crash the DAW; a wrong key from one device no longer locks out your phone. <!-- no-announce -->
- Fix: program changes no longer click for a moment; MPE no longer switches itself on after a stuck note; MIDI Learn now writes clean automation; a project keeps its program by name. <!-- no-announce -->
- Fix: switching FX TYPE no longer causes dropouts at small buffers. <!-- no-announce -->

## 1.0.9
- Fix: presets you moved or deleted (e.g. the Legacy folder) no longer come back on the next start or update. <!-- no-announce -->

## 1.0.8
- MIDI Learn in the plugin itself: right click on a control, "MIDI Learn", move a knob on your controller - works in every DAW (Ableton too) and the Standalone; "Forget MIDI" removes it; saved with the project <!-- no-announce -->

## 1.0.7
- Fixed: old hover-tip texts could stay on screen over the panel after the tip faded out (Windows, e.g. Studio One) until the window was resized. <!-- no-announce -->

## 1.0.6
- HiDPI screens (Cubase on Windows at 150 % or 200 %): the window fits the screen, resize corner included <!-- no-announce -->

## 1.0.5
- MPE now switches itself on as soon as an MPE controller plays (or sends its MPE message) - no setting needed. The MPE switch still forces it on. <!-- no-announce -->

## 1.0.4
- New factory sound: EK Brassy Things

## 1.0.3
- UNISON: playing fast with overlapping keys no longer strikes extra notes when a key is let go

## 1.0.2
- SIG Rathaus Brass: cleaner and tighter (less voice spread, no distortion)

## 1.0.1
- UNISON: the stacked voices now start and swell together instead of a few milliseconds apart

## 1.0.0
- OBERBÜRGERMEISTER: the first version - a polysynth in the spirit of the Sequential OB-6, with 6 or 12 voices.
- Two VCOs with continuous SHAPE (saw to pulse, triangle to saw to pulse) and PULSE WIDTH, sync, VCO 2 as a slow source, the sub octave and noise.
- The SEM-style 2-pole filter: LP, notch and HP on one knob, BP on a switch, TRACK half or full; it rings but never self-oscillates.
- X-MOD: the filter envelope and VCO 2 onto VCO 1, SHAPE 1, PW 1, the filter's frequency, mode and BP - FM and growl at audio rate.
- The LFO with six destinations, two effect slots in series (BBD and digital delay, chorus, two flangers, three phasers, ring mod; hall, room, plate and spring) and the distortion.
- DETUNE and the VINTAGE mode (each voice its own), portamento, unison over all twelve voices with chord memory, arpeggiator, 64-step sequencer, LOW SPLIT, MPE.
- STUDIO view: everything on one screen for the mouse, in the glowing LCD look - the SEM filter as a curve to drag, both envelopes as shapes, every destination as a button.
- VCM (each voice its own small analogue character) and FINISH (a hint of a good console with an exciter that listens to what you play).
- Init Patch and three SIGNATURE sounds to learn from; your own programs stay yours.
- Windows VST3 and CLAP, Mac VST3, AU, CLAP and Standalone with installer, Linux VST3, LV2, CLAP and Standalone; a manual and tooltips built in, the phone remote.

