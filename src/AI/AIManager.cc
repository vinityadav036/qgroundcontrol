#include "AIManager.h"
#include "ONNXBackend.h"

#include <QtCore/QDebug>
#include <QtConcurrent/QtConcurrent>

QGC_LOGGING_CATEGORY(AIManagerLog, "qgc.ai.manager")

static AIManager* s_instance = nullptr;

AIManager::AIManager(QObject* parent)
    : QObject(parent)
{
    s_instance = this;
    qRegisterMetaType<std::vector<Detection>>("std::vector<Detection>");
    connect(this, &AIManager::detectionsUpdated, this, &AIManager::_updateQmlDetections, Qt::QueuedConnection);
}

AIManager* AIManager::instance()
{
    return s_instance;
}

void AIManager::init()
{
    // Backend factory logic could go here in the future (NCNN vs ONNX)
    _backend = std::make_unique<ONNXBackend>();
    
    // Model loading abstraction - ready for Android assets migration
    QString modelPath = QStringLiteral("/home/vinit/qgroundcontrol/AI/yolov8n.onnx");
    if (_backend->loadModel(modelPath)) {
        qCDebug(AIManagerLog) << "AI Backend initialized successfully.";
    } else {
        qCCritical(AIManagerLog) << "Failed to initialize AI Backend.";
    }
}

void AIManager::_updateQmlDetections(const std::vector<Detection>& detections)
{
    QVariantList list;
    for (const auto& d : detections) {
        QVariantMap map;
        map["classId"] = d.classId;
        map["confidence"] = d.confidence;
        map["x"] = d.x;
        map["y"] = d.y;
        map["width"] = d.width;
        map["height"] = d.height;
        list.append(map);
    }
    _qmlDetections = list;
    emit qmlDetectionsChanged();
}

void AIManager::detect(const cv::Mat& frame)
{
    if (!_backend || !_backend->isLoaded() || _isInferring.load(std::memory_order_acquire)) {
        return;
    }
    
    _isInferring.store(true, std::memory_order_release);
    
    cv::Mat frameCopy = frame.clone();
    
    QtConcurrent::run([this, frameCopy]() {
        auto detections = _backend->processFrame(frameCopy);
        emit detectionsUpdated(detections);
        _isInferring.store(false, std::memory_order_release);
    });
}
