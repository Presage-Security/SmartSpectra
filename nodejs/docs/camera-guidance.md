---
title: Camera Guidance on Node.js
description: Prepare native Node.js or Electron camera input for SmartSpectra, including raw frame submission, MediaStream capture, mirroring and timestamps.
sidebarTitle: Camera Guidance
---

# Camera Guidance on Node.js

> **Important:** SDK metrics are offered for general wellness and informational purposes only. SDK metrics have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

Use this guide to prepare camera input for the SmartSpectra Node.js SDK.
Choose native capture for a Node.js process or browser-owned capture for an
Electron renderer. Use custom input when your app already produces raw frames.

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

| Integration | Source selection | Capture owner |
| --- | --- | --- |
| Native Node.js | `useCamera(selection, options)` | SDK opens a camera in this process. |
| Native decoded file | `useFile(path, options)` | SDK decodes the file. |
| Native custom frames | `useCustomInput(transform)` | Host app owns capture or decoding and calls `sendFrame()`. |
| Electron renderer | `start()`, optionally preceded by `useMediaStream(stream, options)` | Renderer SDK opens a browser camera or uses your stream, requests supported camera controls and handles frame delivery. |

Follow the [Camera Quickstart](../README.md#camera-quickstart) for native capture.
Native camera selection and browser device IDs are different; do not pass a
browser device ID to the native API.

For Electron, reuse the [Electron quickstart](https://github.com/Presage-Security/SmartSpectra/blob/main/nodejs/samples/electron-quickstart/README.md). Keep its main-process,
preload and renderer setup together. Without a supplied stream, renderer `start()`
requests the front camera with preferred 1280 × 720 resolution and 30 fps.
`useMediaStream()` is optional when your app already has a stream. The renderer
requests supported exposure, white-balance and focus locks on either stream.
Permission and control support depend on the browser and camera; check the
stream's actual settings. Native `useCustomInput()` leaves camera setup to your app.

## Prepare Your Frames

### Use `sendFrame()` for raw input

The native API accepts a pixel buffer, width, height, byte stride, pixel format
and timestamp. Supply the actual layout and keep the buffer valid and unchanged
until the call returns. See [API Reference](api-reference.md) for supported
formats. An encoded video packet is not a raw frame; decode it first or use
`useFile()`.

To provide your own Electron `MediaStream`, pass it to `useMediaStream()` and
let the renderer SDK deliver its frames. See the
[Electron integration guide](../README.md#electron-integration).

### Apply orientation and mirroring once

Custom pixels must be upright and horizontally mirrored. Select
`FrameTransform.kMirrorHorizontal` for an upright, unmirrored source; select
`kNone` only if pixels already meet the input convention. In the renderer, pass
the transform in `useMediaStream()` options. A CSS mirror on the preview changes
only the displayed image, not submitted pixels.

### Preserve capture time

For raw input, supply strictly increasing capture timestamps in microseconds on
one monotonic timeline per run. Use decoded presentation timestamps for files,
not callback arrival times. Keep numeric timestamps within JavaScript's safe
integer range. Do not synthesize frames or adjust times to conceal interruptions.

## Submit Frames from Your Camera

For the native Node.js API, select custom input before starting:

```typescript
import { FrameTransform, PixelFormat } from '@smartspectra/node-sdk';

// sdk is configured with authentication and requested metrics.
// This source delivers upright, unmirrored RGB pixels.
sdk.useCustomInput(FrameTransform.kMirrorHorizontal);
sdk.start();

// For each frame, in capture order:
try {
  sdk.sendFrame(rgbBuffer, width, height, rowStrideBytes,
    PixelFormat.kRGB, captureTimestampUs);
} catch (error) {
  // Handle the submission failure before continuing or restarting capture.
}
```

Reuse the [Custom Input Quickstart](../README.md#custom-input-quickstart) for
native setup. This API reports submission failures through thrown errors.
Observe metrics separately: successful submission is not a completed measurement.

## Handle Rejections and Stop Capture

For native custom input, inspect errors thrown by `sendFrame()` as well as the
SDK's `error` event. Correct duplicate or backward timestamps at the producer.
If frames stop for more than two seconds, later frames remain rejected. Stop
sending frames, call `stop()` then `start()`, and resume with increasing capture
timestamps. Correct unsupported layouts before sending more frames.

In Electron, the main-process bridge logs frame-submission failures without
forwarding those rejections to the renderer. After a capture interruption over
two seconds, such as a stalled renderer, stop and restart the measurement;
waiting for a renderer error event will not recover frame delivery.

Stop raw-frame production before stopping the SDK and releasing buffers. In
Electron, follow the sample's stop and reset flow; release browser tracks when
your app no longer needs the stream. Native `on()` stores one listener per event;
registering another replaces the previous listener. Keep event registration with
the owner of the SDK instance so a new view does not silently replace another
view's handler.

## Related Guides

- [Node.js Quickstarts](../README.md): native capture and Electron setup.
- [Configuring Metrics](metrics.md): request and decode output.
- [Plotting Metrics](plotting-metrics.md): reuse the Electron charts.

## Getting Help

- Email: [support@presagetech.com](mailto:support@presagetech.com)
- [Submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues)
- [Docs and FAQ](https://smartspectra.presagetech.com)
- [Developer Admin Portal](https://physiology.presagetech.com/auth/login)
