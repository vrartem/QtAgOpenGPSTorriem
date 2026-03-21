#ifndef DEVICEMANAGER_H
#define DEVICEMANAGER_H

#include <QObject>
#include <QQmlEngine>
#include <QMutex>
#include <QMap>
#include <QSerialPortInfo>
#include "deviceinterface.h"
#include "qtserialdevice.h"

class DeviceManager : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantList availablePorts READ availablePorts NOTIFY availablePortsChanged)
    Q_PROPERTY(QStringList connectedDeviceTypes READ connectedDeviceTypes NOTIFY connectedDeviceTypesChanged)

public:
    static DeviceManager* instance();
    static DeviceManager* create(QQmlEngine* qmlEngine, QJSEngine* jsEngine);

    Q_INVOKABLE bool connectDevice(const QString& deviceType, const QString& portName, int baudRate = 115200);
    Q_INVOKABLE void disconnectDevice(const QString& deviceType);
    Q_INVOKABLE void disconnectAll();
    Q_INVOKABLE bool isConnected(const QString& deviceType) const;
    Q_INVOKABLE QString getPortName(const QString& deviceType) const;
    Q_INVOKABLE int getBaudRate(const QString& deviceType) const;

    Q_INVOKABLE void sendToDevice(const QString& deviceType, const QByteArray& data);
    Q_INVOKABLE QVariantList availablePorts();
    Q_INVOKABLE QStringList scanAvailablePorts();
    Q_INVOKABLE bool isPortAvailable(const QString& portName);

    QStringList connectedDeviceTypes() const;

signals:
    void deviceConnected(const QString& deviceType, const QString& portName);
    void deviceDisconnected(const QString& deviceType);
    void deviceError(const QString& deviceType, const QString& error);
    void deviceDataReceived(const QString& deviceType, const QByteArray& data);
    void availablePortsChanged();
    void connectedDeviceTypesChanged();

private:
    explicit DeviceManager(QObject* parent = nullptr);
    ~DeviceManager() override;
    DeviceManager(const DeviceManager&) = delete;
    DeviceManager& operator=(const DeviceManager&) = delete;

    static DeviceManager* s_instance;
    static QMutex s_mutex;
    static bool s_cpp_created;

    QMap<QString, DeviceInterface*> m_devices;
    QMap<QString, QString> m_devicePorts;
    QMap<QString, int> m_deviceBaudRates;
};

#endif // DEVICEMANAGER_H
