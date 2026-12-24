# Low-Level Design: Dual Bluetooth Headsets on Linux

**Status:** Proposed implementation design; no product source code exists yet
**Design baseline:** [High-Level Design](./dual-bluetooth-headset-hld.md)
**Code snapshot checked:** 2026-12-24
**Target:** Linux, BlueZ, PipeWire, WirePlumber, ALSA; two Bluetooth Classic headsets
**Primary behavior:** duplicate music to both A2DP outputs; use a user-selected headset for HFP call playback and microphone; restore music afterward

## 1. Scope and implementation boundary

The repository currently has no implementation, build system, or selected application language/UI toolkit. This LLD therefore defines module boundaries, state, API contracts, upstream integration points, and proposed source/header *module names*. File extensions and concrete UI/audio bindings remain implementation choices; no upstream project is to be forked or patched for the feature.

The code-level design is based on the latest upstream tags visible on the snapshot date. These are source-analysis baselines, not dependency locks or a claim that the versions have been validated together on target hardware.

| Upstream project | Tag and commit | Relevant implementation reviewed |
|---|---|---|
| BlueZ | `5.88`, `34b6f8e0e998728ce9e8e64e280d9d390c511804` | `src/device.c`; `doc/org.bluez.Device.rst`; `doc/org.bluez.ProfileManager.rst` |
| PipeWire | `1.6.12`, `d3069f761fe7d6e54980d55d59de22ce8cdf6bb4` | `src/modules/module-combine-stream.c`; `src/modules/module-protocol-pulse/modules/module-combine-sink.c`; `spa/plugins/bluez5/bluez5-device.c` |
| WirePlumber | `0.5.21`, `e1517228aba0b604bfdc410e4ae58a5faee1deba` | `src/scripts/device/autoswitch-bluetooth-profile.lua`; Bluetooth configuration docs and example |

## 2. Component design

### 2.1 Desktop UI — first-party module

**Responsibility:** display the two paired headset identities and connection/profile state; prompt for a call headset; show transition progress, cancellation, timeout, and failure. Do not select a headset implicitly when a user choice is required.

**Proposed files (language-neutral module names):**

- `src/ui/HeadsetChooser` — view and user interaction.
- `include/ui/HeadsetChooser` — view-model/event contract.

**Contract:**

- Input model: `HeadsetView[] { id, displayName, aclConnected, profile, availableForCall }`.
- UI events: `selectHeadset(DeviceId)`, `cancelSelection()`, `retry()`.
- Orchestrator events: `stateChanged`, `selectionRequested`, `operationFailed(errorCode, recoverable)`.
- Device IDs are opaque BlueZ object paths, not display names or hard-coded Bluetooth addresses.

### 2.2 Call provider bridge — first-party integration seam

**Responsibility:** adapt the selected softphone's call lifecycle and, where supported, its per-call audio-device routing API to the common call contract.

**Proposed files:**

- `src/integrations/CallProviderAdapter`
- `include/integrations/CallProviderAdapter`

**Contract:** emit `Incoming`, `Connecting`, `Active`, `Ended`, and `Failed` events with a call/session identifier; accept `routeCall(callId, playbackNode, captureNode)`. A provider that cannot expose call lifecycle or controllable routing cannot guarantee the HLD behavior. In that case, report the limitation rather than claiming the system route is selected.

**Open dependency:** select and validate the supported call application(s) before implementation. This API is an adapter seam, not an assumption that all Linux call applications expose the same controls.

### 2.3 Call/audio orchestrator — first-party module

**Responsibility:** serialize call, profile, routing, and restore operations. Coordinate confirmed device/profile/node changes; never treat an accepted request as a completed transition.

**Proposed files:**

- `src/core/CallOrchestrator`
- `include/core/CallOrchestrator`

**Internal API:**

```text
start()
snapshot() -> SystemSnapshot
onCallEvent(CallEvent)
selectCallHeadset(DeviceId)
cancelSelection()
retryTransition()
```

**Dependencies:** `DeviceMonitor`, `AudioBackend`, `CallProviderAdapter`, and UI event sink. All device/audio operations are asynchronous and return a request token; completions are correlated to a transition generation so stale callbacks cannot advance a newer transition.

**Safety conditions:**

- Enter `HFP_READY` only after the selected device reports the requested headset profile, its HFP playback and capture nodes are present/usable, and the call provider confirms the route.
- Enter `A2DP_BOTH` only after both expected A2DP sink nodes are present and the fan-out sink has live branches to each.
- A timeout, unplug, cancellation, or failed confirmation enters an explicit error/recovery path. Do not silently route a call to the other headset.

### 2.4 Bluetooth device monitor — BlueZ client; no BlueZ daemon patch

**Responsibility:** observe paired devices and ACL/service state; request connection where needed; identify devices using BlueZ object paths.

**Proposed files:**

- `src/platform/BlueZDeviceMonitor`
- `include/platform/BlueZDeviceMonitor`

**Upstream API used:** system D-Bus `org.bluez.Device1`. Observe `Connected`, `Paired`, `UUIDs`, `ServicesResolved`, and `PropertiesChanged`; use `Connect()` for device connection when required. BlueZ documents `Connect()` as attempting eligible auto-connectable profiles and returning success if at least one profile connected. Therefore, its success is **not** proof that both devices have A2DP nodes or that HFP is ready. `Disconnect()` terminates the ACL link and is not the routine profile-switch operation.

Use the BlueZ object path plus observed properties as device identity/state. The device `Connected` property represents device connectivity, not an application-level guarantee that the desired audio profile and PipeWire nodes are usable.

**State record:**

```text
DeviceSnapshot {
  id: DeviceId                 // BlueZ object path
  displayName: string
  paired: bool
  aclConnected: bool           // Device1.Connected
  servicesResolved: bool
  advertisedAudioRoles: set
  activeAudioProfile: Profile  // obtained from the audio stack, not inferred from ACL
  playbackNode: Optional<NodeId>
  captureNode: Optional<NodeId>
}
```

Do not register a new BlueZ Profile1 agent for ordinary headset audio. BlueZ and PipeWire/WirePlumber already own the headset profiles and audio transports.

### 2.5 Audio backend — PipeWire/PulseAudio-compatible control; no PipeWire patch

**Responsibility:** enumerate audio device/profile/node state, request a profile transition, create/destroy a logical fan-out sink, verify its two branches, and route the call stream to the selected HFP output/input.

**Proposed files:**

- `src/platform/PipeWireAudioBackend`
- `include/platform/PipeWireAudioBackend`

**Profile control:** use the installed PipeWire/WirePlumber control surface to request the selected device's headset profile and observe the resulting profile and node inventory. Do not use fixed sleeps. WirePlumber's BlueZ monitor creates PipeWire device/node objects; profile selection changes the available nodes asynchronously. Match devices by stable runtime properties (BlueZ device identity), not node enumeration order or a display label.

**A2DP fan-out:** use the PulseAudio-compatible `module-combine-sink` as the first implementation path because the HLD already uses it for the target-laptop feasibility test. Load it with exactly the two selected A2DP sink names; retain its module ID for unload/rebuild. The PipeWire Pulse module is a wrapper around `libpipewire-module-combine-stream`, translating its `sinks`/`slaves`, properties, and latency option into matching stream rules. Check the asynchronous load result and independently verify both fan-out branches. Recreate/revalidate the fan-out after profile changes, node removal, or reconnect.

PipeWire's native combine-stream implementation supports sink/source fan-out, match rules, per-branch streams, and optional latency compensation. Its latency-compensation option can compensate measured stream delay; it does **not** synchronize two independent Bluetooth clocks or promise sample-synchronous headset playback.

**Call routing:** call playback and microphone capture must target the selected HFP nodes only. Prefer the call provider's per-call route control. Do not change global defaults as a substitute if that would redirect unrelated applications. If a call provider offers no route API, that is an explicit product integration limitation.

### 2.6 WirePlumber policy — configuration only

WirePlumber 0.5.21's built-in `bluetooth.autoswitch-to-headset-profile` setting defaults to `true`: it switches a headset to HSP/HFP when an application starts capture and restores the previous profile when capture ends. That policy can race the user's selected headset and the orchestrator's restore sequence.

**Required minimal deployment override:** disable automatic capture-driven switching so call selection is owned by the orchestrator. Install a user/system drop-in such as `wireplumber.conf.d/90-dual-headsets.conf`:

```ini
wireplumber.settings = {
  bluetooth.autoswitch-to-headset-profile = false
}
```

Ensure the BlueZ monitor's role list includes `a2dp_sink` and `hfp_ag` for the laptop acting as HFP Audio Gateway. Preserve other roles required by the host rather than replacing the distribution's complete role list without review. Do not force-connect HFP on both headsets: the requirement is to retain both ACL links, and idle HFP signaling is device/stack-dependent.

**Upstream source/header changes:** none. No custom WirePlumber script is needed for the initial design; adding one would duplicate orchestrator policy.

### 2.7 BlueZ daemon — upstream unchanged

BlueZ `Device1` supports connection, profile connection, and property observation. The application uses `Device1` for ACL/device state. Audio profile/node state is confirmed through PipeWire/WirePlumber, not inferred from a successful `Connect()` response. Keep profile ownership in the existing BlueZ/PipeWire integration.

**Upstream source/header changes:** none. No changes proposed to BlueZ `src/device.c`, `profiles/audio/*`, or public D-Bus API.

### 2.8 Kernel, HCI/controller, and ALSA — upstream unchanged

The HLD specifies that kernel, controller firmware, RF hardware, and ALSA are feasibility/diagnostic layers, not feature implementation modules. No source/header changes are proposed. A target controller must be tested for two concurrent A2DP streams plus selected-headset SCO/eSCO/HFP traffic; software changes cannot guarantee this capability.

## 3. Orchestrator state machine

```text
DISCONNECTED
  -> CONNECTING_BOTH
  -> A2DP_PREPARING
  -> A2DP_BOTH
  -> CALL_SELECTION
  -> HFP_SWITCHING(device A or B)
  -> HFP_READY(device A or B)
  -> CALL_ACTIVE(device A or B)
  -> RESTORING_A2DP
  -> A2DP_PREPARING
  -> A2DP_BOTH
```

Any state may transition to `DEGRADED` on device loss or failed confirmation, or to `ERROR` after a bounded retry/timeout policy. `CALL_SELECTION` can return to the previous music state on cancellation. A selected-headset removal during switching/call must mute/stop the affected call route and require explicit retry or user selection; do not auto-select the other device.

| Transition | Required observed completion |
|---|---|
| `DISCONNECTED -> CONNECTING_BOTH` | Connect requests issued for paired devices; correlate each asynchronous result. |
| `CONNECTING_BOTH -> A2DP_PREPARING` | Both `Device1.Connected` values true; both A2DP output nodes observed. |
| `A2DP_PREPARING -> A2DP_BOTH` | Fan-out module load succeeded and both expected branches are live. |
| `A2DP_BOTH -> CALL_SELECTION` | Call provider reports call start; suspend/pause music according to product policy; request UI choice. |
| `CALL_SELECTION -> HFP_SWITCHING` | Valid user-selected connected device; profile request accepted. |
| `HFP_SWITCHING -> HFP_READY` | Selected HFP profile and output+input nodes observed; other headset remains ACL-connected; provider route confirmed. |
| `HFP_READY -> CALL_ACTIVE` | Call provider reports active call on selected route. |
| `CALL_ACTIVE -> RESTORING_A2DP` | Call provider reports end/failure; release its route. |
| `RESTORING_A2DP -> A2DP_PREPARING` | Request A2DP on both devices; observe A2DP nodes again. |
| `A2DP_PREPARING -> A2DP_BOTH` | Fan-out branches verified; resume music only if it was playing before the call. |

Use per-operation deadlines and event-driven completion. Do not use fixed sleeps as state confirmation.

## 4. API and state changes

### External APIs used; no upstream API additions

- **BlueZ D-Bus:** `org.bluez.Device1.Connect()` and read-only state/property changes for pairing, ACL connectivity, and service resolution.
- **PipeWire/PulseAudio compatibility:** enumerate sinks/cards/profiles, request module load/unload for combine sink, and observe node/route changes.
- **WirePlumber:** configuration owns the automatic profile-switch behavior; disable the competing capture-driven auto-switch.
- **Call application:** app-specific call events and call-specific route control, if exposed.

No public API changes are required in BlueZ, PipeWire, WirePlumber, kernel, or ALSA. The first-party API additions are the module interfaces described above.

### First-party state/API additions

- Add `SystemSnapshot`, `DeviceSnapshot`, `CallEvent`, `TransitionId`, `Profile`, `NodeId`, and typed error codes to the application model.
- Add `selectCallHeadset(DeviceId)` and explicit operation-state events to the UI/orchestrator contract.
- Add asynchronous audio operations for `requestProfile`, `createFanout`, `destroyFanout`, `routeCall`, and `observeNodes`; each returns/uses a transition ID.
- Treat the UI's selected `DeviceId` as the only call target until the call ends or the user explicitly changes it.
- Retain `musicWasPlaying` and prior app routing state for call-end restoration; do not resume playback if it had already been paused by the user.

## 5. Per-module source/header change inventory

This is a minimal, first-party implementation inventory. The paths are proposed module names because the repository has no established language or source layout yet. The single configuration drop-in is the only required non-code change. Do not edit upstream source or headers.

| Module | Proposed first-party source module | Proposed interface/header module | Change |
|---|---|---|---|
| Desktop UI | `src/ui/HeadsetChooser` | `include/ui/HeadsetChooser` | Show device state and prompt for explicit call target; emit selection/cancel/retry events. |
| Call integration | `src/integrations/CallProviderAdapter` | `include/integrations/CallProviderAdapter` | Normalize supported app call lifecycle and per-call playback/capture routing; app-specific implementation remains gated on selected softphone. |
| Orchestrator/state machine | `src/core/CallOrchestrator` | `include/core/CallOrchestrator` | Serialize state transitions, generation IDs, deadlines, failure paths, and restore policy. |
| BlueZ client | `src/platform/BlueZDeviceMonitor` | `include/platform/BlueZDeviceMonitor` | Observe `Device1` properties and connect requests; no daemon source/header changes. |
| PipeWire/audio controller | `src/platform/PipeWireAudioBackend` | `include/platform/PipeWireAudioBackend` | Profile/node observation, fan-out module lifecycle, branch verification, call stream routing. |
| WirePlumber policy | None | None | Add `wireplumber.conf.d/90-dual-headsets.conf` to disable competing profile autoswitch; preserve host-required roles. |
| BlueZ/PipeWire/WirePlumber upstream | None | None | Reuse pinned upstream behavior/APIs; do not fork or patch. |
| Kernel/HCI/firmware/ALSA | None | None | No software changes; validate concurrency on target hardware. |

## 6. Failure behavior and observability

- **One device fails to connect:** keep the working device visible, do not claim dual playback, and offer retry. Do not create a one-branch fan-out and report success.
- **Profile request fails or times out:** keep call routing unconfirmed, show explicit failure, and offer retry/cancel or a product-approved local microphone/speaker fallback. Never silently route to the other headset.
- **HFP nodes appear without a route confirmation:** remain in `HFP_SWITCHING`; do not enter `HFP_READY`.
- **Unselected headset drops its ACL link during a call:** report degraded standby state; keep the call on the selected headset if viable.
- **Selected headset drops during a call:** stop/mute the selected route, report loss, and ask the user to retry or choose another headset.
- **Call ends but A2DP restoration fails:** retain visible error and allow retry; do not claim music was restored.
- **Logs:** include transition ID, state, operation, result/error category, and elapsed time. Avoid logging Bluetooth addresses, call content, or other unnecessary personal data.

## 7. Validation and acceptance gates

No automated validation can run yet because there is no product implementation or test harness. Validate in stages on the intended distribution and hardware:

1. Confirm PipeWire is the active PulseAudio server and both target devices expose A2DP sink nodes simultaneously.
2. Load a temporary two-sink combine sink and verify audio reaches both; unload it and restore the previous default as described in the HLD.
3. While music is active, initiate HFP on each headset in turn; record profile-switch success, HFP playback/capture node readiness, dropouts, and whether both ACL links remain up.
4. With the chosen call provider, verify the chooser appears, the selected headset's microphone/output are used, and no unrelated stream is moved.
5. End/cancel calls and test successful restore, timeouts, one-device disconnect, selected-device disconnect, and reconnect.
6. Measure skew, radio coexistence, battery impact, and Wi-Fi behavior. The design does not promise synchronized A2DP playback.

Acceptance requires observed state at every transition, no false-success UI, explicit failures, and target-hardware confirmation of the controller concurrency risk.

## 8. Version mapping and change control

The upstream tags and full commit IDs in §1 are the source baseline for this design. Source references:

- BlueZ 5.88 [`src/device.c`](https://github.com/bluez/bluez/blob/34b6f8e0e998728ce9e8e64e280d9d390c511804/src/device.c), [`Device1 API`](https://github.com/bluez/bluez/blob/34b6f8e0e998728ce9e8e64e280d9d390c511804/doc/org.bluez.Device.rst), [`ProfileManager API`](https://github.com/bluez/bluez/blob/34b6f8e0e998728ce9e8e64e280d9d390c511804/doc/org.bluez.ProfileManager.rst).
- PipeWire 1.6.12 [`module-combine-stream.c`](https://github.com/PipeWire/pipewire/blob/d3069f761fe7d6e54980d55d59de22ce8cdf6bb4/src/modules/module-combine-stream.c), [`module-combine-sink.c`](https://github.com/PipeWire/pipewire/blob/d3069f761fe7d6e54980d55d59de22ce8cdf6bb4/src/modules/module-protocol-pulse/modules/module-combine-sink.c), [`bluez5-device.c`](https://github.com/PipeWire/pipewire/blob/d3069f761fe7d6e54980d55d59de22ce8cdf6bb4/spa/plugins/bluez5/bluez5-device.c).
- WirePlumber 0.5.21 [`autoswitch-bluetooth-profile.lua`](https://github.com/PipeWire/wireplumber/blob/e1517228aba0b604bfdc410e4ae58a5faee1deba/src/scripts/device/autoswitch-bluetooth-profile.lua), [`Bluetooth configuration`](https://github.com/PipeWire/wireplumber/blob/e1517228aba0b604bfdc410e4ae58a5faee1deba/docs/rst/daemon/configuration/bluetooth.rst), [`well-known settings`](https://github.com/PipeWire/wireplumber/blob/e1517228aba0b604bfdc410e4ae58a5faee1deba/docs/rst/daemon/configuration/settings.rst).

Before implementation or release, record the exact distribution package versions and configuration in the product's validation record. Re-check the upstream APIs and behavior if any dependency differs from these tags. This report describes a proposed baseline; it does not assert that the repository contains or builds this design.
