# CLX for TouchDesigner

Custom TouchDesigner operators for consuming a live **CLX** stream (deck state,
track metadata, and mixer control) that a Clockworks sender broadcasts over UDP.

Two operators are provided:

| Operator | Type | Name | Role |
|----------|------|------|------|
| **CLX**          | DAT  | `Clx`          | Listens on a UDP socket, decodes the CLX MessagePack packets, and exposes the latest per-deck state as a table. |
| **CLX Channels** | CHOP | `Clxchannels`  | Reads a CLX DAT and outputs the control + per-deck values as CHOP channels. |

The CHOP references a CLX DAT through its **CLX DAT** parameter, so drop a CLX
DAT in your network first, then point a CLX Channels CHOP at it.

## Install

Download the build for your platform from the Clockworks Hub (or the
[releases](https://github.com/medcelerate/CLX-TD/releases)) and copy the
plugins into your TouchDesigner plugins folder:

- **macOS:** `CLXDat.plugin` and `CLXChop.plugin` → `~/Library/Application Support/Derivative/TouchDesigner099/Plugins/` (or a project-local `Plugins/` folder).
- **Windows:** `CLXDat.dll` and `CLXChop.dll` → the same `Plugins/` location.

Then create a **CLX** DAT and a **CLX Channels** CHOP from the OP Create dialog.

## DAT parameters

- **IP** — address to bind/listen on (default `127.0.0.1`).
- **Port** — UDP port (default `3650`).
- **Multicast Listen** — join the CLX multicast group (`239.0.0.1`).
- **IP Filter** — only accept packets from this sender address (blank = any).
- **Reconnect** / **Reset** — restart or tear down the socket.

## Build from source

No package manager is required — [msgpack11](https://github.com/ar90n/msgpack11)
is vendored under `third_party/`, and the TouchDesigner C++ SDK headers are
under `include/`.

```sh
cmake -B build
cmake --build build --config Release
```

- **macOS** produces universal (`arm64` + `x86_64`) `CLXDat.plugin` /
  `CLXChop.plugin` bundles.
- **Windows** produces `CLXDat.dll` / `CLXChop.dll`.

Tagged builds are produced by CI (`.github/workflows/release.yml`) for both
platforms and published to the Clockworks downloads bucket.
