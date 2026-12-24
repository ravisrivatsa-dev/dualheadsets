# dualheadsets

An experiment for playing the same music through two Bluetooth headsets on Linux.

This repository implements a small C++/Qt6 desktop shell and integration seams for BlueZ,
PipeWire/PulseAudio, WirePlumber, and a call provider. It does not patch upstream projects.

## Requirements

- Linux Mint or Ubuntu 24.04
- Qt 6 (Core, DBus, Widgets)
- PipeWire with PulseAudio compatibility enabled
- BlueZ
- WirePlumber 0.5.x
- Two paired Bluetooth Classic headsets

## Build

```sh
cmake -S . -B build
cmake --build build -j2
```

Run:

```sh
./build/dualheadsets
```

## Test

```sh
ctest --test-dir build --output-on-failure
```

## WirePlumber configuration

Install the provided drop-in for the current user:

```sh
mkdir -p ~/.config/wireplumber/wireplumber.conf.d
cp wireplumber.conf.d/90-dual-headsets.conf \
  ~/.config/wireplumber/wireplumber.conf.d/
systemctl --user restart wireplumber.service
```

This disables capture-driven automatic HFP switching. The application owns headset-profile
and music-restore transitions.
