---
title: Plotting Metrics on Swift
description: Plot SmartSpectra Swift output using the existing sample, sample timestamps, correct units and explicit quality and gap handling.
sidebarTitle: Plotting Metrics
---

# Plotting Metrics on Swift

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Start with the [Swift plotting sample](https://github.com/Presage-Security/SmartSpectra/blob/main/swift/samples/demo-app/UI/Screening/ContinuousVitalsPlotView.swift).
It reads the SDK's observable metrics and displays breathing, cardio and EDA
proxy waveforms with SwiftUI. Configure your requested outputs first using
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

Read `SmartSpectraSDK.shared.metrics` in SwiftUI and respond to changes as the
sample does with `.onChange(of: sdk.metrics)`. Outside SwiftUI, use
`withObservationTracking` and re-arm observation after each change; see
[Headless Mode](headless-mode.md).

```swift
// Inside the sample's metrics-change handler:
guard let metrics else { return }
let chestSamples = metrics.breathing.upperTrace
let pulseSamples = metrics.cardio.pulseRate
// Merge each series into its own display state.
```

Use all samples for a waveform or trend and the latest valid sample for a numeric
readout. An absent or empty series supplies no new points; it does not mean zero.
Keep each retained value with its sample time so the app can show how old it is.

## Adapt the Existing Sample

[ContinuousVitalsPlotView](https://github.com/Presage-Security/SmartSpectra/blob/main/swift/samples/demo-app/UI/Screening/ContinuousVitalsPlotView.swift)
observes metrics, merges timestamped arrays and draws them with `TraceLineView`.
Reuse it with its supporting files. `appendProtoArray` is a public SDK array
extension; the view and drawing helpers belong to the sample app.

Each waveform retains 400 samples. Adjust that limit for your display. The
sample clears state as the view appears or disappears; also clear it between
runs if the view stays on screen.

The sample reads the latest rates without a stability check, and
[`TraceLineView`](https://github.com/Presage-Security/SmartSpectra/blob/main/swift/samples/demo-app/UI/Screening/TraceLineView.swift)
connects points without checking quality or gaps. Adapt those behaviors using
`stable` and `confidence`. Change the sample's breathing-rate label from “bpm”
to “breaths/min”; pulse rate remains in bpm.

## Render the Time Axis

`TraceLineView` maps each visible series' timestamp range to its width and value
range to its height. This is a relative waveform display: independently scaled
panels do not establish a common amplitude or time scale.

For labeled time axes, convert microseconds to seconds after subtracting a
shared origin:

```swift
let elapsedSeconds = Double(timestampUs - originUs) / 1_000_000.0
```

Use the same origin and visible interval for synchronized panels. Label the y
axis with the output's units. Keep an explicit scale if users must compare
amplitudes across windows.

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
