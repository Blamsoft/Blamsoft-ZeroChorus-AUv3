#import <CoreAudioKit/CoreAudioKit.h>
#import "ChorusAU.h"

// The extension's principal class. The system asks it for the audio unit.
// The DSP class is the shared AUv3Chorus.
@interface ZeroChorusMacExtensionPrincipal : AUViewController <AUAudioUnitFactory>
@end

@implementation ZeroChorusMacExtensionPrincipal

- (AUAudioUnit *)createAudioUnitWithComponentDescription:(AudioComponentDescription)desc error:(NSError **)error {
    return [[AUv3Chorus alloc] initWithComponentDescription:desc error:error];
}

@end
