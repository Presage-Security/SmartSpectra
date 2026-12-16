// main.cc
// Copyright (C) 2024-2026 Presage Technologies, Inc.
//
// SPDX-License-Identifier: LicenseRef-Proprietary

// full_example: Feature-rich SmartSpectra desktop sample.
//
// Demonstrates SmartSpectra with HUD overlay, metric plotters,
// camera tuning, video file playback, metrics saving, and keyboard controls.
//
// Usage:
//   ./full_example --api_key=YOUR_KEY [--camera_device_index=0] [--input_video_path=video.mp4]

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <absl/flags/flag.h>
#include <absl/flags/parse.h>
#include <absl/flags/usage.h>
#include <absl/strings/str_cat.h>
#include <absl/strings/str_join.h>
#include <google/protobuf/util/json_util.h>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>

#include <smartspectra/messages/metric_types.h>
#include <smartspectra/smartspectra.h>
#include <smartspectra/smartspectra_config.h>
#include <smartspectra/smartspectra_types.h>
#include <smartspectra/input_source.h>

#include "opencv_hud.hpp"
#include "opencv_label.hpp"
#include "opencv_trace_plotter.hpp"

namespace spectra = presage::smartspectra;

spectra::FrameTransform ParseFrameTransform(const std::string& s) {
    if (s == "none" || s == "None" || s == "NONE") return spectra::FrameTransform::kNone;
    if (s == "cw90" || s == "CW90" || s == "clockwise90") return spectra::FrameTransform::kRotate90CW;
    if (s == "ccw90" || s == "CCW90" || s == "counterclockwise90") return spectra::FrameTransform::kRotate90CCW;
    if (s == "rot180" || s == "180" || s == "rotate180") return spectra::FrameTransform::kRotate180;
    if (s == "mirror_h" || s == "mirror_horizontal") return spectra::FrameTransform::kMirrorHorizontal;
    if (s == "mirror_v" || s == "mirror_vertical") return spectra::FrameTransform::kMirrorVertical;
    std::cerr << "Unknown input_transform_mode '" << s << "', using none\n";
    return spectra::FrameTransform::kNone;
}

// region ==================================== CAMERA PARAMETERS =======================================================
ABSL_FLAG(int, camera_device_index, 0, "The index of the camera device to use.");
ABSL_FLAG(bool, list_cameras, false, "List camera IDs and exit without authentication (Linux/macOS/Windows).");
ABSL_FLAG(std::string, camera_id, "", "Exact discovered camera ID; overrides camera_device_index (Linux/macOS/Windows).");
ABSL_FLAG(int, capture_width_px, 1280, "Capture width in pixels.");
ABSL_FLAG(int, capture_height_px, 720, "Capture height in pixels.");
ABSL_FLAG(int, capture_fps, 30, "Capture frames per second.");
ABSL_FLAG(std::string, input_video_path, "", "Path to video file (omit for camera).");
ABSL_FLAG(std::string, input_video_time_path, "", "Path to timestamp file (ms per line).");
ABSL_FLAG(std::string, input_transform_mode, "none",
          "Spatial transform: none, cw90, ccw90, rot180, mirror_h, mirror_v.");
// endregion ===========================================================================================================
// region ======================== GUI / INTERACTION SETTINGS ==========================================================
ABSL_FLAG(bool, headless, false, "Disable GUI.");
ABSL_FLAG(bool, also_log_to_stderr, false, "Accepted for compatibility; logs are printed to stdout/stderr.");
ABSL_FLAG(int, interframe_delay, 20, "Delay (ms) between frames for cv::waitKey.");
// endregion ===========================================================================================================
// region ======================== GRAPH SETTINGS =====================================================================
ABSL_FLAG(std::vector<presage::smartspectra::MetricType>, requested_metrics,
          std::vector<presage::smartspectra::MetricType>(),
          "Comma-separated metrics. Entries from: " + presage::smartspectra::kAllMetricTypesString);
ABSL_FLAG(int, verbosity, 1, "Verbosity level.");
ABSL_FLAG(std::string, api_key, "", "API key for the Physiology service.");
// endregion ===========================================================================================================
// region ======================== OUTPUT SETTINGS =====================================================================
ABSL_FLAG(bool, save_metrics_to_disk, false, "Save metrics to disk.");
ABSL_FLAG(bool, use_accumulated_stream, false, "Use accumulated output stream for metrics.");
ABSL_FLAG(std::string, output_directory, "out", "Directory for saved metrics.");
ABSL_FLAG(std::string, video_output_directory, "",
          "If set, record the processed video (Motion-JPEG AVI) plus a per-frame "
          "timestamp sidecar into this directory during measurement.");
ABSL_FLAG(bool, enable_hud, true, "Enable HUD overlay.");
// endregion ===========================================================================================================

struct HudLayout {
    int hud_width = 1260;
    int hud_height = 400;
    int hud_left_margin = 10;
    int additional_plotters_width = 910;
};

HudLayout GetHudLayout(bool portrait_mode) {
    if (portrait_mode) {
        return {700, 400, 10, 500};
    }
    return {1260, 400, 10, 910};
}

// The HUD is laid out in fixed pixels, so a small video is first scaled up to fit this
// canvas and the rest is padded, instead of the overlay running off the frame.
cv::Size MinDisplaySize(bool portrait_mode) {
    return portrait_mode ? cv::Size(720, 1280) : cv::Size(1280, 720);
}

void FitToMinDisplaySize(cv::Mat& frame, const cv::Size& min_size) {
    if (frame.cols >= min_size.width && frame.rows >= min_size.height) return;
    const double scale = std::min(static_cast<double>(min_size.width) / frame.cols,
                                  static_cast<double>(min_size.height) / frame.rows);
    if (scale > 1.0) {
        cv::resize(frame, frame, cv::Size(), scale, scale, cv::INTER_LINEAR);
    }
    const int pad_x = std::max(0, min_size.width - frame.cols);
    const int pad_y = std::max(0, min_size.height - frame.rows);
    cv::copyMakeBorder(frame, frame, pad_y / 2, pad_y - pad_y / 2, pad_x / 2, pad_x - pad_x / 2,
                       cv::BORDER_CONSTANT, cv::Scalar(45, 45, 45));
}

template <typename T>
std::vector<spectra::gui::TraceSample> ToTraceSamples(
    const google::protobuf::RepeatedPtrField<T>& values) {
    std::vector<spectra::gui::TraceSample> converted;
    converted.reserve(values.size());
    for (const auto& value : values) {
        converted.push_back({value.timestamp(), value.value(), value.stable()});
    }
    return converted;
}

std::vector<spectra::gui::ConfidenceSample> ToConfidenceSamples(
    const google::protobuf::RepeatedPtrField<presage::smartspectra::MeasurementWithConfidence>& values) {
    std::vector<spectra::gui::ConfidenceSample> converted;
    converted.reserve(values.size());
    for (const auto& value : values) {
        converted.push_back({value.timestamp(), value.value(), value.stable(), value.confidence()});
    }
    return converted;
}

spectra::gui::ConfidenceSample ToHrvSample(const presage::smartspectra::Hrv& value) {
    return {
        value.timestamp(),
        static_cast<float>(value.rmssd()),
        value.stable(),
        value.confidence()
    };
}

// Serializes metrics to JSON; logs and returns false on failure.
bool MetricsToJson(const presage::smartspectra::Metrics& metrics,
                   const google::protobuf::util::JsonPrintOptions& opts, std::string& json) {
    if (const auto status = google::protobuf::util::MessageToJsonString(metrics, &json, opts);
        !status.ok()) {
        std::cerr << "Failed to convert metrics to JSON: " << status.message() << '\n';
        return false;
    }
    return true;
}

int main(int argc, char** argv) {
    absl::SetProgramUsageMessage(
        "Run Presage SmartSpectra C++ REST Continuous Example.\n"
        "Hit 'q' to quit.");
    absl::ParseCommandLine(argc, argv);

    if (absl::GetFlag(FLAGS_list_cameras)) {
        std::vector<spectra::CameraInfo> cameras;
        if (auto error = spectra::SmartSpectra::AvailableCameras(cameras); !error.ok()) {
            std::cerr << error.FullMessage() << '\n';
            return EXIT_FAILURE;
        }
        for (const auto& camera : cameras) {
            const char* facing = camera.facing == spectra::CameraFacing::kFront ? "front" :
                                 camera.facing == spectra::CameraFacing::kBack ? "back" : "unknown";
            const char* lens = camera.lens_type == spectra::CameraLensType::kWideAngle ? "wide-angle" :
                               camera.lens_type == spectra::CameraLensType::kUltraWide ? "ultra-wide" :
                               camera.lens_type == spectra::CameraLensType::kTelephoto ? "telephoto" : "unknown";
            std::cout << camera.id << '\t' << camera.name.value_or("Unnamed camera")
                      << '\t' << facing << '\t' << lens << '\n';
        }
        return EXIT_SUCCESS;
    }

    const std::string camera_id = absl::GetFlag(FLAGS_camera_id);
    const std::string video_path = absl::GetFlag(FLAGS_input_video_path);
    if (!camera_id.empty() && !video_path.empty()) {
        std::cerr << "Choose either --camera_id or --input_video_path.\n";
        return EXIT_FAILURE;
    }

    int verbosity = absl::GetFlag(FLAGS_verbosity);
    bool headless = absl::GetFlag(FLAGS_headless);
    bool enable_hud = absl::GetFlag(FLAGS_enable_hud) && !headless;
    bool save_metrics = absl::GetFlag(FLAGS_save_metrics_to_disk);
    bool use_accumulated = absl::GetFlag(FLAGS_use_accumulated_stream);
    std::string output_dir = absl::GetFlag(FLAGS_output_directory);

    // --- SmartSpectra config ---
    spectra::SmartSpectraConfig config;
    config.api_key = absl::GetFlag(FLAGS_api_key);

    auto requested = absl::GetFlag(FLAGS_requested_metrics);
    if (requested.empty()) {
        config.requested_metrics = spectra::SmartSpectraConfig::DefaultSupportedMetrics();
    } else {
        config.requested_metrics = std::move(requested);
    }
    config.enable_accumulated_output = use_accumulated && save_metrics;

    // Optional: record the processed video via the SDK's built-in Motion-JPEG
    // AVI writer (+ timestamp sidecar) for later replay through --input_video_path.
    if (const std::string rec_dir = absl::GetFlag(FLAGS_video_output_directory);
        !rec_dir.empty()) {
        config.video_output_directory = rec_dir;
    }

    // Capture before config is moved into SmartSpectra; the HUD layout and the
    // OnMetrics gate both key off whether EDA was requested at config time.
    const bool eda_requested =
        std::find(config.requested_metrics.begin(),
                  config.requested_metrics.end(),
                  spectra::MetricType::EDA_TRACE) != config.requested_metrics.end();

    spectra::SmartSpectra smart_spectra(std::move(config));

    std::cout << "SmartSpectra version: " << spectra::SmartSpectra::version << '\n';

    auto frame_transform = ParseFrameTransform(absl::GetFlag(FLAGS_input_transform_mode));

    // --- HUD + plotter setup ---
    // Portrait mode when using 90° rotation (camera mounted sideways).
    bool portrait_mode = (frame_transform == spectra::FrameTransform::kRotate90CW ||
                          frame_transform == spectra::FrameTransform::kRotate90CCW);
    HudLayout layout = GetHudLayout(portrait_mode);

    // Every trace shares one time axis: the last kPlotWindowUs up to the newest frame, on the
    // frames' clock (the measurements' timestamps, microseconds). A trace that arrives late, as
    // the experimental breathing model's does, ends short of the right edge instead of being
    // shifted, so a breath lines up across the plots.
    constexpr int64_t kPlotWindowUs = 20'000'000;
    constexpr int kPlotMaxPoints = 2000;  // the window caps them; this only bounds a fast trace
    spectra::gui::OpenCvHud hud(layout.hud_left_margin, 0, layout.hud_width, layout.hud_height,
                                eda_requested, kPlotMaxPoints);
    hud.SetTimeWindow(kPlotWindowUs);
    // The newest frame's timestamp, the axis' right edge.
    std::atomic<int64_t> plot_now_us{0};

    const int plot_h = 100, plot_label_w = 150, step = 110, label_off = 10;
    const int label_x = layout.hud_left_margin + layout.additional_plotters_width + label_off;

    auto make_plotter = [&](int y) {
        spectra::gui::OpenCvTracePlotter plotter(layout.hud_left_margin, y, layout.additional_plotters_width,
                                                 plot_h, kPlotMaxPoints);
        plotter.SetTimeWindow(kPlotWindowUs);
        return plotter;
    };
    auto make_label = [&](const std::string& text, int y) {
        return spectra::gui::OpenCvLabel(label_x, y, plot_label_w, plot_h, text);
    };

    int plotter_y = 450 + step;
    spectra::gui::OpenCvTracePlotter abdomen_plotter = make_plotter(plotter_y);
    spectra::gui::OpenCvLabel abdomen_label = make_label("Breathing (Abdomen)", plotter_y);
    plotter_y += step;
    spectra::gui::OpenCvTracePlotter glute_plotter = make_plotter(plotter_y);
    spectra::gui::OpenCvLabel glute_label = make_label("Micromotion (Glutes)", plotter_y);
    plotter_y += step;
    spectra::gui::OpenCvTracePlotter knee_plotter = make_plotter(plotter_y);
    spectra::gui::OpenCvLabel knee_label = make_label("Micromotion (Knees)", plotter_y);

    presage::smartspectra::Metrics accumulated_metrics;
    std::atomic<spectra::ValidationCode> last_status{spectra::ValidationCode::kOk};

    // Protects hud, plotters, and accumulated_metrics.
    // Callbacks fire on graph scheduler threads; the main loop renders on the main thread.
    std::mutex hud_mutex;

    // Validation hint text, updated from the callback thread and rendered on
    // the frame each iteration of the main loop. Protected by hud_mutex
    // (held briefly under copy in the render path).
    std::string last_validation_hint;
    // Latest status of each requested metric. Protected by hud_mutex.
    std::map<spectra::MetricType, spectra::MetricStatus> metric_statuses;
    // BMI's estimate, delivered once on OnMetrics before its status turns kDone.
    // Protected by hud_mutex.
    std::string bmi_value;

    // --- Callbacks ---
    smart_spectra.SetOnValidationStatusChanged(
        [&last_status, &last_validation_hint, &hud_mutex, verbosity](
                const spectra::ValidationStatus& vs, int64_t ts) {
            auto previous = last_status.exchange(vs.code);
            {
                std::lock_guard<std::mutex> lock(hud_mutex);
                last_validation_hint = vs.hint;
            }
            if (verbosity > 0 && previous != vs.code) {
                std::cout << "Validation status: " << vs.code
                          << " (" << vs.hint << ")"
                          << " at " << ts << std::endl;
            }
        });

    // Per-metric status: each call lists only the metrics whose status changed.
    smart_spectra.SetOnMetricStatusChanged(
        [&metric_statuses, &hud_mutex, verbosity](
                const std::vector<spectra::MetricStatus>& changes, int64_t ts) {
            {
                std::lock_guard<std::mutex> lock(hud_mutex);
                for (const auto& status : changes) metric_statuses[status.metric] = status;
            }
            if (verbosity > 0) {
                for (const auto& status : changes) {
                    std::cout << "Metric status: " << spectra::MetricType_Name(status.metric)
                              << ' ' << status.state;
                    if (status.progress) {
                        std::cout << ' ' << static_cast<int>(*status.progress * 100) << '%';
                    }
                    // A code is set while the user has something to correct, and on kFailed
                    // to say why the metric failed.
                    if (status.validation.code != spectra::ValidationCode::kOk) {
                        std::cout << " (" << status.validation.code << ": "
                                  << status.validation.hint << ")";
                    }
                    std::cout << " at " << ts << std::endl;
                }
            }
        });

    smart_spectra.SetOnMetrics(
        [&hud, &hud_mutex, &accumulated_metrics, &abdomen_plotter,
         &glute_plotter, &knee_plotter, &bmi_value,
         enable_hud, save_metrics, use_accumulated, portrait_mode, eda_requested, verbosity](
            const presage::smartspectra::Metrics& metrics, int64_t) {
            {
                std::lock_guard<std::mutex> lock(hud_mutex);
                if (metrics.has_bmi()) {
                    // One estimate per session; kDone follows on the status callback. Shown as
                    // a whole number with its confidence; saved metrics keep one decimal.
                    bmi_value = cv::format("%.0f kg/m^2 (confidence %.0f/100)",
                                           metrics.bmi().value(), metrics.bmi().confidence());
                    if (verbosity > 0) std::cout << "BMI: " << bmi_value << std::endl;
                }
                if (save_metrics && !use_accumulated) {
                    accumulated_metrics.MergeFrom(metrics);
                }
                if (enable_hud) {
                    hud.UpdateWithEdgeCardio(
                        ToTraceSamples(metrics.cardio().arterial_pressure_trace()),
                        ToConfidenceSamples(metrics.cardio().pulse_rate())
                    );
                    hud.UpdateWithEdgeBreathing(
                        ToTraceSamples(metrics.breathing().upper_trace()),
                        ToTraceSamples(metrics.breathing().lower_trace()),
                        ToConfidenceSamples(metrics.breathing().rate())
                    );
                    if (!metrics.cardio().hrv().empty()) {
                        hud.UpdateWithEdgeHrv(ToHrvSample(*metrics.cardio().hrv().rbegin()));
                    }
                    if (eda_requested) {
                        // Gated on the requested-metrics config at startup, not the
                        // per-frame proto contents — the HUD only has an EDA row to
                        // update when EDA was requested.
                        hud.UpdateWithEdgeEda(ToTraceSamples(metrics.eda().trace()));
                    }
                }
                if (portrait_mode) {
                    if (!metrics.breathing().lower_trace().empty())
                        abdomen_plotter.UpdateTraceWithSample(
                            ToTraceSamples(metrics.breathing().lower_trace()).back());
                    if (!metrics.micromotion().glutes().empty())
                        glute_plotter.UpdateTraceWithSample(
                            ToTraceSamples(metrics.micromotion().glutes()).back());
                    if (!metrics.micromotion().knees().empty())
                        knee_plotter.UpdateTraceWithSample(
                            ToTraceSamples(metrics.micromotion().knees()).back());
                }
            }
            if (verbosity > 1) {
                std::string json;
                google::protobuf::util::JsonPrintOptions opts;
                opts.always_print_fields_with_no_presence = true;
                if (verbosity < 4) opts.add_whitespace = false;
                if (!MetricsToJson(metrics, opts, json)) return;
                std::cout << "Metrics";
                if (verbosity > 2) std::cout << ": " << json;
                std::cout << '\n';
            }
        });

    if (save_metrics && use_accumulated) {
        smart_spectra.SetOnAccumulatedMetrics(
            [&output_dir, verbosity](const presage::smartspectra::Metrics& metrics, int64_t) {
                std::filesystem::create_directories(output_dir);
                auto path = std::filesystem::path(output_dir) / "accumulated_metrics.json";
                std::string json;
                google::protobuf::util::JsonPrintOptions opts;
                opts.always_print_fields_with_no_presence = true;
                if (verbosity < 4) opts.add_whitespace = false;
                if (!MetricsToJson(metrics, opts, json)) return;
                std::ofstream(path) << json;
                if (verbosity > 0)
                    std::cout << "Saved accumulated metrics to: " << path.string() << '\n';
            });
    }

    smart_spectra.SetOnError([](const presage::smartspectra::SmartSpectraError& error) {
        std::cerr << error.FullMessage() << '\n';
    });

    // --- Display frame buffer (populated by OnVideoOutput callback for both modes) ---
    cv::Mat latest_display_frame;
    std::mutex display_frame_mutex;

    // All sources are push-based. Display frames come from OnVideoOutput callback.
    smart_spectra.SetOnVideoOutput(
        [&latest_display_frame, &display_frame_mutex, &plot_now_us](
            const spectra::FrameBuffer& fb, int64_t timestamp_us) {
            plot_now_us.store(timestamp_us);
            // Convert RGB FrameBuffer to BGR cv::Mat for display
            cv::Mat rgb(fb.height, fb.width, CV_8UC3,
                        const_cast<uint8_t*>(fb.data), fb.stride_bytes);
            cv::Mat bgr;
            cv::cvtColor(rgb, bgr, cv::COLOR_RGB2BGR);
            std::lock_guard<std::mutex> lock(display_frame_mutex);
            latest_display_frame = bgr;
        });

    // --- Video source (configure before Start) ---
    if (video_path.empty()) {
        auto camera = camera_id.empty()
            ? smart_spectra.UseCamera(absl::GetFlag(FLAGS_camera_device_index))
            : smart_spectra.UseCamera(spectra::CameraSelection::ById(camera_id));
        const auto source_error =
            camera
                .SetResolution(absl::GetFlag(FLAGS_capture_width_px),
                               absl::GetFlag(FLAGS_capture_height_px))
                .SetFps(absl::GetFlag(FLAGS_capture_fps))
                .SetFrameTransform(frame_transform)
                .Build();
        if (!source_error.ok()) {
            std::cerr << (source_error.message.empty()
                              ? "No camera available on this platform."
                              : source_error.message) << '\n';
            return EXIT_FAILURE;
        }
    } else {
        const auto source_error =
            smart_spectra.UseFile(video_path)
                .SetTimestamps(absl::GetFlag(FLAGS_input_video_time_path))
                .SetInterframeDelay(absl::GetFlag(FLAGS_interframe_delay))
                .SetFrameTransform(frame_transform)
                .Build();
        if (!source_error.ok()) {
            std::cerr << (source_error.message.empty()
                              ? "Failed to open video file: " + video_path
                              : source_error.message) << '\n';
            return EXIT_FAILURE;
        }
    }

    // --- Start (Initialize + begin session) ---
    if (const auto err = smart_spectra.Start(); !err.ok()) {
        std::cerr << err.FullMessage() << '\n';
        return EXIT_FAILURE;
    }

    if (!headless) {
        std::cout << "Press 'q' to quit.\n";
    }

    // --- Frame loop ---
    auto log_render_err = [](bool ok, const char* what) {
        if (!ok) std::cerr << what << " render skipped\n";
    };
    const auto edge_color = cv::Scalar(0, 165, 255);
    int interframe_delay = absl::GetFlag(FLAGS_interframe_delay);

    cv::Mat frame;
    bool running = true;
    bool session_failed = false;
    bool session_ended_reported = false;
    while (running) {
        const auto status = smart_spectra.GetStatus();
        if (status == spectra::ProcessingStatus::kError) {
            session_failed = true;
            break;
        }

        // The session ends by itself once every requested metric is final, or at end of file.
        const bool session_ended = status != spectra::ProcessingStatus::kStarting &&
                                   status != spectra::ProcessingStatus::kRunning &&
                                   status != spectra::ProcessingStatus::kStopping;
        // Headless has no key handler: exit once the session ends.
        if (headless && session_ended) {
            running = false;
            break;
        }
        if (session_ended && !session_ended_reported) {
            session_ended_reported = true;
            std::cout << "Session complete. Press 'q' to close the window.\n";
        }
        // Display frames come from OnVideoOutput callback for both camera and file
        {
            std::lock_guard<std::mutex> lock(display_frame_mutex);
            frame = latest_display_frame.clone();
        }
        if (frame.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(interframe_delay));
            if (!headless) {
                char key = cv::waitKey(1) & 0xFF;
                if (key == 'q' || key == 27) running = false;
            }
            continue;
        }


        if (!headless) FitToMinDisplaySize(frame, MinDisplaySize(portrait_mode));

        // HUD rendering on display frame (lock shared with callback threads)
        if (enable_hud) {
            std::lock_guard<std::mutex> lock(hud_mutex);
            const int64_t now_us = plot_now_us.load();
            hud.SetNow(now_us);
            abdomen_plotter.SetNow(now_us);
            glute_plotter.SetNow(now_us);
            knee_plotter.SetNow(now_us);
            log_render_err(hud.Render(frame), "HUD");
            if (portrait_mode) {
                log_render_err(abdomen_plotter.Render(frame, edge_color), "Abdomen trace");
                log_render_err(abdomen_label.Render(frame, edge_color), "Abdomen label");
                log_render_err(glute_plotter.Render(frame, edge_color), "Glute trace");
                log_render_err(glute_label.Render(frame, edge_color), "Glute label");
                log_render_err(knee_plotter.Render(frame, edge_color), "Knee trace");
                log_render_err(knee_label.Render(frame, edge_color), "Knee label");
            }
            // Validation banner: code + hint pinned to the top of the frame.
            const auto code = last_status.load(std::memory_order_relaxed);
            const bool ok = (code == spectra::ValidationCode::kOk);
            const std::string banner =
                std::string(spectra::ToString(code)) +
                (last_validation_hint.empty() ? std::string{}
                                              : ": " + last_validation_hint);
            const cv::Scalar bg = ok ? cv::Scalar(30, 80, 30) : cv::Scalar(20, 20, 160);
            const cv::Scalar fg = cv::Scalar(240, 240, 240);
            const int row_h = 28;
            cv::rectangle(frame, cv::Rect(0, 0, frame.cols, row_h),
                          bg, cv::FILLED);
            cv::putText(frame, banner, cv::Point(10, row_h - 9),
                        cv::FONT_HERSHEY_SIMPLEX, 0.55, fg, 1, cv::LINE_AA);
            // Per-metric status, one line per requested metric, on a dark panel at the bottom.
            std::vector<std::pair<std::string, cv::Scalar>> status_lines;
            for (const auto& [metric, status] : metric_statuses) {
                std::string line = spectra::MetricType_Name(metric) + ": " +
                                   spectra::ToString(status.state);
                if (status.progress) {
                    line += cv::format(" %d%%", static_cast<int>(*status.progress * 100));
                }
                cv::Scalar color(200, 200, 200);
                if (status.state == spectra::MetricState::kMeasuring ||
                    status.state == spectra::MetricState::kDone) {
                    color = cv::Scalar(80, 200, 80);
                } else if (status.state == spectra::MetricState::kNeedsAction) {
                    color = cv::Scalar(0, 170, 255);
                } else if (status.state == spectra::MetricState::kNotAuthorized ||
                           status.state == spectra::MetricState::kFailed) {
                    color = cv::Scalar(60, 60, 230);
                }
                if (status.validation.code != spectra::ValidationCode::kOk) {
                    line += " - " + status.validation.hint;
                }
                if (metric == spectra::MetricType::BMI &&
                    status.state == spectra::MetricState::kDone) {
                    line += " - " + bmi_value;
                }
                status_lines.emplace_back(std::move(line), color);
            }
            if (!status_lines.empty()) {
                const int line_h = 22, pad = 8;
                int panel_w = 0;
                for (const auto& [line, color] : status_lines) {
                    int baseline = 0;
                    panel_w = std::max(panel_w, cv::getTextSize(line, cv::FONT_HERSHEY_SIMPLEX,
                                                                0.5, 1, &baseline).width);
                }
                const int panel_h = line_h * static_cast<int>(status_lines.size()) + pad;
                const cv::Rect panel(0, frame.rows - panel_h, panel_w + 2 * pad + 10, panel_h);
                cv::rectangle(frame, panel & cv::Rect(0, 0, frame.cols, frame.rows),
                              cv::Scalar(30, 30, 30), cv::FILLED);
                int y = panel.y + line_h - 4;
                for (const auto& [line, color] : status_lines) {
                    cv::putText(frame, line, cv::Point(10, y), cv::FONT_HERSHEY_SIMPLEX, 0.5,
                                color, 1, cv::LINE_AA);
                    y += line_h;
                }
            }
        }

        if (headless) {
            std::this_thread::sleep_for(std::chrono::milliseconds(interframe_delay));
        } else {
            if (session_ended && frame.channels() == 3) {
                // The frame no longer updates: gray it out and say why in the middle.
                cv::Mat gray;
                cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
                cv::cvtColor(gray, frame, cv::COLOR_GRAY2BGR);
                const std::string message = "Session complete. Press 'q' to close.";
                const double scale = 0.9;
                const int thickness = 2, pad = 16;
                int baseline = 0;
                const cv::Size text = cv::getTextSize(message, cv::FONT_HERSHEY_SIMPLEX, scale,
                                                      thickness, &baseline);
                const cv::Point origin((frame.cols - text.width) / 2,
                                       (frame.rows + text.height) / 2);
                const cv::Rect box(origin.x - pad, origin.y - text.height - pad,
                                   text.width + 2 * pad, text.height + baseline + 2 * pad);
                cv::rectangle(frame, box & cv::Rect(0, 0, frame.cols, frame.rows),
                              cv::Scalar(30, 30, 30), cv::FILLED);
                cv::putText(frame, message, origin, cv::FONT_HERSHEY_SIMPLEX, scale,
                            cv::Scalar(255, 255, 255), thickness, cv::LINE_AA);
            }
            cv::imshow("SmartSpectra", frame);
            char key = cv::waitKey(interframe_delay) & 0xFF;
            switch (key) {
                case 'q': case 27:
                    running = false;
                    break;
            }
        }
    }

    if (!session_failed) {
        if (const auto err = smart_spectra.Stop(); !err.ok()) {
            std::cerr << "Stop failed: " << err.message << '\n';
        }
    }

    // An error may race with a user-requested exit and settle while Stop() is
    // waiting for SDK workers, so inspect the final state before choosing the
    // process exit code.
    session_failed =
        session_failed || smart_spectra.GetStatus() == spectra::ProcessingStatus::kError;

    // Save accumulated metrics (non-accumulated-stream mode)
    if (save_metrics && !use_accumulated) {
        std::filesystem::create_directories(output_dir);
        auto path = std::filesystem::path(output_dir) / "metrics.json";
        std::string json;
        google::protobuf::util::JsonPrintOptions opts;
        if (MetricsToJson(accumulated_metrics, opts, json)) {
            std::ofstream(path) << json;
        }
    }

    if (!headless) cv::destroyAllWindows();
    std::cout << "Done.\n";
    return session_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
