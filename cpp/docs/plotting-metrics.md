---
title: Plotting Metrics on C++
description: Plot SmartSpectra C++ output using the existing sample, sample timestamps, correct units and explicit quality and gap handling.
sidebarTitle: Plotting Metrics
---

# Plotting Metrics on C++

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Start with the [C++ full example](https://github.com/Presage-Security/SmartSpectra/blob/main/cpp/samples/full_example/README.md)
and its OpenCV plots. It demonstrates routing SDK metrics to a display while
capture continues. Configure the outputs your app needs using
[Configuring Metrics](metrics.md).

## Choose Outputs and Units

Keep rates and waveforms in separate charts. Request cardio metrics explicitly;
the default breathing bundle does not provide pulse rate or arterial-pressure
waveforms.

| Output | Field on the metrics payload | Axis label |
| --- | --- | --- |
| Pulse rate | `cardio().pulse_rate()` | Pulse rate (bpm) |
| Breathing rate | `breathing().rate()` | Breathing rate (breaths/min) |
| Arterial-pressure waveform | `cardio().arterial_pressure_trace()` | Relative waveform (unitless) |
| Chest breathing waveform | `breathing().upper_trace()` | Relative chest movement |
| Abdominal breathing waveform | `breathing().lower_trace()` | Relative abdominal movement |
| EDA proxy | `eda().trace()` | EDA proxy |

The arterial-pressure waveform is uncalibrated, not a blood-pressure reading in
mmHg. Breathing traces represent relative movement; EDA is a proxy, not a direct
skin-conductance reading. See [Data Types](../../docs/data-types.md) for field definitions.

## Read the SDK Output

Register `SetOnMetrics` before starting the SDK. Use the sample timestamps within
the payload, not the callback timestamp, to position individual points.

```cpp
sdk.SetOnMetrics([](const spectra::Metrics& metrics, int64_t) {
    const auto& chest_samples = metrics.breathing().upper_trace();
    const auto& pulse_samples = metrics.cardio().pulse_rate();
    // Copy/convert samples into synchronized app-owned display state.
});
```

Here `sdk` is your configured `SmartSpectra` instance and `spectra` is the namespace
alias used in [Configuring Metrics](metrics.md). Consume or copy callback data
before returning; do not retain references to the payload for later rendering.
Keep GUI work on the appropriate thread and synchronize shared state. Empty
series supply no new values; do not replace them with zero.

## Adapt the Existing Sample

The full example converts SDK series into display samples and updates its HUD
under a mutex. Its
[OpenCV plotter](https://github.com/Presage-Security/SmartSpectra/blob/main/cpp/samples/full_example/gui/opencv_trace_plotter.cpp)
merges overlapping timestamp ranges and retains up to 300 points. Keep samples
ordered, with each update ending at or after the previous update.

The plotter is sample code, not SDK API. It has no clear or reset method;
recreate it between runs. Add quality and gap handling before using its line
rendering for customer-facing charts.

The current rendering code also needs two corrections when adapting it: include
the plot area's horizontal offset in point coordinates, and handle a zero value
range when every plotted value is the same. Without these corrections, a trace
can be drawn outside its intended area or divide by zero for a flat signal.

## Render the Time Axis

The OpenCV plotter scales timestamps across the visible region and values across
the chart height. It is a relative waveform display. For a labeled time axis,
subtract an origin from each sample timestamp and convert microseconds to seconds:

```cpp
const double elapsed_seconds =
    static_cast<double>(sample.timestamp() - origin_us) / 1'000'000.0;
```

Use one origin and visible interval for synchronized charts. Preserve a deliberate
y-axis scale when comparing waveform amplitudes rather than independently
rescaling each window.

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
