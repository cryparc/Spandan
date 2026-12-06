# 🎛️ SPANDAN (स्पंदन)
> **A Deterministic C++20 Real-Time Modular Audio DSP Engine & Polyphonic Synthesizer built with JUCE.**

---

<div align="center">

![C++20](https://img.shields.io/badge/C%2B%2B-20-blue?logo=c%2B%2B)
![License GPLv3](https://img.shields.io/badge/License-GPLv3-blue)
![Conventional Commits](https://img.shields.io/badge/Conventional%20Commits-1.0.0-yellow)

</div>

<p align="center">
  <img src="<img width="922" height="668" alt="SPANDAN_V_1" src="https://github.com/user-attachments/assets/ea8a0358-0e92-4649-8d2d-c92dd8059074" />" alt="SPANDAN UI" width="850">
</p>

## 📌 Executive Overview

**SPANDAN (स्पंदन)** is a production-grade, low-latency polyphonic software synthesizer and Digital Signal Processing (DSP) framework built natively in modern **C++20** using the **JUCE** audio application framework and managed via a multi-platform **CMake** build pipeline.

Rather than relying on static, hardwired subtractive signal chains or CPU-intensive sample streaming, SPANDAN is engineered around a **node-based modular graph architecture** (inspired by instruments such as Kilohearts Phase Plant, Xfer Records Serum, Vital, etc). The engine generates baseband audio signals through deterministic discrete-time phase accumulation, processes them through analog-modeled Zero-Delay Feedback (ZDF) filter topologies, and routes modulation dynamically using a lock-free bipartite parameter matrix.

The engine executes within a hard real-time audio callback thread, enforcing a strict **zero dynamic heap allocation (`new`/`malloc`) constraint** during live processing blocks to eliminate audio buffer underruns and priority inversion.

---

## ⚙️ Core Engineering & DSP Architecture

```
+--------------------------------------------------------------+
|                      UI & Parameter State                    |
|   (Modular Viewport Canvas, CyberJungleLookAndFeel, APVTS)   |
+------------------------------+-------------------------------+
                               | (Double-buffered Atomic Swap)
                               v
+--------------------------------------------------------------+
|                  Modular Graph & Mod Matrix                  |
|   * Fixed Pre-Allocated Slot Unions (8 Modules / Voice)      |
|   * Bipartite Routing: [SourceID -> TargetSlot -> ParamID]   |
|   * First-Order Recursive IIR Parameter Smoothing            |
+------------------------------+-------------------------------+
                               |
               +---------------+---------------+
               v                               v
       [Voice 0 DSP State]             [Voice 1..N DSP State]
       * NCO Phase Accumulator         * NCO Phase Accumulator
       * Vadim Zavalishin ZDF SVF      * Vadim Zavalishin ZDF SVF
       * Analog RC Exponential ADSR    * Analog RC Exponential ADSR
```

### 1. Zero-Allocation Modular Slot Union
- **Deterministic Memory Ceiling:** Dynamic module instantiation inside `processBlock()` is strictly avoided. Each voice maintains pre-allocated Plain Old Data (POD) memory structures for all module candidate engines (`Oscillator`, `Filter`, `ADSR`, `Distortion`).
- **Tag-Based O(1) Execution:** Modifying slot assignments in the UI performs an atomic type-index swap. The audio loop evaluates active modules without virtual table dispatch overhead in inner sample loops.
- **Cache-Line Alignment:** Voice state structures are aligned to 64-byte hardware cache boundaries (`alignas(64)`) to eliminate multi-core cache-line false sharing during polyphonic processing.

### 2. Numerically Controlled Oscillators (NCO) & Modulation
- Discrete-time phase accumulation: $\phi[n+1] = \left(\phi[n] + \frac{f_0}{f_s}\right) \pmod{1.0}$.
- Logarithmic cents detuning: $f_{\text{detuned}} = f_0 \cdot 2^{\frac{\Delta c}{1200}}$.
- Native support for decoupled audio-rate **Phase Modulation (PM)** and **Linear FM** without phase accumulator drift.
- Waveform engines: Pure Sine, Naive/Bandlimited Sawtooth, Variable-Width Pulse, Bipolar Triangle, and White Noise.

### 3. Zero-Delay Feedback (ZDF) State Variable Filter
- Implements **Vadim Zavalishin’s Topology-Preserving Transform (TPT)** Kerwin-Huelsman-Newcomb (KHN) 2-pole multi-mode filter.
- Eliminates unit delay artifacts in feedback paths using bilinear transform frequency pre-warping:
  $$g = \tan\left(\frac{\pi f_c}{f_s}\right), \quad k = \frac{1}{Q}, \quad a_0 = \frac{1}{1 + g(g + k)}$$
- Simultaneous Low-Pass, High-Pass, and Band-Pass outputs with bounded stability across $[20\text{ Hz}, 0.49 \times f_s]$.

### 4. Analog-Modeled RC ADSR Envelope Generator
- Modeled after continuous-time analog resistor-capacitor charging curves with state-machine control (`Attack`, `Decay`, `Sustain`, `Release`).
- Employs a $150\%$ target overshoot strategy on the Attack phase to produce a punchy, quasi-linear rise while retaining natural exponential decays.
- Smooth voice re-triggering preventing audible direct-current (DC) transient clicks.

### 5. Lock-Free Visual Analytics
- Real-time audio stream monitoring delivered to the UI thread via a lock-free Single-Producer Single-Consumer (SPSC) circular ring buffer (`AudioFifo`).
- 60 FPS Oscilloscope with zero-crossing hysteresis trigger stabilization.
- Radix-2 Cooley-Tukey Fast Fourier Transform (FFT) spectral visualizer utilizing Hann windowing to suppress discrete block spectral leakage.

---

## 🛠️ Technology Stack & Toolchain

| Layer | Component / Standard |
| :--- | :--- |
| **Language** | Modern C++ (C++20 standard: `/std:c++20` on MSVC, `-std=c++20` on Clang/GCC) |
| **Framework** | JUCE 9 (`juce_audio_basics`, `juce_audio_processors`, `juce_gui_basics`, `juce_dsp`) |
| **Build System** | Modern CMake (3.22+) generating native Visual Studio / Xcode / Ninja build files |
| **Target Formats** | **VST3** (Windows / macOS), **AU** (Audio Unit v2 for macOS), **Standalone** application |
| **UI Design Language** | Custom *Cyber-Jungle* vector theme (`CyberJungleLookAndFeel`) rendered on JUCE vector paths |

---

## 🚀 Building from Source

### Prerequisites
- **Git** with command-line tools
- **CMake 3.22 or higher**
- **C++20 compliant compiler:**
  - **Windows:** Visual Studio 2022 (MSVC v143+) with C++ Desktop Development workload
  - **macOS:** Xcode 15+ / Clang 15+

### Build Steps

1. **Clone the repository:**
   ```bash
   git clone https://github.com/cryparc/Spandan.git
   cd Spandan
   ```

2. **Configure with CMake:**
   ```bash
   # Windows (Visual Studio 2022)
   cmake -B build -G "Visual Studio 17 2022" -A x64

   # macOS / Linux (Ninja or Makefiles)
   cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
   ```

3. **Compile the plugin binaries:**
   ```bash
   cmake --build build --config Release --parallel
   ```

4. **Locate the compiled artifacts:**
   Upon successful compilation, binaries are generated in the `build/Spandan_artefacts/Release/` directory:
   - **VST3 Plugin:** `VST3/Spandan.vst3`
   - **Standalone Executable:** `Standalone/Spandan.exe` (or `Spandan.app` on macOS)

---

## 🧪 Testing & Verification

SPANDAN incorporates automated regression and property-based mathematical testing:
- **Phase Boundary Tests:** Verifies normalized phase wrap monotonicity $\phi \in [0.0, 1.0)$ over continuous multi-cycle sweeps.
- **ZDF Stability & NaN Trapping:** Sweeps filter cutoff across the Nyquist boundary to assert zero infinite or `NaN` samples.
- **Real-Time Memory Audits:** Test harnesses asserting zero dynamic heap allocations occur during polyphonic voice execution.

Run the test suite using CTest:
```bash
ctest --test-dir build --output-on-failure
```

---

## 🌿 Contribution & Git Workflow

We adhere strictly to the Conventional Commits specification and a structured GitFlow model to maintain clean versioning and automated changelog generation.

### Commit Format
```text
<type>(<scope>): <short imperative description>

- <detailed bullet point 1>
- <detailed bullet point 2>
```

| Type | Purpose | Example |
| :--- | :--- | :--- |
| `feat` | New DSP capability or UI feature | `feat(dsp): implement modular DspModule slot union` |
| `fix` | Bug fix or numerical patch | `fix(filter): clamp cutoff below Nyquist frequency` |
| `build` | CMakeLists, tooling, or compiler flag change | `build(cmake): link juce_audio_utils to test runner` |
| `perf` | Real-time performance optimization | `perf(voice): align voice DSP states to 64-byte cache lines` |
| `test` | Adding or refactoring unit test harnesses | `test(osc): add phase accumulator wrap regression test` |
| `chore` | Maintenance tasks | `chore: clean repo root assets` |

### Branching Convention
- `main`: Protected production branch. All changes enter via tested Pull Requests.
- `feat/<topic>`: Isolated feature development branches (e.g., `feat/dsp-core-modular`).
- `fix/<issue>`: Targeted bug fixes.

---

## 📄 License

This project is licensed under the **GNU General Public License v3.0 (GPLv3)**. See the LICENSE file for full details.

*Engineered by **Prashant Singh**.*
