#ifndef QTSERIALDEVICE_H
#define QTSERIALDEVICE_H

#include "deviceinterface.h"
#include <QSerialPort>

class QtSerialDevice : public DeviceInterface {
    Q_OBJECT
private:
    QSerialPort m_serialPort;

private slots:
    void onReadyRead();
    void onErrorOccurred(QSerialPort::SerialPortError error);

public:
    explicit QtSerialDevice();
    ~QtSerialDevice() override;

    bool connect(const QString& deviceIdentifier, const QVariantMap& parameters = {}) override;
    void disconnect() override;
    bool isConnected() const override;
    void send(const QByteArray &data) override;
    QByteArray receive() override;
};

#endif // QTSERIALDEVICE_H
