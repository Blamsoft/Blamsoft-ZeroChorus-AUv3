/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	View controller for the Chorus audio unit. This is the app extension's principal class, responsible for creating both the audio unit and its view.
*/

import UIKit
import CoreAudioKit

open class ChorusViewController: AUViewController, AUAudioUnitFactory {
    // MARK: Properties
    
    @IBOutlet weak var delaySlider: BWCircularSlider!
    @IBOutlet weak var rateSlider: BWCircularSlider!
    @IBOutlet weak var depthSlider: BWCircularSlider!
    @IBOutlet weak var feedbackSlider: BWCircularSlider!
    @IBOutlet weak var mixSlider: BWCircularSlider!
    
    // Delay Slider
    @IBAction func delaySliderChanged(_ sender: BWCircularSlider) {
        delayParameter?.setValue(Float(0 + 30*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.1f", delayParameter!.value)
    }
    
    @IBAction func delaySliderDidBegin(_ sender: BWCircularSlider) {
        delayParameter?.setValue(delayParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func delaySliderDidEnd(_ sender: BWCircularSlider) {
        delayParameter?.setValue(Float(0 + 30*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.1f", delayParameter!.value)
    }
    
    // Rate Slider
    @IBAction func rateSliderChanged(_ sender: BWCircularSlider) {
        rateParameter?.setValue(Float(2*pow(10, -1 + 2*sender.knobValue)), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.2f", rateParameter!.value)
    }
    
    @IBAction func rateSliderDidBegin(_ sender: BWCircularSlider) {
        rateParameter?.setValue(rateParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func rateSliderDidEnd(_ sender: BWCircularSlider) {
        rateParameter?.setValue(Float(2*pow(10, -1 + 2*sender.knobValue)), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.2f", rateParameter!.value)
    }
    
    // Depth Slider
    @IBAction func depthSliderChanged(_ sender: BWCircularSlider) {
        depthParameter?.setValue(100*sender.knobValue, originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", depthParameter!.value)
    }
    
    @IBAction func depthSliderDidBegin(_ sender: BWCircularSlider) {
        depthParameter?.setValue(depthParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func depthSliderDidEnd(_ sender: BWCircularSlider) {
        depthParameter?.setValue(100*sender.knobValue, originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", depthParameter!.value)
    }
    
    // Feedback Slider
    @IBAction func feedbackSliderChanged(_ sender: BWCircularSlider) {
        feedbackParameter?.setValue(Float(-90 + 180*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", feedbackParameter!.value)
    }
    
    @IBAction func feedbackSliderDidBegin(_ sender: BWCircularSlider) {
        feedbackParameter?.setValue(feedbackParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func feedbackSliderDidEnd(_ sender: BWCircularSlider) {
        feedbackParameter?.setValue(Float(-90 + 180*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", feedbackParameter!.value)
    }
    
    // Mix Slider
    @IBAction func mixSliderChanged(_ sender: BWCircularSlider) {
        mixParameter?.setValue(Float(100*sender.knobValue), originator: parameterObserverToken!, atHostTime: 0, eventType: .value)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }
    
    @IBAction func mixSliderDidBegin(_ sender: BWCircularSlider) {
        mixParameter?.setValue(mixParameter!.value, originator: parameterObserverToken!, atHostTime: 0, eventType: .touch)
    }
    
    @IBAction func mixSliderDidEnd(_ sender: BWCircularSlider) {
        mixParameter?.setValue(Float(100*sender.knobValue), originator: nil, atHostTime: 0, eventType: .release)
        sender.displayText = String(format: "%.0f", mixParameter!.value)
    }

    /*
		When this view controller is instantiated within the ChorusApp, its
        audio unit is created independently, and passed to the view controller here.
	*/
    open var audioUnit: AUv3Chorus? {
        didSet {
			/*
				We may be on a dispatch worker queue processing an XPC request at 
                this time, and quite possibly the main queue is busy creating the 
                view. To be thread-safe, dispatch onto the main queue.
				
				It's also possible that we are already on the main queue, so to
                protect against deadlock in that case, dispatch asynchronously.
			*/
			DispatchQueue.main.async {
				if self.isViewLoaded {
					self.connectViewWithAU()
				}
			}
        }
    }
	
    var delayParameter: AUParameter?
    var rateParameter: AUParameter?
    var depthParameter: AUParameter?
    var feedbackParameter: AUParameter?
    var mixParameter: AUParameter?
	var parameterObserverToken: AUParameterObserverToken?
    
	/*
		This implements the required `NSExtensionRequestHandling` protocol method.
		Note that this may become unnecessary in the future, if `AUViewController`
        implements the override.
	*/
	open override func beginRequest(with context: NSExtensionContext) { }
	
	/*
		This implements the required `AUAudioUnitFactory` protocol method.
		When this view controller is instantiated in an extension process, it 
        creates its audio unit.
	*/
	open func createAudioUnit(with componentDescription: AudioComponentDescription) throws -> AUAudioUnit {
        audioUnit = try AUv3Chorus(componentDescription: componentDescription, options: [])

        return audioUnit!
	}

	open override func viewDidLoad() {
		super.viewDidLoad()
		
        guard audioUnit != nil else { return }

        connectViewWithAU()
	}
	
	/*
		We can't assume anything about whether the view or the AU is created first.
		This gets called when either is being created and the other has already 
        been created.
	*/
    func parameterObserver (_ address: AUParameterAddress, value: AUValue) -> Void {
        DispatchQueue.main.async {
            if address == self.delayParameter!.address {
                //self.DelayLabel.text = self.DelayParameter!.stringFromValue(nil)
                self.delaySlider.displayText = String(format: "%.1f", self.delayParameter!.value)
                self.delaySlider.knobValue = self.delayParameter!.value/30
                self.delaySlider.setNeedsDisplay()
            }
            else if address == self.rateParameter!.address {
                //self.rateLabel.text = self.rateParameter!.stringFromValue(nil)
                self.rateSlider.displayText = String(format: "%.2f", self.rateParameter!.value)
                self.rateSlider.knobValue = (log10(self.rateParameter!.value/2)+1)/2
                self.rateSlider.setNeedsDisplay()
            }
            else if address == self.depthParameter!.address {
                //self.depthLabel.text = self.depthParameter!.stringFromValue(nil)
                self.depthSlider.displayText = String(format: "%.0f", self.depthParameter!.value)
                self.depthSlider.knobValue = self.depthParameter!.value/100
                self.depthSlider.setNeedsDisplay()
            }
            else if address == self.feedbackParameter!.address {
                //self.feedbackLabel.text = self.feedbackParameter!.stringFromValue(nil)
                self.feedbackSlider.displayText = String(format: "%.0f", self.feedbackParameter!.value)
                self.feedbackSlider.knobValue = (self.feedbackParameter!.value + 90)/180
                self.feedbackSlider.setNeedsDisplay()
            }
            else if address == self.mixParameter!.address {
                //self.mixLabel.text = self.mixParameter!.stringFromValue(nil)
                self.mixSlider.displayText = String(format: "%.0f", self.mixParameter!.value)
                self.mixSlider.knobValue = self.mixParameter!.value/100
                self.mixSlider.setNeedsDisplay()
            }
        }
    }
    
	func connectViewWithAU() {
		guard let paramTree = audioUnit?.parameterTree else { return }

        delayParameter = paramTree.value(forKey: "delay") as? AUParameter
        rateParameter = paramTree.value(forKey: "rate") as? AUParameter
        depthParameter = paramTree.value(forKey: "depth") as? AUParameter
        feedbackParameter = paramTree.value(forKey: "feedback") as? AUParameter
        mixParameter = paramTree.value(forKey: "mix") as? AUParameter
		
		parameterObserverToken = paramTree.token(byAddingParameterObserver: parameterObserver)
        
        parameterObserver(delayParameter!.address, value: delayParameter!.value)
        parameterObserver(rateParameter!.address, value: rateParameter!.value)
        parameterObserver(depthParameter!.address, value: depthParameter!.value)
        parameterObserver(feedbackParameter!.address, value: feedbackParameter!.value)
        parameterObserver(mixParameter!.address, value: mixParameter!.value)
	}
}
