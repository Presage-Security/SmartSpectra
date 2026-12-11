---
title: Troubleshooting LLM Insights Errors
description: The two LLM Insights error surfaces, common failure modes, retry guidance, and how to surface errors in your UI.
---

# LLM Insights: Error Handling & Troubleshooting

LLM Insights can fail in two distinct places, and telling them apart is the key
to handling them correctly. This page covers the two error surfaces, the common
failure modes and which surface each shows up on, how to retry, and how to
surface errors in your UI. For the feature itself — concepts, the
request/response model, configuration, and privacy — see the
[LLM Insights overview](index.md).

## The two error surfaces

| Surface | When | Meaning | Delivered as |
| --- | --- | --- | --- |
| **1. Request failed to send** | Synchronously, from the request call | The request never left the device | A non-OK status / thrown error from `RequestInsight` |
| **2. Response carries an error** | Asynchronously, on the response sink | The dispatched request or response could not be completed | An `Insight` with `error` set instead of `analysis` |

> **A successful request call does not mean the insight was delivered.** The
> network request is asynchronous: `RequestInsight` returns as soon as the request
> is *enqueued*, not when the server replies. Failures after dispatch on the
> wire — connectivity, timeouts, rate limits, server errors — come back later
> on **Surface 2**, not from the request call.

### Surface 1 — the request failed to send

This surface is synchronous and local: the request was rejected before it was
dispatched, so no response will ever arrive for it. In the C++ SDK the call
returns a `SmartSpectraError`; the exact codes are:

- **`kInvalidState`** — there is no active session. Call `Start()` first (or the
  session was already stopped).
- **`kProcessingFailed`** — the request could not be dispatched. Causes: the
  prompt exceeds the **2048-byte** size limit (see
  [Writing prompts](writing-prompts.md#keep-in-mind)); no response sink was
  registered before requesting; the SDK could not reach the server to establish
  the session (this is the one case where a *network* failure surfaces
  synchronously); or the session is shutting down.

How each platform reports a failed request:

| Platform | Mechanism |
| --- | --- |
| [C++](../../cpp/docs/llm-insights.md) | `RequestInsight` returns `SmartSpectraError` — check `err.ok()`, read `err.FullMessage()` |
| [Android](../../android/docs/llm-insights.md) | `requestInsight` throws — wrap in `runCatching { … }.onFailure { … }` |
| [Swift](../../swift/docs/llm-insights.md) | `requestInsight(_:) throws` — use `do { try … } catch { … }` |
| [Node.js](../../nodejs/docs/llm-insights.md) | `requestInsight` throws — use `try { … } catch { … }` |

### Surface 2 — the response carries an error

This surface is asynchronous: the request was sent and the reply arrived on your
response sink, but it carries an `error` message instead of `analysis`. The
`analysis` and `error` fields are a `result` oneof; branch on which is present
and handle an absent result defensively. Network and HTTP failures are reported
as the generic message `Insights request failed`. The SDK does not expose the
HTTP status or transport details through this field; do not parse it to classify
authentication, quota, or transient failures.

How each platform reports a response-level error:

| Platform | Mechanism |
| --- | --- |
| [C++](../../cpp/docs/llm-insights.md) | `insight.has_error()` → `insight.error()` |
| [Android](../../android/docs/llm-insights.md) | `insight.hasError()` → `insight.error` |
| [Swift](../../swift/docs/llm-insights.md) | `insight.result` → `.error(String)` (or `insight.error`) |
| [Node.js](../../nodejs/docs/llm-insights.md) | decode the buffer → `insight.error` (the `result` oneof) |

### A third outcome: no response at all

A request can also produce **no response** — the sink is simply never called.
This is not an error; it is how the service signals "nothing to analyze" (for
example, when a session has already produced its analysis and a further request
adds nothing). Because there is no callback and no error, your UI must not wait
forever — see
[Retry patterns and best practices](#retry-patterns-and-best-practices).

## Response error status codes

The public `Insight.error` does **not** expose HTTP status codes. Your app cannot
distinguish a server `401`, `429`, or `503` by parsing this string. Use typed SDK
session errors when available and check credentials, account access, and credits
in the [Developer Admin Portal](https://physiology.presagetech.com/auth/login).

For an otherwise healthy session, offer a bounded retry with backoff. If errors
persist, stop retrying and show a recovery action or contact support. An error
such as `No analysis in server response` is also delivered asynchronously;
a null or absent insight from the service produces no callback instead.

## Common failure modes

| Failure mode | Surface | What you observe | What to do |
| --- | --- | --- | --- |
| No active session | 1 | `kInvalidState` / thrown | `Start()` a session before requesting |
| Prompt exceeds the size limit | 1 | `kProcessingFailed` / thrown | Shorten the prompt to **≤ 2048 bytes** (see [Writing prompts](writing-prompts.md#keep-in-mind)) |
| No response sink registered | 1 | `kProcessingFailed` / thrown | Register the sink **before** the first request |
| Can't reach server to establish the session | 1 | `kProcessingFailed` / thrown | Check connectivity and API key; safe to retry |
| Network or HTTP failure | 2 | Generic `Insights request failed` error | Check session/account state; use bounded retries (see below) |
| No new measurements available | neither | On-demand request is sent prompt-only | Wait for new stable measurements before requesting again |
| Nothing to analyze | neither | Sink is never called | Use a UI timeout (below); don't block indefinitely |

## Retry patterns and best practices

**The SDK does not retry insight dispatches** — there is no automatic retry or
backoff. Retrying is your application's responsibility, and the right policy
depends on the surface:

- **Surface 1, `kInvalidState`** — do **not** retry blindly. Ensure a session is
  running (`Start()`) and only then request. Retrying against a stopped session
  will just fail again.
- **Surface 1, `kProcessingFailed`** — check the **2048-byte** prompt limit,
  response-sink registration, session state, and connectivity before retrying.
  An oversized prompt will not succeed unchanged.
- **Surface 2** — check typed session errors and your account state where
  available. Offer a small, bounded number of retries with exponential backoff;
  do not retry indefinitely or infer retryability from the generic error text.
  Fix invalid credentials or exhausted credits before another request.

Additional practices:

- **Debounce user-triggered requests.** Disable the trigger (button, etc.) while
  a request is pending, since rapid back-to-back requests are all sent — and
  repeated requests within a single session may not each produce a reply, so
  extra requests can waste quota without adding analyses.
- **Always set a UI timeout.** A request can produce no response at all (the
  "nothing to analyze" outcome above). A "nothing to analyze" result never calls back — so add your
  own pending-state timeout and clear the spinner.
- **Correlate with the request ID.** Match the `request_id` on each `Insight`
  against the ID returned by your request so a late or failed reply updates the
  right pending item (and so you can ignore auto-fired vitals, which won't match
  a request you made).

## Surfacing errors in your UI

Two reference C++ samples show both surfaces end to end. Use them as templates:

- **`smartspectra/cpp/samples/insights_example/main.cc`** — a minimal OpenCV
  app. It renders *something* for every outcome: `[request failed] <message>`
  when the request call fails (Surface 1), `[error] <message>` when a response
  carries an error (Surface 2), `[empty response]` when a reply has neither
  field set, and a `[waiting for response…]` placeholder while a request is in
  flight. Handling all outcomes — including the empty one — is the pattern to
  copy.
- **`smartspectra/cpp/samples/winui3_example/`** (see
  `SmartSpectraWinUI/MainWindow.xaml.cpp`) — a production-shaped WinUI 3 app. It
  maps typed error codes to friendly strings (for example, authentication →
  "Authentication failed. Check your API key.", credits → "Account credits
  exhausted.", network → "Network issue — please try again."), disables the
  "Ask AI" button and shows "Analyzing…" while a request is pending, and
  re-enables it when a response or a synchronous failure arrives.

Distilling both into a checklist:

- **Map error codes/messages to friendly strings** for the user; keep the raw
  message in your logs.
- **Show a pending state** and **disable the trigger** while a request is in
  flight.
- **Re-enable and clear the pending state on *every* terminal outcome** —
  success, error, **and an empty/absent response.** If you only clear it on
  success and error, a "nothing to analyze" reply leaves your control stuck.
- **Add a timeout** for the no-response case so the UI recovers on its own.
- **Marshal UI updates onto the UI thread.** In C++ the insight callback runs on
  a **background thread**; Swift delivers on the main actor and Android on the
  main thread, but if you fan out to your own handlers, keep UI writes on the UI
  thread.

## Common symptoms and fixes

### `RequestInsight` returns `kInvalidState` (or the call throws immediately)

The session isn't running. Call `Start()` and wait for the session to be active
before requesting.

---

### `RequestInsight` returns `kProcessingFailed` (or the call throws immediately)

Check that the prompt is at most **2048 bytes**, a response sink is registered,
and the session is active. Verify network connectivity and that your API key is
valid before retrying. A stopped session or oversized prompt needs correction.

---

### A response's `error` says `Insights request failed`

This message covers network and HTTP failures without exposing their status.
Check session errors, connectivity, and account access; use bounded retries as
described in [Retry patterns and best practices](#retry-patterns-and-best-practices).

---

### No insight ever arrives

Confirm that the response sink was registered before starting and that the session
is producing stable measurements. Initial pulse readings typically need about
12 seconds, but that does not guarantee an insight. The service can also return
no result, in which case no callback arrives. Always back a pending request with
a UI timeout, and surface session errors instead of assuming silence is benign.

> **Important:** LLM Insights are generated by a large language model and can be inaccurate, incomplete, or misleading — language models sometimes produce confident but false statements ("hallucinations"). Treat every insight as general wellness information, not medical advice, and confirm anything important before acting on it. The SDK metrics themselves are offered for general wellness and informational purposes only; they have not been cleared by the FDA and may not be used for medical diagnosis or treatment.

## Getting Help

- Email: [support@presagetech.com](mailto:support@presagetech.com)
- [Submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues)
- [Docs and FAQ](https://presagetech.com/docs/smartspectra-sdk)
- [Developer Admin Portal](https://physiology.presagetech.com/auth/login)
