---
name: using-smartspectra
description: Use when a developer wants to measure vitals (pulse, breathing, ...) from video with the SmartSpectra SDK — the API model, getting a key, choosing metrics, or integrating the SDK on any platform.
---

# Using the SmartSpectra SDK

## What it is

SmartSpectra (Presage Technologies) measures vitals — pulse, breathing, and more — from an
ordinary camera or a recorded video. For integration steps, see the
[LLM Insights API](https://presagetech.com/docs/smartspectra-sdk/llm-insights)
and [how to turn off telemetry](https://presagetech.com/docs/smartspectra-sdk/telemetry-and-privacy#turning-it-off).
For data handling, refer to the SmartSpectra SDK Privacy Policy on
[measurements and Insights (§4.2)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-2),
[usage records and telemetry (§4.4)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-4),
[AI Insights (§7)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-7), and
[retention (§10.1)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-10-1).

The SDK exposes one language-agnostic metrics payload and lifecycle across every binding — C++,
Swift/iOS, Kotlin/Android, and Node/TypeScript. Everything below applies no matter which binding
you use; only surface syntax differs (snake_case vs. camelCase, a callback setter vs. an
observable property).

## Get an API key

1. Register at <https://physiology.presagetech.com/auth/register> (or log in at
   `/auth/login` if you already have an account).
2. Copy the API key from the developer portal.
3. Make it available to your app — the conventional way is an environment variable:

   ```bash
   export SMARTSPECTRA_API_KEY="YOUR_API_KEY"
   ```

Treat the key as a secret: don't commit it, and avoid hardcoding it into an app binary you ship
to end users (an OAuth-backed flow is the production-grade alternative on mobile).

If the [SmartSpectra MCP server](https://presagetech.com/docs/smartspectra-sdk/mcp-server) is
connected, `api_keys.get` returns the developer's key from their account instead of a portal
visit, and `apps.register` + `apps.get_config` register an iOS/Android app ID and return the
portal page where the developer downloads its OAuth config file (the file itself is not
returned).

## The lifecycle (same shape on every binding)

Every SmartSpectra binding follows the same sequence:

1. **Create a config** and set:
   - `apiKey` — the key from above.
   - `requestedMetrics` — which metric groups to compute: `cardio`, `breathing`, and so on (see
     [Metrics vocabulary](#metrics-vocabulary) below). Request only what your app displays.
2. **Construct the SDK** from that config.
3. **Subscribe**, before starting, to the streams you care about:
   - **metrics** — the physiological payload, delivered continuously while running.
   - **validation status** — human-readable guidance when the input isn't good enough yet
     (face out of frame, poor lighting, frame rate too low, …).
   - **errors** — typed failures (invalid key, camera unavailable, network failure, …).
4. **Choose an input source** — camera, file, or caller-supplied frames
   (see [Input](#input-camera-file-or-custom-frames) below).
5. **`start()`** begins capture and processing. **`stop()`** ends the session cleanly.
   **`reset()`** tears down and rebuilds the SDK's internal pipeline — use it to recover
   after the SDK reports an unrecoverable error state, since it's more expensive than `start()`.
   For a normal fresh run after a clean `stop()`, just call `start()` again — it reuses the
   existing graph.

That's the whole surface — no pause/resume, and no manual frame-pump loop for the built-in
camera/file sources.

## Metrics vocabulary

Metrics are grouped; request a group on the config, then read that group's fields from the
payload your metrics subscription receives. The groups and what each carries:

- **`cardio`** — pulse rate, a relative arterial-pressure waveform (a *shape*, not a calibrated
  blood-pressure reading), and heart-rate variability (e.g. RMSSD/SDNN).
- **`breathing`** — its own group, not nested under cardio: breathing rate and chest/abdomen
  movement traces.
- **`face`** — landmarks, blinking, talking, and facial-expression detections.
- **`eda`** — an EDA Proxy trace in arbitrary units, not a calibrated skin-conductance
  measurement.

Breathing amplitude, apnea, respiratory line length, baseline, and inhale/exhale ratio are
**Unavailable**: the SDK does not produce them, and requesting any of them makes `start()` fail
with ConfigurationFailed. Do not request them.

The group names are the vocabulary you request; the field descriptions above are conceptual, not
literal accessors. The numeric fields — the rates and traces — arrive as a **repeated time-series
of samples**. Rate samples carry `value`, `confidence`, `stable`, and `timestamp`;
breathing traces have `value`, `stable`, and `timestamp` without a confidence field, and HRV
uses named statistics such as `rmssd` rather than `value`. For a current pulse reading, take
the **latest sample** and read its `value`. The exact
per-binding field names and accessor syntax are in the docs — read the platform's `metrics` page
and the payload schema at `.../docs/data-types` (see the reference section below).

Metrics you don't request, or aren't authorized for your key, are simply omitted from the
payload rather than raising an error. That's distinct from the authorization *request* itself
failing (for example, the network call that validates your key doesn't succeed) — that surfaces
as a `start()` error, not a silent omission. The exception is an Unavailable metric: requesting
one makes `start()` fail with ConfigurationFailed instead of being omitted.

## Input: camera, file, or custom frames

- **Camera** — the default and the real-world use case: a live webcam or front camera. A user
  sits in frame, well-lit and reasonably still.
- **Video file** — for automation, scripted demos, or headless runs: point the SDK at a recorded
  video instead of a live camera. Direct file playback is public on desktop (C++/Node);
  iOS file playback is testing-only.
- **Custom frames on iOS** — select `try sdk.useCustomInput()` while stopped, await
  `sdk.start()`, then submit app-owned `CVPixelBuffer` or `CMSampleBuffer` frames.
  Handle typed frame rejections. The app owns capture or decoding, buffer lifetime,
  orientation, and increasing timestamps. Handles survive stop/start/reset; selecting
  another source invalidates them. See the Swift `headless-mode` guide for the contract.

All sources feed the same metrics/validation/error subscriptions above — swapping the source
doesn't change how you consume output.

## Reference: read the live docs for specifics

The prose above is the durable mental model. For anything exact — signatures, config properties,
enum values, install/link steps, per-platform gotchas, OAuth setup, troubleshooting, or a
**complete working sample app** — **read the official docs at `presagetech.com/docs/smartspectra-sdk`.**
They track the shipped SDK and link the maintained per-platform sample apps; fetch the live page
rather than relying on memory or scaffolding an app from scratch, since the SDK evolves.

If the MCP server is connected, prefer its `docs.search` / `docs.read` tools over fetching the
URLs below — same docs, already indexed.

Every documentation page is available as **markdown** — append `.md` to its URL
(`…/docs/swift/metrics.md`). Prefer that over the HTML: it is the same content without the page
furniture, roughly a twentieth of the bytes.

1. **Start at the index:** fetch `https://presagetech.com/docs/smartspectra-sdk/llms.txt` — a plain-text
   list of every doc page with a one-line description, linking each page's markdown. Use it to
   find the page you need.
2. **Fetch that page**, e.g.
   `https://presagetech.com/docs/smartspectra-sdk/<platform>/<topic>.md`, where:
   - `platform` ∈ `android`, `swift` (iOS), `cpp` (Linux/macOS/Windows), `nodejs`.
   - `topic` ∈ `api-reference`, `metrics`, `option-1-api-key`, `option-2-oauth`,
     `troubleshooting`, `migration-guide`, `headless-mode` (availability varies by platform —
     the index lists what exists).
   - C++ install is under `cpp/linux/…`, `cpp/macos`, `cpp/windows/…`.
   - The complete runnable sample lives on the platform's **setup page** — the API-key/install
     page (`android/option-1-api-key`, `cpp/linux/…`).
3. **Whole corpus at once** (large — prefer a specific page):
   `https://presagetech.com/docs/smartspectra-sdk/llms-full.txt`.

Cross-cutting reference (platform-independent): `.../docs/data-types.md` (the payload schema).
