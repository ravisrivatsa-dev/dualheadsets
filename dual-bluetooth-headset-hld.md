# High-Level Design: Dual Bluetooth Headsets on Linux

**Status:** High-level design  
**Scope:** Two Bluetooth headsets connected to one Linux laptop  
**Primary behavior:** Shared A2DP playback; user-selected HFP headset during calls  
**Assumed stack:** BlueZ, PipeWire, WirePlumber, ALSA, Linux Bluetooth subsystem

## 1. Purpose

This document describes a Linux laptop design in which two Bluetooth headsets remain connected at the Bluetooth ACL level, both receive music over A2DP, and a user selects which headset handles call audio over HFP. The non-selected headset remains connected without carrying call audio. After the call, A2DP playback resumes on both headsets.

The design is a target architecture, not a guarantee that every laptop controller or headset supports the required concurrent links. Validate behavior on the target hardware and headset models before productizing it.

## 2. Scope and assumptions

- The laptop is the Bluetooth Central and acts as the HFP Audio Gateway (AG).
- Both headsets support the required Bluetooth Classic A2DP Sink and HFP Hands-Free roles.
- Both headsets can be paired and maintain ACL connections concurrently.
- Music is duplicated as two independent A2DP streams; synchronized playback is not assumed.
- During a call, the selected headset provides call playback and microphone capture.
- The other headset remains ACL-connected. Keeping its HFP signaling profile connected while idle is headset- and stack-dependent.
- Call applications expose suitable call lifecycle and audio-routing integration, or a desktop-level integration is added.

## 3. Requirements

### Functional

1. Connect and retain ACL links to two paired headsets.
2. Route the same music stream to both headsets using A2DP.
3. On call start, prompt the user to select a headset.
4. Route call playback and microphone capture through the selected headset using HFP.
5. Keep the unselected headset connected but out of the call audio path.
6. On call end, restore A2DP playback to both headsets.
7. Report and recover from profile transition failures, device disconnections, and user cancellation.

### Non-functional

- Avoid silently routing call audio to the wrong headset.
- Make connection and profile state visible to users and debuggable by support.
- Handle asynchronous profile and audio-node transitions with bounded timeouts.
- Measure audio skew, radio coexistence, and power use on target hardware.

## 4. Architecture

```text
+------------------------------------------------------------------+
| Applications                                                     |
| Music player / browser                 Softphone / call app       |
|           | music stream                       | call events      |
+-----------+------------------------------------+-----------------+
            |                                    |
+-----------v------------------------------------v-----------------+
| Desktop UX and routing policy                                    |
| Headset chooser | Device state | Call policy | Error handling    |
+-------------------------------+----------------------------------+
                                |
+-------------------------------v----------------------------------+
| User-space audio and Bluetooth services                          |
| PipeWire: virtual fan-out sink, per-device A2DP and HFP nodes     |
| WirePlumber: routing/profile policy; restore routes after calls  |
| BlueZ: pairing, ACL links, A2DP/HFP signaling and profile control |
+-------------------------------+----------------------------------+
                                |
+-------------------------------v----------------------------------+
| Linux kernel and platform                                         |
| ALSA | Bluetooth sockets/HCI/mgmt | BT driver | USB/UART/PCIe     |
| Bluetooth controller firmware | RF/antenna | CPU/audio hardware  |
+-------------------------------+----------------------------------+
                                | Bluetooth Classic radio
                  +-------------+-------------+
                  |                           |
        +---------v---------+       +---------v---------+
        | Headset A         |       | Headset B         |
        | A2DP + HFP        |       | A2DP + HFP        |
        +-------------------+       +-------------------+
```

### Component responsibilities

| Layer/module | Responsibility and expected changes |
|---|---|
| Music and call applications | Music uses the selected logical music output. The call application exposes call start/end events and a controllable audio-device route. Confirm whether each supported call application allows system-level call routing. |
| Desktop UI | Shows both headset states, prompts for the call headset, and reports unavailable devices, transition progress, timeout, cancellation, and fallback. May remember a preferred headset if product policy permits. |
| Call/audio orchestrator | Coordinates call events, the user choice, profile changes, stream suspension, call playback/capture routing, and post-call restoration. Serializes transitions and handles device removal during a transition. |
| PipeWire | Provides a logical music sink that fans out to both A2DP device sinks. Routes call playback and capture to the selected headset's HFP nodes. Manages independent device clocks, buffering, and rate conversion. |
| WirePlumber | Applies route and profile policy. Prevents automatic default-device selection from overriding the selected call headset and restores the intended music route after the call. |
| BlueZ | Pairs devices, maintains ACL connections, and manages A2DP and HFP profile connections. Must be validated with the distribution's BlueZ version and target headsets. |
| Linux Bluetooth kernel/HCI driver | Supplies Bluetooth sockets, HCI and management interfaces, and controller transport. Normally unchanged if existing hardware supports the concurrency and SCO/eSCO operation. Add diagnostics if needed. |
| Controller firmware and RF hardware | Schedules two A2DP links and, during calls, an HFP SCO/eSCO link. Confirm radio coexistence, throughput, range, and firmware support experimentally. |
| ALSA and local audio hardware | Usually unchanged for Bluetooth-only playback/calls. Relevant if policy needs to route to the built-in speakers or microphone as a fallback. |

## 5. Main flows

### 5.1 Connect and prepare

1. Pair both headsets and connect them through the desktop Bluetooth settings.
2. Confirm both have ACL connections and expose usable A2DP output nodes.
3. Select A2DP for both devices where profile selection is user-controlled.
4. Expose a logical music output that fans the same source stream out to both per-device A2DP sinks.

### 5.2 Music playback

The application sends music to the logical fan-out sink. PipeWire duplicates the stream to the two individual A2DP sinks. Each headset receives an independent Bluetooth stream and maintains its own buffering and clock.

```text
Music application
       |
       v
Logical dual-headset sink
       |                         |
       v                         v
PipeWire A2DP sink A      PipeWire A2DP sink B
       |                         |
       v                         v
Headset A                  Headset B
```

### 5.3 Call start and selection

1. The call application signals an incoming or outgoing call.
2. The orchestrator pauses or suspends A2DP playback and prompts the user to select Headset A or B.
3. The orchestrator asks the audio/profile services to establish or select HFP for the chosen headset.
4. It waits for the selected headset's HFP playback and microphone nodes to become usable.
5. Call playback and capture are routed to that headset. The other headset remains ACL-connected and carries no call audio.
6. On failure or timeout, show an explicit error and offer a retry or supported fallback; never report the switch as successful until the route is confirmed.

### 5.4 Call end and restore

1. The call application signals call end.
2. The orchestrator releases or idles the selected call audio path as appropriate.
3. It restores A2DP for both headsets and the logical fan-out sink.
4. It resumes music if it was playing before the call and remains available.

## 6. State model and transition policy

```text
DISCONNECTED
   | connect both
   v
CONNECTED_BOTH
   | music starts
   v
A2DP_BOTH
   | call starts
   v
CALL_DEVICE_SELECTION
   | select A or B; establish/confirm HFP
   +------------------------------+
   v                              v
HFP_CALL_A                    HFP_CALL_B
   | call ends                    | call ends
   +---------------+--------------+
                   v
               A2DP_BOTH
```

Transitions are asynchronous. The orchestrator should wait for confirmed BlueZ, PipeWire, and route state, enforce a timeout, and handle cancellation or headset removal. It should not rely on fixed sleeps or assume that a requested profile switch has completed.

## 7. Minimal prototype on a working laptop

Before implementing the full call experience, validate simultaneous A2DP fan-out on the target distribution:

1. Connect both headsets and set each to A2DP in the desktop audio settings.
2. Confirm both Bluetooth output sinks appear in `pactl list short sinks`; verify `pactl info` reports PipeWire as the PulseAudio server.
3. Create a temporary combined sink using `module-combine-sink`, naming the two actual Bluetooth sink names:

   ```sh
   pactl load-module module-combine-sink \
     sink_name=dual_bt \
     slaves=bluez_output.HEADSET_A,bluez_output.HEADSET_B
   pactl set-default-sink dual_bt
   ```

4. Start music, or move an existing stream to `dual_bt` using its sink-input ID from `pactl list short sink-inputs`.
5. Verify sound from both headsets. Remove the test module with `pactl unload-module <module_id>` and restore the previous default sink afterward.

This is a feasibility test, not the final policy implementation. It does not validate HFP transitions, call application integration, or synchronized playback. `module-combine-sink` availability and behavior vary by distribution and PipeWire configuration.

## 8. Open questions and risks

**Grade definitions:** High = may invalidate a core requirement or block release; Medium = material UX, interoperability, or performance risk; Low = manageable implementation detail.

| Grade | Open question / risk | Impact and mitigation |
|---|---|---|
| **High** | Controller/firmware concurrency: can this exact laptop run two A2DP streams plus HFP SCO/eSCO? | Hardware, controller firmware, RF conditions, and Wi-Fi coexistence vary. Validate on the target laptop under load before committing to the design. |
| **High** | Dual-headset synchronization and audio skew | Independent A2DP links have separate buffering and clock drift. Headsets may sound delayed relative to each other. Define acceptable skew; synchronized playback is not guaranteed by this design. |
| **High** | Headset and stack interoperability | Confirm A2DP Sink/HFP Hands-Free roles, codecs, firmware, BlueZ, and PipeWire behavior on representative models. |
| **High** | Call application integration | Some softphones expose call events and routing; browser or other call paths may not. Define supported applications and whether the app or system owns call routing and the selection prompt. |
| **Medium** | Non-selected headset's standby state | Headsets differ in whether HFP signaling can remain connected alongside A2DP or survive transitions. Guarantee ACL connectivity first; stronger standby behavior requires device testing. |
| **Medium** | Music behavior during calls | Decide whether to pause, suspend, or duck music, and whether playback resumes automatically after the call. |
| **Medium** | Microphone selection and fallback | HFP normally uses the selected headset microphone and may have different bandwidth/quality. Define fallback if the selected microphone or device disconnects. |
| **Medium** | Transition latency and errors | Profile changes and device-node creation are asynchronous and can fail or take seconds. Provide progress, timeout, retry, cancellation, and explicit failure UI. |
| **Medium** | Battery and radio coexistence | Two active A2DP streams increase radio activity and may affect battery life, Wi-Fi throughput, and range. Measure on target hardware. |
| **Low** | Remembered headset preference | Decide whether to remember the last call headset or prompt on every call; keep the behavior visible and configurable if needed. |

## 9. Recommended validation gates

1. **A2DP fan-out feasibility:** Confirm both devices expose A2DP sinks simultaneously and test the temporary combined sink on the target distribution and laptop.
2. **Hardware concurrency:** Test music on both headsets while initiating HFP on each headset in turn; record dropouts, disconnects, and effects on Wi-Fi.
3. **Interoperability:** Repeat with representative headset models and firmware versions, including reconnection and one-device-disconnect scenarios.
4. **Call integration:** Verify the call prompt, selected microphone/output, explicit transition errors, and restoration of music after the call.
5. **User acceptance:** Measure perceived inter-headset delay and agree whether best-effort unsynchronized playback meets the product need.

## 10. Design conclusion

The main software work belongs in desktop routing policy and PipeWire/WirePlumber configuration; BlueZ and kernel changes are not assumed. The most important feasibility gate is the target controller's ability to sustain the required concurrent Bluetooth traffic. The most visible product limitation is that two separate A2DP streams will not be sample-synchronized.
