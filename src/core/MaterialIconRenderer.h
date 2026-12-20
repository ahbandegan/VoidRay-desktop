#pragma once

#include <QColor>
#include <QImage>
#include <QString>
#include <QStringList>

namespace VoidRay {

class MaterialIconRenderer {
public:
    static QString pathData(const QString& iconName);
    static QStringList allIconNames();
    static QImage render(const QString& iconName, const QColor& color, int pixelSize);
};

} // namespace VoidRay
