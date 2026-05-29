#pragma once

#include <vector>
#include <QtCore/QMetaType>

struct Detection {
    int classId;
    float confidence;
    float x;
    float y;
    float width;
    float height;
};

Q_DECLARE_METATYPE(std::vector<Detection>)
