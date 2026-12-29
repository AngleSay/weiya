#include "resultmodel.h"
#include "filesystemutil.h"
#include "feedbackstore.h"
#include "cleangroups.h"

#include <QFileInfo>
#include <QDir>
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

// 进程条目标记文本：32 位 / 未签名 / 父进程 PID，挂在说明列。
QString procBadgeText(const ResultItem& item)
{
    QStringList tags;
    if (item.is32Bit) tags << "32位";
    if (item.unsignedBuild) tags << "未签名";
    if (item.parentPid) tags << "父 " + QString::number(item.parentPid);
    return tags.join(" · ");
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

QString ResultModel::feedbackKeyOf(const ResultItem& item)
{
    const QString leaf = !item.entryName.isEmpty() ? item.entryName
                                                   : QFileInfo(item.path).fileName();
    if (!leaf.isEmpty()) return leaf.toLower();
    return QDir::cleanPath(item.path).toLower();
}

ResultModel::ResultModel(QObject* parent) : QAbstractTableModel(parent) {}

int ResultModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) return 0;  // 两层以内：分组头无子级
    return flatSource_.size();
}
int ResultModel::columnCount(const QModelIndex&) const { return 10; }

QModelIndex ResultModel::parent(const QModelIndex&) const { return {}; }

QModelIndex ResultModel::index(int row, int column, const QModelIndex& parent) const
{
    if (parent.isValid() || row < 0 || row >= flatSource_.size()) return {};
    return createIndex(row, column);
}

bool ResultModel::hasChildren(const QModelIndex& parent) const
{
    if (!parent.isValid()) return !groups_.isEmpty();
    return flatSource_.value(parent.row(), -1) < 0;
}

QVariant ResultModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()) return {};
    const int srow = leafSourceRow(index.row());
    const bool isGroup = srow < 0;

    if (role == RowTypeRole) return isGroup ? 1 : 0;
    if (role == GroupSizeRole && isGroup) {
        return groups_.value(flatGroup_.value(index.row(), -1)).sizeBytes;
    }
    if (role == GroupCollapsedRole && isGroup) {
        const int g = flatGroup_.value(index.row(), -1);
        return g >= 0 && collapsedGroups_.contains(g);
    }

    if (isGroup) {
        const int g = flatGroup_.value(index.row(), -1);
        if (g < 0) return {};
        const GroupRow& grp = groups_[g];
        if (role == Qt::DisplayRole) {
            switch (index.column()) {
            case Name:   return grp.label;
            case Size:   return fsutil::formatSize(grp.sizeBytes);
            case Category: return QString("%1 项").arg(grp.count);
            default:     return {};
            }
        }
        if (role == Qt::ToolTipRole) {
            return QString("%1：%2 项，共 %3").arg(grp.label)
                .arg(grp.count).arg(fsutil::formatSize(grp.sizeBytes));
        }
        return {};
    }

    if (srow < 0 || srow >= items_.size()) return {};
    const ResultItem& item = items_[srow];

    if (role == Qt::CheckStateRole && index.column() == Check) {
        return item.selected ? Qt::Checked : Qt::Unchecked;
    }
    if (role == RiskRole) {
        return static_cast<int>(item.risk);
    }
    if (role == SizeRole) {
        if (isGroup) return groups_.value(flatGroup_.value(index.row(), -1)).sizeBytes;
        return item.sizeBytes;
    }
    if (role == SizeMaxRole) {
        // 分组头占用条以全表最大体量为基准，避免组间条长不可比。
        return maxVisibleSize_;
    }
    if (role == Qt::ToolTipRole) {
        if (isGroup) {
            const int g = flatGroup_.value(index.row(), -1);
            if (g < 0) return {};
            const GroupRow& grp = groups_[g];
            return QString("%1：%2 项，共 %3").arg(grp.label)
                .arg(grp.count).arg(fsutil::formatSize(grp.sizeBytes));
        }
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
        case Risk:     return riskName(item.risk) + "：" + item.riskReason;
        default:       return {};
        }
    }
    if (role == Qt::DisplayRole) {
        switch (index.column()) {
        case Name:     return displayNameOf(item);
        case Pid:      return item.pid ? QString::number(item.pid) : QString("—");
        case Category: return categoryName(item.category);
        case Size:     return fsutil::formatSize(item.sizeBytes);
        case LastUsed:  return item.lastUsed.isValid()
                            ? item.lastUsed.toString("yyyy-MM-dd") : QString("—");
        case Advice:   return adviceName(item.advice);
        case Path:     return item.path;
        case Desc: {
            if (item.category == Category::RunningProcess) {
                const QString badges = procBadgeText(item);
                return badges.isEmpty() ? item.description
                                        : item.description + "（" + badges + "）";
            }
            return item.description;
        }
        case Risk:     return riskName(item.risk);
        default:       return {};
        }
    }
}

Qt::ItemFlags ResultModel::flags(const QModelIndex& index) const
{
    Qt::ItemFlags f = QAbstractTableModel::flags(index);
    if (!index.isValid()) return f;
    // 分组头不可勾选、不可选中作为清理条目。
    if (leafSourceRow(index.row()) < 0) return f | Qt::ItemIsEnabled;

    if (index.column() == Check) {
        const int srow = leafSourceRow(index.row());
        if (srow >= 0 && items_[srow].risk == RiskLevel::Locked) {
            f &= ~Qt::ItemIsUserCheckable;
        } else {
            f |= Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable;
        }
    }
    return f;
}

bool ResultModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (!index.isValid()) return false;
    const int srow = leafSourceRow(index.row());
    if (srow < 0) return false;
    if (role == Qt::CheckStateRole && index.column() == Check) {
        if (items_[srow].risk == RiskLevel::Locked) return false;
        const auto state = static_cast<Qt::CheckState>(value.toInt());
        items_[srow].selected = state == Qt::Checked;
        emit dataChanged(index, index, {Qt::CheckStateRole});
        return true;
    }
    return false;
}

QVariant ResultModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal) return {};
    if (role == Qt::TextAlignmentRole) {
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
    case Risk:     return "风险";
    }
    return {};
}

bool ResultModel::matchesFilter(const ResultItem& it) const
{
    if (riskFilter_ && it.risk != *riskFilter_) return false;
    if (catFilter_ && it.category != *catFilter_) return false;
    if (!keywordLower_.isEmpty()) {
        if (!it.path.toLower().contains(keywordLower_) &&
            !displayNameOf(it).toLower().contains(keywordLower_) &&
            !it.description.toLower().contains(keywordLower_))
            return false;
    }
    return true;
}

void ResultModel::rebuildVisible()
{
    std::vector<int> order;
    for (int i = 0; i < items_.size(); ++i) order.push_back(i);

    std::sort(order.begin(), order.end(), [&](int a, int b) {
        const ResultItem& x = items_[a];
        const ResultItem& y = items_[b];
        switch (sortKey_) {
        case SortKey::Size:   return sortDesc_ ? x.sizeBytes > y.sizeBytes
                                               : x.sizeBytes < y.sizeBytes;
        case SortKey::LastUsed: {
            const QDateTime xt = x.lastUsed.isValid() ? x.lastUsed : QDateTime();
            const QDateTime yt = y.lastUsed.isValid() ? y.lastUsed : QDateTime();
            return sortDesc_ ? xt > yt : xt < yt;
        }
        case SortKey::Name: {
            const int c = displayNameOf(x).compare(displayNameOf(y), Qt::CaseInsensitive);
            return sortDesc_ ? c > 0 : c < 0;
        }
        case SortKey::Risk:
            return static_cast<int>(x.risk) < static_cast<int>(y.risk);
        case SortKey::Necessity:
            // 必要性评分越低越可禁用；开机提速看板默认低必要性优先置顶。
            return sortDesc_ ? x.necessityScore > y.necessityScore
                             : x.necessityScore < y.necessityScore;
        }
        return true;
    });

    visibleRows_.clear();
    sourceToVisible_.clear();
    maxVisibleSize_ = 0;
    for (int idx : order) {
        if (matchesFilter(items_[idx])) {
            sourceToVisible_.insert(idx, visibleRows_.size());
            visibleRows_.append(idx);
            if (items_[idx].sizeBytes > maxVisibleSize_) maxVisibleSize_ = items_[idx].sizeBytes;
        }
    }
    rebuildGroups();
    emit visibleChanged();
}

void ResultModel::rebuildGroups()
{
    groups_.clear();
    flatSource_.clear();
    flatGroup_.clear();

    QHash<SubCategory, int> groupIndex;
    for (int src : visibleRows_) {
        const ResultItem& it = items_[src];
        if (!groupIndex.contains(it.subCategory)) {
            GroupRow grp;
            grp.sub = it.subCategory;
            grp.label = subCategoryName(it.subCategory);
            groupIndex.insert(it.subCategory, groups_.size());
            groups_.append(grp);
        }
        GroupRow& grp = groups_[groupIndex[it.subCategory]];
        grp.sourceRows.append(src);
        grp.sizeBytes += it.sizeBytes;
        ++grp.count;
    }

    // 分组按体量从大到小排序；组内保持可见排序。
    std::sort(groups_.begin(), groups_.end(), [](const GroupRow& a, const GroupRow& b) {
        return a.sizeBytes > b.sizeBytes;
    });

    for (int g = 0; g < groups_.size(); ++g) {
        const GroupRow& grp = groups_[g];
        flatSource_.append(-1);
        flatGroup_.append(g);
        if (collapsedGroups_.contains(g)) continue;
        for (int src : grp.sourceRows) {
            flatSource_.append(src);
            flatGroup_.append(g);
        }
    }
}

int ResultModel::leafSourceRow(int visibleRow) const
{
    if (visibleRow < 0 || visibleRow >= flatSource_.size()) return -1;
    return flatSource_[visibleRow];
}

int ResultModel::toggleGroup(int visibleRow)
{
    if (visibleRow < 0 || visibleRow >= flatGroup_.size()) return -1;
    const int g = flatGroup_[visibleRow];
    if (g < 0) return -1;
    if (collapsedGroups_.contains(g)) collapsedGroups_.remove(g);
    else collapsedGroups_.insert(g);
    beginResetModel();
    rebuildGroups();
    endResetModel();
    return g;
}

void ResultModel::setItems(QList<ResultItem> items)
{
    beginResetModel();
    items_ = std::move(items);
    collapsedGroups_.clear();  // 新一轮扫描后默认全部分组展开
    rebuildVisible();
    endResetModel();
}

void ResultModel::clear()
{
    beginResetModel();
    items_.clear();
    visibleRows_.clear();
    sourceToVisible_.clear();
    endResetModel();
}

void ResultModel::selectAll(bool on)
{
    for (auto& it : items_) {
        if (it.risk == RiskLevel::Locked) { it.selected = false; continue; }
        it.selected = on;
    }
    emit dataChanged(index(0, Check), index(visibleRows_.size() - 1, Check), {Qt::CheckStateRole});
}

ResultModel::RecommendResult ResultModel::selectRecommended()
{
    RecommendResult res;
    for (auto& it : items_) {
        if (it.risk == RiskLevel::Locked) { it.selected = false; continue; }
        // 用户曾手动保留的条目：即使属 Safe 档也不预勾，尊重用户上次选择。
        if (FeedbackStore::isKept(feedbackKeyOf(it))) { it.selected = false; continue; }
        // 推荐集：可再生缓存等 Safe 档默认勾选；谨慎项（大文件/重复/闲置/软件/隐私痕迹）不预勾，交用户确认。
        it.selected = (it.risk == RiskLevel::Safe);
        if (it.selected) {
            ++res.count;
            res.bytes += it.sizeBytes;
        }
    }
    emit dataChanged(index(0, Check), index(visibleRows_.size() - 1, Check), {Qt::CheckStateRole});
    return res;
}

void ResultModel::setRiskFilter(std::optional<RiskLevel> level)
{
    riskFilter_ = std::move(level);
    beginResetModel();
    rebuildVisible();
    endResetModel();
}

void ResultModel::setKeyword(const QString& keyword)
{
    keyword_ = keyword.trimmed();
    keywordLower_ = keyword_.toLower();
    beginResetModel();
    rebuildVisible();
    endResetModel();
}

void ResultModel::setCategoryFilter(std::optional<dc::Category> cat)
{
    catFilter_ = std::move(cat);
    beginResetModel();
    rebuildVisible();
    endResetModel();
}

void ResultModel::setSort(SortKey key, bool desc)
{
    sortKey_ = key;
    sortDesc_ = desc;
    beginResetModel();
    rebuildVisible();
    endResetModel();
}

bool ResultModel::isRowVisible(int row) const
{
    return sourceToVisible_.contains(row);
}

int ResultModel::visibleRow(int sourceRow) const
{
    return sourceToVisible_.value(sourceRow, -1);
}

int ResultModel::sourceRow(int visibleRow) const
{
    return leafSourceRow(visibleRow);
}

QList<ResultItem> ResultModel::visibleItems() const
{
    QList<ResultItem> out;
    for (int r : visibleRows_) out << items_[r];
    return out;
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

QList<PieSlice> ResultModel::slicesByPublisher(const QString& driveFilter) const
{
    static const QColor palette[] = {
        QColor("#4C8BF5"), QColor("#66BB6A"), QColor("#FFA726"),
        QColor("#AB47BC"), QColor("#26A69A"), QColor("#EC407A")
    };
    QHash<QString, PieSlice> map;
    int idx = 0;
    for (const auto& it : items_) {
        if (!driveFilter.isEmpty() && it.drive != driveFilter) continue;
        QString pub = it.publisher.trimmed();
        if (pub.isEmpty()) pub = it.entryName.isEmpty()
            ? QFileInfo(it.path).fileName() : it.entryName;
        if (pub.isEmpty()) pub = QStringLiteral("其他");
        if (!map.contains(pub)) {
            auto& s = map[pub];
            s.label = pub;
            s.color = palette[idx++ % (sizeof(palette) / sizeof(palette[0]))];
        }
        auto& s = map[pub];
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

QList<PieSlice> ResultModel::slicesByGroup() const
{
    QList<PieSlice> out;
    out.reserve(groupCount());
    for (int g = 0; g < groupCount(); ++g) {
        const auto group = static_cast<CleanGroup>(g);
        PieSlice slice;
        slice.label = groupMeta(group).name;
        slice.color = groupMeta(group).color;
        slice.sizeBytes = 0;
        slice.count = 0;
        out << slice;
    }
    for (const auto& it : items_) {
        auto& s = out[static_cast<int>(groupOf(it))];
        s.sizeBytes += it.sizeBytes;
        ++s.count;
    }
    std::sort(out.begin(), out.end(), [](const PieSlice& a, const PieSlice& b) {
        return a.sizeBytes > b.sizeBytes;
    });
    return out;
}

} // namespace dc
