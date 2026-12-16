---
title: LLM Insights on Swift
description: Ask natural-language questions about a measurement and receive LLM Insights through the SmartSpectra Swift SDK, alongside the metrics stream.
sidebarTitle: LLM Insights
---

# Swift LLM Insights

Observe `sdk.insight` and call `sdk.requestInsight(_:)` on the main actor.
See the [LLM Insights overview](../../docs/llm-insights/index.md) for the common API
and the SmartSpectra SDK Privacy Policy for
[measurements and Insights (§4.2)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-2) and
[AI Insights (§7)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-7).

## Configure metrics

The breathing bundle includes breathing rate. The cardio bundle adds pulse
rate and heart rate variability (HRV). Set `requestedMetrics` to include both bundles
to measure all three.

```swift
sdk.config.requestedMetrics =
    SmartSpectraConfig.breathingMetrics + SmartSpectraConfig.cardioMetrics
```

`cardioMetrics` includes `.arterialPressureTrace`, which drives the on-screen
pulse waveform. When `requestedMetrics` is left unset the SDK measures breathing
only.

## Receive responses

`SmartSpectraSDK` is `@Observable` (`@MainActor`). The latest insight is exposed
as an observable property, updated on the main actor:

```swift
public internal(set) var insight: Insight?
```

Observe it like any other observable state — read it in a SwiftUI `body`, or
react to changes:

```swift
.onChange(of: sdk.insight) { _, insight in
    guard let insight else { return }
    switch insight.result {
    case .analysis(let text): // the LLM text
        show(text)
    case .error:              // insight.error holds the message
        show("The insights service is currently unavailable.")
    case .none:
        break
    }
}
```

The same property delivers **both** the auto-fired periodic vitals insights and
on-demand responses. Match `insight.requestID` against the value returned by
`requestInsight` to tell them apart (auto-fired vitals won't match a request you
made). Every insight is currently delivered with `type == .vitals`, so correlate
on `requestID`, not `type`.

## Request an insight

Call `requestInsight` on a running session (it throws otherwise). It returns the
request ID used to correlate the asynchronous response:

```swift
@discardableResult
public func requestInsight(_ text: String) throws -> Int32
```

```swift
do {
    pendingRequestId = try sdk.requestInsight("Summarize my current vital signs and flag anything unusual.")
} catch {
    // e.g. processing not active
}
```

## Reading the Insight

`Insight` is a generated SwiftProtobuf struct. There are **no** `hasAnalysis` /
`hasError` accessors — switch on the `result` oneof:

- `insight.result` → `.analysis(String)` on success, `.error(String)` on failure,
  or `nil`. (The convenience `insight.analysis` / `insight.error` properties
  return `""` for the case that isn't set.)
- `insight.requestID` (`Int32`, note the capital `ID`) correlates the reply.
- `insight.type` is currently always `.vitals` (the `.speech` and `.combined`
  cases are reserved and not emitted today).

Full field documentation is in
[Data Types → Insight](../../docs/data-types.md#insight).

Check [measurement quality](../../docs/measurement-quality.md) before asking
about a specific metric. A fixed delay cannot guarantee a reading. If a request
produces no insight, the `insight` property stays unchanged.

## See also

- [LLM Insights overview](../../docs/llm-insights/index.md)
- [Swift API reference](api-reference.md)
- [Data Types](../../docs/data-types.md)
