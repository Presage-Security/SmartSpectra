---
title: Plotting Metrics on Node.js
description: Plot SmartSpectra Node.js output using the existing sample, sample timestamps, correct units and explicit quality and gap handling.
sidebarTitle: Plotting Metrics
---

# Plotting Metrics on Node.js

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Start with the [Electron quickstart](https://github.com/Presage-Security/SmartSpectra/blob/main/nodejs/samples/electron-quickstart/README.md)
and its Chart.js plots. It displays breathing rate, chest movement, pulse rate
and the arterial-pressure waveform. Configure requested outputs using
[Configuring Metrics](metrics.md).

## Choose Outputs and Units

Keep rates and waveforms in separate charts. Request cardio metrics explicitly;
the default breathing bundle does not provide pulse rate or arterial-pressure
waveforms.

| Output | Field on the metrics payload | Axis label |
| --- | --- | --- |
| Pulse rate | `cardio.pulseRate` | Pulse rate (bpm) |
| Breathing rate | `breathing.rate` | Breathing rate (breaths/min) |
| Arterial-pressure waveform | `cardio.arterialPressureTrace` | Relative waveform (unitless) |
| Chest breathing waveform | `breathing.upperTrace` | Relative chest movement |
| Abdominal breathing waveform | `breathing.lowerTrace` | Relative abdominal movement |
| EDA proxy | `eda.trace` | EDA proxy |

The arterial-pressure waveform is uncalibrated, not a blood-pressure reading in
mmHg. Breathing traces represent relative movement; EDA is a proxy, not a direct
skin-conductance reading. See [Data Types](../../docs/data-types.md) for field definitions.

## Read the SDK Output

Decode each `metrics` event before reading its sample arrays:

```typescript
import { decodeMetrics } from '@smartspectra/node-sdk';

sdk.on('metrics', (buffer) => {
  // The decoder declaration does not provide a typed metrics object.
  const metrics = decodeMetrics(buffer) as any;
  // Without a loaded schema, decoding returns the original bytes.
  if (Buffer.isBuffer(metrics)) return;
  const chestSamples = metrics.breathing?.upperTrace ?? [];
  const pulseSamples = metrics.cardio?.pulseRate ?? [];
  // Route each series into its own chart buffer.
});
```

This shows the native Node.js event API, with `sdk` already configured. In
Electron, reuse the sample's renderer import and decoding setup instead of
importing the native module into the renderer. The sample catches decoding errors
around its metrics handler.

Regular metrics events carry updates, not a guaranteed complete history. Append
new samples to app-owned state; do not clear a series because an update omits it.

## Adapt the Existing Sample

Use [renderer.js](https://github.com/Presage-Security/SmartSpectra/blob/main/nodejs/samples/electron-quickstart/renderer.js)
with the sample's HTML, styles and main/preload integration.

The renderer routes decoded series into separate Chart.js buffers, converts
sample timestamps to seconds and updates numeric readouts. Reuse its timestamp
conversion and chart updates alongside the sample's decoding setup.

`clearCharts()` clears history and readouts, but not the time origin.
`startMeasurement()` resets `timeOriginUs` before the next run. Preserve both
steps when adapting its start/reset flow.

The sample appends all received points without capping history, checking stability
or breaking lines across gaps. Add those checks for your display, and replace
duplicate timestamps if updates overlap.

## Render the Time Axis

The sample uses one origin taken from the first available sample, shared across
its charts. This is elapsed time since that sample, not necessarily since the
user pressed Start. Its point conversion is:

```javascript
const point = {
  x: (tsToNumber(sample.timestamp) - timeOriginUs) / 1_000_000,
  y: sample.value,
};
```

Use sample timestamps rather than event arrival times. Ensure numeric timestamps
can be represented exactly before converting to `Number`; do not silently lose
precision when adapting the decoder. Label x in seconds and y in the output's
units. Keep a shared origin for aligned panels.

For custom input and file playback, output timestamps follow the times supplied
with the frames. They may be relative to the start of a recording. To display
calendar times, keep a mapping between frame time and wall-clock time.

## Show Quality, Gaps and Session Changes

Use `stable` and, where present, `confidence` alongside the value. Do not draw
unstable or non-finite samples as ordinary valid measurements. Hide them or
show them distinctly. Split line segments across unavailable periods; simply
removing points can cause a chart to connect across the gap.

| Situation | Display behavior |
| --- | --- |
| Empty update | Preserve history; do not add a zero. |
| Unstable sample or long interruption | Show an unavailable interval or a break in the line. |
| Old numeric value | Mark it stale or clear it after an app-defined time without a new sample. |
| New run or changed metric selection | Clear retained history and numeric values, and reset the time origin. |

Rate estimates arrive less often than waveform samples. Allow for that difference
when deciding how long to retain a numeric value or where to break a trace.
Clear retained points and values when starting another run.

## Related Guides and Samples

- [Configuring Metrics](metrics.md): request outputs and read their fields.
- [Camera Guidance](camera-guidance.md): preserve capture timing and prepare frames.
- [Data Types](../../docs/data-types.md): units and quality information.

## Getting Help

- Email: [support@presagetech.com](mailto:support@presagetech.com)
- [Submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues)
- [Docs and FAQ](https://smartspectra.presagetech.com)
- [Developer Admin Portal](https://physiology.presagetech.com/auth/login)
