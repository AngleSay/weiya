#include "resultmodel.h"
#include "filesystemutil.h"

#include <QFileInfo>
#include <QHash>
#include <vector>
#include <algorithm>

namespace dc {

namespace {

// 条目显示名：优先取业务名（进程名 / 软件名 / 启动项名 / 账号名），
// 退回文件名，再退回完整路径
QString displayNameOf(const ResultItem& item)
{
    if (!item.entryName.isEmpty()) return item.entryName;
    const QString leaf = QFileInfo(item.path).fileName();
    return leaf.isEmpty() ? item.path : leaf;
}

QColor categoryColor(Category c)
{
    switch (c) {
    case Category::EmptyFolder:    return QColor("#9E9E9E");
    case Category::JunkFile:       return QColor("#4C8BF5");
    case Category::BrowserCache:   return QColor("#66BB6A");
    case Category::LargeFile:      return QColor("#FF7043");
    case Category::DuplicateFile:  return QColor("#EC407A");
    case Category::IdleFile:       return QColor("#FF9800");
    case Category::InstalledApp:   return QColor("#607D8B");
    case Category::RunningProcess:  return QColor("#5C6BC0");
    case Category::StartupEntry:   return QColor("#AB47BC");
    case Category::ProtectedData:   return QColor("#1E88E5");
    }
    return QColor("#BDBDBD");
}

} // namespace

ResultModel::ResultModel(QObject* parent) : QAbstractTableModel(parent) {}

int ResultModel::rowCount(const QModelIndex&) const { return items_.size(); }
int ResultModel::columnCount(const QModelIndex&) const { return 9; }

QVariant ResultModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= items_.size()) return {};
    const ResultItem& item = items_[index.row()];

    if (role == Qt::CheckStateRole && index.column() == Check) {
        return item.selected ? Qt::Checked : Qt::Unchecked;
    }
    if (role == Qt::ToolTipRole) {
        switch (index.column()) {
        case Name:     return item.path;
        case Pid:      return item.pid ? QString::number(item.pid) : QString("—");
        case Category: return categoryName(item.category);
        case Size:     return fsutil::formatSize(item.sizeBytes);
        case LastUsed: return item.lastUsed.isValid()
                            ? item.lastUsed.toString("yyyy-MM-dd") : QString("—");
        case Advice:   return adviceName(item.advice);
        case Path:     return item.path;
        case Desc:     return item.description;
        default:       return {};
        }
    }
    if (role != Qt::DisplayRole) return {};

    switch (index.column()) {
    case Name:     return displayNameOf(item);
    case Pid:      return item.pid ? QString::number(item.pid) : QString("—");
    case Category: return categoryName(item.category);
    case Size:     return fsutil::formatSize(item.sizeBytes);
    case LastUsed:  return item.lastUsed.isValid()
                        ? item.lastUsed.toString("yyyy-MM-dd") : QString("—");
    case Advice:   return adviceName(item.advice);
    case Path:     return item.path;
    case Desc:     return item.description;
    default:       return {};
    }
}

Qt::ItemFlags ResultModel::flags(const QModelIndex& index) const
{
    Qt::ItemFlags f = QAbstractTableModel::flags(index);
    if (index.column() == Check) f |= Qt::ItemIsUserCheckable;
    return f;
}

bool ResultModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (!index.isValid()) return false;
    if (role == Qt::CheckStateRole && index.column() == Check) {
        items_[index.row()].selected =
            static_cast<Qt::CheckState>(value.toInt()) == Qt::Checked;
        emit dataChanged(index, index, {Qt::CheckStateRole});
        return true;
    }
    return false;
}

QVariant ResultModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal) return {};
    if (role == Qt::TextAlignmentRole) {
        // 勾选列居中，其余表头统一左对齐，视觉更整齐
        return section == Check
            ? QVariant(Qt::AlignHCenter | Qt::AlignVCenter)
            : QVariant(Qt::AlignLeft | Qt::AlignVCenter);
    }
    if (role != Qt::DisplayRole) return {};
    switch (section) {
    case Check:    return "";
    case Name:     return "名称";
    case Pid:      return "PID";
    case Category: return "分类";
    case Size:     return "大小";
    case LastUsed: return "最近使用";
    case Advice:   return "建议";
    case Path:     return "路径";
    case Desc:     return "说明";
    }
    return {};
}

void ResultModel::setItems(const QList<ResultItem>& items)
{
    beginResetModel();
    items_ = items;
    // 默认排序：有占用的条目优先于 0B 空目录，同组内按大小降序，避免空文件夹刷屏首屏。
    std::sort(items_.begin(), items_.end(), [](const ResultItem& a, const ResultItem& b) {
        const bool aBig = a.sizeBytes > 0;
        const bool bBig = b.sizeBytes > 0;
        if (aBig != bBig) return aBig;
        return a.sizeBytes > b.sizeBytes;
    });
    endResetModel();
}

void ResultModel::clear()
{
    beginResetModel();
    items_.clear();
    endResetModel();
}

void ResultModel::selectAll(bool on)
{
    for (auto& it : items_) it.selected = on;
    emit dataChanged(index(0, Check), index(items_.size() - 1, Check), {Qt::CheckStateRole});
}

QList<ResultItem> ResultModel::selectedItems() const
{
    QList<ResultItem> out;
    for (const auto& it : items_) if (it.selected) out << it;
    return out;
}

qint64 ResultModel::selectedSize() const
{
    qint64 total = 0;
    for (const auto& it : items_) if (it.selected) total += it.sizeBytes;
    return total;
}

qint64 ResultModel::totalSize() const
{
    qint64 total = 0;
    for (const auto& it : items_) total += it.sizeBytes;
    return total;
}

QStringList ResultModel::drives() const
{
    QStringList out;
    for (const auto& it : items_) {
        if (!it.drive.isEmpty() && !out.contains(it.drive)) out << it.drive;
    }
    return out;
}

QList<PieSlice> ResultModel::slicesByCategory(const QString& driveFilter) const
{
    QHash<QString, PieSlice> map;
    for (const auto& it : items_) {
        if (!driveFilter.isEmpty() && it.drive != driveFilter) continue;
        const QString k = categoryName(it.category);
        auto& s = map[k];
        s.label = k;
        s.color = categoryColor(it.category);
        s.sizeBytes += it.sizeBytes;
        ++s.count;
    }

    QList<PieSlice> out;
    for (const auto& s : map) out << s;
    std::sort(out.begin(), out.end(), [](const PieSlice& a, const PieSlice& b) {
        return a.sizeBytes > b.sizeBytes;
    });
    return out;
}

QList<PieSlice> ResultModel::slicesBySubCategory(const QString& driveFilter) const
{
    QHash<SubCategory, PieSlice> map;
    for (const auto& it : items_) {
        if (!driveFilter.isEmpty() && it.drive != driveFilter) continue;
        auto& s = map[it.subCategory];
        s.label = subCategoryName(it.subCategory);
        s.color = subCategoryColor(it.subCategory);
        s.sizeBytes += it.sizeBytes;
        ++s.count;
    }

    QList<PieSlice> out;
    for (const auto& s : map) out << s;
    std::sort(out.begin(), out.end(), [](const PieSlice& a, const PieSlice& b) {
        return a.sizeBytes > b.sizeBytes;
    });
    return out;
}

QList<PieSlice> ResultModel::slicesByDrive() const
{
    static const QColor palette[] = {
        QColor("#4C8BF5"), QColor("#66BB6A"), QColor("#FFA726"),
        QColor("#AB47BC"), QColor("#26A69A"), QColor("#EC407A")
    };

    QHash<QString, PieSlice> map;
    int idx = 0;
    for (const auto& it : items_) {
        if (it.drive.isEmpty()) continue;
        if (!map.contains(it.drive)) {
            auto& s = map[it.drive];
            s.label = it.drive;
            s.color = palette[idx++ % (sizeof(palette) / sizeof(palette[0]))];
        }
        auto& s = map[it.drive];
        s.sizeBytes += it.sizeBytes;
        ++s.count;
    }

    QList<PieSlice> out;
    for (const auto& s : map) out << s;
    std::sort(out.begin(), out.end(), [](const PieSlice& a, const PieSlice& b) {
        return a.sizeBytes > b.sizeBytes;
    });
    return out;
}

} // namespace dc
