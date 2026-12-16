---
title: LLM Insights on Android
description: Ask natural-language questions about a measurement and receive LLM Insights through the SmartSpectra Android SDK, alongside the metrics stream.
sidebarTitle: LLM Insights
---

# Android LLM Insights

Use `SmartSpectraSdk.shared` to observe `insight` and call `requestInsight`.
See the [LLM Insights overview](../../docs/llm-insights/index.md) for the common API
and the SmartSpectra SDK Privacy Policy for
[measurements and Insights (§4.2)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-2) and
[AI Insights (§7)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-7).

## Configure metrics

The breathing bundle includes breathing rate. The cardio bundle adds pulse
rate and heart rate variability (HRV). Set `requestedMetrics` to include both bundles
to measure all three.

```kotlin
sdk.config.requestedMetrics = buildList {
    addAll(SmartSpectraConfig.breathingMetrics)
    addAll(SmartSpectraConfig.cardioMetrics)
}
```

`cardioMetrics` includes `MetricType.ARTERIAL_PRESSURE_TRACE`, which drives the
on-screen pulse waveform. When `requestedMetrics` is unset the SDK measures
breathing only.

## Receive responses

Insights are delivered through a `LiveData`, observed on the **main thread**. It
carries **both** the auto-fired periodic vitals insights and on-demand
responses:

```kotlin
public val insight: LiveData<Insight?>
```

```kotlin
sdk.insight.observe(viewLifecycleOwner) { insight ->
    if (insight == null) return@observe
    if (insight.requestId != pendingRequestId) return@observe // correlate the reply
    val text = when {
        insight.hasAnalysis() -> insight.analysis
        else -> getString(R.string.insights_chat_error)
    }
    showMessage(text)
}
```

Match `insight.requestId` against the value returned by `requestInsight` to tell
on-demand replies apart from auto-fired vitals (which won't match a request you
made). Every insight is currently delivered with `type` == `INSIGHT_TYPE_VITALS`,
so correlate on `requestId`, not `type`.

## Request an insight

Call `requestInsight` on a running session. It returns the request ID used to
correlate the asynchronous response:

```kotlin
public fun requestInsight(text: String): Int
```

```kotlin
pendingRequestId = runCatching { sdk.requestInsight("Summarize my current vital signs and flag anything unusual.") }
    .onFailure { /* dispatch failed */ }
    .getOrNull()
```

## Reading the Insight

`Insight` is the generated proto type
(`com.presagetech.smartspectra.proto.InsightsProto.Insight`). Branch on
`insight.hasAnalysis()` / `insight.hasError()` (exactly one is set), read the
text with `insight.analysis` / `insight.error`, and correlate with
`insight.requestId`. (Every insight is currently typed `INSIGHT_TYPE_VITALS`, so
use `requestId`, not `type`, to distinguish replies.) Full field documentation is
in [Data Types → Insight](../../docs/data-types.md#insight).

Check [measurement quality](../../docs/measurement-quality.md) before asking
about a specific metric. A fixed delay cannot guarantee a reading. If a request
produces no insight, `insight` receives no update.

## See also

- [LLM Insights overview](../../docs/llm-insights/index.md)
- [Android API reference](api-reference.md)
- [Data Types](../../docs/data-types.md)
