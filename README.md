# Material Percussion

A physically-modelled percussion synth (VST3 + standalone) built with JUCE.

![Material Percussion with the Studio Kit loaded, in the Ebony & Copper theme](docs/screenshot.png)

## Download and install (Windows)

1. Go to the [latest release](https://github.com/mtgoetz/MaterialPercussion/releases/latest) and
   download **MaterialPercussion-…-Windows-Setup.exe**.
2. Run it. Windows may say "Windows protected your PC" because the installer isn't
   code-signed: click **More info**, then **Run anyway**.
3. Click through the installer. It installs the VST3 plug-in and a standalone app (in the
   Start menu). Keep the suggested plug-in folder unless you use a different one.
4. **Ableton Live:** Options > Preferences > Plug-Ins, turn on "Use VST3 Plug-in System
   Folders" and click **Rescan**. Material Percussion appears under Plug-Ins > Instruments.
   Put it on a MIDI track and play notes C1 to F1 (Drum Rack pads 1 to 6).

Uninstall it from Settings > Apps. Your saved kits in `Documents\Material Percussion\Kits` are kept.

An **exciter** drives an **object**. The object is either a bank of up to 128 resonant
modes (modal synthesis) or a delay-line loop (digital waveguide). It can be joined to a
second **body** resonator and pushed into **nonlinear** behaviour. The material model
decides where the modes sit, how fast each one dies and how strongly the strike
position excites it.

## Engines and kits

There are six independent **engines**, one per sound in a beat. Each has its own object,
exciter, body and captured sound. The strip at the top shows all six. Click an engine to
select and play it; everything below the strip edits the selected one. Each engine has:

- **Note**: the MIDI note that plays it. The defaults are C1-F1 (36-41), Drum Rack pads 1-6.
- **Level, Pan, Mute (M) and Solo (S)**.
- **Own out**: sends it to its own stereo output (Engine 1-6) instead of the main mix.
- **Vel Bright**: how much harder hits sound brighter as well as louder.
- **A name**: double-click it to rename.

Each engine is one object. Hitting it again while it rings adds to the vibration, like
hitting a real drum twice. Each engine gets 6 dB of headroom so all six can play at once.

A **kit** is all six engines: their settings, names and captured sounds.
- **Factory kits**: Studio Kit, Junkyard, Mallets & Glass and Init.
- **Save kit** stores the current six engines as a kit.
- Your kits are `.mpkit` files in `Documents\Material Percussion\Kits`. The kit menu
  lists them, deletes them (to the Recycle Bin) and opens that folder.

## Objects

| Model    | Engine    | Physics                                   | Shape control                      |
|----------|-----------|-------------------------------------------|------------------------------------|
| Membrane | modal     | Circular membrane (Bessel zeros)          | Tuning: raw head -> timpani        |
| Wood     | modal     | Free-free Euler-Bernoulli bar             | Tuning: woodblock -> marimba bar   |
| Metal    | modal     | Rectangular plate                         | Aspect: square -> long plate       |
| Glass    | modal     | Ring/shell flexural modes, split doublets | Thickness                          |
| Bell     | modal     | Church-bell partial series, doublets      | Profile: minor -> major third      |
| String   | modal     | Stiff string                              | Stiffness (inharmonicity)          |
| Tube     | waveguide | Stopped + open bore loops, cross-faded    | Bore: stopped (odd harmonics) -> open |
| Wire     | waveguide | String loop with allpass dispersion       | Stiffness                          |
| Captured | modal     | Up to 128 modes measured from a recording | Stretch: squeeze / spread partials |

## Exciters

| Exciter   | How it works                                             | Hardness knob | Colour knob        |
|-----------|----------------------------------------------------------|---------------|--------------------|
| Mallet    | Raised-cosine impact, optional bounces and noise burst   | Hardness      | (unused)           |
| Bow       | Stick-slip friction against the object's own velocity    | Pressure      | Tone inside the loop |
| Scrape    | Noise blended with sparse ticks, scaled to the object    | Roughness     | Dark .. bright     |
| Particles | Random grain collisions (shaker / rain / sand)           | Density       | Grain hardness     |
| Feedback  | Object velocity amplified and fed back, level-controlled | Drive         | Picks which modes win |
| Sample    | The captured recording's attack (see Capture)            | Strike        | Tone of the attack |

The continuous exciters (Bow, Scrape, Particles, Feedback) run for **Length**, or for as
long as the key is held. They are the only thing a note-off affects.

## Capture

Drop a recording of a single hit (WAV, AIFF, FLAC or OGG) on an engine (or anywhere, for the
selected engine), or pick
the **Captured** model and click **Load sound...**. A background thread analyses it:

1. It finds the onset and takes one long FFT. Its peaks are the candidate modes.
2. For each candidate it shifts that band down to 0 Hz and decimates it. Then it fits
   damped exponentials by linear prediction. This gives each mode's frequency, decay,
   amplitude and phase, and separates close beating pairs (bell and glass doublets) that
   the FFT can't resolve.
3. It keeps the strongest 128 modes. These become the **Captured** model.
4. It subtracts the modes from the recording. What's left is the stick click, scrape or
   air, and that becomes the attack the **Sample** exciter plays.

Loading sets the knobs to their as-recorded positions: Pitch is the recording's pitch;
Shape, Position and Damping are 50%; Decay is 1 s; the exciter is Sample with Strike and
Attack at 100%. With those settings a hit plays the recording back. From there each knob
bends it:

- **Stretch** moves the partials together or apart.
- **Position** tilts it darker or brighter.
- **Decay** scales the ring times.
- **Damping** makes the high modes ring longer or die faster.
- **Pitch** transposes it.

Every exciter, the nonlinear section and the body work on the captured object. Bowing a
recorded pan or putting a recorded bell on a wood body both work. The Sample exciter also
works on the other models: at low **Strike**, the recorded attack is what drives the
object. The capture is saved with the plugin state.

## Nonlinear and body

- **Pitch Drop**: the pitch jumps up on impact and settles.
- **Tension**: loud means stiff. The pitch rises with the object's energy and bends down
  as it decays. On modal objects, energy also cascades from each mode into higher ones,
  which gives a gong or cymbal bloom. The cascade only moves existing energy, so it can't
  run away.
- **Rattle / Gap**: a one-sided contact (a loose part) that the object slaps against once
  it moves further than the gap. The output is a buzz of clipped motion plus sizzle bursts.
- **Body**: a second modal resonator (any model, 32 modes) with its own tune and decay.
  - **Blend** moves the strike from the object to the body.
  - **Couple** is a spring between the two contact points: sympathetic ringing, beating
    and energy exchange. Waveguide objects drive their body one way only, which keeps the
    loop passive.

## Build (Windows)

Requires Visual Studio 2026 with the "Desktop development with C++" workload (it bundles
CMake and Ninja) and Git. JUCE is downloaded automatically on the first configure.

**From any PowerShell window:** `mp.ps1` finds Visual Studio's CMake, configures on the
first run, and builds:

| Command                   | Does                                                          |
|---------------------------|---------------------------------------------------------------|
| `.\mp.ps1 run`            | Build the standalone app and start it (closes a running copy) |
| `.\mp.ps1 standalone`     | Build the standalone app                                      |
| `.\mp.ps1 vst`            | Build the VST3                                                |
| `.\mp.ps1 build`          | Build both                                                    |
| `.\mp.ps1 install`        | Ask for an install folder (Enter = `Common Files\VST3`), build the VST3 and copy it there |
| `.\mp.ps1 configure`      | Regenerate the Visual Studio solution                         |
| `.\mp.ps1 clean`          | Delete the compiled output                                    |

Add `-Config Debug` for a debug build. `install -Path <folder>` skips the question. Windows
asks for admin rights only when the folder needs them (Common Files does). If you pick a
folder other than the default, point Ableton's "VST3 Plug-in Custom Folder" at it. Close
Ableton before `install`: a loaded plugin is locked and can't be replaced.

**In Visual Studio:** File > Open > Folder, pick this folder, choose the `x64 Release`
(or `x64 Debug`) preset in the toolbar, then Build > Build All. Output goes to
`out/build/<preset>/`.

**From a Developer PowerShell for VS:**

```
cmake --preset vs2026
cmake --build --preset vs2026-release
```

Outputs (for the `vs2026` preset):

- `build/MaterialPercussion_artefacts/Release/VST3/Material Percussion.vst3`
- `build/MaterialPercussion_artefacts/Release/Standalone/Material Percussion.exe`

To use in Ableton Live, run `.\mp.ps1 install` (or copy the `.vst3` folder to
`C:\Program Files\Common Files\VST3` yourself, with admin rights), enable "Use VST3 Plug-in System Folders" in Live's Plug-Ins
preferences, and rescan. Put one instance on a MIDI track and program a beat on notes
C1-F1. For separate outputs, turn on **Own out** for an engine, then on a new audio
track pick Material Percussion's "Engine n" output in "Audio From".

## Layout

- `Source/dsp/ModeModels.*` - pure functions turning (model, shape, position, decay, damping) into a mode set
- `Source/dsp/VoiceSettings.h` - exciter types and the per-block settings shared by all voices
- `Source/dsp/Capture.*` - modal analysis of a recording (peak picking, per-band linear prediction, residual)
- `Source/dsp/Exciter.*` - mallet, bow, scrape, particles, feedback and sample exciters
- `Source/dsp/ModalBank.h` - resonator bank with contact point, energy and cascade
- `Source/dsp/Waveguide.*` - tube and wire delay-line loops (fitted loss filter, dispersion, tuning)
- `Source/dsp/Voice.*` - one sounding object: exciter -> object <-> body, rattle, pitch modulation
- `Source/Params.h` - parameter ids: per engine (`e1_pitch` ... `e6_pitch`) plus the master output
- `Source/PluginProcessor.*` - six engines: parameters, MIDI note routing, mixer and outputs, captures, kits
- `Source/Kits.*` - factory kits and reading/writing `.mpkit` files
- `Source/ui/*` - themes/look-and-feel, knobs, the engine strip, the clickable object view and the mode spectrum display
- `installer/MaterialPercussion.iss` - the Inno Setup installer script
- `.github/workflows/installer.yml` - builds the installer; pushing a tag `vX.Y.Z` (matching
  `project(... VERSION X.Y.Z)` in `CMakeLists.txt`) publishes it as a GitHub Release
- `mp.ps1` - local build / run / install tasks
