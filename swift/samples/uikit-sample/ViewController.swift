// ViewController.swift
//
// Copyright © 2026 Presage Technologies, Inc.
//
// SPDX-License-Identifier: LicenseRef-Proprietary
import UIKit
import SmartSpectra

class ViewController: UIViewController {

    @IBOutlet private var previewImageView: UIImageView!
    @IBOutlet private var validationLabel: PaddedLabel!
    @IBOutlet private var heartRateLabel: UILabel!
    @IBOutlet private var breathingRateLabel: UILabel!
    @IBOutlet private var breathingGraphView: LineGraphView!
    @IBOutlet private var bloodPressureGraphView: LineGraphView!
    @IBOutlet private var edaLabel: UILabel!
    @IBOutlet private var edaGraphView: LineGraphView!
    @IBOutlet private var statusLabel: UILabel!
    @IBOutlet private var toggleButton: UIButton!
    @IBOutlet private var cameraButton: UIButton!
    @IBOutlet private var bottomPanel: UIView!
    @IBOutlet private var insightLabel: UILabel!
    @IBOutlet private var insightButton: UIButton!

    private let coralColor = UIColor(red: 1.0, green: 0.42, blue: 0.42, alpha: 1.0)
    private let tealColor = UIColor(red: 0.31, green: 0.80, blue: 0.77, alpha: 1.0)
    private let violetColor = UIColor(red: 0.65, green: 0.55, blue: 0.98, alpha: 1.0)
    private let mintColor = UIColor(red: 0.49, green: 0.89, blue: 0.65, alpha: 1.0)

    private let sdk = SmartSpectraSDK.shared
    private let gradientLayer = CAGradientLayer()
    private var cameraTask: Task<Void, Never>?
    private let metricStripLabel = UILabel()
    private let bmiValueLabel = UILabel()
    private let bmiSwitch = UISwitch()
    // BMI's one estimate (kg/m² and confidence), kept from the metrics packet that carries it.
    private var bmi: MeasurementWithConfidence?
    private var cameraAlert: UIAlertController?

    private var portraitConstraints: [NSLayoutConstraint] = []
    private var landscapeConstraints: [NSLayoutConstraint] = []

    // Set your API key here
    private var API_KEY = "INSERT_API_KEY_HERE"
    
    override func viewDidLoad() {
        super.viewDidLoad()
        overrideUserInterfaceStyle = .dark

        sdk.config.apiKey = API_KEY
        sdk.config.imageOutputEnabled = true
        sdk.config.requestedMetrics =
            SmartSpectraConfig.cardioMetrics +
            SmartSpectraConfig.breathingMetrics +
            SmartSpectraConfig.edaMetrics

        // Panel gradient
        gradientLayer.colors = [
            UIColor.clear.cgColor,
            UIColor.black.withAlphaComponent(0.85).cgColor,
            UIColor.black.withAlphaComponent(0.95).cgColor,
        ]
        gradientLayer.locations = [0.0, 0.25, 1.0]
        bottomPanel.layer.insertSublayer(gradientLayer, at: 0)

        // Validation label pill
        validationLabel.backgroundColor = UIColor.black.withAlphaComponent(0.6)
        validationLabel.layer.cornerRadius = 12
        validationLabel.clipsToBounds = true
        validationLabel.numberOfLines = 2

        // Heart rate
        heartRateLabel.textColor = coralColor

        // Graphs
        breathingGraphView.lineColor = tealColor
        bloodPressureGraphView.lineColor = violetColor
        edaGraphView.lineColor = mintColor

        // Button
        applyButtonStyle(title: "Start", isPrimary: true)

        previewImageView.translatesAutoresizingMaskIntoConstraints = false
        bottomPanel.translatesAutoresizingMaskIntoConstraints = false

        setupMetricStatusViews()
        setupLayoutConstraints()
        applyLayout(for: view.bounds.size)
        bindSDK()
    }

    // Adds the BMI value line, the per-metric status strip and the BMI switch above the status label.
    private func setupMetricStatusViews() {
        // One fixed-height line: its text changes in place without moving the panel.
        bmiValueLabel.font = .monospacedDigitSystemFont(ofSize: 15, weight: .semibold)
        bmiValueLabel.textColor = .white
        bmiValueLabel.numberOfLines = 1
        bmiValueLabel.lineBreakMode = .byTruncatingTail
        bmiValueLabel.isHidden = true
        metricStripLabel.numberOfLines = 0
        metricStripLabel.font = .systemFont(ofSize: 12, weight: .medium)
        metricStripLabel.textColor = UIColor.white.withAlphaComponent(0.7)
        metricStripLabel.isHidden = true

        let bmiLabel = UILabel()
        bmiLabel.text = "Request BMI"
        bmiLabel.font = .systemFont(ofSize: 13)
        bmiLabel.textColor = UIColor.white.withAlphaComponent(0.7)
        bmiSwitch.addTarget(self, action: #selector(bmiSwitchChanged), for: .valueChanged)
        let bmiRow = UIStackView(arrangedSubviews: [bmiLabel, bmiSwitch])
        bmiRow.spacing = 8

        guard let stack = statusLabel.superview as? UIStackView,
              let index = stack.arrangedSubviews.firstIndex(of: statusLabel) else { return }
        stack.insertArrangedSubview(bmiValueLabel, at: index)
        stack.insertArrangedSubview(metricStripLabel, at: index + 1)
        stack.insertArrangedSubview(bmiRow, at: index + 2)
    }

    // MARK: - Adaptive Layout

    private func setupLayoutConstraints() {
        let safe = view.safeAreaLayoutGuide

        // Portrait: preview fills screen, panel overlays bottom
        portraitConstraints = [
            previewImageView.topAnchor.constraint(equalTo: view.topAnchor),
            previewImageView.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            previewImageView.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            previewImageView.bottomAnchor.constraint(equalTo: view.bottomAnchor),

            bottomPanel.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            bottomPanel.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            bottomPanel.bottomAnchor.constraint(equalTo: safe.bottomAnchor),
        ]

        // Landscape: preview on left, panel on right (safe area aware)
        landscapeConstraints = [
            previewImageView.topAnchor.constraint(equalTo: view.topAnchor),
            previewImageView.leadingAnchor.constraint(equalTo: view.leadingAnchor),
            previewImageView.bottomAnchor.constraint(equalTo: view.bottomAnchor),
            previewImageView.trailingAnchor.constraint(equalTo: bottomPanel.leadingAnchor),

            bottomPanel.topAnchor.constraint(equalTo: safe.topAnchor),
            bottomPanel.trailingAnchor.constraint(equalTo: view.trailingAnchor),
            bottomPanel.bottomAnchor.constraint(equalTo: safe.bottomAnchor),
            bottomPanel.widthAnchor.constraint(equalTo: view.widthAnchor, multiplier: 0.42),
        ]
    }

    private func applyLayout(for size: CGSize) {
        let isLandscape = size.width > size.height

        NSLayoutConstraint.deactivate(portraitConstraints)
        NSLayoutConstraint.deactivate(landscapeConstraints)
        NSLayoutConstraint.activate(isLandscape ? landscapeConstraints : portraitConstraints)

        if isLandscape {
            gradientLayer.startPoint = CGPoint(x: 0, y: 0.5)
            gradientLayer.endPoint = CGPoint(x: 1, y: 0.5)
        } else {
            gradientLayer.startPoint = CGPoint(x: 0.5, y: 0)
            gradientLayer.endPoint = CGPoint(x: 0.5, y: 1)
        }
    }

    override func viewDidLayoutSubviews() {
        super.viewDidLayoutSubviews()
        gradientLayer.frame = bottomPanel.bounds
    }

    override func viewWillTransition(to size: CGSize, with coordinator: UIViewControllerTransitionCoordinator) {
        super.viewWillTransition(to: size, with: coordinator)
        coordinator.animate { _ in
            self.applyLayout(for: size)
            self.view.layoutIfNeeded()
        }
    }

    // MARK: - Button Style

    private func applyButtonStyle(title: String, isPrimary: Bool) {
        var config = UIButton.Configuration.filled()
        config.title = title
        config.cornerStyle = .capsule
        config.baseBackgroundColor = isPrimary ? coralColor : UIColor(white: 0.3, alpha: 1.0)
        config.baseForegroundColor = .white
        toggleButton.configuration = config
    }

    // MARK: - SDK Binding

    /// Observes a single `@Observable` SDK property and re-arms on each change.
    /// UIKit has no `.onChange` modifier, so we thread observation updates
    /// through a `withObservationTracking` re-arm loop.
    ///
    /// `@MainActor` guarantees both the initial synchronous emit and the
    /// re-arm path touch UI state on the main thread — the SDK's
    /// `@MainActor`-isolated storage requires it.
    @MainActor
    private func observeSDK<T>(
        _ keyPath: KeyPath<SmartSpectraSDK, T>,
        _ handler: @escaping @MainActor (T) -> Void
    ) {
        withObservationTracking {
            _ = sdk[keyPath: keyPath]
        } onChange: { [weak self] in
            Task { @MainActor [weak self] in
                guard let self else { return }
                handler(self.sdk[keyPath: keyPath])
                self.observeSDK(keyPath, handler)
            }
        }
        // Emit the initial value so UI reflects current state on first bind.
        handler(sdk[keyPath: keyPath])
    }

    private func bindSDK() {
        sdk.onMetricStatusChanged = { [weak self] _ in
            self?.updateMetricStatuses()
        }
        observeSDK(\.imageOutput) { [weak self] image in
            self?.previewImageView.image = image
        }
        observeSDK(\.validationStatus) { [weak self] _ in
            self?.updateGuidance()
        }
        observeSDK(\.processingStatus) { [weak self] status in
            self?.updateStatus(status)
        }
        observeSDK(\.error) { [weak self] error in
            self?.updateError(error)
        }
        observeSDK(\.metrics) { [weak self] metrics in
            guard let self, let metrics else { return }
            self.updateMetrics(metrics)
        }
        observeSDK(\.insight) { [weak self] insight in
            guard let self, let insight else { return }
            switch insight.result {
            case .analysis(let text):
                self.insightLabel.text = text
            case .error(let text):
                self.insightLabel.text = "Error: \(text)"
            case .none:
                break
            case .some:
                break
            }
            self.insightButton.isEnabled = true
            self.insightButton.configuration?.showsActivityIndicator = false
        }
    }

    // MARK: - Metrics

    private func updateMetrics(_ metrics: Metrics) {
        if captureBmi() { updateMetricStatuses() }
        if let latest = metrics.cardio.pulseRate.last {
            let value = "\(Int(latest.value))"
            let unit = " bpm"
            let attr = NSMutableAttributedString(string: value + unit)
            attr.addAttributes([
                .font: UIFont.systemFont(ofSize: 28, weight: .bold),
                .foregroundColor: coralColor,
            ], range: NSRange(location: 0, length: value.count))
            attr.addAttributes([
                .font: UIFont.systemFont(ofSize: 14, weight: .medium),
                .foregroundColor: UIColor.white.withAlphaComponent(0.5),
            ], range: NSRange(location: value.count, length: unit.count))
            heartRateLabel.attributedText = attr
        }

        if let latest = metrics.breathing.rate.last {
            let value = "\(Int(latest.value))"
            let unit = " brpm"
            let attr = NSMutableAttributedString(string: value + unit)
            attr.addAttributes([
                .font: UIFont.systemFont(ofSize: 28, weight: .bold),
                .foregroundColor: tealColor,
            ], range: NSRange(location: 0, length: value.count))
            attr.addAttributes([
                .font: UIFont.systemFont(ofSize: 14, weight: .medium),
                .foregroundColor: UIColor.white.withAlphaComponent(0.5),
            ], range: NSRange(location: value.count, length: unit.count))
            breathingRateLabel.attributedText = attr
        }
        breathingGraphView.append(contentsOf: metrics.breathing.upperTrace.map(\.value))
        bloodPressureGraphView.append(contentsOf: metrics.cardio.arterialPressureTrace.map(\.value))

        if let latest = metrics.eda.trace.last {
            edaLabel.text = String(format: "EDA Proxy  %+.3f", latest.value)
        }
        edaGraphView.append(contentsOf: metrics.eda.trace.map(\.value))
    }

    // MARK: - Per-Metric Status

    private var sortedMetricStatuses: [MetricStatus] {
        sdk.metricStatuses.values.sorted { $0.metric.rawValue < $1.metric.rawValue }
    }

    // Captures BMI once it arrives in `sdk.metrics`. Returns true when the value was captured now.
    private func captureBmi() -> Bool {
        guard bmi == nil, let metrics = sdk.metrics, metrics.hasBmi else { return false }
        bmi = metrics.bmi
        return true
    }

    private func updateMetricStatuses() {
        _ = captureBmi()
        // One token per metric, e.g. "● Pulse   ⚠ Chest"; hints go to the guidance line.
        // BMI has its own line below.
        let tokens = sortedMetricStatuses.filter { $0.metric != .bmi }.map { status in
            var token = "\(Self.marker(for: status.state))\u{00A0}\(Self.shortName(for: status.metric))"
            if let progress = status.progress { token += "\u{00A0}\(Int(progress * 100))%" }
            return token
        }
        metricStripLabel.text = tokens.joined(separator: "   ")
        metricStripLabel.isHidden = tokens.isEmpty

        // The BMI line's visibility is set at Start; here only its text follows BMI's state.
        if let status = sdk.metricStatuses[.bmi], let text = bmiLineText(for: status) {
            bmiValueLabel.text = text
        }
        updateGuidance()
    }

    // nil keeps the current text (an unknown state, or DONE before the value is read).
    private func bmiLineText(for status: MetricStatus) -> String? {
        let percent = status.progress.map { " \(Int($0 * 100))%" } ?? ""
        switch status.state {
        case .preparing, .measuring, .needsAction:
            return "BMI  measuring…" + percent
        case .processing:
            return "BMI  processing…" + percent
        case .done:
            guard let bmi else { return nil }
            // A whole number with its confidence; `value` keeps one decimal.
            return String(format: "BMI  %.0f kg/m² (confidence %.0f/100)", bmi.value, bmi.confidence)
        case .failed:
            return "BMI  failed" + (Self.failureReason(status.validation.code).map { " · \($0)" } ?? "")
        case .unsupported, .notAuthorized:
            return "BMI  not available"
        default:
            return nil
        }
    }

    // Shown for the whole session when BMI is requested, so the panel never shifts mid-session.
    private func resetBmiLine(text: String = "BMI  –") {
        bmiValueLabel.text = text
        bmiValueLabel.isHidden = !(sdk.config.requestedMetrics ?? []).contains(.bmi)
    }

    // Drops the last run's status strip, BMI value and hints, after a reset or a failed Start.
    private func clearMetricStatusViews() {
        bmi = nil
        metricStripLabel.text = nil
        metricStripLabel.isHidden = true
        resetBmiLine()
        updateGuidance()
    }

    // The global hint, then up to one metric hint it does not already cover. Why a metric
    // failed is not guidance; BMI's line shows it.
    private func updateGuidance() {
        var lines: [String] = []
        var seen = Set<String>()
        if let hint = sdk.validationStatus?.hint, !hint.isEmpty {
            lines.append(hint)
            seen.insert(hint)
        }
        // The SDK keeps each metric's last status after Stop; its hints are for a live run only.
        let live = sdk.processingStatus == .starting || sdk.processingStatus == .running
        for status in sortedMetricStatuses where live && status.state == .needsAction {
            let hint = status.validation.hint
            guard !hint.isEmpty, seen.insert(hint).inserted else { continue }
            lines.append("\(Self.shortName(for: status.metric)): \(hint)")
        }
        let shown = lines.prefix(2)
        validationLabel.text = shown.joined(separator: "\n")
        validationLabel.isHidden = shown.isEmpty
    }

    private static func marker(for state: MetricState) -> String {
        switch state {
        case .preparing: "…"
        case .measuring: "●"
        case .needsAction: "⚠"
        case .processing: "⟳"
        case .done: "✓"
        case .failed: "✕"
        case .notAuthorized: "🔒"
        case .unsupported: "–"
        default: "?"
        }
    }

    private static func failureReason(_ code: ValidationCode) -> String? {
        switch code {
        case .insufficientValidInput: "not enough usable input"
        case .signalQualityTooLow: "signal quality too low"
        case .resultBelowSupportedRange: "below the supported range"
        case .resultAboveSupportedRange: "above the supported range"
        case .captureTimedOut: "timed out"
        case .processingError: "processing error"
        default: nil
        }
    }

    private static func shortName(for metric: MetricType) -> String {
        switch metric {
        case .chestBreathing: "Chest"
        case .abdomenBreathing: "Abdomen"
        case .breathingRate: "Breathing"
        case .glutesMicromotion: "Glutes"
        case .kneesMicromotion: "Knees"
        case .edaTrace: "EDA"
        case .faceLandmarks: "Face"
        case .blinking: "Blinks"
        case .talking: "Talking"
        case .expressions: "Expressions"
        case .pulseRate: "Pulse"
        case .arterialPressureTrace: "Pressure"
        case .hrv: "HRV"
        case .bmi: "BMI"
        default: "\(metric)"
        }
    }

    // BMI is opt-in; the requested metrics apply at the next start.
    @objc private func bmiSwitchChanged() {
        var metrics = sdk.config.requestedMetrics ?? SmartSpectraConfig.breathingMetrics
        metrics.removeAll { $0 == .bmi }
        if bmiSwitch.isOn { metrics.append(.bmi) }
        sdk.config.requestedMetrics = metrics
        resetBmiLine()
    }

    // MARK: - Status

    private func updateStatus(_ status: ProcessingStatus) {
        cameraButton.isEnabled = (status == .idle || status == .error) && cameraTask == nil
        bmiSwitch.isEnabled = status == .idle || status == .error
        if status != .idle { cameraAlert?.dismiss(animated: true) }
        updateGuidance()
        switch status {
        case .idle:
            statusLabel.text = sdk.error.map { "Error: \(Self.userFacingMessage(for: $0))" } ?? "Idle"
            applyButtonStyle(title: "Start", isPrimary: true)
            toggleButton.isEnabled = true
        case .starting:
            statusLabel.text = "Starting"
            toggleButton.isEnabled = false
        case .running:
            statusLabel.text = "Running"
            applyButtonStyle(title: "Stop", isPrimary: false)
            toggleButton.isEnabled = true
        case .stopping:
            statusLabel.text = "Stopping"
            toggleButton.isEnabled = false
        case .error:
            statusLabel.text = sdk.error.map { "Error: \(Self.userFacingMessage(for: $0))" } ?? "Error"
            applyButtonStyle(title: "Start", isPrimary: true)
            toggleButton.isEnabled = true
        @unknown default:
            statusLabel.text = "-"
        }
    }

    private func updateError(_ error: SmartSpectraError?) {
        guard let error else {
            if sdk.processingStatus == .idle {
                statusLabel.text = "Idle"
            }
            return
        }

        statusLabel.text = "Error: \(Self.userFacingMessage(for: error))"
    }

    // MARK: - Actions

    @IBAction private func cameraTapped() {
        guard cameraTask == nil, sdk.processingStatus == .idle || sdk.processingStatus == .error else { return }
        cameraButton.isEnabled = false
        cameraButton.configuration?.showsActivityIndicator = true
        cameraTask = Task { @MainActor in
            defer {
                cameraTask = nil
                cameraButton.configuration?.showsActivityIndicator = false
                cameraButton.isEnabled = sdk.processingStatus == .idle || sdk.processingStatus == .error
            }
            do {
                if sdk.processingStatus == .error {
                    try await sdk.reset()
                    // reset() clears the SDK's statuses without calling onMetricStatusChanged.
                    clearMetricStatusViews()
                }
                try Task.checkCancellation()
                let cameras = try SmartSpectraSDK.availableCameras()
                guard sdk.processingStatus == .idle else { return }
                let picker = UIAlertController(
                    title: "Select Camera",
                    message: cameras.isEmpty
                        ? "No cameras found. Check camera permission, connect a camera, then refresh."
                        : "Choose a camera for the next measurement.",
                    preferredStyle: .actionSheet
                )
                picker.addAction(UIAlertAction(title: "Default", style: .default) { [weak self] _ in
                    self?.selectCamera(.default)
                })
                for camera in cameras {
                    let facing: String = switch camera.facing {
                    case .front: "Front"
                    case .back: "Back"
                    case .unknown: "Unknown facing"
                    }
                    let lens: String = switch camera.lensType {
                    case .wideAngle: "Wide-angle"
                    case .ultraWide: "Ultra-wide"
                    case .telephoto: "Telephoto"
                    case .unknown: "Unknown lens"
                    }
                    let label = "\(camera.name ?? "Camera") · \(facing) · \(lens) · ID: \(camera.id)"
                    picker.addAction(UIAlertAction(title: label, style: .default) { [weak self] _ in
                        self?.selectCamera(.byId(camera.id))
                    })
                }
                picker.addAction(UIAlertAction(title: "Refresh", style: .default) { [weak self, weak picker] _ in
                    picker?.dismiss(animated: true) { self?.cameraTapped() }
                })
                picker.addAction(UIAlertAction(title: "Cancel", style: .cancel))
                picker.popoverPresentationController?.sourceView = cameraButton
                picker.popoverPresentationController?.sourceRect = cameraButton.bounds
                cameraAlert = picker
                present(picker, animated: true)
            } catch is CancellationError {
                // Leaving the screen cancels recovery/discovery.
            } catch {
                statusLabel.text = "Error: \(Self.userFacingMessage(for: error))"
            }
        }
    }

    private func selectCamera(_ selection: CameraSelection) {
        do {
            try sdk.useCamera(selection)
            statusLabel.text = "Camera selected for the next measurement."
        } catch {
            statusLabel.text = "Error: \(Self.userFacingMessage(for: error))"
        }
    }

    override func viewDidDisappear(_ animated: Bool) {
        super.viewDidDisappear(animated)
        cameraTask?.cancel()
        cameraAlert?.dismiss(animated: false)
        cameraAlert = nil
    }

    @IBAction private func insightTapped() {
        guard sdk.processingStatus == .running else { return }
        insightButton.isEnabled = false
        insightButton.configuration?.showsActivityIndicator = true
        insightLabel.text = "Analyzing\u{2026}"
        do {
            try sdk.requestInsight("Give a short, user-friendly analysis of the current heart rate, breathing rate, arterial pressure trace, and electrodermal activity.")
        } catch {
            insightLabel.text = "Error: \(Self.userFacingMessage(for: error))"
            insightButton.isEnabled = true
            insightButton.configuration?.showsActivityIndicator = false
        }
    }

    @IBAction private func toggleTapped() {
        Task {
            do {
                if sdk.processingStatus == .running {
                    try await sdk.stop()
                } else {
                    heartRateLabel.text = "-- bpm"
                    heartRateLabel.textColor = coralColor
                    breathingRateLabel.text = "-- brpm"
                    edaLabel.text = "EDA Proxy"
                    insightLabel.text = "Tap Ask AI to get an analysis of your vitals."
                    breathingGraphView.reset()
                    bloodPressureGraphView.reset()
                    edaGraphView.reset()
                    clearMetricStatusViews()
                    resetBmiLine(text: "BMI  measuring…")
                    do {
                        try await sdk.start()
                    } catch {
                        clearMetricStatusViews()
                        throw error
                    }
                }
            } catch {
                statusLabel.text = "Error: \(Self.userFacingMessage(for: error))"
                applyButtonStyle(title: "Start", isPrimary: true)
                toggleButton.isEnabled = true
            }
        }
    }

    // MARK: - Error Handling

    private static func userFacingMessage(for error: Error) -> String {
        guard let sdkError = error as? SmartSpectraError else {
            return error.localizedDescription
        }
        switch sdkError.code {
        case .authenticationFailed:
            return "Authentication failed. Check your API key."
        case .creditExhausted:
            return "Account credits exhausted."
        case .networkError:
            return sdkError.retryable
                ? "Network issue — please try again."
                : "Network error: \(sdkError.message)"
        case .inputUnavailable:
            return "Camera is unavailable. Check permissions."
        case .configurationFailed:
            return "Configuration failed: \(sdkError.message)"
        case .invalidState:
            return "SDK is in an invalid state for this action."
        case .serverError, .processingFailed, .frameConversionFailed, .nonMonotonicTimestamp,
             .timestampGap, .metricNotAuthorized, .sustainedLowFrameRate:
            return sdkError.message
        }
    }
}
