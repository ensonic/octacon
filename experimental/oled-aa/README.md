# SSD1309 Temporal Anti-Aliasing / Grayscale Experiment

Experiment exploring whether 1–2 simulated gray levels (via temporal PWM / frame-rate control) can improve text quality on Octacon v2's dual 2.42" 128×64 monochrome **SSD1309** OLEDs without forking U8g2.

![1-bit vs. stem-solid curve-only AA comparison](aa_comparison.jpg)

- **Left OLED:** 10 px Roboto (1-bit vs. stem-solid AA), `Polymer / Vibrato` (AA), and 4-shade swatch bar (`0% | 33% | 67% | 100%`).
- **Right OLED:** 10 px Roboto (1-bit vs. AA), 9 px Roboto AA (`Filter Drive 100%`), 10 px LiberationSans AA, and 10 px Roboto digits/symbols.

## Files

- `main_aa_exp.cpp` — RP2350 Core-1 horizontal-mode SPI refresh loop with phase-locked timing (`nextPlaneUs += periodUs`) and live tuning over knobs/buttons and USB CDC (`/dev/ttyACM0`: `T=<us>`, `P=<2|3>`, `N=<nudge_us>`, `C=<contrast>`).
- `gen_aa_demo.py` — Generates 2-plane (1 gray = 50%) and 3-plane (2 grays = 33%/67%) SSD1309 bitplanes using stem-solid, curve-only anti-aliasing.
- `track_tear.py` — Closed-loop `/dev/video0` webcam script that sweeps `T` over `/dev/ttyACM0` and measures the signed vertical velocity of the tear band to locate the exact zero-beat period.

## Key Findings

1. **Stem-solid, curve-only AA looks great on 128×64:**
   - Standard TTF anti-aliasing at 8–9 px makes entire vertical stems gray, causing dim and noticeably flickering text.
   - Snapping pixels with `>= 45%` coverage to **100% solid white** (ON in all planes) and using gray strictly for `15%–45%` curve/diagonal edge pixels keeps full brightness and eliminates flicker on text bodies while noticeably smoothing curves (`C, o, s, 0–9, %`).
2. **Core 1 eliminates macro glitches:**
   - Running the refresh loop on Core 0 alongside `knobs.tick()`, `capsense.touch()`, and `dbg.printf()` caused occasional whole-screen brightness glitches whenever a plane was delayed by a millisecond.
   - Moving SPI0 exclusively to **RP2350 Core 1** with `nextPlaneUs += periodUs` eliminated those full-screen glitches completely.
3. **`0xA8` MUX-parking (the ArduboyG SSD1306 VSYNC trick) does not work on SSD1309:**
   - Setting `0xA8 0x01` or `0xA8 0x0F` mid-frame caused visual artifacts and heavy distortion on these SSD1309 panels. Only free-running timing (`0xA8 0x3F`) worked cleanly.
4. **Uncalibrated RC oscillator drift prevents turnkey 3-plane (2-gray) sync:**
   - Closed-loop webcam calibration cleanly tracked the beat wave crossing zero:
     - `6960 µs` → `-10.47 px/frame`
     - `7000 µs` → `-6.26 px/frame`
     - `7040 µs` → `-1.00 px/frame`
     - **`7050 µs` → `+0.07 px/frame`** (`~141.86 Hz`)
     - `7080 µs` → `+4.12 px/frame`
   - However, the panel's internal RC oscillator drifted from `~6941 µs` to `~7049 µs` (+1.5%) as it warmed up, and the two displays have separate RC oscillators — so a hardcoded `T` cannot stay beat-free across warm-up, both panels, and different hardware units.
5. **SPI cable speed ceiling (~4 MHz on 200 mm dupont cables):**
   - `9.375 MHz` (`2.1 ms` dual transfer) corrupted the left display immediately.
   - `5.77 MHz` (`3.4 ms` dual transfer) looked clean initially, but accumulated column/command corruption on the left display over ~40 minutes (~350k frames).
   - `4 MHz` (U8g2's default) is reliable, taking `5.0 ms` per dual-screen transfer (~72% bus duty at 144 Hz).
6. **Concurrent SPI EMI on CapSense:**
   - When Core 1 ran continuous SPI concurrently with `capsense.touch()` on Core 0, untouched `CapSensor` readings occasionally spiked from `470–550 µs` up to `1400–2700 µs` (past the `1500 µs` touch threshold). Any continuous-SPI design would need to gate `capsense.touch()` to the quiet gap between SPI bursts.

## Conclusion

- **Octacon v2 (SSD1309):** Stick with crisp 1-bit U8g2 (no continuous SPI, no drift, no CapSense EMI).
- **Future v3 hardware:** Switch to a native 4-bit (16-level) grayscale OLED controller such as **SSD1322** (256×64) or **SH1122 / SSD1327** to get flicker-free, drift-free stem-solid AA text in hardware.
