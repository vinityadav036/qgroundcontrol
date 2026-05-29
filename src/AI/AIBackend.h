#pragma once

#include <QtCore/QString>
#include <vector>

#include "DetectionTypes.h"
namespace cv {
class Mat;
}
class AIBackend
{
public:
    virtual ~AIBackend() = default;

    [[nodiscard]] virtual bool loadModel(const QString& modelPath) = 0;
    virtual std::vector<Detection> processFrame(const cv::Mat& frame) = 0;
    virtual bool isLoaded() const = 0;
};
