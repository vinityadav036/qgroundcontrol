#include <QLoggingCategory>
#include "ONNXBackend.h"
#include <QtCore/QDebug>
#include <iostream>
#include <opencv2/dnn.hpp>



ONNXBackend::ONNXBackend()
    : _env(ORT_LOGGING_LEVEL_WARNING, "ONNXBackend")
{
}

bool ONNXBackend::isLoaded() const
{
    return _session != nullptr;
}

bool ONNXBackend::loadModel(const QString& modelPath)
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

        if (_inputShape.size() == 4 && _inputShape[0] == -1) {
            _inputShape[0] = 1;
        }

        qDebug() << "ONNX MODEL LOADED. Input:" << _inputName.c_str() << "Output:" << _outputName.c_str();
        return true;
    } catch (const Ort::Exception& e) {
        qCritical() << "Failed to load ONNX model:" << e.what();
        return false;
    }
}

std::vector<Detection> ONNXBackend::processFrame(const cv::Mat& frame)
{
    qDebug() << "ONNXBackend: Processing frame" << frame.cols << "x" << frame.rows;
    std::vector<Detection> detections;
    if (!_session || frame.empty() || _inputShape.size() != 4) {
        qWarning() << "ONNXBackend: Invalid session or frame or shape!";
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

    if (outputTensors.empty()) {
        qWarning() << "ONNXBackend: No output tensors!";
        return detections;
    }

    float* outData = outputTensors[0].GetTensorMutableData<float>();
    auto outShape = outputTensors[0].GetTensorTypeAndShapeInfo().GetShape();

    qDebug() << "ONNXBackend: Inference success. Output shape size:" << outShape.size() 
             << "dims:" << (outShape.size() > 0 ? outShape[0] : 0) 
             << (outShape.size() > 1 ? outShape[1] : 0) 
             << (outShape.size() > 2 ? outShape[2] : 0);

    if (outShape.size() != 3) {
        qWarning() << "ONNXBackend: Invalid output shape!";
        return detections;
    }

    int numClasses = outShape[1] - 4;
    int numAnchors = outShape[2];
    
    bool isTransposed = false;
    if (outShape[1] > outShape[2]) {
        numClasses = outShape[2] - 4;
        numAnchors = outShape[1];
        isTransposed = true;
    }

    qDebug() << "ONNXBackend: numClasses:" << numClasses << "numAnchors:" << numAnchors << "isTransposed:" << isTransposed;
    float globalMaxScore = 0;

    std::vector<int> classIds;
    std::vector<float> confidences;
    std::vector<cv::Rect> boxes;
    
    float x_scale = static_cast<float>(frame.cols) / inputWidth;
    float y_scale = static_cast<float>(frame.rows) / inputHeight;

    if (!isTransposed) {
        qDebug() << "ONNXBackend: YOLO tensor appears non-transposed";
        for (int i = 0; i < numAnchors; ++i) {
            float cx = outData[0 * numAnchors + i];
            float cy = outData[1 * numAnchors + i];
            float w = outData[2 * numAnchors + i];
            float h = outData[3 * numAnchors + i];

            float maxScore = 0;
            int bestClass = -1;
            for (int c = 0; c < numClasses; ++c) {
                float score = outData[(4 + c) * numAnchors + i];
                if (score > maxScore) {
                    maxScore = score;
                    bestClass = c;
                }
            }
            
            if (i < 5) {
                qDebug() << "ONNXBackend: Anchor" << i << ":" << cx << cy << w << h << "score:" << maxScore << "class:" << bestClass;
            }

            if (maxScore > 0.01f) {
                int left = static_cast<int>((cx - w / 2) * x_scale);
                int top = static_cast<int>((cy - h / 2) * y_scale);
                int width = static_cast<int>(w * x_scale);
                int height = static_cast<int>(h * y_scale);

                classIds.push_back(bestClass);
                confidences.push_back(maxScore);
                boxes.push_back(cv::Rect(left, top, width, height));
            }
            if (maxScore > globalMaxScore) globalMaxScore = maxScore;
        }
    } else {
        qDebug() << "ONNXBackend: YOLO tensor appears transposed";
        for (int i = 0; i < numAnchors; ++i) {
            const float* row = outData + i * outShape[2];
            float cx = row[0];
            float cy = row[1];
            float w = row[2];
            float h = row[3];

            float maxScore = 0;
            int bestClass = -1;
            for (int c = 0; c < numClasses; ++c) {
                float score = row[4 + c];
                if (score > maxScore) {
                    maxScore = score;
                    bestClass = c;
                }
            }
            
            if (i < 5) {
                qDebug() << "ONNXBackend: Anchor" << i << ":" << cx << cy << w << h << "score:" << maxScore << "class:" << bestClass;
            }

            if (maxScore > 0.01f) {
                int left = static_cast<int>((cx - w / 2) * x_scale);
                int top = static_cast<int>((cy - h / 2) * y_scale);
                int width = static_cast<int>(w * x_scale);
                int height = static_cast<int>(h * y_scale);

                classIds.push_back(bestClass);
                confidences.push_back(maxScore);
                boxes.push_back(cv::Rect(left, top, width, height));
            }
            if (maxScore > globalMaxScore) globalMaxScore = maxScore;
        }
    }
    
    qDebug() << "ONNXBackend: Global max score across all anchors:" << globalMaxScore << "Total raw boxes above threshold:" << boxes.size();

    std::vector<int> indices;
    cv::dnn::NMSBoxes(boxes, confidences, 0.01f, 0.45f, indices);
    qDebug() << "ONNXBackend: Total boxes after NMS:" << indices.size();

    for (int idx : indices) {
        Detection det;
        det.classId = classIds[idx];
        det.confidence = confidences[idx];
        det.x = static_cast<float>(boxes[idx].x) / frame.cols;
        det.y = static_cast<float>(boxes[idx].y) / frame.rows;
        det.width = static_cast<float>(boxes[idx].width) / frame.cols;
        det.height = static_cast<float>(boxes[idx].height) / frame.rows;
        detections.push_back(det);
    }

    return detections;
}
