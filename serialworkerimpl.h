#pragma once

#include <QObject>
#include <QByteArray>
#include <QString>

#include <QSerialPort>
#include <QtNetwork/QUdpSocket>
#include <QtNetwork/QHostAddress>

class SerialWorkerImpl : public QObject
{
    Q_OBJECT

public:
    explicit SerialWorkerImpl(QObject *parent = nullptr);

public slots:
    void configure(const QString &portName, int baudRate);
    void sendPayload(const QByteArray &payload);

signals:
    void sendFinished(bool ok, const QString &message);
    void selfTestStatusReceived(quint16 trOkMask);

private:
    bool ensurePortOpen();
    static bool tryParseOneFrame(const QByteArray &buf, int startIdx, int *outFrameLen);
    static bool validateFrame(const QByteArray &frame, quint8 *outFunc, QByteArray *outData);
    void parseFramesFromBuffer();

private slots:
    void onReadyRead();

private:
    QSerialPort *m_serial;
    QUdpSocket *m_udp;
    QString m_portName;
    int m_baudRate;
    QByteArray m_rxBuffer;
};

