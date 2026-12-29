#include "similarimagescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QSet>
#include <QStringList>
#include <QtMath>
#include <algorithm>
#include <stack>
#include <vector>

namespace dc {

namespace {

// 感知哈希：32×32 灰度 → 二维 DCT 取左上 8×8（直流项除外）→ 与中位数比较得 64 位指纹。
// 返回 64 位指纹；解码失败返回 0（占位，不作为有效候选）。
quint64 phash(const QString& path)
{
    QImage img(path);
    if (img.isNull()) return 0;
    img = img.convertToFormat(QImage::Format_Grayscale8);
    img = img.scaled(32, 32, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (img.isNull()) return 0;

    constexpr int N = 32;
    constexpr int K = 8;

    // 行方向 DCT：rowDct[y][v]，对每行的 x 做一维 DCT
    double rowDct[N][K];
    for (int y = 0; y < N; ++y) {
        for (int v = 0; v < K; ++v) {
            double s = 0;
            for (int x = 0; x < N; ++x) {
                s += img.pixelColor(x, y).lightness()
                     * qCos(M_PI / N * (x + 0.5) * v);
            }
            rowDct[y][v] = s;
        }
    }
    // 列方向 DCT，取左上 K×K 系数
    double coeff[K][K];
    for (int u = 0; u < K; ++u) {
        for (int v = 0; v < K; ++v) {
            double s = 0;
            for (int y = 0; y < N; ++y) {
                s += rowDct[y][v] * qCos(M_PI / N * (y + 0.5) * u);
            }
            coeff[u][v] = s;
        }
    }

    std::vector<double> block;
    block.reserve(K * K);
    for (int u = 0; u < K; ++u) {
        for (int v = 0; v < K; ++v) {
            // 跳过直流项 (0,0)，避免整体亮度主导指纹
            if (u == 0 && v == 0) continue;
            block.push_back(coeff[u][v]);
        }
    }
    std::sort(block.begin(), block.end());
    const double median = block[block.size() / 2];

    quint64 hash = 0;
    int bit = 0;
    for (int u = 0; u < K; ++u) {
        for (int v = 0; v < K; ++v) {
            if (u == 0 && v == 0) continue;
            if (coeff[u][v] > median) hash |= (1ULL << bit);
            ++bit;
        }
    }
    return hash;
}

int hamming(quint64 a, quint64 b)
{
    quint64 x = a ^ b;
    int bits = 0;
    while (x) { bits += static_cast<int>(x & 1ULL); x >>= 1; }
    return bits;
}

const QStringList kImageExt = {
    "jpg", "jpeg", "png", "bmp", "gif", "webp", "tiff", "tif"
};

bool isImage(const QFileInfo& fi)
{
    return kImageExt.contains(fi.suffix().toLower());
}

} // namespace

void SimilarImageScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::SimilarImage)) { if (cb) cb(100); return; }

    struct Entry { QString path; qint64 size; QDateTime mtime; quint64 hash; };
    struct Frame { QString dir; int depth; };

    constexpr int kMaxDepth = 8;
    constexpr long long kMaxVisited = 120000;
    const int kMaxImages = topN_;
    constexpr int kHammingThreshold = 10; // 64 位指纹，距离 ≤10 视为近似
    long long visited = 0;

    QVector<Entry> images;
    images.reserve(256);

    for (const QString& root : roots_) {
        std::stack<Frame> st;
        st.push({root, 0});
        while (!st.empty()) {
            Frame f = st.top();
            st.pop();
            if (fsutil::isSystemProtectedDir(f.dir)) continue;
            if (fsutil::isDevDataDir(f.dir)) continue;

            QDir dir(f.dir);
            const QFileInfoList entries =
                dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
            for (const QFileInfo& fi : entries) {
                if (fi.isDir()) {
                    if (f.depth < kMaxDepth &&
                        !fsutil::isSystemProtectedDir(fi.absoluteFilePath()) &&
                        !fsutil::isDevDataDir(fi.absoluteFilePath())) {
                        st.push({fi.absoluteFilePath(), f.depth + 1});
                    }
                    continue;
                }
                if (isImage(fi) && fi.size() >= minBytes_ && images.size() < kMaxImages) {
                    images.push_back({fi.absoluteFilePath(), fi.size(), fi.lastModified(), 0});
                }
            }
            if (++visited >= kMaxVisited) break;
            if (visited % 200 == 0 && cb) cb(20);
        }
    }
    if (cb) cb(20);

    // 计算指纹；解码失败的条目剔除
    int computed = 0;
    for (Entry& e : images) {
        e.hash = phash(e.path);
        if (e.hash != 0) ++computed;
        if (computed % 40 == 0 && cb) cb(20 + 50 * computed / images.size());
    }
    images.erase(std::remove_if(images.begin(), images.end(),
        [](const Entry& e) { return e.hash == 0; }), images.end());

    // 贪心分组：每条只归入首个相似簇；组内取修改时间最新者为建议保留，其余列为相似副本。
    QVector<QVector<int>> groups;
    QSet<int> grouped;
    for (int i = 0; i < images.size(); ++i) {
        if (grouped.contains(i)) continue;
        QVector<int> g;
        g.push_back(i);
        grouped.insert(i);
        for (int j = i + 1; j < images.size(); ++j) {
            if (grouped.contains(j)) continue;
            if (hamming(images[i].hash, images[j].hash) <= kHammingThreshold) {
                g.push_back(j);
                grouped.insert(j);
            }
        }
        if (g.size() >= 2) groups.push_back(g);
    }
    if (cb) cb(80);

    for (const QVector<int>& g : groups) {
        int best = g[0];
        for (int k = 1; k < g.size(); ++k) {
            if (images[g[k]].mtime > images[best].mtime) best = g[k];
        }
        const QString keepName = QFileInfo(images[best].path).fileName();

        for (const int idx : g) {
            if (idx == best) continue;
            const Entry& e = images[idx];
            ResultItem item;
            item.category    = Category::DuplicateFile;
            item.subCategory = SubCategory::SimilarImage;
            item.path        = e.path;
            item.sizeBytes   = e.size;
            item.lastUsed    = e.mtime;
            item.description = "相似图片（建议保留：" + keepName + "）";
            item.isDirectory = false;
            item.groupKey    = "phash:" + QString::number(images[best].hash, 16);
            out.push_back(item);
        }
    }
    if (cb) cb(100);
}

} // namespace dc
