MASTER DEVELOPMENT PROMPT — TRIPLE ENGINE REVERB / UNIVERSAL CROSS-PLATFORM DSP ARCHITECTURE

1. PROJECT OVERVIEW

Develop a professional, high-end, experimental and creative reverb audio plugin using a universal, modular and cross-platform C++ codebase.

The plugin must combine three independent but interconnected reverb engines:

1. ANALOG
2. DIGITAL
3. EXPERIMENTAL

The goal is to create an instrument for spatial sound design, cinematic soundscapes, ambient textures, orchestral processing, electronic music production, sound design and professional mixing.

This must not be another conventional reverb plugin.

The defining sonic characteristics must be:

* MASSIVE
* DENSE
* DEEP
* WIDE
* HEAVY
* ORGANIC
* EVOLVING
* EXPERIMENTAL

The reverb must produce a powerful, dense and physically substantial sound even at relatively short decay times. Long decay times must be capable of creating monumental, evolving sonic environments.

Do not achieve the desired sound simply by increasing the decay time or adding excessive feedback. Design the DSP architecture specifically to create density, body, depth, width and controlled spectral complexity.

The project must be developed as a genuinely universal codebase, with shared DSP and application logic wherever possible.

2. TECHNOLOGY AND PLATFORM REQUIREMENTS

Use:

* C++
* JUCE framework
* CMake
* Modern C++ standards supported by the selected JUCE version
* 64-bit floating-point internal DSP processing where appropriate
* Modular DSP architecture
* Parameter management compatible with DAW automation

Target formats:

* VST3
* AU
* Standalone

Target platforms:

* macOS — Apple Silicon and Intel where supported
* Windows — x64
* Linux — x64

The architecture must allow development and compilation on different operating systems without rewriting the DSP code.

Separate platform-specific code from the common DSP engine.

The code must be compatible with Apple Silicon and professional DAWs, particularly Logic Pro.

Support sample rates from 44.1 kHz to 192 kHz and mono/stereo processing.

Prepare the architecture so that additional channel configurations can be introduced later.

Do not assume that all platforms have identical compiler capabilities. Verify compatibility and document any platform-specific requirements.

3. GLOBAL SIGNAL ARCHITECTURE

Implement the following conceptual signal flow:

INPUT
→ INPUT STAGE
→ GLOBAL PHYSICA
→ ROUTING MATRIX
→ THREE INDEPENDENT REVERB BRANCHES
→ RETURN MIXER
→ MASTER FX
→ OUTPUT STAGE

The three branches are:

* ANALOG BRANCH
* DIGITAL BRANCH
* EXPERIMENTAL BRANCH

Each branch must have its own processing state, parameters, buffers and independent bypass.

The plugin must allow the user to operate:

* Only one engine.
* Any two engines simultaneously.
* All three engines simultaneously.
* Engines in parallel.
* Engines in serial.
* Frequency-split routing.
* Custom routing configurations.

An inactive engine should not consume unnecessary CPU resources.

4. PHYSICA — PHYSICAL RESONANCE PROCESSING

PHYSICA is a dedicated processing architecture that shapes the input signal before it enters the reverb engines.

It must also be possible to place independent PHYSICA processors inside each engine branch.

Architecture:

* One GLOBAL PHYSICA processor.
* One independent PHYSICA processor for ANALOG.
* One independent PHYSICA processor for DIGITAL.
* One independent PHYSICA processor for EXPERIMENTAL.

Each instance must have independent parameters and processing state.

GLOBAL PHYSICA must be independently bypassable. Each branch PHYSICA must also have its own ON/OFF switch.

PHYSICA modules

1. EXCITER
    * Excitation intensity
    * Transient response
    * Harmonic excitation
    * Frequency-dependent excitation
2. RESONATOR
    * Metal Plate
    * Wooden Body
    * Glass
    * String Resonance
    * Tube
    * Membrane
    * Bell
    * Ceramic
3. BODY
    * Low-Mid Resonance
    * Body Density
    * Harmonic Weight
    * Low Frequency Bloom
    * Resonance Decay
4. DISPERSION
    * Frequency-dependent delay
    * Dispersion amount
    * Resonance spreading
5. DYNAMICS
    * Envelope shaping
    * Transient control
    * Compression
    * Dynamic response
6. CHARACTER
    * Saturation
    * Nonlinear response
    * Tonal shaping
    * Warmth

Main controls

* Resonance
* Decay
* Damping
* Excitation
* Material
* Tension
* Stiffness
* Brightness
* Body
* Character

PHYSICA must create a convincing physical and resonant character without introducing uncontrolled resonances or excessive low-mid accumulation.

5. ANALOG REVERB ENGINE

Develop a dedicated analog-inspired reverb engine with multiple algorithms.

Algorithms:

* Plate
* Spring
* Chamber
* Room

Use suitable combinations of:

* Feedback delay networks
* All-pass diffusion
* Dispersive delay lines
* Early reflections
* Resonant filtering
* Controlled saturation
* Modulated delay lines

Controls

* Decay: 0.2–30 seconds
* Pre-delay: 0–250 ms
* Size
* Density
* Diffusion
* Damping
* Modulation Depth
* Modulation Rate
* Character
* Saturation
* Early/Late Balance
* Width

Character options:

* Warm
* Neutral
* Dark

The Analog engine must sound rich, warm, dense and physically substantial.

The Spring algorithm must have its own resonant and dispersive character.

The Plate algorithm must produce a dense and smooth reverberation.

The Chamber and Room algorithms must provide convincing early reflections and spatial depth.

6. DIGITAL REVERB ENGINE

Develop a high-quality digital reverb architecture.

Use:

* Early Reflection Generator
* 8–16 channel Feedback Delay Network
* All-pass Diffusion Network
* Damping Filters
* Modulated Delay Lines
* Stereo Decorrelator
* Early/Late Balance

Available characters:

* Small Room
* Large Hall
* Cathedral
* Concert Hall
* Modulated Space
* Infinite Hall

Controls

* Decay
* Size
* Density
* Diffusion
* Pre-delay
* Damping
* Modulation
* Early/Late
* Width
* Depth
* Character

The Digital engine must not sound sterile, thin or excessively clean.

It must be capable of producing large, dense, smooth and deep spaces.

7. EXPERIMENTAL HYBRID ENGINE

This engine must combine conventional reverb processing with granular and spectral processing.

It is a hybrid architecture, not simply a granular effect placed after a conventional reverb.

Implement four interconnected subsystems:

A. FDN CORE

* 16-channel FDN architecture.
* Dense diffusion.
* Controlled feedback.
* Damping.
* Delay modulation.
* Independent density control.
* Stable and energy-bounded feedback matrix.

B. GRANULAR ENGINE

Implement a granular processor using a circular audio buffer.

Controls:

* Grain Size: 5–500 ms
* Grain Density: 1–100 grains/second
* Scatter: 0–100%
* Position: 0–100%
* Pitch: -24 to +24 semitones
* Pitch Random: 0–100%
* Reverse: Off / On / Probability
* Grain Feedback: 0–95%
* Grain Spread: 0–100%
* Grain Mix: 0–100%

Grain direction:

* Forward
* Reverse
* Alternating
* Random

The granular buffer should support a configurable duration, with an initial design target of up to 10 seconds, subject to memory and CPU testing.

C. SPECTRAL ENGINE

Implement STFT/FFT-based spectral processing.

Supported FFT sizes:

* 1024
* 2048
* 4096
* 8192

Controls:

* Spectral Freeze
* Spectral Blur
* Spectral Decay
* Spectral Feedback
* Frequency Shift
* Frequency Spread
* Harmonic Emphasis
* Spectral Density
* Mix

Implement suitable overlap, windowing and reconstruction methods.

Maintain phase consistency and avoid unnecessary spectral artifacts.

D. TIME MANIPULATION

Implement:

* Reverse
* Time Stretch
* Time Warp
* Time Scatter
* Variable Decay
* Pitch Drift
* Temporal Blur

These processes must be designed to work together with the FDN, granular and spectral subsystems.

8. FREEZE ARCHITECTURE

Implement three independent Freeze modes.

REVERB FREEZE

Freeze the existing reverb tail.

The frozen tail must sustain without continuously accumulating new input energy.

GRANULAR FREEZE

Freeze the granular buffer.

Allow continued manipulation of:

* Grain Size
* Position
* Pitch
* Density
* Scatter
* Direction

SPECTRAL FREEZE

Freeze the spectral structure.

Allow further manipulation of:

* Harmonic content
* Blur
* Frequency Shift
* Spectral Filtering
* Pitch
* Density

Freeze operation modes:

* Momentary
* Latching
* Capture

The user must be able to play new dry input over the frozen wet signal.

Freeze must be stable, free from uncontrolled energy accumulation and protected against DC offset and excessive feedback.

9. TIME ARCHITECT — EVOLUTION OF THE SONIC LANDSCAPE

This is one of the most important creative features of the plugin.

Develop a dedicated TIME ARCHITECT module that controls the temporal evolution of the entire reverb soundscape.

The user must be able to determine exactly when specific sonic processes begin, develop, reach their maximum intensity and fade away.

This must be independent of the conventional Decay control.

Main concept

The plugin must be able to transform a relatively simple initial sound into a massive, dense, evolving and complex sonic environment over a user-defined period.

For example:

* At 0 seconds: the initial sound is relatively intimate.
* At 3 seconds: physical resonances begin to emerge.
* At 5 seconds: the sound starts expanding.
* At 8 seconds: reverb density reaches a higher level.
* At 12 seconds: granular and spectral processing becomes prominent.
* At 20 seconds: degradation and spectral transformation begin.
* At 30 seconds: the sound reaches a monumental atmospheric state.

These are examples, not fixed processing stages.

TIME ARCHITECT parameters

1. BLOOM START
    * Defines when spatial expansion begins.
    * Range: 0–30 seconds.
2. BODY EMERGENCE
    * Defines when resonant body and harmonic weight become prominent.
    * Range: 0–30 seconds.
3. DENSITY RISE
    * Defines when reverb density begins increasing.
    * Range: 0–30 seconds.
4. GRANULAR ENTRY
    * Defines when granular processing enters the sound.
    * Range: 0–30 seconds.
5. SPECTRAL ENTRY
    * Defines when spectral processing becomes active.
    * Range: 0–30 seconds.
6. DEGRADATION START
    * Defines when tape, digital or glitch degradation begins.
    * Range: 0–30 seconds.
7. MAXIMUM INTENSITY
    * Defines when the selected process reaches its maximum intensity.
8. FADE / RELEASE
    * Defines the release and fading behavior of the evolving process.

TIME POSITION

Implement a dedicated TIME POSITION control.

This control allows the user to jump directly to a particular point in the sound’s evolution.

For example, the user can move directly to the state that would normally occur after 15 seconds.

This must not produce clicks, abrupt parameter jumps or unstable feedback.

Use safe parameter interpolation and appropriate crossfading.

EVOLUTION TIMELINE

Implement an internal timeline model that describes the evolution of the sound over time.

Each process must have:

* Start Time
* End Time
* Intensity
* Curve Shape
* Smoothing
* Enable/Disable

Curve shapes:

* Linear
* Exponential
* Logarithmic
* S-Curve
* Smooth
* Custom

The timeline must support independent control of each process.

Independent engine timelines

ANALOG, DIGITAL and EXPERIMENTAL must have independent evolution timelines.

The user must be able to configure different development times for each engine.

For example:

* Analog gradually develops warmth and resonances.
* Digital gradually increases spatial depth and width.
* Experimental introduces granular and spectral transformation later in the evolution.

Synchronization and automation

TIME ARCHITECT must support:

* Internal elapsed-time operation.
* DAW transport synchronization where appropriate.
* Host automation.
* Reset and retrigger.
* MIDI control where appropriate.
* Integration with Rhythmic Motion.
* Integration with the 16-step sequencer.

The implementation must define clearly whether timeline time is measured from note/input onset, transport start, manual trigger or Freeze Capture.

Support multiple trigger modes where technically appropriate.

The timeline must remain deterministic and predictable when used in DAW automation.

10. RHYTHMIC MOTION

Develop a global modulation system available to all three engines.

Controls:

* ON/OFF
* SYNC
* RATE
* DEPTH
* PHASE
* SWING
* SHAPE
* SMOOTH
* DIVISION

Supported rhythmic divisions:

* 1/1
* 1/2
* 1/4
* 1/8
* 1/16
* 1/32
* 1/8T
* 1/16T
* 1/8D
* 1/16D

When SYNC is enabled, synchronize to the DAW tempo.

When SYNC is disabled, use free-running Hz-based modulation.

16-STEP SEQUENCER

Implement a 16-step modulation sequencer.

Each step must support:

* Step Value
* Enable
* Probability
* Length
* Smoothing

Playback modes:

* Forward
* Reverse
* Ping-Pong
* Random

Additional controls:

* Swing
* Humanize
* Reset
* Retrigger
* Sequence Length

The sequencer must be independently enabled and disabled.

It must be possible to use the sequencer without enabling the main Rhythmic Motion module.

11. MODULATION MATRIX

Implement a flexible modulation matrix.

Sources:

* LFO 1
* LFO 2
* LFO 3
* 16-Step Sequencer
* Envelope Follower
* Random Generator
* Manual Modulation
* MIDI CC

Provide at least 16 modulation routes, with an architecture that can support 32.

Each route must support:

* Source
* Destination
* Amount
* Minimum
* Maximum
* Polarity
* Smoothing
* Enable/Disable

Multiple sources must be capable of controlling the same destination.

A source must be capable of controlling multiple destinations.

Allow modulation of:

* Decay
* Size
* Damping
* Diffusion
* Width
* Grain Size
* Scatter
* Pitch
* Spectral Blur
* Feedback
* Degrade
* Mix
* Density
* Freeze texture
* Freeze position
* Mass
* Body
* Bloom
* Depth

Protect sensitive parameters such as feedback and resonance with safe modulation limits.

Do not apply uncontrolled audio-rate modulation to discrete parameters such as algorithm selection.

12. DEGRADATION ENGINE

Provide a degradation module available in all three engines.

Characters:

TAPE

* Saturation
* Wow
* Flutter
* Dropout

DIGITAL

* Bit Reduction
* Sample Rate Reduction
* Digital Artifacts

BROKEN

* Glitch
* Dropouts
* Random Artifacts

DUST

* Noise
* Crackle
* Filtering

Controls:

* Degrade Amount
* Bit Depth
* Sample Rate
* Saturation
* Noise
* Wow
* Flutter
* Dropout
* Crackle
* Degrade Mix

Implement a Degradation Envelope that allows degradation to increase gradually throughout the reverb tail.

Integrate Degradation with TIME ARCHITECT, Rhythmic Motion and the Sequencer.

13. MASSIVE SOUND ARCHITECTURE

The overall sound must be massive, dense, deep and physically substantial.

Implement dedicated DSP mechanisms to achieve this.

DENSE CORE

* High-density FDN.
* Multiple diffusion stages.
* Irregular delay-line lengths.
* Controlled modulation.
* Independent early and late density.
* Reduced static resonances.

BODY GENERATOR

Develop a dedicated processor for:

* Low-Mid Resonance
* Body Density
* Harmonic Weight
* Low Frequency Bloom
* Controlled Saturation
* Resonance Decay

Avoid uncontrolled accumulation in the 100–500 Hz region.

MULTI-LAYER TAIL

Divide the reverberation into three conceptual layers:

1. EARLY BODY
2. DENSE CORE
3. LONG TAIL

Each layer must have independent:

* Level
* Decay
* Damping
* Width

MASSIVE MACROS

Implement six main macro controls:

* MASS
* DENSITY
* BODY
* DEPTH
* BLOOM
* WIDTH

Each macro must control multiple internal DSP parameters through carefully designed mappings.

The mappings must be musically useful and must not create unstable parameter combinations.

All three engines must be capable of producing massive and dense sounds independently.

The sound must remain impressive at 2–3 seconds of decay.

At 20–30 seconds, it must be capable of creating monumental sonic landscapes.

14. ROUTING MATRIX

Implement four routing modes:

1. PARALLEL
2. SERIAL
3. SPLIT
4. CUSTOM

PARALLEL

All selected engines receive the signal simultaneously.

SERIAL

The signal passes through one engine and then into another.

SPLIT

Use frequency-dependent routing.

Example:

* Low frequencies → Analog
* Mid frequencies → Digital
* High frequencies → Experimental

Provide adjustable crossover frequencies, slopes and phase control.

CUSTOM

Allow the user to define individual send and return connections.

Implement a graph-based routing manager.

Prevent accidental cyclic routing. Only explicitly designed and protected feedback loops inside the DSP engines may use feedback.

15. RETURN MIXER

Provide an independent return section for each engine.

Controls:

* Level
* Pan
* Width
* Phase
* Mute
* Solo
* Bypass

Provide global Dry/Wet control and suitable routing behavior.

Maintain stable stereo imaging and mono compatibility.

16. MASTER FX

Implement a shared Master FX section.

EQ

* Low Shelf
* High Shelf
* Parametric Mid
* Low Cut
* High Cut

COMPRESSOR

Implement a versatile professional compressor with:

* Threshold
* Ratio
* Attack
* Release
* Knee
* Makeup Gain

Compressor characters:

* Clean
* Vintage
* Glue
* Punch
* Pumping
* Smooth

Include useful factory compressor presets.

SATURATION

* Tube
* Tape
* Soft Clip
* Hard Clip
* Drive

STEREO

* Width
* Rotation
* Mid/Side
* Mono Bass

All Master FX modules must have independent bypass controls.

17. MORPH ENGINE

Implement a MORPH system that allows the user to move smoothly between two complete processing states.

Example:

Digital Hall → Wide Ambient → Granular Space → Spectral Freeze → Experimental Landscape.

Morph must be automatable by the DAW and controllable through the Sequencer and modulation system.

Avoid abrupt algorithm changes.

Use parameter interpolation, state management and crossfading where necessary.

Preserve the state of the processing engines when morphing between configurations.

18. FACTORY PRESETS AND USER BANK

Develop a preset architecture with:

* At least 150 factory presets.
* User Bank capable of storing at least 300 user presets.
* Preset categories.
* Preset search.
* Save.
* Save As.
* Rename.
* Delete.
* Import.
* Export.

Suggested Analog presets:

* Vintage Plate
* Studio Chamber
* Spring 1968
* Warm Hall
* Dark Room
* Tape Space
* Classic Vocal

Suggested Digital presets:

* Large Hall
* Cathedral
* Infinite Space
* Wide Ambient
* Crystal
* Modulated Hall
* Deep Blue

Suggested Experimental presets:

* Frozen Universe
* Granular Rain
* Metallic Dreams
* Broken Machine
* Spectral Clouds
* Reverse Galaxy
* Digital Decay
* Infinite Particles
* Glitch Cathedral
* Dark Matter
* Time Collapse
* Liquid Space

Presets must store all relevant engine, modulation, routing, Freeze, TIME ARCHITECT and Master FX parameters.

Preset loading must be click-free and safe for real-time audio processing.

19. GUI ARCHITECTURE

The GUI will be developed according to a separate reference image that I will provide.

Do not invent or finalize the visual design before receiving the reference image.

However, prepare the code architecture so the interface can communicate with all DSP modules.

Separate GUI and DSP code completely.

The GUI must support:

* Parameter editing.
* Modulation assignment.
* Timeline visualization.
* Routing visualization.
* Preset management.
* Engine selection.
* Freeze controls.
* Sequencer editing.
* Morph control.
* Visual feedback for active processing.

Implement a dedicated Evolution Timeline visualization that displays the temporal development of the sound.

The visual timeline must reflect the actual DSP parameters and their evolution.

Use JUCE components with a modular and maintainable architecture.

20. REAL-TIME AUDIO REQUIREMENTS

This is a critical requirement.

The audio thread must be real-time safe.

Do not perform:

* Memory allocation.
* Mutex locking.
* File I/O.
* Preset file operations.
* Blocking operations.
* Unpredictable background processing.

inside the audio processing callback.

Use appropriate:

* Preallocated buffers.
* Lock-free communication where necessary.
* Atomic parameter transfer.
* Parameter smoothing.
* Click-free bypass.
* Safe crossfades.
* Stable feedback management.
* Efficient buffer handling.

All DSP modules must handle:

* Different block sizes.
* Different sample rates.
* Mono and stereo input.
* Silence.
* Transport changes.
* Preset changes.
* Host automation.
* Plugin bypass.
* Freeze transitions.

Ensure that no engine generates uncontrolled feedback, DC offset, NaN or Inf values.

Implement suitable safeguards and recovery mechanisms.

21. CPU AND MEMORY OPTIMIZATION

This plugin contains several computationally demanding DSP systems.

Design the architecture to use CPU efficiently.

Requirements:

* Inactive engines must not process unnecessarily.
* FFT processing must be optimized.
* Granular buffers must be allocated safely.
* Oversampling must be selective.
* Expensive processes must have appropriate enable/disable states.
* Avoid redundant calculations.
* Reuse buffers where safe.
* Avoid unnecessary copying.
* Profile CPU usage on real hardware.

Do not invent performance figures.

Measure CPU and memory consumption under realistic conditions.

Test multiple simultaneous engines, Freeze, granular processing, spectral processing and modulation.

22. RECOMMENDED SOFTWARE ARCHITECTURE

Use a modular class structure.

Suggested architecture:

PluginProcessor

* InputStage
* GlobalPhysicaProcessor
* RoutingMatrix
* AnalogBranch
    * PhysicaProcessor
    * AnalogReverbEngine
* DigitalBranch
    * PhysicaProcessor
    * DigitalReverbEngine
* ExperimentalBranch
    * PhysicaProcessor
    * ExperimentalReverbEngine
    * FDNProcessor
    * GranularProcessor
    * SpectralProcessor
    * FreezeProcessor
* TimeArchitect
* EvolutionTimeline
* RhythmicMotion
* ModulationMatrix
* StepSequencer
* DegradationEngine
* BodyGenerator
* MultiLayerTail
* ReturnMixer
* MasterFX
* MorphEngine
* OutputStage
* PresetManager

This is a conceptual structure. Improve it when necessary, but preserve modularity and clear responsibilities.

Each module must have a clear interface, independent state and testable behavior.

Avoid creating one enormous PluginProcessor class containing all DSP implementation.

23. DEVELOPMENT PHASES

Do not attempt to implement everything in one step.

Develop the plugin in clearly defined phases.

PHASE 1 — CORE ARCHITECTURE

* JUCE project.
* CMake configuration.
* PluginProcessor.
* PluginEditor.
* Parameter system.
* Input and output stages.
* Basic routing.
* Cross-platform build configuration.

PHASE 2 — ANALOG ENGINE

* Plate.
* Spring.
* Chamber.
* Room.
* Density and diffusion.
* Early reflections.
* Testing.

PHASE 3 — DIGITAL ENGINE

* FDN.
* Early reflections.
* Modulated delay lines.
* Stereo decorrelation.
* Damping.
* Testing.

PHASE 4 — EXPERIMENTAL FDN

* 16-channel FDN.
* Dense diffusion.
* Feedback stability.
* Multi-layer tail.
* Body Generator.

PHASE 5 — GRANULAR ENGINE

* Circular buffer.
* Grain scheduling.
* Pitch manipulation.
* Reverse.
* Scatter.
* Feedback.
* Stereo spread.

PHASE 6 — SPECTRAL ENGINE

* FFT/STFT.
* Spectral Freeze.
* Blur.
* Shift.
* Decay.
* Reconstruction.

PHASE 7 — FREEZE

* Reverb Freeze.
* Granular Freeze.
* Spectral Freeze.
* Capture.
* Momentary.
* Latching.

PHASE 8 — TIME ARCHITECT

* Evolution Timeline.
* Bloom Start.
* Body Emergence.
* Density Rise.
* Granular Entry.
* Spectral Entry.
* Degradation Start.
* Time Position.
* Independent engine timelines.
* DAW synchronization and automation.

PHASE 9 — MODULATION

* LFOs.
* Rhythmic Motion.
* 16-step Sequencer.
* Modulation Matrix.
* MIDI CC.

PHASE 10 — DEGRADATION AND MASTER FX

* Tape.
* Digital.
* Broken.
* Dust.
* EQ.
* Compressor.
* Saturation.
* Stereo processing.

PHASE 11 — MORPH AND PRESETS

* Morph engine.
* Preset management.
* Factory presets.
* User Bank.

PHASE 12 — GUI

Use the reference image I will provide.

PHASE 13 — TESTING AND OPTIMIZATION

* DSP testing.
* CPU profiling.
* Memory testing.
* Stability testing.
* AU validation.
* VST3 validation.
* Standalone validation.
* Cross-platform builds.

24. TESTING AND QUALITY CONTROL

Every development phase must include testing.

Create automated tests wherever possible.

Test:

* DSP stability.
* Frequency response.
* Impulse response.
* Decay behavior.
* Stereo correlation.
* Mono compatibility.
* Feedback stability.
* Freeze stability.
* Parameter smoothing.
* Automation behavior.
* Preset loading.
* State restoration.
* Sample-rate changes.
* Buffer-size changes.
* CPU usage.
* Memory usage.

Verify that all parameters behave as intended.

Use test signals, impulse responses, sine waves, noise, transient material, sustained instruments and musical material.

Listen critically to the results.

Do not consider a module complete merely because it compiles.

A module is complete only when it compiles, passes its relevant tests and produces the intended audible result.

25. IMPORTANT DEVELOPMENT INSTRUCTIONS FOR CLAUDE

Follow these instructions throughout development:

1. First inspect the existing repository and all existing source files before modifying anything.
2. Do not delete, replace or rewrite existing working code without understanding its purpose.
3. Preserve existing functionality whenever possible.
4. Create a clear project architecture before implementing the complete DSP system.
5. Use independent source and header files for logically separate modules.
6. Keep DSP code independent from GUI code.
7. Do not use placeholder DSP algorithms in modules presented as completed.
8. Do not create controls that are visually functional but disconnected from the actual DSP engine.
9. Every parameter must have a real and verifiable effect on the sound.
10. All parameters must be correctly exposed to the DAW for automation where appropriate.
11. Implement proper parameter smoothing and safe transitions.
12. Compile and test after every development phase.
13. Fix all compiler errors and warnings that affect reliability before proceeding.
14. Do not introduce unnecessary third-party dependencies.
15. Document complex DSP algorithms and explain their implementation.
16. Maintain a clean Git history and use logical commits.
17. Keep the project buildable at every completed milestone.
18. Do not claim that a platform or plugin format works until it has actually been built and tested on the relevant platform.
19. Do not sacrifice sound quality merely to reduce development time.
20. If a requested feature requires a technically different approach, explain the alternatives and recommend the most reliable implementation.

26. FIRST TASK — ARCHITECTURE AND IMPLEMENTATION PLAN

Before writing substantial code:

1. Inspect the repository.
2. Identify the current JUCE and CMake configuration.
3. Determine the existing plugin formats and platform targets.
4. Propose the complete class architecture.
5. Define the interfaces between DSP modules.
6. Define the parameter system and parameter identifiers.
7. Define the signal flow and routing model.
8. Identify the most computationally expensive modules.
9. Identify potential real-time safety risks.
10. Propose a realistic phased implementation plan.

Present the architecture and implementation plan before beginning major code changes.

Then implement PHASE 1.

After completing each phase:

* Report the files created or modified.
* Explain what has been implemented.
* Explain what remains incomplete.
* Report build results.
* Report test results.
* Identify known limitations.
* Propose the next phase.

Do not move forward by silently assuming that previous phases are correct.

FINAL OBJECTIVE

Create a professional, original, high-quality triple-engine reverb instrument.

It must combine the musical character of analog reverberation, the precision and spatial depth of digital reverberation, and the creative possibilities of granular, spectral and time-based processing.

Its most important characteristic must be the ability to create MASSIVE, DENSE, DEEP and EVOLVING sonic landscapes.

TIME ARCHITECT must allow the user to determine exactly when and how the sound transforms over time.

The result must be a stable, efficient, maintainable and genuinely cross-platform audio plugin, with a codebase that can be developed further for years.

Prioritize sound quality, DSP integrity, modular architecture, real-time safety and long-term maintainability over superficial feature count.