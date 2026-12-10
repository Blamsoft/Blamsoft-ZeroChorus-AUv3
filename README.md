# Zero Chorus (iOS AUv3)

Source code for **Zero Chorus**, an iOS Audio Unit v3 (effect) app by [Blamsoft, Inc.](https://blamsoft.com), released under the MIT license.

Zero Chorus is the chorus effect from Blamsoft's Zero Hybrid Synthesizer as an Audio Unit v3 extension for iOS.

- Audio Unit component (type / subtype / manufacturer, from `ZeroChorus/AudioUnit/ZeroFXChorusAppExtension/Info.plist`): `aufx / fltr / BLAM`
- Bundle IDs: `com.blamsoft.*` (see the Xcode project)
- Marketing version in the Xcode project: `1.2.0`

## License

Blamsoft's code in this repository is released under the [MIT License](LICENSE). The Blamsoft name and logos are trademarks of Blamsoft, Inc.; the license covers the code, not the trademarks.

### Third-party code and notices
- Several files come from Apple's **AudioUnitV3Example** sample code (for example the `AUv3Host` app, `Utility/SimplePlayEngine.swift`, `DSPKernel.hpp/.mm`, `BufferedAudioBus.hpp` and `ParameterRamper.hpp`). They are used under Apple's sample code license, which is kept in `ZeroChorus/AudioUnit/LICENSE.txt` together with Apple's original `ZeroChorus/AudioUnit/README.md`. The MIT license in this repository covers Blamsoft's own code; Apple's notice applies to Apple's code.
- `JukeboxTypes.h` in this project is a small Blamsoft-written header (a few typedefs, "Created by Andrew John Best") so the DSP code shared with the Rack Extension compiles without the Reason SDK. It is not a Reason Studios SDK file.
- `Utility/drumLoop.caf` is the test loop from Apple's AudioUnitV3Example sample code, covered by the Apple notice in `ZeroChorus/AudioUnit/LICENSE.txt`.

## Repository layout

The layout mirrors Blamsoft's internal source tree, so the relative paths inside the Xcode project keep working.

```
ZeroChorus/AudioUnit/ZeroFXChorus.xcodeproj   Xcode project (app, app extension, framework, AUv3Host test host)
ZeroChorus/AudioUnit/ZeroFXChorusApp/            containing iOS app (includes the PDF user manual)
ZeroChorus/AudioUnit/ZeroFXChorusAppExtension/   the Audio Unit app extension
ZeroChorus/AudioUnit/ZeroFXChorusFramework/   shared framework: Audio Unit, DSP kernel, DSP code and views
ZeroChorus/AudioUnit/AUv3Host/            Apple's sample Audio Unit host, used for testing
ZeroChorus/AudioUnit/Utility/             SimplePlayEngine (Apple sample code)
```

## Building

No proprietary SDK is needed: the project uses only Apple's iOS SDK (AudioToolbox, AVFoundation, CoreAudioKit, UIKit).

1. Open `ZeroChorus/AudioUnit/ZeroFXChorus.xcodeproj` in Xcode on a Mac.
2. Add a `CircularSlider.swift` implementation to the framework target (see "What is not in this repository").
3. In Signing & Capabilities, choose your own development team for each target (the original team ID was removed), and change the `com.blamsoft.*` bundle IDs if you will sign the app yourself.
4. Build and run the app scheme on an iOS device or simulator. The app registers the Audio Unit; Audio Unit hosts such as GarageBand, AUM or the included AUv3Host can then load it.

The project was last set up for iOS deployment targets 10.0 and 12.0, so a current Xcode may ask to update project settings.

## What is not in this repository

- `CircularSlider.swift` (the rotary knob control). It is based on Yari D'areglia's "BWCircularSlider" tutorial code, which is marked "All rights reserved" and has no open-source license, so it was left out. To build, add your own rotary knob control to the framework target: a `UIControl` subclass with the class name(s) and properties that the storyboards and view controllers use (`CircularSlider`, and in some projects `BWCircularSlider`).
- Code signing settings: the Apple developer team ID was removed from the Xcode project. Set your own team in Xcode (Signing & Capabilities) before building for a device.
- Personal Xcode user data (`xcuserdata`), source art (Illustrator/Photoshop files), App Store marketing images, demo songs and business documents.

## Support and contributions

This code is published as-is, without warranty (see [LICENSE](LICENSE)). Questions: https://blamsoft.com
