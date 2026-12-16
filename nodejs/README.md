---
title: Node.js and Electron SDK
sidebarTitle: Overview
description: Build Node.js and Electron apps that measure pulse and breathing from a camera on Linux, macOS, and Windows, using a prebuilt native runtime from npm.
---

# @smartspectra/node-sdk

Pure-FFI Node.js (Electron) binding for SmartSpectra vitals measurement.
[koffi](https://koffi.dev) loads the SmartSpectra C ABI shim at runtime —
no native addon, no `binding.gyp`, no `electron-rebuild`, no `node-gyp`.

## Start here

- Electron sample: [electron-quickstart](https://github.com/Presage-Security/SmartSpectra/tree/rc/nodejs/samples/electron-quickstart)
- API reference: <https://presagetech.com/docs/smartspectra-sdk/nodejs/api-reference>
- Device Readiness: [check readiness and handle results](docs/device-readiness.md)
- Metrics guide: <https://presagetech.com/docs/smartspectra-sdk/nodejs/metrics>

## Architecture

```text
┌──────────────────────────┐
│ your Node / Electron app │
└───────────┬──────────────┘
            │ require('@smartspectra/node-sdk')
┌───────────▼──────────────┐
│ js/index.js              │  public surface
│ js/smartspectra.js       │  SmartSpectraSDK class
│ js/ffi.js                │  koffi types + Session
│ js/resolve-native.js     │  shim path resolver
└───────────┬──────────────┘
            │ koffi.load()
┌────────────────────────────────────────┐
│ @smartspectra/node-sdk-<plat>-<arch>/  │  self-contained native runtime,
│   libsmartspectra_capi.*               │  shipped as a dependency package;
│   …bundled runtime libraries…          │  load paths pre-relocated to
│                                        │  @loader_path / $ORIGIN /
└────────────────────────────────────────┘  adjacent-DLL search
```

The native runtime ships in per-platform packages
(`@smartspectra/node-sdk-<plat>-<arch>`) pulled in as dependencies of the main
package. There is **no install script** in the published tarball and no
postinstall download; the binding loads the package matching your machine at
runtime. SDK-thread callbacks are marshalled onto the V8 event loop by koffi
thread-safe trampolines.

## Data and Privacy

To turn off telemetry, pass `enableTelemetry: false` to the `SmartSpectraSDK`
constructor. This setting does not disable Insights.

See the SmartSpectra SDK Privacy Policy for
[measurements and Insights (§4.2)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-2),
[usage records and telemetry (§4.4)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-4),
[AI Insights (§7)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-7), and
[retention (§10.1)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-10-1).

## Supported Platforms

| Platform | Status | Notes |
| --- | --- | --- |
| macOS Apple Silicon (`darwin-arm64`) | Supported | Electron and headless Node workflows supported |
| Linux x64 (`linux-x64`) | Supported | Requires glibc 2.35+ |
| Linux ARM64 (`linux-arm64`) | Supported | Requires glibc 2.35+ |
| Windows x64 (`win32-x64`) | Supported | Electron and headless Node workflows supported |

## Common Prerequisites

| Requirement | Version |
| --- | --- |
| Node.js | >= 20 (Node 24 LTS recommended) |
| Electron (optional) | >= 28 |

You also need an API key from
[physiology.presagetech.com](https://physiology.presagetech.com/auth/login). An AI assistant
connected to the [SmartSpectra MCP Server](../docs/mcp-server.md) can fetch it from your account
for you.

The native runtime ships in per-platform npm packages pulled in automatically
as dependencies — no install script and no system libraries to install.

Supported platforms: `darwin-arm64`, `linux-x64`, `linux-arm64`, `win32-x64`.

On Linux the native runtime is built on Ubuntu 22.04 (Jammy), so it requires
glibc >= 2.35 — Ubuntu 22.04+, Debian 12+, or any distribution at least that
new. glibc and libstdc++ are provided by your system, not bundled.

## Installation

```bash
npm install @smartspectra/node-sdk
```

Early adopters can track the latest release candidate with the `rc` dist-tag:

```bash
npm install @smartspectra/node-sdk@rc
```

The native packages (`@smartspectra/node-sdk-<platform>-<arch>`) come in as
dependencies and the binding loads the one matching your `platform`/`arch` at
runtime. Each is self-contained — it bundles everything the binding loads at
runtime, with paths already rewritten at publish time, so nothing needs to be on
PATH and no system libraries are required. There is no install script.

> **Note** — `npm install` downloads the native runtime for every supported
> platform (a few hundred MB total), not just your host's. This is expected;
> only the package matching your machine is loaded at runtime.

If your platform is unsupported (no `@smartspectra/node-sdk-<plat>-<arch>` is
published for it), the first `require()` fails with an actionable error naming
the missing package.

## Pick Your Integration Path

- Electron desktop app: use `@smartspectra/node-sdk/main`,
  `@smartspectra/node-sdk/preload`, and `@smartspectra/node-sdk/renderer`.
- Headless Node process with a local camera: use `@smartspectra/node-sdk`
  directly with `useCamera(CameraSelection.default)`.
- Headless or server-side Node process with host-provided frames: use
  `useCustomInput()` / `sendFrame()`.
- Runnable reference app: [electron-quickstart](https://github.com/Presage-Security/SmartSpectra/tree/rc/nodejs/samples/electron-quickstart)

## Camera Quickstart

See [Camera Guidance](docs/camera-guidance.md) for capture settings, custom input
and Electron stream responsibilities.

> The snippets below are ES modules (`import` + top-level `await`) — save them as `.mjs`, or
> set `"type": "module"` in your `package.json`. In a CommonJS project, use `require()` and
> wrap the `await` calls in an `async` function.

```ts
import { SmartSpectraSDK, CameraSelection, breathingMetrics, cardioMetrics, decodeMetrics } from '@smartspectra/node-sdk';

const sdk = new SmartSpectraSDK({
  apiKey: 'YOUR_API_KEY',
  requestedMetrics: [...breathingMetrics, ...cardioMetrics],
});

sdk.on('processingStatus', (status) => console.log('Processing status:', status));
sdk.on('validationStatus', (code, ts, hint) =>
  console.log('Validation:', code, hint, 'at', ts, 'µs'));
sdk.on('metrics', (buf, ts) => {
  console.log('Metrics at', ts, 'µs:', decodeMetrics(buf));
});
sdk.on('metricStatus', (statuses, ts) =>
  console.log('Metric status:', statuses, 'at', ts, 'µs'));
sdk.on('error', (code, message, retryable) =>
  console.error('SmartSpectra error', code, message, 'retryable=', retryable));

sdk.useCamera(CameraSelection.default);
sdk.start();

console.log('Measuring from the default camera. Press Ctrl+C to stop.');

// On shutdown:
process.on('SIGINT', async () => {
  await sdk.stopAsync();
  await sdk.destroy();
  process.exit(0);
});
```

`useCamera(CameraSelection.default)` selects the default camera while stopped; capture begins at
`start()`. You can discover cameras without creating an SDK instance:

```ts
import { CameraSelection, SmartSpectraSDK } from '@smartspectra/node-sdk';

const cameras = SmartSpectraSDK.availableCameras();
if (cameras.length > 0) {
  sdk.useCamera(CameraSelection.byId(cameras[0].id), { width: 1280, height: 720 });
}
```

`CameraSelection.default`, `.front`, `.back`, and `.byId(id)` share the camera
selection contract across SDKs. Explicit requests never fall back. Stop/start/reset
retain the chosen input. Native Node.js supports camera discovery and typed
selection on macOS, Linux, and Windows. Linux and Windows cameras may report
unknown facing or lens type, so select those cameras by discovered ID. On
Windows, `.front` and `.back` fail with `kInputUnavailable` because facing is
not reported. See the
[migration guide](docs/migration-guide.md) and [API reference](docs/api-reference.md#cameraoptions).

Electron renderer capture uses browser-owned streams and `useMediaStream()`;
browser device IDs cannot be used for native camera selection. Use the
custom-input path below when your app already owns frame capture.

## Custom Input Quickstart

To supply frames from another source, replace the camera setup with:

```ts
import { FrameTransform, PixelFormat } from '@smartspectra/node-sdk';

sdk.useCustomInput(FrameTransform.kNone);
sdk.start();
sdk.sendFrame(rgbBuf, width, height, width * 3, PixelFormat.kRGB, captureTsUs);
```

## Frame Mirroring

The SDK expects every frame in selfie view: horizontally mirrored, so the
subject's left side appears on the left of the image. It does not detect or
correct unmirrored frames; features that tell the subject's left from right
depend on mirrored input.

| Source | Frames the SDK receives |
| --- | --- |
| `useCamera()`, built-in macOS camera | Mirrored |
| `useCamera()`, external (USB) macOS camera | Not mirrored yet |
| `useCamera()` on Linux or Windows | Not mirrored yet |
| `useFile()` | As recorded |
| `useCustomInput()` | As submitted |
| Electron renderer (`useMediaStream()` or the default stream) | As delivered; camera streams are not mirrored |

For a source that is not mirrored, pass `FrameTransform.kMirrorHorizontal`:

```ts
import { CameraSelection, FrameTransform } from '@smartspectra/node-sdk';

sdk.useCamera(CameraSelection.default, { frameTransform: FrameTransform.kMirrorHorizontal });
sdk.useFile('./face.mp4', { frameTransform: FrameTransform.kMirrorHorizontal });
sdk.useCustomInput(FrameTransform.kMirrorHorizontal);

// Electron renderer:
sdk.useMediaStream(stream, { frameTransform: FrameTransform.kMirrorHorizontal });
```

In the Electron renderer the transform is set through `useMediaStream()`; to
mirror the default camera, acquire the stream yourself and pass it.

## API reference

The full API — `SmartSpectraSDK` constructor options, methods, events, error
codes, and enums — lives in the [API reference](docs/api-reference.md),
generated from the SDK's bundled TypeScript declarations so it tracks the
published package. For which metrics to request and how to read the decoded
payloads, see the [metrics guide](docs/metrics.md).
For natural-language analysis of the measured vitals, see the
[LLM Insights guide](docs/llm-insights.md).

## Electron integration

Runnable sample at [electron-quickstart](https://github.com/Presage-Security/SmartSpectra/tree/rc/nodejs/samples/electron-quickstart).
See its [README](https://github.com/Presage-Security/SmartSpectra/blob/rc/nodejs/samples/electron-quickstart/README.md).

The package ships these entry points:

```text
@smartspectra/node-sdk                  → SmartSpectraSDK (low-level, main process)
@smartspectra/node-sdk/main             → bindSmartSpectraIpc(window)
@smartspectra/node-sdk/preload          → preload bridge (contextBridge)
@smartspectra/node-sdk/renderer         → SmartSpectraSDK (renderer-side, MediaStream input)
@smartspectra/node-sdk/messages         → decodeMetrics(buf) + the generated Metrics class
```

### Main process

```ts
import { app, BrowserWindow } from 'electron';
import { bindSmartSpectraIpc } from '@smartspectra/node-sdk/main';

app.whenReady().then(() => {
  const win = new BrowserWindow({
    webPreferences: {
      preload: require.resolve('@smartspectra/node-sdk/preload'),
      contextIsolation: true,
      sandbox: true,
    },
  });
  bindSmartSpectraIpc(win);
  win.loadFile('index.html');
});
```

`bindSmartSpectraIpc` listens on a single private IPC channel, accepts the
MessagePort the preload ships from the renderer, and owns one
`SmartSpectraSDK` per renderer connection. SDK teardown happens
automatically on window close.

### Renderer

```ts
import { SmartSpectraSDK } from '@smartspectra/node-sdk/renderer';
import { breathingMetrics, cardioMetrics } from '@smartspectra/node-sdk';

const sdk = new SmartSpectraSDK({
  apiKey: 'YOUR_KEY',
  requestedMetrics: [...breathingMetrics, ...cardioMetrics],
});

sdk.on('streamAvailable',  (stream) => { videoEl.srcObject = stream; });
sdk.on('metrics',          (buf, ts) => { /* render dashboard */ });
sdk.on('validationStatus', (code, ts, hint) => { /* show user hint */ });
sdk.on('error',            (code, msg, retryable) => { /* surface in UI */ });

await sdk.start();          // SDK acquires the front camera + emits 'streamAvailable'

await sdk.requestInsight('How is my breathing?');
await sdk.stop();           // SDK releases the camera; next start() re-acquires
sdk.destroy();
```

Defaults: front-facing camera at 1280x720 / 30 fps, AE/AWB/focus locked
once the graph reports `Running`. Call `sdk.useMediaStream(stream)` before
`sdk.start()` to override with a virtual camera,
`<canvas>.captureStream()`, `desktopCapturer`, etc. Host-supplied streams
are managed by the host; SDK-acquired streams are released on
`stop()` / `reset()` / `destroy()`.

For a camera mounted sideways or upside down, pass a `FrameTransform` with the
stream:

```ts
import { FrameTransform } from '@smartspectra/node-sdk/renderer';
sdk.useMediaStream(stream, { frameTransform: FrameTransform.kRotate90CW });
```

The default is `FrameTransform.kNone`. The SDK rotates or mirrors each frame
before processing from the next `start()`; your preview element is not
transformed. The selected transform survives `stop()` / `start()` and `reset()`.
Each `useMediaStream()` call replaces the previous transform, so pass it again
when you swap streams.

The renderer uses `MediaStreamTrackProcessor` + `OffscreenCanvas` to
extract RGBA pixels and ships each frame to the main process via the
MessagePort. Graph callbacks flow back through the same port.

Each control call (`start` / `stop` / `reset` / `requestInsight`) waits for
an ack from the main process. If the main process crashes or stalls, the
call rejects after `sendTimeoutMs` (default `30000`; `300000` for `start`,
`stop` and `reset`, which can wait on model downloads or a BMI estimate)
with an `Error` whose `code` is `'SMARTSPECTRA_IPC_TIMEOUT'`, so the UI
surfaces "main process unresponsive" instead of hanging forever. Pass
`sendTimeoutMs` to the constructor to tune it, or `0` to disable.

### Preload

If the app already has a preload script, require this module from it:

```js
require('@smartspectra/node-sdk/preload');
```

Otherwise point `webPreferences.preload` directly:

```ts
preload: require.resolve('@smartspectra/node-sdk/preload')
```

### Content Security Policy

The renderer runs a Web Worker from a `blob:` URL. If your app sets a CSP,
allow `blob:` in `worker-src`:

```html
<meta http-equiv="Content-Security-Policy"
      content="default-src 'self'; worker-src 'self' blob:;">
```

A `Refused to create a worker from 'blob:…'` console error at `start()`
time means the policy is blocking the worker.

### Permission flow

Camera permission flows through Electron's native handler — the SDK calls
`navigator.mediaDevices.getUserMedia()` (or the host's stream, if supplied
via `useMediaStream()`) and Electron surfaces the OS prompt + indicator
LED. To grant programmatically:

```ts
import { session } from 'electron';

session.defaultSession.setPermissionRequestHandler((wc, permission, callback, details) => {
  // Grant only the camera, and only to your own bundled page — deny everything
  // else so a window that later loads remote content can't auto-grant the camera.
  const url = (details && details.requestingUrl) || (wc && wc.getURL()) || '';
  callback(permission === 'media' && url.startsWith('file://'));
});
```

On macOS, add `NSCameraUsageDescription` to `Info.plist`. Windows and
Linux need no additional entitlements.

## Electron desktop packaging

The installed platform package
`node_modules/@smartspectra/node-sdk-<plat>-<arch>/` ships the full native
closure — every library `libsmartspectra_capi` needs at runtime, with
install_names / RPATHs pre-relocated to `@loader_path` (macOS), `$ORIGIN`
(Linux), or adjacent-directory search (Windows). Include that directory as an
extra resource and you're done.

### electron-builder

Use one block per target OS. electron-builder's `${platform}` macro expands to
the **build host's** platform, not the build target — so a single
`${platform}` entry ships the wrong (or no) closure on a cross-build
(e.g. `electron-builder --win` on a Mac). The per-OS `mac`/`win`/`linux` blocks
are applied only to their matching target and are cross-build-safe:

```jsonc
// package.json
{
  "build": {
    "mac":   { "extraResources": [{ "from": "node_modules/@smartspectra/node-sdk-darwin-${arch}/", "to": "smartspectra/" }] },
    "win":   { "extraResources": [{ "from": "node_modules/@smartspectra/node-sdk-win32-${arch}/",  "to": "smartspectra/" }] },
    "linux": { "extraResources": [{ "from": "node_modules/@smartspectra/node-sdk-linux-${arch}/",  "to": "smartspectra/" }] }
  }
}
```

### electron-forge

```js
// forge.config.js
module.exports = {
  packagerConfig: {
    extraResource: [
      `node_modules/@smartspectra/node-sdk-${process.platform}-${process.arch}/`,
    ],
  },
};
```

> **Cross-builds:** `process.platform`/`process.arch` resolve at config-load
> time to the **host**, not the build target — so this single line is correct
> only for native (per-OS-CI) builds. To cross-build, switch on the target
> (`--platform`/`--arch` passed to `electron-forge package`) and emit the
> matching `node_modules/@smartspectra/node-sdk-<target>/` path.

### macOS code signing

The bundled `.dylib` files are ad-hoc signed so dyld will load them; for
distribution you'll want to re-sign with your own identity. With
electron-builder:

```jsonc
{
  "build": {
    "mac": {
      "hardenedRuntime": true,
      "entitlements": "build/entitlements.mac.plist",
      "extendInfo": { "NSCameraUsageDescription": "Vitals measurement" }
    }
  }
}
```

In `entitlements.mac.plist`, allow loading the bundled dylibs:

```xml
<key>com.apple.security.cs.disable-library-validation</key>
<true/>
```

Alternative: re-sign every `.dylib` under
`node_modules/@smartspectra/node-sdk-darwin-arm64/` with your own identity
before packaging (preferable for notarization-strict deployments).

### Windows code signing

Authenticode-sign each `.dll` under
`node_modules/@smartspectra/node-sdk-win32-x64/` alongside your app's main
executable. Windows resolves adjacent DLLs first, so
placing them in the same directory as `<your-app>.exe` is the simplest
layout.

### Linux

No signing required. The bundled `.so` files have `$ORIGIN` RPATHs so
they resolve siblings without any `LD_LIBRARY_PATH` plumbing.

**glibc floor — Ubuntu 22.04 (Jammy, `GLIBC_2.35`).** The runtime closure is
built on a Jammy base, so a packaged app (e.g. an AppImage) runs on Ubuntu
22.04 and any newer distribution. glibc and the C++ runtime come from the
host system — they are not vendored in the platform package.

## Logging

SDK log verbosity defaults to warnings and errors only. To change it, pass
`logLevel` in the SDK options:

```js
const { SmartSpectraSDK, SmartSpectraLogLevel } = require('@smartspectra/node-sdk');

const sdk = new SmartSpectraSDK({
    apiKey: '...',
    logLevel: SmartSpectraLogLevel.kInfo,
});
```

Levels are cumulative — `kDebug`, `kInfo`, `kWarning` (default), `kError`,
`kNone`. `kDebug` cannot restore debug-only statements compiled out of the
release engine binary.

## Performance notes

- koffi adds ~100 ns per FFI call — negligible for `sendFrame()` at 30 fps.
- SDK callbacks arrive on worker threads; koffi marshals them onto the V8
  event loop, so listeners run on the main thread.
- In Electron, the renderer-side SDK (`@smartspectra/node-sdk/renderer`)
  captures frames in the renderer and ships them to the main process —
  simplest to wire and fine for typical use. For the lowest latency at high
  resolution, capture in the main process instead (`desktopCapturer` or an
  off-screen renderer), since renderer→main IPC adds frame-time latency that
  scales with resolution.

## Troubleshooting

| Symptom | Likely cause | Fix |
| --- | --- | --- |
| `the native runtime package "@smartspectra/node-sdk-<plat>-<arch>" is not installed` on require | platform unsupported, or a partial/offline install dropped the dependency | Confirm your platform is supported, then re-run `npm install` |
| `Cannot open shared object file` / `LoadLibrary failed` on require | platform package present but its bundled closure is incomplete or corrupt | Reinstall the platform package (`npm install`) |
| `kAuthenticationFailed` | API key issue | Check the key + the keychain entitlement on macOS |
| `kNonMonotonicTimestamp` | Wall-clock timestamps | Use `process.hrtime.bigint() / 1000n` (monotonic) |

## Support

- Docs site: <https://presagetech.com/docs/smartspectra-sdk/nodejs>
- GitHub issues: <https://github.com/Presage-Security/SmartSpectra/issues>
- Email: <support@presagetech.com>
