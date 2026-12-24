# HANDOFF – OBERBÜRGERMEISTER

**Stand (12.12.2026):** erste Version gebaut (Klon des Sequential OB-6 mit 6/12 Stimmen), PR "First version" offen; nach grünem
Build (Mac inklusive) merged automerge, auto-release macht v1.0.0 (Notiz trägt [major]).

**GUI (12.12., zweiter Anlauf auf swtdr34mz' Wunsch):** Anordnung wie das echte OB-6 (Thomann-Fotos): MODULATION links
(AFTERTOUCH, X-MOD, LFO mit Ziel-Tasten), oben CLOCK/ARP/SEQUENCER/EFFECTS (EFFECT wählt A/B, Ziffern zeigen beide),
darunter OSCILLATORS/MIXER/FILTER/ENVELOPES/OUTPUT, unten die Leiste. Look von PROBLEM 6 (OG-Skin): `src/ui/Render.*`
(gerenderte Regler/Tasten, Abnutzung, Lampe) und `src/ui/P6Parts.*` (Walnuss, Tasten-Licht, LEDs, Programmtasten,
Ziffern) übernommen; Panel etwas heller als das Original, Nadelstreifen cyan, eine Leuchtfarbe cyan, Regler mit Punkt.

**Basis:** Rahmen aus F1VE (Stimmenverwaltung, Arp, Sequencer, Clock, MPE, Phone Remote, Look, OLED). Neu: `dsp/Params.*`
(OB-6-Parameter), `dsp/Engine.cpp` voiceChunk/chunk (OB-6-VCOs `OWave`/`OOsc` in `Dsp.h`, SEM-SVF, X-MOD, LFO-Ziele,
Hörschutz −3 dBFS), `dsp/ObFx.h` (Effekt-Slots A/B auf Fx.h), `dsp/Presets.cpp` (Init + 3 SIGNATURE), Panel-Layout in
`src/PluginEditor.cpp` (namespace L, build, paintBackgroundRaw, zoomSections), Farben in `src/ui/Look.*`.
Kein Hardware-Link und kein SysEx (OB-6-Dump nicht eingebaut).

**Offen / nächste Schritte:**
- Homepage-PR (Karte, Manual) erst mergen, wenn der Release komplett gebaut ist (alle Plattform-Dateien).
- swtdr34mz testet die Windows-Testversion: Klang (Filter, X-MOD), Startgröße in FL Studio, Bug-Checkliste.
- Ideen: OB-6-SysEx-Import, Hardware-Link (OB-6 per NRPN steuerbar), MPC-Version (`.github/mpc-off` entfernen).

**Tests:** `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`.
Bild: `cmake -B build -DOBM_SNAPSHOT=ON && cmake --build build --target ObmShot` → `ObmShot out.png 1 <program>` (xvfb-run).


## Stand 12.12.2026, Mittag
- PR #1 (`first-version`, Label `hold`): OB-6-Knöpfe nach Thomann-Fotos (hoch, fein geriffelt, flache Kappe, grauer Punkt, keine Skala), Walnuss-Wangen neu, Staub/Härchen/Staub am Fuß der Bauteile, Layout-Selbstprüfung (`CHECK=1`).
- Engine: SEM-Filter mit OTA-Abrundung und Dioden-gedämpfter Resonanz; FINISH (Exciter aus HOLYMOLY), VCM (40 %); langsamer Drift; HOST SYNC: Sequencer wartet bei gestoppter DAW; FL-Schließen: gerenderte Bilder mit dem letzten Editor frei (SharedResourcePointer).
- STUDIO-Ansicht (src/StudioView.*), Knopf STUDIO auf der Leiste unten, Wahl im Projekt gespeichert; Bild `STUDIO=1` mit ObmShot.
- Nächster Schritt: swtdr34mz prüft Windows-Testbuild; Manual (content.py) um STUDIO/VCM/FINISH ergänzen; bei „raus“ `hold` entfernen, danach Homepage-PR #118 mergen.

## Stand 12.12.2026, 12:40
- Panel wie das OB-6 Desktop (1680 x 636), Knöpfe nach Fotos (breite Rillen, weißer Strich), HOLYMOLYs feiner Pulverlack mit Lampe, Knopfschatten weich und ungeschnitten (Schatten im Panelbild, Knopf ohne Schatten), jede Taste mit eigener Lage (gedreht/versetzt/eingedrückt), Programmtasten hoch wie PROBLEM 6, PREV/NEXT unter WRITE/GLOBALS/PROGRAM, Name in Krona One "Sonnenuntergang".
- Klang: OTA-Integratoren etwas härter und leicht unsymmetrisch (SEM-Fizz), Mixer heiß mit geraden Obertönen, Filter driftet mit DETUNE; VCM-Standard 60; Brass und Pad neu (Oberheim-Art: zwei Sägezähne, breit, lose, VCM hoch, kein Chorus).
- Nächster Schritt: swtdr34mz testet die Windows-Version; dann `hold` weg, Homepage-PR #118 nach komplettem Release mergen.


## Stand 12.12.2026, nachmittags
- Akkord-Verzerrung behoben: Ausgangskette sauber (VCA/Ausgang als Knie statt tanh, FINISH-Konsole viel leichter,
  Guard = Limiter mit 0,8 ms Attack / 150 ms Release statt Waveshaper, VOICE_GAIN 0.16). Messung (Probe lin3, Pegel
  unter dem Limiter): 5-Ton-Akkord -56 dB Nichtlinearität (vorher -31 dB).
- Tasten: nur noch ca. jede 3./4. leicht verdreht/versetzt, Schattierung (gedrückt) bleibt.
- Nächster Schritt: swtdr34mz' Test der neuen Windows-Version; PR #1 bleibt auf hold bis "raus".
