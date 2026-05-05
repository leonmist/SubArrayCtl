#include "serialworkerimpl.h"

#include <QSerialPort>
#include <QtNetwork/QUdpSocket>
#include <QtNetwork/QHostAddress>

SerialWorkerImpl::SerialWorkerImpl(QObject *parent)
    : QObject(parent)
    , m_serial(new QSerialPort(this))
    , m_udp(new QUdpSocket(this))
    , m_baudRate(115200)
{
    connect(m_serial, &QSerialPort::readyRead, this, &SerialWorkerImpl::onReadyRead);
}

void SerialWorkerImpl::configure(const QString &portName, int baudRate)
{
    m_portName = portName;
    m_baudRate = baudRate;
    ensurePortOpen();
}

void SerialWorkerImpl::sendPayload(const QByteArray &payload)
{
    // Always mirror the payload to UDP (127.0.0.1:12345) as requested.
    constexpr quint16 kUdpPort = 12345;
    const QHostAddress kUdpHost(QStringLiteral("127.0.0.1"));
    const qint64 udpWritten = m_udp->writeDatagram(payload, kUdpHost, kUdpPort);
    const bool udpOk = (udpWritten == payload.size());
    const QString udpMsg = udpOk
        ? QStringLiteral("UDP ok (%1 bytes to %2:%3)").arg(udpWritten).arg(kUdpHost.toString()).arg(kUdpPort)
        : QStringLiteral("UDP fail (%1/%2 bytes): %3").arg(udpWritten).arg(payload.size()).arg(m_udp->errorString());

    if (m_portName.isEmpty()) {
        emit sendFinished(false, QStringLiteral("Port name is empty; %1").arg(udpMsg));
        return;
    }

    if (!ensurePortOpen()) {
        emit sendFinished(false, QStringLiteral("Open %1 failed: %2; %3")
                                  .arg(m_portName, m_serial->errorString(), udpMsg));
        return;
    }

    const qint64 written = m_serial->write(payload);
    if (written < 0) {
        emit sendFinished(false, QStringLiteral("Write failed: %1; %2").arg(m_serial->errorString(), udpMsg));
        return;
    }

    // Do not wait after sending. RX runs continuously via readyRead.
    const bool ok = udpOk;
    emit sendFinished(ok, QStringLiteral("Serial queued %1/%2 bytes to %3; %4")
                              .arg(written)
                              .arg(payload.size())
                              .arg(m_portName, udpMsg));
}

bool SerialWorkerImpl::ensurePortOpen()
{
    if (m_portName.isEmpty())
        return false;

    if (m_serial->isOpen()) {
        if (m_serial->portName() == m_portName && m_serial->baudRate() == m_baudRate)
            return true;
        m_serial->close();
    }

    m_serial->setPortName(m_portName);
    m_serial->setBaudRate(m_baudRate);
    m_serial->setDataBits(QSerialPort::Data8);
    m_serial->setParity(QSerialPort::NoParity);
    m_serial->setStopBits(QSerialPort::OneStop);
    m_serial->setFlowControl(QSerialPort::NoFlowControl);

    const bool ok = m_serial->open(QIODevice::ReadWrite);
    if (ok)
        m_rxBuffer.clear();
    return ok;
}

bool SerialWorkerImpl::tryParseOneFrame(const QByteArray &buf, int startIdx, int *outFrameLen)
{
    if (startIdx < 0 || startIdx >= buf.size())
        return false;
    if (static_cast<quint8>(buf[startIdx]) != 0xAA)
        return false;
    if (startIdx + 3 >= buf.size())
        return false;
    const quint8 len = static_cast<quint8>(buf[startIdx + 1]) & 0x7F;
    const int total = 1 + 1 + len + 1; // AA + LEN + (FUNC+DATA+CHK) + A5
    if (total < 5)
        return false;
    if (startIdx + total > buf.size())
        return false;
    if (static_cast<quint8>(buf[startIdx + total - 1]) != 0xA5)
        return false;
    if (outFrameLen)
        *outFrameLen = total;
    return true;
}

bool SerialWorkerImpl::validateFrame(const QByteArray &frame, quint8 *outFunc, QByteArray *outData)
{
    if (frame.size() < 5)
        return false;
    if (static_cast<quint8>(frame[0]) != 0xAA || static_cast<quint8>(frame.back()) != 0xA5)
        return false;
    const quint8 len = static_cast<quint8>(frame[1]) & 0x7F;
    if (frame.size() != 1 + 1 + len + 1)
        return false;
    const quint8 func = static_cast<quint8>(frame[2]) & 0x7F;
    const int dataLen = static_cast<int>(len) - 2; // func + data + chk
    if (dataLen < 0)
        return false;
    const quint8 chk = static_cast<quint8>(frame[frame.size() - 2]) & 0x7F;

    quint16 sum = 0;
    sum += (static_cast<quint8>(frame[1]) & 0x7F);
    sum += func;
    for (int i = 0; i < dataLen; ++i)
        sum += (static_cast<quint8>(frame[3 + i]) & 0x7F);
    const quint8 expected = static_cast<quint8>(-static_cast<qint16>(sum)) & 0x7F;
    if (chk != expected)
        return false;

    if (outFunc)
        *outFunc = func;
    if (outData) {
        outData->clear();
        outData->reserve(dataLen);
        for (int i = 0; i < dataLen; ++i)
            outData->append(static_cast<char>(static_cast<quint8>(frame[3 + i]) & 0x7F));
    }
    return true;
}

void SerialWorkerImpl::parseFramesFromBuffer()
{
    // Extract AA ... A5 frames, validate, and handle 08H.
    int idx = 0;
    while (idx < m_rxBuffer.size()) {
        const int aa = m_rxBuffer.indexOf(char(0xAA), idx);
        if (aa < 0) {
            m_rxBuffer.clear();
            return;
        }
        int frameLen = 0;
        if (!tryParseOneFrame(m_rxBuffer, aa, &frameLen)) {
            // Need more data.
            if (aa > 0)
                m_rxBuffer.remove(0, aa);
            return;
        }
        const QByteArray frame = m_rxBuffer.mid(aa, frameLen);
        m_rxBuffer.remove(0, aa + frameLen);
        idx = 0;

        quint8 func = 0;
        QByteArray data;
        if (!validateFrame(frame, &func, &data))
            continue;

        if (func == 0x08) {
            // 08H status: 3 bytes (bit7 always 0)
            if (data.size() >= 3) {
                const quint8 b0 = static_cast<quint8>(data[0]) & 0x7F; // D15 D14 in bits1..0
                const quint8 b1 = static_cast<quint8>(data[1]) & 0x7F; // D13..D7 in bits6..0
                const quint8 b2 = static_cast<quint8>(data[2]) & 0x7F; // D6..D0 in bits6..0
                const quint16 mask = static_cast<quint16>(b2)
                    | (static_cast<quint16>(b1) << 7)
                    | (static_cast<quint16>(b0 & 0x03) << 14);
                emit selfTestStatusReceived(mask);
            }
        }
    }
}

void SerialWorkerImpl::onReadyRead()
{
    const QByteArray chunk = m_serial->readAll();
    if (chunk.isEmpty())
        return;
    m_rxBuffer.append(chunk);
    parseFramesFromBuffer();
}

