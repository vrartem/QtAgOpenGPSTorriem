#include "devicemanager.h"
#include <QDebug>
#include <QCoreApplication>

const QString DeviceManager::PORT_GPS = "Gnss";
const QString DeviceManager::PORT_IMU = "IMU";
const QString DeviceManager::PORT_AUTOSTEER = "AutoSteer";
const QString DeviceManager::PORT_GPS2 = "GPS2";
const QString DeviceManager::PORT_MACHINE = "Machine";
const QString DeviceManager::PORT_RADIO = "Radio";
const QString DeviceManager::PORT_RTCM = "RTCM";
const QString DeviceManager::PORT_TOOL = "Tool";

DeviceManager* DeviceManager::s_instance = nullptr;
QMutex DeviceManager::s_mutex;
bool DeviceManager::s_cpp_created = false;

DeviceManager::DeviceManager(QObject* parent)
    : QObject(parent)
    , m_connectionTimer(nullptr)
    , m_isRunning(false)
    , m_bluetoothScanner(nullptr)
    , m_bluetoothDiscoveryActive(false) {
    qDebug() << "DeviceManager created";

    m_bluetoothScanner = new BluetoothScanner(this);
    connect(m_bluetoothScanner, &BluetoothScanner::deviceDiscovered,
            this, &DeviceManager::onBluetoothDeviceDiscovered);
    connect(m_bluetoothScanner, &BluetoothScanner::discoveryFinished,
            this, &DeviceManager::onBluetoothDiscoveryFinished);
    connect(m_bluetoothScanner, &BluetoothScanner::discoveryError,
            this, &DeviceManager::onBluetoothDiscoveryError);
}

DeviceManager::~DeviceManager() {
    stopWorker();
    stopBluetoothDiscovery();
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

QStringList DeviceManager::allPortTypes() {
    return {PORT_GPS, PORT_IMU, PORT_AUTOSTEER, PORT_GPS2, PORT_MACHINE, PORT_RADIO, PORT_RTCM, PORT_TOOL};
}

bool DeviceManager::connectDevice(const QString& deviceType, const QString& portName, int baudRate) {
    if (m_devices.contains(deviceType)) {
        disconnectDevice(deviceType);
    }

    DeviceInterface* device = DeviceFactory::createDevice(portName);
    if (!device) {
        qWarning() << "DeviceManager: Failed to create device for" << portName;
        return false;
    }

    QVariantMap params;
    params["baudRate"] = baudRate;

    connect(device, &DeviceInterface::readyRead, this, [this, deviceType](const QByteArray& data) {
        onDeviceReadyRead(deviceType, data);
    });

    connect(device, &DeviceInterface::errorOccurred, this, [this, deviceType](const QString& error) {
        onDeviceError(deviceType, error);
    });

    connect(device, &DeviceInterface::connectionStateChanged, this, [this, deviceType](bool connected) {
        onDeviceConnectionStateChanged(deviceType, connected);
    });

    if (device->connect(portName, params)) {
        m_devices[deviceType] = device;
        m_devicePorts[deviceType] = portName;
        m_deviceBaudRates[deviceType] = baudRate;
        m_deviceBuffers[deviceType] = QByteArray();
        m_deviceConnected[deviceType] = true;
        emit connectedDeviceTypesChanged();
        emit deviceConnected(deviceType, portName);
        emitSpecificConnectionSignal(deviceType, true);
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
        m_deviceBuffers.remove(deviceType);
        m_deviceConnected[deviceType] = false;
        emit deviceDisconnected(deviceType);
        emitSpecificConnectionSignal(deviceType, false);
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
    return DeviceFactory::availablePorts();
}

QStringList DeviceManager::scanAvailablePorts() {
    QStringList portNames;
    const QVariantList ports = DeviceFactory::availablePorts();
    for (const QVariant& portVariant : ports) {
        const QVariantMap port = portVariant.toMap();
        const QString portName = port.value("portName").toString();
        if (!portName.isEmpty()) {
            portNames << portName;
        }
    }
    return portNames;
}

bool DeviceManager::isPortAvailable(const QString& portName) {
    const QVariantList ports = DeviceFactory::availablePorts();
    for (const QVariant& portVariant : ports) {
        const QVariantMap port = portVariant.toMap();
        if (port.value("portName").toString() == portName) {
            return true;
        }
    }
    return false;
}

QStringList DeviceManager::connectedDeviceTypes() const {
    return m_devices.keys();
}

void DeviceManager::startWorker() {
    qDebug() << "DeviceManager::startWorker";
    if (m_isRunning) return;
    m_isRunning = true;
    m_connectionTimer = new QTimer(this);
    m_connectionTimer->setSingleShot(false);
    m_connectionTimer->setInterval(5000);
    connect(m_connectionTimer, &QTimer::timeout, this, &DeviceManager::checkConnections);
    m_connectionTimer->start();
    emit workerStarted();
}

void DeviceManager::stopWorker() {
    qDebug() << "DeviceManager::stopWorker";
    if (!m_isRunning) return;
    m_isRunning = false;
    if (m_connectionTimer) {
        m_connectionTimer->stop();
        delete m_connectionTimer;
        m_connectionTimer = nullptr;
    }
    emit workerStopped();
}

void DeviceManager::configureDevice(const QString& deviceType, const QString& portName, int baudRate) {
    if (m_deviceConnected.value(deviceType, false)) {
        disconnectDevice(deviceType);
    }
    connectDevice(deviceType, portName, baudRate);
}

void DeviceManager::openDeviceAsync(const QString& deviceType, const QString& portName, int baudRate) {
    bool success = connectDevice(deviceType, portName, baudRate);
    QString errorMessage = success ? "" : "Failed to open device";
    emit portOpenResult(deviceType, success, errorMessage);
}

void DeviceManager::scanAvailablePortsAsync() {
    emit availablePortsResult(scanAvailablePorts());
}

void DeviceManager::checkConnectionStatusAsync(const QString& deviceType) {
    emit connectionStatusResult(deviceType, isConnected(deviceType));
}

QStringList DeviceManager::getActivePortTypes() {
    QStringList activeTypes;
    for (auto it = m_deviceConnected.begin(); it != m_deviceConnected.end(); ++it) {
        if (it.value()) {
            activeTypes << it.key();
        }
    }
    return activeTypes;
}

QString DeviceManager::getErrorString(QSerialPort::SerialPortError error) {
    switch (error) {
        case QSerialPort::DeviceNotFoundError: return "Device not found";
        case QSerialPort::PermissionError: return "Permission denied";
        case QSerialPort::OpenError: return "Unable to open port";
        case QSerialPort::WriteError: return "Write error";
        case QSerialPort::ReadError: return "Read error";
        case QSerialPort::ResourceError: return "Resource error (device disconnected)";
        case QSerialPort::UnsupportedOperationError: return "Unsupported operation";
        case QSerialPort::TimeoutError: return "Timeout error";
        default: return "Unknown error";
    }
}

bool DeviceManager::isValidNMEASentence(const QString& sentence) {
    if (sentence.length() < 7) return false;
    if (!sentence.startsWith('$')) return false;
    if (!sentence.contains('*')) return false;

    int checksumIndex = sentence.lastIndexOf('*');
    if (checksumIndex == -1 || checksumIndex >= sentence.length() - 2) return false;

    QString datapart = sentence.mid(1, checksumIndex - 1);
    QString providedChecksum = sentence.mid(checksumIndex + 1, 2);
    QString calculatedChecksum = calculateNMEAChecksum(datapart);

    return (providedChecksum.toUpper() == calculatedChecksum.toUpper());
}

QString DeviceManager::calculateNMEAChecksum(const QString& sentence) {
    uint8_t checksum = 0;
    for (const QChar& ch : sentence) {
        checksum ^= ch.toLatin1();
    }
    return QString("%1").arg(checksum, 2, 16, QChar('0')).toUpper();
}

void DeviceManager::onDeviceReadyRead(const QString& deviceType, const QByteArray& data) {
    if (!m_deviceBuffers.contains(deviceType)) {
        m_deviceBuffers[deviceType] = QByteArray();
    }
    m_deviceBuffers[deviceType].append(data);

    QString portName = m_devicePorts.value(deviceType, deviceType);
    emit serialDataReceived(portName, data);

    processDeviceBuffer(deviceType);
}

void DeviceManager::onDeviceError(const QString& deviceType, const QString& error) {
    QString portName = m_devicePorts.value(deviceType, deviceType);
    emit deviceError(deviceType, error);
    emit serialError(portName, error);

    if (error.contains("disconnected") || error.contains("not found")) {
        disconnectDevice(deviceType);
    }
}

void DeviceManager::onDeviceConnectionStateChanged(const QString& deviceType, bool connected) {
    m_deviceConnected[deviceType] = connected;
    if (connected) {
        emit deviceConnected(deviceType, m_devicePorts.value(deviceType));
    } else {
        emit deviceDisconnected(deviceType);
    }
    emitSpecificConnectionSignal(deviceType, connected);
}

void DeviceManager::checkConnections() {
    for (auto it = m_devices.begin(); it != m_devices.end(); ++it) {
        const QString& deviceType = it.key();
        DeviceInterface* device = it.value();

        if (device && !device->isConnected() && m_deviceConnected.value(deviceType, false)) {
            m_deviceConnected[deviceType] = false;
            emit deviceDisconnected(deviceType);
            emitSpecificConnectionSignal(deviceType, false);
        }
    }
}

void DeviceManager::processDeviceBuffer(const QString& deviceType) {
    if (!m_deviceBuffers.contains(deviceType)) return;

    QByteArray& buffer = m_deviceBuffers[deviceType];
    QString portName = m_devicePorts.value(deviceType, deviceType);

    if (deviceType == PORT_GPS || deviceType == PORT_GPS2) {
        QStringList sentences = extractNMEASentences(buffer);
        for (const QString& sentence : std::as_const(sentences)) {
            if (isValidNMEASentence(sentence)) {
                emit gpsDataReceived(sentence);
                emit deviceDataReceived(deviceType, sentence.toUtf8());
            }
        }
    } else if (deviceType == PORT_RTCM) {
        if (buffer.size() >= 3) {
            emit rtcmDataReceived(buffer);
            emit deviceDataReceived(deviceType, buffer);
            buffer.clear();
        }
    } else {
        while (buffer.contains('\n')) {
            int index = buffer.indexOf('\n');
            QByteArray line = buffer.left(index);
            buffer.remove(0, index + 1);
            if (line.endsWith('\r')) {
                line.chop(1);
            }
            if (!line.isEmpty()) {
                emitSpecificDataSignal(deviceType, line);
                emit deviceDataReceived(deviceType, line);
            }
        }
    }
}

QStringList DeviceManager::extractNMEASentences(QByteArray& buffer) {
    QStringList sentences;
    while (buffer.contains('\n')) {
        int index = buffer.indexOf('\n');
        QByteArray line = buffer.left(index);
        buffer.remove(0, index + 1);
        if (line.endsWith('\r')) {
            line.chop(1);
        }
        QString sentence = QString::fromLatin1(line);
        if (!sentence.isEmpty()) {
            sentences << sentence;
        }
    }
    return sentences;
}

void DeviceManager::emitSpecificConnectionSignal(const QString& deviceType, bool connected) {
    if (deviceType == PORT_GPS) {
        emit gpsConnected(connected);
    } else if (deviceType == PORT_IMU) {
        emit imuConnected(connected);
    } else if (deviceType == PORT_AUTOSTEER) {
        emit autosteerConnected(connected);
    } else if (deviceType == PORT_GPS2) {
        emit gps2Connected(connected);
    } else if (deviceType == PORT_MACHINE) {
        emit machineConnected(connected);
    } else if (deviceType == PORT_RADIO) {
        emit radioConnected(connected);
    } else if (deviceType == PORT_RTCM) {
        emit rtcmConnected(connected);
    } else if (deviceType == PORT_TOOL) {
        emit toolConnected(connected);
    }
}

void DeviceManager::emitSpecificDataSignal(const QString& deviceType, const QByteArray& data) {
    if (deviceType == PORT_IMU) {
        emit imuDataReceived(data);
    } else if (deviceType == PORT_AUTOSTEER) {
        emit autosteerResponseReceived(data);
    } else if (deviceType == PORT_GPS2) {
        emit gps2DataReceived(QString::fromLatin1(data));
    } else if (deviceType == PORT_MACHINE) {
        emit machineDataReceived(data);
    } else if (deviceType == PORT_RADIO) {
        emit radioDataReceived(data);
    } else if (deviceType == PORT_TOOL) {
        emit toolDataReceived(data);
    }
}

void DeviceManager::startBluetoothDiscovery() {
    if (m_bluetoothScanner && !m_bluetoothDiscoveryActive) {
        qDebug() << "DeviceManager: Starting Bluetooth discovery";
        m_bluetoothDiscoveryActive = true;
        m_bluetoothDevices.clear();
        emit bluetoothDiscoveryStarted();
        m_bluetoothScanner->startDiscovery();
    }
}

void DeviceManager::stopBluetoothDiscovery() {
    if (m_bluetoothScanner && m_bluetoothDiscoveryActive) {
        qDebug() << "DeviceManager: Stopping Bluetooth discovery";
        m_bluetoothScanner->stopDiscovery();
        m_bluetoothDiscoveryActive = false;
        emit bluetoothDiscoveryStopped();
    }
}

QVariantList DeviceManager::getBluetoothDevices() {
    if (m_bluetoothScanner) {
        m_bluetoothDevices = m_bluetoothScanner->getDiscoveredDevices();
        emit bluetoothDevicesUpdated(m_bluetoothDevices);
        return m_bluetoothDevices;
    }
    return QVariantList();
}

bool DeviceManager::isBluetoothDiscoveryActive() const {
    return m_bluetoothDiscoveryActive;
}

QStringList DeviceManager::availableBaudRates() {
    return DeviceFactory::availableBaudRates();
}

void DeviceManager::onBluetoothDeviceDiscovered(const QVariantMap& device) {
    qDebug() << "DeviceManager: Bluetooth device discovered:" << device["deviceName"].toString();
}

void DeviceManager::onBluetoothDiscoveryFinished() {
    qDebug() << "DeviceManager: Bluetooth discovery finished";
    m_bluetoothDiscoveryActive = false;
    m_bluetoothDevices = m_bluetoothScanner->getDiscoveredDevices();
    emit bluetoothDevicesUpdated(m_bluetoothDevices);
    emit bluetoothDiscoveryFinished();
}

void DeviceManager::onBluetoothDiscoveryError(const QString& error) {
    qWarning() << "DeviceManager: Bluetooth discovery error:" << error;
    m_bluetoothDiscoveryActive = false;
    emit bluetoothDiscoveryError(error);
}
