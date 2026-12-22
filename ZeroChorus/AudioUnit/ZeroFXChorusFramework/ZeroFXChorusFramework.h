/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	Header for the embedded ZeroFXChorusFramework.
*/

#if TARGET_OS_IPHONE
@import UIKit;
#else
@import Foundation;
#endif

//! Project version number for ZeroFXChorusFramework.
FOUNDATION_EXPORT double ZeroFXChorusFramework_VersionNumber;

//! Project version string for ZeroFXChorusFramework.
FOUNDATION_EXPORT const unsigned char ZeroFXChorusFramework_VersionString[];

// In this header, you should import all the public headers of your framework using statements like #import <ZeroFXChorusFramework/PublicHeader.h>
#import <ZeroFXChorusFramework/ChorusAU.h>

@class ChorusViewController;
