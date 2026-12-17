#include "qrutil.h"

#include "qrcodegen.hpp"

#include <QColor>
#include <QPainter>

namespace QrUtil {

QImage makeQrImage(const QString &text, int pixels)
{
    const qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(
        text.toUtf8().constData(), qrcodegen::QrCode::Ecc::MEDIUM);

    const int border = 2; // white margin, in modules
    const int modules = qr.getSize() + border * 2;
    const int scale = qMax(1, pixels / modules);

    QImage image(modules * scale, modules * scale, QImage::Format_RGB32);
    image.fill(Qt::white);

    QPainter painter(&image);
    const QColor dark("#1d1815");
    for (int y = 0; y < qr.getSize(); ++y) {
        for (int x = 0; x < qr.getSize(); ++x) {
            if (qr.getModule(x, y))
                painter.fillRect((x + border) * scale, (y + border) * scale, scale, scale, dark);
        }
    }
    return image;
}

} // namespace QrUtil
