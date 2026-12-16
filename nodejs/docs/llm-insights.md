---
title: LLM Insights on Node.js
description: Ask natural-language questions about a measurement and receive LLM Insights through the SmartSpectra Node.js SDK, alongside the metrics stream.
sidebarTitle: LLM Insights
---

# Node.js LLM Insights

Use the `insight` event and `requestInsight` in Node.js or Electron.
See the [LLM Insights overview](../../docs/llm-insights/index.md) for the common API
and the SmartSpectra SDK Privacy Policy for
[measurements and Insights (§4.2)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-2) and
[AI Insights (§7)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-7).

The main process (`@smartspectra/node-sdk`) returns the request ID directly.
The Electron renderer (`@smartspectra/node-sdk/renderer`) returns a promise.

## Configure metrics

The breathing bundle includes breathing rate. The cardio bundle adds pulse
rate and heart rate variability (HRV). Set `requestedMetrics` to include both bundles
to measure all three.

```js
import { SmartSpectraSDK, breathingMetrics, cardioMetrics } from '@smartspectra/node-sdk';

const sdk = new SmartSpectraSDK({
  apiKey: 'YOUR_KEY',
  requestedMetrics: [...breathingMetrics, ...cardioMetrics],
});
```

`cardioMetrics` includes `ARTERIAL_PRESSURE_TRACE`, which drives the pulse
waveform. Omitting `requestedMetrics` measures breathing only.

## Request an insight

Call `requestInsight` during a running session. Save the request ID to match
the asynchronous response.

```js
// main process:      requestInsight(text: string): number
// renderer process:  requestInsight(text: string): Promise<number>
const requestId = sdk.requestInsight('Summarize my current vital signs and flag anything unusual.'); // await in the renderer
```

## Receive responses

Register a single `'insight'` callback. It receives **both** the auto-fired
periodic vitals insights and on-demand responses:

```js
sdk.on('insight', (buf, requestId) => {
  // buf is a serialized `presage.smartspectra.Insight` protobuf.
  // The Node SDK does not ship a decoder — decode it with your own protobuf
  // type built from the Insight schema (see Data Types below).
  const insight = Insight.decode(buf); // e.g. a protobufjs-generated type you supply
  const text = insight.analysis || insight.error;
});
```

- `buf` is the serialized `Insight` message — a `Buffer` in the main process, a
  `Uint8Array` in the renderer.
- `requestId` is also passed as a plain number, so you can route responses
  without decoding.
- `on('insight', …)` registers a single callback (a second call replaces it).

## Reading the Insight

Decode `buf` using the [Insight schema](../../docs/data-types.md#insight), then
read the fields. With a protobufjs type the fields are camelCase — `analysis`
and `error` are a `result` oneof (exactly one is set), with `requestId`,
`processedAt`, and `type` alongside. Every insight is currently delivered with
`type` == `INSIGHT_TYPE_VITALS`, so correlate on-demand replies via `requestId`,
not `type`.

Check [measurement quality](../../docs/measurement-quality.md) before asking
about a specific metric. A fixed delay cannot guarantee a reading. If a request
produces no insight, the SDK emits no `insight` event.

## See also

- [LLM Insights overview](../../docs/llm-insights/index.md)
- [Node.js API reference](api-reference.md)
- [Data Types](../../docs/data-types.md)
