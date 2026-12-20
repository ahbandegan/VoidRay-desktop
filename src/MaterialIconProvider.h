#pragma once

#include "core/MaterialIconRenderer.h"

#include <QColor>
#include <QQuickImageProvider>
#include <QUrl>
#include <algorithm>

namespace VoidRay {

class MaterialIconProvider : public QQuickImageProvider {
public:
    MaterialIconProvider()
        : QQuickImageProvider(QQuickImageProvider::Image) {}

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override {
        const qsizetype slash = id.indexOf(QLatin1Char('/'));
        const QString rawName = slash >= 0 ? id.left(slash) : id;
        const QString rawColor = slash >= 0 ? id.mid(slash + 1) : QStringLiteral("#F8FAFC");

        const QString iconName = QUrl::fromPercentEncoding(rawName.toUtf8());
        const QString colorStr = QUrl::fromPercentEncoding(rawColor.toUtf8());
        const QColor color = QColor::fromString(colorStr);

        int px = 48;
        if (requestedSize.isValid() && (requestedSize.width() > 0 || requestedSize.height() > 0)) {
            px = std::max(requestedSize.width(), requestedSize.height());
        }

        const QImage img = MaterialIconRenderer::render(iconName, color, px);
        if (size) {
            *size = img.size();
        }
        return img;
    }
};

} // namespace VoidRay
