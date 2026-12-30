// Copyright(c) 2017-2019 Alejandro Sirgo Rica & Contributors
//
// This file is part of Flameshot.
//
//     Flameshot is free software: you can redistribute it and/or modify
//     it under the terms of the GNU General Public License as published by
//     the Free Software Foundation, either version 3 of the License, or
//     (at your option) any later version.
//
//     Flameshot is distributed in the hope that it will be useful,
//     but WITHOUT ANY WARRANTY; without even the implied warranty of
//     MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//     GNU General Public License for more details.
//
//     You should have received a copy of the GNU General Public License
//     along with Flameshot.  If not, see <http://www.gnu.org/licenses/>.

#include "confighandler.h"
#include <algorithm>
#include <QFile>
#include <QDir>
#include <QCoreApplication>

#include <QDebug>

namespace {

// pinButtonMigrated 表示当前按钮列表已完成一次性迁移。贴图是否启用只看 buttons。
// 新版首次保存也要写标记，否则用户取消贴图后，下次读取会被当作旧配置补回。
// 恢复默认设置会同时清除列表和标记，未保存列表时直接使用含贴图的默认值。
void saveButtonList(QSettings &settings, const QVector<int> &buttons)
{
    settings.setValue(QStringLiteral("buttons"), QVariant::fromValue(buttons.toList()));
    settings.setValue(QStringLiteral("pinButtonMigrated"), true);
}

} // namespace

ConfigHandler::ConfigHandler(){
    m_settings.setDefaultFormat(QSettings::IniFormat);
}

QVector<CaptureButton::ButtonType> ConfigHandler::getButtons() {
    QVector<CaptureButton::ButtonType> buttons;
    if (m_settings.contains(QStringLiteral("buttons"))) {
        // TODO: remove toList in v1.0
        QVector<int> buttonsInt =
                m_settings.value(QStringLiteral("buttons")).value<QList<int> >().toVector();
        const bool modified = normalizeButtons(buttonsInt);
        // 旧版只保存按钮 ID，无法区分旧版未提供贴图和用户主动关闭贴图。
        // 升级或导入未标记的旧列表时只补一次，已有贴图则只标记迁移完成。
        const bool migratePin = !m_settings.value(QStringLiteral("pinButtonMigrated"), false).toBool();
        if (migratePin && !buttonsInt.contains(CaptureButton::TYPE_PIN)) {
            buttonsInt.append(CaptureButton::TYPE_PIN);
        }
        if (modified || migratePin) {
            saveButtonList(m_settings, buttonsInt);
        }
        buttons = fromIntToButton(buttonsInt);
    } else {
        // Default tools
        buttons << CaptureButton::TYPE_PENCIL
                << CaptureButton::TYPE_DRAWER
                << CaptureButton::TYPE_ARROW
                //<< CaptureButton::TYPE_SELECTION
                << CaptureButton::TYPE_RECTANGLE
                << CaptureButton::TYPE_CIRCLE
                << CaptureButton::TYPE_MARKER
                << CaptureButton::TYPE_BLUR
                //<< CaptureButton::TYPE_SELECTIONINDICATOR
                //<< CaptureButton::TYPE_MOVESELECTION
                << CaptureButton::TYPE_UNDO
                // << CaptureButton::TYPE_REDO
//                << CaptureButton::TYPE_COPY
                << CaptureButton::TYPE_SAVE
                << CaptureButton::TYPE_EXIT
//                << CaptureButton::TYPE_IMAGEUPLOADER
//                << CaptureButton::TYPE_OPEN_APP
                << CaptureButton::TYPE_TEXT
                << CaptureButton::TYPE_SAVEOPTION
                << CaptureButton::TYPE_PIN;
    }

    using bt = CaptureButton::ButtonType;
    std::sort(buttons.begin(), buttons.end(), [](bt a, bt b){
        return CaptureButton::getPriorityByButton(a) <
                CaptureButton::getPriorityByButton(b);
    });
    return buttons;
}

void ConfigHandler::setButtons(const QVector<CaptureButton::ButtonType> &buttons) {
    QVector<int> l = fromButtonToInt(buttons);
    normalizeButtons(l);
    saveButtonList(m_settings, l);
}

QVector<QColor> ConfigHandler::getUserColors() {
    QVector<QColor> colors;
    const QVector<QColor> &defaultColors = {
        Qt::red,
        QColor(250,204,0),
        //Qt::cyan,
        QColor(0,255,255),
        //Qt::blue,
        Qt::black,
        Qt::white
        //Qt::magenta,
        //Qt::darkMagenta
    };

    if (m_settings.contains(QStringLiteral("userColors"))) {
        for (const QString &hex : m_settings.value(QStringLiteral("userColors")).toStringList()) {
            if (QColor::isValidColor(hex)) {
                colors.append(QColor(hex));
            }
        }

        if (colors.isEmpty()) {
            colors = defaultColors;
        }
    } else {
        colors = defaultColors;
    }

    return colors;
}

void ConfigHandler::setUserColors(const QVector<QColor> &l) {
    QStringList hexColors;

    for (const QColor &color : l) {
        hexColors.append(color.name());
    }

    m_settings.setValue(QStringLiteral("userColors"), QVariant::fromValue(hexColors));
}

QString ConfigHandler::savePathValue() {
    return m_settings.value(QStringLiteral("savePath")).toString();
}

void ConfigHandler::setSavePath(const QString &savePath) {
    m_settings.setValue(QStringLiteral("savePath"), savePath);
}

QColor ConfigHandler::uiMainColorValue() {
    QColor res = QColor(255,255,255);

    if (m_settings.contains(QStringLiteral("uiColor"))) {
        QString hex = m_settings.value(QStringLiteral("uiColor")).toString();

        if (QColor::isValidColor(hex)) {
            res = QColor(hex);
        }
    }
    return res;
}

void ConfigHandler::setUIMainColor(const QColor &c) {
    m_settings.setValue(QStringLiteral("uiColor"), c.name());
}

QColor ConfigHandler::uiContrastColorValue() {
    QColor res = QColor(255,255,255);

    if (m_settings.contains(QStringLiteral("contastUiColor"))) {
        QString hex = m_settings.value(QStringLiteral("contastUiColor")).toString();

        if (QColor::isValidColor(hex)) {
            res = QColor(hex);
        }
    }

    return res;
}

void ConfigHandler::setUIContrastColor(const QColor &c) {
    m_settings.setValue(QStringLiteral("contastUiColor"), c.name());
}

QColor ConfigHandler::drawColorValue() {
    QColor res(Qt::red);

    if (m_settings.contains(QStringLiteral("drawColor"))) {
        QString hex = m_settings.value(QStringLiteral("drawColor")).toString();

        if (QColor::isValidColor(hex)) {
            res = QColor(hex);
        }
    }

    return res;
}

void ConfigHandler::setDrawColor(const QColor &c) {
    m_settings.setValue(QStringLiteral("drawColor"), c.name());
}

bool ConfigHandler::showHelpValue() {
    bool res = true;
    if (m_settings.contains(QStringLiteral("showHelp"))) {
        res = m_settings.value(QStringLiteral("showHelp")).toBool();
    }
    return res;
}

void ConfigHandler::setShowHelp(const bool showHelp) {
    m_settings.setValue(QStringLiteral("showHelp"), showHelp);
}

bool ConfigHandler::desktopNotificationValue() {
    bool res = true;
    if (m_settings.contains(QStringLiteral("showDesktopNotification"))) {
        res = m_settings.value(QStringLiteral("showDesktopNotification")).toBool();
    }
    return res;
}

void ConfigHandler::setDesktopNotification(const bool showDesktopNotification) {
    m_settings.setValue(QStringLiteral("showDesktopNotification"), showDesktopNotification);
}

QString ConfigHandler::filenamePatternValue() {
    return m_settings.value(QStringLiteral("filenamePattern")).toString();
}

void ConfigHandler::setFilenamePattern(const QString &pattern) {
    return m_settings.setValue(QStringLiteral("filenamePattern"), pattern);
}

bool ConfigHandler::disabledTrayIconValue() {
    bool res = false;
    if (m_settings.contains(QStringLiteral("disabledTrayIcon"))) {
        res = m_settings.value(QStringLiteral("disabledTrayIcon")).toBool();
    }
    return res;
}

void ConfigHandler::setDisabledTrayIcon(const bool disabledTrayIcon) {
    m_settings.setValue(QStringLiteral("disabledTrayIcon"), disabledTrayIcon);
}

int ConfigHandler::drawThicknessValue() {
    int res = 1;
    if (m_settings.contains(QStringLiteral("drawThickness"))) {
        res = m_settings.value(QStringLiteral("drawThickness")).toInt();
    }
    return res;
}

void ConfigHandler::setdrawThickness(const int thickness) {
    m_settings.setValue(QStringLiteral("drawThickness"), thickness);
}

bool ConfigHandler::keepOpenAppLauncherValue() {
    return m_settings.value(QStringLiteral("keepOpenAppLauncher")).toBool();
}

void ConfigHandler::setKeepOpenAppLauncher(const bool keepOpen) {
    m_settings.setValue(QStringLiteral("keepOpenAppLauncher"), keepOpen);
}

bool ConfigHandler::startupLaunchValue() {
    bool res = false;

    if (m_settings.contains(QStringLiteral("startupLaunch"))) {
        res = m_settings.value(QStringLiteral("startupLaunch")).toBool();
    }

    if (res != verifyLaunchFile()) {
        setStartupLaunch(res);
    }

    return res;
}

bool ConfigHandler::verifyLaunchFile() {
    bool res = false;

    QString path = QDir::homePath() + "/.config/autostart/Flameshot.desktop";
    res = QFile(path).exists();
    return res;
}

void ConfigHandler::setStartupLaunch(const bool start) {
    QString path = QDir::homePath() + "/.config/autostart/";
    QDir autostartDir(path);
    if (!autostartDir.exists()) {
        autostartDir.mkpath(".");
    }

    QFile file(path + "Flameshot.desktop");
    if (start) {
        if (file.open(QIODevice::WriteOnly)) {
            QByteArray data("[Desktop Entry]\nName=kiran-flameshot\nIcon=flameshot"
                            "\nExec=kiran-flameshot\nTerminal=false\nType=Application"
                            "\nX-KIRAN-Autostart-enabled=true\n");
            file.write(data);
        }
    } else {
        file.remove();
    }
    m_settings.setValue(QStringLiteral("startupLaunch"), start);
}

//调整背景透明度
int ConfigHandler::contrastOpacityValue() {
    int opacity = 160;
    if (m_settings.contains(QStringLiteral("contrastOpacity"))) {
        opacity = m_settings.value(QStringLiteral("contrastOpacity")).toInt();
        opacity = qBound(0, opacity, 255);
    }
    return opacity;
}

void ConfigHandler::setContrastOpacity(const int transparency) {
    m_settings.setValue(QStringLiteral("contrastOpacity"), transparency);
}

bool ConfigHandler::closeAfterScreenshotValue() {
    return m_settings.value(QStringLiteral("closeAfterScreenshot")).toBool();
}

void ConfigHandler::setCloseAfterScreenshot(const bool close) {
    m_settings.setValue(QStringLiteral("closeAfterScreenshot"), close);
}

bool ConfigHandler::includeCursorValue() {
    return m_settings.value(QStringLiteral("includeCursor"), false).toBool();
}

void ConfigHandler::setIncludeCursor(const bool include) {
    m_settings.setValue(QStringLiteral("includeCursor"), include);
}

bool ConfigHandler::copyAndCloseAfterUploadEnabled() {
    return m_settings.value(QStringLiteral("copyAndCloseAfterUpload")).toBool();
}

void ConfigHandler::setCopyAndCloseAfterUploadEnabled(const bool value) {
    m_settings.setValue(QStringLiteral("copyAndCloseAfterUpload"), value);
}

void ConfigHandler::setDefaults() {
    m_settings.clear();
}

void ConfigHandler::setAllTheButtons() {
    setButtons(CaptureButton::getIterableButtonTypes());
}

QString ConfigHandler::configFilePath() const {
    return m_settings.fileName();
}

bool ConfigHandler::normalizeButtons(QVector<int> &buttons) {
    auto listTypes = CaptureButton::getIterableButtonTypes();
    QVector<int> listTypesInt;
    for(auto i: listTypes)
        listTypesInt << static_cast<int>(i);

    bool hasChanged = false;
    for (int i = 0; i < buttons.size(); i++) {
        if (!listTypesInt.contains(buttons.at(i))) {
            buttons.remove(i);
            hasChanged = true;
        }
    }
    return hasChanged;
}

QVector<CaptureButton::ButtonType> ConfigHandler::fromIntToButton(
        const QVector<int> &l)
{
    QVector<CaptureButton::ButtonType> buttons;
    for (auto const i: l)
        buttons << static_cast<CaptureButton::ButtonType>(i);
    return buttons;
}

QVector<int> ConfigHandler::fromButtonToInt(
        const QVector<CaptureButton::ButtonType> &l)
{
    QVector<int> buttons;
    for (auto const i: l)
        buttons << static_cast<int>(i);
    return buttons;
}

QString ConfigHandler::PFormatValue() {
    QString pformat = "jpg";
    if (m_settings.contains(QStringLiteral("pformat"))) {
        pformat = m_settings.value(QStringLiteral("pformat")).toString();
    }
    return pformat;
}

void ConfigHandler::setPFormatValue(const QString &picture_format) {
        m_settings.setValue(QStringLiteral("pformat"), picture_format);
}

QString ConfigHandler::defaultSaveTip() {
        QString saveTip = "desktip";
        if (m_settings.contains(QStringLiteral("saveTip"))) {
            saveTip = m_settings.value(QStringLiteral("saveTip")).toString();
        }
        return saveTip;
}

void ConfigHandler::setSaveTip(const QString &savetip) {
        m_settings.setValue(QStringLiteral("saveTip"), savetip);
}
