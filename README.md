# Zero Chorus (iOS and macOS AUv3)

Source code for **Zero Chorus**, an Audio Unit v3 (effect) app by [Blamsoft, Inc.](https://blamsoft.com), released under the MIT license.

Zero Chorus is the chorus effect from Blamsoft's Zero Hybrid Synthesizer as an Audio Unit v3 extension for iOS and macOS.

Load **Zero Chorus** as an AUv3 plug-in inside a host. The containing app installs the plug-in; it is not the effect by itself. On iOS, open it from GarageBand or AUM. On macOS, open it from GarageBand or Logic Pro.

- Audio Unit component (type / subtype / manufacturer): `aufx / fltr / BLAM`
- iOS bundle IDs: `com.blamsoft.ZeroChorus`, `com.blamsoft.ZeroChorus.AppExtension` (App Store Connect app `1056863629`)
- macOS bundle IDs: `com.blamsoft.ZeroChorusMac`, `com.blamsoft.ZeroChorusMac.AppExtension` (App Store Connect app id looked up for that bundle id, SKU `ZeroChorusMac`)
- iOS marketing version: `1.2.1` (build 3)
- macOS marketing version: `1.0` (build 1)

## License

Blamsoft's code in this repository is released under the [MIT License](LICENSE). The Blamsoft name and logos are trademarks of Blamsoft, Inc.; the license covers the code, not the trademarks.

### Third-party code and notices
- Several files come from Apple's **AudioUnitV3Example** sample code (for example the `AUv3Host` app, `Utility/SimplePlayEngine.swift`, `DSPKernel.hpp/.mm`, `BufferedAudioBus.hpp` and `ParameterRamper.hpp`). They are used under Apple's sample code license, which is kept in `ZeroChorus/AudioUnit/LICENSE.txt` together with Apple's original `ZeroChorus/AudioUnit/README.md`. The MIT license in this repository covers Blamsoft's own code; Apple's notice applies to Apple's code.
- `JukeboxTypes.h` in this project is a small Blamsoft-written header (a few typedefs, "Created by Andrew John Best") so the DSP code shared with the Rack Extension compiles without the Reason SDK. It is not a Reason Studios SDK file.
- `CircularSlider.swift` (the rotary knob control in the framework) is third-party tutorial code by Yari D'areglia (based on his "BWCircularSlider" tutorial). It is **not covered by the MIT license** in this repository and keeps its original notice ("Copyright (c) 2014 Yari D'areglia. All rights reserved."), which is left unchanged in the file.
- `Utility/drumLoop.caf` is the test loop from Apple's AudioUnitV3Example sample code, covered by the Apple notice in `ZeroChorus/AudioUnit/LICENSE.txt`.

## Repository layout

The layout mirrors Blamsoft's internal source tree, so the relative paths inside the Xcode project keep working.

```
ZeroChorus/AudioUnit/ZeroFXChorus.xcodeproj   Xcode project (iOS app, iOS extension, shared DSP, macOS app, macOS extension)
ZeroChorus/AudioUnit/ZeroFXChorusApp/            containing iOS app (includes the PDF user manual)
ZeroChorus/AudioUnit/ZeroFXChorusAppExtension/   the iOS Audio Unit app extension
ZeroChorus/AudioUnit/ZeroFXChorusFramework/   shared Audio Unit, DSP kernel and DSP code (iOS and macOS compile these same files)
ZeroChorus/AudioUnit/ZeroChorusMac/            native macOS app that contains the Audio Unit
ZeroChorus/AudioUnit/ZeroChorusMacExtension/   macOS Audio Unit extension (factory only; DSP stays in the shared sources)
ZeroChorus/AudioUnit/AUv3Host/            Apple's sample Audio Unit host, used for testing
ZeroChorus/AudioUnit/Utility/             SimplePlayEngine (Apple sample code)
```

## Building

No proprietary SDK is needed: the project uses only Apple's iOS and macOS SDKs (AudioToolbox, AVFoundation, CoreAudioKit).

1. Open `ZeroChorus/AudioUnit/ZeroFXChorus.xcodeproj` in Xcode on a Mac.
2. In Signing & Capabilities, choose your own development team for each target (the Release configuration used for TestFlight keeps Blamsoft's distribution settings), and change the `com.blamsoft.*` bundle IDs if you will sign the app yourself.
3. Build and run the **ZeroFXChorusApp** scheme on an iOS device or simulator. The app installs the Audio Unit. Load Zero Chorus as an AUv3 plug-in in GarageBand, AUM, or the included AUv3Host.
4. Build the **ZeroChorusMac** scheme for My Mac. It is a native macOS app (not Mac Catalyst) with bundle ID `com.blamsoft.ZeroChorusMac`. The Audio Unit extension is `com.blamsoft.ZeroChorusMac.AppExtension`. Both compile the same DSP and kernel sources as the iOS plug-in. The component type / subtype / manufacturer stays `aufx / fltr / BLAM`. The Mac window tells you to load the plug-in in GarageBand or Logic Pro.

The iOS deployment target is 13.0 and the macOS deployment target is 12.0. App Store Connect rejects an upload whose minimum iOS version is below 13.

Host-free DSP tests (odd block sizes, parameter automation, reset, state round-trip, sample rates, and factory presets) run with `bash tests/run_kernel_tests.sh` on Linux or macOS.

## What is not in this repository

- Code signing secrets: distribution certificates and the App Store Connect API key stay in GitHub Actions secrets and are not in this repository.
- Personal Xcode user data (`xcuserdata`), source art (Illustrator/Photoshop files), App Store marketing images, demo songs and business documents.

## Support and contributions

This code is published as-is, without warranty (see [LICENSE](LICENSE)). Questions: https://blamsoft.com
