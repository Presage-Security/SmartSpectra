---
title: Camera Guidance on Android
description: Choose camera settings for SmartSpectra Android and supply custom camera or decoded video frames with correct formats, mirroring and timestamps.
sidebarTitle: Camera Guidance
---

# Android Camera Guidance

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Use this guide to prepare a camera for measurement, then connect its frames to the
SmartSpectra Android SDK. You can let the SDK capture from a device camera or
supply frames from a camera your app already controls, including decoded video.

## Camera Requirements and Recommended Settings

Choose a camera that can deliver a clear, consistently exposed image at a
sustained frame rate. Check the delivered frames on the target device; selecting
a resolution or frame-rate setting does not guarantee that the camera maintains it.

Stable exposure and white balance keep camera adjustments from changing the
subject's appearance during measurement. A steady frame rate provides regular
samples. For more on lighting and motion, see
[Getting a Good Measurement](../../docs/measurement-quality.md).

| Setting | Guidance |
| --- | --- |
| Frame rate | Target sustained 30 fps and check actual capture times in low light. Below roughly 25 fps, the SDK can report a frame-rate warning. An average below 20 fps sustained for five seconds can stop measurement with `SUSTAINED_LOW_FRAME_RATE` (error 14); improve capture conditions before restarting. |
| Resolution | Use approximately 720p as a starting point: 1280 × 720 in landscape or 720 × 1280 after portrait rotation. This is a recommended capture size, not an exact input-size requirement. |
| Exposure and gain | Let automatic exposure settle, then hold exposure and gain steady where supported. Use sufficient lighting so the camera does not need to reduce frame rate to brighten the image. |
| White balance | Let automatic white balance settle, then hold it steady where supported. Avoid changes in light color during measurement. |
| Focus | Focus on the subject before measurement and hold focus where supported. Avoid repeated focus adjustments during capture. |
| Image effects | Disable beautification, background blur, relighting and other effects that change the subject's appearance. Avoid HDR or dynamic tone mapping where these change the image during capture. |
| Orientation | Supply upright, horizontally mirrored frames for custom input, as described below. Mirroring a preview alone does not mirror the submitted pixels. |

For lighting, subject positioning and camera stability, follow
[Getting a Good Measurement](../../docs/measurement-quality.md). Check the
[Model Cards and Limitations](../../docs/model-cards-and-limitations.md) for
the metrics you request. Matching these capture settings does not establish
equivalent measurement accuracy for a different camera or capture pipeline.

For an external or USB camera, check which controls its driver exposes. A setting
that works on one device may be unavailable on another. Verify image quality and
delivered frame rate after applying the settings.

## Choose Who Controls Capture

| Responsibility | SDK camera: `useCamera(CameraSelection.Front)` | Your camera: `useCustomInput()` |
| --- | --- | --- |
| Open and close capture | SDK | Host app |
| Configure camera settings | SDK requests capture settings and camera locks; actual support depends on the device | Host app configures and verifies settings |
| Camera permission | Host app obtains permission for SDK capture | Host app obtains permissions needed by its capture code; custom input itself needs no SDK camera permission |
| Supply pixels and capture times | SDK | Host app |
| Read metrics and validation feedback | Host app observes SDK output | Same SDK output interfaces |

For SDK-owned capture, choose the source while stopped and start from a coroutine:

```kotlin
import com.presagetech.smartspectra.CameraSelection
import com.presagetech.smartspectra.SmartSpectraSdk

val sdk = SmartSpectraSdk.shared
// Configure authentication and obtain camera permission first.
sdk.useCamera(CameraSelection.Front)
sdk.start()
```

See [Headless Mode](headless-mode.md) for permission handling and lifecycle wiring.
With custom input, the SDK does not configure your camera. Let it settle and apply
supported stable capture settings before feeding measurement frames.

## Prepare Your Frames

### Use `sendFrame()`

Submit frames through `sendFrame()` on the handle returned by `useCustomInput()`.
The CameraX example below calls `input.sendFrame(imageProxy)`, which uses the
image's capture timestamp. Supply a full, uncropped `YUV_420_888` image and close
it after the call returns, including when submission is rejected.

Keep borrowed pixels alive and unchanged until `sendFrame()` returns. For other
supported frame types and their format requirements, see
[CustomInput in the API Reference](api-reference.md#custominput).

### Apply orientation and mirroring once

Custom input expects upright, horizontally mirrored pixels: selfie view, with
the subject's left side on the left of the image. Use `FrameTransform.NONE`
when the pixels already meet that requirement. Use
`FrameTransform.MIRROR_HORIZONTAL` for upright, unmirrored pixels.

The `ImageProxy` overload applies `imageInfo.rotationDegrees` before the selected
transform. Bitmap and buffer overloads have no rotation metadata. Prepare those
pixels yourself or choose the appropriate fixed transform. A single transform
value does not combine arbitrary rotation and mirroring; if you select mirroring,
make sure the supplied raw pixels are already upright.

### Preserve capture time

Supply timestamps in **microseconds**, strictly increasing on one monotonic
timeline per run. Use capture time rather than the time your callback runs.
Convert camera nanoseconds by dividing by `1_000L`. The `ImageProxy` overload
uses its capture timestamp for you.

For prerecorded video, decode frames first and preserve their presentation
timestamps. Do not use playback callback arrival times, duplicate frames to fill
gaps, or rewrite timestamps to make an interrupted recording appear continuous.

## Submit Frames from Your Camera

Select custom input while the SDK is stopped. Await `start()` before submitting
frames, and submit in capture order from a worker thread.

This example shows the submission portion of a CameraX integration. Configure
authentication, permission and your camera first. `analysis` is your app's
`ImageAnalysis` use case; `worker` is its executor. The analysis pixels are
assumed to be unmirrored.

```kotlin
import com.presagetech.smartspectra.FrameSubmissionResult
import com.presagetech.smartspectra.FrameTransform
import com.presagetech.smartspectra.SmartSpectraSdk

val sdk = SmartSpectraSdk.shared
val input = sdk.useCustomInput(
    frameTransform = FrameTransform.MIRROR_HORIZONTAL,
)
sdk.start() // Call from a coroutine and await completion.

analysis.setAnalyzer(worker) { image ->
    try {
        when (val result = input.sendFrame(image)) {
            FrameSubmissionResult.Accepted -> Unit
            is FrameSubmissionResult.Rejected -> onFrameRejected(result.error)
        }
    } finally {
        image.close()
    }
}
```

`onFrameRejected` is your app's error handler. It runs on the analyzer thread;
dispatch UI updates to the main thread. For a complete capture binding and
cleanup example, use the [CameraX Capture Example](headless-mode.md#camerax-capture-example).

Keep capture and submission fast enough to maintain the required frame rate.
CameraX backpressure settings control queue behavior; neither blocking nor
keeping only the latest image guarantees that every captured frame reaches
measurement. Preserve actual timestamps and monitor delivery on the device.

## Handle Rejections and Stop Capture

`Accepted` means the frame was submitted, not that a valid measurement is ready.
Continue observing `sdk.metrics`, `sdk.validationStatus` and `sdk.error`.

| Situation | What to do |
| --- | --- |
| Duplicate or backward timestamp | Inspect the rejection and correct the producer's ordering. Do not resend the same timestamp. |
| Gap greater than two seconds | Stop the feed, call `sdk.stop()` and then `sdk.start()`, and resume sending frames with increasing capture timestamps. |
| Unsupported pixels or layout | Correct the format, dimensions, crop or strides before continuing. |
| Submission while stopped or through an invalid handle | Check lifecycle ordering and whether selecting a different source invalidated the handle. |

At the end of a run, stop your producer, detach its analyzer and finish outstanding
submissions before releasing caller-owned resources. Call `sdk.stop()` and restore
or release the external camera controls as appropriate for your app. Serialize
start, stop and source changes so frames cannot arrive from an old run.

## Related Guides

- [Headless Mode](headless-mode.md): capture binding, permissions and source lifecycle.
- [Configuring Metrics](metrics.md): request and read the outputs your app needs.
- [Plotting Metrics](plotting-metrics.md): display samples with timestamps and quality information.

## Getting Help

- Email: [support@presagetech.com](mailto:support@presagetech.com)
- [Submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues)
- [Docs and FAQ](https://smartspectra.presagetech.com)
- [Developer Admin Portal](https://physiology.presagetech.com/auth/login)
