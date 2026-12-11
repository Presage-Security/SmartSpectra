# Minimal Android Sample

Set your SmartSpectra API key directly in `MainActivity.kt`:

```kotlin
private val apiKey = "YOUR_API_KEY"
```

Obtain a key from <https://physiology.presagetech.com/auth/login>.

While stopped, tap **Select camera** to discover cameras by name, facing, and ID.
Choose a device for the next measurement, **Default** for automatic selection,
or **Refresh** to discover cameras again. The SDK retains the selection across
stop/start/reset. Discovery requires no API key; starting a measurement does.
The picker is available in portrait and landscape and is disabled while processing.
After a failed Start, **Select camera** first stops the failed session, then opens
the list so you can choose another camera and try again.

While measuring, each requested metric's status (state, progress, and the hint to
act on, or why it failed) is listed above the controls. Turn on **Request BMI**
before Start for one body-mass index estimate; once it is done, BMI's line shows it
as a whole number with its confidence, for example "27 kg/m² (confidence 57/100)".

Build and install from the `android/` directory. The `external` flavor uses the
stable SDK from Maven Central; use `assembleRcDebug` / `installRcDebug` for the
current release candidate:

```bash
./gradlew :samples:minimal-app:assembleExternalDebug
./gradlew :samples:minimal-app:installExternalDebug
```
