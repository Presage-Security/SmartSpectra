---
title: Configuring Metrics on Android
description: Request pulse and breathing rates, HRV and EDA metrics from the SmartSpectra Android SDK, and read LiveData results.
sidebarTitle: Configuring Metrics
---

# Configuring Android Metrics

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

By default, Android measurements request the breathing metric set: chest
breathing, abdomen breathing, and breathing rate. Combine it with
`SmartSpectraConfig.cardioMetrics` when your app needs pulse rate,
arterial-pressure trace, and HRV.

## Metric Availability

The breathing bundle and the default request contain chest breathing, abdomen
breathing, and breathing rate. The five metrics marked **Unavailable** below are
not produced by the SDK: requesting any of them makes `start()` fail with
`SmartSpectraError.Code.CONFIGURATION_FAILED`, and the SDK log names the
rejected metrics. Remove them from `requestedMetrics`.

| Metric | Request value | Availability |
| --- | --- | --- |
| Body-mass index | `BMI` | Requested explicitly; in no bundle. See [Body-Mass Index](#body-mass-index) |
| Breathing amplitude | `BREATHING_AMPLITUDE` | Unavailable |
| Apnea detection | `APNEA` | Unavailable |
| Respiratory line length | `RESPIRATORY_LINE_LENGTH` | Unavailable |
| Breathing baseline | `BASELINE` | Unavailable |
| Inhale/exhale ratio | `INHALE_EXHALE_RATIO` | Unavailable |

### Metric Bundles

| Bundle | Members |
| --- | --- |
| `SmartSpectraConfig.breathingMetrics` (default) | `CHEST_BREATHING`, `ABDOMEN_BREATHING`, `BREATHING_RATE` |
| `SmartSpectraConfig.cardioMetrics` | `PULSE_RATE`, `ARTERIAL_PRESSURE_TRACE`, `HRV` |
| `SmartSpectraConfig.faceMetrics` | `FACE_LANDMARKS`, `BLINKING`, `TALKING`, `EXPRESSIONS` |
| `SmartSpectraConfig.micromotionMetrics` | `GLUTES_MICROMOTION`, `KNEES_MICROMOTION` |
| `SmartSpectraConfig.edaMetrics` | `EDA_TRACE` |

See [Data Types](../../docs/data-types.md#breathing) for field-level availability.

## Breathing and Pulse

### Request Metrics

Request the breathing and cardio bundles before calling `start()`:

```kotlin
import com.presagetech.smartspectra.proto.MetricTypesProto.MetricType
import com.presagetech.smartspectra.SmartSpectraConfig
import com.presagetech.smartspectra.SmartSpectraSdk

val sdk = SmartSpectraSdk.shared
sdk.config.requestedMetrics =
    SmartSpectraConfig.breathingMetrics + SmartSpectraConfig.cardioMetrics
```

### Read Metrics

Read the latest breathing and pulse samples from `SmartSpectraSdk.metrics`:

```kotlin
sdk.metrics.observe(viewLifecycleOwner) { metrics ->
    val breathingRate = metrics?.breathing?.rateList?.lastOrNull()?.value
    val chestTrace = metrics?.breathing?.upperTraceList?.lastOrNull()?.value
    val abdomenTrace = metrics?.breathing?.lowerTraceList?.lastOrNull()?.value
    val pulseRate = metrics?.cardio?.pulseRateList?.lastOrNull()?.value
}
```

Set `requestedMetrics = null` to return to the default breathing-only set
(chest breathing, abdomen breathing, and breathing rate).
`cardioMetrics` contains `PULSE_RATE`, `ARTERIAL_PRESSURE_TRACE`, and `HRV`.
Cardio fields are empty unless you request a cardio metric.

## Metric Update Patterns

For time-series charts, see [Plotting Metrics](plotting-metrics.md), including
timestamped buffers, quality indicators and gaps in the data.

`SmartSpectraSdk.metrics` publishes the latest SDK metrics payload. Each payload
contains the samples that became available since the previous metrics update; it
is not guaranteed to contain every requested field every time.

| Metric category | Examples | Expected cadence | Empty/null behavior |
| --- | --- | --- | --- |
| Peak/event-driven rate metrics | `breathing.rateList`, `cardio.pulseRateList`, `cardio.hrvList` | Updated when a new physiological event, cycle, or analysis window produces a value | Lists may be empty between valid updates during active capture |
| Frame-driven metrics | `face.expressionList`, `face.landmarksList`, `face.blinkingList`, `face.talkingList`, breathing trace lists | Updated near device frame cadence, with SDK callbacks rate-limited to about 30 Hz | Usually present more continuously when the metric is enabled and the input signal is valid |

For example, `metrics?.cardio?.pulseRateList?.lastOrNull()?.value` and
`metrics?.breathing?.rateList?.lastOrNull()?.value` may temporarily evaluate to
`null` between valid updates. This is expected and does not mean capture stopped
or the metric was disabled. By contrast, face expression samples are frame-driven,
so `metrics?.face?.expressionList?.lastOrNull()` can appear continuously while
face metrics are enabled and the face signal is valid.

Recommended UI handling:

- Keep the last valid rate sample in app state and update it only when the list
  contains a new sample.
- Show an initial loading or placeholder state until the first valid sample
  arrives.
- Do not overwrite a displayed pulse rate or breathing rate with `null` only
  because one metrics payload has no new sample.
- Clear retained values when a capture session starts, stops, or when your app
  intentionally changes the requested metric set.
- Prefer sample timestamps, and `stable` when present, to decide whether a
  retained value is fresh enough for your UI.

```kotlin
var lastPulseRate: Float? = null

sdk.metrics.observe(viewLifecycleOwner) { metrics ->
    val pulse = metrics
        ?.cardio
        ?.pulseRateList
        ?.lastOrNull { it.timestamp > 0 }
        ?.value

    if (pulse != null) {
        lastPulseRate = pulse
        pulseRateLabel.text = String.format(Locale.ROOT, "%.0f bpm", pulse)
    } else if (lastPulseRate == null) {
        pulseRateLabel.text = "-- bpm"
    }
}
```

## Per-Metric Status

`SmartSpectraSdk.metricStatuses` holds the latest `MetricStatus` of each
requested metric (`state`, `validation`, `progress`), and `metricStatusFlow`
delivers each batch of changes in order; a collector more than 512 batches
behind loses the oldest. `start()` and `reset()` empty the map;
after `stop()` each metric keeps its last status. Handle states and codes added
in later SDK versions with an `else` branch.

```kotlin
sdk.metricStatuses.observe(viewLifecycleOwner) { statuses ->
    val status = statuses[MetricType.PULSE_RATE] ?: return@observe
    when (status.state) {
        MetricState.NEEDS_ACTION -> showHint(status.validation.hint)
        else -> hideHint()
    }
}
```

See [Per-Metric Status](../../docs/per-metric-status.md) for the states,
validation codes, failure reasons and when a session ends by itself.

## Body-Mass Index

Request `MetricType.BMI` for one body-mass index estimate per session. It arrives
once on `metrics` as `metrics.bmi` (`value` in kg/m² to one decimal, and
`confidence` 0–100) before BMI's status becomes `DONE`; keep it from
`metricsFlow`, since later updates do not carry it. Show it as a whole number
with its confidence, for example "Estimated BMI: 27 (confidence 57/100)". An
estimate below 16, or 35 or above, fails instead. A session requesting only BMI,
or BMI next to metrics the plan denies, stops by itself once BMI is final.
`stop()` delivers an estimate still being computed; `reset()` discards it. Once
the session has stopped itself, `sendFrame` rejects frames with `INVALID_STATE`.

```kotlin
sdk.config.requestedMetrics = listOf(MetricType.BMI)

var bmi: MeasurementWithConfidence? = null
lifecycleScope.launch {
    sdk.metricsFlow.collect { metrics -> if (metrics.hasBmi()) bmi = metrics.bmi }
}
sdk.metricStatuses.observe(viewLifecycleOwner) { statuses ->
    val status = statuses[MetricType.BMI] ?: return@observe
    when (status.state) {
        MetricState.DONE -> bmi?.let {
            showBmi("Estimated BMI: %.0f (confidence %.0f/100)".format(it.value, it.confidence))
        }
        MetricState.FAILED -> showFailure(status.validation.code, status.validation.hint)
        MetricState.UNSUPPORTED -> hideBmi()
        else -> showProgress(status.state, status.progress)
    }
}
```

See [Per-Metric Status](../../docs/per-metric-status.md#bmi) for failure reasons
and timing.

## Advanced

Request additional metrics only when your app needs them:

```kotlin
sdk.config.requestedMetrics =
    SmartSpectraConfig.breathingMetrics + SmartSpectraConfig.cardioMetrics + listOf(
        MetricType.EDA_TRACE,
        MetricType.FACE_LANDMARKS,
        MetricType.BLINKING,
        MetricType.TALKING,
        MetricType.EXPRESSIONS,
    )
```

Read the advanced fields from the same metrics stream:

```kotlin
sdk.metrics.observe(viewLifecycleOwner) { metrics ->
    val pressureTrace = metrics?.cardio?.arterialPressureTraceList?.lastOrNull()?.value
    val hrvRmssd = metrics?.cardio?.hrvList?.lastOrNull()?.rmssd

    val edaTrace = metrics?.eda?.traceList?.lastOrNull()?.value

    val faceLandmarks = metrics?.face?.landmarksList?.lastOrNull()?.valueList
    val blinking = metrics?.face?.blinkingList?.lastOrNull()?.detected
    val talking = metrics?.face?.talkingList?.lastOrNull()?.detected
    val expression = metrics?.face?.expressionList?.lastOrNull()
}
```

### Advanced Payload Classes

Android uses the generated protobuf classes. Requested advanced metrics populate these fields:

```kotlin
Metrics {
    breathing: Breathing
    eda: Eda
    face: Face
    cardio: Cardio
}

Cardio {
    pulseRateList: List<MeasurementWithConfidence>
    arterialPressureTraceList: List<MeasurementWithConfidence>
    hrvList: List<Hrv>
}

Hrv {
    rmssd: Double
    meanNn: Double
    sdnn: Double
    baevsky: Double
    timestamp: Long
    confidence: Float
    stable: Boolean
}

Eda {
    traceList: List<Measurement>
}

Face {
    landmarksList: List<Landmarks>
    blinkingList: List<DetectionStatus>
    talkingList: List<DetectionStatus>
    expressionList: List<Expression>
}
```

EDA Proxy may take longer to produce its first sample than breathing or cardio outputs. See [Data Types](../../docs/data-types.md) for the complete protobuf schema.
