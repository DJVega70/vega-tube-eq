# Vega Productions — Tube EQ (VT-1)

![Vega Tube EQ](docs/screenshot.png)

A passive-style program equalizer with a tube output stage, for kicks, bass, keys, vocals and the mix bus.

| Section | Controls |
|---|---|
| **Low Frequency** | **CPS** (20 / 30 / 60 / 100 Hz), **Boost**, **Atten**. Turn up Boost *and* Atten at the same time for the classic trick: a fat low-end bump with a tight dip just above it |
| **High Boost** | **KCS** (3 / 4 / 5 / 8 / 10 / 12 / 16 kHz), **Bandwidth** (sharp to broad), **Boost** |
| **High Atten** | **KCS** (5 / 10 / 20 kHz), **Atten** |
| **Output** | **Tube** (2x oversampled, asymmetric for even harmonics), **Output**, **EQ In** (bypasses the EQ but keeps the tube) |

The curve display at the top shows exactly what the EQ is doing.

**Factory presets:** Flat (Tube Only) · Kick Trick 60 · Deep House Low End · Rhodes Sparkle · Vocal Air · Silky Top · Mix Bus Warmth · Old Radio

## Install (FL Studio on Windows)
1. Open the **Releases** page of this repo (right side of the GitHub page) and download **VegaTubeEQ-Windows-VST3.zip**.
2. Unzip it and copy the **Vega Productions Tube EQ.vst3** folder to `C:\Program Files\Common Files\VST3\`.
3. In FL Studio: **Options > Manage plugins > Find more plugins**. It shows up under **Vega Productions**.

There is also a **Standalone** `.exe` in the build artifacts, so you can play it without opening FL Studio.

## Build it yourself (optional)
```
cmake -B build -A x64 -DVEGA_TESTS=ON
cmake --build build --config Release --target VegaTubeEQ_VST3
```
Every push to `main` builds Windows + macOS on GitHub Actions, runs the offline self-test (every preset, checking for NaNs, runaway levels and silence) and publishes a release.

Part of the **Vega Productions House Suite**: Keys, Bass, Organ and Tube EQ.
