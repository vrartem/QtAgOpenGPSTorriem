#include "devicemanager.h"
#include <QDebug>

DeviceManager* DeviceManager::s_instance = nullptr;
QMutex DeviceManager::s_mutex;
bool DeviceManager::s_cpp_created = false;

DeviceManager::DeviceManager(QObject* parent)
    : QObject(parent) {
    qDebug() << "DeviceManager created";
}

DeviceManager::~DeviceManager() {
    disconnectAll();
    qDebug() << "DeviceManager destroyed";
}

DeviceManager* DeviceManager::instance() {
    QMutexLocker locker(&s_mutex);
    if (!s_instance) {
        s_instance = new DeviceManager();
        s_cpp_created = true;
    }
    return s_instance;
}

DeviceManager* DeviceManager::create(QQmlEngine* qmlEngine, QJSEngine* jsEngine) {
    Q_UNUSED(qmlEngine)
    Q_UNUSED(jsEngine)
    return instance();
}

bool DeviceManager::connectDevice(const QString& deviceType, const QString& portName, int baudRate) {
    if (m_devices.contains(deviceType)) {
        disconnectDevice(deviceType);
    }

    QtSerialDevice* device = new QtSerialDevice();
    QVariantMap params;
    params["baudRate"] = baudRate;

    connect(device, &DeviceInterface::readyRead, this, [this, deviceType](const QByteArray& data) {
        emit deviceDataReceived(deviceType, data);
    });

    connect(device, &DeviceInterface::errorOccurred, this, [this, deviceType](const QString& error) {
        emit deviceError(deviceType, error);
    });

    connect(device, &DeviceInterface::connectionStateChanged, this, [this, deviceType](bool connected) {
        if (connected) {
            emit deviceConnected(deviceType, m_devicePorts.value(deviceType));
        } else {
            emit deviceDisconnected(deviceType);
        }
    });

    if (device->connect(portName, params)) {
        m_devices[deviceType] = device;
        m_devicePorts[deviceType] = portName;
        m_deviceBaudRates[deviceType] = baudRate;
        emit connectedDeviceTypesChanged();
        return true;
    }

    delete device;
    return false;
}

void DeviceManager::disconnectDevice(const QString& deviceType) {
    if (m_devices.contains(deviceType)) {
        DeviceInterface* device = m_devices.take(deviceType);
        device->disconnect();
        delete device;
        m_devicePorts.remove(deviceType);
        m_deviceBaudRates.remove(deviceType);
        emit deviceDisconnected(deviceType);
        emit connectedDeviceTypesChanged();
    }
}

void DeviceManager::disconnectAll() {
    QStringList types = m_devices.keys();
    for (const QString& type : types) {
        disconnectDevice(type);
    }
}

bool DeviceManager::isConnected(const QString& deviceType) const {
    if (m_devices.contains(deviceType)) {
        return m_devices.value(deviceType)->isConnected();
    }
    return false;
}

QString DeviceManager::getPortName(const QString& deviceType) const {
    return m_devicePorts.value(deviceType);
}

int DeviceManager::getBaudRate(const QString& deviceType) const {
    return m_deviceBaudRates.value(deviceType, 115200);
}

void DeviceManager::sendToDevice(const QString& deviceType, const QByteArray& data) {
    if (m_devices.contains(deviceType)) {
        m_devices.value(deviceType)->send(data);
    }
}

QVariantList DeviceManager::availablePorts() {
    QVariantList ports;
    const auto serialPorts = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& portInfo : serialPorts) {
        QVariantMap port;
        port["portName"] = portInfo.portName();
        port["description"] = portInfo.description();
        port["manufacturer"] = portInfo.manufacturer();
        port["serialNumber"] = portInfo.serialNumber();
        ports.append(port);
    }
    return ports;
}

QStringList DeviceManager::scanAvailablePorts() {
    QStringList portNames;
    const auto serialPorts = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& portInfo : serialPorts) {
        portNames << portInfo.portName();
    }
    return portNames;
}

bool DeviceManager::isPortAvailable(const QString& portName) {
    const auto serialPorts = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& portInfo : serialPorts) {
        if (portInfo.portName() == portName) {
            return true;
        }
    }
    return false;
}

QStringList DeviceManager::connectedDeviceTypes() const {
    return m_devices.keys();
}
