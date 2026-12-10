//
//  UserManualViewController.swift
//  ZeroFXChorus
//
//  Created by Andrew John Best on 10/21/15.
//
//

import WebKit

class UserManualViewController: UIViewController, UIWebViewDelegate {
    @IBOutlet weak var webView: WKWebView!

    override func viewDidLoad() {
        super.viewDidLoad()
        let url = URL(fileURLWithPath: Bundle.main.path(forResource: "ZeroChorusUserManual", ofType: "pdf")!)
        let request = URLRequest(url: url)
        webView.load(request)
    }
}
