---
title: Camera Guidance on C++
description: Prepare Linux, macOS and Windows cameras for SmartSpectra C++ and submit custom frames with correct mirroring and capture timestamps.
sidebarTitle: Camera Guidance
---

# Camera Guidance on C++

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Use this guide to prepare a camera for the SmartSpectra C++ SDK on Linux,
macOS or Windows, then choose SDK capture, a recorded file or your own frame producer.

## Camera Requirements and Recommended Settings

Check the frames the camera actually delivers, not just the settings you request.

Stable exposure and white balance keep camera adjustments from changing the
subject's appearance during measurement. A steady frame rate provides regular
samples. For more on lighting and motion, see
[Getting a Good Measurement](../../docs/measurement-quality.md).

| Setting | Guidance |
| --- | --- |
| Frame rate | Target sustained 30 fps and check actual capture times in low light. Below roughly 25 fps, the SDK can report a frame-rate warning. An average below 20 fps sustained for five seconds can stop measurement with `kSustainedLowFrameRate` (error 14); improve capture conditions before restarting. |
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

`UseCamera(CameraSelection::Default())` lets the SDK open and configure the default
camera. Request the source while stopped, check the builder's result and then call `Start()`. The
[Headless Mode example](headless-mode.md#example) shows camera selection with
`SetResolution(1280, 720)` and `SetFps(30)`.

`UseCustomInput()` leaves device access, capture settings and permissions to your
app. Apply supported exposure, white-balance and focus controls before feeding
measurement frames. On Linux, verify the controls exposed by the camera's V4L2
or other capture driver. On macOS, grant camera access to the host application;
on Windows, check camera privacy settings and driver support. Do not assume a
control or frame-rate request succeeds identically across these platforms.

For a recording, use `UseFile()` when the SDK should decode it. Use custom input
when your application already decodes frames. Follow
[Frame Mirroring](headless-mode.md#frame-mirroring) for camera and file transforms.

## Prepare Your Frames

### Use `Send()`

`UseCustomInput().Build(input)` writes the `CustomInput` handle to its output
parameter and returns a `SmartSpectraError`; check that error before using the
handle. Call `input->Send()` with a `FrameBuffer` whose dimensions, pixel
format and byte stride describe its actual pixels. Keep the frame and backing
memory valid until `Send()` returns. See [API Reference](api-reference.md) for
buffer layouts and the builder contract.

### Apply orientation and mirroring once

Supply upright, horizontally mirrored pixels. Use
`FrameTransform::kMirrorHorizontal` for an upright, unmirrored source; use no
additional transform if the pixels are already mirrored. A preview-only flip
is not sufficient. Prepare rotation separately when using the transform to mirror.

### Preserve capture time

Use strictly increasing capture timestamps in microseconds on one monotonic
timeline per run. For decoded files, preserve presentation timestamps. Capture
time is preferable to the time a frame finishes arriving over a network or queue.
Do not duplicate or retime frames to conceal a gap.

## Submit Frames from Your Camera

Start with the [GStreamer example](https://github.com/Presage-Security/SmartSpectra/blob/main/cpp/samples/gstreamer_example/README.md), which opens a capture pipeline
and feeds `FrameBuffer` values through a custom-input handle. It requires OpenCV
with GStreamer support and GStreamer installed. Its pipeline string selects the
source; adapt it to your device or stream.

The sample uses a monotonic clock after reading each image. If your capture
system exposes original capture or presentation timestamps, use those instead,
especially when network or decoder buffering introduces variable delay. Also
apply the required mirroring and inspect the return value for every frame:

```cpp
// input is the configured CustomInput handle; Start() has succeeded.
// frame describes upright pixels, with mirroring configured on the source.
if (const auto error = input->Send(frame, capture_timestamp_us); !error.ok()) {
    // Handle the rejected frame using error.code and error.message.
}
```

This replaces the unchecked submission in the sample. Register metrics and error
callbacks before startup. Keep capture and submission ordered; preserve the
actual frame times even if capture falls behind.

## Handle Rejections and Stop Capture

A successful `Send()` does not mean a measurement result is ready. Read results
through `SetOnMetrics` and monitor validation and error callbacks.

`kNonMonotonicTimestamp` and `kTimestampGap` reject a frame without ending the
session or invoking `SetOnError`. Inspect the returned error. Correct duplicate
or backward timestamps at the producer. After an interruption exceeding two
seconds, later frames continue to be rejected. Stop sending frames, call
`Stop()` then `Start()`, and resume with increasing capture timestamps.

Stop the producer and finish outstanding submissions before releasing its
buffers. Call `Stop()` and check the returned error, then release or restore
external capture resources. Synchronize capture, callbacks and UI access so
resources are not destroyed while another thread is using them.

## Related Guides

- [Headless Mode](headless-mode.md): source selection and lifecycle.
- [Configuring Metrics](metrics.md): request and read outputs.
- [Plotting Metrics](plotting-metrics.md): adapt the OpenCV plotting sample.

## Getting Help

- Email: [support@presagetech.com](mailto:support@presagetech.com)
- [Submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues)
- [Docs and FAQ](https://smartspectra.presagetech.com)
- [Developer Admin Portal](https://physiology.presagetech.com/auth/login)
