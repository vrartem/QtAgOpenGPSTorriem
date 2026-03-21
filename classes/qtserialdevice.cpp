#include "qtserialdevice.h"
#include <QDebug>

QtSerialDevice::QtSerialDevice() : DeviceInterface() {}

QtSerialDevice::~QtSerialDevice() = default;

bool QtSerialDevice::connect(const QString& deviceIdentifier, const QVariantMap& parameters) {
    m_serialPort.setPortName(deviceIdentifier);
    m_serialPort.setBaudRate(parameters.value("baudRate", 115200).toInt());
    m_serialPort.setFlowControl(QSerialPort::NoFlowControl);
    m_serialPort.setDataBits(QSerialPort::Data8);
    m_serialPort.setParity(QSerialPort::NoParity);
    m_serialPort.setStopBits(QSerialPort::OneStop);

    connect(&m_serialPort, &QSerialPort::readyRead, this, [this]() {
        emit readyRead(m_serialPort.readAll());
    });

    connect(&m_serialPort, QOverload<QSerialPort::SerialPortError>::of(&QSerialPort::errorOccurred),
            this, [this](QSerialPort::SerialPortError error) {
        if (error != QSerialPort::NoError) {
            emit errorOccurred(m_serialPort.errorString());
        }
    });

    if (!m_serialPort.open(QIODevice::ReadWrite)) {
        emit errorOccurred(m_serialPort.errorString());
        return false;
    }

    emit connectionStateChanged(true);
    return true;
}

void QtSerialDevice::disconnect() {
    if (m_serialPort.isOpen()) {
        m_serialPort.close();
    }
    emit connectionStateChanged(false);
}

bool QtSerialDevice::isConnected() const {
    return m_serialPort.isOpen();
}

void QtSerialDevice::send(const QByteArray& data) {
    if (m_serialPort.isOpen()) {
        qint64 bytesWritten = m_serialPort.write(data);
        if (bytesWritten == -1) {
            qDebug() << "Failed to write data to port:" << m_serialPort.errorString();
        } else {
            qDebug() << "Written" << bytesWritten << "bytes to port";
        }
    } else {
        qDebug() << "Port is not open, cannot write data";
    }
}

QByteArray QtSerialDevice::receive() {
    return m_serialPort.readAll();
}
