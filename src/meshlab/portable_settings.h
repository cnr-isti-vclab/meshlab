// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef MESHLAB_PORTABLE_SETTINGS_H
#define MESHLAB_PORTABLE_SETTINGS_H
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QSettings>
#include <QStyle>
#include <QStyleFactory>

inline bool configurePortableSettings(QApplication& app) {
    const QString root=QCoreApplication::applicationDirPath();
    if(!QFileInfo::exists(root+"/portable.flag")) return false;
    const QString settings=root+"/Settings";
    QDir().mkpath(settings);
    app.setProperty("meshlabPortable",true);
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,settings);
    QSettings::setPath(QSettings::IniFormat,QSettings::SystemScope,settings+"/System");
    return true;
}

inline bool exportPortableSettings(QApplication& app,const QString& profile,const QString& target) {
    QSettings source(QSettings::NativeFormat,QSettings::UserScope,
                     QCoreApplication::organizationName(),profile);
    QDir().mkpath(QFileInfo(target).absolutePath());
    QSettings out(target,QSettings::IniFormat);
    out.clear();
    for(const QString& key:source.allKeys()) {
        // A portable folder must not inherit this machine's file history or
        // absolute plugin paths. Its UI/rendering preferences are preserved.
        if(key=="pluginsPath" || key=="ToDeletePlugins" ||
           key.contains("recent",Qt::CaseInsensitive) ||
           key.contains("lastUsed",Qt::CaseInsensitive)) continue;
        out.setValue(key,source.value(key));
    }
    out.setValue("StableLayers/initialized",true);
    out.setValue("Portable/style",app.style()->objectName());
    out.setValue("Portable/font",app.font().toString());
    out.setValue("Portable/schema",1);
    out.sync();
    return out.status()==QSettings::NoError;
}

inline void applyPortableAppearance(QApplication& app,QSettings& settings) {
    const QString style=settings.value("Portable/style").toString();
    if(!style.isEmpty()) if(auto* nativeStyle=QStyleFactory::create(style)) app.setStyle(nativeStyle);
    QFont font;
    if(font.fromString(settings.value("Portable/font").toString())) app.setFont(font);
}
#endif
