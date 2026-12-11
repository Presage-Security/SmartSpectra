---
title: Camera Guidance on Swift
description: Prepare an iOS camera for SmartSpectra Swift and submit AVFoundation or decoded video frames with correct orientation and capture timestamps.
sidebarTitle: Camera Guidance
---

# Camera Guidance on Swift

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Use this guide to prepare an iOS camera and feed its frames to the SmartSpectra
Swift SDK. Use SDK-owned capture for a device camera, or custom input when your
app owns an AVFoundation capture session or decodes a video.

## Camera Requirements and Recommended Settings

Check the frames the camera actually delivers, not just the settings you request.

Stable exposure and white balance keep camera adjustments from changing the
subject's appearance during measurement. A steady frame rate provides regular
samples. For more on lighting and motion, see
[Getting a Good Measurement](../../docs/measurement-quality.md).

| Setting | Guidance |
| --- | --- |
| Frame rate | Target sustained 30 fps and check actual capture times in low light. Below roughly 25 fps, the SDK can report a frame-rate warning. An average below 20 fps sustained for five seconds can stop measurement with `sustainedLowFrameRate` (error 14); improve capture conditions before restarting. |
| Resolution | Start around 720p: 1280 × 720 in landscape or 720 × 1280 after portrait rotation. This is a recommendation, not an exact input-size requirement. |
| Exposure and gain | Allow automatic exposure to settle, then keep exposure and gain steady where supported. Improve lighting rather than allowing exposure to reduce the frame rate. |
| White balance | Allow automatic white balance to settle, then hold it steady where supported. |
| Focus | Focus on the subject and hold focus where supported. Avoid repeated adjustments during measurement. |
| Image effects | Disable beautification, blur, relighting and other effects that change the subject's appearance. Avoid HDR or tone mapping that changes during capture. |
| Orientation | Deliver upright, horizontally mirrored pixels for custom input. A mirrored preview does not necessarily mirror captured pixels. |

Follow [Getting a Good Measurement](../../docs/measurement-quality.md) for
lighting, positioning and camera stability, and check the
[Model Cards and Limitations](../../docs/model-cards-and-limitations.md).
Matching these settings does not establish equivalent accuracy for a different
camera. Verify control support and delivered image quality on the target device.

## Choose Who Controls Capture

With `try sdk.useCamera(.front)`, the SDK owns capture and requests camera
permission during startup. Add `NSCameraUsageDescription` to your app's Info.plist
and handle permission denial. Configure authentication and call `try await sdk.start()`
from your app's lifecycle code. See [Headless Mode](headless-mode.md).

With `useCustomInput()`, the host app owns the capture session, permissions,
preview and camera settings. Custom input itself does not request camera access.
For AVFoundation capture, select a supported format and frame-duration range,
allow exposure, white balance and focus to settle, and use supported locks to
hold those settings. Do not assume every camera supports the same controls.

## Prepare Your Frames

### Use `sendFrame()`

Submit through the handle returned by `useCustomInput()`. For AVFoundation,
`input.sendFrame(sampleBuffer)` accepts a ready, uncompressed `CMSampleBuffer`
and uses its presentation timestamp. Keep the pixels unchanged until the call
returns. For supported layouts and the pixel-buffer overload, see
[Use Your Own Camera or Video Source](headless-mode.md#use-your-own-camera-or-video-source).

### Apply orientation and mirroring once

Configure the capture output to deliver upright pixels. Select `.mirrorHorizontal`
for unmirrored pixels or `.none` when the pixels are already mirrored. Configure
the data output, not just the preview layer. Avoid applying a transform twice;
normalize rotation before submission if using the selected transform for mirroring.

### Preserve capture time

Use the sample's presentation time, not delegate arrival time. Explicit timestamps
are strictly increasing microseconds on one monotonic timeline per run. For a
recording, retain the decoded presentation timestamps and normalize the clip's
orientation. Do not duplicate frames or rewrite timestamps to hide interruptions.

## Submit Frames from Your Camera

Select the input while stopped, then await startup:

```swift
import SmartSpectra

let sdk = SmartSpectraSDK.shared
// Configure authentication first; output pixels are upright and unmirrored.
let input = try sdk.useCustomInput(frameTransform: .mirrorHorizontal)
try await sdk.start()
```

In your `AVCaptureVideoDataOutputSampleBufferDelegate`, submit on a serial worker
queue and inspect the result:

```swift
switch input.sendFrame(sampleBuffer) {
case .accepted:
    break
case .rejected(let error):
    onFrameRejected(error)
}
```

`onFrameRejected` is an app callback. Dispatch UI work to the main actor. Reuse the
[AVFoundation delegate example](headless-mode.md#use-your-own-camera-or-video-source)
for binding and receiver ownership. For decoded files, start with the
[Video Testing sample](https://github.com/Presage-Security/SmartSpectra/blob/main/swift/samples/demo-app/VideoInput/VideoTestingView.swift).
Its reader handles presentation timestamps and clip orientation. The sample
uses the default `.none` transform; choose `.mirrorHorizontal` for an upright,
unmirrored recording, and `.none` for an already-mirrored recording.

## Handle Rejections and Stop Capture

Acceptance confirms input consumption, not a completed measurement. Observe
`sdk.metrics`, `sdk.validationStatus` and `sdk.error` separately.
For `.rejected(error)`, inspect `error.code` to choose a response.

| Common `error.code` values | Action |
| --- | --- |
| `.nonMonotonicTimestamp` | Correct duplicate or backward timestamps at the producer. |
| `.timestampGap` | Frames stopped for more than two seconds. Stop sending frames, await `sdk.stop()` then `sdk.start()`, and resume with increasing capture timestamps. |
| `.frameConversionFailed` | Correct unsupported pixels or layout. |
| `.invalidState` | Check startup completion, source selection and handle validity. |

Stop capture, detach the sample-buffer delegate and drain its queue before
releasing the receiver or buffers. Then await `sdk.stop()`. Restore or release
the host camera's settings as appropriate. Serialize lifecycle changes so old
frames cannot enter a new run.

## Related Guides

- [Headless Mode](headless-mode.md): complete capture and lifecycle wiring.
- [Configuring Metrics](metrics.md): select outputs.
- [Plotting Metrics](plotting-metrics.md): display the results.

## Getting Help

- Email: [support@presagetech.com](mailto:support@presagetech.com)
- [Submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues)
- [Docs and FAQ](https://smartspectra.presagetech.com)
- [Developer Admin Portal](https://physiology.presagetech.com/auth/login)
