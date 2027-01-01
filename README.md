# Playbox

An Apple Silicon VST3 and Audio Unit (AUv2) MIDI instrument. Pluck a spring, draw a bow across a rod, scratch sandpaper, play a five-tine kalimba or tap the wooden body. Two virtual mounting points accept found objects. All audio is synthesised in real time without samples.

![The Playbox instrument panel](Panel.png)

## Install on an Apple Silicon Mac

Download **Playbox-Apple-Silicon** from a successful [Apple Silicon workflow](https://github.com/blockstraveler/playbox/actions/workflows/mac.yml). Extract the artifact and the ZIP inside it. Quit the DAW. In Finder use **Go → Go to Folder** to copy the entire bundles into your user Library.

| Bundle | Destination |
| --- | --- |
| Playbox.component | `~/Library/Audio/Plug-Ins/Components/` |
| Playbox.vst3 | `~/Library/Audio/Plug-Ins/VST3/` |

Open the DAW in native Apple Silicon mode, rescan plugins and insert Playbox on an instrument track. For Logic look under AU Instruments → Blocks Traveler. Try MIDI 36–55 or click the panel. The build targets macOS 11 or newer. Use a workflow run with a successful **Notarize, staple and verify distribution** step for the Developer ID signed version. Earlier builds and local builds use ad-hoc signatures.

## Play

Drag across the board to play several objects in succession. A higher click hits harder. Shift-click plays softly. Select **Natural** for each object's usual gesture, or apply Strike, Pluck, Bow, Scrape or Whip to the whole board. Hold Bow and Scrape for continuous sound. Struck objects ring after release.

| MIDI note | Action |
| --- | --- |
| 36 | Tap the wood |
| 37–38 | Two steel rods |
| 39–41 | Three different springs |
| 42 | Sandpaper |
| 43–47 | Kalimba, initially C4 D4 E4 G4 A4. Drag or edit the cents below each tine |
| 48–49 | Play mounts A and B |
| 50–51 | Bow the two rods |
| 52–54 | Whip the three springs |
| 55 | Brush the sandpaper |
| 60–127 | Eight-voice chromatic kalimba, equal temperament independent of the five offsets |

Use numeric MIDI notes since DAWs label octaves differently. The preset menu applies six starting points and leaves output and oversampling alone. The host saves the resulting parameters. Hover a control for its function. Double-click a rotary knob to restore its default. Click its value to enter a number.

**Mounts.** Each accepts a large or small compression coil, clock spring, short or long wobbly spring, reverb spring, FR4 tongue, short or long rubber band, wire, mini spring, tension spring, bamboo brush, steel marbles, chopsticks or a magnet pair. Select Empty to detach. Pitch changes the object tuning. Increasing Clamp shortens its decay, raises pitch slightly and transfers more energy into the wood.

**Pickups.** Centre favours the main board, Side favours attachments. Body adjusts vibration transfer. Width at zero sums the pickups to mono. At 100% each has its own channel. Start with low output when increasing preamp gain. Piezo adjusts the peak near 4.6 kHz. Drive and Bias shape saturation, Battery changes headroom and supply sag, Hiss adds noise, and Drift slowly modulates the electronics. Variance changes mechanical tuning, force, position and decay per hit.

**Oversampling.** Choose 1×, 2×, 4× or 8× for the two nonlinear preamps. 1× bypasses the half-band filters. The mechanical model runs at the host rate. Use 4× or 8× for strong drive.

## Build

Install Xcode command line tools and CMake 3.24 or newer. From the checkout on an Apple Silicon Mac run `scripts/build-mac.sh`. CMake fetches JUCE 8.0.12 by SHA-256. The script builds, runs model tests, signs locally, checks architecture and writes the bundles to `dist/`. The GitHub workflow on main signs both bundles with Developer ID, submits them to Apple for notarization, staples the tickets and checks the extracted ZIP. It runs auval and pluginval before publishing the artifact.

The four Actions secrets are `MACOS_CERT_P12` (base64 of a Developer ID Application PKCS#12 export including its private key), `MACOS_CERT_PASSWORD`, `NOTARY_APPLE_ID` and `NOTARY_PASSWORD` (app-specific password). The signing team comes from the signed component. The runner deletes its temporary signing keychain before contacting the notary service. No credentials are needed for local builds.

Portable tests with any C++17 compiler and CMake:

```sh
cmake -S . -B build-test -DMODEL_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-test
ctest --test-dir build-test --output-on-failure
```

## Model and scope

Inspired by the [LeafAudio Microphonic Soundbox mk2](https://www.leaf-audio.com/microphonic-soundbox-mk2) and the descriptions of [pack 1](https://www.exploding-shed.com/leafaudio-add-on-pack-1/100304) and [pack 2](https://www.exploding-shed.com/leafaudio-add-on-pack-2/100305). Independent project with no manufacturer affiliation. Tuning, materials and electronics are engineering approximations, without measurements from a physical unit. The plugin is a MIDI instrument with no external audio input.

Damped modal resonators represent the playable objects and the loaded wooden body. Spring voices also feed lossy dispersive delay loops. Exciters include velocity-dependent bow feedback, random grain impacts and bouncing collisions. Two differently weighted observations of the body feed separate resonant pickup and preamp paths. Geometry, clamp loading and preamp response are simplified. There is no full mechanical or circuit simulation.

Playbox is distributed under [AGPL-3.0-only](LICENSE), using the open-source JUCE licence. Source and build instructions are available at https://github.com/blockstraveler/playbox.
This software is based in part on the work of the Independent JPEG Group. See ThirdParty.txt in the Mac distribution for framework and SDK notices.
