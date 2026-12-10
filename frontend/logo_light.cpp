#include <QImage>

static int near_white(QRgb pixel) {
    const int red = qRed(pixel);
    const int green = qGreen(pixel);
    const int blue = qBlue(pixel);
    const int max_channel = red > green ? (red > blue ? red : blue) : (green > blue ? green : blue);
    const int min_channel = red < green ? (red < blue ? red : blue) : (green < blue ? green : blue);
    return max_channel - min_channel <= 28 && min_channel >= 170;
}

extern "C" int caldera_logo_light(const char *path, long long *light, long long *pixels, int *all_white) {
    QImage image(path);
    if (image.isNull()) {
        return -1;
    }
    image = image.convertToFormat(QImage::Format_ARGB32);
    long long lit = 0;
    long long white_alpha = 0;
    long long opaque_alpha = 0;
    for (int y = 0; y < image.height(); ++y) {
        const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const int alpha = qAlpha(line[x]);
            if (alpha <= 16) {
                continue;
            }
            const int luma = (qRed(line[x]) * 54 + qGreen(line[x]) * 183 + qBlue(line[x]) * 19) >> 8;
            lit += (long long)luma * alpha;
            opaque_alpha += alpha;
            if (near_white(line[x])) {
                white_alpha += alpha;
            }
        }
    }
    *light = lit;
    *pixels = (long long)image.width() * image.height();
    *all_white = opaque_alpha > 0 && white_alpha * 10 >= opaque_alpha * 9;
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

extern "C" int caldera_logo_make_white(const char *path) {
    QImage image(path);
    if (image.isNull()) {
        return -1;
    }
    image = image.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            line[x] = qRgba(255, 255, 255, qAlpha(line[x]));
        }
    }
    return image.save(path, "PNG") ? 0 : -1;
}
