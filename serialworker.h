#pragma once

#include <QObject>
#include <QByteArray>
#include <array>

class QThread;
class SerialWorkerImpl;

class SerialWorker : public QObject
{
    Q_OBJECT

public:
    enum class TrFunction : quint8 {
        SetWorkFrequency = 0x01,
        SetRxPhase = 0x02,
        SetTxPhase = 0x03,
        SetAttenuation = 0x04,
        SetTrPower = 0x05,
        SetRxTxSwitch = 0x06,  // 接收发射通道开关
        SelfTestQuery = 0x07,
    };

    explicit SerialWorker(QObject *parent = nullptr);
    ~SerialWorker() override;

    void setPortName(const QString &portName);
    void setBaudRate(int baudRate);

    void enqueueSend(const QByteArray &payload);
    void enqueueProtocolFrame(quint8 functionCode, const QByteArray &data = {});

    static QByteArray buildProtocolFrame(quint8 functionCode, const QByteArray &data, QString *errorMessage = nullptr);

    // 01H: 工作频点设置
    // data[0] bits: D0~D6 = control code, D7 must be 0
    void enqueueSetWorkFrequencyCode(quint8 controlCode);
    void enqueueSetWorkFrequencyGHz(double ghz);
    static bool tryWorkFrequencyCodeFromGHz(double ghz, quint8 *outControlCode);

    // 02H: 接收移相设置
    // - codes: TR1..TR16, each is 7-bit (0..127), bit7 ignored
    // - channel: D112~D114, 0=all, 1..4=channel
    void enqueueSetRxPhaseCodes(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel);
    static QByteArray buildRxPhaseData(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel, QString *errorMessage = nullptr);

    // 03H: 发射移相设置
    // - codes: TR1..TR16, each is 7-bit (0..127), bit7 ignored
    // - channel: D112~D114, 0=all 4 channels, 1..4=specific channel
    void enqueueSetTxPhaseCodes(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel);
    static QByteArray buildTxPhaseData(const std::array<quint8, 16> &tr1ToTr16Codes, quint8 channel, QString *errorMessage = nullptr);

    // 04H: 衰减设置（接收衰减）
    // - codes: TR1..TR16, each is 7-bit (0..127), bit7 ignored
    // Data payload is 16 bytes: TR16..TR1 (each byte bit7=0)
    void enqueueSetAttenuationCodes(const std::array<quint8, 16> &tr1ToTr16Codes);
    static QByteArray buildAttenuationData(const std::array<quint8, 16> &tr1ToTr16Codes);

    // 06H: 接收发射通道开关设置 D0-D127, 每TR 8bit: 偶数位=接收 奇数位=发射, 0正常1负载, 数据共19字节
    void enqueueSetRxTxSwitch(const std::array<quint8, 16> &trBits);
    static QByteArray buildRxTxSwitchData(const std::array<quint8, 16> &trBits);

    // 05H: TR 开关机设置
    // D0~D31 : RX counter (must be non-zero when powerOn=1)
    // D32~D63: TX counter (must be non-zero when powerOn=1)
    // D64    : 1=ON, 0=OFF
    // Packed as 10 bytes, each byte bit7=0, in the spec's MSB->LSB row order.
    void enqueueSetTrPower(bool powerOn, quint32 rxCounter, quint32 txCounter);
    static QByteArray buildTrPowerData(bool powerOn, quint32 rxCounter, quint32 txCounter, QString *errorMessage = nullptr);

    // 07H: 自检查询
    // Data payload is 1 byte: 0 0 0 0 0 0 0 D0, where D0=1 triggers query.
    void enqueueSelfTestQuery();

signals:
    void sendFinished(bool ok, const QString &message);
    void selfTestStatusReceived(quint16 trOkMask);

private:
    QThread *m_thread;
    SerialWorkerImpl *m_impl;
    QString m_portName;
    int m_baudRate;
};

