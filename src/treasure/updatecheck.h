#pragma once
#include <QObject>
#include <QString>
#include <QNetworkAccessManager>

namespace dc::treasure {

struct UpdateInfo {
    bool checked = false;
    bool hasUpdate = false;
    QString latestVersion;
    QString notes;
    QString url;
    QString error;
};

// 应用内更新检查：GitHub Release 直连，失败回退内置加速节点。
class UpdateChecker : public QObject {
    Q_OBJECT
public:
    explicit UpdateChecker(QObject* parent = nullptr);
    void check(const QString& currentVersion);

signals:
    void finished(const UpdateInfo& info);

private slots:
    void onReply();

private:
    void fetch(const QUrl& url, bool fallback);
    QNetworkAccessManager* nam_ = nullptr;
    QNetworkReply* reply_ = nullptr;
    QString currentVersion_;
    int fallbackTries_ = 0;
};

} // namespace dc::treasure
