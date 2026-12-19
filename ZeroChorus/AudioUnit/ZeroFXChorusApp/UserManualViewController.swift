//
//  UserManualViewController.swift
//  ZeroFXChorus
//
//  Created by Andrew John Best on 10/21/15.
//
//

import UIKit
import WebKit

class UserManualViewController: UIViewController {
    private let webView = WKWebView(frame: .zero)

    override func viewDidLoad() {
        super.viewDidLoad()
        webView.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(webView)
        let guide = view.safeAreaLayoutGuide
        NSLayoutConstraint.activate([
            webView.leadingAnchor.constraint(equalTo: guide.leadingAnchor),
            webView.trailingAnchor.constraint(equalTo: guide.trailingAnchor),
            webView.topAnchor.constraint(equalTo: guide.topAnchor),
            webView.bottomAnchor.constraint(equalTo: guide.bottomAnchor),
        ])

        guard let path = Bundle.main.path(forResource: "ZeroChorusUserManual", ofType: "pdf") else {
            showMissingManual()
            return
        }
        let url = URL(fileURLWithPath: path)
        webView.loadFileURL(url, allowingReadAccessTo: url.deletingLastPathComponent())
    }

    private func showMissingManual() {
        webView.isHidden = true
        let label = UILabel()
        label.text = "The user manual is not included in this build."
        label.textAlignment = .center
        label.numberOfLines = 0
        label.translatesAutoresizingMaskIntoConstraints = false
        view.addSubview(label)
        let guide = view.safeAreaLayoutGuide
        NSLayoutConstraint.activate([
            label.leadingAnchor.constraint(equalTo: guide.leadingAnchor, constant: 24),
            label.trailingAnchor.constraint(equalTo: guide.trailingAnchor, constant: -24),
            label.centerYAnchor.constraint(equalTo: guide.centerYAnchor),
        ])
    }
}
