/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	Main entry point to the application.
*/

import UIKit

@UIApplicationMain
class AppDelegate: UIResponder, UIApplicationDelegate {
    // MARK: Properties
    
	var window: UIWindow?
}

class SceneDelegate: UIResponder, UIWindowSceneDelegate {
	var window: UIWindow?

	func scene(_ scene: UIScene, willConnectTo session: UISceneSession, options connectionOptions: UIScene.ConnectionOptions) {
		guard scene is UIWindowScene else { return }
		(UIApplication.shared.delegate as? AppDelegate)?.window = window
	}

	func sceneDidDisconnect(_ scene: UIScene) {
		let appDelegate = UIApplication.shared.delegate as? AppDelegate
		if appDelegate?.window === window {
			appDelegate?.window = nil
		}
	}
}
