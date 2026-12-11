---
title: Configuring Metrics on Node.js
description: Request pulse and breathing rates, HRV and EDA metrics from the SmartSpectra Node.js SDK, and read event results.
sidebarTitle: Configuring Metrics
---

# Configuring Node.js Metrics

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

The Node.js SDK passes requested metric codes through to the native SmartSpectra C++ SDK. Omitting `requestedMetrics` uses the default breathing bundle: chest breathing, abdomen breathing, and breathing rate.

For charts and numeric displays, see [Plotting Metrics](plotting-metrics.md).

## Metric Availability

The breathing bundle and the default request contain chest breathing, abdomen
breathing, and breathing rate. The five metrics marked **Unavailable** below are
not produced by the SDK: requesting any of them makes `start()` fail with
`SmartSpectraErrorCode.kConfigurationFailed`, and the SDK log names the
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
| `breathingMetrics` (default, = `defaultSupportedMetrics`) | `CHEST_BREATHING`, `ABDOMEN_BREATHING`, `BREATHING_RATE` |
| `cardioMetrics` | `PULSE_RATE`, `ARTERIAL_PRESSURE_TRACE`, `HRV` |
| `faceMetrics` | `FACE_LANDMARKS`, `BLINKING`, `TALKING`, `EXPRESSIONS` |
| `micromotionMetrics` | `GLUTES_MICROMOTION`, `KNEES_MICROMOTION` |
| `edaMetrics` | `EDA_TRACE` |

See [Data Types](../../docs/data-types.md#breathing) for field-level availability.

## Breathing and Pulse

### Request Metrics

Request the breathing bundle plus the cardio bundle (pulse rate, arterial pressure trace, HRV):

```typescript
import { SmartSpectraSDK, breathingMetrics, cardioMetrics } from '@smartspectra/node-sdk';

const sdk = new SmartSpectraSDK({
  apiKey: 'YOUR_API_KEY',
  requestedMetrics: [...breathingMetrics, ...cardioMetrics],
});
```

The bundle exports (`breathingMetrics`, `cardioMetrics`, `faceMetrics`, `micromotionMetrics`, `edaMetrics`) contain the `MetricType` integer codes defined in `metric_types.proto`. `defaultSupportedMetrics` is the bundle used when `requestedMetrics` is omitted (currently equal to `breathingMetrics`: chest breathing, abdomen breathing, and breathing rate).

### Read Metrics

Read the latest breathing and pulse samples from the `metrics` event:

```typescript
import { decodeMetrics } from '@smartspectra/node-sdk';

sdk.on('metrics', (buf, timestampUs) => {
  const metrics = decodeMetrics(buf) as any;
  if (Buffer.isBuffer(metrics)) return;

  const breathingRate = metrics.breathing?.rate?.at(-1)?.value;
  const chestTrace = metrics.breathing?.upperTrace?.at(-1)?.value;
  const abdomenTrace = metrics.breathing?.lowerTrace?.at(-1)?.value;
  const pulseRate = metrics.cardio?.pulseRate?.at(-1)?.value;
});
```

Cardio fields are empty unless you request a cardio metric such as `PULSE_RATE`.

## Advanced

Combine bundles or hand-pick `MetricType` codes for finer control:

```typescript
import {
  SmartSpectraSDK, breathingMetrics, cardioMetrics, faceMetrics, edaMetrics,
} from '@smartspectra/node-sdk';

const sdk = new SmartSpectraSDK({
  apiKey: 'YOUR_API_KEY',
  requestedMetrics: [
    ...breathingMetrics,
    ...cardioMetrics,
    ...faceMetrics,
    ...edaMetrics,
  ],
});
```

Read the advanced fields from the same decoded metrics object:

```typescript
sdk.on('metrics', (buf, timestampUs) => {
  const metrics = decodeMetrics(buf) as any;
  if (Buffer.isBuffer(metrics)) return;

  const pressureTrace = metrics.cardio?.arterialPressureTrace?.at(-1)?.value;
  const hrvRmssd = metrics.cardio?.hrv?.at(-1)?.rmssd;

  const edaTrace = metrics.eda?.trace?.at(-1)?.value;

  const faceLandmarks = metrics.face?.landmarks?.at(-1)?.value;
  const blinking = metrics.face?.blinking?.at(-1)?.detected;
  const talking = metrics.face?.talking?.at(-1)?.detected;
  const expression = metrics.face?.expression?.at(-1);
});
```

### Advanced Payload Shape

`decodeMetrics` returns the generated protobuf payload as a JavaScript object. Requested advanced metrics populate these fields:

```typescript
type Metrics = {
  breathing?: Breathing;
  eda?: Eda;
  face?: Face;
  cardio?: Cardio;
  bmi?: Measurement;
};

type Cardio = {
  pulseRate?: MeasurementWithConfidence[];
  arterialPressureTrace?: MeasurementWithConfidence[];
  hrv?: Hrv[];
};

type Hrv = {
  rmssd: number;
  meanNn: number;
  sdnn: number;
  baevsky: number;
  timestamp: number;
  confidence: number;
  stable: boolean;
};

type Eda = {
  trace?: Measurement[];
};

type Face = {
  landmarks?: Landmarks[];
  blinking?: DetectionStatus[];
  talking?: DetectionStatus[];
  expression?: Expression[];
};
```

EDA Proxy may take longer to produce its first sample than breathing or cardio outputs. See [Data Types](../../docs/data-types.md) for the complete protobuf schema.

## Body-Mass Index

`MetricType.BMI` gives one body-mass index estimate per session. Request it explicitly; it is
in no bundle. The estimate arrives once on `'metrics'` as `bmi` (`value` in kg/m² to one
decimal, and `confidence` 0–100), before the `'metricStatus'` call that reports BMI as `kDone`.
Show it as a whole number with its confidence, for example "Estimated BMI: 27 (confidence
57/100)". An estimate below 16, or 35 or above, fails instead. Decode it with `decodeMetrics`
from `@smartspectra/node-sdk/messages`, which returns the typed `Metrics` message.

```typescript
import { SmartSpectraSDK, MetricType } from '@smartspectra/node-sdk';
import { decodeMetrics } from '@smartspectra/node-sdk/messages';

const sdk = new SmartSpectraSDK({ apiKey: 'YOUR_API_KEY', requestedMetrics: [MetricType.BMI] });

sdk.on('metrics', (buf) => {
  const bmi = decodeMetrics(buf).bmi;
  if (bmi) {
    console.log(`Estimated BMI: ${Math.round(bmi.value)} (confidence ${Math.round(bmi.confidence)}/100)`);
  }
});
```

In a session that requests BMI, stop with `await sdk.stopAsync()`: `stop()` throws
`kInvalidState`, because it would block the delivery of BMI's result. Reset with
`await sdk.resetAsync()`: `reset()` throws `kInvalidState` too. Await `stopAsync()`
before `resetAsync()`. `stopAsync()` delivers an estimate still being computed;
`resetAsync()` discards it. A session requesting only BMI, or BMI next to metrics the
plan denies, stops by itself once BMI is final; after that, `sendFrame()` throws
`kInvalidState`.

Inside an SDK event handler of a starting or running session, `stop()` and `reset()`
throw `kInvalidState` for every session, and `reset()` also does while the session stops:
use `stopAsync()` and `resetAsync()` there.

## Per-Metric Status

The `'metricStatus'` event reports what each requested metric needs from the user now. Each
call lists only the metrics whose status changed; the first call of a run lists every
requested metric. Keep the latest status per metric, and clear it before `start()` or
`reset()`. Treat `state` and `validation.code` as open: handle unknown numbers with a
`default` branch.

```typescript
import { MetricState, MetricType, type MetricStatus } from '@smartspectra/node-sdk';

const statuses = new Map<number, MetricStatus>();
sdk.on('metricStatus', (changes) => {
  for (const status of changes) statuses.set(status.metric, status);
  const bmi = statuses.get(MetricType.BMI);
  if (bmi?.state === MetricState.kNeedsAction) console.log(bmi.validation.hint);
});
statuses.clear();
sdk.start();
```

See [Per-Metric Status](../../docs/per-metric-status.md) for the states, validation codes,
failure reasons and when a session ends by itself.
