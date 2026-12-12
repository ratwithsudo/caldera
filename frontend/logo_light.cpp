#include <QImage>

extern "C" int caldera_logo_light(const char *path, long long *light, long long *pixels) {
    QImage image(path);
    if (image.isNull()) {
        return -1;
    }
    image = image.convertToFormat(QImage::Format_ARGB32);
    long long lit = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int alpha = qAlpha(line[x]);
            if (alpha <= 16) {
                continue;
            }
            const int luma = (qRed(line[x]) * 54 + qGreen(line[x]) * 183 + qBlue(line[x]) * 19) >> 8;
            lit += (long long)luma * alpha;
        }
    }
    *light = lit;
    *pixels = (long long)image.width() * image.height();
    return *pixels > 0 ? 0 : -1;
}

extern "C" int caldera_image_luma(const char *path, long long *luma) {
    QImage image(path);
    if (image.isNull()) {
        return -1;
    }
    image = image.convertToFormat(QImage::Format_RGB32);
    long long sum = 0;
    long long count = 0;
    for (int y = 0; y < image.height(); y += 4) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); x += 4) {
            sum += (qRed(line[x]) * 54 + qGreen(line[x]) * 183 + qBlue(line[x]) * 19) >> 8;
            ++count;
        }
    }
    if (count <= 0) {
        return -1;
    }
    *luma = sum / count;
    return 0;
}
