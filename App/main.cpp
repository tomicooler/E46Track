#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>

#ifndef Q_OS_ANDROID
#include "serialinterface.h"
#endif
#include "bluetoothinterface.h"
#include "tcpinterface.h"

#include "arcpedalitem.h"
#include "dashboarditem.h"
#include "facade.h"
#include "model.h"
#include "replaymodel.h"
#include "telemetrychartitem.h"
#include "telemetryhistory.h"

int main(int argc, char *argv[]) {
  QGuiApplication app(argc, argv);
  app.setWindowIcon(QIcon(":/icons/appicon.png"));

#ifndef Q_OS_ANDROID
  qmlRegisterType<SerialInterface>("com.tomicooler.e46track", 1, 0,
                                   "SerialInterface");
#endif
  qmlRegisterType<BluetoothInterface>("com.tomicooler.e46track", 1, 0,
                                      "BluetoothInterface");
  qmlRegisterType<TCPInterface>("com.tomicooler.e46track", 1, 0,
                                "TCPInterface");

  qmlRegisterType<Facade>("com.tomicooler.e46track", 1, 0, "Facade");
  qmlRegisterType<Model>("com.tomicooler.e46track", 1, 0, "Model");
  qmlRegisterType<DataLogger>("com.tomicooler.e46track", 1, 0, "DataLogger");
  qmlRegisterType<ReplayModel>("com.tomicooler.e46track", 1, 0, "ReplayModel");
  qmlRegisterType<TelemetryHistory>("com.tomicooler.e46track", 1, 0,
                                    "TelemetryHistory");
  qmlRegisterType<TelemetryChartItem>("com.tomicooler.e46track", 1, 0,
                                      "TelemetryChart");
  qmlRegisterType<ArcPedalItem>("com.tomicooler.e46track", 1, 0, "ArcPedal");
  qmlRegisterType<DashboardItem>("com.tomicooler.e46track", 1, 0, "Dashboard");

  app.setOrganizationName("E46Track");
  app.setOrganizationDomain("com.tomicooler.bmw");
  app.setApplicationName("E46Track");
  app.setApplicationDisplayName(QStringLiteral("E46Track"));
  app.setDesktopFileName(QStringLiteral("E46Track"));

  QQmlApplicationEngine engine;
  const QUrl url(QStringLiteral("qrc:/main.qml"));
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreated, &app,
      [url](QObject *obj, const QUrl &objUrl) {
        if (!obj && url == objUrl)
          QCoreApplication::exit(-1);
      },
      Qt::QueuedConnection);
  engine.load(url);

  return app.exec();
}
