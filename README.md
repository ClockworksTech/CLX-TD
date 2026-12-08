# CLX for TouchDesigner

Custom TouchDesigner operators for consuming a live **CLX** stream (deck state,
track metadata, mixer control and track waveforms) that a Clockworks sender
broadcasts over UDP.

Three operators are provided:

| Operator | Type | Name | Role |
|----------|------|------|------|
| **CLX**          | DAT  | `Clx`          | Listens on a UDP socket, decodes the CLX MessagePack packets, and exposes the latest per-deck state as a table. |
| **CLX Channels** | CHOP | `Clxchannels`  | Reads a CLX DAT and outputs the control + per-deck values as CHOP channels. |
| **CLX Waveform** | TOP  | `Clxwaveform`  | Reads a CLX DAT and outputs the waveform of the track on one deck as a texture. |

The CHOP and TOP reference a CLX DAT through their **CLX DAT** parameter, so drop
a CLX DAT in your network first, then point the others at it.

## Install

Download the build for your platform from the Clockworks Hub (or the
[releases](https://github.com/medcelerate/CLX-TD/releases)) and copy the
plugins into your TouchDesigner plugins folder:

- **macOS:** `CLXDat.plugin`, `CLXChop.plugin` and `CLXTop.plugin` → `~/Library/Application Support/Derivative/TouchDesigner099/Plugins/` (or a project-local `Plugins/` folder).
- **Windows:** `CLXDat.dll`, `CLXChop.dll` and `CLXTop.dll` → the same `Plugins/` location.

Then create a **CLX** DAT, and a **CLX Channels** CHOP or **CLX Waveform** TOP,
from the OP Create dialog.

## DAT parameters

- **IP** — address to bind/listen on (default `127.0.0.1`).
- **Port** — UDP port (default `3650`).
- **Multicast Listen** — join the CLX multicast group (`239.0.0.1`).
- **IP Filter** — only accept packets from this sender address (blank = any).
- **Reconnect** / **Reset** — restart or tear down the socket.

## Channels (CLX Channels CHOP)

The CHOP outputs 47 named channels: the mixer controls, then the same eleven
fields for each of the four decks.

- `upfader_a`, `upfader_b`, `crossfader`
- `deck1_velocity`, `deck1_position`, `deck1_position2`, `deck1_normpos`,
  `deck1_bpm`, `deck1_length`, `deck1_eqlow`, `deck1_eqmid`, `deck1_eqhigh`,
  `deck1_number`, `deck1_beat`, and the same for `deck2_` to `deck4_`

Reference them by name, e.g. `op('clxchannels1')['deck1_normpos']`.

## Waveforms (CLX Waveform TOP)

Place one CLX Waveform TOP per deck. When a deck loads a track, the CLX DAT asks
that deck's sender for the waveform (senders push one when it's first made,
otherwise only on request),
retrying every 5 s up to five times, and the TOP updates when it arrives. The
DAT keeps the waveforms of loaded tracks in memory, so switching decks or
adding a TOP doesn't ask again.

Parameters:

- **CLX DAT** — the CLX DAT to read.
- **Deck** — 1 to 4.
- **Output** — *Image*: the waveform drawn on a transparent background, each
  column from its lowest to its highest peak, centred. *Peak Data*: a
  Width × 2 32-bit float texture for your own shaders: the bottom row holds
  (min, max, 0, 1) per column with peaks from -1 to 1, the top row the colour
  (r, g, b, 1).
- **Width** — columns across the whole track (up to 16384). A column takes the
  extremes of every waveform pixel it covers, so shrinking loses no peaks.
- **Height** — pixels, for *Image*.
- **Use Track Colours** — colour each column from the sender's colour table
  (frequency colours from the Viewer). Off, or for senders without one,
  **Colour** is used.
- **Request Waveform** — ask the sender again, e.g. after it was restarted.

The TOP shows the whole track. For a playhead or a scrolling view, use the
CLX Channels CHOP's normalised position (e.g. to drive a Crop or Transform TOP).
Its Info CHOP has `has_waveform`, `length` (waveform pixels), `duration`
(seconds) and `colored`.

## Example project

`example/clx_show.toe` (TouchDesigner 2025) is a working network: a CLX DAT,
CLX Channels CHOP, the track title and BPM, a full-track CLX Waveform TOP, and a
scrolling waveform drawn by a GLSL TOP from the waveform's *Peak Data* output.
The shader is `example/waveform_pixel.glsl`, which the `waveform_pixel` Text DAT
syncs from, so keep the two files together and edit the shader live.

The CLX DAT listens on `127.0.0.1`, for a sender on the same machine. For a
sender elsewhere on the network, set **IP** to `0.0.0.0` or this machine's
address, then pulse **Reconnect**. `uZoom` on the GLSL TOP's Vectors page sets
how much of the track is on screen (0.06 is 6%).

## Build from source

No package manager is required — [msgpack11](https://github.com/ar90n/msgpack11)
is vendored under `third_party/`, and the TouchDesigner C++ SDK headers are
under `include/`.

```sh
cmake -B build
cmake --build build --config Release
```

- **macOS** produces universal (`arm64` + `x86_64`) `CLXDat.plugin` /
  `CLXChop.plugin` / `CLXTop.plugin` bundles.
- **Windows** produces `CLXDat.dll` / `CLXChop.dll` / `CLXTop.dll`.

`ctest --test-dir build -C Release` runs the waveform protocol tests. Run
`build/clx_tests <file.rwf> <out.ppm>` to send a Clockworks cache waveform
through the same path and see it drawn.

Tagged builds are produced by CI (`.github/workflows/release.yml`) for both
platforms and published to the Clockworks downloads bucket.
