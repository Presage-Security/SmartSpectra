# SmartSpectra SwiftUI macOS Example

This example is a native macOS SwiftUI app that can be opened and built directly in Xcode. It links against the SmartSpectra C++ SDK installed through Homebrew.

The app shows a live camera preview, validation status, breathing metrics, cardio metrics, and trend traces.

## Quick Start

### 1. Install the SDK

Stable:

```sh
brew tap presage/smartspectra https://github.com/Presage-Security/homebrew-smartspectra
brew install presage/smartspectra/smartspectra
```

Release candidate:

```sh
brew tap presage/smartspectra https://github.com/Presage-Security/homebrew-smartspectra
brew install presage/smartspectra/smartspectra-rc
```

If the stable `smartspectra` formula is already installed, unlink it first; see [Troubleshooting](#brew-install-presagesmartspectrasmartspectra-rc-fails-because-smartspectra-is-already-linked).

### 2. Verify the local runtime setup

Before first run, check the SDK and runtime setup:

```sh
./scripts/check-requirements.sh
```

Follow any instructions it prints before opening Xcode.

### 3. Open the sample in Xcode

From this directory, run:

```sh
open smartspectra_swift_ui.xcodeproj
```

Stable sample source:

- [main branch sample](https://github.com/Presage-Security/SmartSpectra/tree/main/cpp/samples/macos_swiftui_example)

RC sample source:

- [rc branch sample](https://github.com/Presage-Security/SmartSpectra/tree/rc/cpp/samples/macos_swiftui_example)

Then select the app target and set Signing & Capabilities:

```text
Team = your Apple Development team
Bundle Identifier = your unique bundle identifier
```

After selecting the app target, use this `Signing & Capabilities` view:

![Signing & Capabilities view showing where Xcode exposes the Bundle Identifier for the Application ID and the signing identity used to look up the Organization ID](../../docs/images/macos-xcode-signing-source.png)

### 4. Run the app

Enter `SMARTSPECTRA_API_KEY` in the app and press Start. On first launch, allow camera access when macOS prompts.

Use **Select Camera** before starting to discover the cameras visible to the SDK.
The picker shows each camera's name, facing (which may be unknown on macOS), and
opaque ID. Choose **Default** to use the SDK's preferred camera, or select a
specific camera. **Refresh** updates the list after connecting or disconnecting a
camera. Discovery does not require an API key or start capture.

Selection is disabled during a session and becomes available after Stop or a
failed start. The choice survives Stop/Start and Refresh; a disconnected selected
camera causes Start to fail instead of falling back to another device.

## Requirements

- macOS with Xcode installed.
- SmartSpectra SDK installed through Homebrew.
- Apple Development signing in Xcode.
- A SmartSpectra API key.

This SDK build requires macOS 14.0 or newer at runtime.

The app must be signed with an Apple Development identity because SmartSpectra stores SDK state in Keychain. An ad-hoc signed app can launch, but Keychain writes fail with `-34018`.

## Xcode Setup

The project uses:

- Xcode Build Settings for the Homebrew prefix, SDK path, include paths, library paths, linker inputs, and deployment target.
- Xcode Signing & Capabilities for the Apple Development team and bundle identifier.
- `swift_ui/Info.plist` for macOS app metadata and camera permission text.
- `smartspectra_swift_ui.entitlements` for Keychain access.

### Build Settings

Select the `smartspectra_swift_ui` project, open Build Settings, and search for these user-defined settings:

```text
HOMEBREW_PREFIX = /opt/homebrew
SMARTSPECTRA_SDK_ROOT = $(HOMEBREW_PREFIX)
```

If Homebrew is installed somewhere else, set `HOMEBREW_PREFIX` to the output of:

```sh
brew --prefix
```

The project derives these paths from those values:

```text
SMARTSPECTRA_LIB_DIR = $(SMARTSPECTRA_SDK_ROOT)/lib
SMARTSPECTRA_INCLUDE_DIR = $(SMARTSPECTRA_SDK_ROOT)/include
SMARTSPECTRA_INTERFACE_INCLUDE_DIR = $(SMARTSPECTRA_SDK_ROOT)/include/smartspectra/interface
```

The `Validate Setup` build phase checks the SDK header, SDK library, SDK protobuf runtime, and interface headers before compilation. If Xcode reports that SmartSpectra cannot be found, fix `HOMEBREW_PREFIX` first.

### Signing

Select the `smartspectra_swift_ui` target, open Signing & Capabilities, and set:

```text
Team = your Apple Development team
Bundle Identifier = a unique bundle identifier for your machine or organization
```

The checked-in project intentionally does not hard-code a development team. To find your Team ID:

1. Open `Xcode > Settings > Accounts`.
2. Select your Apple ID.
3. Select the team you want to use.
4. Read the `Team ID` value shown in the team details.

You can also read it from your signing certificate in Terminal:

```sh
security find-certificate -a -c "Apple Development" -p |
  awk '/BEGIN CERT/{c=""} {c=c $0 "\n"} /END CERT/{printf "%s", c | "openssl x509 -noout -subject -enddate"; close("openssl x509 -noout -subject -enddate")}'
```

Each Apple Development certificate prints a `subject` line and a `notAfter` expiry date. In the `subject`, the 10-character `OU` value is the Team ID and `O` is the team name. Use the `OU` of a certificate that has not expired, for the team you want to sign with. The ID in parentheses at the end of an identity name identifies you as a team member, not the team.

`smartspectra_swift_ui.entitlements` is already assigned as the app's entitlements file.

## Command-Line Build

From this directory, provide your Apple Developer Team ID:

```sh
xcodebuild \
  -project smartspectra_swift_ui.xcodeproj \
  -scheme smartspectra_swift_ui \
  -configuration Debug \
  -destination 'platform=macOS' \
  -derivedDataPath build_xcode \
  -allowProvisioningUpdates \
  HOMEBREW_PREFIX="$(brew --prefix)" \
  SMARTSPECTRA_SDK_ROOT="$(brew --prefix)" \
  SMARTSPECTRA_DEVELOPMENT_TEAM=<team-id> \
  build
```

Add `SMARTSPECTRA_BUNDLE_IDENTIFIER=<bundle-id>` to override the bundle identifier.

## Requirements Script

The helper script checks the SDK installation and code-signing setup:

```sh
./scripts/check-requirements.sh
```

## Troubleshooting

### `SmartSpectra SDK not found` or `SmartSpectra SDK is incomplete`

Confirm that Homebrew contains the SDK files:

```sh
test -f "$(brew --prefix)/include/smartspectra/smartspectra.h"
test -d "$(brew --prefix)/include/smartspectra/interface"
test -f "$(brew --prefix)/lib/libsmartspectra.dylib"
test -f "$(brew --prefix)/lib/libSmartSpectra_Protobuf_protobuf.a"
```

In Xcode, confirm:

```text
HOMEBREW_PREFIX = <output of brew --prefix>
SMARTSPECTRA_SDK_ROOT = $(HOMEBREW_PREFIX)
```

### `Signing Team is not set`

Select the app target, open Signing & Capabilities, and choose your Apple Development team. For command-line builds, pass `SMARTSPECTRA_DEVELOPMENT_TEAM=<team-id>` to `xcodebuild` as shown in [Command-Line Build](#command-line-build).

### `brew install presage/smartspectra/smartspectra-rc` fails because `smartspectra` is already linked

Unlink the stable formula, then retry the RC install:

```sh
brew unlink smartspectra
brew install presage/smartspectra/smartspectra-rc
```

### Missing SDK files

Run the diagnostic script:

```sh
./scripts/check-requirements.sh
```

If required SDK files are missing, reinstall and link the formula you selected: `brew reinstall presage/smartspectra/smartspectra && brew link presage/smartspectra/smartspectra` for stable, or the same with `smartspectra-rc` for release candidates. A reinstall keeps an unlinked formula unlinked, so the `brew link` is needed.

### `Store keychain item 'emd.state.v1' failed: A required entitlement isn't present. (-34018)`

The app was not signed with a real Apple Development profile. In Xcode, check the app target's Signing & Capabilities settings and make sure the Team is set.

Then verify the entitlements include:

```text
com.apple.application-identifier = <team-id>.<bundle-id>
com.apple.developer.team-identifier = <team-id>
keychain-access-groups = <team-id>.*
```

### Metrics do not appear immediately

Keep the subject still and centered in the camera preview until validation reports that recording is OK.
