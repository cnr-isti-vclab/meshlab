/****************************************************************************
* MeshLab                                                           o o     *
* A versatile mesh processing toolbox                             o     o   *
*                                                                _   O  _   *
* Copyright(C) 2005                                                \/)\/    *
* Visual Computing Lab                                            /\/|      *
* ISTI - Italian National Research Council                           |      *
*                                                                    \      *
* All rights reserved.                                                      *
*                                                                           *
* This program is free software; you can redistribute it and/or modify      *
* it under the terms of the GNU General Public License as published by      *
* the Free Software Foundation; either version 2 of the License, or         *
* (at your option) any later version.                                       *
*                                                                           *
* This program is distributed in the hope that it will be useful,           *
* but WITHOUT ANY WARRANTY; without even the implied warranty of            *
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the             *
* GNU General Public License (http://www.gnu.org/licenses/gpl.txt)          *
* for more details.                                                         *
*                                                                           *
****************************************************************************/
#include <common/mlapplication.h>
#include <common/GLExtensionsManager.h>
#include <QMessageBox>
#include "mainwindow.h"
#include <QGLFormat>
#include <QString>
#include <clocale>
#include <QSettings>
#include "layerDialog.h"
#include "stable_layers_smoke.h"
#include "native_controls_smoke.h"
#include "portable_settings.h"

#ifdef _WIN32
#include <windows.h>
#include <tchar.h>
#endif //_WIN32

void handleCriticalError(const MLException& exc);

int main(int argc, char *argv[])
{
	//first thing: if help or version params, then print and close.
	//nothing else needs to be done
	if (argc > 1){
		const QString helpOpt1 = "-h";
		const QString helpOpt2 = "--help";
		const QString versOpt1 = "-v";
		const QString versOpt2 = "--version";
		if(helpOpt1==argv[1] || helpOpt2==argv[1]) {
			std::cout << "Usage:\n"
				  << "  meshlab [<camera_view>] [<meshes>] [<projects>]\n"
				  << "See https://www.meshlab.net for a longer documentation.\n";
			return 0;
		}
		if (versOpt1==argv[1] || versOpt2==argv[1]){
			std::cout << "MeshLab " << meshlab::meshlabCompleteVersion() << "\n";
			return 0;
		}
	}

	MeshLabApplication app(argc, argv);
	std::setlocale(LC_ALL, "C");
	QLocale::setDefault(QLocale::C);
	QCoreApplication::setOrganizationName(MeshLabApplication::organization());
    const bool portable=configurePortableSettings(app);
#if QT_VERSION >= 0x050100
	// Enable support for highres images (added in Qt 5.1, but off by default)
	QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

	QString tmp = MeshLabApplication::appArchitecturalName(MeshLabApplication::HW_ARCHITECTURE(QSysInfo::WordSize));
	QCoreApplication::setApplicationName(MeshLabApplication::appArchitecturalName(MeshLabApplication::HW_ARCHITECTURE(QSysInfo::WordSize)));
	// Keep this build's layout and preferences separate from the installed app.
	const QString originalProfile = QCoreApplication::applicationName();
	QSettings originalSettings(QSettings::NativeFormat, QSettings::UserScope,
		MeshLabApplication::organization(), originalProfile);
	QSettings previousSettings(QSettings::NativeFormat, QSettings::UserScope,
		MeshLabApplication::organization(), originalProfile + "-StableLayers");
	QCoreApplication::setApplicationName(originalProfile + "-StableLayers-v2");
	if (!qEnvironmentVariable("MESHLAB_STABLE_SELF_TEST").isEmpty() || !qEnvironmentVariable("MESHLAB_NATIVE_SELF_TEST").isEmpty())
		QCoreApplication::setApplicationName(originalProfile + "-StableLayers-v2-Test");
    if(argc==3 && QString::fromLocal8Bit(argv[1])=="--export-portable-settings")
        return exportPortableSettings(app,originalProfile+"-StableLayers-v2",QString::fromLocal8Bit(argv[2]))?0:2;
	QSettings customSettings;
    if(portable) customSettings.setFallbacksEnabled(false);
	if (!customSettings.contains("StableLayers/initialized")) {
        if(portable) {
            QSettings defaults(QCoreApplication::applicationDirPath()+"/Settings/defaults.ini",QSettings::IniFormat);
            for(const QString& key:defaults.allKeys()) customSettings.setValue(key,defaults.value(key));
        } else {
		QSettings& initialSettings = qEnvironmentVariable("MESHLAB_STABLE_SELF_TEST").isEmpty()
			&& previousSettings.contains("StableLayers/initialized") ? previousSettings : originalSettings;
		for (const QString& key : initialSettings.allKeys()) {
			if (key != "ToDeletePlugins")
				customSettings.setValue(key, initialSettings.value(key));
		}
        }
		customSettings.setValue("StableLayers/initialized", true);
	}

    if(portable) {
        customSettings.sync();
        if(customSettings.status()!=QSettings::NoError) {
            QMessageBox::critical(nullptr,"Portable settings","Please copy this entire folder to a writable location, such as Desktop or Documents.");
            return 2;
        }
        applyPortableAppearance(app,customSettings);
    }

	QGLFormat fmt = QGLFormat::defaultFormat();
	fmt.setAlphaBufferSize(8);
	QGLFormat::setDefaultFormat(fmt);

	GLExtensionsManager::init();
	std::unique_ptr<MainWindow> window;
	try {
		window = std::unique_ptr<MainWindow>(new MainWindow());
	}
	catch (const MLException& exc) {
		handleCriticalError(exc);
		return -1;
	}
	QObject::connect(window.get(), &QWidget::windowTitleChanged, window.get(), [win = window.get()](const QString& title) {
		QString base = title;
		base.remove(" - Stable Layers v2");
		base.remove(" - Stable Layers");
		const QString revised = base + " - Stable Layers v2";
		if (title != revised)
			win->setWindowTitle(revised);
	});
	window->setWindowTitle(window->windowTitle() + " - Stable Layers v2");
	window->setStyleSheet(window->styleSheet() +
		"QMainWindow::separator { background: #c9cdd2; width: 8px; height: 8px; }"
		"QMainWindow::separator:hover { background: #a6c7e7; }");

	// The Meshlab window dimensions. The default is to start maximized.
	int width = window->mwsettings.startupWindowWidth;
	int height = window->mwsettings.startupWindowHeight;
	if (customSettings.contains("StableLayers/windowGeometry")) {
		window->restoreGeometry(customSettings.value("StableLayers/windowGeometry").toByteArray());
		window->show();
	} else if (width > 0 && height > 0) {
		window->resize(width, height);
		window->show();
	} else {
		window->showMaximized();
	}
	
	// This event filter is installed to intercept the open events sent directly by the Operative System.
	FileOpenEater *filterObj=new FileOpenEater(window.get());
	app.installEventFilter(filterObj);
	app.processEvents();

	// Can load multiple meshes and projects, and also a camera view
	if(argc>1) {
		std::vector<QString> cameraViews;
		for (int i = 1; i < argc; ++i) {
			QString arg = QString::fromLocal8Bit(argv[i]);
			if(arg.endsWith("mlp",Qt::CaseInsensitive) || arg.endsWith("mlb",Qt::CaseInsensitive) || arg.endsWith("aln",Qt::CaseInsensitive) || arg.endsWith("out",Qt::CaseInsensitive) || arg.endsWith("nvm",Qt::CaseInsensitive))
				window->openProject(arg);
			else if(arg.endsWith("xml",Qt::CaseInsensitive))
				cameraViews.push_back(arg);
			else
				window->importMeshWithLayerManagement(arg);
		}

		// Load the view after everything else
		if (!cameraViews.empty()) {
			if (cameraViews.size() > 1)
				printf("Multiple views specified. Loading the last one.\n");
			window->readViewFromFile(cameraViews.back());
		}
	}
	window->restoreState(customSettings.value("StableLayers/windowState").toByteArray());
    if (window->meshDoc()->meshNumber() > 0)
        QMetaObject::invokeMethod(window.get(), "showLayerDlg", Qt::DirectConnection, Q_ARG(bool, true));
	if (LayerDialog* layers = window->findChild<LayerDialog*>())
		layers->restoreListPosition();
	QObject::connect(&app, &QCoreApplication::aboutToQuit, window.get(), [&window]() {
		if (LayerDialog* layers = window->findChild<LayerDialog*>())
			layers->savePanelPreferences();
		QSettings settings;
		settings.setValue("StableLayers/windowGeometry", window->saveGeometry());
		settings.setValue("StableLayers/windowState", window->saveState());
	});
	//else 	if(filterObj->noEvent) window.open();
	runStableLayersSmoke(window.get());
    runNativeControlsSmoke(window.get());
	return app.exec();
}

void handleCriticalError(const MLException& exc){

	QString message = "MeshLab was not able to start.\n";
	if (QString::fromStdString(exc.what()).contains("GLEW initialization failed")){
		message.append("Please check your Graphics drivers.\n");
	}
	message.append("\nError: " + QString::fromStdString(exc.what()));

	QMessageBox messageBox(
				QMessageBox::Critical,
				"Critical Error",
				message);
	messageBox.addButton(QMessageBox::Ok);

#ifdef _WIN32
	bool openGLProblem = QString::fromStdString(exc.what()).contains("GLEW initialization failed");
	QCheckBox *cb = nullptr;
	if (openGLProblem) {
		cb = new QCheckBox("Use CPU OpenGL and restart MeshLab");
		messageBox.setCheckBox(cb);
	}
#endif //_WIN32

	messageBox.exec();

#ifdef _WIN32
	if (openGLProblem && cb->isChecked()) {
		QMessageBox::StandardButton reply;
		reply = QMessageBox::question(
					nullptr, "Are you really sure?",
					"By accepting, you are disabling hardware acceleration for MeshLab.\n\n"
					"Before proceeding, you should check the default graphic card you are "
					"using (if a dedicated graphic card is available, be sure you are using "
					"it instead of the integrated one) and if the drivers could be updated. "
					"If none of there options are available, you can proceed disabling "
					"hardware acceleration for MeshLab.\n\n"
					"You can undo this operation by renaming the file 'opengl32.dll' to "
					"'opengl32sw.dll' inside the MeshLab folder.",
					QMessageBox::No|QMessageBox::Yes, QMessageBox::No);
		if (reply == QMessageBox::Yes) {
			//start a new process "UseCPUOpenGL.exe" to copy opengl32.dll
			SHELLEXECUTEINFO sei;

			ZeroMemory(&sei, sizeof(SHELLEXECUTEINFO));

			sei.cbSize = sizeof(SHELLEXECUTEINFO);
			sei.lpVerb = _T("runas");
			sei.lpFile = _T("UseCPUOpenGL.exe"); //obviously not the actual file name
			//but it can be substituted and will work just fine in windows 7
			sei.lpParameters = _T("1");

			ShellExecuteEx(&sei);
		}
	}
#endif //_WIN32
}
