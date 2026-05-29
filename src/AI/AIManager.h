#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QVariantList>
#include <QtCore/QVariantMap>
#include <QtCore/QLoggingCategory>
#include <atomic>
#include <memory>
#include <vector>

#include <opencv2/opencv.hpp>
#include "DetectionTypes.h"
#include "AIBackend.h"

Q_DECLARE_LOGGING_CATEGORY(AIManagerLog)

class AIManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList detections READ getDetections NOTIFY qmlDetectionsChanged)

public:
    explicit AIManager(QObject* parent = nullptr);
    ~AIManager() override = default;

    static AIManager* instance();

    void init();
    void detect(const cv::Mat& frame);

    QVariantList getDetections() const { return _qmlDetections; }

signals:
    void detectionsUpdated(const std::vector<Detection>& detections);
    void qmlDetectionsChanged();

private slots:
    void _updateQmlDetections(const std::vector<Detection>& detections);

private:
    std::unique_ptr<AIBackend> _backend;
    std::atomic<bool> _isInferring{false};
    QVariantList _qmlDetections;
};
