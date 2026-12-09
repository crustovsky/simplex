#include "Settings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>

static const auto OwnerOnly = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

Settings::Settings(const QString &path) : m_path(path)
{
    QFile f(path);
    if (f.open(QIODevice::ReadOnly))
        m_data = QJsonDocument::fromJson(f.readAll()).object();
}

QString Settings::get(const QString &key) const
{
    return m_data[key].toString();
}

void Settings::set(const QString &key, const QString &value)
{
    if (value.isEmpty())
        m_data.remove(key);
    else
        m_data[key] = value;
}

bool Settings::save() const
{
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.setPermissions(OwnerOnly); // before any token is written
    f.write(QJsonDocument(m_data).toJson());
    return f.commit() && QFile::setPermissions(m_path, OwnerOnly);
}
