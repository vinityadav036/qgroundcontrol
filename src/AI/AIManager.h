#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>
#include <QtCore/QLoggingCategory>
#include <QtMultimedia/QVideoSink>
#include <QtMultimedia/QVideoFrame>

#include <atomic>
#include <memory>
#include <vector>

#include "DetectionTypes.h"
#include "AIBackend.h"
#include <cstdint>

Q_DECLARE_LOGGING_CATEGORY(AIManagerLog)

class AIManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(
        QVariantList detections
        READ getDetections
        NOTIFY qmlDetectionsChanged
    )



public:
    static AIManager& instance();

    AIManager(const AIManager&) = delete;
    AIManager& operator=(const AIManager&) = delete;

    ~AIManager() override = default;

    void init();


    enum class VideoFormat {
        NV12,
        RGB,
        RGBA,
        I420,
        UNKNOWN
    };

    Q_INVOKABLE void attachVideoSink(QVideoSink* sink);

    void detect(const uint8_t* data, size_t dataSize, int width, int height, VideoFormat format);

    QVariantList getDetections() const
    {
        return _qmlDetections;
    }

signals:
    void detectionsUpdated(
        const std::vector<Detection>& detections
    );

    void qmlDetectionsChanged();

private slots:
    void _updateQmlDetections(
        const std::vector<Detection>& detections
    );

private slots:
    void _onVideoFrameChanged(const QVideoFrame &frame);

private:
    explicit AIManager(QObject* parent = nullptr);

    std::unique_ptr<AIBackend> _backend;

    std::atomic<bool> _isInferring{false};

    QVariantList _qmlDetections;

    QVideoSink* _videoSink = nullptr;
};
