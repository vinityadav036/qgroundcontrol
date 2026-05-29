#include "YOLODetector.h"

#include <QtCore/QDebug>
#include <QtConcurrent/QtConcurrent>
#include <iostream>
#include <opencv2/dnn.hpp>

QGC_LOGGING_CATEGORY(YOLODetectorLog, "qgc.ai.yolodetector")

static YOLODetector* s_instance = nullptr;

YOLODetector::YOLODetector(QObject* parent)
    : QObject(parent)
    , _env(ORT_LOGGING_LEVEL_WARNING, "YOLODetector")
{
    s_instance = this;
    qRegisterMetaType<std::vector<Detection>>("std::vector<Detection>");
    connect(this, &YOLODetector::detectionsUpdated, this, &YOLODetector::_updateQmlDetections, Qt::QueuedConnection);
}

YOLODetector* YOLODetector::instance()
{
    return s_instance;
}

bool YOLODetector::loadModel(const QString& modelPath)
{
    try {
#ifdef _WIN32
        std::wstring modelPathStr = modelPath.toStdWString();
#else
        std::string modelPathStr = modelPath.toStdString();
#endif
        
        _sessionOptions.SetIntraOpNumThreads(2);
        _sessionOptions.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

        _session = std::make_unique<Ort::Session>(_env, modelPathStr.c_str(), _sessionOptions);

        Ort::AllocatorWithDefaultOptions allocator;
        auto input_name_ptr = _session->GetInputNameAllocated(0, allocator);
        _inputName = input_name_ptr.get();
        auto output_name_ptr = _session->GetOutputNameAllocated(0, allocator);
        _outputName = output_name_ptr.get();

        auto type_info = _session->GetInputTypeInfo(0);
        auto tensor_info = type_info.GetTensorTypeAndShapeInfo();
        _inputShape = tensor_info.GetShape();

        // Handle dynamic batch size if present
        if (_inputShape.size() == 4 && _inputShape[0] == -1) {
            _inputShape[0] = 1;
        }

        qCDebug(YOLODetectorLog) << "YOLO MODEL LOADED. Input:" << _inputName.c_str() << "Output:" << _outputName.c_str();
        std::cout << "YOLO MODEL LOADED\n";
        return true;
    } catch (const Ort::Exception& e) {
        qCCritical(YOLODetectorLog) << "Failed to load model:" << e.what();
        return false;
    }
}

std::vector<Detection> YOLODetector::_processFrame(const cv::Mat& frame)
{
    std::vector<Detection> detections;
    if (!_session || frame.empty() || _inputShape.size() != 4) {
        return detections;
    }

    int inputHeight = _inputShape[2];
    int inputWidth = _inputShape[3];

    cv::Mat blob;
    cv::dnn::blobFromImage(frame, blob, 1.0 / 255.0, cv::Size(inputWidth, inputHeight), cv::Scalar(), true, false);

    std::vector<const char*> inputNodeNames = { _inputName.c_str() };
    std::vector<const char*> outputNodeNames = { _outputName.c_str() };

    Ort::MemoryInfo memoryInfo = Ort::MemoryInfo::CreateCpu(OrtDeviceAllocator, OrtMemTypeCPU);
    Ort::Value inputTensor = Ort::Value::CreateTensor<float>(memoryInfo, blob.ptr<float>(), blob.total(), _inputShape.data(), _inputShape.size());

    auto outputTensors = _session->Run(Ort::RunOptions{nullptr}, inputNodeNames.data(), &inputTensor, 1, outputNodeNames.data(), 1);

    if (outputTensors.empty()) return detections;

    float* outData = outputTensors[0].GetTensorMutableData<float>();
    auto outShape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();

    if (outShape.size() != 3) return detections;

    // YOLOv8 output is usually [1, 84, 8400]
    int numClasses = outShape[1] - 4;
    int numAnchors = outShape[2];
    
    bool isTransposed = false;
    if (outShape[1] > outShape[2]) {
        // [1, 8400, 84] format
        numClasses = outShape[2] - 4;
        numAnchors = outShape[1];
        isTransposed = true;
    }

    std::vector<int> classIds;
    std::vector<float> confidences;
    std::vector<cv::Rect> boxes;
    
    float x_scale = static_cast<float>(frame.cols) / inputWidth;
    float y_scale = static_cast<float>(frame.rows) / inputHeight;

    if (!isTransposed) {
        // [1, 84, 8400]
        for (int i = 0; i < numAnchors; ++i) {
            float maxScore = 0;
            int bestClass = -1;
            for (int c = 0; c < numClasses; ++c) {
                float score = outData[(4 + c) * numAnchors + i];
                if (score > maxScore) {
                    maxScore = score;
                    bestClass = c;
                }
            }
            if (maxScore > 0.25f) {
                float cx = outData[0 * numAnchors + i];
                float cy = outData[1 * numAnchors + i];
                float w = outData[2 * numAnchors + i];
                float h = outData[3 * numAnchors + i];
                
                int left = static_cast<int>((cx - w / 2) * x_scale);
                int top = static_cast<int>((cy - h / 2) * y_scale);
                int width = static_cast<int>(w * x_scale);
                int height = static_cast<int>(h * y_scale);

                classIds.push_back(bestClass);
                confidences.push_back(maxScore);
                boxes.push_back(cv::Rect(left, top, width, height));
            }
        }
    } else {
        // [1, 8400, 84]
        for (int i = 0; i < numAnchors; ++i) {
            const float* row = outData + i * outShape[2];
            float maxScore = 0;
            int bestClass = -1;
            for (int c = 0; c < numClasses; ++c) {
                float score = row[4 + c];
                if (score > maxScore) {
                    maxScore = score;
                    bestClass = c;
                }
            }
            if (maxScore > 0.25f) {
                float cx = row[0];
                float cy = row[1];
                float w = row[2];
                float h = row[3];
                
                int left = static_cast<int>((cx - w / 2) * x_scale);
                int top = static_cast<int>((cy - h / 2) * y_scale);
                int width = static_cast<int>(w * x_scale);
                int height = static_cast<int>(h * y_scale);

                classIds.push_back(bestClass);
                confidences.push_back(maxScore);
                boxes.push_back(cv::Rect(left, top, width, height));
            }
        }
    }

    std::vector<int> indices;
    cv::dnn::NMSBoxes(boxes, confidences, 0.25f, 0.45f, indices);

    for (int idx : indices) {
        Detection det;
        det.classId = classIds[idx];
        det.confidence = confidences[idx];
        det.x = boxes[idx].x;
        det.y = boxes[idx].y;
        det.width = boxes[idx].width;
        det.height = boxes[idx].height;
        detections.push_back(det);
    }

    return detections;
}

void YOLODetector::_updateQmlDetections(const std::vector<Detection>& detections)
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

void YOLODetector::detect(const cv::Mat& frame)
{
    if (!_session || _isInferring.load(std::memory_order_acquire)) {
        return;
    }
    
    _isInferring.store(true, std::memory_order_release);
    
    cv::Mat frameCopy = frame.clone();
    
    QtConcurrent::run([this, frameCopy]() {
        auto detections = _processFrame(frameCopy);
        if (!detections.empty()) {
            qCDebug(YOLODetectorLog) << "Detected" << detections.size() << "objects!";
            emit detectionsUpdated(detections);
        }
        _isInferring.store(false, std::memory_order_release);
    });
}
