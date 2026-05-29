#pragma once
#include <QLoggingCategory>
#include "AIBackend.h"
#include <onnxruntime_cxx_api.h>
#include <memory>
#include <string>


class ONNXBackend : public AIBackend
{
public:
    ONNXBackend();
    ~ONNXBackend() override = default;

    [[nodiscard]] bool loadModel(const QString& modelPath) override;
    std::vector<Detection> processFrame(const cv::Mat& frame) override;
    bool isLoaded() const override;

private:
    Ort::Env _env;
    Ort::SessionOptions _sessionOptions;
    std::unique_ptr<Ort::Session> _session;

    std::string _inputName;
    std::string _outputName;
    std::vector<int64_t> _inputShape;
};
