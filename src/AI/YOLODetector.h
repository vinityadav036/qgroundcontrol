#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>
#include <QtCore/QLoggingCategory>

#include <onnxruntime_cxx_api.h>
#include <opencv2/opencv.hpp>
#include <atomic>
#include <memory>
#include <vector>
#include <string>

#include "DetectionTypes.h"

Q_DECLARE_LOGGING_CATEGORY(YOLODetectorLog)

class YOLODetector : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList detections READ getDetections NOTIFY qmlDetectionsChanged)

public:
    explicit YOLODetector(QObject* parent = nullptr);
    ~YOLODetector() override = default;

    static YOLODetector* instance();

    [[nodiscard]] bool loadModel(const QString& modelPath);
    void detect(const cv::Mat& frame);

    QVariantList getDetections() const { return _qmlDetections; }

signals:
    void detectionsUpdated(const std::vector<Detection>& detections);
    void qmlDetectionsChanged();

private slots:
    void _updateQmlDetections(const std::vector<Detection>& detections);

private:
    std::vector<Detection> _processFrame(const cv::Mat& frame);
    Ort::Env _env;
    Ort::SessionOptions _sessionOptions;
    std::unique_ptr<Ort::Session> _session;
    std::atomic<bool> _isInferring{false};

    std::string _inputName;
    std::string _outputName;
    std::vector<int64_t> _inputShape;
    QVariantList _qmlDetections;
};
