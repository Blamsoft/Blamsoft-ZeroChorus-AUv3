//
//  BWCircularSlider.swift
//  TB_CustomControlsSwift
//
//  Created by Yari D'areglia on 03/11/14.
//  Copyright (c) 2014 Yari D'areglia. All rights reserved.
//

import UIKit

// MARK: Circular Slider

@IBDesignable class BWCircularSlider: UIControl {
    
    func DegreesToRadians (_ value:Double) -> Double {
        return value * Double.pi / 180.0
    }
    
    func RadiansToDegrees (_ value:Double) -> Double {
        return value * 180.0 / Double.pi
    }
    
    func Square (_ value:CGFloat) -> CGFloat {
        return value * value
    }
    
    struct Config {
        static let BOTTOM_MULT:Double = 0.12
        static let INSET_DIVIDER:CGFloat = 6
        static let FONT_DIVIDER:CGFloat = 6
        static let HANDLE_DIVIDER:CGFloat = 7
        static let RADIUS_DIVIDER:CGFloat = 10
        static let BACKGROUND_DIVIDER:CGFloat = 6
        static let FOREGROUND_DIVIDER:CGFloat = 8
        static let DIFF_DIVIDER:CGFloat = 0.8
    }

    var startLocation:CGPoint = CGPoint(x: 0.0, y: 0.0)
    var textField:UITextField?
    @IBInspectable var knobValue:Float = 0.75
    var color:UIColor = UIColor(red: 1.0, green: 1.0, blue: 0.5, alpha: 1.0)
    var widthInset:CGFloat = CGFloat(0.0)
    var heightInset:CGFloat = CGFloat(0.0)
    var labelField:UITextField?
    @IBInspectable var labelText:String = "Mix"
    @IBInspectable var unitsText:String = ""
    var displayText:String = "1.0"
    var myHeight:CGFloat = CGFloat(0.0)
    var myWidth:CGFloat = CGFloat(0.0)
    var touched:Bool = false
    @IBInspectable var zeroCenter:Bool = false
    
    func myInit() {
        self.backgroundColor = UIColor.clear
        self.isOpaque = true
        
        widthInset = frame.size.width/Config.INSET_DIVIDER
        heightInset = frame.size.height/Config.INSET_DIVIDER
        
        // Value text field
        //Define the Font
        let font = UIFont(name: "Avenir", size: (self.frame.size.width-2*widthInset)/Config.FONT_DIVIDER)
        //Calculate font size needed to display 3 numbers
        let str = "0.00" as NSString
        let fontSize = str.size(withAttributes: convertToOptionalNSAttributedStringKeyDictionary([convertFromNSAttributedStringKey(NSAttributedString.Key.font):font!]))
        
        //Using a TextField area we can easily modify the control to get user input from this field
        let textFieldRect = CGRect(
            x: widthInset,
            y: (frame.size.height - fontSize.height) / 2.0,
            width: frame.size.width-2*widthInset, height: fontSize.height);
        if (textField == nil) {
            textField = UITextField()
            addSubview(textField!)
        }
        textField?.frame = textFieldRect
        textField?.backgroundColor = UIColor.clear
        textField?.textColor = UIColor(white: 1.0, alpha: 0.8)
        textField?.textAlignment = .center
        textField?.font = font
        textField?.text = "\(displayText)"
        textField?.isUserInteractionEnabled = false
        
        // Label text field
        //Using a TextField area we can easily modify the control to get user input from this field
        let labelFieldRect = CGRect(
            x: widthInset,
            y: (frame.size.height - fontSize.height) / 2.0 + (frame.size.height-2*heightInset)/3.5,
            width: frame.size.width-2*widthInset, height: fontSize.height);
        
        if (labelField == nil) {
            labelField = UITextField()
            addSubview(labelField!)
        }
        labelField?.frame = labelFieldRect
        labelField?.backgroundColor = UIColor.clear
        labelField?.textColor = UIColor(white: 1.0, alpha: 0.8)
        labelField?.textAlignment = .center
        labelField?.font = font
        labelField?.text = labelText
        labelField?.isUserInteractionEnabled = false
        
        //labelDuringTouch(CGFloat(-100.0))
    }
    
    override init(frame: CGRect) {
        print("frame")
        super.init(frame: frame)
        //myInit()
    }
    
    override func prepareForInterfaceBuilder() {
        //myInit()
    }
    
    required init?(coder aDecoder: NSCoder) {
        print("coder")
        super.init(coder: aDecoder)
        //myInit()
    }
    
    override func layoutSubviews() {
        if (frame.size.width != myWidth || frame.size.height != myHeight) {
            myInit()
            myWidth = frame.size.width
            myHeight = frame.size.height
        }
    }
    
    override func beginTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
        super.beginTracking(touch, with: event)
        print("begin")
        widthInset = frame.size.width/Config.FOREGROUND_DIVIDER/2.5
        heightInset = 0
        
        startLocation = touch.location(in: self)
        
        labelDuringTouch(startLocation.y)
        
        self.sendActions(for: UIControl.Event.editingDidBegin)
        
        //Redraw
        setNeedsDisplay()
        
        touched = true
        
        return true
    }
    
    func labelDuringTouch(_ y:CGFloat) {
        //Define the Font
        let font = UIFont(name: "Avenir", size: (frame.size.width-2*widthInset)/Config.FONT_DIVIDER)
        textField?.font = font
        //Calculate font size needed to display 3 numbers
        let str = "0.00" as NSString
        let fontSize = str.size(withAttributes: convertToOptionalNSAttributedStringKeyDictionary([convertFromNSAttributedStringKey(NSAttributedString.Key.font):font!]))
        
        if (y < frame.size.height/2.0 - (frame.size.width-widthInset)/2.5) {
            textField?.frame = CGRect(
                x: widthInset,
                y: (frame.size.height - fontSize.height) / 2.0 + frame.size.height/2.55,
                width: frame.size.width-2*widthInset, height: fontSize.height);
        }
        else {
            textField?.frame = CGRect(
                x: widthInset,
                y: (frame.size.height - fontSize.height) / 2.0 - frame.size.height/2.75,
                width: frame.size.width-2*widthInset, height: fontSize.height);
        }
        
        // Label field
        labelField?.font = font
        labelField?.frame = CGRect(
            x: widthInset,
            y: (frame.size.height - fontSize.height) / 2.0 + (frame.size.height-2*heightInset)/3.5,
            width: frame.size.width-2*widthInset, height: fontSize.height);
    }
    
    override func continueTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
        super.continueTracking(touch, with: event)
        print("continue")
        let location = touch.location(in: self)
        let diff = (location.y - startLocation.y)/self.frame.height/Config.DIFF_DIVIDER;
        knobValue -= Float(diff);
        if (knobValue > 1.0) {
            knobValue = 1.0
        }
        else if (knobValue < 0.0) {
            knobValue = 0.0;
        }
        
        startLocation = location
        labelDuringTouch(location.y)
        
        self.sendActions(for: UIControl.Event.editingChanged)
        
        //Redraw
        setNeedsDisplay()
        
        return true
    }
    
    override func endTracking(_ touch: UITouch?, with event: UIEvent?) {
        super.endTracking(touch, with: event)
        print("end")
        widthInset = frame.size.width/Config.INSET_DIVIDER
        heightInset = frame.size.height/Config.INSET_DIVIDER
        
        //Define the Font
        let font = UIFont(name: "Avenir", size: (frame.size.width-2*widthInset)/Config.FONT_DIVIDER)
        textField?.font = font
        //Calculate font size needed to display 3 numbers
        let str = "0.00" as NSString
        let fontSize = str.size(withAttributes: convertToOptionalNSAttributedStringKeyDictionary([convertFromNSAttributedStringKey(NSAttributedString.Key.font):font!]))
        
        textField?.frame = CGRect(
            x: widthInset,
            y: (frame.size.height - fontSize.height) / 2.0,
            width: frame.size.width-2*widthInset, height: fontSize.height);
        
        // Label field
        labelField?.font = font
        labelField?.frame = CGRect(
            x: widthInset,
            y: (frame.size.height - fontSize.height) / 2.0 + (frame.size.height-2*heightInset)/3.5,
            width: frame.size.width-2*widthInset, height: fontSize.height);
        
        self.sendActions(for: UIControl.Event.editingDidEnd)
        
        //Redraw
        setNeedsDisplay()
        
        touched = false
        
    }
    
    //Use the draw rect to draw the Background, the Circle and the Handle
    override func draw(_ rect: CGRect){
        super.draw(rect)
        
        //Update the textfield
        if (touched) {
            textField?.text = "\(displayText) \(unitsText)"
        }
        else {
            textField?.text = "\(displayText)"
        }
        
        let radius = (self.frame.size.width-2*widthInset)/2 - (self.frame.size.width-2*widthInset)/Config.RADIUS_DIVIDER
        
        let ctx = UIGraphicsGetCurrentContext()
        
        
        /** Draw the Background **/
        
        ctx?.addArc(center: CGPoint(x: self.frame.size.width/2.0, y: self.frame.size.height / 2.0), radius: radius, startAngle: CGFloat(Config.BOTTOM_MULT*2*Double.pi + Double.pi/2), endAngle: CGFloat((1.0 - Config.BOTTOM_MULT)*2*Double.pi + Double.pi/2), clockwise: false)
        UIColor(red: 0.0, green: 0.0, blue: 0.0, alpha: 1.0).set()
        
        ctx?.setLineWidth((frame.size.width-2*widthInset)/Config.BACKGROUND_DIVIDER)
        ctx?.setLineCap(CGLineCap.butt)
        
        ctx?.drawPath(using: CGPathDrawingMode.stroke)
        
        
        /** Draw the circle **/
        if (zeroCenter) {
            if (knobValue < 0.5) {
                ctx?.addArc(center: CGPoint(x: self.frame.size.width/2, y: self.frame.size.height/2), radius: radius, startAngle: CGFloat((1.08*Config.BOTTOM_MULT + (1.0 - 2*1.08*Config.BOTTOM_MULT)*Double(knobValue))*2*Double.pi + Double.pi/2), endAngle: CGFloat(3*Double.pi/2), clockwise: false)
                let myColor = color.withAlphaComponent(0.5 + 0.5*CGFloat(2*(0.5-knobValue)))
                myColor.set()
            }
            else {
                ctx?.addArc(center: CGPoint(x: self.frame.size.width/2, y: self.frame.size.height/2), radius: radius, startAngle: CGFloat(3*Double.pi/2), endAngle: CGFloat((1.08*Config.BOTTOM_MULT + (1.0 - 2*1.08*Config.BOTTOM_MULT)*Double(knobValue))*2*Double.pi + Double.pi/2), clockwise: false)
                let myColor = color.withAlphaComponent(0.5 + 0.5*CGFloat(2*(knobValue-0.5)))
                myColor.set()
            }
        }
        else {
            ctx?.addArc(center: CGPoint(x: self.frame.size.width/2, y: self.frame.size.height/2), radius: radius, startAngle: CGFloat(1.08*Config.BOTTOM_MULT*2*Double.pi + Double.pi/2), endAngle: CGFloat((1.08*Config.BOTTOM_MULT + (1.0 - 2*1.08*Config.BOTTOM_MULT)*Double(knobValue))*2*Double.pi + Double.pi/2), clockwise: false)
            let myColor = color.withAlphaComponent(0.5 + 0.5*CGFloat(knobValue))
            myColor.set()
        }
        
        
        ctx?.setLineWidth((frame.size.width-2*widthInset)/Config.FOREGROUND_DIVIDER)
        ctx?.setLineCap(CGLineCap.butt)
        
        ctx?.drawPath(using: CGPathDrawingMode.stroke)
        
        /* Draw the handle */
        drawTheHandle(ctx!)

    }
    
    /** Draw a white knob over the circle **/
    
    func drawTheHandle(_ ctx:CGContext){
        
        ctx.saveGState();
        
        //I Love shadows
        ctx.setShadow(offset: CGSize(width: 0, height: 0), blur: 3, color: UIColor.black.cgColor);
        
        //Get the handle position
        let handleCenter = pointFromAngle((1.08*Config.BOTTOM_MULT + (1.0 - 2*1.08*Config.BOTTOM_MULT)*Double(knobValue))*2*Double.pi + Double.pi/2)

        //Draw It!
        UIColor(white:1.0, alpha:0.7).set();
        ctx.fillEllipse(in: CGRect(x: handleCenter.x, y: handleCenter.y, width: (frame.size.width-2*widthInset)/Config.FOREGROUND_DIVIDER, height: (frame.size.width-2*widthInset)/Config.FOREGROUND_DIVIDER));
        
        ctx.restoreGState();
    }
    
    /** Given the angle, get the point position on circumference **/
    func pointFromAngle(_ angle:Double)->CGPoint{
        
        let radius = (frame.size.width-2*widthInset)/2 - (frame.size.width-2*widthInset)/Config.RADIUS_DIVIDER
    
        //Circle center
        let centerPoint = CGPoint(x: self.frame.size.width/2.0 - (frame.size.width-2*widthInset)/Config.FOREGROUND_DIVIDER/2.0, y: self.frame.size.height/2.0 - (frame.size.width-2*widthInset)/Config.FOREGROUND_DIVIDER/2.0);

        //The point position on the circumference
        var result:CGPoint = CGPoint.zero
        let y = round(Double(radius) * sin(angle)) + Double(centerPoint.y)
        let x = round(Double(radius) * cos(angle)) + Double(centerPoint.x)
        result.y = CGFloat(y)
        result.x = CGFloat(x)
            
        return result;
    }
}

// Helper function inserted by Swift 4.2 migrator.
fileprivate func convertToOptionalNSAttributedStringKeyDictionary(_ input: [String: Any]?) -> [NSAttributedString.Key: Any]? {
	guard let input = input else { return nil }
	return Dictionary(uniqueKeysWithValues: input.map { key, value in (NSAttributedString.Key(rawValue: key), value)})
}

// Helper function inserted by Swift 4.2 migrator.
fileprivate func convertFromNSAttributedStringKey(_ input: NSAttributedString.Key) -> String {
	return input.rawValue
}
