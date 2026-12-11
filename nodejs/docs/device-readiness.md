---
title: Node.js Device Readiness
description: Check device readiness for the configured metrics and camera, and handle the result.
---

# Node.js Device Readiness

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Configure the SDK's authentication, metrics, and camera, then check readiness
before starting a measurement:

```javascript
const result = await sdk.checkDeviceReadiness();
```

Use `result.verdict` for application decisions and `result.reason` for the
explanation and recommended next step. Keep the returned result if you need it later.

Compare the verdict explicitly, for example `result.verdict === 'ready'`.
Every verdict string is truthy, including `'blocked'`.

See [Device Readiness](../../docs/device-readiness.md) for
verdict meanings, supported inputs, and result handling.

Without a selected input, the check uses the default camera. Select another
camera with `useCamera()` first. The check keeps the SDK's measurement session:
after it returns, call `start()` as usual.

If the installed native library does not support Device Readiness, the check
resolves to a `'blocked'` result whose reason asks you to install the SDK package
for this device; it does not throw.

## Electron renderer

The renderer SDK from `@smartspectra/node-sdk/renderer` has the same
`checkDeviceReadiness()`. The main process runs the check on the default camera
with that window's authentication and metrics, and resolves with the result.
On macOS, request camera access first, for example with
`systemPreferences.askForMediaAccess('camera')` in the main process; until the
user has answered, the check returns `'blocked'` and asks for permission.

```javascript
import { SmartSpectraSDK } from '@smartspectra/node-sdk/renderer';

const sdk = new SmartSpectraSDK({ /* ...authentication and metrics... */ });
const result = await sdk.checkDeviceReadiness();
if (result.verdict === 'ready') {
    await sdk.start();
}
```

Call it before `start()` or after a measurement ends. A stream you passed to
`useMediaStream()` stays open during the check: stop its tracks first if the
camera cannot be shared between processes. The renderer waits up to two minutes
for the result, or longer if `sendTimeoutMs` is larger; `sendTimeoutMs: 0` waits
without a limit. A timeout rejects the call and cancels the check. Calling
`stop()`, `destroy()`, or closing the window also cancels it; the call then
resolves with `inconclusive`.

## Telemetry

Telemetry is on by default. When it is enabled, each check sends its full
diagnostic report to Presage: device and SDK details, requested metrics and camera
settings, performance measurements, and free-text diagnostic messages. The report
never includes video frames or vital signs.

To turn it off, pass `enableTelemetry: false` when creating the SDK:

```javascript
const sdk = new SmartSpectraSDK({
  // ...authentication and metrics...
  enableTelemetry: false,
});
```

See [SDK Telemetry & Privacy](../../docs/telemetry-and-privacy.md) for the full
report contents, storage, and retention.

## When a measurement stops for low frame rate

When the frame rate stays too low to measure reliably during a measurement, the
session ends and the `'error'` event receives
`SmartSpectraErrorCode.kSustainedLowFrameRate` (14) instead of
`SmartSpectraErrorCode.kProcessingFailed`. The message is "SmartSpectra stopped
because the frame rate stayed too low to measure reliably." A frame submitted as
the session ends is rejected with the same code. `retryable` is `false` when the
SDK plays a video file, because the same file stops the same way; it is `true` for
cameras and custom input:
the host may offer a user-initiated fresh start; do not restart automatically.
To check whether a device can sustain measurement before starting, call
`checkDeviceReadiness()`.

The SDK measures frame rate from frame timestamps: the timestamp file when one is
given, otherwise the video's playback position. The interframe delay
(`interframeDelayMs`) changes playback speed, not the measured frame rate.
