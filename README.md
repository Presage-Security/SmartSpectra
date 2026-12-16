# SmartSpectra SDK

This repository hosts SmartSpectra SDK from PresageTech for measuring vitals
such as pulse, breathing, and more using a camera. The SDK supports Android,
iOS, Node.js and Electron, C++ for Windows, macOS, and Linux, and .NET for
Windows (experimental).

## Table of Contents

- [SmartSpectra SDK](#smartspectra-sdk)
  - [Getting Started](#getting-started)
  - [Build with an AI Assistant](#build-with-an-ai-assistant)
  - [Features](#features)
  - [Model Cards and Limitations](#model-cards-and-limitations)
  - [Telemetry and Privacy](#telemetry-and-privacy)
  - [Authentication](#authentication)
  - [Platform-Specific Guides](#platform-specific-guides)
    - [Android](#android)
    - [iOS](#ios)
    - [Node.js and Electron](#nodejs-and-electron)
    - [Windows / Mac / Linux (C++)](#windows--mac--linux-c)
    - [Windows (.NET, experimental)](#windows-net-experimental)
  - [Bugs & Troubleshooting](#bugs--troubleshooting)

## Getting Started

To get started, follow the instructions for one of our currently supported platforms. Each platform has its own integration guide and example applications to help you get up and running quickly.
Documentation is available at <https://presagetech.com/docs/smartspectra-sdk>.

## Build with an AI Assistant

This repo ships `using-smartspectra`, an [Agent Skill](https://agentskills.io) that teaches an AI coding assistant how to build apps with the SDK. The same skill works in both Claude Code and OpenAI Codex:

- **Claude Code:** `/plugin marketplace add Presage-Security/SmartSpectra`, then `/plugin install smartspectra-sdk@smartspectra`
- **Codex:** `$skill-installer Presage-Security/SmartSpectra/.agents/skills/using-smartspectra`

Then ask your assistant to build with SmartSpectra. Full guide: [docs/agent-skill.md](docs/agent-skill.md).

Presage also hosts an MCP (Model Context Protocol) server at `https://mcp.presagetech.com/mcp`. Connect it and your assistant can work with your developer account directly — fetch or rotate your API key, register an iOS or Android app ID and point you to the portal page that downloads its OAuth config file, and check your plan and credits. Setup: [docs/mcp-server.md](docs/mcp-server.md).

## Features

- **Cardiac Waveform**  
  Real-time pulse pleth waveform supporting calculation of pulse rate and heart rate variability.

- **Breathing Waveform**  
  Real-time breathing waveform supporting biofeedback and breathing rate.

- **Face Analysis**
  Supporting face-point analysis, iris tracking, blinking detection, talking detection, and facial expression classification.

- **Relative Arterial Pressure Waveform**
  Relative arterial pressure waveform shape. This is not a blood pressure
  measurement and cannot estimate systolic or diastolic pressure.

- **Integrated Quality Control**  
  Confidence and stability metrics providing insight into the confidence in the signal. User feedback on imaging conditions to support successful use.

- **Camera Selection**  
  Discover and select cameras by facing or ID on Android, iOS, Node.js, and C++.

- **Caller-owned Video**
  Submit frames from your own camera or decoder with the Android, Swift,
  Node.js, C++, or .NET custom-input API.

- **LLM Insights**  
  [Receive automatic Insights and request an insight with a prompt](docs/llm-insights/index.md).

## Model Cards and Limitations

Model cards include:

- Relative arterial pressure waveform
- Heart rate variability
- Pulse rate
- Face analysis
- Breathing rate
- Upper and lower breathing waveforms

Review the [SmartSpectra model cards and limitations](docs/model-cards-and-limitations.md) for metric-specific operating ranges, validation notes, and known limitations.

## Telemetry and Privacy

Telemetry is on by default. See [how to turn off telemetry](docs/telemetry-and-privacy.md#turning-it-off)
for your platform. This setting does not disable Insights.

See the SmartSpectra SDK Privacy Policy for
[measurements and Insights (§4.2)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-2),
[usage records and telemetry (§4.4)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-4-4),
[AI Insights (§7)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-7), and
[retention (§10.1)](https://presagetech.com/legal/privacy-policy/#sdk-privacy-policy-10-1).

## Authentication

- We support API key authentication for Android, iOS, Node.js, C++, and .NET. We also support OAuth authentication for iOS and Android. See the platform-specific guides for setup instructions.
- Either path can be set up by an AI assistant instead of by hand — see [docs/mcp-server.md](docs/mcp-server.md).

## Platform-Specific Guides

### Android

For Android integration, refer to the [Android README](android/README.md). The guide includes:

![SmartSpectra Android quickstart demo](android/media/android-quickstart.gif)

- Prerequisites and setup instructions.
- Maven setup for stable releases, release candidates, and snapshots.
- Integration steps for your app.
- Example usage and troubleshooting tips.

### iOS

For iOS integration, refer to the [iOS README](swift/README.md). The guide includes:

![SmartSpectra iOS quickstart demo](swift/docs/ios-quickstart.gif)

- Prerequisites and setup instructions.
- Integration steps for your app using Swift Package Manager.
- Example usage and troubleshooting tips.

### Node.js and Electron

For Node.js and Electron integration, refer to the
[Node.js README](nodejs/README.md). The guide includes:

- Supported operating systems and Node.js versions.
- npm installation and runtime packaging instructions.
- Native camera, Electron renderer, and custom-input workflows.
- Example usage and troubleshooting tips.

### Windows / Mac / Linux (C++)

For C++ integration on Windows, macOS, and Linux, refer to the [C++ README](cpp/README.md). The guide includes:

![SmartSpectra C++ quickstart demo](cpp/docs/images/cpp-quickstart.gif)

- Supported systems and architectures.
- Installation via the prebuilt ZIP (Windows), Homebrew (macOS), or apt (Linux).
  Debian 13 / Trixie supports both `amd64` and `arm64`; follow the
  [Debian installation and quickstart guide](cpp/docs/linux/debian-13.md).
- Build instructions and example applications.
- A Linux redistribution path for bundling the published SDK tarball into your
  own `.deb`: [Redistribute SmartSpectra on Linux](docs/redistribute_smartspectra_on_linux.md).

### Windows (.NET, experimental)

For .NET 8 integration on Windows, refer to the [.NET README](windows/README.md). The guide includes:

- Installation of the `SmartSpectra.Net` NuGet package from the stable and release-candidate feeds.
- Video-file and custom-frame quickstarts.
- API reference, threading rules, and troubleshooting tips.
- A WinUI 3 webcam sample: [SmartSpectraDotNetWinUI](windows/samples/SmartSpectraDotNetWinUI).

## Bugs & Troubleshooting

For additional support, contact <support@presagetech.com> or [submit a GitHub issue](https://github.com/Presage-Security/SmartSpectra/issues).
