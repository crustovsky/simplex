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
    // A number written by hand ("windowWidth": 400) counts as well.
    const QJsonValue value = m_data[key];
    return value.isDouble() ? QString::number(value.toDouble()) : value.toString();
}

void Settings::set(const QString &key, const QString &value)
{
    if (get(key) == value && !m_data[key].isDouble())
        return;
    if (value.isEmpty())
        m_data.remove(key);
    else
        m_data[key] = value;
    m_changed.insert(key);
}

bool Settings::save() const
{
    if (m_changed.isEmpty())
        return true; // nothing to write, and this runs on the interface's thread
    // The file as it is now, with what changed here laid over it.
    QJsonObject merged = m_data;
    if (QFile now(m_path); now.open(QIODevice::ReadOnly)) {
        merged = QJsonDocument::fromJson(now.readAll()).object();
        for (const QString &key : std::as_const(m_changed)) {
            if (m_data.contains(key))
                merged[key] = m_data[key];
            else
                merged.remove(key);
        }
    }
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.setPermissions(OwnerOnly); // before any token is written
    f.write(QJsonDocument(merged).toJson());
    if (!f.commit())
        return false;
    m_data = merged;
    m_changed.clear();
    return true;
}
