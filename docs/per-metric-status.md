---
title: Per-Metric Status
description: Follow what each requested metric needs from the user, when a session ends by itself, and how to read BMI.
---

# Per-Metric Status

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Per-metric status tells you, for each requested metric, what the user should do
now: wait, hold still, correct something, or nothing because the result is in.
Use it to drive guidance and progress UI, and to learn why a metric has no result.

## Receive statuses

| Platform | Status delivery | Request BMI | Stop (delivers BMI) | Reset (discards BMI) |
| --- | --- | --- | --- | --- |
| C++ | `SetOnMetricStatusChanged` | `MetricType::BMI` | `Stop()` | `Reset()` |
| Swift | `metricStatuses`, `onMetricStatusChanged` | `.bmi` | `stop()` | `reset()` |
| Kotlin | `metricStatuses`, `metricStatusFlow` | `MetricType.BMI` | `stop()` | `reset()` |
| Node.js | `'metricStatus'` event | `MetricType.BMI` | `stopAsync()` | `resetAsync()` |
| .NET | `MetricStatusChanged` event | `20` (`MetricType.Bmi`) | `Stop()` | — |

Each delivery lists only the metrics whose status changed; a run's first delivery
lists every requested metric. Keep the latest status per metric. A delivery never
carries a status from an earlier run. Each status has:

- `metric`: the requested metric.
- `state`: one of the states below.
- `validation`: a code and hint. What to correct in Needs action, why the metric
  failed in Failed, otherwise Ok with an empty hint.
- `progress`: 0 to 1 within the current state, or unset when indeterminate.
  Unset and 0 differ.

## States

| State | Meaning | Final |
| --- | --- | --- |
| Preparing | Nothing for the user to do yet. | |
| Measuring | Capturing: the user holds still and stays in frame. | |
| Needs action | A requirement is unmet; show `validation`'s hint. | |
| Processing | Capture is done and the result is pending; the user is free. | |
| Done | The single result was delivered on the metrics output. | Yes |
| Not authorized | The API key or plan does not cover this metric. | Yes |
| Unsupported | This device cannot produce the metric; hide it. | Yes |
| Failed | The metric did not finish and delivers no value; a new session may retry. | Yes |

A final state holds until the next start. After a stop, each metric keeps its
last status.

## Validation codes

These codes appear only in a metric's `validation`, never in the session-wide
validation status:

| Code | Meaning |
| --- | --- |
| Shoulders not visible | The shoulders are not in view. |
| Hips not visible | The hips are not in view. |
| Knees not visible | The knees are not in view. |
| Insufficient valid input | Failed: capture ended before enough usable input was collected. |
| Signal quality too low | Failed: enough input arrived, but it did not pass the quality check. |
| Result below supported range | Failed: the estimate is below the range the SDK reports. |
| Result above supported range | Failed: the estimate is above the range the SDK reports. |
| Capture timed out | Failed: the deadline expired waiting for usable input or a correction. |
| Processing error | Failed: the result could not be computed or delivered. |

Needs action also uses the session-wide codes that apply to the metric, for
example face too far.

## When a session ends

- A session stops by itself once every requested metric is Done, Unsupported,
  Failed or Not authorized and the session is authorized. A later stop succeeds.
- If every requested metric is denied, the session fails with the metric not
  authorized error (13).
- A continuous metric is final only when Not authorized, so a session measuring
  one runs until you stop it, or until a file ends.
- With custom input, keep sending frames until the session stops or fails:
  statuses and results are delivered only as frames arrive. After a session has
  stopped itself, sending a frame returns the invalid state error (1) and no error
  callback fires.
- Stop waits for a BMI estimate already being computed and delivers it. Reset
  waits for it too, then discards it.
- Stop also estimates a finished BMI capture whose model is already on the
  device. If the server's authorization answer is still outstanding, Stop waits
  up to 10 s for it: allowed, BMI ends Done with its value; denied, Not
  authorized, and the session fails with the metric not authorized error (13)
  when every requested metric is denied; no answer in time, Failed with
  processing error. Stop never waits for a model download: without the model,
  BMI ends Failed with processing error.

Each delivery is timestamped at the frame that produced the change, or just after
the last frame for statuses reported once frames end. A timestamp is never
earlier than the previous delivery's.

## Handle new values

States and validation codes are open: later SDK versions may add values. Handle
unknown ones with a default branch. Android and Swift map an unknown value to
`UNKNOWN` / `.unknown`; C++, Node.js, Go and .NET pass the number through.

## BMI

BMI is one body-mass index estimate per session from a seated capture of the
head, shoulders and waist. It is never requested by default or in a bundle.

- The value arrives once on the metrics output as `bmi`, before the status
  delivery that reports BMI as Done. Later metrics outputs do not carry it; keep
  it when it arrives.
- `value` is in kg/m², rounded to one decimal. An estimate is reported only from
  16 up to, but not including, 35 kg/m².
- `confidence` (0–100) is the calibrated chance, in percent, that the true BMI is
  within 1.8 kg/m² of `value`. It depends only on the estimate: about 81 at 16,
  61 at 25 and 43 just under 35. It does not judge a single capture.
- Its timestamp is that of the frame the estimate was ready on, or the last frame
  if it finished after frames ended, so it can be earlier than the previous
  metrics output's.
- Show the value as a whole number, labelled as an estimate with its confidence,
  for example "Estimated BMI: 27 (confidence 57/100)".
- A Failed BMI delivers no value and no confidence. Its `validation` says why:
  result below supported range (an estimate below 16), result above supported
  range (35 or above), capture timed out, or processing error.
- A device that cannot run BMI reports it as Unsupported in the run's first
  delivery.
- Finishing an estimate already being computed can take minutes on a device
  without a GPU.
