---
title: Plotting Metrics on Android
description: Plot SmartSpectra Android pulse, breathing and waveform samples using metricsFlow for traces, sample timestamps and stability indicators.
sidebarTitle: Plotting Metrics
---

# Plotting Android Metrics

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Use this guide to turn SDK samples into time-series charts in your Android app.
Start with the
[Android plotting sample](https://github.com/Presage-Security/SmartSpectra/blob/main/android/samples/demo-app/src/main/java/com/presagetech/smartspectra_example/ui/screening/ScreeningPlotView.kt),
which displays breathing, arterial-pressure and EDA proxy waveforms alongside
numeric rate values. Configure the outputs your app needs using
[Configuring Metrics](metrics.md), then adapt the sample's display.

## Choose Outputs and Units

Keep rates and waveforms in separate charts. A waveform shows changes over time;
its amplitude does not have the same units as a rate.

| Output | Android field | Axis label |
| --- | --- | --- |
| Pulse rate | `cardio.pulseRateList` | Pulse rate (bpm) |
| Breathing rate | `breathing.rateList` | Breathing rate (breaths/min) |
| Arterial-pressure waveform | `cardio.arterialPressureTraceList` | Relative arterial-pressure waveform (unitless) |
| Chest breathing waveform | `breathing.upperTraceList` | Relative chest movement |
| Abdominal breathing waveform | `breathing.lowerTraceList` | Relative abdominal movement |
| EDA proxy | `eda.traceList` | EDA proxy |

The arterial-pressure waveform is uncalibrated; do not label it in mmHg or
present it as a blood-pressure reading. Breathing traces represent relative
movement; the EDA proxy is not measured skin conductance. See
[Data Types](../../docs/data-types.md) for field definitions.

Android requests breathing metrics by default. Request cardio metrics for pulse
rate and arterial-pressure waveforms, and EDA metrics for the EDA proxy trace.

## Read the SDK Output

Collect `sdk.metricsFlow` for waveforms and rate trends. `sdk.metrics` is a
keep-latest LiveData suitable for numeric readouts; it can skip intermediate
updates when the main thread is busy. Keep the flow collector quick: it is
buffered, but a consumer that falls behind can still lose updates.

```kotlin
import androidx.lifecycle.Lifecycle
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.repeatOnLifecycle
import com.presagetech.smartspectra.SmartSpectraSdk
import kotlinx.coroutines.launch

val sdk = SmartSpectraSdk.shared

viewLifecycleOwner.lifecycleScope.launch {
    viewLifecycleOwner.repeatOnLifecycle(Lifecycle.State.STARTED) {
        sdk.metricsFlow.collect { metrics ->
            val chestSamples = metrics.breathing.upperTraceList
            val pulseSamples = metrics.cardio.pulseRateList
            // Merge into display buffers; redraw separately.
        }
    }
}
```

Each update can omit fields. An empty list means there are no samples for that
series in this update; it does not mean the measurement is zero. Preserve the
existing chart and retain the last valid numeric value with its sample time.
Rate estimates may arrive less often than camera frames.

## Adapt the Existing Sample

`ScreeningPlotView` keeps separate waveform buffers, merges overlapping samples
by timestamp, and redraws charts after applying updates. Reuse its merging and
chart code, replacing its LiveData observer with the flow collector above. The
collector is active while the view is started; it does not recover samples from
periods when the view was stopped.

The sample retains up to 400 samples per waveform. Its `mergeData()` helper
expects timestamp-ordered samples and replaces overlapping ranges. Adjust the
history limit to suit your display.

The sample clears its display when the view's lifecycle reaches `onStop`, not
when an SDK measurement stops. If the view remains visible, call its
`clearDisplayedVitals()` helper when starting a new measurement, as described in
[Migration Guide](migration-guide.md). Also change the sample's breathing
rate label from “bpm” to “breaths/min”.

For a rate trend instead of a numeric readout, apply the same buffering pattern
to `pulseRateList` or `breathing.rateList`. Keep the rate trend separate from the
waveform so each can have its own units and scale.

## Render the Time Axis

The sample's
[`ChartEntryExtensions.kt`](https://github.com/Presage-Security/SmartSpectra/blob/main/android/samples/demo-app/src/main/java/com/presagetech/smartspectra_example/util/ChartEntryExtensions.kt)
converts sample timestamps into seconds relative to the first visible sample.
Reuse that conversion when adapting its charts. Use each sample's timestamp,
in microseconds, rather than callback arrival time or the point's index:

```kotlin
val elapsedSeconds = (timestampUs - originUs) / 1_000_000.0
```

Subtract the integer timestamps before converting to a chart's floating-point
coordinate. The sample gives each series its own origin at the
first visible sample. If panels must align, adapt the conversion to use a shared
origin. Label a window-relative axis “Time in window (s)”; use “Elapsed time (s)”
when retaining a fixed origin for the run. Label the y axis with the output's
units. The sample hides its axes, so enable labels if your users need to read
values from the chart.

Custom input uses the timeline supplied with its frames. Do not assume those
timestamps are wall-clock dates. If your app needs a calendar-time display,
retain a known mapping between capture time and wall-clock time separately.

## Show Quality, Gaps and Session Changes

Use `stable` and, where available, `confidence` alongside the value. The sample's
basic chart conversion does not filter unstable samples, and its numeric rate
assignments read the latest value without checking stability. Add the quality
presentation your app needs: hide unavailable values or distinguish unstable
values with a clear legend.

| Situation | Display behavior |
| --- | --- |
| Empty update | Preserve history; do not invent a zero. |
| Unstable or non-finite sample | Break the line or mark it unavailable. |
| Long interval without samples | Show a gap; do not imply continuous measurement by connecting the endpoints. |
| Latest rate is old | Mark the numeric value stale or clear it after an app-defined time without a new sample. |
| New run or changed metric selection | Clear buffers, reset the time origin and clear retained numeric values. |

Rate estimates arrive less often than waveform samples; allow for that when
deciding how long a value remains current. Break the line across invalid samples
and long interruptions. Split the line into segments if your
chart library would otherwise connect them.

Clear buffers and numeric values on `start()` or when `processingStatus` becomes
`STARTING`, including when reusing the same screen. Reset any shared time origin
at the same time. See the migration guide for the session-clearing pattern.

## Related Guides and Samples

- [Configuring Metrics](metrics.md): request bundles and understand update patterns.
- [Camera Guidance](camera-guidance.md): prepare camera frames and preserve capture timing.
- [Android Plotting Sample](https://github.com/Presage-Security/SmartSpectra/blob/main/android/samples/demo-app/src/main/java/com/presagetech/smartspectra_example/ui/screening/ScreeningPlotView.kt): a concrete chart implementation. Its styling and sample-count limit are app choices.
- [Data Types](../../docs/data-types.md): sample fields, units and quality information.

## Getting Help

- Email: [support@presagetech.com](mailto:support@presagetech.com)
- [Submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues)
- [Docs and FAQ](https://smartspectra.presagetech.com)
- [Developer Admin Portal](https://physiology.presagetech.com/auth/login)
