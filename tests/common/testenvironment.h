// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <functional>

namespace KfsTest
{

class TestEnvironment
{
  public:
    explicit TestEnvironment(const QString &root);

    bool createDirectories(const QStringList &paths, QString *error);
    QString root() const;
    QString path(const QString &relative) const;
    QProcessEnvironment processEnvironment() const;

  private:
    QString m_root;
};

QByteArray readFile(const QString &path);
bool writeFile(const QString &path, const QByteArray &data);
QByteArray sha256File(const QString &path);
bool waitUntil(const std::function<bool()> &predicate, int timeoutMs = 10000);

} // namespace KfsTest
