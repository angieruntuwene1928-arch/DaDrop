#include "fileicons.h"

#include <QColor>
#include <QFileInfo>
#include <QFont>
#include <QPainter>
#include <QPixmap>
#include <QPolygon>
#include <QSet>

namespace FileIcons {

namespace {

bool inList(const QString &ext, const char *list)
{
    return QString(list).split(',').contains(ext);
}

} // namespace

QString kindForName(const QString &fileName)
{
    const QString ext = QFileInfo(fileName).suffix().toLower();
    if (inList(ext, "png,jpg,jpeg,gif,webp,bmp,heic,heif"))
        return QStringLiteral("image");
    if (inList(ext, "mp4,m4v,mov,webm,mkv,avi,3gp"))
        return QStringLiteral("video");
    if (inList(ext, "mp3,wav,m4a,aac,flac,ogg,opus"))
        return QStringLiteral("audio");
    if (ext == "pdf")
        return QStringLiteral("pdf");
    if (inList(ext, "txt,md,rtf,doc,docx,xls,xlsx,csv,ppt,pptx,odt,ods,odp"))
        return QStringLiteral("doc");
    if (inList(ext, "zip,rar,7z,tar,gz,bz2,xz"))
        return QStringLiteral("archive");
    return QStringLiteral("file");
}

bool isPreviewable(const QString &kind)
{
    return kind == "image" || kind == "video" || kind == "audio" || kind == "pdf";
}

QByteArray mimeForName(const QString &fileName)
{
    const QString ext = QFileInfo(fileName).suffix().toLower();
    if (ext == "png") return "image/png";
    if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
    if (ext == "gif") return "image/gif";
    if (ext == "webp") return "image/webp";
    if (ext == "bmp") return "image/bmp";
    if (ext == "heic") return "image/heic";
    if (ext == "heif") return "image/heif";
    if (ext == "mp4" || ext == "m4v") return "video/mp4";
    if (ext == "mov") return "video/quicktime";
    if (ext == "webm") return "video/webm";
    if (ext == "3gp") return "video/3gpp";
    if (ext == "mp3") return "audio/mpeg";
    if (ext == "wav") return "audio/wav";
    if (ext == "m4a") return "audio/mp4";
    if (ext == "aac") return "audio/aac";
    if (ext == "flac") return "audio/flac";
    if (ext == "ogg" || ext == "opus") return "audio/ogg";
    if (ext == "pdf") return "application/pdf";
    // Anything else is never shown inline, so a stray .html file can never run.
    return "application/octet-stream";
}

QIcon iconForKind(const QString &kind, int size)
{
    QPixmap pm(size, size);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, false); // crisp, pixel-art look

    const double u = size / 16.0;
    const auto X = [u](double v) { return static_cast<int>(v * u); };
    const int line = qMax(1, X(1));

    const QColor ink("#1d1815");
    QColor tint("#e9e2d6");
    if (kind == "image")        tint = QColor("#bfe3cf");
    else if (kind == "video")   tint = QColor("#f0c6c0");
    else if (kind == "audio")   tint = QColor("#d8c8ec");
    else if (kind == "pdf")     tint = QColor("#f0c6c0");
    else if (kind == "doc")     tint = QColor("#c6d9f0");
    else if (kind == "archive") tint = QColor("#f0dfb0");

    // Page with a folded corner.
    QPolygon page;
    page << QPoint(X(2), X(1)) << QPoint(X(10), X(1)) << QPoint(X(13), X(4))
         << QPoint(X(13), X(15)) << QPoint(X(2), X(15));
    p.setPen(QPen(ink, line));
    p.setBrush(tint);
    p.drawPolygon(page);

    QPolygon fold;
    fold << QPoint(X(10), X(1)) << QPoint(X(10), X(4)) << QPoint(X(13), X(4));
    p.setBrush(QColor("#f4eee3"));
    p.drawPolygon(fold);

    // The symbol in the middle.
    p.setPen(Qt::NoPen);
    p.setBrush(ink);

    if (kind == "image") {
        p.drawEllipse(QPoint(X(10), X(8)), qMax(1, X(1)), qMax(1, X(1)));
        QPolygon mountain;
        mountain << QPoint(X(4), X(13)) << QPoint(X(7), X(9)) << QPoint(X(9), X(11))
                 << QPoint(X(10), X(10)) << QPoint(X(12), X(13));
        p.drawPolygon(mountain);
    } else if (kind == "video") {
        QPolygon play;
        play << QPoint(X(6), X(6)) << QPoint(X(6), X(12)) << QPoint(X(11), X(9));
        p.drawPolygon(play);
    } else if (kind == "audio") {
        p.drawEllipse(QPoint(X(7), X(11)), qMax(2, X(2)), qMax(1, X(1)));
        p.drawRect(QRect(X(8), X(5), line, X(6)));
        p.drawRect(QRect(X(8), X(5), X(3), line));
    } else if (kind == "pdf") {
        p.setPen(ink);
        QFont f("Courier New");
        f.setBold(true);
        f.setPixelSize(qMax(6, X(4)));
        p.setFont(f);
        p.drawText(QRect(X(2), X(7), X(11), X(6)), Qt::AlignCenter, "PDF");
    } else if (kind == "doc" || kind == "text") {
        for (int i = 0; i < 3; ++i)
            p.drawRect(QRect(X(4), X(6 + i * 3), X(7), line));
    } else if (kind == "archive") {
        for (int i = 0; i < 3; ++i)
            p.drawRect(QRect(X(7), X(5 + i * 2), X(2), line));
        p.drawRect(QRect(X(6), X(11), X(4), X(2)));
    } else {
        p.drawRect(QRect(X(4), X(8), X(7), line));
        p.drawRect(QRect(X(4), X(11), X(5), line));
    }

    return QIcon(pm);
}

} // namespace FileIcons
