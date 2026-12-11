// MainActivity.kt
// Copyright (C) 2026 Presage Technologies, Inc.
//
// SPDX-License-Identifier: LicenseRef-Proprietary

package com.presagetech.smartspectra_minimal

import android.Manifest
import android.content.pm.PackageManager
import android.os.Bundle
import android.view.View
import android.widget.TextView
import androidx.activity.result.contract.ActivityResultContracts
import androidx.appcompat.app.AppCompatActivity
import androidx.appcompat.app.AlertDialog
import androidx.camera.view.PreviewView
import androidx.core.content.ContextCompat
import androidx.core.view.isVisible
import androidx.lifecycle.MutableLiveData
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import androidx.lifecycle.lifecycleScope
import androidx.lifecycle.viewModelScope
import com.google.android.material.button.MaterialButton
import com.google.android.material.materialswitch.MaterialSwitch
import com.presagetech.smartspectra.CameraSelection
import com.presagetech.smartspectra.CameraLensType
import com.presagetech.smartspectra.CameraFacing
import com.presagetech.smartspectra.MetricState
import com.presagetech.smartspectra.SmartSpectraException
import com.presagetech.smartspectra.SmartSpectraConfig
import com.presagetech.smartspectra.ProcessingStatus
import com.presagetech.smartspectra.SmartSpectraSdk
import com.presagetech.smartspectra.ValidationCode
import com.presagetech.smartspectra.ValidationStatus
import com.presagetech.smartspectra.proto.MetricTypesProto.MetricType
import com.presagetech.smartspectra.proto.MetricsProto.MeasurementWithConfidence
import kotlin.math.roundToInt
import kotlinx.coroutines.launch
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Job

// BMI is sent once and metricsFlow does not replay it, so keep it outside the activity:
// it survives rotation and arrives while the activity is stopped.
class BmiViewModel : ViewModel() {
    val bmi = MutableLiveData<MeasurementWithConfidence?>()

    init {
        viewModelScope.launch {
            SmartSpectraSdk.shared.metricsFlow.collect { if (it.hasBmi()) bmi.value = it.bmi }
        }
    }
}

class MainActivity : AppCompatActivity() {
    private val sdk by lazy { SmartSpectraSdk.shared }
    private val bmiModel by lazy { ViewModelProvider(this)[BmiViewModel::class.java] }

    // Set your API key from https://physiology.presagetech.com/auth/login
    private var apiKey = "YOUR_API_KEY"

    private lateinit var previewView: PreviewView
    private lateinit var heartRateLabel: TextView
    private lateinit var breathingRateLabel: TextView
    private lateinit var breathingGraphView: SignalGraphView
    private lateinit var arterialPressureGraphView: SignalGraphView
    private lateinit var edaLabel: TextView
    private lateinit var edaGraphView: SignalGraphView
    private lateinit var validationLabel: TextView
    private lateinit var metricStatusLabel: TextView
    private lateinit var bmiSwitch: MaterialSwitch
    private lateinit var statusLabel: TextView
    private lateinit var toggleButton: MaterialButton
    private lateinit var cameraButton: MaterialButton
    private var cameraDiscovery: Job? = null
    private var cameraDialog: AlertDialog? = null
    private lateinit var insightLabel: TextView
    private lateinit var insightButton: MaterialButton

    private var latestProcessingStatus: ProcessingStatus? = null
    private var latestValidationStatus: ValidationStatus? = null
    private var pendingInsightRequestId: Int? = null
    private var latestBreathingTimestamp: Long = Long.MIN_VALUE
    private var latestPressureTimestamp: Long = Long.MIN_VALUE
    private var latestEdaTimestamp: Long = Long.MIN_VALUE

    private val cameraPermissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestPermission(),
    ) { granted ->
        if (granted) {
            startProcessing()
        } else {
            statusLabel.text = getString(R.string.status_permission_required)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        sdk.config.apiKey = apiKey
        sdk.config.imageOutputEnabled = false
        // The SDK defaults to camera capture. Preserve any previously selected ID.
        sdk.config.requestedMetrics =
            SmartSpectraConfig.breathingMetrics +
            SmartSpectraConfig.cardioMetrics +
            SmartSpectraConfig.edaMetrics
        setContentView(R.layout.activity_main)

        previewView = findViewById(R.id.preview_view)
        sdk.config.previewSurfaceProvider = previewView.surfaceProvider
        heartRateLabel = findViewById(R.id.heart_rate_label)
        breathingRateLabel = findViewById(R.id.breathing_rate_label)
        breathingGraphView = findViewById(R.id.breathing_graph_view)
        arterialPressureGraphView = findViewById(R.id.arterial_pressure_graph_view)
        edaLabel = findViewById(R.id.eda_label)
        edaGraphView = findViewById(R.id.eda_graph_view)
        validationLabel = findViewById(R.id.validation_label)
        metricStatusLabel = findViewById(R.id.metric_status_label)
        bmiSwitch = findViewById(R.id.bmi_switch)
        statusLabel = findViewById(R.id.status_label)
        toggleButton = findViewById(R.id.toggle_button)
        cameraButton = findViewById(R.id.camera_button)
        insightLabel = findViewById(R.id.insight_label)
        insightButton = findViewById(R.id.insight_button)

        toggleButton.setOnClickListener { toggleProcessing() }
        cameraButton.setOnClickListener { showCameraPicker() }
        insightButton.setOnClickListener { requestInsight() }
        // BMI is opt-in; the requested metrics apply at the next start.
        bmiSwitch.setOnCheckedChangeListener { _, checked ->
            val others = sdk.config.requestedMetrics.orEmpty() - MetricType.BMI
            sdk.config.requestedMetrics = if (checked) others + MetricType.BMI else others
        }

        bindSdk()
        renderInitialState()
    }

    override fun onPause() {
        super.onPause()
        lifecycleScope.launch {
            when (sdk.processingStatus.value) {
                ProcessingStatus.RUNNING,
                ProcessingStatus.STARTING,
                ProcessingStatus.STOPPING,
                -> runCatching { sdk.stop() }
                else -> Unit
            }
        }
    }

    override fun onStop() {
        cameraDiscovery?.cancel()
        cameraDialog?.dismiss()
        cameraDialog = null
        super.onStop()
    }

    private fun showCameraPicker() {
        if (!canSelectCamera(sdk.processingStatus.value) || cameraDiscovery?.isActive == true) return
        cameraButton.isEnabled = false
        statusLabel.setText(R.string.camera_loading)
        cameraDiscovery = lifecycleScope.launch {
            try {
                // ERROR is not selectable in the SDK until failed-start cleanup completes.
                if (sdk.processingStatus.value == ProcessingStatus.ERROR) sdk.stop()
                val cameras = SmartSpectraSdk.availableCameras(applicationContext)
                if (sdk.processingStatus.value != ProcessingStatus.IDLE) return@launch
                val labels = listOf(getString(R.string.camera_default)) + cameras.map { camera ->
                    val facing = getString(when (camera.facing) {
                        CameraFacing.FRONT -> R.string.camera_front
                        CameraFacing.BACK -> R.string.camera_back
                        CameraFacing.UNKNOWN -> R.string.camera_unknown
                    })
                    val lens = getString(when (camera.lensType) {
                        CameraLensType.WIDE_ANGLE -> R.string.camera_wide_angle
                        CameraLensType.ULTRA_WIDE -> R.string.camera_ultra_wide
                        CameraLensType.TELEPHOTO -> R.string.camera_telephoto
                        CameraLensType.UNKNOWN -> R.string.camera_unknown_lens
                    })
                    getString(R.string.camera_label,
                        camera.name ?: getString(R.string.camera_unnamed), facing, camera.id, lens)
                }
                statusLabel.setText(if (cameras.isEmpty()) R.string.camera_empty else R.string.status_idle)
                cameraDialog = AlertDialog.Builder(this@MainActivity)
                    .setTitle(R.string.camera_select)
                    .setItems(labels.toTypedArray()) { _, index ->
                        try {
                            val selection = if (index == 0) CameraSelection.Default
                                else CameraSelection.ById(cameras[index - 1].id)
                            // Rechecks SDK state if startup raced with the picker.
                            sdk.useCamera(selection)
                            statusLabel.text = getString(R.string.camera_selected, labels[index])
                        } catch (error: Exception) {
                            showCameraError(error)
                        }
                    }
                    .setNeutralButton(R.string.camera_refresh) { _, _ -> showCameraPicker() }
                    .setNegativeButton(android.R.string.cancel, null)
                    .show()
            } catch (error: CancellationException) {
                throw error
            } catch (error: Exception) {
                showCameraError(error)
            } finally {
                cameraButton.isEnabled = canSelectCamera(sdk.processingStatus.value)
            }
        }
    }

    private fun canSelectCamera(status: ProcessingStatus?): Boolean =
        status == ProcessingStatus.IDLE || status == ProcessingStatus.ERROR

    private fun showCameraError(error: Exception) {
        statusLabel.text = getString(R.string.status_error,
            (error as? SmartSpectraException)?.error?.message ?: getString(R.string.camera_failed))
    }

    private fun bindSdk() {
        sdk.processingStatus.observe(this) { updateProcessingStatus(it) }
        sdk.validationStatus.observe(this) { status ->
            latestValidationStatus = status
            updateValidationHint()
        }
        sdk.error.observe(this) { error ->
            if (error != null) {
                statusLabel.text = getString(R.string.status_error, error.message)
            }
        }
        // The SDK keeps the latest status per requested metric and clears it on start and reset.
        sdk.metricStatuses.observe(this) { renderMetricStatuses() }
        bmiModel.bmi.observe(this) { renderMetricStatuses() }
        sdk.metrics.observe(this) { metrics ->
            if (metrics == null) return@observe

            if (metrics.hasCardio()) {
                val pulse = metrics.cardio.pulseRateList
                    .lastOrNull { it.timestamp > 0 }
                    ?.value
                    ?.roundToInt()
                if (pulse != null) {
                    heartRateLabel.text = getString(R.string.heart_rate_value_format, pulse)
                }
            }

            if (metrics.hasBreathing()) {
                if (metrics.breathing.rateCount > 0) {
                    val breathingRate = metrics.breathing.rateList.last().value.roundToInt()
                    breathingRateLabel.text = getString(
                        R.string.breathing_rate_value_format,
                        breathingRate,
                    )
                }

                val newBreathingSamples = metrics.breathing.upperTraceList
                    .filter { it.timestamp > latestBreathingTimestamp }
                if (newBreathingSamples.isNotEmpty()) {
                    latestBreathingTimestamp = newBreathingSamples.last().timestamp
                    breathingGraphView.appendValues(newBreathingSamples.map { it.value })
                }
            }

            if (metrics.hasCardio()) {
                val newPressureSamples = metrics.cardio.arterialPressureTraceList
                    .filter { it.timestamp > latestPressureTimestamp }
                if (newPressureSamples.isNotEmpty()) {
                    latestPressureTimestamp = newPressureSamples.last().timestamp
                    arterialPressureGraphView.appendValues(newPressureSamples.map { it.value })
                }
            }

            if (metrics.hasEda()) {
                val newEdaSamples = metrics.eda.traceList
                    .filter { it.timestamp > latestEdaTimestamp }
                if (newEdaSamples.isNotEmpty()) {
                    latestEdaTimestamp = newEdaSamples.last().timestamp
                    edaGraphView.appendValues(newEdaSamples.map { it.value })
                    edaLabel.text = getString(
                        R.string.eda_value_format,
                        newEdaSamples.last().value,
                    )
                }
            }
        }

        sdk.insight.observe(this) { insight ->
            if (insight == null || insight.requestId != pendingInsightRequestId) return@observe

            insightLabel.text = when {
                insight.hasAnalysis() -> insight.analysis
                else -> getString(R.string.insight_error)
            }
            pendingInsightRequestId = null
            insightButton.isEnabled = true
            insightButton.text = getString(R.string.insight_button)
        }
    }

    // One line per metric: state, progress when known, then the hint, why it failed, or BMI's value.
    private fun renderMetricStatuses() {
        val statuses = sdk.metricStatuses.value.orEmpty()
        metricStatusLabel.isVisible = statuses.isNotEmpty()
        metricStatusLabel.text = statuses.values.sortedBy { it.metric.number }.joinToString("\n") { status ->
            buildString {
                append(status.metric.name).append(": ").append(status.state.name)
                status.progress?.let { append(' ').append((it * 100).roundToInt()).append('%') }
                val detail = when (status.state) {
                    MetricState.NEEDS_ACTION -> status.validation.hint
                    MetricState.FAILED -> failureReason(status.validation.code)?.let(::getString)
                    MetricState.DONE -> bmiModel.bmi.value?.takeIf { status.metric == MetricType.BMI }?.let {
                        // A whole number with its confidence; `value` keeps one decimal.
                        getString(R.string.bmi_value_format, it.value.roundToInt(), it.confidence.roundToInt())
                    }
                    else -> null
                }
                if (!detail.isNullOrBlank()) append(" – ").append(detail)
            }
        }
    }

    private fun failureReason(code: ValidationCode): Int? = when (code) {
        ValidationCode.INSUFFICIENT_VALID_INPUT -> R.string.failed_insufficient_input
        ValidationCode.SIGNAL_QUALITY_TOO_LOW -> R.string.failed_signal_quality
        ValidationCode.RESULT_BELOW_SUPPORTED_RANGE -> R.string.failed_below_range
        ValidationCode.RESULT_ABOVE_SUPPORTED_RANGE -> R.string.failed_above_range
        ValidationCode.CAPTURE_TIMED_OUT -> R.string.failed_timed_out
        ValidationCode.PROCESSING_ERROR -> R.string.failed_processing_error
        else -> null
    }

    private fun renderInitialState() {
        resetMeasurementUi()
        statusLabel.text = getString(R.string.status_idle)
        insightButton.isEnabled = true
    }

    private fun toggleProcessing() {
        when (sdk.processingStatus.value) {
            ProcessingStatus.RUNNING -> lifecycleScope.launch { runCatching { sdk.stop() } }
            ProcessingStatus.STARTING, ProcessingStatus.STOPPING -> Unit
            else -> startProcessing()
        }
    }

    private fun startProcessing() {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.CAMERA)
            != PackageManager.PERMISSION_GRANTED
        ) {
            cameraPermissionLauncher.launch(Manifest.permission.CAMERA)
            return
        }
        lifecycleScope.launch {
            resetMeasurementUi()
            bmiModel.bmi.value = null
            runCatching { sdk.start() }
                .onFailure {
                    statusLabel.text = getString(
                        R.string.status_error,
                        it.message ?: getString(R.string.status_error_fallback),
                    )
                }
        }
    }

    private fun requestInsight() {
        if (sdk.processingStatus.value != ProcessingStatus.RUNNING) return
        insightButton.isEnabled = false
        insightButton.text = getString(R.string.insight_loading)
        pendingInsightRequestId = runCatching {
            sdk.requestInsight(getString(R.string.insight_prompt))
        }.onFailure {
            insightLabel.text = getString(R.string.insight_error)
            insightButton.isEnabled = true
            insightButton.text = getString(R.string.insight_button)
        }.getOrNull()
    }

    private fun updateProcessingStatus(status: ProcessingStatus?) {
        latestProcessingStatus = status
        cameraButton.isEnabled = canSelectCamera(status) && cameraDiscovery?.isActive != true
        bmiSwitch.isEnabled = status == null || canSelectCamera(status)
        if (status != ProcessingStatus.IDLE) cameraDialog?.dismiss()
        updateValidationHint()
        when (status) {
            ProcessingStatus.IDLE -> {
                statusLabel.text = getString(R.string.status_idle)
                toggleButton.text = getString(R.string.toggle_start)
                toggleButton.isEnabled = true
            }
            ProcessingStatus.STARTING -> {
                statusLabel.text = getString(R.string.status_starting)
                toggleButton.text = getString(R.string.toggle_starting)
                toggleButton.isEnabled = false
            }
            ProcessingStatus.RUNNING -> {
                statusLabel.text = getString(R.string.status_running)
                toggleButton.text = getString(R.string.toggle_stop)
                toggleButton.isEnabled = true
            }
            ProcessingStatus.STOPPING -> {
                statusLabel.text = getString(R.string.status_stopping)
                toggleButton.text = getString(R.string.toggle_stopping)
                toggleButton.isEnabled = false
            }
            ProcessingStatus.ERROR -> {
                toggleButton.text = getString(R.string.toggle_start)
                toggleButton.isEnabled = true
            }
            null -> Unit
        }
    }

    // Show the SDK's positioning/lighting guidance (e.g. "No face found", "Too dark")
    // while a measurement is starting or running; hide it otherwise.
    private fun updateValidationHint() {
        val hint = latestValidationStatus?.hint.orEmpty()
        val showHint = hint.isNotBlank() &&
            latestProcessingStatus in setOf(ProcessingStatus.STARTING, ProcessingStatus.RUNNING)
        if (showHint) {
            validationLabel.text = hint
            validationLabel.visibility = View.VISIBLE
        } else {
            validationLabel.visibility = View.GONE
        }
    }

    private fun resetGraphs() {
        latestBreathingTimestamp = Long.MIN_VALUE
        latestPressureTimestamp = Long.MIN_VALUE
        latestEdaTimestamp = Long.MIN_VALUE
        breathingGraphView.reset()
        arterialPressureGraphView.reset()
        edaGraphView.reset()
    }

    private fun resetMeasurementUi() {
        resetGraphs()
        latestValidationStatus = null
        updateValidationHint()
        heartRateLabel.text = getString(R.string.heart_rate_placeholder)
        breathingRateLabel.text = getString(R.string.breathing_rate_placeholder)
        edaLabel.text = getString(R.string.eda_placeholder)
        insightLabel.text = getString(R.string.insight_placeholder)
        pendingInsightRequestId = null
        insightButton.text = getString(R.string.insight_button)
        insightButton.isEnabled = true
    }
}
