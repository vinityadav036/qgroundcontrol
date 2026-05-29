#include "AIManager.h"
#include "ONNXBackend.h"
#include <opencv2/opencv.hpp>
#include <QtCore/QDebug>
#include <QtConcurrent/QtConcurrent>
#include <QtGui/QImage>
#include <QStandardPaths>
#include <QDir>
#include <QFile>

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
    // Initialize static resources packaged in QGCAI library
    Q_INIT_RESOURCE(qgc_ai);

    _backend = std::make_unique<ONNXBackend>();
    
    QString modelPath;
    QString targetDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString targetPath = targetDir + "/yolov8n.onnx";

#ifdef Q_OS_ANDROID
    // Android: Always extract from resources to writable path
    QDir().mkpath(targetDir);
    qDebug() << "[AIManager] Android ONNX extraction target path:" << targetPath;
    qCDebug(AIManagerLog) << "Android ONNX extraction target path:" << targetPath;
    
    if (!QFile::exists(targetPath)) {
        qDebug() << "[AIManager] Extraction needed. Copying from QRC resource ':/ai/yolov8n.onnx'...";
        qCDebug(AIManagerLog) << "Extracting ONNX model from QRC resources...";
        QFile resourceFile(":/ai/yolov8n.onnx");
        if (resourceFile.copy(targetPath)) {
            QFile::setPermissions(targetPath, QFile::ReadOwner | QFile::ReadUser | QFile::ReadGroup | QFile::ReadOther);
            qDebug() << "[AIManager] Extraction SUCCESS. Permissions set.";
            qCDebug(AIManagerLog) << "ONNX model extracted successfully to AppDataLocation.";
            modelPath = targetPath;
        } else {
            qCritical() << "[AIManager] Extraction FAILED from ':/ai/yolov8n.onnx' to" << targetPath;
            qCCritical(AIManagerLog) << "Failed to extract ONNX model from :/ai/yolov8n.onnx to:" << targetPath;
        }
    } else {
        qDebug() << "[AIManager] Extraction skipped. Model already exists at target path.";
        qCDebug(AIManagerLog) << "ONNX model already extracted at:" << targetPath;
        modelPath = targetPath;
    }
#else
    // Desktop (Linux): Try local relative paths first, fallback to hardcoded path, and finally QRC resource extraction
    QStringList searchPaths;
    searchPaths << QDir::cleanPath(QCoreApplication::applicationDirPath() + "/../../AI/yolov8n.onnx");
    searchPaths << QDir::cleanPath(QCoreApplication::applicationDirPath() + "/AI/yolov8n.onnx");
    searchPaths << QStringLiteral("/home/vinit/qgroundcontrol/AI/yolov8n.onnx");

    qDebug() << "[AIManager] Scanning for local ONNX model paths...";
    for (const QString& path : searchPaths) {
        qDebug() << "[AIManager] Checking path:" << path;
        if (QFile::exists(path)) {
            modelPath = path;
            qDebug() << "[AIManager] Found local model at:" << modelPath;
            qCDebug(AIManagerLog) << "Found local ONNX model at:" << modelPath;
            break;
        }
    }

    if (modelPath.isEmpty()) {
        qDebug() << "[AIManager] No local model found. Falling back to QRC resource extraction to:" << targetPath;
        QDir().mkpath(targetDir);
        if (!QFile::exists(targetPath)) {
            qDebug() << "[AIManager] Copying from QRC resource ':/ai/yolov8n.onnx'...";
            QFile resourceFile(":/ai/yolov8n.onnx");
            if (resourceFile.copy(targetPath)) {
                QFile::setPermissions(targetPath, QFile::ReadOwner | QFile::ReadUser | QFile::ReadGroup | QFile::ReadOther);
                qDebug() << "[AIManager] Extraction SUCCESS.";
                qCDebug(AIManagerLog) << "ONNX model extracted successfully to AppDataLocation.";
                modelPath = targetPath;
            } else {
                qCritical() << "[AIManager] Extraction FAILED from ':/ai/yolov8n.onnx' to" << targetPath;
                qCCritical(AIManagerLog) << "Failed to extract ONNX model from :/ai/yolov8n.onnx to:" << targetPath;
            }
        } else {
            qDebug() << "[AIManager] Extraction skipped. Model already exists at target path.";
            qCDebug(AIManagerLog) << "ONNX model already extracted at:" << targetPath;
            modelPath = targetPath;
        }
    }
#endif

    qDebug() << "[AIManager] Final ONNX model path chosen for backend load:" << modelPath;
    qCDebug(AIManagerLog) << "Final ONNX model path chosen for backend load:" << modelPath;

    if (!modelPath.isEmpty() && _backend->loadModel(modelPath)) {
        qDebug() << "[AIManager] AI Backend initialized successfully.";
        qCDebug(AIManagerLog) << "AI Backend initialized successfully with model:" << modelPath;
    } else {
        qCritical() << "[AIManager] Failed to initialize AI Backend.";
        qCCritical(AIManagerLog) << "Failed to initialize AI Backend with model:" << modelPath;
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
