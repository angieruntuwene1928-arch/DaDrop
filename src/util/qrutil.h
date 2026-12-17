#pragma once

#include <QImage>
#include <QString>

namespace QrUtil {

// Draws `text` as a QR code image of roughly `pixels` x `pixels`.
QImage makeQrImage(const QString &text, int pixels);

} // namespace QrUtil
