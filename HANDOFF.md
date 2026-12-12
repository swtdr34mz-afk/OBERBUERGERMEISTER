# HANDOFF – OBERBÜRGERMEISTER

**Stand (12.12.2026):** erste Version gebaut (Klon des Sequential OB-6 mit 6/12 Stimmen), PR "First version" offen; nach grünem
Build (Mac inklusive) merged automerge, auto-release macht v1.0.0 (Notiz trägt [major]).

**Basis:** Rahmen aus F1VE (Stimmenverwaltung, Arp, Sequencer, Clock, MPE, Phone Remote, Look, OLED). Neu: `dsp/Params.*`
(OB-6-Parameter), `dsp/Engine.cpp` voiceChunk/chunk (OB-6-VCOs `OWave`/`OOsc` in `Dsp.h`, SEM-SVF, X-MOD, LFO-Ziele,
Hörschutz −3 dBFS), `dsp/ObFx.h` (Effekt-Slots A/B auf Fx.h), `dsp/Presets.cpp` (Init + 3 SIGNATURE), Panel-Layout in
`src/PluginEditor.cpp` (namespace L, build, paintBackgroundRaw, zoomSections), Farben in `src/ui/Look.*`.
Kein Hardware-Link und kein SysEx (OB-6-Dump nicht eingebaut).

**Offen / nächste Schritte:**
- Homepage-PR (Karte, Manual) erst mergen, wenn der Release komplett gebaut ist (alle Plattform-Dateien).
- Tom testet die Windows-Testversion: Klang (Filter, X-MOD), Startgröße in FL Studio, Bug-Checkliste.
- Ideen: OB-6-SysEx-Import, Hardware-Link (OB-6 per NRPN steuerbar), MPC-Version (`.github/mpc-off` entfernen).

**Tests:** `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`.
Bild: `cmake -B build -DOBM_SNAPSHOT=ON && cmake --build build --target ObmShot` → `ObmShot out.png 1 <program>` (xvfb-run).
