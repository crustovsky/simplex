#pragma once

#include <QJsonObject>
#include <QString>

// One small JSON file, readable by the user only. Holds tokens, so never log it.
class Settings
{
public:
    explicit Settings(const QString &path);

    QString get(const QString &key) const;
    void set(const QString &key, const QString &value); // empty removes the key
    bool save() const;

private:
    QString m_path;
    QJsonObject m_data;
    mutable bool m_dirty = false; // changed since the last save
};
