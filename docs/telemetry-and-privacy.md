---
title: SDK Telemetry & Privacy
description: Turn off SmartSpectra SDK telemetry for measurement sessions and device readiness checks on Android, iOS, Node.js, C++, and .NET. Find the SDK Privacy Policy for telemetry and automatic Insights.
---

# SDK Telemetry & Privacy

Telemetry is on by default for measurement sessions and device readiness
checks. Turning it off does not disable [LLM Insights](llm-insights/index.md).

## Turning it off

Set the option for your platform before starting a measurement or running a
device readiness check.

| Platform | How to disable telemetry |
| --- | --- |
| Android (Kotlin) | Set `sdk.config.enableTelemetry = false`. |
| iOS (Swift) | Set `sdk.config.enableTelemetry = false`. |
| Node.js and Electron | Pass `enableTelemetry: false` to the `SmartSpectraSDK` constructor. |
| C++ | Set `config.enable_telemetry = false` on `SmartSpectraConfig` before constructing `SmartSpectra`. |
| .NET (Windows) | Set `config.EnableTelemetry = false` on `SmartSpectraConfig` before calling `SmartSpectraSession.Create(config)`. |

## SDK Privacy Policy

See the SmartSpectra SDK Privacy Policy for
[usage records and telemetry (§4.4)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-4),
[measurements and Insights (§4.2)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-2),
[AI Insights (§7)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-7), and
[retention (§10.1)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-10-1).
