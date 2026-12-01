# Addressable Zigbee Lighting Effects Protocol (AZLEP)

**Status:** Draft proposal, version 0.1  
**Scope:** A reusable application protocol for Zigbee lights that render addressable-LED animations locally.  
**Compatibility goal:** Standard ZCL lighting clusters remain the primary interface for on/off, brightness and colour. This extension adds optional effects without requiring continuous Zigbee traffic.

> This is a project proposal, not an assigned Zigbee Cluster Library standard. The cluster ID and wire details must be reviewed before a public interoperability release. Do not ship a production device using a provisional cluster/manufacturer code until collision and allocation questions are resolved.

## 1. Design principles

1. Preserve the standard ZCL On/Off, Level Control and Color Control clusters.
2. Run animation frames on the device; Zigbee sends only effect changes and parameters.
3. Make effect identifiers and parameter meanings independent of LED chipset, pixel count and MCU.
4. Let each device advertise exactly which effects it implements.
5. Keep the extension optional: a device without the extension remains an ordinary Zigbee light.
6. Keep effect selection separate from standard color/brightness control. Standard controls continue to work while an effect is active; a device may define how those controls affect its animation, but must document that behavior.

## 2. Endpoint and cluster model

The extension is a server cluster on the same endpoint as the standard light clusters.

| Cluster | Role |
|---|---|
| Basic (0x0000) | Standard device information |
| Identify (0x0003) | Standard identify |
| Groups (0x0004) | Optional |
| Scenes (0x0005) | Optional |
| On/Off (0x0006) | Standard power |
| Level Control (0x0008) | Standard brightness |
| Color Control (0x0300) | Standard colour |
| Addressable Lighting Effects | Proposed server cluster; provisional ID 0xFC00 |

The extension cluster ID is **provisional**. It is in the manufacturer-specific cluster range and is not an allocation or guarantee of global uniqueness. A final implementation must select a collision-safe cluster ID and decide whether manufacturer-specific ZCL frame headers are required.

## 3. Effect identifier registry (v1)

IDs are stable protocol identifiers; display names are presentation strings. Clients should map known IDs to the canonical names below and may display an unknown ID as `Effect <id>`.

| ID | Canonical name | Description |
|---:|---|---|
| 0x0000 | off | Stop animation and return to the standard static light output |
| 0x0001 | rainbow | Continuous hue spectrum |
| 0x0002 | fire | Animated fire-like palette |
| 0x0003 | color_wipe | Sequential colour fill |
| 0x0004 | chase | Moving colour segment |
| 0x0005 | theater_chase | Repeating spaced pixels |
| 0x0006 | breathing | Smooth periodic intensity modulation |
| 0x0007 | meteor | Moving trail with decay |
| 0x0008 | twinkle | Randomized sparkling pixels |

IDs 0x0000–0x00FF are reserved for the common registry. Vendor/project extensions should use a separately agreed range and must not redefine registered IDs.

## 4. Attributes (server)

All attributes are readable. Attributes marked reportable should be configured for reporting where supported.

| ID | Name | ZCL type | Access | Meaning |
|---:|---|---|---|---|
| 0x0000 | protocol_version | uint8 | Read | Major protocol version; v1 = 1 |
| 0x0001 | supported_effects | array<uint16> | Read | Supported effect IDs, including 0x0000 |
| 0x0002 | current_effect | uint16 | Read/report | Currently selected effect ID |
| 0x0003 | effect_speed | uint8 | Read/write/report | 0–100; 50 is nominal |
| 0x0004 | effect_intensity | uint8 | Read/write/report | 0–100; 100 is full intensity |

The array encoding for `supported_effects` must use the ZCL array element-type and count encoding. A client must tolerate an empty/missing list and should not infer support from the cluster's presence alone.

## 5. Commands (client to server)

| Command ID | Name | Payload | Meaning |
|---:|---|---|---|
| 0x00 | set_effect | effect_id:uint16, speed:uint8, intensity:uint8 | Select an advertised effect and set its parameters |

Rules:
- `effect_id` must be present in `supported_effects`; otherwise return an appropriate ZCL status (unsupported attribute/invalid value, to be finalized against the implementation).
- `effect_id = 0x0000` stops the animation and restores static output using the current standard light state.
- Speed and intensity are clamped to 0–100. The device reports the accepted values.
- A device should persist the selected effect only if it can restore it safely after reboot; persistence is implementation-defined.
- A device should acknowledge the command promptly and render asynchronously. It must not block Zigbee processing while animating.

## 6. Interaction with standard lighting commands

- On/Off Off stops visible output. The device may retain the selected effect ID for resumption, but must document and report its behavior consistently.
- On/Off On restores the current selected effect if it is non-zero; otherwise it restores the static light state.
- Level Control updates the global brightness applied to the effect.
- Color Control updates the static colour state. Effects that use a user colour may use the current Color Control value as their base colour.
- A client selecting effect 0x0000 returns to static colour/brightness control.
- Effect changes do not change the standard Color Control attributes unless the device explicitly documents that behavior.

## 7. Versioning and forward compatibility

- Version 1 clients must ignore unknown effect IDs.
- New optional attributes/commands may be added in later minor revisions without changing existing IDs or payload meanings.
- A change to existing field encoding or semantics requires a new major protocol version.
- Capability discovery is per endpoint and per device; do not assume every device with this cluster implements every registered effect.

## 8. Home Assistant / ZHA integration requirements

A generic ZHA implementation should:
1. Detect the extension cluster on a light endpoint.
2. Read `protocol_version` and `supported_effects`.
3. Expose the native light EFFECT feature only when at least one usable effect is advertised.
4. Map supported IDs to canonical display names and provide the list to the light entity.
5. Send `set_effect` when the user selects an effect.
6. Track `current_effect` from reports/reads and expose it as the light's current effect.
7. Keep this logic generic and cluster-driven; do not match a particular manufacturer/model string.

A ZHA quirk should only be needed where the device's endpoint/cluster declarations require correction or custom cluster registration. The protocol should not require a one-off quirk per firmware build.

## 9. Open decisions before implementation

- Final cluster ID and manufacturer-specific frame/manufacturer-code strategy.
- Exact ZCL data type support for the supported-effects array in the target ESP Zigbee SDK and zigpy.
- Error/status behavior for unsupported IDs and malformed parameters.
- Whether speed/intensity are attributes only or also included in set_effect (v1 currently includes both).
- Reporting intervals and minimum/maximum reporting configuration.
- Whether a later revision needs optional palette/colour parameters.

## 10. First implementation target

The first hardware implementation is the ESP32-C6 firmware in this repository, with FastLED rendering. The first test set should verify:
- Existing standard on/off, brightness and colour behavior remains intact.
- Supported effects can be discovered over Zigbee.
- Selecting an effect starts local animation without ongoing Zigbee traffic.
- Selecting effect 0x0000 restores the static light output.
- Power cycling and network rejoin do not leave the light in an undefined visual state.
