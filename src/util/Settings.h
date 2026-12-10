#pragma once

#include <QJsonObject>
#include <QSet>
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
    mutable QJsonObject m_data;
    // Changed here since the last save. Only these are written: the app and the headless
    // player share the file, and neither may put back what the other took out.
    mutable QSet<QString> m_changed;
};
