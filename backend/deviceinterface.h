#ifndef DEVICEINTERFACE_H
#define DEVICEINTERFACE_H

#include <QObject>
#include <QSerialPort>

class DeviceInterface : public QObject {
    Q_OBJECT
public:
    explicit DeviceInterface(QObject *parent = nullptr) : QObject(parent) {}
    virtual ~DeviceInterface() = default;
    virtual bool connect(const QString& deviceIdentifier, const QVariantMap& parameters = {}) = 0;
    virtual void disconnect() = 0;
    virtual bool isConnected() const = 0;
    virtual void send(const QByteArray& data) = 0;
    virtual QByteArray receive() = 0;

signals:
    void readyRead(const QByteArray& data);
    void errorOccurred(const QString& errorMessage);
    void connectionStateChanged(bool isConnected);
};

#endif // DEVICEINTERFACE_H
