# SmartSpectra .NET WinUI sample

A minimal **WinUI 3 / .NET 8** desktop app that consumes the **published
`SmartSpectra.Net` NuGet package** to run a **live on-device physiology
measurement from the webcam**. It is the .NET analog of the Node/Electron
quickstart: rather than processing a recorded file, it captures camera frames
and streams them into the SDK in real time.

Unlike the C++ `winui3_example` (which builds against an unzipped SDK via
`SmartSpectraSdkDir`), this sample pulls the SDK straight from the public
NuGet feed via a `<PackageReference>` — the same way an external .NET consumer
would. The package's MSBuild targets copy the native runtime DLLs
(`smartspectra.dll`, `smartspectra_capi.dll`, `opencv_world*.dll`) next to the
app automatically, so there is no manual `PATH`/xcopy step.

## Prerequisites

- Windows 10 (1809+) or Windows 11, **x64**
- .NET 8 SDK (or newer)
- A webcam, with camera access allowed for desktop apps
  (Settings → Privacy & security → Camera)
- A SmartSpectra API key

## Build & run

Use the sample from the Git tag for your SDK version. The project pins the
matching `SmartSpectra.Net` package, including on release candidates.
[`nuget.config`](nuget.config) includes both Presage feeds and nuget.org.

```powershell
# From this directory:
dotnet build -c Release

# Run
dotnet run -c Release
```

Then in the app: paste your API key and click **Start**. The webcam preview
appears; keep your face centered and hold still. Status and validation hints
update live, and the pulse / breathing-rate cards fill in as the measurement
progresses. Each requested metric's status (state, progress, and the hint to
act on, or why it failed) is listed below the cards. Tick **Request BMI** before
Start for one body-mass index estimate, shown as a whole number with its confidence,
for example "27 kg/m² (confidence 57/100)". Click **Stop** to end.

To test a different compatible package, pass `-p:SmartSpectraNetVersion=<version>`
to both commands. Older releases may lack APIs used by this sample.

## What this exercises

`SmartSpectraSession.Create` → subscribe to `StatusChanged`, `ValidationChanged`,
`MetricsReceived`, `MetricStatusChanged`, `ErrorOccurred` → `StartCustom` → push webcam frames with
`SendFrame` → `Stop`/`Wait`/`Dispose`. Frames come from a WinRT
`MediaFrameReader` (BGRA8), so there are no extra capture dependencies. See
[`MainWindow.xaml.cs`](MainWindow.xaml.cs).
