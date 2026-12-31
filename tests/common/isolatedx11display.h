// Copyright (C) 2026 KylinSec Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QProcessEnvironment>
#include <QString>
#include <functional>
#include <memory>

#include "testprocess.h"

namespace KfsTest
{

class IsolatedX11Display
{
  public:
    explicit IsolatedX11Display(const QString &workdir);
    ~IsolatedX11Display();

    bool start(QProcessEnvironment *environment, QString *error,
               const std::function<bool()> &cancelled = {});
    void stop();

  private:
    QString m_workdir;
    std::unique_ptr<SessionProcess> m_process;
};

} // namespace KfsTest
