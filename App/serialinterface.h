#ifndef SERIALINTERFACE_H
#define SERIALINTERFACE_H

#include <QObject>
#include <QSerialPort>

class SerialInterface : public QObject {
  Q_OBJECT

  Q_PROPERTY(QString port READ port WRITE setPort NOTIFY portChanged)
  Q_PROPERTY(int baud READ baud WRITE setBaud NOTIFY baudChanged)
  Q_PROPERTY(bool isConnected READ isConnected NOTIFY isConnectedChanged)

public:
  explicit SerialInterface(QObject *parent = nullptr);

  Q_INVOKABLE QStringList portNames();
  Q_INVOKABLE QStringList standardBaudRates();
  Q_INVOKABLE void open();
  Q_INVOKABLE void close();

  QString port() const;
  int baud() const;
  bool isConnected() const;

signals:
  void connected();
  void disconnected();
  void dataReceived(const QByteArray &data);
  void portChanged(QString port);
  void baudChanged(int baud);
  void isConnectedChanged(bool isConnected);
  void displayDialog(const QString &title, const QString &details);

public slots:
  void sendData(const QByteArray &data);
  void setPort(QString port);
  void setBaud(int baud);

protected slots:
  void handleReadyRead();
  void handleError(QSerialPort::SerialPortError error);

private:
  QSerialPort m_serial;
  QString m_port;
};

#endif // SERIALINTERFACE_H
