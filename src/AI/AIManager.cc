#include "AIManager.h"
#include "ONNXBackend.h"
#include <opencv2/opencv.hpp>
#include <QtCore/QDebug>
#include <QtConcurrent/QtConcurrent>
#include <QtGui/QImage>

Q_LOGGING_CATEGORY(AIManagerLog, "qgc.ai.manager")

AIManager& AIManager::instance()
{
    static AIManager instance;
    return instance;
}

AIManager::AIManager(QObject* parent)
    : QObject(parent)
{
    qRegisterMetaType<std::vector<Detection>>("std::vector<Detection>");
    connect(this, &AIManager::detectionsUpdated, this, &AIManager::_updateQmlDetections, Qt::QueuedConnection);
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
    qCDebug(AIManagerLog) << "AIManager::_updateQmlDetections emitting" << detections.size() << "detections to QML";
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

void AIManager::detect(const uint8_t* data, size_t dataSize, int width, int height, VideoFormat format)
{
    qCDebug(AIManagerLog) << "AIManager::detect received frame:" << width << "x" << height << "format:" << (int)format << "size:" << dataSize;
    if (!_backend || !_backend->isLoaded() || _isInferring.load(std::memory_order_acquire)) {
        if (_isInferring.load(std::memory_order_acquire)) {
            qCDebug(AIManagerLog) << "AIManager: Inference already running, dropping frame.";
        }
        return;
    }
    
    cv::Mat frame;
    switch (format) {
        case VideoFormat::NV12: {
            cv::Mat nv12(height * 3 / 2, width, CV_8UC1, (void*)data);
            cv::cvtColor(nv12, frame, cv::COLOR_YUV2BGR_NV12);
            break;
        }
        case VideoFormat::RGB: {
            cv::Mat rgb(height, width, CV_8UC3, (void*)data);
            cv::cvtColor(rgb, frame, cv::COLOR_RGB2BGR);
            break;
        }
        case VideoFormat::RGBA: {
            cv::Mat rgba(height, width, CV_8UC4, (void*)data);
            cv::cvtColor(rgba, frame, cv::COLOR_RGBA2BGR);
            break;
        }
        case VideoFormat::I420: {
            cv::Mat yuv(height * 3 / 2, width, CV_8UC1, (void*)data);
            cv::cvtColor(yuv, frame, cv::COLOR_YUV2BGR_I420);
            break;
        }
        default:
            frame = cv::Mat(1, static_cast<int>(dataSize), CV_8UC1, (void*)data).clone();
            break;
    }
    
    if (frame.empty()) {
        qCCritical(AIManagerLog) << "AIManager: Frame is empty after conversion!";
        return;
    }
    qCDebug(AIManagerLog) << "AIManager: OpenCV frame prepared successfully. Depth:" << frame.depth() << "Channels:" << frame.channels();
    
    _isInferring.store(true, std::memory_order_release);
    
    QtConcurrent::run([this, frame]() {
        qCDebug(AIManagerLog) << "AIManager: QtConcurrent::run starting inference...";
        auto detections = _backend->processFrame(frame);
        qCDebug(AIManagerLog) << "AIManager: Inference complete. Detections count:" << detections.size();
        emit detectionsUpdated(detections);
        _isInferring.store(false, std::memory_order_release);
    });
}

void AIManager::attachVideoSink(QVideoSink* sink)
{
    if (_videoSink == sink) {
        return;
    }

    if (_videoSink) {
        disconnect(_videoSink, &QVideoSink::videoFrameChanged, this, &AIManager::_onVideoFrameChanged);
    }

    _videoSink = sink;

    if (_videoSink) {
        connect(_videoSink, &QVideoSink::videoFrameChanged, this, &AIManager::_onVideoFrameChanged);
        qCDebug(AIManagerLog) << "AIManager: attached to new QVideoSink";
    }
}

void AIManager::_onVideoFrameChanged(const QVideoFrame &frame)
{
    if (!frame.isValid()) {
        return;
    }

    QImage img = frame.toImage();
    if (img.isNull()) {
        qCDebug(AIManagerLog) << "AIManager: QVideoFrame::toImage() returned null";
        return;
    }

    img = img.convertToFormat(QImage::Format_RGBA8888);
    qCDebug(AIManagerLog) << "AIManager: QML videoSink frame received" << img.width() << "x" << img.height();
    detect(img.constBits(), img.sizeInBytes(), img.width(), img.height(), VideoFormat::RGBA);
}
