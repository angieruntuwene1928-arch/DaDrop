#pragma once

#include <QByteArray>
#include <QIcon>
#include <QString>

namespace FileIcons {

// "image", "video", "audio", "pdf", "doc", "archive" or "file" (anything else).
QString kindForName(const QString &fileName);

// True for kinds a phone browser can show inline (image, video, audio, pdf).
bool isPreviewable(const QString &kind);

// MIME type used when previewing in the phone browser.
QByteArray mimeForName(const QString &fileName);

// A small pixel-style icon drawn in code. `kind` may also be "text".
QIcon iconForKind(const QString &kind, int size = 28);

} // namespace FileIcons
